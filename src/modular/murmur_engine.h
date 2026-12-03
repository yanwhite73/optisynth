#pragma once
// Murmur (requests 253-254): a narrow interface to the Ensemble Oscillator DSP (4ms/enosc, BSD-2).
// The firmware's easiglib types live in the global namespace (Float, Buffer, Math, Random, Data),
// so only murmur_engine.cpp includes them; nothing here exposes them to app code.
#include <memory>

namespace optisynth::murmur {

// Parameters as the firmware's Parameters struct holds them after Control's laws (src/control.hh).
struct EngineParameters {
    float balance=1,root=54,pitch=0,spread=0,detune=0;   // balance 1/16..16; root, pitch (MIDI note), spread, detune in semitones
    int modulationMode=0;float modulation=0;             // 0 Up (ONE), 1 All (TWO), 2 Down (THREE)
    int scaleGroup=0,scale=0;                            // 0 12TET, 1 Octave, 2 Free; scale 0..9
    int twistMode=0;float twist=0;                       // 0 Ramp (FEEDBACK), 1 Pulsar, 2 Crush
    int warpMode=0;float warp=0;                         // 0 Fold, 1 Cheby, 2 Segment
    int oscillators=16,stereoMode=0,freezeMode=1;        // split modes: 0 Alternate, 1 Low/high, 2 Lowest/rest
    float crossfade=.125f;
    bool freeze=false;
};

// Knob positions (0..1) with CV already added (rack 1.0 = 5 V = the firmware's full CV reading),
// as Control::Poll receives them. Engine::process applies Control's laws (src/control.hh, 1f38755).
struct Knobs {
    float root=.5f,pitch=.5f,spread=0,detune=0,balance=.5f,crossFm=0,twist=0,warp=0;
    float crossfade=-1;          // Balance's Shift function (crossfading); -1 = unchanged
    int scale=0;                 // Scale knob position 0..9 (the law's result)
    float pitchSemitones=0;      // Pitch jack, 1V/oct, in semitones (notes, glide, bend, knock drop)
    float spreadSemitones=0;     // Optisynth: added after the Spread law (FM ratio steps)
    int modulationMode=0,scaleGroup=0,twistMode=0,warpMode=0,oscillators=16,stereoMode=0,freezeMode=1;
    bool freeze=false;
};

class Engine {
public:
    static constexpr int kBlock=8;   // the firmware's block: 8 frames at 48 kHz
    Engine();                         // allocates; call off the audio thread
    ~Engine();
    Engine(const Engine&)=delete;Engine& operator=(const Engine&)=delete;
    // One firmware block. Output is the codec's full scale as +-1.
    void process(const EngineParameters& p,float* left,float* right) noexcept;
    // Applies Control's knob laws, then processes one block.
    void process(const Knobs& k,float* left,float* right) noexcept;
    static EngineParameters law(const Knobs& k) noexcept;
    float lowestPitch() const noexcept;   // the root oscillator's pitch in MIDI notes, after quantisation
private:
    struct Impl;
    Impl* impl;
};

} // namespace optisynth::murmur
