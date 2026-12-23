#pragma once
#include <algorithm>
#include <cmath>

namespace purevisual {
// Input full scale or output protection knee. Normalized 1.0 means warning threshold.
inline float overloadMagnitude(float inputMagnitude, float rawOutputMagnitude, float outputKnee) noexcept {
    return std::max(inputMagnitude, rawOutputMagnitude/outputKnee);
}

// Audio-thread telemetry only; never feeds the signal path.
struct ClipMonitor {
    float flash=0.f, sustained=0.f;
    void reset() noexcept { flash=sustained=0.f; }
    float update(float peak, int clippedSamples, int totalSamples, float seconds) noexcept {
        if(totalSamples<=0 || seconds<=0) return level();
        const float fraction=std::clamp(float(clippedSamples)/float(totalSamples),0.f,1.f);
        const float excess=peak>=1.f ? std::clamp(20.f*std::log10(peak)/12.f,0.f,1.f) : 0.f;
        flash *= std::exp(-seconds/.24f);
        if(clippedSamples>0) flash=std::max(flash,.30f+.45f*excess);
        const float target=std::min(1.f,fraction*7.f)*(0.70f+0.30f*excess);
        sustained+=(target-sustained)*(1.f-std::exp(-seconds/(target>sustained?.36f:.85f)));
        return level();
    }
    float level() const noexcept { return std::clamp(flash+sustained*.82f,0.f,1.f); }
};
// GUI-thread-only, fixed population, no allocation or audio interaction.
struct Drip {
    float length=0.f, opacity=0.f;
    void step(float pressure,float rank,float speed,float dt) noexcept {
        const float target=std::clamp((pressure-rank)*3.5f,0.f,1.f);
        const float desired=target*(.08f+.92f*pressure);
        // Advance downwards while clipping; recede/fade gently after overload.
        const float rate=desired>length?speed:1.4f;
        length+=(desired-length)*(1.f-std::exp(-dt*rate));
        opacity+=(target-opacity)*(1.f-std::exp(-dt*(target>opacity?9.f:2.2f)));
        if(length<.0005f&&opacity<.0005f) length=opacity=0.f;
    }
};
}
