// The drum machine instrument (requests 224, 227–229): a kit of up to 16 lanes,
// each with its own voice, pattern length and rate, played by a sample-accurate
// sequencer into four buses, three returns (delay, reverb, rumble) and a master.
// Design: docs/architecture/DRUM_MACHINE.md. This is phase P0: the engine and
// an offline renderer; the rack node and editor are phase P1.
#pragma once
#include "drum_fx.h"
#include "drum_pattern.h"
#include "drum_voice.h"

namespace optisynth::drum {

// Slow drift of a lane's sound (request 230): each macro and the pan move on
// their own phase of one period, so lanes shift against each other. Depths:
// tune in semitones, the others in macro units (−1..1).
struct Drift {
    std::array<float, 6> depth{};
    float pan = 0;
    float period = 8;          // cycles of the kit
    float phase = 0;           // 0..1
    float wander = 0;          // 0 a smooth sine .. 1 a smoothed random walk
    bool active() const {
        if (pan != 0) return true;
        for (float d : depth) if (d != 0) return true;
        return false;
    }
};
// A per-hit sequence with its own length: each hit takes the next entry, so the
// sound turns over against the rhythm (five timbres over seven steps repeat every 35 hits).
struct TimbreSequence {
    int length = 0;                                  // 0 = off, up to 16
    std::array<std::array<float, 6>, 16> macros{};   // macro offsets per entry
    std::array<int8_t, 16> artic{};                  // −1 keeps the step's articulation
    TimbreSequence() { artic.fill(-1); }
};

struct LaneSpec {
    std::string name;
    Role role = Role::Other;
    std::array<VoiceSpec, 4> voices{}; // one per articulation
    Macros macros;
    float level = .8f, pan = 0;        // linear level, pan −1..1
    float delaySend = 0, reverbSend = 0, rumbleSend = 0;
    int bus = 0;                       // 0 kicks, 1 tops, 2 perc, 3 organic
    bool mono = false;                 // a new hit chokes this lane's ringing voices
    int chokeGroup = 0;                // lanes sharing a group choke each other (0 none)
    float duck = 0;                    // ducked by the sidechain source, 0..1
    bool sidechain = false;            // this lane keys the ducking
    float variation = .3f;             // per-hit timbre change
    Drift drift;                       // slow movement of the sound (request 230)
    TimbreSequence timbre;             // per-hit sound sequence (request 230)
    float panSpread = 0;               // random pan per hit, 0..1
    bool muted = false;
};
struct Part {
    std::string name;
    std::array<LanePattern, kMaxLanes> lanes{};
};
struct SongEntry {
    int part = 0;
    int cycles = 1;
    bool fill = false;
};
struct Kit {
    std::string name;
    float bpm = 124, swing = .5f;      // swing 0.5 straight .. 0.75
    Cycle cycle = fourFour();
    std::vector<LaneSpec> lanes;
    std::vector<Part> parts;
    std::vector<SongEntry> song;
    DelaySpec delay;
    ReverbSpec reverb;
    RumbleSpec rumble;
    std::array<CompSpec, 4> buses{};
    CompSpec glue;
    float ceiling = -1;                // dB
    float master = 1;
    uint32_t seed = 1;
    double songBeats() const;
};

// The editable part of a kit, saved with the patch (request 231): its parts and song.
struct Arrangement {
    std::vector<Part> parts;           // 1–12 (A–L)
    std::vector<SongEntry> song;       // 1–64 entries
};
// The shared transport for one block (request 231). Tempo is constant within a block.
struct Transport {
    bool playing = false;
    double beat = 0;                   // quarter notes at the first frame
    double tempo = 120;
    int part = -1;                     // −1 loops the song; otherwise loops this part without resetting its lanes
};

// A played hit, for tests and the editor's lights.
struct HitEvent {
    int lane = 0;
    double beat = 0;                   // song position
    int part = 0;
    int step = 0;                      // index in the lane's pattern
    float velocity = 0;
    int artic = 0;
};

class Machine {
public:
    explicit Machine(Kit); // preparation: allocates
    // Offline: plays the kit's song once from the start, then its tails.
    void render(float* left, float* right, int frames) noexcept;
    // Live: follows the shared transport, looping the song or one part. Stopped, only tails play.
    void render(float* left, float* right, int frames, const Transport&) noexcept;
    // Patterns to play instead of the kit's own (nullptr = the kit's). The owner keeps it alive.
    void setArrangement(const Arrangement*) noexcept;
    // Live lane controls: level, mute and macros (audio thread, no allocation).
    void setLane(int lane, float level, bool muted, const Macros&) noexcept;
    void setMaster(float gain) noexcept { kit_.master = gain; }
    // A hit from a key or pad at a frame of the next render call.
    bool queueHit(int lane, float velocity, int frame) noexcept;
    int laneStep(int lane) const noexcept { return lane >= 0 && lane < kMaxLanes ? laneStep_[size_t(lane)] : -1; }
    uint32_t laneHits(int lane) const noexcept { return lane >= 0 && lane < kMaxLanes ? laneHits_[size_t(lane)] : 0; }
    int playingPart() const noexcept { return playingPart_; }
    bool songFinished() const noexcept { return finished_; }
    double position() const noexcept { return double(sample_) * double(kit_.bpm) / 60.0 / double(kRate); }
    const Kit& kit() const noexcept { return kit_; }
    // Offline inspection: hits are appended while set (not for real-time use).
    void recordHits(std::vector<HitEvent>* log) { log_ = log; }
    // Plays every lane in isolation as stems (offline): mask selects lanes; returns stay on.
    void setSolo(uint32_t laneMask) { solo_ = laneMask; }
    bool fill = false;                 // performance Fill, OR-ed with the song's fill flag
    // Highest master peak before the limiter so far (level calibration and meters).
    float masterPeak() const noexcept { return masterPeak_; }

private:
    struct Pending {
        int frame; int lane; float velocity; int artic; float tune; float send; uint32_t seed;
        double beat; std::array<float, 6> macro; float voiceSend = 0; bool lockArtic = false;
    };
    void schedule(double beat, int frames, double beatsPerSample, bool loop, int part) noexcept;
    void renderChunks(float* left, float* right, int frames, const Transport* transport) noexcept;
    void trigger(const Pending&) noexcept;
    void mixSegment(int from, int to) noexcept;
public:
    static float driftValue(const Drift&, double cycles, uint32_t target) noexcept;
private:

    Kit kit_;
    std::array<std::array<Voice, 4>, kMaxLanes> voices_{};
    std::array<uint32_t, kMaxLanes> roundRobin_{};
    std::array<uint32_t, kMaxLanes> hitCount_{}; // advances timbre sequences
    std::array<float, kMaxLanes> throw_{};
    std::array<std::array<float, 4>, kMaxLanes> voiceSend_{};
    std::array<int, kMaxLanes> throwHold_{};
    std::array<Pending, 256> pending_{};
    int pendingCount_ = 0;
    int64_t sample_ = 0; // offline clock: hits land on the same sample at any block size
    bool finished_ = false;
    const Arrangement* arrangement_ = nullptr;
    struct External { int lane; float velocity; int frame; };
    std::array<External, 32> external_{};
    int externalCount_ = 0;
    std::array<int, kMaxLanes> laneStep_{};
    std::array<uint32_t, kMaxLanes> laneHits_{};
    int playingPart_ = -1;
    double delayTempo_ = 0;
    float duckEnv_ = 0;
    int duckHold_ = 0;
    uint32_t solo_ = 0xffffffffu;
    float masterPeak_ = 0;
    std::vector<HitEvent>* log_ = nullptr;

    StereoDelay delay_;
    Reverb reverb_;
    Rumble rumble_;
    std::array<Compressor, 4> buses_{};
    Compressor glue_;
    Limiter limiter_;

    static constexpr int kChunk = 64;
    std::array<std::array<float, kChunk>, kMaxLanes> hitSendL_{}, hitSendR_{};
    std::array<std::array<float, kChunk>, kMaxLanes> laneL_{}, laneR_{};
    std::array<std::array<float, kChunk>, 4> busL_{}, busR_{};
    std::array<float, kChunk> delayL_{}, delayR_{}, verbL_{}, verbR_{}, rumbleIn_{}, duck_{};
};
} // namespace optisynth::drum
