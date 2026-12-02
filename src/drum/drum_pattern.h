// Drum machine patterns and generators (requests 224, 227–229).
// Design: docs/architecture/DRUM_MACHINE.md §4–5. Generators run on the editor
// or loader thread; they write ordinary steps that can then be edited.
#pragma once
#include "drum_dsp.h"
#include <string>
#include <vector>

namespace optisynth::drum {
constexpr int kMaxSteps = 64;
constexpr int kMaxLanes = 16;

enum class Role : uint8_t {
    Kick, Gallop, GhostKick, Clap, Rim, Hats, Ride, Shaker, Tom, Perc, Blip,
    Doum, Tak, Slap, Ghost, Bell, Dayan, Bayan, Other
};
const char* roleName(Role);

struct Step {
    float velocity = 0;       // 0 = no hit
    float probability = 1;
    float micro = 0;          // fraction of a step, −0.5..0.5
    uint8_t ratchet = 1;      // hits inside the step
    uint8_t artic = 0;        // articulation: hats 0 closed, 1 open, 2 pedal; strokes per lane
    uint8_t every = 0, of = 0;// condition: plays on loop `every` of each `of` loops (0 = always)
    bool fill = false;        // plays only while Fill is on
    float tune = 0;           // semitones
    float send = 0;           // extra delay send on this hit (a dub throw)
    // Parameter locks as macro offsets: tune (semitones), decay, tone, snap, blend, drive.
    std::array<float, 6> macro{};
    bool muted = false, lastRepeatSend = false, lockArtic = false;
    bool on() const { return velocity > 0 && !muted; }
};
// How a lane's pattern changes from loop to loop (request 230). Every value is a
// function of the song position, so playback stays repeatable at any block size.
struct Evolve {
    int rotateEvery = 0;          // loops between rotations (0 = off)
    int rotateBy = 1;             // steps per rotation
    float density = 0;            // 0..1: how thin the lane gets at the low point of its swell
    float densityPeriod = 16;     // cycles per swell
    float densityPhase = 0;       // 0..1; 0 starts thin
    int euclidMin = 0, euclidMax = 0; // live Euclid: the hit count moves between these (max 0 = off)
    float euclidPeriod = 16;      // cycles
    float euclidPhase = 0;
    float velocity = .7f, accent = .2f; // live Euclid hits on empty steps; accent on the first
    bool active() const { return rotateEvery > 0 || density > 0 || euclidMax > 0; }
};
enum HatArtic : uint8_t { kClosed = 0, kOpen = 1, kPedal = 2 };

struct LanePattern {
    int length = 16;
    float stepBeats = .25f;   // quarter notes per step (0.25 = sixteenths)
    float swing = -1;         // −1 follows the kit
    Evolve evolve;
    std::array<Step, kMaxSteps> steps{};
    void clear() { steps.fill(Step{}); }
    void set(int i, float velocity, uint8_t artic = 0) {
        if (i >= 0 && i < kMaxSteps) { steps[size_t(i)].velocity = velocity; steps[size_t(i)].artic = artic; }
    }
    int hits() const;
};

// A cycle defines strong and weak positions and a landing point: bars, odd
// meters or talas. Pulses are counted positions (beats, eighths or matras).
struct Cycle {
    std::string name;
    int pulses = 4;
    float pulseBeats = 1;          // quarter notes per pulse
    std::vector<int> groups;       // pulses per group, e.g. 2+2+3
    std::vector<std::string> marks;// per group: "x" sam, "0" khali, "2", "3" … tali
    float beats() const { return float(pulses) * pulseBeats; }
    int stepsAt(float stepBeats) const { return std::max(1, int(std::lround(beats() / stepBeats))); }
    bool groupStart(int pulse) const;
    bool khali(int pulse) const;   // inside a khali vibhag
    // 1 on the first pulse, 0.75 on other group starts, lower elsewhere.
    float strength(float pulsePosition) const;
};
Cycle fourFour();
Cycle sevenEight(); // 2+2+3
Cycle teentaal();   // 16 matras: 4+4+4+4, x 2 0 3
Cycle jhaptaal();   // 10 matras: 2+3+2+3, x 2 0 3
Cycle rupak();      // 7 matras: 3+2+2, the cycle starts on khali
Cycle ektaal();     // 12 matras: 2×6, x 0 2 0 3 4
Cycle dadra();      // 6 matras: 3+3, x 0

// Polymeter: steps until lanes of these lengths line up again.
int realignSteps(const std::vector<int>& lengths);

// Live Euclid hit count at a song position (beats).
int evolvedHits(const Evolve&, double beat, double cycleBeats);
// Density swell (0..1, 1 = all hits) at a song position.
float evolvedDensity(const Evolve&, double beat, double cycleBeats);

// ----- Generators -----
std::vector<bool> euclid(int hits, int steps, int rotate = 0);
void writeEuclid(LanePattern&, int hits, int rotate, float velocity, float accent = 0);

struct IdiomOptions {
    uint32_t seed = 1;
    float density = .5f;       // 0 sparse .. 1 busy
    float velocity = .9f;
};
// Role rules written in our own words from Yan's sets and his study notes.
LanePattern idiom(Role, const Cycle&, const IdiomOptions& = {});

enum class HatStyle { OffBeat, Sixteenths, Contour, Gallop };
// One lane with closed, open and pedal articulations; open hats are always
// followed by a closing hit within the cycle so they choke.
LanePattern hatGroup(const Cycle&, HatStyle, const IdiomOptions& = {});

// Organic strokes: doum on strong positions, tak on weak ones, ghosts between,
// with alternating hands (articulations 0 doum, 1 tak, 2 ghost).
LanePattern organicStrokes(const Cycle&, const IdiomOptions& = {});

// ----- Tala -----
enum class Bol : uint8_t { Rest, Dha, Dhin, Dhi, Ta, Na, Tin, Tun, Ti, Te, Ra, Ki, Ke, Kat, Ge, Tu };
const char* bolName(Bol);
struct Theka { std::string tala; std::vector<std::vector<Bol>> matras; };
Theka thekaFor(const std::string& tala);
// Dayan articulations: 0 na/ta, 1 tin, 2 tun, 3 te (closed), 4 rim tak.
// Bayan articulations: 0 ge, 1 ke (closed), 2 ge with meend.
struct Stroke { int dayan = -1, bayan = -1; float dayanVelocity = 0, bayanVelocity = 0; };
Stroke strokeFor(Bol);
// Writes the theka `laya` times per cycle (1 single, 2 double …) on lanes
// with `stepsPerMatra` steps per matra; several bols in one matra share it.
void writeTheka(const Theka&, int laya, int stepsPerMatra, LanePattern& dayan, LanePattern& bayan,
                float velocity = .85f);
// Bols in phrase order at one step each; the final stroke of the third
// repetition lands on sam (the first step of the next cycle).
struct Tihai { int start = 0; std::vector<int> positions; std::vector<Bol> bols; };
Tihai buildTihai(const std::vector<Bol>& phrase, int gap, int cycleSteps);
void writeBols(const std::vector<int>& positions, const std::vector<Bol>& bols,
               LanePattern& dayan, LanePattern& bayan, float velocity = .9f);

// ----- Delay awareness -----
struct EchoSpec {
    float delaySteps = 3;      // the delay time in this lane's steps (3 = dotted eighth at 16ths)
    float feedback = .45f;
    float send = .4f;
    int echoes = 6;
};
// Strongest echo level (relative to a full hit) landing on each step of a
// looping lane, from the hits already present.
std::array<float, kMaxSteps> echoMap(const LanePattern&, const EchoSpec&);
enum class DelayMode { Ignore, LeaveRoom, EchoCompletes };
// Adds `hits` hits chosen from `candidates` (positions in preference order):
// LeaveRoom skips steps where an echo above −12 dB lands; EchoCompletes places
// hits whose echoes fall on empty steps, so one hit and its bounces make the figure.
void placeWithDelay(LanePattern&, const std::vector<int>& candidates, int hits, float velocity,
                    const EchoSpec&, DelayMode, uint32_t seed);
} // namespace optisynth::drum
