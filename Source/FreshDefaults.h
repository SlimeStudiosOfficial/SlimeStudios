#pragma once
#include "StartupPreset.h"

namespace purepreset {
// New instances use the physical midpoint of every continuous knob's range.
// The original reference tone, saved presets and host-restored state are unchanged.
constexpr float startupValue(std::string_view id) noexcept {
    if (id=="input") return -3.f;         // midpoint of -24..+18 dB
    if (id=="output") return -12.f;       // midpoint of -30..+6 dB
    if (id=="gateThreshold") return -55.f;// midpoint of -90..-20 dB
    if (id=="bass" || id=="mid" || id=="treble") return 0.f;
    if (id=="gain" || id=="scream" || id=="boostGain" || id=="presence" ||
        id=="depth" || id=="volume") return .5f;
    return value(id);                    // retain existing switch defaults
}
}
