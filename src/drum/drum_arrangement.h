// Optidrummer patterns as saved with a patch and handed to the audio thread
// (request 231). Validation, a plain-text form for patch files, and a
// single-producer exchange like the Performance sequencer's.
#pragma once
#include "drum_machine.h"
#include <atomic>
#include <stdexcept>

namespace optisynth::drum {
constexpr int kMaxParts = 12, kMaxSongEntries = 64;

// The kit's own parts and song.
Arrangement factoryArrangement(const Kit&);
enum class Variation { GhostAnswers, InterlockingTops, DubThrows, Tihai };
bool varyPart(Part&, Variation, const std::vector<Role>&, const Cycle&, float delayBeats, uint32_t seed,
              const std::vector<bool>& audible = {});
// Throws std::invalid_argument for anything a patch file or editor must not produce.
void validate(const Arrangement&);
// Plain text, one record per line; only steps that differ from the default are written.
std::string arrangementText(const Arrangement&);
Arrangement parseArrangement(const std::string&); // throws std::invalid_argument
bool operator==(const Step&, const Step&);
bool operator==(const LanePattern&, const LanePattern&);
bool operator==(const Arrangement&, const Arrangement&);
const char* partLetter(int part); // "A" … "L"

// The message thread publishes complete arrangements; the audio thread takes the
// newest at a block boundary. Old copies are freed by publish() or collect(),
// never by the audio thread. Lights and playheads flow back through atomics.
class Exchange {
public:
    explicit Exchange(const Arrangement&);
    ~Exchange();
    Exchange(const Exchange&) = delete;
    Exchange& operator=(const Exchange&) = delete;
    void publish(const Arrangement&);       // message thread; validates
    void collect() noexcept;                // message thread
    const Arrangement& consume() noexcept;  // audio thread
    std::array<std::atomic<int>, kMaxLanes> steps{};      // step under the playhead, −1 stopped
    std::array<std::atomic<uint32_t>, kMaxLanes> hits{};  // hit counters for lane lights
    std::atomic<int> part{-1};
    std::atomic<bool> playing{false};
    std::atomic<int> lanes{0};
    // Pads in the editor: lane + 1 in the low byte of each request, velocity above.
    std::array<std::atomic<uint32_t>, 8> pads{};
    void pad(int lane, float velocity) noexcept;
private:
    Arrangement* current_;
    std::atomic<Arrangement*> pending_{nullptr}, retired_{nullptr};
    std::atomic<uint32_t> padIndex_{0};
};
} // namespace optisynth::drum
