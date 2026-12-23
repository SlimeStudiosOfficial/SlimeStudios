#include "../Source/Engine.h"
#include "V032OriginalEngine.h"
#include "../Source/VisualTelemetry.h"
#include <iostream>
#include <stdexcept>
#include <vector>
#include <complex>
void require(bool b,const char* s){if(!b)throw std::runtime_error(s);}
template<class S> S settings(bool cab){S s;s.input=0;s.gain=.9;s.boostGain=.65;s.bass=4;s.mid=-4;s.treble=5;s.presence=.8;s.depth=.45;s.volume=.85;s.output=-18;s.gateThreshold=-60;s.boost=s.bite=s.gate=true;s.contour=s.preamp=false;s.cab=cab;s.scream=.6;return s;}
template<class B> double resp(const B& b,double fs,double f){auto z=std::polar(1.,-2*death::pi*f/fs);return std::abs((b.b0+b.b1*z+b.b2*z*z)/(1.+b.a1*z+b.a2*z*z));}
int main(){try{for(double fs:{44100.,48000.,96000.,192000.}){
 for(bool cab:{false,true}){death::Engine a;v032original::Engine b;a.prepare(fs,settings<death::Settings>(cab));b.prepare(fs,settings<v032original::Settings>(cab));double maxError=0,rawError=0;for(int i=0;i<int(fs*.3);++i){double t=i/fs,env=std::exp(-std::fmod(t,.085)*28);double x=.1*env*(std::sin(2*death::pi*73.4*t)+.3*std::sin(2*death::pi*220.2*t));double y=a.run(x),z=b.run(x);require(std::isfinite(y)&&std::abs(y)<=.950000001,"output protection failed");maxError=std::max(maxError,std::abs(y-z));rawError=std::max(rawError,std::abs(a.preVoicingOutput-b.preVoicingOutput));}require(rawError==0,"upstream audio changed");if(!cab)require(maxError==0,"cabinet bypass no longer bit identical");else require(maxError>0,"boost not applied");std::cout<<fs<<" Hz cabinet "<<(cab?"on":"off")<<" upstream difference "<<rawError<<" output difference "<<maxError<<'\n';
 if(cab){auto d=[&](double f){return 20*std::log10(resp(a.cabBody,fs,f)/resp(b.cabBody,fs,f));};require(std::abs(d(135)-1.5)<.001,"unexpected 135 Hz boost");require(std::abs(d(1000))<.06&&std::abs(d(4000))<.01,"excess change outside bass range");std::cout<<"Filter delta 135/1000/4000 Hz: "<<d(135)<<" / "<<d(1000)<<" / "<<d(4000)<<" dB\n";}}
 chug::Telemetry t;t.prepare(fs);std::vector<float> x(2048);for(int i=0;i<int(x.size());++i)x[i]=.1f*std::sin(2*death::pi*80*i/fs);auto unchanged=x;t.input(x.data(),int(x.size()));t.output(x.data(),int(x.size()));require(x==unchanged,"telemetry altered buffer");require(t.low.load()>t.high.load()*4&&t.rms.load()>0,"bass visual band invalid");for(int i=0;i<int(x.size());++i)x[i]=.1f*std::sin(2*death::pi*6000*i/fs);for(int k=0;k<4;++k)t.input(x.data(),int(x.size()));require(t.high.load()>t.low.load()*3,"treble visual band invalid");t.prepare(fs);require(t.rms.load()==0&&t.low.load()==0,"visual reset failed");for(int i=0;i<chug::Telemetry::N;++i)require(t.inWave[i].load()==0,"visual waveform reset failed");}
 std::cout<<"Original v0.32 comparison and telemetry isolation passed at four sample rates\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
