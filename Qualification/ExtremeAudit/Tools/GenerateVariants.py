#!/usr/bin/env python3
"""Independent DSP experiments; never writes to the original or prior Lite kit."""
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=root/"Source"
base=(src/"LiteEngine.h").read_text()
settings=(src/"LiteSettings.h").read_text()
router=(src/"LiteRouting.h").read_text()
def make(name,factor,opt):
    ns="audit"+name
    t=base.replace("namespace slimlite",f"namespace {ns}").replace('"LiteSettings.h"',f'"Settings_{name}.h"')
    # Generalize the interpolation/decimation without changing host-rate group delay.
    t=t.replace("static constexpr int L=8,N=257,H=33,latency=(N-1)/L,R=264;",f"static constexpr int L={factor},N=32*L+1,H=33,latency=(N-1)/L,R=L*H;")
    t=t.replace("h[256]","h[N-1]").replace("k<256","k<N-1").replace("down[j-256]","down[j-(N-1)]")
    t=t.replace("// 8x interpolation and decimation with a 257-tap Blackman-windowed sinc.",f"// {factor}x interpolation and decimation with a {32*factor+1}-tap Blackman-windowed sinc.")
    if opt:
        # Cache coefficient inputs, and trigonometry for unchanged cutoff/Q.
        # No change to order or precision of coefficient arithmetic.
        t=t.replace("double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;","""double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    double cachedFs=-1,cachedF=-1,cachedQ=-1,cachedGain=0,cachedCos=0,cachedA=0,cachedPower=0;int cachedType=-1;""")
        old="f=std::clamp(f,10.,fs*.45); double w=2*pi*f/fs,c=std::cos(w),s=std::sin(w),a=s/(2*q),A=std::pow(10.,gain/40.), B=2*std::sqrt(A)*a;"
        new="""f=std::clamp(f,10.,fs*.45);
        const bool sameShape=fs==cachedFs&&f==cachedF&&q==cachedQ;
        const bool sameGain=cachedType>=0&&gain==cachedGain;
        if(sameShape&&sameGain&&cachedType==int(t))return;
        if(!sameShape){const double w=2*pi*f/fs;cachedCos=std::cos(w);const double s=std::sin(w);cachedA=s/(2*q);cachedFs=fs;cachedF=f;cachedQ=q;}
        if(!sameGain){cachedPower=std::pow(10.,gain/40.);cachedGain=gain;}
        cachedType=int(t);
        const double c=cachedCos,a=cachedA,A=cachedPower,B=2*std::sqrt(A)*a;"""
        assert old in t
        t=t.replace(old,new)
        # These two oversampled shelves belong exclusively to the unreachable preamp path.
        t=t.replace("pres.set(Biquad::HighShelf,os,3300,.707,presenceGain);depth.set(Biquad::LowShelf,os,100,.707,depthDb.v);","if(!fixedDesktopPath){pres.set(Biquad::HighShelf,os,3300,.707,presenceGain);depth.set(Biquad::LowShelf,os,100,.707,depthDb.v);}")
        # Skip only the still-pristine oversampled stages on exact zero input.
        # Once excited, the original stages run forever until prepare. All
        # input conditioning, control updates, gates and output protection still run.
        t=t.replace("bool fixedDesktopPath=false;", "bool pristineOversampler=true;\n    bool fixedDesktopPath=false;")
        t=t.replace("double y=over.run(x,[&](double u){","""double y=0.;
        if(x!=0.)pristineOversampler=false;
        if(!pristineOversampler || !fixedDesktopPath) y=over.run(x,[&](double u){""")
    r=router.replace("namespace slimlite",f"namespace {ns}").replace('#include "LiteEngine.h"',f'#include "Engine_{name}.h"')
    if opt:
        r=r.replace('#include "Engine_', '#include <cstring>\n#include "Engine_',1)
        r=r.replace("const bool mirror=monoToStereo && identical;","""// Extend the same deferral to bit-identical stereo input blocks
        // while both engine histories are known identical.
        const bool duplicateStereo=identical && nc==2 &&
            std::memcmp(buf.getReadPointer(0),buf.getReadPointer(1),size_t(n)*sizeof(float))==0;
        const bool mirror=identical && (monoToStereo || duplicateStereo);""")
        # Critical: with duplicate stereo, render ONE channel before duplicating.
        r=r.replace("for(int ch=0;ch<nc;++ch)","for(int ch=0;ch<(mirror?1:nc);++ch)")
    (src/f"Settings_{name}.h").write_text(settings.replace("namespace slimlite",f"namespace {ns}"))
    (src/f"Engine_{name}.h").write_text(t)
    (src/f"Routing_{name}.h").write_text(r)
make("8",8,True)
make("6",6,True)
make("4",4,True)
make("16",16,False)
# A control 4x using only the rate change; tells us whether a proposed
# optimization, rather than oversampling, changed 4x samples.
make("4raw",4,False)
print("Generated 8x optimization, 6x, 4x, 16x diagnostic and 4x control.")

# Optional exact-zero recovery experiment, based on optimized 8x.
t=(src/"Engine_8.h").read_text().replace("namespace audit8","namespace audit8tail").replace('"Settings_8.h"','"Settings_8tail.h"')
t=t.replace("    double run(double input){", """    bool exactlyQuietOversampler() const noexcept {
        // All active filter states and FIR histories must be exactly zero.
        for(double x:over.up)if(x!=0.)return false;
        for(double x:over.down)if(x!=0.)return false;
        for(const Biquad* b:{&tight,&preShape,&boostCut,&inter1,&inter2,&stageLP,&distPres,&distDepth,&screamLow,&screamMid,&screamEdge})
            if(b->z1!=0.||b->z2!=0.)return false;
        return true;
    }
    double run(double input){""").replace("if(x!=0.)pristineOversampler=false;", """if(x!=0.)pristineOversampler=false;
        else if(!pristineOversampler&&fixedDesktopPath&&(tick&1023u)==0)pristineOversampler=exactlyQuietOversampler();""")
(src/"Engine_8tail.h").write_text(t)
(src/"Settings_8tail.h").write_text((src/"Settings_8.h").read_text().replace("namespace audit8","namespace audit8tail"))
(src/"Routing_8tail.h").write_text((src/"Routing_8.h").read_text().replace("namespace audit8","namespace audit8tail").replace('"Engine_8.h"','"Engine_8tail.h"'))
