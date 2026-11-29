#pragma once
#include "runtime.h"
#include <memory>

// Weft: the open Plaits design (Mutable Instruments, MIT) hosted in the rack. Request 167.
namespace optisynth {
Panel macroOscillatorPanel();
void macroOscillatorPorts(ModuleType& type);
std::unique_ptr<AudioModule> makeMacroOscillator(const NodeSpec& node);
// Panel laws, shared with the card's value text.
// The root note set by Frequency for a range setting (ui.cc), before V/OCT and notes.
float macroOscillatorNote(float frequency, int range, float root);
// Attenuverter gain from the knob position, -1..1 (voice.cc ApplyModulations).
float macroOscillatorAmount(float knob);
// Firmware engine numbers 0..23: bank 0 is the eight 1.2 models (yellow LEDs),
// bank 1 the pitched models (green), bank 2 the noise and percussion models (red).
inline int macroOscillatorBank(int engine) { return engine < 0 ? 0 : engine > 23 ? 2 : engine / 8; }
const char* macroOscillatorModelName(int engine);
// kWeftActiveEngine holds the active firmware engine plus one (0 before the first block).
enum MacroOscillatorMeter { kWeftActiveEngine, kWeftTriggered };
}
