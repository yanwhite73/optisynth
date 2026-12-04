// Drum machine voices (requests 224, 227–229): up to three layers (Body,
// Transient, Air), each a Synth, Sample, Modal or Mixed source, shaped by one
// amplitude envelope and six macros. Design: docs/architecture/DRUM_MACHINE.md §3.
//
// Real time: Voice::trigger and Voice::render never allocate, lock or touch
// files. Sample buffers are prepared off the audio thread and must outlive the
// kit that points at them.
#pragma once
#include "drum_dsp.h"
#include <memory>
#include <string>

namespace optisynth::drum {

struct SampleBuffer {
    std::string name;
    double rate = 48000;
    std::vector<float> left, right; // right is empty for mono files
    size_t onset = 0;               // first sample of the strike
    float peak = 1;                 // absolute peak after the onset
    // Imported rack strokes share the immutable decoded channels with the sample bank.
    std::shared_ptr<const std::vector<float>> sharedLeft, sharedRight;
    const std::vector<float>& leftChannel() const { return sharedLeft ? *sharedLeft : left; }
    const std::vector<float>& rightChannel() const { return sharedRight ? *sharedRight : right; }
    bool stereo() const { return !rightChannel().empty(); }
    size_t frames() const { return leftChannel().size(); }
};
using SamplePtr = std::shared_ptr<const SampleBuffer>;

// Files are ordered by velocity layer, then round robin within each layer.
struct SampleSet {
    std::vector<SamplePtr> files;
    int velocityLayers = 1;
    bool empty() const { return files.empty(); }
    const SampleBuffer* choose(float velocity, uint32_t roundRobin) const;
};

enum class Source : uint8_t { Off, Synth, Sample, Modal, Mixed };
enum class Wave : uint8_t { Sine, Triangle, Saw, Metal };
enum class NoiseShape : uint8_t { Exp, Linear, Clap, Scatter }; // Scatter: a cloud of short bursts
enum class Body : uint8_t {
    Membrane, // ideal circular membrane (kick, tom, frame-like)
    Tabla,    // harmonic loaded membrane, strokes: 0 na, 1 tin, 2 tun, 3 te, 4 tak
    Bayan,    // bass tabla, strokes: 0 ge (open), 1 ke (closed), 2 ge with meend
    Bar,      // free-free bar
    Wood,     // block, clave, log
    Bell,
    Plate,
    Vessel,   // udu/ghatam, strokes: 0 hole bass, 1 shell tap, 2 both
    Metal,    // dense inharmonic (hats, rides)
    Frame,    // measured frame drum, strokes: 0 bass, 1 open, 2 slap, 3 stopped, 4 fingers
    Pakhawaj, // measured pakhawaj, same stroke order
};
const char* sourceName(Source);
const char* bodyName(Body);

// All decays are T60 in seconds (time to fall by 60 dB).
struct SynthSpec {
    Wave wave = Wave::Sine;
    float note = 36, pitchEnv = 0, pitchTime = .03f; // semitones above note at the strike
    float attack = 0, decay = .3f, level = 1;
    float oscillator = 1;                             // oscillator level (0 = noise and click only)
    float phase = 0;                                  // start phase in cycles
    float fmRatio = 0, fmIndex = 0, fmDecay = .05f;
    float noise = 0, noiseDecay = .05f;
    NoiseShape noiseShape = NoiseShape::Exp;
    FilterMode filter = FilterMode::Band;
    float cutoff = 3000, resonance = .8f, filterEnv = 0, filterTime = .05f; // filterEnv in octaves
    bool filterOscillator = false;                    // route the oscillator through the filter
    float click = 0;                                  // beater click level
    int scatter = 0;                                  // Scatter: extra bursts (up to 15)
    float spread = 60;                                // Scatter: window in ms
};
struct SampleSpec {
    SampleSet set;
    float tune = 0;           // semitones
    float start = 0;          // ms after the detected onset
    float attack = 0;         // ms fade-in, softens the transient
    float decay = 0;          // T60, 0 = the file's own length
    float cutoff = 20000, highpass = 0;
    bool reverse = false;
    float level = 1;
};
struct ModalSpec {
    Body body = Body::Membrane;
    float note = 48;          // fundamental; for Frame and Pakhawaj 48 = as measured
    float decay = .6f;        // fundamental T60; for Frame and Pakhawaj a multiplier (1 = measured)
    float damping = .5f;      // higher modes die sooner
    float position = .3f;     // 0 centre .. 1 edge
    float hardness = .5f;     // contact time: soft hand to hard stick
    float glide = 0;          // semitones at the strike, relaxing to 0 (negative rises)
    float glideTime = .08f;
    float noise = .1f;        // contact noise
    float inharmonic = 0;     // stretches the partials
    int stroke = 0;
    float level = 1;
    float excite = 1, direct = .25f; // Mixed: the sample into the body, and dry
    int scatter = 0;          // extra strikes after the first (seeds, rattles, rolls), up to 15
    float spread = 60;        // window for the extra strikes, ms
};
struct LayerSpec {
    Source source = Source::Off;
    float level = 1;
    SynthSpec synth;
    SampleSpec sample; // Sample layers, and the exciter of Mixed layers
    ModalSpec modal;
};
enum LayerSlot { kBody = 0, kTransient = 1, kAir = 2 };
struct VoiceSpec {
    std::array<LayerSpec, 3> layers;
    float attack = 0, hold = 0; // ms
    float decay = 0;            // T60 s; 0 leaves the layers' own decays
    float level = 1;
    float velocitySense = .75f;
    float drive = 0;            // 0..1
};
// The six macros shared by every voice (−1..1, drive 0..1). Neutral at zero.
struct Macros {
    float tune = 0;  // semitones, −24..24
    float decay = 0, tone = 0, snap = 0, blend = 0, drive = 0;
};
struct Hit {
    float velocity = .8f;
    float tune = 0;          // semitones from the step
    float variation = 0;     // 0..1, per-hit timbre change
    uint32_t seed = 1;       // variation seed, from the lane and step
    uint32_t roundRobin = 0;
    float pan = 0;           // −1..1, this hit only (drift and spread)
};

class Voice {
public:
    void trigger(const VoiceSpec&, const Macros&, const Hit&) noexcept;
    void choke(float ms = 4) noexcept;
    bool active() const noexcept { return active_; }
    // Adds up to 64 frames into left/right.
    void render(float* left, float* right, int frames) noexcept;
    float age() const noexcept { return float(age_) / kRate; }
    static constexpr int kBlock = 64;
    static constexpr int kModes = 24;

private:
    struct SynthState {
        SynthSpec p;
        double phase = 0, fmPhase = 0;
        std::array<double, 6> metal{};
        float pitchEnv = 1, pitchCoef = 0, ampEnv = 0, ampCoef = 0, attackStep = 1;
        float fmEnv = 1, fmCoef = 0, noiseEnv = 1, noiseCoef = 0, filterEnvValue = 1, filterCoef = 0;
        float clickEnv = 0;
        int noiseAge = 0;
        std::array<int, 16> scatterAt{};
        std::array<float, 16> scatterGain{};
        int scatterCount = 0, scatterNext = 0;
        Svf filter, clickFilter;
        float saw1 = 0;
    };
    struct SampleState {
        const SampleBuffer* buffer = nullptr;
        double position = 0, increment = 1;
        float gain = 1, fade = 0, fadeStep = 1, env = 1, envCoef = 1;
        bool reverse = false;
        Svf lowL, lowR; OnePole highL, highR;
        bool lowOn = false, highOn = false;
        bool done = true;
        float readL(double pos) const;
        float readR(double pos) const;
    };
    struct ModalState {
        std::array<Mode, kModes> modes{};
        std::array<float, kModes> hz{}, tau{}, gain{};
        int count = 0;
        float pitch = 1, glide = 0, glideCoef = 0;
        int age = 0, contactLength = 1;
        std::array<int, 16> strikeAt{};    // sorted start times in samples
        std::array<float, 16> strikeGain{};
        int strikes = 1, firstActive = 0;
        float noise = 0, noiseEnv = 0, noiseCoef = 0;
        Svf noiseFilter;
        bool mixed = false;
        SampleState exciter;
        float excite = 1, direct = 0;
        float silence = 0;
        bool done = true;
        void retune() noexcept;
    };
    struct Layer {
        Source source = Source::Off;
        float level = 0;
        SynthState synth;
        SampleState sample;
        ModalState modal;
        bool done = true;
    };
    // SampleSpec without its file list, so a trigger copies nothing that allocates.
    struct SampleShape {
        float tune = 0, start = 0, attack = 0, decay = 0, cutoff = 20000, highpass = 0, level = 1;
        bool reverse = false;
        explicit SampleShape(const SampleSpec& s)
            : tune(s.tune), start(s.start), attack(s.attack), decay(s.decay), cutoff(s.cutoff),
              highpass(s.highpass), level(s.level), reverse(s.reverse) {}
    };
    void startSynth(Layer&, const SynthSpec&, float velocity) noexcept;
    void startSample(SampleState&, const SampleSet&, const SampleShape&, float velocity, uint32_t rr, float startJitterMs) noexcept;
    void startModal(Layer&, const ModalSpec&, const SampleSet&, const SampleShape&, float velocity, uint32_t rr, bool mixed) noexcept;
    void renderSynth(SynthState&, float* mono, int frames) noexcept;
    bool renderSample(SampleState&, float* l, float* r, int frames) noexcept;
    bool renderModal(ModalState&, float* mono, int frames) noexcept;

    std::array<Layer, 3> layers_{};
    Rng rng_{7};
    bool active_ = false;
    int age_ = 0, attackFrames_ = 0, holdFrames_ = 0;
    float gain_ = 1, env_ = 1, envCoef_ = 1, choke_ = 1, chokeCoef_ = 1;
    bool choking_ = false;
    float drive_ = 0;
    float panL_ = 1, panR_ = 1;
};
} // namespace optisynth::drum
