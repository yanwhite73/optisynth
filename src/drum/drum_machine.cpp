#include "drum_machine.h"

namespace optisynth::drum {

double Kit::songBeats() const {
    double beats = 0;
    for (const auto& e : song) beats += double(e.cycles) * double(cycle.beats());
    return beats;
}

// −1..1 at a position in cycles: a sine, blended towards a smoothed random walk by wander.
// Each target (lane and macro) takes its own phase so lanes and macros drift apart.
float Machine::driftValue(const Drift& d, double cycles, uint32_t target) noexcept {
    const double turn = cycles / std::max(.25, double(d.period)) + double(d.phase) + .173 * double(target % 8u);
    const float sine = float(std::sin(6.283185307179586 * turn));
    if (d.wander <= 0) return sine;
    const double x = turn * 3.0 + 17.0 * double(target);
    const double cell = std::floor(x);
    const float f = float(x - cell), smooth = f * f * (3.f - 2.f * f);
    const float a = 2.f * hashUnit(uint32_t(int64_t(cell)), target, 7u) - 1.f;
    const float b = 2.f * hashUnit(uint32_t(int64_t(cell) + 1), target, 7u) - 1.f;
    const float walk = a + (b - a) * smooth;
    const float w = std::clamp(d.wander, 0.f, 1.f);
    return sine * (1.f - w) + walk * w;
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

void Machine::setArrangement(const Arrangement* a) noexcept { arrangement_ = a; }

void Machine::setLane(int lane, float level, bool muted, const Macros& m) noexcept {
    if (lane < 0 || lane >= int(kit_.lanes.size())) return;
    auto& l = kit_.lanes[size_t(lane)];
    l.level = level; l.muted = muted; l.macros = m;
}

bool Machine::queueHit(int lane, float velocity, int frame) noexcept {
    if (lane < 0 || lane >= int(kit_.lanes.size()) || externalCount_ >= int(external_.size())) return false;
    external_[size_t(externalCount_++)] = {lane, std::clamp(velocity, 0.f, 1.f), std::max(frame, 0)};
    return true;
}

// Schedules the hits in [beat, beat + frames × beatsPerSample). Each hit lands on the
// first sample at or after its time, measured from the window start, so the same
// positions give the same samples at any block size.
void Machine::schedule(double beat, int frames, double bps, bool loop, int partOverride) noexcept {
    pendingCount_ = 0;
    const auto& parts = arrangement_ ? arrangement_->parts : kit_.parts;
    const auto& song = arrangement_ ? arrangement_->song : kit_.song;
    if (parts.empty() || frames <= 0 || bps <= 0) return;
    const double cycleBeats = double(kit_.cycle.beats());
    // One part loops as an endless entry, so its lanes keep their own lengths across cycles.
    const SongEntry single{std::clamp(partOverride, 0, int(parts.size()) - 1), 1 << 20, false};
    const SongEntry* entries = partOverride >= 0 ? &single : song.data();
    const size_t count = partOverride >= 0 ? 1 : song.size();
    double songBeats = 0;
    for (size_t i = 0; i < count; ++i) songBeats += double(std::max(entries[i].cycles, 1)) * cycleBeats;
    if (count == 0 || songBeats <= 0) return;
    const double end = beat + double(frames) * bps;
    double pos = std::max(beat, 0.0);
    for (int guard = 0; pos < end && guard < 64; ++guard) {
        long pass = 0;
        double songPos = pos;
        if (loop) { pass = long(std::floor(pos / songBeats)); songPos = pos - double(pass) * songBeats; }
        else if (pos >= songBeats) { finished_ = true; break; }
        size_t e = 0;
        double entryStart = 0;
        while (e + 1 < count && songPos >= entryStart + double(std::max(entries[e].cycles, 1)) * cycleBeats) {
            entryStart += double(std::max(entries[e].cycles, 1)) * cycleBeats; ++e;
        }
        const auto& entry = entries[e];
        const double entryBeats = double(std::max(entry.cycles, 1)) * cycleBeats;
        const double origin = pos - (songPos - entryStart); // song position of this entry's start
        const double segmentEnd = std::min(end, origin + entryBeats);
        const double a = pos - origin, b = segmentEnd - origin;
        const int partIndex = std::clamp(entry.part, 0, int(parts.size()) - 1);
        playingPart_ = partIndex;
        const Part& part = parts[size_t(partIndex)];
        const uint32_t entryKey = uint32_t(e) * 7u + 1u + uint32_t(pass) * 977u;
        for (size_t l = 0; l < kit_.lanes.size(); ++l) {
            const auto& lane = kit_.lanes[l];
            const LanePattern& p = part.lanes[l];
            const int length = std::min(p.length, kMaxSteps);
            if (length <= 0 || p.stepBeats <= 0) { laneStep_[l] = -1; continue; }
            const double sb = double(p.stepBeats);
            laneStep_[l] = int(long(std::floor(a / sb)) % length);
            if (lane.muted) continue;
            const float swing = p.swing >= 0 ? p.swing : kit_.swing;
            const double swingShift = sb <= .5 + 1e-6 ? double(std::clamp(swing, .5f, .75f) - .5f) * 2.0 * sb : 0.0;
            const long first = std::max(0L, long(std::floor(a / sb)) - 1);
            const long last = long(std::floor(b / sb)) + 1;
            const Evolve& ev = p.evolve;
            for (long n = first; n <= last; ++n) {
                const long loopIndex = n / length;
                int index = int(n % length);
                if (ev.rotateEvery > 0) {
                    const long turn = (loopIndex / ev.rotateEvery) * long(ev.rotateBy);
                    index = int(((long(index) - turn) % length + length) % length);
                }
                Step s = p.steps[size_t(index)];
                if (s.muted) continue;
                if (ev.euclidMax > 0) {
                    // Live Euclid: the hit count for this loop follows its slow swell.
                    const int k = std::clamp(evolvedHits(ev, origin + double(loopIndex * length) * sb, cycleBeats), 0, length);
                    if (k <= 0 || (index * k) % length >= k) continue;
                    if (!s.on()) s.velocity = ev.velocity;
                    if (index == 0) s.velocity = std::min(1.f, s.velocity + ev.accent);
                } else if (!s.on()) {
                    continue;
                }
                if (s.of > 0 && loopIndex % s.of != (s.every > 0 ? s.every - 1 : 0)) continue;
                if (s.fill && !(entry.fill || fill)) continue;
                const uint32_t laneSeed = kit_.seed * 7919u + uint32_t(l) * 131u;
                s.probability *= evolvedDensity(ev, origin + double(n) * sb, cycleBeats);
                if (s.probability < 1.f && hashUnit(laneSeed, uint32_t(n), entryKey) >= s.probability) continue;
                const double t = double(n) * sb + (n % 2 ? swingShift : 0.0) + double(s.micro) * sb;
                const int r = std::clamp(int(s.ratchet), 1, 8);
                for (int k = 0; k < r; ++k) {
                    const double th = std::max(0.0, t + double(k) * sb / double(r));
                    if (th >= entryBeats) continue; // belongs to the next entry
                    const double at = origin + th;
                    const int frame = int(std::ceil((at - beat) / bps - 1e-6));
                    if (frame < 0 || frame >= frames) continue;
                    if (pendingCount_ >= int(pending_.size())) break;
                    const float velocity = s.velocity * (r > 1 ? .55f + .45f * float(k + 1) / float(r) : 1.f);
                    const uint32_t seed = laneSeed ^ (uint32_t(n) * 2654435761u) ^ (entryKey << 20) ^ uint32_t(k);
                    pending_[size_t(pendingCount_++)] = {frame, int(l), velocity, s.artic, s.tune, s.lastRepeatSend ? 0.f : s.send, seed, at, s.macro,
                                                       s.lastRepeatSend && k + 1 == r ? s.send : 0.f, s.lockArtic};
                    if (log_) log_->push_back({int(l), at, entry.part, index, velocity, s.artic});
                }
            }
        }
        pos = segmentEnd;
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
    // The sound for this hit: lane macros, step locks, slow drift and the timbre sequence.
    Macros m = lane.macros;
    float* fields[6] = {&m.tune, &m.decay, &m.tone, &m.snap, &m.blend, &m.drive};
    for (int k = 0; k < 6; ++k) *fields[k] += p.macro[size_t(k)];
    float pan = 0;
    int artic = p.artic;
    if (lane.drift.active()) {
        const double cycles = p.beat / double(kit_.cycle.beats());
        for (int k = 0; k < 6; ++k)
            if (lane.drift.depth[size_t(k)] != 0)
                *fields[k] += lane.drift.depth[size_t(k)] * driftValue(lane.drift, cycles, uint32_t(p.lane) * 8u + uint32_t(k));
        if (lane.drift.pan != 0) pan += lane.drift.pan * driftValue(lane.drift, cycles, uint32_t(p.lane) * 8u + 6u);
    }
    if (lane.timbre.length > 0) {
        const auto entry = size_t(hitCount_[size_t(p.lane)] % uint32_t(std::min(lane.timbre.length, 16)));
        for (int k = 0; k < 6; ++k) *fields[k] += lane.timbre.macros[entry][size_t(k)];
        if (!p.lockArtic && lane.timbre.artic[entry] >= 0) artic = lane.timbre.artic[entry];
    }
    ++hitCount_[size_t(p.lane)];
    ++laneHits_[size_t(p.lane)];
    if (lane.panSpread > 0) pan += lane.panSpread * (2.f * hashUnit(p.seed, 91u, uint32_t(p.lane)) - 1.f);
    m.tune = std::clamp(m.tune, -24.f, 24.f);
    for (int k = 1; k < 5; ++k) *fields[k] = std::clamp(*fields[k], -1.f, 1.f);
    m.drive = std::clamp(m.drive, 0.f, 1.f);
    artic = std::clamp(artic, 0, 3);
    const auto& spec = lane.voices[size_t(artic)];
    const bool defined = spec.layers[0].source != Source::Off || spec.layers[1].source != Source::Off
                         || spec.layers[2].source != Source::Off;
    if (!defined) artic = 0;
    Hit hit;
    hit.velocity = p.velocity; hit.tune = p.tune; hit.variation = lane.variation;
    hit.seed = p.seed; hit.roundRobin = roundRobin_[size_t(p.lane)]++;
    hit.pan = std::clamp(pan, -1.f, 1.f);
    voiceSend_[size_t(p.lane)][size_t(target - pool.data())] = p.voiceSend;
    target->trigger(lane.voices[size_t(artic)], m, hit);
    if (p.send > 0) { throw_[size_t(p.lane)] = p.send; throwHold_[size_t(p.lane)] = int(.12f * kRate); }
}

void Machine::mixSegment(int from, int to) noexcept {
    for (size_t l = 0; l < kit_.lanes.size(); ++l)
        for (size_t i = 0; i < voices_[l].size(); ++i) {
            auto& v = voices_[l][i];
            if (!v.active()) continue;
            const float send = voiceSend_[l][i];
            if (send == 0) {
                v.render(laneL_[l].data() + from, laneR_[l].data() + from, to - from);
                continue;
            }
            // Tap only the selected voice, including its decay across block boundaries.
            std::array<float,kChunk> left{}, right{};
            v.render(left.data(), right.data(), to - from);
            for (int j = from; j < to; ++j) {
                laneL_[l][j] += left[j-from]; laneR_[l][j] += right[j-from];
                hitSendL_[l][j] += left[j-from]*send; hitSendR_[l][j] += right[j-from]*send;
            }
        }
}

void Machine::render(float* left, float* right, int frames) noexcept {
    renderChunks(left, right, frames, nullptr);
}

void Machine::render(float* left, float* right, int frames, const Transport& t) noexcept {
    if (std::abs(t.tempo - delayTempo_) > 1e-3 && t.tempo > 1) { delay_.set(kit_.delay, float(t.tempo)); delayTempo_ = t.tempo; }
    renderChunks(left, right, frames, &t);
}

void Machine::renderChunks(float* left, float* right, int frames, const Transport* transport) noexcept {
    const float duckAttack = 1.f - timeCoef(.0015f), duckRelease = timeCoef(.12f);
    const float throwRelease = timeCoef(.03f);
    int done = 0;
    while (done < frames) {
        const int n = std::min(kChunk, frames - done);
        for (size_t l = 0; l < kit_.lanes.size(); ++l) { laneL_[l].fill(0); laneR_[l].fill(0); hitSendL_[l].fill(0); hitSendR_[l].fill(0); }
        for (auto& b : busL_) b.fill(0);
        for (auto& b : busR_) b.fill(0);
        delayL_.fill(0); delayR_.fill(0); verbL_.fill(0); verbR_.fill(0); rumbleIn_.fill(0);

        if (!transport) {
            const double bps = double(kit_.bpm) / 60.0 / double(kRate);
            if (!finished_) schedule(double(sample_) * bps, n, bps, false, -1);
            else pendingCount_ = 0;
        } else if (transport->playing) {
            const double bps = std::max(transport->tempo, 1.0) / 60.0 / double(kRate);
            schedule(transport->beat + double(done) * bps, n, bps, true, transport->part);
        } else {
            pendingCount_ = 0;
            for (auto& s : laneStep_) s = -1;
        }
        // Hits from keys and pads.
        for (int x = 0; x < externalCount_; ++x) {
            const auto& h = external_[size_t(x)];
            if (h.frame < done || h.frame >= done + n || pendingCount_ >= int(pending_.size())) continue;
            const uint32_t seed = kit_.seed * 31u + uint32_t(h.lane) * 977u + laneHits_[size_t(h.lane)];
            pending_[size_t(pendingCount_++)] = {h.frame - done, h.lane, h.velocity, 0, 0.f, 0.f, seed,
                                                 transport ? transport->beat : double(sample_) * double(kit_.bpm) / 60.0 / double(kRate), {}};
        }
        // Stable insertion sort: few events per chunk, and std::stable_sort may allocate.
        for (int i = 1; i < pendingCount_; ++i) {
            const Pending item = pending_[size_t(i)];
            int j = i - 1;
            while (j >= 0 && pending_[size_t(j)].frame > item.frame) { pending_[size_t(j + 1)] = pending_[size_t(j)]; --j; }
            pending_[size_t(j + 1)] = item;
        }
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
                delayL_[size_t(i)] += L * ds + hitSendL_[l][i] * g * pl;
                delayR_[size_t(i)] += R * ds + hitSendR_[l][i] * g * pr;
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
    externalCount_ = 0;
}
} // namespace optisynth::drum
