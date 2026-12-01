// Drum machine returns and dynamics (requests 224, 227–229): tempo delay with
// ping-pong and a dub feedback tone, an eight-line feedback delay network
// reverb, the rumble return, bus and master compression and a limiter.
// Our own DSP. prepare() allocates; process() never allocates.
#pragma once
#include "drum_dsp.h"

namespace optisynth::drum {

struct DelaySpec {
    float beats = .75f;        // dotted eighth
    float feedback = .45f;
    bool pingPong = true;
    float lowpass = 4500, highpass = 220; // tone inside the feedback loop
    float wow = .15f;          // slow time modulation, 0..1
    float level = 1;
    float toReverb = .15f;     // returns feed one another (dub)
};
struct ReverbSpec {
    float size = .6f;          // 0..1
    float decay = 2.f;         // T60 s
    float damping = .5f;       // 0 bright .. 1 dark
    float predelay = .015f;    // s
    float width = 1;
    float level = 1;
    float duck = 0;            // ducking by the sidechain source
};
struct RumbleSpec {
    bool on = false;
    float decay = 2.8f;
    float lowpass = 140;
    float level = 1;
    float duck = .85f;
    float drive = .3f;
};
struct CompSpec {
    float threshold = -12;     // dB
    float ratio = 2;
    float attack = 10, release = 150; // ms
    float makeup = 0;          // dB
    float mix = 1;             // parallel blend
};

class StereoDelay {
public:
    void prepare();
    void set(const DelaySpec&, float bpm);
    void process(const float* inL, const float* inR, float* outL, float* outR, int n) noexcept;
private:
    Delay left_, right_;
    Svf lowL_, lowR_;
    OnePole highL_, highR_;
    DelaySpec spec_;
    float target_ = 24000, time_ = 24000, lfo_ = 0;
};

class Reverb {
public:
    void prepare();
    void set(const ReverbSpec&);
    void process(const float* inL, const float* inR, float* outL, float* outR, int n) noexcept;
private:
    static constexpr int kLines = 8;
    std::array<Delay, kLines> lines_;
    std::array<Delay, 4> diffusers_;
    Delay predelayL_, predelayR_;
    std::array<float, kLines> length_{}, gain_{}, lowState_{};
    std::array<int, 4> diffuseLength_{};
    float lowCoef_ = .3f, predelay_ = 720, width_ = 1;
    std::array<float, 3> lfo_{};
};

class Rumble {
public:
    void prepare();
    void set(const RumbleSpec&);
    // Mono input from the lanes' rumble sends; adds the return to out.
    void process(const float* in, float* outL, float* outR, const float* duck, int n) noexcept;
private:
    Reverb verb_;
    Svf low1_, low2_;
    OnePole high_;
    RumbleSpec spec_;
};

class Compressor {
public:
    void set(const CompSpec&);
    void process(float* l, float* r, int n) noexcept;
    float reduction() const { return reductionDb_; }
private:
    CompSpec spec_;
    float env_ = 0, attack_ = 0, release_ = 0, makeup_ = 1, reductionDb_ = 0;
};

class Limiter {
public:
    void set(float ceilingDb, float releaseMs = 80);
    void process(float* l, float* r, int n) noexcept;
private:
    float ceiling_ = .9f, gain_ = 1, release_ = 0;
};
} // namespace optisynth::drum
