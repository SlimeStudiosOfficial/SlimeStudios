#include "V022HistoricalEngine.h"
#include "V021Engine.h"
#include <complex>
#include <iostream>
#include <stdexcept>
#include <iomanip>
using namespace death;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);std::cout<<"PASS: "<<msg<<'\n';}
template<class B> std::complex<double> response(const B& b,std::complex<double> z){return (b.b0+b.b1*z+b.b2*z*z)/(1.+b.a1*z+b.a2*z*z);}
template<class E> double cabResponse(E& e,double fs,double f){auto z=std::polar(1.,-2*pi*f/fs);auto h=response(e.cabHP,z)*response(e.cabBody,z)*response(e.cabMid,z)*response(e.cabAttack,z)*response(e.cabLP1,z)*response(e.cabLP2,z)*response(e.cabNotch,z)*response(e.cabRes,z)*response(e.cabEdge,z);return 20*std::log10(std::abs(h));}
template<class S> S heavy(){S s;s.input=6;s.gain=1;s.boostGain=.69;s.boost=s.bite=true;s.scream=.7;s.bass=9.4;s.mid=-9.5;s.treble=16;s.presence=1;s.volume=1;s.output=-6;s.gate=false;s.cab=false;s.preamp=false;return s;}
int main(){try{for(double fs:{44100.,48000.,96000.,192000.}){
 Engine a;v021::Engine b;auto s=heavy<Settings>();auto q=heavy<v021::Settings>();a.prepare(fs,s);b.prepare(fs,q);
 std::cout<<"RATE "<<fs<<" Hz; cabinet response old/new dB\n";
 for(double f:{40.,60.,82.,115.,285.,830.,2300.,4200.,6000.,8000.,10000.})std::cout<<f<<" "<<cabResponse(b,fs,f)<<" / "<<cabResponse(a,fs,f)<<'\n';
 check(cabResponse(a,fs,40)<cabResponse(b,fs,40)-2,"less sub-bass rumble");
 check(cabResponse(a,fs,115)>cabResponse(b,fs,115)+.8,"stronger cabinet thump");
 check(cabResponse(a,fs,830)>cabResponse(b,fs,830)+2,"more midrange growl");
 check(cabResponse(a,fs,2300)>2,"pick attack retained");
 check(cabResponse(a,fs,4200)<cabResponse(b,fs,4200)-3&&cabResponse(a,fs,8000)<-17,"upper fizz attenuated");
 for(bool preamp:{false,true})for(bool gate:{false,true}){s.preamp=q.preamp=preamp;s.gate=q.gate=gate;a.prepare(fs,s);b.prepare(fs,q);double max=0;for(int i=0;i<int(fs*.16);++i){double t=i/fs;double x=.04*(std::sin(2*pi*82.4*t)+.2*std::sin(2*pi*247.2*t));if(i%256==0){s.output=q.output=(i%512==0?-6:0);a.settings(s);b.settings(q);}max=std::max(max,std::abs(a.run(x)-b.run(x)));}std::cout<<"Cab off peak difference "<<max<<'\n';check(max<1e-7,"Cab off preserves V0.21 within cross-platform tolerance");}
 s=heavy<Settings>();s.cab=true;a.prepare(fs,s);double peak=0,rms=0,prev=0,maxStep=0;int n=0;for(int i=0;i<int(fs*.5);++i){double t=i/fs;double x=.055*(std::sin(2*pi*82.4*t)+.3*std::sin(2*pi*247.2*t)+.15*std::sin(2*pi*1230*t));if(i%512==0){s.cab=(i/512)%2;a.settings(s);}auto y=a.run(x);if(!std::isfinite(y)||std::abs(y)>.950000001)throw std::runtime_error("invalid cabinet toggle output");peak=std::max(peak,std::abs(y));maxStep=std::max(maxStep,std::abs(y-prev));prev=y;rms+=y*y;++n;}std::cout<<"toggle peak "<<peak<<" RMS "<<std::sqrt(rms/n)<<" max sample step "<<maxStep<<'\n';check(rms/n>1e-5,"usable signal during smoothed cabinet switching");
 s.cab=true;a.prepare(fs,s);double max=0;for(int i=0;i<4096;++i)max=std::max(max,std::abs(a.run(0)));std::cout<<"Silence peak "<<max<<"\n";check(max<1e-12,"cabinet introduces no audible signal at silence");
 }return 0;}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
