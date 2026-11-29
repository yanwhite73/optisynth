#pragma once
#include "runtime.h"
#include <memory>

// Aether: the open Elements design (Mutable Instruments, MIT) hosted in the rack. Request 165.
namespace optisynth {
Panel modalSynthPanel();
void modalSynthPorts(ModuleType& type);
std::unique_ptr<AudioModule> makeModalSynth(const NodeSpec& node);
// Panel laws, shared with the card's value text (cv_scaler.cc).
int modalSynthCoarse(float knob);                // semitones above the lowest note, 0..60
float modalSynthFine(float knob);                // semitones, knob -1..1
float modalSynthAmount(float knob, bool fm);     // attenuverter gain, knob -1..1
float modalSynthNote(float coarse, float fine);  // MIDI note at 0 V
enum ModalSynthMeter { kAetherGate, kAetherExciter, kAetherResonator };
}
