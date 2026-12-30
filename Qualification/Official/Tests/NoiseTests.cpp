#include "../Source/Engine.h"
#include <iostream>
#include <stdexcept>
#include <cstdint>
using namespace death;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);std::cout<<"PASS: "<<msg<<'\n';}
double level(double e,int n){return 10*std::log10(std::max(1e-30,e/n));}
int main(){try{for(double fs:{44100.,48000.,96000.,192000.}){
 Settings s;s.gain=s.boostGain=s.presence=s.volume=1;s.boost=s.bite=true;s.scream=.84;s.bass=7.9;s.mid=-10.3;s.treble=16;s.cab=false;s.gateThreshold=-42.4;s.output=-6;s.gate=true;
 Engine a,b;a.prepare(fs,s);s.gate=false;b.prepare(fs,s);double steadyDiff=0,quiet=0,ungated=0;int n=0;uint32_t rng=8123;double maxDelta=0,prev=0;
 for(int i=0;i<int(fs*1.7);++i){double t=i/fs;rng=1664525u*rng+1013904223u;double noise=(double(rng)/4294967295.*2-1)*.0009;double x=noise;if(t<.35)x+=.09*(std::sin(2*pi*82.4*t)+.3*std::sin(2*pi*247.2*t));double y=a.run(x),z=b.run(x);if(!std::isfinite(y)||std::abs(y)>.950000001)throw std::runtime_error("invalid output");if(t>.18&&t<.34)steadyDiff=std::max(steadyDiff,std::abs(y-z));if(t>1.4){quiet+=y*y;ungated+=z*z;++n;}maxDelta=std::max(maxDelta,std::abs(y-prev));prev=y;}
 std::cout<<fs<<" Hz gate on/off settled noise dBFS "<<level(quiet,n)<<" / "<<level(ungated,n)<<" steady difference "<<steadyDiff<<" maximum sample delta "<<maxDelta<<'\n';
 check(steadyDiff<1e-5,"open gate matches bypass during steady playing");check(level(quiet,n)<-100&&level(ungated,n)-level(quiet,n)>40,"closed gate suppresses simulated noise by at least 40 dB");
 // Near threshold: a quiet but stable note below opening threshold must not
 // chatter shut after the gate has opened, as long as above closing threshold.
 s.gate=true;Engine h;h.prepare(fs,s);double threshold=db(s.gateThreshold);bool held=true;for(int i=0;i<int(fs*.9);++i){double t=i/fs;double amp=t<.1?2*threshold:.7*threshold;h.run(amp*std::sin(2*pi*220*t));if(t>.25)held &= h.gateLatched;}check(held,"hysteresis retains a sustained note below opening threshold");
 }return 0;}catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
