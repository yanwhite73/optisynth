#include "spans_engine.h"
#include "firmware_host.h"
#include "stages/segment_generator.h"

#include <algorithm>
#include <cmath>

namespace optisynth {
namespace {
struct Generators {
    stages::SegmentGenerator channel[SpansEngine::columns];
    stmlib::HysteresisQuantizer2 quantizer[SpansEngine::columns];
};
}

struct SpansEngine::Board {
    firmware::Zeroed<Generators> dsp = firmware::makeZeroed<Generators>();
    uint32_t randomState = 0x21u;
    Layout layout{};
    std::array<int, columns> leader{};
    std::array<int, columns> length{};
    std::array<bool, columns> primeClock{};
    std::array<stmlib::GateFlags, columns> previous{};
};

SpansEngine::SpansEngine() : board(std::make_unique<Board>()) {
    for (int i = 0; i < columns; ++i) {
        board->dsp->quantizer[i].Init(13, 0.03f, false);
        board->dsp->channel[i].set_random_state(&board->randomState);
        board->dsp->channel[i].Init(&board->dsp->quantizer[i]);
    }
    configure(Layout{});
}
SpansEngine::~SpansEngine() = default;

void SpansEngine::configure(const Layout& layout) {
    for (int first = 0; first < columns;) {
        int end = first + 1;
        if (layout[first].gatePatched) {
            while (end < columns && !layout[end].gatePatched) ++end;
        }
        const int length = end - first;
        bool changed = board->length[first] != length;
        stages::segment::Configuration group[columns]{};
        for (int i = first; i < end; ++i) {
            const auto& c = layout[i];
            const auto& old = board->layout[i];
            changed |= c.type != old.type || c.loop != old.loop || c.gatePatched != old.gatePatched;
            if (c.gatePatched != old.gatePatched) board->previous[i] = stmlib::GATE_FLAG_LOW;
            group[i - first] = {static_cast<stages::segment::Type>(c.type), c.loop};
            board->leader[i] = first;
        }
        if (changed) {
            const auto& c = layout[first];
            board->primeClock[first] = length == 1 && c.gatePatched && c.loop && c.type == Type::ramp;
            auto& dsp = *board->dsp;
            if (layout[first].gatePatched) dsp.channel[first].Configure(true, group, length);
            else dsp.channel[first].ConfigureSingleSegment(false, group[0]);
            for (int i = first + 1; i < end; ++i) {
                dsp.channel[i].ConfigureSlave(i - first);
                board->length[i] = 0;
                board->primeClock[i] = false;
            }
        }
        board->length[first] = length;
        first = end;
    }
    board->layout = layout;
}

unsigned SpansEngine::process(const Controls& controls, const Gates& gates, Outputs& outputs) {
    auto& dsp = *board->dsp;
    for (int i = 0; i < columns; ++i) {
        const auto& c = controls[i];
        const int first = board->leader[i];
        // The board ADC stays just below full scale. At exactly 1 the slew-table index would be 512.
        dsp.channel[first].set_segment_parameters(i - first,
            std::clamp(c.slider + c.cv, -1.0f, 1.999995f),
            std::clamp(c.pot, 0.0f, std::nextafter(1.0f, 0.0f)));
    }
    unsigned active = 0;
    stages::SegmentGenerator::Output scratch[blockSize]{};
    for (int i = 0; i < columns; ++i) {
        stmlib::GateFlags flags[blockSize];
        for (int n = 0; n < blockSize; ++n) {
            board->previous[i] = stmlib::ExtractGateFlags(board->previous[i],
                board->layout[i].gatePatched && gates[i][n]);
            flags[n] = board->previous[i];
        }
        if (board->primeClock[i]) {
            // The Tides PLL needs a nonzero observation interval before its first rising edge.
            flags[0] &= stmlib::GATE_FLAG_HIGH;
            board->primeClock[i] = false;
        }
        // Follower generators replace value only. They need the leader's phase and segment.
        if (dsp.channel[i].Process(flags, scratch, blockSize)) active |= 1u << i;
        for (int n = 0; n < blockSize; ++n) outputs[i][n] = scratch[n].value;
    }
    return active;
}
} // namespace optisynth
