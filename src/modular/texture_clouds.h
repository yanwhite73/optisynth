#pragma once
#include "runtime.h"
#include <memory>

// Cumulus: the open Clouds design (Mutable Instruments, MIT) hosted in the rack. Request 151.
namespace optisynth {
Panel textureCloudsPanel();
void textureCloudsPorts(ModuleType& type);
std::unique_ptr<AudioModule> makeTextureClouds(const NodeSpec& node);
float textureCloudsPitch(float knob);   // semitones, the quantised pot law (lut_quantized_pitch)
enum TextureCloudsMeter { kCumulusLevel, kCumulusFrozen, kCumulusClipping };
}
