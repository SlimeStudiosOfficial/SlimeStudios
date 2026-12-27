#include "../Source/FreshDefaults.h"
#include "../Source/PerformanceEngine.h"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace purepreset;
static void check(bool pass, const char* reason) {if(!pass) throw std::runtime_error(reason);}
int main(){
  try {
    using Item=std::pair<std::string_view,float>;
    const std::array<Item,12> expected{{
      {"input",-3.f},{"output",-12.f},{"gateThreshold",-55.f},{"bass",0.f},{"mid",0.f},
      {"treble",0.f},{"gain",.5f},{"scream",.5f},{"boostGain",.5f},{"presence",.5f},
      {"volume",.5f},{"depth",.5f}}};
    for(const auto& e:expected) check(startupValue(e.first)==e.second,"wrong midpoint");
    for(auto k:{"boost","bite","contour","preamp","cab","gate","comp"}) check(startupValue(k)==value(k),"switch changed");
    check(value("gain")==.9f && value("bass")==4.f && value("output")==-18.f,"historical reference preset changed");
    death::Settings s;
    s.input=startupValue("input");s.output=startupValue("output");s.gateThreshold=startupValue("gateThreshold");
    s.bass=startupValue("bass");s.mid=startupValue("mid");s.treble=startupValue("treble");
    s.gain=startupValue("gain");s.scream=startupValue("scream");s.boostGain=startupValue("boostGain");
    s.presence=startupValue("presence");s.volume=startupValue("volume");s.depth=startupValue("depth");
    s.boost=startupValue("boost")>.5f;s.bite=startupValue("bite")>.5f;s.contour=startupValue("contour")>.5f;
    s.preamp=false;s.cab=true;s.gate=startupValue("gate")>.5f;s.comp=false;
    for(double fs:{44100.,48000.,96000.,192000.}){
      death::Engine ref; deathperf::Engine opt;ref.prepare(fs,s,true);opt.prepare(fs,s,true,true);
      double peak=0,err=0;
      for(int i=0;i<int(fs*.5);++i){double t=i/fs;
        double x=.12*(std::sin(2*death::pi*65.4*t)+.3*std::sin(2*death::pi*196.2*t));
        double a=ref.run(x),b=opt.run(x);
        check(std::isfinite(b)&&std::abs(b)<=.950000001,"invalid startup output");
        peak=std::max(peak,std::abs(b));err=std::max(err,std::abs(a-b));
        check(ref.gateLatched==opt.gateLatched,"startup gate diverged");
      }
      check(peak>.0001,"startup produced no output");check(err<1e-7,"startup candidate differs");
      std::cout<<"PASS "<<fs<<" Hz, center-knob peak "<<peak<<", max deviation "<<err<<'\n';
    }
    return 0;
  }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
