#pragma once
#include <cmath>
#include <algorithm>
#include <array>
namespace purevisual {
struct BeamPoint { float x,y; };
inline constexpr BeamPoint hand{520.f,145.f}, demonMouth{1434.f,157.f};
// Spread the existing six strands over the red figure, not a single mouth endpoint.
inline constexpr std::array<BeamPoint,6> demonTargets{{
    {1280.f,65.f},{1380.f,95.f},{1420.f,168.f},
    {1320.f,220.f},{1370.f,286.f},{1335.f,365.f}
}};
inline BeamPoint divineBeam(float t,int strand,float phase,float energy) noexcept {
    t=std::clamp(t,0.f,1.f);
    const int lane=std::clamp(strand,0,5);
    const auto target=demonTargets[static_cast<std::size_t>(lane)];
    if(t==0.f)return hand;
    if(t==1.f)return target;
    const float arc=std::sin(t*3.14159265358979323846f);
    const float wave=arc*std::clamp(energy,0.f,1.f);
    return {hand.x+(target.x-hand.x)*t+std::sin(t*22.f-phase*3.f+lane*1.7f)*18.f*wave,
            hand.y+(target.y-hand.y)*t+(-36.f+22.f*lane)*arc
                +std::sin(t*27.f-phase*4.f+lane*1.4f)*(15.f+2.f*lane)*wave};
}
inline BeamPoint redExtraction(float t,int particle) noexcept {
    t=std::clamp(t,0.f,1.f);
    const float arc=std::sin(t*3.14159265358979323846f);
    return {1450.f+(demonMouth.x-1450.f)*t-93.f*arc+std::sin(particle*2.4f+t*8.f)*21.f*arc,
            400.f+(demonMouth.y-400.f)*t};
}
}
