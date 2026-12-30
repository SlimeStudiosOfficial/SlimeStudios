#include "../Source/WinterMotion.h"
#include <iostream>
#include <limits>
#include <random>
#include <cstdlib>
using namespace winter;
void check(bool condition,const char* desc){if(!condition){std::cerr<<"FAIL "<<desc<<'\n';std::exit(1);}std::cout<<"PASS "<<desc<<'\n';}
void drive(Motion& m,float dt,float x,float pulse=0){m.step(dt,x,x*.65f,x*.23f,x*.15f,pulse,x*1.5f,x*.8f,x*.9f,1.f);}
int main(){
 Motion m;std::mt19937 rng(2701);std::uniform_real_distribution<float> random(0,1);
 for(int n=0;n<216000;++n){float dt=n%77==0?.05f:(n%2?.011f:.022f);float x=n%211<50?0.f:random(rng)*.95f;double travel[2]={m.chamberTravel[0],m.chamberTravel[1]};double t=m.elapsed;drive(m,dt,x,n%13==0?.22f:0.f);for(int j=0;j<2;++j){if(!(m.tubeForce[j]>=0&&m.tubeForce[j]<=.78001f&&m.chamberTravel[j]>=travel[j]&&m.chamberTravel[j]-travel[j]<=.78*dt+1e-7))return 1;float a=chamberPhase(t,travel[j],.6f,.38f),b=chamberPhase(m.elapsed,m.chamberTravel[j],.6f,.38f);float d=wrap(b-a);if(d>.33f*dt+1e-4f&&d>1e-5f)return 2;}if(!std::isfinite(m.clock)||!std::isfinite(m.puppetEnergy)||m.puppetEnergy<0||m.puppetEnergy>1)return 3;}
 check(true,"216000 irregular frames: bounded, continuous snow chambers and finite puppet motion");
 Motion idle;for(int n=0;n<600;++n)drive(idle,1.f/60,0);check(idle.puppetEnergy==0&&idle.puppetPhase==0&&idle.smokeTravel>1.9,"idle puppet frozen; smoke independently active");
 Motion a,b;for(int n=0;n<60;++n)drive(a,1.f/60,.14f);for(int n=0;n<120;++n)drive(b,1.f/120,.14f);check(std::abs(a.puppetEnergy-b.puppetEnergy)<.001f&&std::abs(a.tubeForce[0]-b.tubeForce[0])<.01f&&std::abs(a.chamberTravel[0]-b.chamberTravel[0])<.01,"frame-rate independent response at 60 and 120 Hz");
 for(int n=0;n<180;++n)drive(a,1.f/60,0);check(a.puppetEnergy==0&&a.tubeForce[0]<.01f&&a.snowStrength<.01f,"return to idle after maximum signal");
 float prev=meterAngle(0);for(int n=1;n<=1000;++n){float next=meterAngle(n/1000.f);if(next<prev)return 4;prev=next;}check(std::abs(meterAngle(0)+.92f)<1e-5f&&std::abs(meterAngle(1)-.88f)<1e-5f,"meter calibration monotonic and full travel");
 float maxChange=0;for(int i=0;i<11;++i)for(int n=1;n<1800;++n)maxChange=std::max(maxChange,std::abs(bulbBrightness(n/60.f,i,.5f)-bulbBrightness((n-1)/60.f,i,.5f)));check(maxChange<.07f,"incandescent lights have bounded brightness changes");
 Motion invalid;float nan=std::numeric_limits<float>::quiet_NaN();invalid.step(nan,nan,nan,nan,nan,nan,nan,nan,nan,nan);check(std::isfinite(invalid.energy)&&invalid.puppetEnergy==0,"nonfinite telemetry safely ignored");
 Motion gate;for(int i=0;i<60;++i)gate.step(1.f/60,0,0,0,0,0,0,0,0,0);check(gate.gateLamp>.95f,"gate amber settles when suppressing noise");gate.step(1.f/60,0,0,0,0,0,0,0,0,1);check(gate.gateLamp>.8f,"gate indicator does not snap on one block");
}
