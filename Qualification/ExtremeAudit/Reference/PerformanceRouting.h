#pragma once
#include "PerformanceEngine.h"
#include "ClipVisual.h"

namespace deathperf {
struct ChannelStats {
    float ip=0,op=0,go=0,rawPeak=0,overloadPeak=0,cg=0;
    int clippedSamples=0,nc=0;
};

// Only duplicate the rendered output while the two engine histories are known
// identical. If the host changes layouts without prepareToPlay, materialize the
// deferred second history first, then conservatively use the original 2-DSP route.
struct Router {
    bool identical=true, deferredMirror=false;
    void reset() noexcept { identical=true; deferredMirror=false; }

    template<class Buffer>
    ChannelStats process(Buffer& buf,int inputChannels,int outputChannels,
                         std::array<Engine,2>& engines,const Settings& s) {
        ChannelStats st;
        st.nc=std::min({2,inputChannels,buf.getNumChannels()});
        const int n=buf.getNumSamples();
        const bool monoToStereo=st.nc==1 && outputChannels==2 && buf.getNumChannels()>=2;
        const bool mirror=monoToStereo && identical;
        if(deferredMirror && !mirror) {
            engines[1]=engines[0];
            deferredMirror=false;
        }
        if(monoToStereo && !mirror) {
            buf.copyFrom(1,0,buf,0,0,n);
            st.nc=2;
        }
        for(int ch=0;ch<st.nc;++ch) {
            auto* p=buf.getWritePointer(ch); auto& e=engines[(size_t)ch];
            e.settings(s);
            for(int i=0;i<n;++i) {
                const float x=std::isfinite(p[i])?p[i]:0;
                const auto y=e.run(x);
                const float inputMagnitude=(float)std::abs(x*e.inG.v);
                st.ip=std::max(st.ip,inputMagnitude);
                const float rawMagnitude=(float)std::abs(e.rawOutput);
                st.rawPeak=std::max(st.rawPeak,rawMagnitude);
                const float overload=purevisual::overloadMagnitude(inputMagnitude,rawMagnitude,(float)Engine::outputKnee);
                st.overloadPeak=std::max(st.overloadPeak,overload);
                st.clippedSamples+=(overload>=1.f);
                p[i]=std::isfinite(y)?(float)y:0;
                st.op=std::max(st.op,std::abs(p[i]));
            }
            st.go=std::max(st.go,(float)e.gateEnv);
            st.cg=std::max(st.cg,(float)e.compGr);
        }
        if(mirror) {
            buf.copyFrom(1,0,buf,0,0,n);
            st.clippedSamples*=2;
            st.nc=2; deferredMirror=true;
        } else if(st.nc>0) identical=false;
        if(st.nc==2 && outputChannels==1 && buf.getNumChannels()>=2) {
            buf.applyGain(0,0,n,.5f);
            buf.addFrom(0,0,buf,1,0,n,.5f);
            buf.clear(1,0,n);
            st.op=buf.getMagnitude(0,0,n);
        }
        return st;
    }
};
}
