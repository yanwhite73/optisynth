#pragma once
#include "runtime.h"

namespace optisynth::estuary {
Panel definition();
void ports(ModuleType&);
std::unique_ptr<AudioModule> make(const NodeSpec&);
}
