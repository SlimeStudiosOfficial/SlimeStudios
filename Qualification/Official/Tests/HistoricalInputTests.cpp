#include "V022HistoricalEngine.h"
#include "LegacyCabHistoricalFixture.h"
#include "V012Engine.h"
#include <iostream>
#include <stdexcept>
#include <cstdint>
#include <iomanip>
#include <chrono>
using namespace death;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);std::cout<<"PASS: "<<msg<<'\n';}
double dB(double e){return 10*std::log10(std::max(1e-30,e));}
template<class S>S demo(){S s;s.input=-1.8;s.gain=1;s.boostGain=.69;s.scream=.68;s.bass=9.4;s.mid=-9.5;s.treble=16;s.presence=1;s.depth=.45;s.volume=1;s.output=-6;s.gateThreshold=-39.4;s.boost=s.bite=true;s.preamp=s.cab=false;s.gate=false;return s;}
struct Delay{std::array<double,InputConditioner::delay> h{};int i=0;double run(double x){double y=h[i];h[i]=x;if(++i==int(h.size()))i=0;return y;}};
struct Noise{uint32_t rng=8123;double prev=0;double run(int type){rng=rng*1664525u+1013904223u;double w=(double(rng)/4294967295.*2-1)*.0009;double out=type==0?w:(w-prev)*.707;prev=w;return out;}};
double riff(double t,int type){double f=type==0?82.4:146.83;double x=std::sin(2*pi*f*t)+.32*std::sin(2*pi*3*f*t)+.15*std::sin(2*pi*1230*t)+.05*std::sin(2*pi*3200*t);if(type==1)x+=.26*std::sin(2*pi*110*t)+.14*std::sin(2*pi*440*t);return .035*x;}
int main(){try{for(double fs:{44100.,48000.,96000.,192000.}){std::cout<<"\nRATE "<<fs<<'\n';
 InputConditioner c;c.prepare(fs);double max=0;int idx=-1;for(int i=0;i<300;++i){double x=c.run(i==0?1.:0.,0.);if(std::abs(x)>max){max=std::abs(x);idx=i;}}check(max==1&&idx==InputConditioner::delay,"bypass is an exact delayed copy");
 for(double f:{82.,440.,1000.,2000.,3200.,8000.,12000.}){c.prepare(fs);double a=0,b=0;int n=int(fs*.12);for(int i=0;i<n;++i){double x=std::sin(2*pi*f*i/fs),y=c.run(x,.94);if(i>n/2){a+=x*x;b+=y*y;}}double response=dB(b/a);std::cout<<"Input response "<<f<<" Hz "<<response<<" dB\n";if(f<=2000)check(std::abs(response)<.8,"fundamental / low harmonics retained");if(f>=12000)check(response<-15,"upper input hiss band attenuated");}
 for(int type:{0,1})for(double input:{-1.8,6.}){auto s=demo<Settings>();auto q=demo<v012::Settings>();s.input=q.input=input;Engine a,b;v012::Engine r,u;a.prepare(fs,s);b.prepare(fs,s);r.prepare(fs,q);u.prepare(fs,q);Delay d,e;Noise noise;double err0=0,err1=0,clean0=0,clean1=0,delta=0,quiet0=0,quiet1=0;int n=0;for(int i=0;i<int(fs*.9);++i){double t=i/fs;double x=t<.65?riff(t,type):0.;double z=x+noise.run(type);double y0=r.run(d.run(x)),z0=u.run(e.run(z)),y1=a.run(x),z1=b.run(z);if(!std::isfinite(z1)||std::abs(z1)>.950000001)throw std::runtime_error("invalid output");if(t>.2&&t<.6){err0+=(z0-y0)*(z0-y0);err1+=(z1-y1)*(z1-y1);clean0+=y0*y0;clean1+=y1*y1;delta+=(y0-y1)*(y0-y1);++n;}if(t>.8){quiet0+=z0*z0;quiet1+=z1*z1;}}
 double improvement=dB(err0/err1),level=dB(clean1/clean0);std::cout<<"Riff/noise "<<type<<" input "<<input<<" noise-error reduction "<<improvement<<" dB; quiet noise reduction "<<dB(quiet0/quiet1)<<" dB; clean level change "<<level<<" dB; clean difference relative "<<dB(delta/clean0)<<" dB\n";check(improvement>1.,"active note noise error improves");check(std::abs(level)<.6,"distortion output level retained at same Input");}
 // Default tone: no conditioning. Check whole output against V0.12 with input delay, including gate.
 Settings s;v012::Settings q;Engine a;v012::Engine b;a.prepare(fs,s);restoreLegacyCabForRegression(a,fs);b.prepare(fs,q);Delay d;double peakErr=0;for(int i=0;i<int(fs*.5);++i){double x=riff(i/fs,0);peakErr=std::max(peakErr,std::abs(a.run(x)-b.run(d.run(x))));}check(std::isfinite(peakErr)&&peakErr<1e-7,"legacy cabinet default waveform preserved after latency alignment");
 // Sustained decays: same gate detector, no extra threshold or note truncation.
 s=demo<Settings>();q=demo<v012::Settings>();s.gate=q.gate=true;Engine a2;v012::Engine b2;a2.prepare(fs,s);b2.prepare(fs,q);Delay d2;bool sameLatch=true;double lastA=-1,lastB=-1;for(int i=0;i<int(fs*2.4);++i){double t=i/fs;double x=.10*std::exp(-t/.55)*std::sin(2*pi*110*t);a2.run(x);b2.run(d2.run(x));sameLatch &= (a2.gateLatched==b2.gateLatched);if(a2.gateLatched)lastA=t;if(b2.gateLatched)lastB=t;}std::cout<<"Gate latch until "<<lastA<<" / "<<lastB<<" seconds\n";check(sameLatch&&lastA>1.,"sustain gate latch unchanged versus V0.12");
 }return 0;}catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
