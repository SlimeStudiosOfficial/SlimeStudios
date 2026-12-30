#include "../Source/LiteEngine.h"
#include "../Qualification/ExtremeAudit/Source/Engine_4raw.h"
#include "../Qualification/ExtremeAudit/Source/Engine_6.h"
#include "../Qualification/ExtremeAudit/Source/Engine_4.h"
#include "../Qualification/ExtremeAudit/Reference/PerformanceEngine.h"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <vector>
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif
template<class S> static S make(const death::Settings& a){
 S b;
#define COPY(x) b.x=a.x
 COPY(input);COPY(gain);COPY(boostGain);COPY(bass);COPY(mid);COPY(treble);COPY(presence);COPY(depth);COPY(volume);COPY(output);COPY(gateThreshold);COPY(scream);COPY(boost);COPY(bite);COPY(contour);COPY(preamp);COPY(cab);COPY(gate);
#undef COPY
 return b;
}
int main(){try{
#if defined(__SSE__) || defined(_M_X64)
 _mm_setcsr(_mm_getcsr()|0x8040);
#endif
 constexpr int rate=48000; constexpr int duration=90;
 death::Settings s;s.comp=false;s.preamp=false;s.cab=true;s.gain=1;s.boost=true;s.bite=true;s.boostGain=1;s.bass=16;s.mid=-16;s.treble=16;s.presence=1;s.depth=1;s.input=18;s.output=6;s.volume=1;s.scream=1;s.gate=true;s.gateThreshold=-45;
 deathperf::Engine a;a.prepare(rate,s,true,true);
 audit4raw::Engine b;b.prepare(rate,make<audit4raw::Settings>(s),true,true);
 slimlite::Engine tail;tail.prepare(rate,make<slimlite::Settings>(s),true,true);
 audit6::Engine c;c.prepare(rate,make<audit6::Settings>(s),true,true);
 audit4::Engine d;d.prepare(rate,make<audit4::Settings>(s),true,true);
 int skippedRanges=0;double firstRecovery=-1,secondRecovery=-1;
 bool previous=tail.pristineOversampler;uint64_t count=0;double peak=0;
 for(int i=0;i<rate*duration;++i){
  double t=double(i)/rate,x=0;
  if(t>=1&&t<6 || t>=36&&t<41 || t>=72&&t<85){
   double q=std::fmod(t,.081);
   x=.83*std::exp(-q*48.)*(std::sin(2*3.141592653589793*55*t)+.27*std::sin(2*3.141592653589793*997*t));
  }
  if(i%128==0&&std::fmod(t,2.)<128./rate){s.bass=s.bass>0?-16:16;s.treble=s.treble>0?-16:16;s.scream=s.scream>0?0:1;a.settings(s);b.settings(make<audit4raw::Settings>(s));tail.settings(make<slimlite::Settings>(s));c.settings(make<audit6::Settings>(s));d.settings(make<audit4::Settings>(s));}
  float ra=float(a.run(x)),rb=float(b.run(x)),rt=float(tail.run(x)),rc=float(c.run(x)),rd=float(d.run(x));
  if(std::memcmp(&rb,&rd,sizeof(float))||std::memcmp(&rb,&rt,sizeof(float))){
   std::cerr<<"Mismatch t="<<t<<" raw4="<<std::hexfloat<<rb<<" selected4="<<rd<<" production4="<<rt<<"\n";return 2;
  }
  if(!std::isfinite(rt)||!std::isfinite(rc)||!std::isfinite(rd)||std::max({std::abs(rt),std::abs(rc),std::abs(rd)})>.950001){std::cerr<<"Nonfinite or limiter regression\n";return 3;}
  if(tail.pristineOversampler&&!previous){++skippedRanges;if(firstRecovery<0)firstRecovery=t;else if(secondRecovery<0)secondRecovery=t;std::cout<<"Exact state quiet at "<<t<<" s\n"<<std::flush;}
  previous=tail.pristineOversampler;peak=std::max(peak,double(std::max({std::abs(ra),std::abs(rc),std::abs(rd)})));++count;
 }
 std::cout<<"PASS "<<duration<<" seconds, "<<count<<" samples exact (production4 vs selected4 vs raw4), 4x/6x finite & protected, peak "<<peak<<", exact tail reentry events "<<skippedRanges<<", times "<<firstRecovery<<", "<<secondRecovery<<"\n";
 return 0;}catch(...){return 1;}}
