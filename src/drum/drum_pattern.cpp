#include "drum_pattern.h"
#include <numeric>

namespace optisynth::drum {

const char* roleName(Role r) {
    static constexpr const char* names[] = {"Kick", "Gallop kick", "Ghost kick", "Clap", "Rim", "Hats", "Ride",
                                            "Shaker", "Tom", "Perc", "Blip", "Doum", "Tak", "Slap", "Ghost",
                                            "Bell", "Dayan", "Bayan", "Other"};
    return names[size_t(r)];
}

int LanePattern::hits() const {
    int n = 0;
    for (int i = 0; i < std::min(length, kMaxSteps); ++i) n += steps[size_t(i)].on();
    return n;
}

namespace {
int groupOf(const Cycle& c, int pulse, int* startOut = nullptr) {
    int start = 0;
    for (size_t g = 0; g < c.groups.size(); ++g) {
        if (pulse < start + c.groups[g]) { if (startOut) *startOut = start; return int(g); }
        start += c.groups[g];
    }
    if (startOut) *startOut = 0;
    return -1;
}
Cycle make(const char* name, int pulses, float pulseBeats, std::vector<int> groups, std::vector<std::string> marks) {
    Cycle c;
    c.name = name; c.pulses = pulses; c.pulseBeats = pulseBeats;
    c.groups = std::move(groups); c.marks = std::move(marks);
    return c;
}
int stepsPerPulse(const Cycle& c, const LanePattern& p) {
    return std::max(1, int(std::lround(c.pulseBeats / p.stepBeats)));
}
LanePattern blank(const Cycle& c, float stepBeats = .25f) {
    LanePattern p;
    p.stepBeats = stepBeats;
    p.length = std::min(kMaxSteps, c.stepsAt(stepBeats));
    return p;
}
} // namespace

bool Cycle::groupStart(int pulse) const {
    int start = 0;
    groupOf(*this, pulse, &start);
    return pulse == start;
}
bool Cycle::khali(int pulse) const {
    const int g = groupOf(*this, pulse);
    return g >= 0 && size_t(g) < marks.size() && marks[size_t(g)].find('0') != std::string::npos;
}
float Cycle::strength(float position) const {
    const float frac = position - std::floor(position);
    const int pulse = int(std::floor(position)) % std::max(1, pulses);
    if (frac == 0.f) {
        if (pulse == 0) return 1.f;
        return groupStart(pulse) ? .75f : .55f;
    }
    if (std::abs(frac - .5f) < 1e-4f) return .4f;
    return .25f;
}

Cycle fourFour() { return make("4/4", 4, 1, {2, 2}, {"", ""}); }
Cycle sevenEight() { return make("7/8 (2+2+3)", 7, .5f, {2, 2, 3}, {"", "", ""}); }
Cycle teentaal() { return make("Teentaal", 16, 1, {4, 4, 4, 4}, {"x", "2", "0", "3"}); }
Cycle jhaptaal() { return make("Jhaptaal", 10, 1, {2, 3, 2, 3}, {"x", "2", "0", "3"}); }
Cycle rupak() { return make("Rupak", 7, 1, {3, 2, 2}, {"0", "2", "3"}); }
Cycle ektaal() { return make("Ektaal", 12, 1, {2, 2, 2, 2, 2, 2}, {"x", "0", "2", "0", "3", "4"}); }
Cycle dadra() { return make("Dadra", 6, 1, {3, 3}, {"x", "0"}); }

int realignSteps(const std::vector<int>& lengths) {
    long long l = 1;
    for (int n : lengths) if (n > 0) l = std::lcm(l, (long long)n);
    return int(std::min<long long>(l, 1 << 30));
}

int evolvedHits(const Evolve& e, double beat, double cycleBeats) {
    if (e.euclidMax <= 0) return 0;
    const double turn = beat / (std::max(.25, double(e.euclidPeriod)) * cycleBeats) + double(e.euclidPhase);
    const double swell = .5 - .5 * std::cos(6.283185307179586 * turn);
    return int(std::lround(double(e.euclidMin) + double(e.euclidMax - e.euclidMin) * swell));
}

float evolvedDensity(const Evolve& e, double beat, double cycleBeats) {
    if (e.density <= 0) return 1.f;
    const double turn = beat / (std::max(.25, double(e.densityPeriod)) * cycleBeats) + double(e.densityPhase);
    const float swell = float(.5 - .5 * std::cos(6.283185307179586 * turn));
    return (1.f - std::clamp(e.density, 0.f, 1.f)) + std::clamp(e.density, 0.f, 1.f) * swell;
}

// ----- Generators -----

std::vector<bool> euclid(int hits, int steps, int rotate) {
    std::vector<bool> out(size_t(std::max(steps, 0)), false);
    if (steps <= 0 || hits <= 0) return out;
    hits = std::min(hits, steps);
    // Bresenham form of the even distribution; identical to Bjorklund up to rotation.
    for (int i = 0; i < steps; ++i) {
        const bool hit = ((i * hits) % steps) < hits;
        const int at = ((i + rotate) % steps + steps) % steps;
        out[size_t(at)] = hit;
    }
    return out;
}

void writeEuclid(LanePattern& p, int hits, int rotate, float velocity, float accent) {
    const auto e = euclid(hits, p.length, rotate);
    int count = 0;
    for (int i = 0; i < p.length; ++i)
        if (e[size_t(i)]) p.set(i, std::min(1.f, velocity + (count++ == 0 ? accent : 0.f)));
}

LanePattern idiom(Role role, const Cycle& c, const IdiomOptions& o) {
    LanePattern p = blank(c);
    const int spp = stepsPerPulse(c, p);
    const int n = p.length;
    Rng rng(o.seed);
    const float d = std::clamp(o.density, 0.f, 1.f);
    const bool square = c.pulses == 4 && c.pulseBeats == 1.f;
    auto pulseStep = [&](int pulse) { return pulse * spp; };
    switch (role) {
    case Role::Kick:
        if (square) {
            for (int b = 0; b < 4; ++b) p.set(b * 4, o.velocity);
        } else {
            for (int pulse = 0; pulse < c.pulses; ++pulse)
                if (c.groupStart(pulse) && !c.khali(pulse)) p.set(pulseStep(pulse), pulse == 0 ? o.velocity : o.velocity * .85f);
            if (d > .5f && c.groups.size() >= 3) p.set(pulseStep(c.pulses - 1) + spp / 2, o.velocity * .6f);
        }
        break;
    case Role::Gallop: {
        // Second to fourth sixteenths: strong, medium, weak.
        static constexpr float shape[3] = {.7f, .5f, .35f};
        const int count = d < .35f ? 1 : d < .7f ? 2 : 3;
        for (int b = 0; b < n / 4; ++b) {
            if (d < .35f && b % 2 == 0) continue;
            for (int k = 0; k < count; ++k) p.set(b * 4 + 1 + k, shape[k] * o.velocity);
        }
        break;
    }
    case Role::GhostKick:
        // Before the middle of the cycle and the turnaround.
        p.set(n / 2 - 1, .45f * o.velocity);
        p.set(n - 1, .5f * o.velocity);
        if (d > .6f) p.set(n - 2, .32f * o.velocity);
        break;
    case Role::Clap:
        if (square) { p.set(4, o.velocity); p.set(12, o.velocity); if (d > .7f) p.set(15, .3f); }
        else {
            int start = 0;
            for (int pulse = 1; pulse < c.pulses; ++pulse)
                if (c.groupStart(pulse)) start = pulse;
            p.set(pulseStep(start), o.velocity);
        }
        break;
    case Role::Rim:
        writeEuclid(p, 3 + int(d * 3.f), 2 + int(rng.uni() * 3.f), .65f * o.velocity, .15f);
        for (int i = 0; i < n; i += spp) if (p.steps[size_t(i)].on() && c.strength(float(i) / float(spp)) >= .75f) p.set(i, 0);
        break;
    case Role::Ride:
        for (int i = spp / 2; i < n; i += std::max(1, spp)) p.set(i, (i / spp) % 2 ? .75f : .6f);
        if (d > .6f) for (int i = 1; i < n; i += 2) if (!p.steps[size_t(i)].on()) { p.set(i, .25f); p.steps[size_t(i)].probability = .6f; }
        break;
    case Role::Shaker:
        for (int i = 0; i < n; ++i) p.set(i, i % 3 == 0 ? .8f * o.velocity : .38f * o.velocity);
        break;
    case Role::Tom:
        p.set(n - 3, .7f * o.velocity);
        p.set(n - 1, .55f * o.velocity);
        if (d > .5f) { p.set(n / 2 - 3, .5f * o.velocity); p.set(n / 2 - 1, .4f * o.velocity); }
        break;
    case Role::Perc:
        writeEuclid(p, std::max(1, int(float(n) * (.08f + .12f * d))), int(rng.uni() * float(n)), .6f * o.velocity, .2f);
        break;
    case Role::Blip: {
        writeEuclid(p, std::max(2, int(float(n) * (.2f + .2f * d))), int(rng.uni() * 4.f), .55f * o.velocity, .2f);
        static constexpr float notes[4] = {0, 7, 12, 3};
        int k = 0;
        for (int i = 0; i < n; ++i) if (p.steps[size_t(i)].on()) p.steps[size_t(i)].tune = notes[k++ % 4];
        break;
    }
    case Role::Doum:
        for (int pulse = 0; pulse < c.pulses; ++pulse)
            if (c.groupStart(pulse)) p.set(pulseStep(pulse), (pulse == 0 ? 1.f : .82f) * o.velocity);
        break;
    case Role::Tak:
        for (int pulse = 0; pulse < c.pulses; ++pulse)
            if (!c.groupStart(pulse)) p.set(pulseStep(pulse), .72f * o.velocity);
        if (d > .5f) p.set(n - spp / 2, .5f * o.velocity);
        break;
    case Role::Ghost:
        for (int i = 0; i < n; ++i) {
            if (i % spp == 0) continue;
            p.set(i, (.22f + .14f * rng.uni()) * o.velocity);
            p.steps[size_t(i)].probability = .45f + .5f * d;
            p.steps[size_t(i)].micro = (i % 2 ? .04f : -.03f); // alternating hands
        }
        break;
    case Role::Slap: {
        int last = 0;
        for (int pulse = 1; pulse < c.pulses; ++pulse) if (c.groupStart(pulse)) last = pulse;
        p.set(pulseStep(last) + spp / 2, .8f * o.velocity);
        if (d > .5f) p.set(pulseStep(c.groups.empty() ? 1 : c.groups[0]) - 1, .5f * o.velocity);
        break;
    }
    case Role::Bell:
        writeEuclid(p, std::max(2, (n * 5 + 8) / 16), 0, .6f * o.velocity, .25f);
        break;
    case Role::Hats:
        return hatGroup(c, d < .5f ? HatStyle::OffBeat : HatStyle::Contour, o);
    case Role::Dayan:
    case Role::Bayan:
    case Role::Other:
        break;
    }
    return p;
}

LanePattern hatGroup(const Cycle& c, HatStyle style, const IdiomOptions& o) {
    LanePattern p = blank(c);
    const int spp = stepsPerPulse(c, p);
    const int n = p.length;
    const int half = std::max(1, spp / 2);
    Rng rng(o.seed);
    // A two-beat contour leaning on the off-beats.
    static constexpr float contour[8] = {.42f, .22f, .95f, .3f, .55f, .2f, .85f, .38f};
    switch (style) {
    case HatStyle::OffBeat:
        for (int i = half; i < n; i += spp) p.set(i, .85f * o.velocity, kClosed);
        if (o.density > .5f) for (int i = 0; i < n; i += spp) p.set(i, .3f, kPedal);
        break;
    case HatStyle::Sixteenths:
    case HatStyle::Contour:
    case HatStyle::Gallop:
        for (int i = 0; i < n; ++i) {
            float v = contour[i % 8];
            if (style == HatStyle::Gallop && i % 4 == 3) v = .8f;
            p.set(i, v * o.velocity, kClosed);
            if (style == HatStyle::Contour && v < .3f) p.steps[size_t(i)].probability = .7f;
        }
        break;
    }
    // Open hat on the last off-beat, closed again by the next hit.
    const int open = n - spp + half;
    if (open > 0 && open < n && (style != HatStyle::OffBeat || o.density > .3f)) {
        p.set(open, .8f * o.velocity, kOpen);
        if (open + 1 < n && style != HatStyle::OffBeat) p.set(open + 1, .3f, kPedal);
    }
    (void)rng;
    return p;
}

LanePattern organicStrokes(const Cycle& c, const IdiomOptions& o) {
    LanePattern p = blank(c);
    const int spp = stepsPerPulse(c, p);
    Rng rng(o.seed);
    for (int i = 0; i < p.length; ++i) {
        const int pulse = i / spp;
        if (i % spp == 0 && c.groupStart(pulse)) p.set(i, (pulse == 0 ? .95f : .8f) * o.velocity, 0);
        else if (i % spp == 0) p.set(i, .7f * o.velocity, 1);
        else {
            p.set(i, (.2f + .12f * rng.uni()) * o.velocity, 2);
            p.steps[size_t(i)].probability = .4f + .5f * o.density;
            p.steps[size_t(i)].micro = i % 2 ? .04f : -.03f;
        }
    }
    return p;
}

// ----- Tala -----

const char* bolName(Bol b) {
    static constexpr const char* names[] = {"-", "Dha", "Dhin", "Dhi", "Ta", "Na", "Tin", "Tun",
                                            "Ti", "Te", "Ra", "Ki", "Ke", "Kat", "Ge", "Tu"};
    return names[size_t(b)];
}

Theka thekaFor(const std::string& tala) {
    using B = Bol;
    Theka t; t.tala = tala;
    if (tala == "Teentaal")
        t.matras = {{B::Dha}, {B::Dhin}, {B::Dhin}, {B::Dha}, {B::Dha}, {B::Dhin}, {B::Dhin}, {B::Dha},
                    {B::Dha}, {B::Tin}, {B::Tin}, {B::Ta}, {B::Ta}, {B::Dhin}, {B::Dhin}, {B::Dha}};
    else if (tala == "Jhaptaal")
        t.matras = {{B::Dhi}, {B::Na}, {B::Dhi}, {B::Dhi}, {B::Na}, {B::Ti}, {B::Na}, {B::Dhi}, {B::Dhi}, {B::Na}};
    else if (tala == "Rupak")
        t.matras = {{B::Tin}, {B::Tin}, {B::Na}, {B::Dhi}, {B::Na}, {B::Dhi}, {B::Na}};
    else if (tala == "Ektaal")
        t.matras = {{B::Dhin}, {B::Dhin}, {B::Dha, B::Ge}, {B::Ti, B::Ra, B::Ki, B::Ta}, {B::Tu}, {B::Na},
                    {B::Kat}, {B::Ta}, {B::Dha, B::Ge}, {B::Ti, B::Ra, B::Ki, B::Ta}, {B::Dhi}, {B::Na}};
    else if (tala == "Dadra")
        t.matras = {{B::Dha}, {B::Dhi}, {B::Na}, {B::Dha}, {B::Tu}, {B::Na}};
    return t;
}

Stroke strokeFor(Bol b) {
    switch (b) {
    case Bol::Dha: return {0, 0, .85f, .8f};
    case Bol::Dhin: case Bol::Dhi: return {1, 0, .8f, .75f};
    case Bol::Ta: case Bol::Na: return {0, -1, .8f, 0};
    case Bol::Tin: return {1, -1, .75f, 0};
    case Bol::Tun: case Bol::Tu: return {2, -1, .8f, 0};
    case Bol::Ti: case Bol::Te: case Bol::Ra: return {3, -1, .6f, 0};
    case Bol::Ki: case Bol::Ke: case Bol::Kat: return {-1, 1, 0, .65f};
    case Bol::Ge: return {-1, 0, 0, .8f};
    case Bol::Rest: break;
    }
    return {};
}

namespace {
void writeBol(Bol b, int at, LanePattern& dayan, LanePattern& bayan, float scale) {
    const Stroke s = strokeFor(b);
    if (s.dayan >= 0 && at < dayan.length) dayan.set(at, std::min(1.f, s.dayanVelocity * scale), uint8_t(s.dayan));
    if (s.bayan >= 0 && at < bayan.length) bayan.set(at, std::min(1.f, s.bayanVelocity * scale), uint8_t(s.bayan));
}
} // namespace

void writeTheka(const Theka& t, int laya, int stepsPerMatra, LanePattern& dayan, LanePattern& bayan, float velocity) {
    laya = std::max(1, laya);
    const int matras = int(t.matras.size());
    const int span = std::max(1, stepsPerMatra / laya); // steps per bol group
    for (int rep = 0; rep < laya; ++rep)
        for (int m = 0; m < matras; ++m) {
            const auto& group = t.matras[size_t(m)];
            const int base = (rep * matras + m) * span;
            const int count = int(group.size());
            for (int j = 0; j < count; ++j) {
                const int at = base + (j * span) / std::max(1, count);
                // Sam is the heaviest stroke of the cycle.
                const float accent = (rep == 0 && m == 0) ? 1.12f : 1.f;
                writeBol(group[size_t(j)], at, dayan, bayan, velocity / .85f * accent);
            }
        }
}

Tihai buildTihai(const std::vector<Bol>& phrase, int gap, int cycleSteps) {
    Tihai t;
    const int len = int(phrase.size());
    int last = len - 1;
    while (last > 0 && phrase[size_t(last)] == Bol::Rest) --last;
    const int span = 2 * (len + gap) + last;
    t.start = cycleSteps - span;
    for (int r = 0; r < 3; ++r)
        for (int j = 0; j < len; ++j) {
            if (phrase[size_t(j)] == Bol::Rest) continue;
            if (r == 2 && j > last) break;
            t.positions.push_back(t.start + r * (len + gap) + j);
            t.bols.push_back(phrase[size_t(j)]);
        }
    return t;
}

void writeBols(const std::vector<int>& positions, const std::vector<Bol>& bols,
               LanePattern& dayan, LanePattern& bayan, float velocity) {
    for (size_t i = 0; i < positions.size() && i < bols.size(); ++i)
        if (positions[i] >= 0) writeBol(bols[i], positions[i], dayan, bayan, velocity / .85f);
}

// ----- Delay awareness -----

std::array<float, kMaxSteps> echoMap(const LanePattern& p, const EchoSpec& e) {
    std::array<float, kMaxSteps> map{};
    const int n = std::clamp(p.length, 1, kMaxSteps);
    for (int i = 0; i < n; ++i) {
        const float v = p.steps[size_t(i)].velocity;
        if (v <= 0) continue;
        float level = v * e.send;
        for (int k = 1; k <= e.echoes; ++k) {
            const float at = float(i) + float(k) * e.delaySteps;
            const int step = int(std::lround(at));
            if (std::abs(at - float(step)) <= .25f) {
                auto& slot = map[size_t(((step % n) + n) % n)];
                slot = std::max(slot, level);
            }
            level *= e.feedback;
        }
    }
    return map;
}

void placeWithDelay(LanePattern& p, const std::vector<int>& candidates, int hits, float velocity,
                    const EchoSpec& e, DelayMode mode, uint32_t seed) {
    const int n = std::clamp(p.length, 1, kMaxSteps);
    int placed = 0;
    Rng rng(seed);
    for (int c : candidates) {
        if (placed >= hits) break;
        if (c < 0 || c >= n || p.steps[size_t(c)].on()) continue;
        if (mode == DelayMode::LeaveRoom) {
            const auto map = echoMap(p, e);
            if (map[size_t(c)] >= .25f) continue;
        } else if (mode == DelayMode::EchoCompletes) {
            // The first two bounces must land on empty steps so they are heard as part of the figure.
            bool clear = true;
            for (int k = 1; k <= 2 && clear; ++k) {
                const float at = float(c) + float(k) * e.delaySteps;
                const int step = (int(std::lround(at)) % n + n) % n;
                clear = !p.steps[size_t(step)].on();
            }
            if (!clear) continue;
        }
        p.set(c, velocity * (.9f + .1f * rng.uni()));
        ++placed;
    }
}
} // namespace optisynth::drum
