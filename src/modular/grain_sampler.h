// Grain sampler: a first-party granular source that plays a stereo recording (request 216).
// Contract: docs/architecture/GRAIN_SAMPLER.md. Research: docs/research/modules/SAMPLE_GRANULAR_ENGINE.md.
#pragma once
#include "runtime.h"
#include "sample.h"

namespace optisynth {
Panel grainSamplerPanel();
void grainSamplerPorts(ModuleType& type);
std::unique_ptr<AudioModule> makeGrainSampler(const NodeSpec& node,SamplePtr sample,int voice=0);
// Meters published in Controls::meters for the panel's waveform display.
enum GrainSamplerMeter { kGrainScan, kGrainActive, kGrainLastStart, kGrainEnvelope };
constexpr int kMaximumGrains=32;
// Spray knob (0..1) to seconds of random start offset: a square law up to 2 s.
inline float grainSpraySeconds(float knob){return 2.f*knob*knob;}
}
