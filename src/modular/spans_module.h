#pragma once
#include "runtime.h"

namespace optisynth::spans {
Panel definition();
void ports(ModuleType&);
std::unique_ptr<AudioModule> make(const NodeSpec&);
}
