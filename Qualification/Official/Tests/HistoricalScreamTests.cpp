#include "V022HistoricalEngine.h"
#include "LegacyCabHistoricalFixture.h"
#include "V08Engine.h"
#include "V011Engine.h"
#include <iostream>
#include <stdexcept>
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);std::cout<<"PASS: "<<s<<'\n';}
int main(){try{for(double fs:{44100.,48000.,96000.,192000.}){
 for(bool cab:{false,true})for(bool boost:{false,true})for(bool bite:{false,true}){
 death::Settings s;s.gate=false;s.cab=cab;s.boost=boost;s.bite=bite;s.gain=.84;s.volume=.75;s.output=-12;s.treble=6;v08::Settings t;t.gate=false;t.cab=cab;t.boost=boost;t.bite=bite;t.gain=s.gain;t.volume=s.volume;t.output=-30;t.treble=s.treble;death::Engine a;v08::Engine b;a.prepare(fs,s);if(cab)restoreLegacyCabForRegression(a,fs);b.prepare(fs,t);double maxError=0;bool same=true;death::InputConditioner aligned;aligned.prepare(fs);
 for(int i=0;i<int(fs*.09);++i){double x=.1*(std::sin(2*death::pi*82.4*i/fs)+.3*std::sin(2*death::pi*247.2*i/fs));a.run(x); const double oldY=b.run(aligned.run(x,death::InputConditioner::strength(s.gain,s.treble,death::db(s.input)))); const double oldScale=v08::db(-21+25*t.volume)*v08::db(t.output)*.65; const double delta=std::abs(a.voicedOutput-oldY/oldScale); same &= std::isfinite(delta) && delta<1e-7; maxError=std::max(maxError,delta);}std::cout<<"Scream waveform max error "<<maxError<<" at "<<fs<<" Hz\n";check(same,"Scream zero preserves V0.8 pre-output waveform for identical conditioned input");}
 death::Settings s;s.cab=false;s.gate=false;s.gain=.9;s.volume=.85;s.output=-12;death::Engine a,b,c;a.prepare(fs,s);s.scream=.5;b.prepare(fs,s);s.scream=1;c.prepare(fs,s);double d1=0,d2=0,max=0;for(int i=0;i<int(fs*.25);++i){double x=.035*(std::sin(2*death::pi*82.4*i/fs)+.38*std::sin(2*death::pi*247.2*i/fs)+.12*std::sin(2*death::pi*1600*i/fs));auto u=a.run(x),v=b.run(x),w=c.run(x);d1+=(u-v)*(u-v);d2+=(v-w)*(v-w);max=std::max(max,std::abs(w));}check(d1>1e-5&&d2>1e-5&&max<=.97,"Scream sweep changes signal with output ceiling intact");
 death::Engine z;z.prepare(fs,s);bool silent=true;for(int i=0;i<2000;++i)silent &= std::abs(z.run(0))<1e-12;check(silent,"Scream generates no signal at silence");
 }return 0;}catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
