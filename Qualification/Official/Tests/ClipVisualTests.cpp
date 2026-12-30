#include "../Source/ClipVisual.h"
#include "../Source/Engine.h"
#include <iostream>
#include <stdexcept>
using namespace purevisual;
void verify(bool ok,const char* label){if(!ok)throw std::runtime_error(label);std::cout<<"PASS: "<<label<<'\n';}
int main(){try{
    for(double fs:{44100.,48000.,96000.,192000.}){
        ClipMonitor m;
        float dt=256.f/float(fs);
        for(int i=0;i<int(1/dt);++i)m.update(.999f,0,256,dt);
        verify(m.level()==0,"no blood below full scale");
        float spike=m.update(1.f,1,256,dt);
        verify(spike>=.3f&&spike<.4f,"single clip produces a modest warning");
        for(int i=0;i<int(2/dt);++i)m.update(1.02f,12,256,dt);
        float mild=m.level();
        for(int i=0;i<int(2/dt);++i)m.update(2.f,128,256,dt);
        verify(m.level()>mild && m.level()>.8f,"hard sustained clipping builds stronger warning");
        for(int i=0;i<int(8/dt);++i)m.update(.5f,0,256,dt);
        verify(m.level()<.001f,"warning fades after clipping stops");
        m.reset();verify(m.level()==0,"reset clears telemetry");
        // The identical engine is driven with the same waveform and parameters;
        // the monitor observes only the same post-trim magnitude as the plugin meter.
        death::Engine a,b;death::Settings settings;settings.input=18; a.prepare(fs,settings);b.prepare(fs,settings);
        bool identical=true;float peak=0;int clips=0;
        for(int i=0;i<8192;++i){double x=.28*std::sin(2*death::pi*82*i/fs);double u=a.run(x),v=b.run(x);identical &= u==v;float mag=float(std::abs(x*b.inG.v));peak=std::max(peak,mag);clips+=(mag>=1.f);if(i%256==255){m.update(peak,clips,256,dt);peak=0;clips=0;}}
        verify(identical,"monitor has no effect on engine samples");
    }
    verify(overloadMagnitude(.2f,.79f,.8f)<1.f,"no warning below output protection knee");
    verify(overloadMagnitude(.2f,.81f,.8f)>1.f,"output protection activates warning without input clipping");
    verify(overloadMagnitude(1.1f,.1f,.8f)>1.f,"input clip still activates warning");
    // Exercise the exact detector with the real engine, not only synthetic telemetry.
    for(double fs:{44100.,48000.,96000.,192000.}){
        death::Settings s;s.gate=false;s.input=0;s.gain=1;s.volume=1;s.output=6;s.cab=false;s.preamp=false;s.bass=s.mid=s.treble=12;
        death::Engine e;e.prepare(fs,s);ClipMonitor m;float peak=0;int clips=0;bool protectedOut=true;float rawPeak=0;
        for(int i=0;i<int(fs*.75);++i){double x=.12*std::sin(2*death::pi*220*i/fs);double y=e.run(x);float raw=float(std::abs(e.rawOutput));rawPeak=std::max(rawPeak,raw);float over=overloadMagnitude(float(std::abs(x*e.inG.v)),raw,float(death::Engine::outputKnee));peak=std::max(peak,over);clips+=(over>=1);protectedOut &= std::abs(y)<=.970001;if(i%256==255){m.update(peak,clips,256,256.f/float(fs));peak=0;clips=0;}}
        verify(rawPeak>.8f&&m.level()>.3f&&protectedOut,"real engine output overload triggers blood while protected output stays safe");
    }
    Drip light,heavy;for(int i=0;i<120;++i){light.step(.20f,.035f,2.f,1.f/30);heavy.step(1.f,.035f,2.f,1.f/30);}
    verify(heavy.length>light.length*3 && heavy.opacity>light.opacity,"stronger clipping means longer, denser drips");
    for(int i=0;i<300;++i)heavy.step(0,.035f,2,1.f/30);
    verify(heavy.length==0&&heavy.opacity==0,"drips fully disappear when clipping stops");
    std::cout<<"All clipping visual tests passed.\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
