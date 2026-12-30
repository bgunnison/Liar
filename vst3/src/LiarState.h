// Copyright (c) 2026 Brian R. Gunnison. MIT License.
#pragma once
#include "LiarParams.h"
#include "base/source/fstreamer.h"

namespace liar {
constexpr uint32_t kStateMagic = 0x4C494152;
constexpr uint32_t kStateVersion = 2;
inline bool readState(Steinberg::IBStream* stream, Parameters& parameters) {
    if (!stream) return false;
    Steinberg::IBStreamer s(stream, kLittleEndian);
    Steinberg::uint32 magic=0, version=0;
    if (!s.readInt32u(magic) || !s.readInt32u(version) || magic != kStateMagic || (version!=1 && version!=kStateVersion)) return false;
    // Version 1 stores the unchanged original ID prefix. Initialize added controls explicitly.
    Parameters candidate=defaults();
    const uint32_t count=version==1 ? kLegacyParameterCount : kParameterCount;
    for (uint32_t id=0; id<count; ++id) {
        double value=0;
        if (!s.readDouble(value) || !std::isfinite(value) || value < 0.0 || value > 1.0) return false;
        candidate[id] = canonical(id,value);
    }
    parameters = candidate;
    return true;
}
inline bool writeState(Steinberg::IBStream* stream, const Parameters& parameters) {
    if (!stream) return false;
    Steinberg::IBStreamer s(stream, kLittleEndian);
    if (!s.writeInt32u(kStateMagic) || !s.writeInt32u(kStateVersion)) return false;
    for (double value : parameters) if (!s.writeDouble(value)) return false;
    return true;
}
} // namespace liar
