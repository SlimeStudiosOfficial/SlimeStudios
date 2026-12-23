#pragma once
#include <array>
#include <string_view>
namespace purepreset {
struct Value { std::string_view id; float raw; };
inline constexpr std::array<Value,18> referenceTone{{
    {"input",0.f},{"gain",.9f},{"boostGain",.65f},{"bass",4.f},{"mid",-4.f},
    {"treble",5.f},{"presence",.8f},{"depth",.45f},{"volume",.85f},{"output",-18.f},
    {"gateThreshold",-60.f},{"boost",1.f},{"bite",1.f},{"contour",0.f},{"preamp",0.f},
    {"cab",1.f},{"gate",1.f},{"scream",.6f}
}};
constexpr float value(std::string_view id) noexcept {
    for (const auto& p:referenceTone) if(p.id==id) return p.raw;
    return 0.f;
}
}
