#include "../Source/StartupPreset.h"
#include "../Source/ExorcismVisual.h"
#include "../Source/Engine.h"
#include <iostream>
#include <stdexcept>
#include <set>
void check(bool v,const char* s){if(!v)throw std::runtime_error(s);std::cout<<"PASS: "<<s<<'\n';}
int main(){try{
 using namespace purepreset; using namespace purevisual;
 std::set<std::string_view> ids; for(auto p:referenceTone) ids.insert(p.id);
 check(ids.size()==18,"all 18 parameter IDs unique");
 check(value("gain")==.9f&&value("boostGain")==.65f&&value("scream")==.6f&&value("bass")==4&&value("mid")==-4&&value("treble")==5&&value("presence")==.8f&&value("depth")==.45f&&value("volume")==.85f,"nine tone knobs match reference preset");
 check(value("boost")==1&&value("bite")==1&&value("cab")==1&&value("gate")==1&&value("preamp")==0&&value("output")==-18&&value("input")==0&&value("gateThreshold")==-60,"switches, safe output and input/threshold defaults");
 for(int strand=0;strand<6;++strand)for(float phase:{0.f,1.f,10.f,99.f})for(float energy:{0.f,.5f,1.f}){
  auto a=divineBeam(0,strand,phase,energy),b=divineBeam(1,strand,phase,energy);
  if(a.x!=hand.x||a.y!=hand.y||b.x!=demonTargets[strand].x||b.y!=demonTargets[strand].y)throw std::runtime_error("waveform endpoint drift");
  for(int i=0;i<=110;++i){auto p=divineBeam(i/110.f,strand,phase,energy);if(!std::isfinite(p.x)||!std::isfinite(p.y)||p.y>390||p.y<0||p.x<500||p.x>1460)throw std::runtime_error("invalid beam geometry");}
 }
 check(true,"six waveform strands reach separate demon-body locations");
 for(int i=0;i<6;++i)for(int j=i+1;j<6;++j){auto a=demonTargets[i],b=demonTargets[j];check(std::hypot(a.x-b.x,a.y-b.y)>45.f,"distinct targets do not converge");}
 for(float phase:{0.f,1.f,10.f,99.f}){auto a=divineBeam(.75f,0,phase,1),b=divineBeam(.75f,5,phase,1);check(b.y-a.y>150.f,"waveform spreads across body before reaching targets");}
 check(demonTargets.back().y-demonTargets.front().y>=300.f,"vertical body coverage");
 auto extraction=redExtraction(1.f,0);check(extraction.x==demonMouth.x&&extraction.y==demonMouth.y,"red extraction endpoint unchanged");
 death::Settings s; s.input=value("input");s.gain=value("gain");s.boostGain=value("boostGain");s.scream=value("scream");s.bass=value("bass");s.mid=value("mid");s.treble=value("treble");s.presence=value("presence");s.depth=value("depth");s.volume=value("volume");s.output=value("output");s.gateThreshold=value("gateThreshold");s.boost=s.bite=s.cab=s.gate=true;s.preamp=false;
 for(double fs:{44100.,48000.,96000.,192000.}){death::Engine e;e.prepare(fs,s);double peak=0.;for(int i=0;i<int(fs*.35);++i){double t=i/fs;double y=e.run(.08*(std::sin(2*death::pi*65.4*t)+.3*std::sin(2*death::pi*196.2*t)));if(!std::isfinite(y)||std::abs(y)>.950000001)throw std::runtime_error("preset output invalid");peak=std::max(peak,std::abs(y));}std::cout<<"Default preset peak at "<<fs<<" Hz: "<<20*std::log10(peak)<<" dBFS\n";if(peak<.0001)throw std::runtime_error("preset no output");}
 check(true,"reference startup preset produces bounded signal at four sample rates");return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
