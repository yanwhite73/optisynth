#include "drum_machine.h"

namespace optisynth::drum {

double Kit::songBeats() const {
    double beats = 0;
    for (const auto& e : song) beats += double(e.cycles) * double(cycle.beats());
    return beats;
}

Machine::Machine(Kit kit) : kit_(std::move(kit)) {
    if (kit_.lanes.size() > size_t(kMaxLanes)) kit_.lanes.resize(size_t(kMaxLanes));
    if (kit_.parts.empty()) kit_.parts.emplace_back();
    if (kit_.song.empty()) kit_.song.push_back({0, 1 << 20, false});
    for (auto& e : kit_.song) e.part = std::clamp(e.part, 0, int(kit_.parts.size()) - 1);
    kit_.delay.feedback = std::clamp(kit_.delay.feedback, 0.f, .95f);
    kit_.delay.toReverb = std::clamp(kit_.delay.toReverb, 0.f, .5f); // the return loop stays below 0.95
    delay_.prepare(); delay_.set(kit_.delay, kit_.bpm);
    reverb_.prepare(); reverb_.set(kit_.reverb);
    rumble_.prepare(); rumble_.set(kit_.rumble);
    for (size_t i = 0; i < buses_.size(); ++i) buses_[i].set(kit_.buses[i]);
    glue_.set(kit_.glue);
    limiter_.set(kit_.ceiling);
}

void Machine::schedule(int frames) noexcept {
    pendingCount_ = 0;
    if (finished_) return;
    const double bps = double(kit_.bpm) / 60.0 / double(kRate);
    // A beat maps to the first sample at or after it.
    auto sampleAt = [bps](double beat) { return int64_t(std::ceil(beat / bps - 1e-6)); };
    const int64_t s0 = sample_, s1 = sample_ + frames;
    const double cycleBeats = double(kit_.cycle.beats());
    while (!finished_) {
        const auto& entry = kit_.song[entry_];
        const double end = entryStart_ + double(entry.cycles) * cycleBeats;
        const int64_t from = std::max(s0, sampleAt(entryStart_)), to = std::min(s1, sampleAt(end));
        const double a = double(from) * bps - entryStart_, b = double(to) * bps - entryStart_;
        const Part& part = kit_.parts[size_t(entry.part)];
        for (size_t l = 0; l < kit_.lanes.size() && to > from; ++l) {
            const auto& lane = kit_.lanes[l];
            const LanePattern& p = part.lanes[l];
            const int length = std::min(p.length, kMaxSteps);
            if (length <= 0 || lane.muted || p.stepBeats <= 0) continue;
            const double sb = double(p.stepBeats);
            const float swing = p.swing >= 0 ? p.swing : kit_.swing;
            const double swingShift = sb <= .5 + 1e-6 ? double(std::clamp(swing, .5f, .75f) - .5f) * 2.0 * sb : 0.0;
            const long first = std::max(0L, long(std::floor(a / sb)) - 1);
            const long last = long(std::floor(b / sb)) + 1;
            for (long n = first; n <= last; ++n) {
                const Step& s = p.steps[size_t(n % length)];
                if (!s.on()) continue;
                const long loop = n / length;
                if (s.of > 0 && loop % s.of != (s.every > 0 ? s.every - 1 : 0)) continue;
                if (s.fill && !(entry.fill || fill)) continue;
                const uint32_t laneSeed = kit_.seed * 7919u + uint32_t(l) * 131u;
                if (s.probability < 1.f && hashUnit(laneSeed, uint32_t(n), uint32_t(entry_) * 7u + 1u) >= s.probability) continue;
                const double t = double(n) * sb + (n % 2 ? swingShift : 0.0) + double(s.micro) * sb;
                const int r = std::clamp(int(s.ratchet), 1, 8);
                for (int k = 0; k < r; ++k) {
                    const double th = std::max(0.0, t + double(k) * sb / double(r));
                    if (th >= double(entry.cycles) * cycleBeats) continue; // belongs to the next entry
                    const int64_t at = sampleAt(entryStart_ + th);
                    if (at < from || at >= to) continue;
                    if (pendingCount_ >= int(pending_.size())) break;
                    const int frame = int(at - s0);
                    const float velocity = s.velocity * (r > 1 ? .55f + .45f * float(k + 1) / float(r) : 1.f);
                    const uint32_t seed = laneSeed ^ (uint32_t(n) * 2654435761u) ^ (uint32_t(entry_) << 20) ^ uint32_t(k);
                    pending_[size_t(pendingCount_++)] = {frame, int(l), velocity, s.artic, s.tune, s.send, seed};
                    if (log_) log_->push_back({int(l), entryStart_ + th, entry.part, int(n % length), velocity, s.artic});
                }
            }
        }
        if (sampleAt(end) > s1) break;
        entryStart_ = end;
        if (++entry_ >= kit_.song.size()) finished_ = true;
    }
    // Stable insertion sort: few events per chunk, and std::stable_sort may allocate.
    for (int i = 1; i < pendingCount_; ++i) {
        const Pending item = pending_[size_t(i)];
        int j = i - 1;
        while (j >= 0 && pending_[size_t(j)].frame > item.frame) { pending_[size_t(j + 1)] = pending_[size_t(j)]; --j; }
        pending_[size_t(j + 1)] = item;
    }
}

void Machine::trigger(const Pending& p) noexcept {
    if (!((solo_ >> p.lane) & 1u)) return;
    const auto& lane = kit_.lanes[size_t(p.lane)];
    auto& pool = voices_[size_t(p.lane)];
    if (lane.mono) for (auto& v : pool) v.choke(6.f);
    if (lane.chokeGroup)
        for (size_t l = 0; l < kit_.lanes.size(); ++l)
            if (int(l) != p.lane && kit_.lanes[l].chokeGroup == lane.chokeGroup)
                for (auto& v : voices_[l]) v.choke(5.f);
    Voice* target = nullptr;
    for (auto& v : pool) if (!v.active()) { target = &v; break; }
    if (!target) {
        target = &pool[0];
        for (auto& v : pool) if (v.age() > target->age()) target = &v;
    }
    int artic = std::clamp(p.artic, 0, 3);
    const auto& spec = lane.voices[size_t(artic)];
    const bool defined = spec.layers[0].source != Source::Off || spec.layers[1].source != Source::Off
                         || spec.layers[2].source != Source::Off;
    if (!defined) artic = 0;
    Hit hit;
    hit.velocity = p.velocity; hit.tune = p.tune; hit.variation = lane.variation;
    hit.seed = p.seed; hit.roundRobin = roundRobin_[size_t(p.lane)]++;
    target->trigger(lane.voices[size_t(artic)], lane.macros, hit);
    if (p.send > 0) { throw_[size_t(p.lane)] = p.send; throwHold_[size_t(p.lane)] = int(.12f * kRate); }
}

void Machine::mixSegment(int from, int to) noexcept {
    for (size_t l = 0; l < kit_.lanes.size(); ++l)
        for (auto& v : voices_[l])
            if (v.active()) v.render(laneL_[l].data() + from, laneR_[l].data() + from, to - from);
}

void Machine::render(float* left, float* right, int frames) noexcept {
    const float duckAttack = 1.f - timeCoef(.0015f), duckRelease = timeCoef(.12f);
    const float throwRelease = timeCoef(.03f);
    int done = 0;
    while (done < frames) {
        const int n = std::min(kChunk, frames - done);
        for (size_t l = 0; l < kit_.lanes.size(); ++l) { laneL_[l].fill(0); laneR_[l].fill(0); }
        for (auto& b : busL_) b.fill(0);
        for (auto& b : busR_) b.fill(0);
        delayL_.fill(0); delayR_.fill(0); verbL_.fill(0); verbR_.fill(0); rumbleIn_.fill(0);

        schedule(n);
        int from = 0;
        for (int e = 0; e <= pendingCount_; ++e) {
            const int to = e < pendingCount_ ? pending_[size_t(e)].frame : n;
            if (to > from) { mixSegment(from, to); from = to; }
            if (e < pendingCount_) trigger(pending_[size_t(e)]);
        }

        // Sidechain: the keying lane's hits open a short hold, then release.
        int pe = 0;
        for (int i = 0; i < n; ++i) {
            while (pe < pendingCount_ && pending_[size_t(pe)].frame <= i) {
                const auto& ev = pending_[size_t(pe)];
                if (kit_.lanes[size_t(ev.lane)].sidechain && ((solo_ >> ev.lane) & 1u)) duckHold_ = int(.004f * kRate);
                ++pe;
            }
            if (duckHold_ > 0) { --duckHold_; duckEnv_ += (1.f - duckEnv_) * duckAttack; }
            else duckEnv_ *= duckRelease;
            duck_[size_t(i)] = duckEnv_;
        }

        for (size_t l = 0; l < kit_.lanes.size(); ++l) {
            const auto& lane = kit_.lanes[l];
            const float angle = (std::clamp(lane.pan, -1.f, 1.f) + 1.f) * kPi * .25f;
            const float pl = std::cos(angle) * 1.41421356f, pr = std::sin(angle) * 1.41421356f;
            const int bus = std::clamp(lane.bus, 0, 3);
            for (int i = 0; i < n; ++i) {
                const float g = lane.level * (1.f - lane.duck * duck_[size_t(i)]);
                const float L = laneL_[l][size_t(i)] * g * pl, R = laneR_[l][size_t(i)] * g * pr;
                busL_[size_t(bus)][size_t(i)] += L; busR_[size_t(bus)][size_t(i)] += R;
                if (throwHold_[l] > 0) --throwHold_[l];
                else throw_[l] *= throwRelease;
                const float ds = lane.delaySend + throw_[l];
                delayL_[size_t(i)] += L * ds; delayR_[size_t(i)] += R * ds;
                verbL_[size_t(i)] += L * lane.reverbSend; verbR_[size_t(i)] += R * lane.reverbSend;
                rumbleIn_[size_t(i)] += .5f * (L + R) * lane.rumbleSend;
            }
        }

        float outL[kChunk] = {}, outR[kChunk] = {};
        for (size_t b = 0; b < 4; ++b) {
            buses_[b].process(busL_[b].data(), busR_[b].data(), n);
            for (int i = 0; i < n; ++i) { outL[i] += busL_[b][size_t(i)]; outR[i] += busR_[b][size_t(i)]; }
        }
        float dl[kChunk], dr[kChunk], rl[kChunk], rr[kChunk];
        delay_.process(delayL_.data(), delayR_.data(), dl, dr, n);
        for (int i = 0; i < n; ++i) {
            verbL_[size_t(i)] += dl[i] * kit_.delay.toReverb;
            verbR_[size_t(i)] += dr[i] * kit_.delay.toReverb;
        }
        reverb_.process(verbL_.data(), verbR_.data(), rl, rr, n);
        for (int i = 0; i < n; ++i) {
            const float duck = 1.f - kit_.reverb.duck * duck_[size_t(i)];
            outL[i] += dl[i] + rl[i] * kit_.reverb.level * duck;
            outR[i] += dr[i] + rr[i] * kit_.reverb.level * duck;
        }
        rumble_.process(rumbleIn_.data(), outL, outR, duck_.data(), n);
        glue_.process(outL, outR, n);
        for (int i = 0; i < n; ++i) { outL[i] *= kit_.master; outR[i] *= kit_.master; }
        for (int i = 0; i < n; ++i) masterPeak_ = std::max(masterPeak_, std::max(std::abs(outL[i]), std::abs(outR[i])));
        limiter_.process(outL, outR, n);
        std::copy(outL, outL + n, left + done);
        std::copy(outR, outR + n, right + done);
        sample_ += n;
        done += n;
    }
}
} // namespace optisynth::drum
