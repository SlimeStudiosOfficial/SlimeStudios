#include "V022HistoricalEngine.h"
#include "V011Engine.h"
#include <iostream>
#include <stdexcept>
#include <cstdint>
#include <limits>
#include <iomanip>
using namespace death;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);std::cout<<"PASS: "<<msg<<'\n';}
double dB(double x){return 20*std::log10(std::max(1e-15,x));}
template<class S> S demo(){S s;s.input=13.8;s.gain=1;s.boostGain=.72;s.scream=.77;s.bass=10;s.mid=-9.9;s.treble=16;s.presence=.92;s.depth=.45;s.volume=1;s.output=-12.8;s.gateThreshold=-39.6;s.boost=s.bite=true;s.preamp=s.cab=false;s.gate=false;return s;}
double riff(double t){return .075*(std::sin(2*pi*82.4*t)+.3*std::sin(2*pi*247.2*t)+.12*std::sin(2*pi*1230*t));}
int main(){try{for(double fs:{44100.,48000.,96000.,192000.}){
 std::cout<<"\nRATE "<<fs<<'\n';
 auto s=demo<Settings>();auto q=demo<v011::Settings>();double lastRms=0;
 for(double output:{-21.,-12.8,-6.,0.,6.}){s.output=q.output=output;Engine a;v011::Engine b;a.prepare(fs,s);b.prepare(fs,q);double raw=0,oldRaw=0,pk=0,energy=0,err=0,voiceErr=0;int n=0,limited=0,oldClipped=0;InputConditioner aligned;aligned.prepare(fs);
 for(int i=0;i<int(fs*.30);++i){double x=riff(i/fs),y=a.run(x),z=b.run(aligned.run(x,InputConditioner::strength(s.gain,s.treble,db(s.input))));if(!std::isfinite(y)||std::abs(y)>.950000001)throw std::runtime_error("invalid output");if(i>fs*.10){raw=std::max(raw,std::abs(a.rawOutput));oldRaw=std::max(oldRaw,std::abs(b.rawOutput));pk=std::max(pk,std::abs(y));energy+=y*y;err+=std::pow(y-a.rawOutput,2);voiceErr=std::max(voiceErr,std::abs(a.voicedOutput-b.rawOutput/(db(-21+25*q.volume)*db(q.output)*.65)));limited+=a.limiterGain<.999;oldClipped+=std::abs(b.rawOutput)>.8;++n;}(void)z;}
 double rms=std::sqrt(energy/n);std::cout<<std::setprecision(5)<<"Output "<<output<<" old/new raw peak dBFS "<<dB(oldRaw)<<" / "<<dB(raw)<<" protected "<<dB(pk)<<" RMS "<<dB(rms)<<" old waveshaped % "<<100.*oldClipped/n<<" new gain reduction % "<<100.*limited/n<<" raw deviation RMS "<<std::sqrt(err/n)<<" voice error "<<voiceErr<<'\n';
 check(std::isfinite(voiceErr)&&voiceErr<1e-7,"pre-output waveform preserved for identical conditioned input with gate bypassed");check(oldRaw/raw>7.,"extreme demo settings have at least 16.9 dB more headroom");if(output<=0){if(output<0)check(limited==0&&err==0,"output is linear at negative output trims for this demo");else check(dB(pk)<0&&std::sqrt(err/n)<.012,"brief peak protection at unity trim does not dominate steady output");if(lastRms>0)check(rms>lastRms,"turning output up increases loudness");}lastRms=rms;
 if(output==6)check(limited>0,"real overload still invokes peak protection");}
 // Gate sustain: a note decays from 12 dB above threshold to 12 below, then silence.
 // Compare actual latch closing times and pre-output signal against bypass.
 Settings aS=demo<Settings>();aS.input=0;aS.output=-12;aS.gate=true;aS.gateThreshold=-42.4;v011::Settings bS=demo<v011::Settings>();bS.input=0;bS.output=-12;bS.gate=true;bS.gateThreshold=-42.4;Engine a,ungated;v011::Engine b;a.prepare(fs,aS);b.prepare(fs,bS);aS.gate=false;ungated.prepare(fs,aS);
 double closeNew=-1,closeOld=-1,steadyDiff=0,quiet=0,oldQuiet=0;int quietN=0;uint32_t rng=9126;const double thresh=db(aS.gateThreshold);bool opened=false,oldOpened=false;
 for(int i=0;i<int(fs*3.3);++i){double t=i/fs;rng=1664525u*rng+1013904223u;double noise=(double(rng)/4294967295.*2-1)*thresh*.035;double env=t<.2?4*thresh:t<1.9?4*thresh*std::exp(-(t-.2)/.49):0;double x=env*(std::sin(2*pi*82.4*t)+.20*std::sin(2*pi*247.2*t))+noise;double y=a.run(x),z=b.run(x),u=ungated.run(x);opened|=a.gateLatched;oldOpened|=b.gateLatched;if(opened&&!a.gateLatched&&closeNew<0)closeNew=t;if(oldOpened&&!b.gateLatched&&closeOld<0)closeOld=t;if(t>.25&&t<.65)steadyDiff=std::max(steadyDiff,std::abs(y-u));if(t>2.9){quiet+=y*y;oldQuiet+=z*z;++quietN;} }
 std::cout<<"Sustain latch old/new seconds: "<<closeOld<<" / "<<closeNew<<" settled noise dBFS "<<dB(std::sqrt(quiet/quietN))<<" old "<<dB(std::sqrt(oldQuiet/quietN))<<" steady diff "<<steadyDiff<<'\n';
 check(closeOld>0&&closeNew>closeOld+.10,"decaying note retained at least 100 ms longer than V0.11");check(steadyDiff<1e-5,"open gate preserves steady note against gate bypass");check(dB(std::sqrt(quiet/quietN))<-100,"settled low-level noise suppressed");
 // Rapid gain, output, EQ and gate automation with deterministic noise.
 Engine c;c.prepare(fs,aS);double max=0;for(int i=0;i<int(fs*.4);++i){if(i%128==0){bool on=(i/128)%2;aS.gain=on?1:.4;aS.boostGain=on?1:.3;aS.scream=on?.8:0;aS.output=on?6:-25;aS.treble=on?16:-16;aS.gate=on;aS.gateThreshold=on?-30:-80;c.settings(aS);}double y=c.run(riff(i/fs)*.5);if(!std::isfinite(y))throw std::runtime_error("nonfinite");max=std::max(max,std::abs(y));}check(max<=.950000001,"rapid control changes remain finite and safe");
 }return 0;}catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
