// Carillon (request 245): the SMR v5.1.1 tables, unchanged from upstream (third_party/4ms/smr, MIT).
#include "carillon_firmware.h"

#if defined(__clang__)
#pragma clang diagnostic ignored "-Weverything"
#endif
namespace optisynth::smr {
#include "../../third_party/4ms/smr/filter_coef.h"
#include "../../third_party/4ms/smr/exp_4096.h"
#include "../../third_party/4ms/smr/exp_1voct.h"
#include "../../third_party/4ms/smr/log_4096.h"
#include "../../third_party/4ms/smr/twopass_calibration.h"
} // namespace optisynth::smr
