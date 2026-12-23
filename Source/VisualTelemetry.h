#pragma once
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>
namespace chug {
// Read-only signal taps. No allocation, blocking, or writes to the audio buffer.
struct Telemetry {
    static constexpr int N=96;
    std::array<std::atomic<float>,N> inWave{},outWave{};
    std::atomic<float> low{0},mid{0},high{0},rms{0},attack{0};
    float lp=0,mp=0,prev=0,loK=.02f,midK=.15f;
    void prepare(double rate){lp=mp=prev=0;loK=float(1-std::exp(-6.28318530718*180/rate));midK=float(1-std::exp(-6.28318530718*2200/rate));low=mid=high=rms=attack=0;for(auto& a:inWave)a=0;for(auto& a:outWave)a=0;}
    void input(const float* x,int n) noexcept {if(n<=0)return;float l=0,m=0,h=0,r=0,pk=0;for(int i=0;i<n;++i){float s=std::isfinite(x[i])?x[i]:0.f;lp+=loK*(s-lp);mp+=midK*(s-mp);l+=lp*lp;m+=(mp-lp)*(mp-lp);h+=(s-mp)*(s-mp);r+=s*s;pk=std::max(pk,std::abs(s));}float q=std::sqrt(r/n);low.store(std::sqrt(l/n),std::memory_order_relaxed);mid.store(std::sqrt(m/n),std::memory_order_relaxed);high.store(std::sqrt(h/n),std::memory_order_relaxed);rms.store(q,std::memory_order_relaxed);attack.store(std::max(0.f,pk-prev),std::memory_order_relaxed);prev=std::max(pk,prev*.86f);for(int i=0;i<N;++i){auto s=x[(long long)i*(n-1)/(N-1)];inWave[i].store(std::isfinite(s)?s:0.f,std::memory_order_relaxed);}}
    void output(const float* x,int n) noexcept {if(n<=0)return;for(int i=0;i<N;++i){auto s=x[(long long)i*(n-1)/(N-1)];outWave[i].store(std::isfinite(s)?s:0.f,std::memory_order_relaxed);}}
};
}
