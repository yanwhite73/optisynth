// WAV reading and writing for the drum machine (request 229). Preparation only:
// never call from the audio thread.
#pragma once
#include "drum_voice.h"
#include <functional>

namespace optisynth::drum {
// PCM 16, 24 or 32-bit, or 32-bit float; the first two channels are kept.
// Finds the strike onset and the peak after it. Returns nullptr on failure.
SamplePtr loadWav(const std::string& path, std::string* error = nullptr);
// 24-bit stereo at 48 kHz.
bool writeWav(const std::string& path, const std::vector<float>& left, const std::vector<float>& right);

// Resolves a library-relative sample name to a loaded buffer (kits use this).
using SampleLoader = std::function<SamplePtr(const std::string& name)>;
SampleSet sampleSet(const SampleLoader&, const std::vector<std::string>& names, int velocityLayers = 1);
} // namespace optisynth::drum
