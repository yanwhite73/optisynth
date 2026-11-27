#pragma once
#include "runtime.h"
#include <memory>

// Halo: the open Rings design (Mutable Instruments, MIT) hosted in the rack. Request 151.
namespace optisynth {
Panel physicalResonatorPanel();
void physicalResonatorPorts(ModuleType& type);
std::unique_ptr<AudioModule> makePhysicalResonator(const NodeSpec& node);
// Panel laws, shared with the card's value text.
float physicalResonatorTranspose(float knob);   // semitones relative to 12 o'clock
float physicalResonatorAmount(float knob, bool fm);   // attenuverter gain, knob -1..1
enum PhysicalResonatorMeter { kHaloStrum, kHaloInternalExciter, kHaloActiveVoice };
}
