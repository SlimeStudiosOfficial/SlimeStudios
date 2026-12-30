#pragma once
#include "Engine_4raw.h"

namespace audit4raw {
// Only duplicate the rendered output while the two engine histories are known
// identical. If the host changes layouts without prepareToPlay, materialize the
// deferred second history first, then conservatively use the original 2-DSP route.
struct Router {
    bool identical=true, deferredMirror=false;
    void reset() noexcept { identical=true; deferredMirror=false; }

    template<class Buffer>
    int process(Buffer& buf,int inputChannels,int outputChannels,
                         std::array<Engine,2>& engines,const Settings& s) {
        int nc=std::min({2,inputChannels,buf.getNumChannels()});
        const int n=buf.getNumSamples();
        const bool monoToStereo=nc==1 && outputChannels==2 && buf.getNumChannels()>=2;
        const bool mirror=monoToStereo && identical;
        if(deferredMirror && !mirror) {
            engines[1]=engines[0];
            deferredMirror=false;
        }
        if(monoToStereo && !mirror) {
            buf.copyFrom(1,0,buf,0,0,n);
            nc=2;
        }
        for(int ch=0;ch<nc;++ch) {
            auto* p=buf.getWritePointer(ch); auto& e=engines[(size_t)ch];
            e.settings(s);
            for(int i=0;i<n;++i) {
                const float x=std::isfinite(p[i])?p[i]:0;
                const auto y=e.run(x);
                p[i]=std::isfinite(y)?(float)y:0;
            }
        }
        if(mirror) {
            buf.copyFrom(1,0,buf,0,0,n);
            nc=2; deferredMirror=true;
        } else if(nc>0) identical=false;
        if(nc==2 && outputChannels==1 && buf.getNumChannels()>=2) {
            buf.applyGain(0,0,n,.5f);
            buf.addFrom(0,0,buf,1,0,n,.5f);
            buf.clear(1,0,n);
        }
        return nc;
    }
};
}
