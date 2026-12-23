#pragma once
#include <algorithm>
#include <cmath>

namespace purevisual {
// Message-thread-only lifetime and wall-clock timing; no audio callback access.
struct StartupOnce {
    bool shown=false;
    bool claim() noexcept { if(shown) return false; shown=true; return true; }
};
inline constexpr double startupDuration=5.0;
inline constexpr double bloodDuration=4.0;
inline constexpr int introFPS=30, introFrameCount=150, bloodFrameCount=120;
struct StartupFrame {
    int frameIndex=-1, bloodIndex=-1;
    bool active=false;
};
inline StartupFrame startupFrame(double seconds) noexcept {
    if(!std::isfinite(seconds)||seconds>=startupDuration) return {};
    const double t=std::max(0.0,seconds);
    const int index=std::min(int(t*introFPS),introFrameCount-1);
    return {index,index<bloodFrameCount?index:-1,true};
}
struct StartupTimeline {
    bool attempted=false,started=false;
    double startMs=0.0;
    void begin(StartupOnce& once,double nowMs) noexcept {
        if(attempted) return;
        attempted=true;started=once.claim();if(started)startMs=nowMs;
    }
    StartupFrame frame(double nowMs) const noexcept {
        return started?startupFrame((nowMs-startMs)*.001):StartupFrame{};
    }
};
}
