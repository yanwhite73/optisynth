// Factory kits for the drum machine listening sketch (request 229). Each kit
// mixes the three engines: samples (CC0 one-shots from the Versilian Community
// Sample Library), synthesis and modal models, plus Mixed layers where a
// sample excites a modal body.
#pragma once
#include "drum_files.h"
#include "drum_machine.h"

namespace optisynth::drum {
std::vector<std::string> factoryKitNames();
// Unknown names return an empty kit. Missing samples leave their layers silent
// (Mixed layers fall back to a noise exciter), so kits still play.
Kit factoryKit(const std::string& name, const SampleLoader&);
// Every lane and articulation of a kit played alone at three velocities.
Kit voiceTour(const Kit&);
} // namespace optisynth::drum
