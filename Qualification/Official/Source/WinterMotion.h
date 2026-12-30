#pragma once
#include <algorithm>
#include <cmath>
namespace winter {
inline float unit(float x){return std::clamp(x,0.f,1.f);}
inline float level(float x){return unit((20.f*std::log10(std::max(x,1e-7f))+60.f)/48.f);}
inline float bulbBrightness(float t,int i,float signal){float phase=t*(.48f+.037f*(i%5))+i*.371f+.075f*std::sin(t*.71f+i*1.73f);float wave=.5f+.5f*std::sin(phase*6.2831853f);float twinkle=wave*wave*(3.f-2.f*wave);return unit(.20f+.65f*twinkle+.15f*signal);}
inline float approach(float x,float target,float dt,float attack,float release){return x+(target-x)*(1-std::exp(-dt/(target>x?attack:release)));}
inline float wrap(float x){return x-std::floor(x);}
inline float chamberForce(float a,float b,bool right){return std::min(.78f,unit(a)*(right?.58f:.54f)+unit(b)*(right?.34f:.32f));}
inline float chamberPhase(double time,double travel,float q,float offset){double v=time*(.08+.035*q)+.26*travel+offset;return float(v-std::floor(v));}
inline float meterAngle(float val){
 const float db=-33.f+36.f*unit(val);
 constexpr float dbs[]={-33,-30,-20,-10,-7,-5,-3,0,3};
 constexpr float angles[]={-.92f,-.85f,-.54f,-.24f,0.f,.18f,.36f,.65f,.88f};
 for(int i=0;i<8;++i)if(db<=dbs[i+1])return angles[i]+(angles[i+1]-angles[i])*unit((db-dbs[i])/(dbs[i+1]-dbs[i]));
 return angles[8];
}
struct Motion {
 float energy=0,low=0,mid=0,high=0,hit=0,rage=0,blast=0,slide=0,clock=0,inMeter=0,outMeter=0,inWarning=0,outWarning=0;
 float lastHit=1.f;
 double elapsed=0, chamberTravel[2]{}, smokeTravel=0;
 float tubeForce[2]{}, gateLamp=0;
 float puppetPhase=0, puppetEnergy=0, snowTravelX=0, snowTravelY=0, snowStrength=0;
 void step(float dt,float rms,float bass,float middle,float treble,float attack,float ip,float op,float raw,float gateOpen=1.f){
  dt=std::isfinite(dt)?std::clamp(dt,0.f,.1f):0.f;
  auto clean=[](float x){return std::isfinite(x)?std::max(0.f,x):0.f;};
  rms=clean(rms);bass=clean(bass);middle=clean(middle);treble=clean(treble);attack=clean(attack);ip=clean(ip);op=clean(op);raw=clean(raw);gateOpen=unit(clean(gateOpen));
  elapsed+=dt;clock=float(elapsed);lastHit=std::min(lastHit+dt,10.f);
  energy=approach(energy,level(rms),dt,.045f,.30f);low=approach(low,level(bass),dt,.025f,.19f);mid=approach(mid,level(middle),dt,.06f,.22f);high=approach(high,level(treble),dt,.02f,.13f);
  float pulse=unit(attack*18.f);hit=approach(hit,pulse,dt,.012f,.12f);
  float ratio=bass/(rms+1e-6f);float chug=unit((ratio-.18f)*2.5f)*unit((level(rms)-.25f)*2.f);
  if(pulse>.22f&&chug>.18f&&lastHit>.095f){blast=std::max(blast,unit(.30f+pulse*.7f)*(.5f+.5f*chug));rage=unit(rage+.09f+.12f*chug);lastHit=0;}
  blast*=std::exp(-dt/.26f);rage=unit(rage+dt*(chug*energy*.28f-(energy<.1f?.22f:.065f)));slide=approach(slide,rage>.72f?unit((rage-.72f)/.28f):0.f,dt,.65f,1.8f);
  auto meter=[](float x){return unit((20.f*std::log10(std::max(x,1e-7f))+33.f)/36.f);};
  inMeter=approach(inMeter,meter(ip),dt,.055f,.22f);outMeter=approach(outMeter,meter(op),dt,.055f,.22f);
  inWarning=approach(inWarning,ip>=1.f?1.f:0.f,dt,.01f,.36f);outWarning=approach(outWarning,raw>=.95f?1.f:0.f,dt,.01f,.36f);
  // Continuous visual time integration: signal changes never reposition particles or the puppet.
  // Raw input, not gain or output, drives the puppet. A small noise floor and
  // short release prevent idle jitter; at rest the original unwarped pose is used.
  const float puppetTarget=rms>=.0004f?level(rms):0.f;
  puppetEnergy=approach(puppetEnergy,puppetTarget,dt,.32f,.09f);
  if(puppetTarget==0.f&&puppetEnergy<.008f)puppetEnergy=0.f;
  if(puppetEnergy>0.f)puppetPhase=std::fmod(puppetPhase+dt*(.34f+.28f*puppetEnergy)*puppetEnergy,1.f);
  float snowTarget=unit(std::max(level(rms),level(ip))*.82f+hit*.18f);
  snowStrength=approach(snowStrength,snowTarget,dt,.12f,.48f);
  snowTravelX+=dt*(3.f+10.f*snowStrength+3.f*rage);
  snowTravelY+=dt*(1.f+.85f*snowStrength+.15f*rage);
  tubeForce[0]=approach(tubeForce[0],chamberForce(energy,hit,false),dt,.10f,.33f);
  tubeForce[1]=approach(tubeForce[1],chamberForce(outMeter,low,true),dt,.10f,.33f);
  for(int i=0;i<2;++i)chamberTravel[i]+=dt*tubeForce[i];
  smokeTravel+=dt*(.20+.025*snowStrength);
  gateLamp=approach(gateLamp,1.f-gateOpen,dt,.065f,.16f);
 }
};
}
