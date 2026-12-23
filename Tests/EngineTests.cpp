#include "../Source/Engine.h"
#include "V02Engine.h"
#include <iostream>
#include <vector>
#include <stdexcept>
#include <iomanip>
using namespace death;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);std::cout<<"PASS: "<<msg<<'\n';}
std::vector<double> render(Settings s,double fs=48000,double freq=110,double amplitude=.09,int count=24000){Engine e;e.prepare(fs,s);std::vector<double> out;out.reserve(count);for(int i=0;i<count;++i){double t=i/fs;double x=amplitude*(std::sin(2*pi*freq*t)+.32*std::sin(2*pi*freq*2*t)+.16*std::sin(2*pi*freq*3*t));out.push_back(e.run(x));}return out;}
double rms(const std::vector<double>& a){double sum=0;for(size_t i=a.size()/2;i<a.size();++i)sum+=a[i]*a[i];return std::sqrt(sum/(a.size()-a.size()/2));}
double diff(const std::vector<double>& a,const std::vector<double>& b){double z=0;for(size_t i=a.size()/2;i<a.size();++i)z+=std::pow(a[i]-b[i],2);return std::sqrt(z/(a.size()-a.size()/2));}
int main(){try{
  Oversampler o;o.prepare();std::array<double,100> impulse{};for(int i=0;i<100;++i)impulse[i]=o.run(i==0?1.:0.,[](double x){return x;});check(std::distance(impulse.begin(),std::max_element(impulse.begin(),impulse.end()))==32,"oversampling impulse latency is 32 samples");
  o.prepare();double dc=0;for(int i=0;i<200;++i)dc=o.run(1.,[](double x){return x;});check(std::abs(dc-1)<1e-5,"oversampling DC gain is unity");
  // A 10 kHz tone cubed creates a 30 kHz harmonic. At 48 kHz this would alias to 18 kHz without oversampling.
  o.prepare();double si=0,co=0,siRaw=0,coRaw=0;for(int i=0;i<24000;++i){double x=std::sin(2*pi*10000*i/48000.);double y=o.run(x,[](double v){return v*v*v;});if(i>=12000){double w=2*pi*18000*i/48000.;si+=y*std::sin(w);co+=y*std::cos(w);siRaw+=x*x*x*std::sin(w);coRaw+=x*x*x*std::cos(w);}}double alias=20*std::log10(std::hypot(si,co)/std::hypot(siRaw,coRaw));std::cout<<"Cubic test alias reduction: "<<alias<<" dB\n";check(alias<-40,"oversampling suppresses test alias by more than 40 dB");
  Settings base;auto ref=render(base);std::cout<<"Default RMS: "<<20*std::log10(rms(ref))<<" dBFS\n";check(rms(ref)>.025&&rms(ref)<.7,"default output is usable on synthetic DI");
  for(double fs:{44100.,48000.,96000.,192000.}){auto a=render(base,fs);check(std::all_of(a.begin(),a.end(),[](double y){return std::isfinite(y)&&std::abs(y)<4;}),"finite default output at host sample rate");}
  Engine silent;silent.prepare(48000,base);double max=0;for(int i=0;i<48000;++i)max=std::max(max,std::abs(silent.run(0)));check(max<1e-12,"silence produces no generated hiss or DC");
  Settings s=base;s.gain=.0;auto lo=render(s,48000,110,.018);s.gain=1;auto hi=render(s,48000,110,.018);check(diff(lo,hi)>.01,"gain changes response at low DI level");
  s=base;s.boost=true;check(diff(ref,render(s))>.004,"boost switch changes signal");s.boostGain=0;auto bg=render(s);s.boostGain=1;check(diff(bg,render(s))>.003,"boost gain changes signal");
  s=base;s.bite=true;check(diff(render(base,48000,1800),render(s,48000,1800))>.001,"bite changes output");auto bite=render(s,48000,1800);s.contour=true;check(diff(bite,render(s,48000,1800))>.001,"contour changes voicing with bite");
  s=base;s.treble=10;auto contourOff=render(s,48000,2800);s.contour=true;check(diff(contourOff,render(s,48000,2800))>.001,"contour changes treble response independently of bite");
  s=base;s.bass=-16;auto a=render(s);s.bass=16;check(rms(render(s))>rms(a)*3,"bass EQ has substantial range");s=base;s.mid=-16;a=render(s,48000,1000);s.mid=16;check(rms(render(s,48000,1000))>rms(a)*3,"1 kHz mid EQ has substantial range");s=base;s.treble=-16;a=render(s,48000,3000);s.treble=16;check(rms(render(s,48000,3000))>rms(a)*3,"treble EQ has substantial range");
  s=base;s.presence=0;a=render(s,48000,3000);s.presence=1;check(diff(a,render(s,48000,3000))>.002,"presence changes upper response");s=base;s.depth=0;a=render(s);s.depth=1;check(diff(a,render(s))>.002,"depth changes low response");s=base;s.volume=.1;a=render(s);s.volume=.9;check(rms(render(s))>rms(a)*3,"reactive volume has usable range");s=base;s.volume=.1;auto va=render(s,48000,500,.035);s.volume=.9;auto vb=render(s,48000,500,.035);auto ra=rms(va),rb=rms(vb);for(auto& x:va)x/=ra;for(auto& x:vb)x/=rb;check(diff(va,vb)>.01,"volume changes waveform beyond output level");s=base;s.output=-18;a=render(s);s.output=-6;check(std::abs(rms(render(s))/rms(a)-db(12))<.001,"output gain calibrated in dB");s=base;s.cab=false;check(diff(ref,render(s))>.01,"cabinet switch changes output");s=base;s.preamp=false;check(diff(ref,render(s))>.005,"distortion/preamp mode changes output");
  s=base;s.gate=true;a=render(s,48000,110,.0001,48000);s.gate=false;check(rms(a)<rms(render(s,48000,110,.0001,48000))*.05,"gate attenuates very quiet input");
  Engine e;e.prepare(48000,base);bool ok=true;for(int i=0;i<96000;++i){if(i%512==0){s=base;bool on=(i/512)%2;s.gain=on?1:0;s.bass=on?16:-16;s.mid=-s.bass;s.treble=s.bass;s.boost=on;s.bite=on;s.contour=on;s.cab=on;s.preamp=on;s.input=on?18:-24;s.volume=on?1:0;s.output=on?6:-30;s.presence=on?1:0;s.depth=on?1:0;e.settings(s);}double y=e.run(.3*std::sin(2*pi*82.4*i/48000));ok &= std::isfinite(y)&&std::abs(y)<=.970001;}check(ok,"rapid parameter changes remain finite and below sample peak ceiling");
  s=base;s.gateThreshold=-90;a=render(s,48000,110,.002,48000);s.gateThreshold=-20;check(rms(a)>rms(render(s,48000,110,.002,48000))*20,"adjustable gate opens at low threshold and closes at high threshold");
  for(double rate:{44100.,48000.,96000.,192000.}){
    for(double threshold:{-80.,-60.,-40.,-20.}){
      for(double delta:{-1.,1.}){Settings q=base;q.gateThreshold=threshold;Engine t;t.prepare(rate,q);for(int i=0;i<int(rate*.55);++i)t.run(db(threshold+delta)*std::sin(2*pi*220*i/rate));check(delta>0?t.gateEnv>.98:t.gateEnv<.02,"gate opening threshold within +/-1 dBFS peak");}
    }
    Settings q=base;q.preamp=false;q.presence=0;auto p0=render(q,rate,3000);q.presence=1;check(diff(p0,render(q,rate,3000))>.002,"presence responds in distortion mode");q=base;q.preamp=false;q.depth=0;p0=render(q,rate,82);q.depth=1;check(diff(p0,render(q,rate,82))>.002,"depth responds in distortion mode");
    for(bool cab:{false,true})for(bool preamp:{false,true}){Settings h=base;h.input=18;h.gain=1;h.boost=true;h.boostGain=1;h.bass=h.mid=h.treble=16;h.presence=h.depth=h.volume=1;h.output=6;h.cab=cab;h.preamp=preamp;auto y=render(h,rate,82,.8,int(rate*.2));check(std::all_of(y.begin(),y.end(),[](double x){return std::isfinite(x)&&std::abs(x)<=.970001;}),"extreme controls remain below sample peak ceiling");}
  }
  std::cout<<"All DSP checks passed.\n";return 0;}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
