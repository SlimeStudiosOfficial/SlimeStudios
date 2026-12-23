#include "../Source/Engine.h"
#include "V024Engine.h"
#include <complex>
#include <iostream>
#include <stdexcept>
#include <cstdint>
using namespace death;
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);std::cout<<"PASS: "<<msg<<'\n';}
template<class B> std::complex<double> h(const B& b,std::complex<double> z){return (b.b0+b.b1*z+b.b2*z*z)/(1.+b.a1*z+b.a2*z*z);}
template<class E> double cab(E& e,double f){auto z=std::polar(1.,-2*pi*f/e.fs);return 20*std::log10(std::abs(h(e.cabHP,z)*h(e.cabBody,z)*h(e.cabMid,z)*h(e.cabAttack,z)*h(e.cabLP1,z)*h(e.cabLP2,z)*h(e.cabNotch,z)*h(e.cabRes,z)*h(e.cabEdge,z)));}
double dbp(double x){return 10*std::log10(std::max(x,1e-30));}
template<class S> S heavy(int p,bool cab){S s;s.cab=cab;s.gate=false;s.output=-12;s.gain=.95;s.boost=true;s.boostGain=.69;s.scream=.68;s.bite=true;s.input=-1.8;s.bass=6;s.mid=-6;s.treble=8;s.presence=.85;s.depth=.45;s.volume=.9;s.preamp=false;if(p){s.gain=1;s.bass=9.4;s.mid=-9.5;s.treble=16;s.presence=1;s.volume=1;}return s;}
struct Bands {Biquad lohp,lolp,hihp,hilp;double lo=0,hi=0;void init(double fs){lohp.set(Biquad::HP,fs,60);lolp.set(Biquad::LP,fs,350);hihp.set(Biquad::HP,fs,1600);hilp.set(Biquad::LP,fs,6400);}void add(double x){auto l=lolp.run(lohp.run(x)),h=hilp.run(hihp.run(x));lo+=l*l;hi+=h*h;}double ratio(){return dbp(hi/lo);}};
int main(){try{for(double fs:{44100.,48000.,96000.,192000.}){
 std::cout<<"RATE "<<fs<<'\n';Engine a;v024::Engine b;auto s=heavy<Settings>(1,true);auto q=heavy<v024::Settings>(1,true);a.prepare(fs,s);b.prepare(fs,q);
 for(double f:{40.,115.,830.,2300.,3200.,4200.,6000.,8000.})std::cout<<"Cab "<<f<<" Hz "<<cab(b,f)<<" / "<<cab(a,f)<<'\n';
 check(cab(a,135)>cab(b,135)+2.,"cabinet low-mid thump increased");check(cab(a,4200)>cab(b,4200)+1.,"cabinet 4.2 kHz more open");check(cab(a,10000)<-13.,"cabinet extreme fizz remains attenuated");
 auto z=std::polar(1.,-2*pi*2500/fs);auto extra=[&](Settings x){Engine e;e.prepare(fs,x);return 20*std::log10(std::abs(h(e.forwardEQ,z)*h(e.fizzEQ,z)));};s.treble=0;s.presence=.5;double base=extra(s);s.treble=16;double t=extra(s);s.presence=1;double both=extra(s);std::cout<<"Independent extra Treble "<<t-base<<" Presence "<<both-t<<'\n';check(t-base>2&&both-t>2.5,"treble and presence each add independent forward attack");
 for(int p=0;p<2;++p)for(bool cabOn:{false,true}){
  s=heavy<Settings>(p,cabOn);q=heavy<v024::Settings>(p,cabOn);Engine clean,noisy;v024::Engine old,oldNoisy;clean.prepare(fs,s);noisy.prepare(fs,s);old.prepare(fs,q);oldNoisy.prepare(fs,q);Bands xband,yband;xband.init(fs);yband.init(fs);uint32_t rng=876;double prev=0,phase=0,oldE=0,newE=0,oldN=0,newN=0,pk=0,oldPk=0,upstream=0;int lim=0;
  for(int i=0;i<int(fs*.5);++i){double t=i/fs,l=std::fmod(t,.25),f=std::array<double,4>{65.406,65.406,82.407,73.416}[int(t/.25)%4];phase+=2*pi*f/fs;double x=0;for(int h=1;h<=20;++h)x+=std::exp(-h/5.)/std::pow(h,.7)*std::sin(h*phase+.13*h*h)*std::exp(-l*h*.65);x*=.065*(1-std::exp(-l/.0015))*std::exp(-l/.085);rng=rng*1664525u+1013904223u;double w=(2.*rng/4294967295.-1.)*.0009,noise=(w-prev)*.707;prev=w;
   double y=clean.run(x),o=old.run(x),yn=noisy.run(x+noise),on=oldNoisy.run(x+noise);if(!std::isfinite(y)||!std::isfinite(yn)||std::abs(y)>.950000001||std::abs(yn)>.950000001)throw std::runtime_error("invalid output");xband.add(o);yband.add(y);oldE+=o*o;newE+=y*y;oldN+=(on-o)*(on-o);newN+=(yn-y)*(yn-y);pk=std::max(pk,std::abs(clean.rawOutput));oldPk=std::max(oldPk,std::abs(old.rawOutput));lim+=clean.limiterGain<.999;if(!cabOn)upstream=std::max(upstream,std::abs(y-o));}
  double attack=yband.ratio()-xband.ratio(),snr=dbp((newE/newN)/(oldE/oldN));std::cout<<"preset "<<p<<" cab "<<cabOn<<" attack delta "<<attack<<" dB SNR delta "<<snr<<" dB raw peak old/new "<<20*std::log10(oldPk)<<" / "<<20*std::log10(pk)<<" limited samples "<<lim<<" upstream error "<<upstream<<'\n';
  if(!cabOn)check(std::abs(attack)<1e-7&&std::abs(snr)<1e-7&&std::abs(pk-oldPk)<1e-7,"cabinet off attack, noise and peak unchanged");else check(std::abs(attack)<8.,"cabinet on attack balance remains bounded");check(snr>-2.,"relative noise penalty less than 2 dB");check(pk<=oldPk*1.25&&lim==0,"normal riff headroom remains usable");if(!cabOn)check(upstream<1e-7,"cabinet off waveform unchanged");
 }
 // Verify live Scream and calibrated output control rather than relying only on historical tests.
 for(bool cabOn:{false,true}){s=heavy<Settings>(0,cabOn);s.output=-24;s.scream=0;Engine z0,z1,z2;z0.prepare(fs,s);s.scream=1;z1.prepare(fs,s);s.output=-12;z2.prepare(fs,s);double difference=0,e1=0,e2=0;for(int i=0;i<int(fs*.22);++i){double t=i/fs,x=.04*(std::sin(2*pi*82.4*t)+.3*std::sin(2*pi*247.2*t)+.12*std::sin(2*pi*1600*t));double a0=z0.run(x),a1=z1.run(x),a2=z2.run(x);if(t>.05){difference+=(a0-a1)*(a0-a1);e1+=a1*a1;e2+=a2*a2;}}check(difference>1e-5,"Scream retains audible control range in revised engine");check(std::abs(dbp(e2/e1)-12.)<.01,"output knob retains calibrated 12 dB change below limiter");}
 // Check unchanged input-filter and gate behavior against current baseline, not old recordings.
 s=heavy<Settings>(1,false);q=heavy<v024::Settings>(1,false);s.gate=q.gate=true;s.gateThreshold=q.gateThreshold=-42.4;a.prepare(fs,s);b.prepare(fs,q);bool same=true,opened=false,closed=false;double filterError=0;for(int i=0;i<int(fs*2.1);++i){double t=i/fs,x=.1*std::exp(-t/.35)*std::sin(2*pi*110*t);a.run(x);b.run(x);same &= a.gateLatched==b.gateLatched;opened|=a.gateLatched;closed|=opened&&!a.gateLatched;filterError=std::max(filterError,std::abs(a.inputConditioner.filtered-b.inputConditioner.filtered));}check(same&&opened&&closed&&filterError<1e-10,"input conditioning and sustain gate identical to V0.24");
 // Extreme settings and smooth automation still tested on actual revised engine.
 s=heavy<Settings>(1,true);s.input=18;s.output=6;s.bass=s.mid=s.treble=16;s.boostGain=s.gain=s.presence=s.volume=1;a.prepare(fs,s);bool engaged=false;for(int i=0;i<int(fs*.35);++i){if(i%512==0){s.cab=(i/512)%2;s.preamp=(i/1024)%2;s.treble=(i/512)%2?16:-16;a.settings(s);}auto y=a.run(.7*std::sin(2*pi*82.4*i/fs));if(!std::isfinite(y)||std::abs(y)>.950000001)throw std::runtime_error("overload safety failed");engaged|=a.limiterGain<.999;}check(engaged,"overload limiter still operates during stress test");
 s=heavy<Settings>(1,true);a.prepare(fs,s);double silence=0;for(int i=0;i<4096;++i)silence=std::max(silence,std::abs(a.run(0)));check(silence<1e-12,"no self-generated hiss on digital silence");
 }return 0;}catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
