// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "LiarParams.h"
#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/vst/vsttypes.h"

namespace liar {
#ifdef LIAR_DEBUG
static const Steinberg::FUID kProcessorUID(0xD8D21B62, 0xB5E94D02, 0xA1B48687, 0x1BF954BC);
static const Steinberg::FUID kControllerUID(0xF156AC09, 0x4BC44F8B, 0x9AFDB62D, 0x98A1BB22);
constexpr const char* kName = "Debug Liar";
#else
static const Steinberg::FUID kProcessorUID(0x3695C0DA, 0xE7094A71, 0xBA082B70, 0x59016E49);
static const Steinberg::FUID kControllerUID(0xAC1BF51D, 0xF94C47C4, 0x8BED457A, 0xA0691F65);
constexpr const char* kName = "Liar";
#endif
constexpr const char* kVersion = "0.2.0";
} // namespace liar
