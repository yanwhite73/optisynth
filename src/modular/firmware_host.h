#pragma once
// Shared pieces for hosting unchanged Mutable firmware DSP in the 48 kHz rack (request 151).
#include "stmlib/dsp/sample_rate_converter.h"
#include "beads/dsp/sample_rate_conversion_filters.h"   // after the template it specialises

#include <cstdlib>
#include <memory>
#include <new>

namespace optisynth::firmware {
// Firmware DSP objects are globals, zeroed before Init(), and their constructors are empty.
// Allocate them the same way so no member starts as garbage.
template <class T> struct ZeroedDelete { void operator()(T* p) const { p->~T(); std::free(p); } };
template <class T> using Zeroed = std::unique_ptr<T, ZeroedDelete<T>>;
template <class T> Zeroed<T> makeZeroed() {
    void* memory = std::calloc(1, sizeof(T));
    if (!memory) throw std::bad_alloc();
    return Zeroed<T>(new (memory) T());
}

// 48 kHz rack <-> 32 kHz codec, two channels: up 2, down 3 and back, with stmlib's converter
// and Beads' 48-tap FIR tables (as Mala's Cold digital quality). HostBlock rack samples become
// 2/3 as many codec samples.
template <int HostBlock> struct Bridge32k {
    static_assert(HostBlock % 3 == 0, "48 kHz blocks must divide into 32 kHz blocks");
    static constexpr int CodecBlock = HostBlock * 2 / 3;
    stmlib::SampleRateConverter<stmlib::SRC_UP, 2, 48> up2[2];
    stmlib::SampleRateConverter<stmlib::SRC_DOWN, 3, 48> down3[2];
    stmlib::SampleRateConverter<stmlib::SRC_UP, 3, 48> up3[2];
    stmlib::SampleRateConverter<stmlib::SRC_DOWN, 2, 48> down2[2];
    void reset() { for (int c = 0; c < 2; ++c) { up2[c].Init(); down3[c].Init(); up3[c].Init(); down2[c].Init(); } }
    void down(const float* const host[2], float* const codec[2]) {
        for (int c = 0; c < 2; ++c) {
            float wide[2 * HostBlock];
            up2[c].Process(host[c], wide, HostBlock);
            down3[c].Process(wide, codec[c], 2 * HostBlock);
        }
    }
    void up(const float* const codec[2], float* const host[2]) {
        for (int c = 0; c < 2; ++c) {
            float wide[2 * HostBlock];
            up3[c].Process(codec[c], wide, CodecBlock);
            down2[c].Process(wide, host[c], 2 * HostBlock);
        }
    }
};
}  // namespace optisynth::firmware
