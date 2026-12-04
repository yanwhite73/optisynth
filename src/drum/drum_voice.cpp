#include "drum_voice.h"
#include "../modular/hand_drum_profiles.h"

namespace optisynth::drum {
namespace {
constexpr float kMixedDrive = .06f;
float t60Coef(float seconds) { return seconds <= 0 ? 0.f : std::exp(-6.9077553f / (kRate * seconds)); }
// Six square oscillators in the inharmonic ratios of the classic analogue
// metal circuit (205.3, 304.4, 369.6, 522.7, 540 and 800 Hz).
constexpr float kMetalRatios[6] = {1.f, 1.48271f, 1.80029f, 2.54603f, 2.63030f, 3.89674f};
float polyBlep(double t, double dt) {
    if (t < dt) { t /= dt; return float(t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return float(t * t + t + t + 1.0); }
    return 0.f;
}
double wrap(double x) { return x - std::floor(x); }

// Ideal circular membrane: (angular order m, Bessel zero j_mn).
struct MembraneMode { int m; float j; };
constexpr MembraneMode kMembrane[] = {
    {0, 2.4048f}, {1, 3.8317f}, {2, 5.1356f}, {0, 5.5201f}, {3, 6.3802f}, {1, 7.0156f}, {4, 7.5883f},
    {2, 8.4172f}, {0, 8.6537f}, {5, 8.7715f}, {3, 9.7610f}, {6, 9.9361f}, {1, 10.1735f}, {4, 11.0647f},
    {7, 11.0864f}, {2, 11.6198f}, {0, 11.7915f}, {8, 12.2251f}, {5, 12.3386f}, {3, 13.0152f}};
// First maximum of |J_m|, so a mode's shape peaks at 1 somewhere on the head.
constexpr float kBesselPeak[9] = {1.f, .5819f, .4865f, .4344f, .3997f, .3741f, .3541f, .3379f, .3244f};

struct Table {
    int count = 0;
    std::array<float, Voice::kModes> hz{}, t60{}, gain{};
    float noiseHz = 3000;
    void add(float h, float t, float g) {
        if (count >= Voice::kModes || h > 20000.f || g == 0.f) return;
        hz[size_t(count)] = h; t60[size_t(count)] = std::max(t, .004f); gain[size_t(count)] = g; ++count;
    }
};

Table buildModes(const ModalSpec& p, float velocity, Rng& rng) {
    Table t;
    const float f0 = midiHz(p.note);
    const float stretch = 1.f + .15f * std::clamp(p.inharmonic, 0.f, 1.f);
    const float damp = std::clamp(p.damping, 0.f, 1.f);
    auto ratioOf = [&](float r) { return std::pow(r, stretch); };
    auto decayOf = [&](float r, float base) { return base * std::pow(r, -1.5f * damp); };
    const float pos = std::clamp(p.position, 0.f, .98f);
    switch (p.body) {
    case Body::Membrane: {
        const float radius = .04f + .9f * pos;
        const float angle = .35f * rng.bi(); // strike angle varies from hit to hit
        for (const auto& mode : kMembrane) {
            const float r = ratioOf(mode.j / kMembrane[0].j);
            const float shape = float(besselJ(mode.m, double(mode.j * radius))) / kBesselPeak[mode.m];
            const float g = shape * std::cos(float(mode.m) * angle) / std::sqrt(r);
            t.add(f0 * r, decayOf(r, p.decay), g);
        }
        t.noiseHz = 1500 + 4000 * p.hardness;
        break;
    }
    case Body::Tabla: {
        static constexpr float gains[5][8] = {
            {.18f, 1, .75f, .45f, .3f, .18f, .1f, .06f}, {.55f, .95f, .7f, .35f, .2f, .12f, .06f, .04f},
            {1, .35f, .15f, .08f, .05f, .03f, .02f, .01f}, {.5f, .6f, .5f, .4f, .3f, .2f, .15f, .1f},
            {.2f, .5f, .6f, .6f, .5f, .4f, .3f, .2f}};
        static constexpr float decays[3][8] = {
            {.25f, 1, .9f, .7f, .55f, .4f, .3f, .25f}, {.8f, 1, .8f, .6f, .45f, .35f, .3f, .25f},
            {1, .7f, .5f, .4f, .3f, .3f, .25f, .2f}};
        const int s = std::clamp(p.stroke, 0, 4);
        for (int k = 0; k < 8; ++k) {
            const float r = float(k + 1) * (1.f + .003f * float(k) * (1 + 3 * p.inharmonic));
            const float base = s >= 3 ? (s == 3 ? .05f : .09f) : p.decay * decays[s][k];
            t.add(f0 * r, base, gains[s][k] * (k % 2 ? -1.f : 1.f));
        }
        // Weak inharmonic membrane residue outside the loaded patch.
        t.add(f0 * 2.61f, p.decay * .2f, .05f);
        t.add(f0 * 3.73f, p.decay * .15f, .04f);
        t.noiseHz = s >= 3 ? 2500.f : 4500.f;
        break;
    }
    case Body::Bayan: {
        static constexpr float ratios[7] = {1, 1.5f, 1.98f, 2.44f, 2.9f, 3.4f, 3.95f};
        static constexpr float gains[7] = {1, .45f, .3f, .15f, .1f, .06f, .04f};
        static constexpr float decays[7] = {1, .6f, .45f, .3f, .25f, .2f, .15f};
        const bool closed = p.stroke == 1;
        for (int k = 0; k < 7; ++k)
            t.add(f0 * ratioOf(ratios[k]), closed ? .07f : p.decay * decays[k], gains[k] * (k % 2 ? -1.f : 1.f));
        t.noiseHz = closed ? 900.f : 1800.f;
        break;
    }
    case Body::Bar: {
        static constexpr float ratios[6] = {1, 2.756f, 5.404f, 8.933f, 13.345f, 18.638f};
        for (int k = 0; k < 6; ++k) {
            const bool symmetric = k % 2 == 0;
            const float g = (symmetric ? (1 - .5f * pos) : pos) / (1 + .6f * float(k));
            t.add(f0 * ratioOf(ratios[k]), decayOf(ratios[k], p.decay), g * (k % 2 ? -1.f : 1.f));
        }
        t.noiseHz = 3500;
        break;
    }
    case Body::Wood: {
        static constexpr float ratios[6] = {1, 1.73f, 2.41f, 3.3f, 4.1f, 5.2f};
        static constexpr float gains[6] = {1, .6f, .45f, .3f, .2f, .1f};
        for (int k = 0; k < 6; ++k)
            t.add(f0 * ratioOf(ratios[k]), decayOf(ratios[k], p.decay), gains[k] * (1 + .3f * pos * float(k % 2)));
        t.noiseHz = 4000;
        break;
    }
    case Body::Bell: {
        static constexpr float ratios[12] = {.5f, 1, 1.183f, 1.506f, 2, 2.514f, 2.662f, 3.011f, 4.166f, 5.433f, 6.796f, 8.215f};
        static constexpr float gains[12] = {.6f, 1, .8f, .45f, .7f, .4f, .35f, .3f, .25f, .18f, .12f, .08f};
        for (int k = 0; k < 12; ++k) {
            const float r = ratioOf(ratios[k]);
            const float g = gains[k] * (k >= 4 ? .5f + pos : 1.f);
            t.add(f0 * r, (k == 0 ? 1.6f : 1.f) * decayOf(std::max(r, 1.f), p.decay), g * (k % 2 ? -1.f : 1.f));
        }
        t.noiseHz = 5000;
        break;
    }
    case Body::Plate: {
        struct Pair { float r, g; };
        std::array<Pair, 25> pairs{};
        const float x = .21f + .5f * pos, y = .33f + .3f * pos;
        int n = 0;
        for (int a = 1; a <= 5; ++a)
            for (int b = 1; b <= 5; ++b) {
                const float f = float(a * a) + float(b * b) / 1.87f;
                pairs[size_t(n++)] = {f / (1.f + 1.f / 1.87f), std::sin(float(a) * kPi * x) * std::sin(float(b) * kPi * y)};
            }
        std::sort(pairs.begin(), pairs.end(), [](const Pair& l, const Pair& r) { return l.r < r.r; });
        for (const auto& q : pairs) t.add(f0 * ratioOf(q.r), decayOf(q.r, p.decay), q.g / std::sqrt(q.r));
        t.noiseHz = 6000;
        break;
    }
    case Body::Vessel: {
        static constexpr float shell[7] = {1, 1.47f, 2.09f, 2.56f, 3.21f, 3.93f, 4.7f};
        const int s = std::clamp(p.stroke, 0, 2);
        const float helm = s == 1 ? .1f : s == 0 ? 1.f : .8f;
        const float shellGain = s == 0 ? .12f : s == 1 ? 1.f : .6f;
        t.add(f0, p.decay, helm);
        const float shellHz = f0 * 4.3f;
        for (int k = 0; k < 7; ++k)
            t.add(shellHz * ratioOf(shell[k]), decayOf(shell[k], p.decay * .45f),
                  shellGain / (1 + .45f * float(k)) * (k % 2 ? -1.f : 1.f));
        t.noiseHz = s == 0 ? 700.f : 3500.f;
        break;
    }
    case Body::Metal: {
        // Dense and widely spread, so rides and hats wash rather than ring as a chord.
        Rng fixed(4049);
        for (int k = 0; k < Voice::kModes; ++k) {
            const float r = 1.f + 8.f * std::pow(float(k) / float(Voice::kModes - 1), 1.4f) + .08f * fixed.bi();
            const float g = (.6f + .4f * fixed.uni()) / (1 + .1f * float(k)) * (fixed.uni() < .5f ? -1.f : 1.f);
            t.add(f0 * r, decayOf(r, p.decay), g);
        }
        t.noiseHz = 8000;
        break;
    }
    case Body::Frame:
    case Body::Pakhawaj: {
        using namespace optisynth::handdrum;
        const int stroke = std::clamp(p.stroke, 0, 4);
        const int dyn = velocity < .45f ? 0 : velocity < .8f ? 1 : 2;
        const int zone = pos > .5f ? 1 : 0;
        const int index = p.body == Body::Frame ? stroke * 6 + zone * 3 + dyn : 30 + stroke * 3 + dyn;
        const auto& fit = fits[index];
        const float shift = std::exp2((p.note - 48.f) / 12.f);
        for (const auto& pole : fit.poles)
            t.add(pole.hz * shift, pole.tau * 6.9077553f * std::max(p.decay, .05f), pole.gain);
        const float sum = fit.contact[0] + fit.contact[1] + fit.contact[2] + 1e-6f;
        t.noiseHz = (700 * fit.contact[0] + 2600 * fit.contact[1] + 7000 * fit.contact[2]) / sum;
        break;
    }
    }
    // Equal-energy normalisation keeps levels comparable between bodies.
    float energy = 0;
    for (int k = 0; k < t.count; ++k) energy += t.gain[size_t(k)] * t.gain[size_t(k)];
    const float norm = energy > 0 ? 1.f / std::sqrt(energy) : 0.f;
    for (int k = 0; k < t.count; ++k) t.gain[size_t(k)] *= norm;
    return t;
}
// A cloud of hits in a window: the first at once and loudest, the rest denser
// near the start and fading, as when seeds settle in a shaken gourd.
template <size_t N>
int scheduleCloud(Rng& rng, int extra, float spreadMs, std::array<int, N>& at, std::array<float, N>& gain) {
    const int count = std::clamp(extra, 0, int(N) - 1) + 1;
    at[0] = 0; gain[0] = 1;
    const float window = std::max(spreadMs, 1.f) * kRate / 1000.f;
    for (int j = 1; j < count; ++j) {
        const float u = rng.uni();
        at[size_t(j)] = std::max(1, int(window * std::pow(u, 1.5f)));
        gain[size_t(j)] = (.35f + .65f * rng.uni()) * (1.f - .55f * u);
    }
    for (int i = 2; i < count; ++i) { // insertion sort by time
        const int t = at[size_t(i)]; const float g = gain[size_t(i)];
        int j = i - 1;
        while (j >= 1 && at[size_t(j)] > t) { at[size_t(j + 1)] = at[size_t(j)]; gain[size_t(j + 1)] = gain[size_t(j)]; --j; }
        at[size_t(j + 1)] = t; gain[size_t(j + 1)] = g;
    }
    return count;
}
} // namespace

const char* sourceName(Source s) {
    switch (s) {
    case Source::Off: return "Off";
    case Source::Synth: return "Synth";
    case Source::Sample: return "Sample";
    case Source::Modal: return "Modal";
    case Source::Mixed: return "Mixed";
    }
    return "?";
}
const char* bodyName(Body b) {
    static constexpr const char* names[] = {"Membrane", "Tabla", "Bayan", "Bar", "Wood", "Bell",
                                            "Plate", "Vessel", "Metal", "Frame drum", "Pakhawaj"};
    return names[size_t(b)];
}

const SampleBuffer* SampleSet::choose(float velocity, uint32_t roundRobin) const {
    if (files.empty()) return nullptr;
    const int layers = std::clamp(velocityLayers, 1, int(files.size()));
    const int perLayer = std::max(1, int(files.size()) / layers);
    const int layer = std::clamp(int(velocity * float(layers)), 0, layers - 1);
    const size_t index = size_t(layer * perLayer) + size_t(roundRobin % uint32_t(perLayer));
    return files[std::min(index, files.size() - 1)].get();
}

float Voice::SampleState::readL(double pos) const {
    const auto& d = buffer->leftChannel();
    const size_t i = size_t(pos);
    const float f = float(pos - double(i));
    const float xm1 = d[i - 1], x0 = d[i], x1 = d[i + 1], x2 = d[i + 2];
    const float c1 = .5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.f * x1 - .5f * x2;
    const float c3 = .5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}
float Voice::SampleState::readR(double pos) const {
    const auto& d = buffer->rightChannel();
    const size_t i = size_t(pos);
    const float f = float(pos - double(i));
    const float xm1 = d[i - 1], x0 = d[i], x1 = d[i + 1], x2 = d[i + 2];
    const float c1 = .5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.f * x1 - .5f * x2;
    const float c3 = .5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

void Voice::ModalState::retune() noexcept {
    const float factor = pitch * std::exp2(glide / 12.f);
    for (int k = 0; k < count; ++k)
        modes[size_t(k)].tune(hz[size_t(k)] * factor, tau[size_t(k)]);
}

void Voice::trigger(const VoiceSpec& spec, const Macros& m, const Hit& hit) noexcept {
    rng_ = Rng(hit.seed);
    const float v = std::clamp(hit.velocity, 0.f, 1.f);
    const float var = std::clamp(hit.variation, 0.f, 1.f);
    const float decayScale = std::exp2(2.f * std::clamp(m.decay, -1.f, 1.f));
    const float tone = std::clamp(m.tone, -1.f, 1.f), snap = std::clamp(m.snap, -1.f, 1.f);
    const float blend = std::clamp(m.blend, -1.f, 1.f);
    const float tune = std::clamp(m.tune, -24.f, 24.f) + hit.tune + var * .08f * rng_.bi();
    const float bright = std::exp2(2.f * tone) * (1.f + var * .2f * rng_.bi());
    gain_ = spec.level * ((1.f - spec.velocitySense) + spec.velocitySense * std::pow(v, 1.5f))
          * dbGain(var * 1.5f * rng_.bi());
    drive_ = std::clamp(spec.drive + m.drive, 0.f, 1.f);
    const float angle = (std::clamp(hit.pan, -1.f, 1.f) + 1.f) * kPi * .25f;
    panL_ = std::cos(angle) * 1.41421356f; panR_ = std::sin(angle) * 1.41421356f;
    bool any = false;
    for (size_t i = 0; i < layers_.size(); ++i) {
        const auto& ls = spec.layers[i];
        auto& layer = layers_[i];
        layer.source = ls.source;
        layer.done = ls.source == Source::Off;
        float level = ls.level;
        if (i == kBody) level *= blend > 0 ? 1.f - .7f * blend : 1.f - .2f * blend;
        if (i == kAir) level *= 1.f + (blend > 0 ? blend : .85f * blend);
        if (i == kTransient) level *= std::max(.1f, 1.f + .6f * snap);
        layer.level = level;
        switch (ls.source) {
        case Source::Off: break;
        case Source::Synth: {
            SynthSpec s = ls.synth;
            s.note += tune; s.decay *= decayScale; s.noiseDecay *= decayScale;
            s.cutoff *= bright; s.pitchEnv *= std::exp2(snap); s.click *= std::max(0.f, 1.f + snap);
            s.fmIndex *= std::exp2(1.5f * tone); // Tone also deepens FM, so drifting Tone shifts the blip
            startSynth(layer, s, v);
            break;
        }
        case Source::Sample: {
            SampleShape s(ls.sample);
            s.tune += tune;
            if (s.decay > 0) s.decay *= decayScale;
            else if (m.decay < 0) s.decay = 1.5f * decayScale;
            if (tone < 0) s.cutoff = std::min(s.cutoff, 20000.f * bright);
            else if (s.cutoff < 19000.f) s.cutoff *= bright;
            if (snap < 0) { s.attack += -snap * 6.f; s.start += -snap * 3.f; }
            startSample(layer.sample, ls.sample.set, s, v, hit.roundRobin, var * rng_.uni() * 1.5f);
            layer.done = layer.sample.done;
            break;
        }
        case Source::Modal:
        case Source::Mixed: {
            ModalSpec mo = ls.modal;
            mo.note += tune; mo.decay *= decayScale;
            mo.hardness = std::clamp(mo.hardness + .35f * tone + .25f * snap + var * .1f * rng_.bi(), 0.f, 1.f);
            mo.damping = std::clamp(mo.damping - .3f * tone, 0.f, 1.f);
            mo.position = std::clamp(mo.position + var * .12f * rng_.bi(), 0.f, .98f);
            mo.noise *= std::max(0.f, 1.f + snap);
            SampleShape exciter(ls.sample);
            if (snap < 0) exciter.attack += -snap * 4.f;
            startModal(layer, mo, ls.sample.set, exciter, v, hit.roundRobin, ls.source == Source::Mixed);
            break;
        }
        }
        any = any || !layer.done;
    }
    attackFrames_ = int(spec.attack * 48.f);
    holdFrames_ = int(spec.hold * 48.f);
    envCoef_ = spec.decay > 0 ? t60Coef(spec.decay * decayScale) : 1.f;
    env_ = 1; choke_ = 1; chokeCoef_ = 1; choking_ = false; age_ = 0;
    active_ = any;
}

void Voice::choke(float ms) noexcept {
    if (!active_) return;
    choking_ = true;
    chokeCoef_ = timeCoef(std::max(ms, .5f) * .001f / 4.f);
}

void Voice::startSynth(Layer& layer, const SynthSpec& p, float v) noexcept {
    auto& s = layer.synth;
    s.p = p;
    s.p.pitchEnv = p.pitchEnv * (.55f + .45f * v);
    s.phase = p.phase; s.fmPhase = 0; s.saw1 = 0;
    for (auto& ph : s.metal) ph = rng_.uni();
    s.pitchEnv = 1; s.pitchCoef = timeCoef(std::max(p.pitchTime, .0005f));
    s.ampEnv = p.attack > 0 ? 0.f : 1.f;
    s.attackStep = p.attack > 0 ? 1.f / (p.attack * kRate) : 1.f;
    s.ampCoef = t60Coef(std::max(p.decay, .002f));
    s.fmEnv = 1; s.fmCoef = t60Coef(std::max(p.fmDecay, .001f));
    s.noiseEnv = p.noiseShape == NoiseShape::Clap ? 1.f : 1.f;
    s.noiseCoef = p.noiseShape == NoiseShape::Linear ? 1.f / (std::max(p.noiseDecay, .001f) * kRate)
                                                      : t60Coef(std::max(p.noiseDecay, .001f));
    s.noiseAge = 0;
    s.scatterCount = p.noiseShape == NoiseShape::Scatter ? scheduleCloud(rng_, p.scatter, p.spread, s.scatterAt, s.scatterGain) : 0;
    s.scatterNext = 1;
    s.filterEnvValue = 1; s.filterCoef = timeCoef(std::max(p.filterTime, .001f));
    s.filter.reset(); s.filter.set(p.cutoff * std::exp2(p.filterEnv), p.resonance);
    s.clickEnv = p.click * (.5f + .5f * v);
    s.clickFilter.reset(); s.clickFilter.set(2600, .9f);
    layer.done = false;
}

void Voice::renderSynth(SynthState& s, float* out, int n) noexcept {
    const auto& p = s.p;
    if (p.filterEnv != 0) {
        s.filter.set(p.cutoff * std::exp2(p.filterEnv * s.filterEnvValue), p.resonance);
        s.filterEnvValue *= std::pow(s.filterCoef, float(n));
    }
    const float baseHz = midiHz(p.note);
    const bool attacking = s.ampEnv < 1.f && s.attackStep < 1.f;
    bool stillAttacking = attacking;
    static constexpr int clapOnsets[4] = {0, 400, 830, 1310};
    const float clapCoef = t60Coef(.012f);
    const float clickCoef = timeCoef(.0006f);
    for (int i = 0; i < n; ++i) {
        const float hz = baseHz * std::exp2(p.pitchEnv * s.pitchEnv * (1.f / 12.f));
        s.pitchEnv *= s.pitchCoef;
        if (stillAttacking) {
            s.ampEnv += s.attackStep;
            if (s.ampEnv >= 1.f) { s.ampEnv = 1.f; stillAttacking = false; s.attackStep = 1.f; }
        } else {
            s.ampEnv *= s.ampCoef;
        }
        const double inc = double(hz) / double(kRate);
        float osc = 0;
        switch (p.wave) {
        case Wave::Sine: {
            float mod = 0;
            if (p.fmIndex > 0) {
                mod = p.fmIndex * s.fmEnv * std::sin(kTwoPi * float(s.fmPhase));
                s.fmPhase = wrap(s.fmPhase + inc * double(p.fmRatio));
                s.fmEnv *= s.fmCoef;
            }
            osc = std::sin(kTwoPi * float(s.phase) + mod);
            break;
        }
        case Wave::Triangle:
            osc = 1.f - 4.f * std::abs(float(wrap(s.phase + .25)) - .5f);
            break;
        case Wave::Saw:
            osc = 2.f * float(s.phase) - 1.f - polyBlep(s.phase, inc);
            break;
        case Wave::Metal: {
            float sum = 0;
            for (size_t k = 0; k < 6; ++k) {
                const double dt = inc * double(kMetalRatios[k]);
                double& ph = s.metal[k];
                float sq = ph < .5 ? 1.f : -1.f;
                sq += polyBlep(ph, dt);
                sq -= polyBlep(wrap(ph + .5), dt);
                sum += sq;
                ph = wrap(ph + dt);
            }
            osc = sum * (1.f / 6.f);
            break;
        }
        }
        s.phase = wrap(s.phase + inc);
        float noise = 0;
        if (p.noise > 0) {
            switch (p.noiseShape) {
            case NoiseShape::Exp: s.noiseEnv *= s.noiseCoef; break;
            case NoiseShape::Linear: s.noiseEnv = std::max(0.f, s.noiseEnv - s.noiseCoef); break;
            case NoiseShape::Scatter:
                while (s.scatterNext < s.scatterCount && s.noiseAge >= s.scatterAt[size_t(s.scatterNext)]) {
                    s.noiseEnv = std::max(s.noiseEnv, s.scatterGain[size_t(s.scatterNext)]);
                    ++s.scatterNext;
                }
                s.noiseEnv *= s.noiseCoef;
                break;
            case NoiseShape::Clap: {
                // Four hand contacts about 8–9 ms apart, then the room tail.
                bool onset = false;
                for (int k = 1; k < 4; ++k) onset = onset || s.noiseAge == clapOnsets[k];
                if (onset) s.noiseEnv = 1.f;
                s.noiseEnv *= s.noiseAge < clapOnsets[3] ? clapCoef : s.noiseCoef;
                break;
            }
            }
            noise = rng_.bi() * s.noiseEnv * p.noise;
            ++s.noiseAge;
        }
        float sig;
        osc *= p.oscillator;
        if (p.filterOscillator) {
            sig = pick(s.filter.tick(osc * s.ampEnv + noise), p.filter);
        } else {
            sig = osc * s.ampEnv;
            if (p.noise > 0) sig += pick(s.filter.tick(noise), p.filter);
        }
        if (s.clickEnv > 1e-4f) {
            sig += s.clickFilter.tick(rng_.bi()).band * s.clickEnv * 2.5f;
            s.clickEnv *= clickCoef;
        }
        out[i] += sig * p.level;
    }
    if (!stillAttacking) s.attackStep = 1.f;
}

void Voice::startSample(SampleState& s, const SampleSet& set, const SampleShape& p, float v, uint32_t rr, float jitterMs) noexcept {
    s.buffer = set.choose(v, rr);
    s.done = true;
    if (!s.buffer || s.buffer->frames() < 8) return;
    const auto& b = *s.buffer;
    s.increment = b.rate / double(kRate) * double(std::exp2(p.tune / 12.f));
    s.reverse = p.reverse;
    const double start = double(b.onset) + double(p.start + jitterMs) * b.rate / 1000.0;
    s.position = p.reverse ? double(b.frames()) - 4.0 : std::clamp(start, 1.0, double(b.frames()) - 4.0);
    s.gain = p.level / std::max(b.peak, 1e-4f);
    s.fade = p.attack > 0 ? 0.f : 1.f;
    s.fadeStep = p.attack > 0 ? 1.f / (p.attack * 48.f) : 1.f;
    s.env = 1; s.envCoef = p.decay > 0 ? t60Coef(p.decay) : 1.f;
    s.lowOn = p.cutoff < 19000.f;
    if (s.lowOn) { s.lowL.reset(); s.lowR.reset(); s.lowL.set(p.cutoff, .707f); s.lowR.set(p.cutoff, .707f); }
    s.highOn = p.highpass > 10.f;
    if (s.highOn) { s.highL = {}; s.highR = {}; s.highL.setHz(p.highpass); s.highR.setHz(p.highpass); }
    s.done = false;
}

bool Voice::renderSample(SampleState& s, float* l, float* r, int n) noexcept {
    if (s.done) return false;
    const auto& b = *s.buffer;
    const double last = double(b.frames()) - 3.0;
    const bool stereo = b.stereo();
    for (int i = 0; i < n; ++i) {
        if (s.position < 1.0 || s.position >= last) { s.done = true; break; }
        float a = s.readL(s.position);
        float c = stereo ? s.readR(s.position) : a;
        const float g = s.gain * s.fade * s.env;
        if (s.fade < 1.f) s.fade = std::min(1.f, s.fade + s.fadeStep);
        s.env *= s.envCoef;
        if (s.lowOn) { a = s.lowL.tick(a).low; c = s.lowR.tick(c).low; }
        if (s.highOn) { a = s.highL.high(a); c = s.highR.high(c); }
        l[i] += a * g; r[i] += c * g;
        s.position += s.reverse ? -s.increment : s.increment;
    }
    if (s.env < 1e-5f) s.done = true;
    return !s.done;
}

void Voice::startModal(Layer& layer, const ModalSpec& p, const SampleSet& set, const SampleShape& exciter, float v, uint32_t rr, bool mixed) noexcept {
    auto& m = layer.modal;
    const Table table = buildModes(p, v, rng_);
    m.count = table.count;
    for (int k = 0; k < m.count; ++k) {
        m.hz[size_t(k)] = table.hz[size_t(k)];
        m.tau[size_t(k)] = table.t60[size_t(k)] / 6.9077553f;
        m.gain[size_t(k)] = table.gain[size_t(k)];
        m.modes[size_t(k)].x = m.modes[size_t(k)].y = 0;
    }
    const float h = std::clamp(p.hardness + (v - .7f) * .3f, 0.f, 1.f);
    m.contactLength = std::max(2, int(kRate * .00025f * std::pow(28.f, 1.f - h)));
    m.age = 0; m.firstActive = 0;
    m.strikes = scheduleCloud(rng_, p.scatter, p.spread, m.strikeAt, m.strikeGain);
    m.noise = p.noise * (.4f + .6f * v);
    m.noiseEnv = 1;
    m.noiseCoef = t60Coef(float(m.contactLength) / kRate * 2.f + .004f + .02f * (1.f - h));
    m.noiseFilter.reset();
    m.noiseFilter.set(std::min(table.noiseHz * (.6f + .8f * h), 16000.f), .9f);
    m.pitch = 1;
    m.glide = p.glide > 0 ? p.glide * (.4f + .6f * v) : p.glide;
    m.glideCoef = timeCoef(std::max(p.glideTime, .002f));
    m.retune();
    m.mixed = mixed;
    m.excite = p.excite; m.direct = mixed ? p.direct : 0.f;
    for (int k = 0; k < m.count; ++k) {
        auto& mode = m.modes[size_t(k)];
        // A recording is a broadband force: a constant input gain keeps a body excited by a
        // sample about as loud as the sample played dry (measured on claves, darbuka and bass drum).
        mode.drive = mixed ? m.gain[size_t(k)] * kMixedDrive : m.gain[size_t(k)];
    }
    m.exciter.done = true;
    m.exciter.buffer = nullptr;
    if (mixed) startSample(m.exciter, set, exciter, v, rr, 0);
    m.silence = 0;
    m.done = m.count == 0;
    layer.done = m.done;
}

bool Voice::renderModal(ModalState& m, float* out, int n) noexcept {
    if (m.done) return false;
    if (std::abs(m.glide) > .002f) {
        m.glide *= std::pow(m.glideCoef, float(n));
        m.retune();
    }
    float exL[kBlock] = {}, exR[kBlock] = {};
    const bool sampleExciter = m.mixed && !m.exciter.done;
    if (sampleExciter) renderSample(m.exciter, exL, exR, n);
    const bool noiseExciter = m.mixed && m.exciter.buffer == nullptr;
    for (int i = 0; i < n; ++i) {
        float force = 0;
        // Unit-area half-sine contacts; extra strikes also renew the contact noise.
        for (int j = m.firstActive; j < m.strikes && m.strikeAt[size_t(j)] <= m.age; ++j) {
            const int a = m.age - m.strikeAt[size_t(j)];
            if (a >= m.contactLength) { if (j == m.firstActive) ++m.firstActive; continue; }
            if (a == 0 && j > 0) m.noiseEnv = std::max(m.noiseEnv, m.strikeGain[size_t(j)]);
            const float t = (float(a) + .5f) / float(m.contactLength);
            force += m.strikeGain[size_t(j)] * 1.5707963f * std::sin(kPi * t) / float(m.contactLength);
        }
        ++m.age;
        float noise = 0;
        if (m.noiseEnv > 1e-5f) {
            noise = m.noiseFilter.tick(rng_.bi()).band * m.noiseEnv;
            m.noiseEnv *= m.noiseCoef;
        }
        float input = force;
        float dry = 0;
        if (m.mixed) {
            const float ex = .5f * (exL[i] + exR[i]);
            input = noiseExciter ? noise * 4.f : ex * m.excite;
            dry = ex * m.direct;
        }
        float body = 0;
        for (int k = 0; k < m.count; ++k) body += m.modes[size_t(k)].advance(input);
        out[i] += body * .8f + noise * m.noise + dry;
    }
    float energy = 0;
    for (int k = 0; k < m.count; ++k) energy += std::abs(m.modes[size_t(k)].x) + std::abs(m.modes[size_t(k)].y);
    if (energy < 2e-6f && m.age >= m.strikeAt[size_t(m.strikes - 1)] + m.contactLength && m.noiseEnv < 1e-4f
        && (m.exciter.done || !m.mixed))
        m.done = true;
    return !m.done;
}

void Voice::render(float* left, float* right, int frames) noexcept {
    if (!active_) return;
    frames = std::min(frames, kBlock);
    float mono[kBlock] = {}, sl[kBlock] = {}, sr[kBlock] = {};
    bool alive = false;
    for (auto& layer : layers_) {
        if (layer.done) continue;
        float a[kBlock] = {}, b[kBlock] = {};
        switch (layer.source) {
        case Source::Synth: {
            renderSynth(layer.synth, a, frames);
            const auto& s = layer.synth;
            const bool noiseDone = s.p.noise <= 0 || (s.noiseEnv < 1e-5f
                                   && (s.p.noiseShape != NoiseShape::Clap || s.noiseAge > 1400)
                                   && s.scatterNext >= s.scatterCount);
            layer.done = s.attackStep >= 1.f && s.ampEnv < 1e-5f && s.clickEnv < 1e-4f && noiseDone;
            for (int i = 0; i < frames; ++i) mono[i] += a[i] * layer.level;
            break;
        }
        case Source::Sample:
            layer.done = !renderSample(layer.sample, a, b, frames);
            for (int i = 0; i < frames; ++i) { sl[i] += a[i] * layer.level; sr[i] += b[i] * layer.level; }
            break;
        case Source::Modal:
        case Source::Mixed:
            layer.done = !renderModal(layer.modal, a, frames);
            for (int i = 0; i < frames; ++i) mono[i] += a[i] * layer.level;
            break;
        case Source::Off: layer.done = true; break;
        }
        alive = alive || !layer.done;
    }
    const float k = 1.f + 7.f * drive_;
    const float makeup = std::pow(k, -.7f);
    for (int i = 0; i < frames; ++i) {
        float e;
        if (age_ < attackFrames_) e = float(age_ + 1) / float(attackFrames_);
        else if (age_ < attackFrames_ + holdFrames_) e = 1.f;
        else { env_ *= envCoef_; e = env_; }
        if (choking_) choke_ *= chokeCoef_;
        const float g = gain_ * e * choke_;
        float l = (mono[i] + sl[i]) * g * panL_, r = (mono[i] + sr[i]) * g * panR_;
        if (drive_ > 0) { l = softClip(l * k) * makeup; r = softClip(r * k) * makeup; }
        left[i] += l; right[i] += r;
        ++age_;
    }
    if (!alive || env_ < 1e-5f || (choking_ && choke_ < 1e-4f)) active_ = false;
}
} // namespace optisynth::drum
