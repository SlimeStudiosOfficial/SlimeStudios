#include "../Source/LiteRouting.h"
#include "../Qualification/ExtremeAudit/Source/Routing_8.h"
#include "../Qualification/ExtremeAudit/Source/Routing_8tail.h"
#include "../Qualification/ExtremeAudit/Source/Routing_6.h"
#include "../Qualification/ExtremeAudit/Source/Routing_4.h"
#include "../Qualification/ExtremeAudit/Source/Routing_4raw.h"
#include "../Qualification/ExtremeAudit/Source/Engine_16.h"
#include "../Qualification/ExtremeAudit/Reference/PerformanceRouting.h"
#include "../Qualification/ExtremeAudit/Reference/PlusTuner.h"
#include "../Qualification/ExtremeAudit/Reference/VisualTelemetry.h"
#include "../Source/FreshDefaults.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#if defined(__linux__)
#include <time.h>
#endif
#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif
using Clock=std::chrono::steady_clock;
constexpr double pi=3.141592653589793238462643;
static void need(bool ok,const std::string& what){if(!ok)throw std::runtime_error(what);}
static_assert(slimlite::Engine::latency==96 && audit8::Engine::latency==96 &&
 audit6::Engine::latency==96 && audit4::Engine::latency==96 && audit16::Engine::latency==96,
 "Latency must remain unchanged");
static_assert(slimlite::Oversampler::L==4&&slimlite::Oversampler::N==129&&slimlite::InputConditioner::size==129,"Production 4x FIR and unchanged input filter");
static_assert(audit8::Oversampler::N==257&&audit6::Oversampler::N==193&&audit4::Oversampler::N==129,"FIR lengths");
template<class S> static S make(const death::Settings& a){
 S b;
#define COPY(x) b.x=a.x
 COPY(input);COPY(gain);COPY(boostGain);COPY(bass);COPY(mid);COPY(treble);COPY(presence);COPY(depth);COPY(volume);COPY(output);COPY(gateThreshold);COPY(scream);COPY(boost);COPY(bite);COPY(contour);COPY(preamp);COPY(cab);COPY(gate);
#undef COPY
 return b;
}
static death::Settings defaults(){
 death::Settings s;
#define V(x,id) s.x=purepreset::startupValue(id)
 V(input,"input");V(gain,"gain");V(boostGain,"boostGain");V(bass,"bass");V(mid,"mid");V(treble,"treble");V(presence,"presence");V(depth,"depth");V(volume,"volume");V(output,"output");V(gateThreshold,"gateThreshold");V(scream,"scream");
#undef V
 s.boost=purepreset::startupValue("boost")>.5;s.bite=purepreset::startupValue("bite")>.5;s.gate=purepreset::startupValue("gate")>.5;s.contour=false;s.preamp=false;s.cab=true;s.comp=false;
 return s;
}
static death::Settings profile(int i){
 auto s=defaults();
 if(i==1){s.input=18;s.gain=1;s.boostGain=1;s.bass=16;s.mid=-16;s.treble=0;s.presence=.7;s.depth=1;s.volume=1;s.output=6;s.gateThreshold=-38;s.boost=true;s.bite=true;s.scream=1;s.gate=true;}
 if(i==2){s.input=12;s.gain=1;s.boostGain=1;s.bass=16;s.mid=-16;s.treble=16;s.presence=1;s.depth=1;s.volume=1;s.output=6;s.gateThreshold=-55;s.boost=true;s.bite=true;s.scream=1;s.gate=false;}
 if(i==3){s.input=-10;s.gain=.12;s.boostGain=.2;s.bass=0;s.mid=0;s.treble=0;s.presence=.5;s.depth=.5;s.volume=.8;s.output=-6;s.boost=false;s.bite=false;s.scream=0;s.gate=false;}
 if(i==4){s.input=0;s.gain=.9;s.boostGain=.65;s.bass=4;s.mid=-4;s.treble=5;s.presence=.8;s.depth=.45;s.volume=.85;s.output=-18;s.boost=true;s.bite=true;s.scream=.6;s.gate=true;s.gateThreshold=-60;}
 if(i==5){s.input=0;s.gain=1;s.boostGain=1;s.bass=-16;s.mid=16;s.treble=16;s.presence=1;s.depth=0;s.volume=1;s.output=6;s.boost=true;s.bite=true;s.scream=1;s.gate=false;s.contour=true;}
 if(i==6){s.input=-24;s.gain=1;s.boostGain=.3;s.bass=16;s.mid=-16;s.treble=-16;s.presence=0;s.depth=1;s.volume=1;s.output=6;s.gateThreshold=-90;s.boost=false;s.bite=false;s.scream=0;s.gate=false;}
 return s;
}
// All data are deterministic synthesized diagnostic signals, not recordings.
static double pluck(double t,double f,int h,double phase=0.){
 if(t<0)return 0;
 double x=0;
 for(int k=1;k<=h;k++){
  const double a=(.86+.14*std::cos(k*1.7))/(std::pow(double(k),1.06));
  x+=a*std::exp(-t*(3.1+1.7*k))*std::sin(2*pi*f*k*t+phase*k);
 }
 return x;
}
static inline double clamp1(double x){return std::clamp(x,-.99,.99);}
static float stimulus(int type,size_t i,double fs,int channel=0){
 const double t=i/fs,phase=channel*.37;
 if(type==0){ // normal, different pick strengths, staggered plucks.
   double q=std::fmod(t,.29),f=55.+(int(t/.29)%3)*13.5;
   return float(clamp1(.38*pluck(q,f,16,phase)+.19*std::exp(-q*8)*std::sin(2*pi*2*f*q)));
 }
 if(type==1){ // Drop A chug attacks, full dynamic range / extreme palm muting.
   const double q=std::fmod(t,.074),f=(int(t/.074)%5==4?73.:55.);
   return float(clamp1(.89*std::exp(-q*85)*(std::sin(2*pi*f*q+phase)+.38*std::sin(2*pi*3*f*q)+.19*std::sin(2*pi*10*f*q)+.13*std::sin(2*pi*1730*q))));
 }
 if(type==2){ // moving, strong pinch-harmonic/pick squeal.
   double q=std::fmod(t,.38),f=997+631*(int(t/.38)%3);
   double p=2*pi*f*q+8.*std::sin(2*pi*6*q);
   return float(clamp1(.55*std::exp(-q*4)*(std::sin(p+phase)+.37*std::sin(2*p)+.17*std::sin(3*p))+.17*std::sin(2*pi*73*q)));
 }
 if(type==3){ // multi-string intermodulation.
   double q=std::fmod(t,.37);
   return float(clamp1(.31*pluck(q,55,12,phase)+.25*pluck(q,82.4,12)+.17*std::sin(2*pi*997*t)+.15*std::sin(2*pi*1531*t+phase)));
 }
 if(type==4){ // exponential test chirp up to 12 kHz, not musical content.
   const double a=std::log(12000./37.)/1.2;
   return float(.52*std::sin(2*pi*37.*std::expm1(a*t)/a+phase));
 }
 if(type==5){ // gate threshold, quiet signals, hard attacks, rests.
   double q=std::fmod(t,.3);int n=int(t/.3);
   double a=q<.065?0:q<.13?.000003:q<.19?.004:q<.26?(n%2?.79:.22):0;
   return float(a*(std::sin(2*pi*55*t+phase)+.2*std::sin(2*pi*317*t)));
 }
 if(type==6){ // steps, positive/negative impulses, near zero and recovery.
   const int n=int(i%(size_t(fs*.19)));
   if(n==0)return 1.5f;
   if(n==1)return -1.5f;
   if(n<fs*.015)return .65f;
   if(n<fs*.025)return -.82f;
   return 0.f;
 }
 // broadband deterministic noise and high-frequency intermodulation.
 uint32_t hash=uint32_t(i)*747796405u+2891336453u+uint32_t(channel)*1197u;
 hash=((hash>>((hash>>28u)+4u))^hash)*277803737u;hash=(hash>>22u)^hash;
 double noise=(double(hash)/4294967295.)*2-1;
 return float(clamp1(.19*noise+.35*std::sin(2*pi*973*t+phase)+.26*std::sin(2*pi*2879*t)+.15*std::sin(2*pi*6173*t)));
}
struct Buffer {
 std::array<std::vector<float>,2> ch;int channels=2,n=0;
 explicit Buffer(int capacity){for(auto& c:ch)c.resize(capacity);}
 int getNumSamples()const{return n;}int getNumChannels()const{return channels;}
 float* getWritePointer(int c){return ch[c].data();}const float* getReadPointer(int c)const{return ch[c].data();}
 void copyFrom(int d,int ds,const Buffer& from,int s,int ss,int len){std::copy_n(from.ch[s].begin()+ss,len,ch[d].begin()+ds);}
 void applyGain(int c,int start,int len,float gain){for(int i=start;i<start+len;++i)ch[c][i]*=gain;}
 void addFrom(int d,int ds,const Buffer& from,int s,int ss,int len,float gain){for(int i=0;i<len;++i)ch[d][ds+i]+=from.ch[s][ss+i]*gain;}
 void clear(int c,int start,int len){std::fill_n(ch[c].begin()+start,len,0.f);}
 float getMagnitude(int c,int start,int len)const{float m=0;for(int i=start;i<start+len;++i)m=std::max(m,std::abs(ch[c][i]));return m;}
};
struct OfficialCB {
 deathperf::Router router;std::array<deathperf::Engine,2> e;chug::Telemetry visual;vtplus::Tuner tuner;purevisual::ClipMonitor monitor;
 std::atomic<float> meterIn{0},meterOut{0},gateActivity{1},meterRawOut{0},compGr{0},clipVisualLevel{0};std::atomic<unsigned> tick{0};double rate=48000;
 void prepare(double fs,const death::Settings& s){rate=fs;router.reset();for(auto& v:e)v.prepare(fs,s,true,true);visual.prepare(fs);tuner.prepare(fs);monitor.reset();}
 void run(Buffer& b,int in,int out,const death::Settings& s){
  int nc=std::min(2,in),tuneChannels=std::min(nc,b.getNumChannels());
  if(tuneChannels>0&&b.n>0){int selected=0;if(tuneChannels>1&&b.getMagnitude(1,0,b.n)>b.getMagnitude(0,0,b.n))selected=1;tuner.push(b.getReadPointer(selected),b.n);visual.input(b.getReadPointer(selected),b.n);}
  auto st=router.process(b,nc,out,e,s);nc=st.nc;
  if(b.channels>0&&b.n>0)visual.output(b.getReadPointer(0),b.n);
  gateActivity.store(st.go);for(int ch=nc;ch<b.channels;++ch)b.clear(ch,0,b.n);
  const auto decay=float(std::exp(-b.n/(rate*.24)));
  meterIn.store(std::max(st.ip,meterIn.load()*decay));meterOut.store(std::max(st.op,meterOut.load()*decay));meterRawOut.store(std::max(st.rawPeak,meterRawOut.load()*decay));compGr.store(std::max(st.cg,compGr.load()*decay),std::memory_order_relaxed);clipVisualLevel.store(monitor.update(st.overloadPeak,st.clippedSamples,nc*b.n,float(b.n/rate)),std::memory_order_relaxed);tick.fetch_add(1,std::memory_order_relaxed);
 }
};
template<typename R,typename E,typename S> struct CB {
 R router;std::array<E,2> e;
 void prepare(double fs,const death::Settings& s){router.reset();for(auto& v:e)v.prepare(fs,make<S>(s),true,true);}
 void run(Buffer& b,int in,int out,const death::Settings& s){int nc=router.process(b,in,out,e,make<S>(s));for(int c=nc;c<b.channels;++c)b.clear(c,0,b.n);}
};
using Base=CB<slimlite::Router,slimlite::Engine,slimlite::Settings>;
using Opt8=CB<audit8::Router,audit8::Engine,audit8::Settings>;
using Tail8=CB<audit8tail::Router,audit8tail::Engine,audit8tail::Settings>;
using Opt6=CB<audit6::Router,audit6::Engine,audit6::Settings>;
using Opt4=CB<audit4::Router,audit4::Engine,audit4::Settings>;
using Raw4=CB<audit4raw::Router,audit4raw::Engine,audit4raw::Settings>;
struct Scenario{int in,out;bool duplicate,silentRight;};
static Scenario scenario(int layout,int phase){
 switch(layout){
 case 0:return {1,1,false,false};case 1:return {1,2,false,false};
 case 2:return {2,2,false,false};case 3:return {2,1,false,false};
 case 4:return {2,2,true,false};case 5:return {2,1,true,false};
 case 6:return {2,2,false,true};
 case 7:if(phase%4==0)return {1,2,false,false};if(phase%4==1)return {2,2,true,false};if(phase%4==2)return {2,2,false,false};return {1,1,false,false};
 case 8:if(phase%4==0)return {2,2,true,false};if(phase%4==1)return {2,1,true,false};if(phase%4==2)return {1,2,false,false};return {2,2,false,true};
 default:if(phase%4==0)return {1,1,false,false};if(phase%4==1)return {1,2,false,false};if(phase%4==2)return {2,2,true,false};return {2,1,false,false};
 }
}
static void fill(Buffer& b,Scenario s,size_t pos,double fs,int signalType,bool includeFaults){
 b.channels=std::max(s.in,s.out);
 for(int i=0;i<b.n;++i){
  size_t p=pos+i;
  float a=stimulus(signalType,p,fs,0);
  // A pristine exact-zero prefix, alternating sign zero, subnormal, nonfinite inputs.
  if(p<size_t(.012*fs))a=(p%2)?0.f:-0.f;
  if(includeFaults&&p==133)a=std::numeric_limits<float>::quiet_NaN();
  if(includeFaults&&p==349)a=std::numeric_limits<float>::infinity();
  if(includeFaults&&p==487)a=std::numeric_limits<float>::denorm_min();
  b.ch[0][i]=a;
  if(b.channels>1)b.ch[1][i]=s.in==1?.321f:s.duplicate?a:s.silentRight?0.f:stimulus(signalType,p,fs,1);
 }
}
static void exactRate(int fs){
 uint64_t samples=0,blocks=0,checks4=0;int cases=0;double peak=0;
 for(int cap:{32,64,128,256,512,1024})for(int layout=0;layout<10;++layout)for(int mode=0;mode<3;++mode){
  OfficialCB ref;Base prior;Opt8 optimized;Tail8 tail;Raw4 raw4;Opt4 opt4;
  const auto s0=profile(mode==0?0:mode==1?2:3);
  ref.prepare(fs,s0);prior.prepare(fs,s0);optimized.prepare(fs,s0);tail.prepare(fs,s0);raw4.prepare(fs,s0);opt4.prepare(fs,s0);
  Buffer original(cap),a(cap),b(cap),c(cap),d(cap),e(cap),f(cap);
  for(size_t pos=0;pos<size_t(fs*.24);){
   auto sc=scenario(layout,int(pos/(fs*.06)));
   original.n=std::min(cap,int(fs*.24-pos));
   fill(original,sc,pos,fs,(layout+mode)%8,mode==2);
   a=b=c=d=e=f=original;
   auto settings=(mode==2?profile(1+int(pos/(fs*.025))%6):s0);
   ref.run(a,sc.in,sc.out,settings);prior.run(b,sc.in,sc.out,settings);optimized.run(c,sc.in,sc.out,settings);tail.run(f,sc.in,sc.out,settings);
   raw4.run(d,sc.in,sc.out,settings);opt4.run(e,sc.in,sc.out,settings);
   for(int ch=0;ch<a.channels;++ch)for(int k=0;k<a.n;++k){
    float x=a.ch[ch][k],y=b.ch[ch][k],z=c.ch[ch][k],u=d.ch[ch][k],v=e.ch[ch][k];
    if(std::memcmp(&x,&z,4)||std::memcmp(&x,&f.ch[ch][k],4)||std::memcmp(&u,&v,4)||std::memcmp(&y,&u,4)){
     std::cerr<<"Mismatch "<<fs<<" cap "<<cap<<" layout "<<layout<<" mode "<<mode<<" pos "<<pos+k<<" channel "<<ch<<" ref8/production4/opt8/raw4/opt4 "<<std::hexfloat<<x<<" "<<y<<" "<<z<<" "<<u<<" "<<v<<std::defaultfloat<<"\n";
     throw std::runtime_error("Bitwise equality failed");
    }
    need(std::isfinite(z)&&std::abs(z)<=.950001f&&std::isfinite(v)&&std::abs(v)<=.950001f,"nonfinite output or limiter regression");
    peak=std::max(peak,double(std::abs(z)));++samples;++checks4;
   }
   ++blocks;pos+=a.n;
  }
  ++cases;
 }
 std::cout<<"PASS rate="<<fs<<" cases="<<cases<<" samples_8x_backup="<<samples<<" samples_production4_vs_selected4_vs_raw4="<<checks4<<" blocks="<<blocks<<" peak="<<peak<<" max_difference=0\n";
}
template<typename E,typename S> static std::vector<float> render(const std::vector<float>& input,int rate,int initial,int mode,int block=128){
 auto s=profile(initial);E eng;eng.prepare(rate,make<S>(s),true,true);
 std::vector<float> output(input.size());
 for(size_t i=0;i<input.size();i++){
   if(i%block==0){ if(mode==7)s=profile(int(i/(rate*.075))%7); eng.settings(make<S>(s)); }
   auto y=eng.run(input[i]);need(std::isfinite(y)&&std::abs(y)<=.950001,"nonfinite output or limiter regression");
   output[i]=float(y);
 }
 return output;
}
static std::vector<float> renderOfficial(const std::vector<float>& input,int rate,int initial,int mode,int block=128){
 auto s=profile(initial);deathperf::Engine e;e.prepare(rate,s,true,true);std::vector<float> output(input.size());
 for(size_t i=0;i<input.size();i++){
  if(i%block==0){if(mode==7)s=profile(int(i/(rate*.075))%7);e.settings(s);}
  double y=e.run(input[i]);need(std::isfinite(y)&&std::abs(y)<=.950001,"official numerical issue");output[i]=float(y);
 }
 return output;
}
static void writeInterleaved(const std::filesystem::path& file,const std::vector<const std::vector<float>*>& tracks){
 std::ofstream f(file,std::ios::binary);need(f.good(),"can't write render");
 std::vector<float> interleaved;interleaved.resize(tracks[0]->size()*tracks.size());
 for(size_t i=0;i<tracks[0]->size();i++)for(size_t k=0;k<tracks.size();k++)interleaved[i*tracks.size()+k]=(*tracks[k])[i];
 f.write(reinterpret_cast<const char*>(interleaved.data()),interleaved.size()*sizeof(float));need(f.good(),"write failed");
}
static void toneRenders(int fs,const std::filesystem::path& folder){
 std::filesystem::create_directories(folder);
 std::vector<float> input(size_t(fs*1.2));
 for(int kind=0;kind<8;++kind){
  for(size_t i=0;i<input.size();i++)input[i]=stimulus(kind,i,fs);
  for(int p=0;p<8;p++){
   int initial=p==7?0:p;
   auto r=renderOfficial(input,fs,initial,p);
   auto o=render<audit8::Engine,audit8::Settings>(input,fs,initial,p);
   auto s=render<audit6::Engine,audit6::Settings>(input,fs,initial,p);
   auto q=render<audit4::Engine,audit4::Settings>(input,fs,initial,p);
   auto selected=render<slimlite::Engine,slimlite::Settings>(input,fs,initial,p);
   need(std::memcmp(q.data(),selected.data(),q.size()*sizeof(float))==0,"Production 4x differs from selected 4x audition");
   need(std::memcmp(r.data(),o.data(),r.size()*sizeof(float))==0,"tone render 8x not bit-identical");
   writeInterleaved(folder/("tone_"+std::to_string(fs)+"_"+std::to_string(kind)+"_"+std::to_string(p)+".f32"),{&input,&r,&s,&q});
  }
  std::cout<<"Tone renders "<<fs<<" Hz stimulus "<<kind<<"/7 complete\n"<<std::flush;
 }
}
static void verifyPriorAudition(int fs,const std::filesystem::path& folder){
 uint64_t count=0;int cases=0;
 for(int kind=0;kind<8;++kind)for(int p=0;p<8;++p){
   auto path=folder/("tone_"+std::to_string(fs)+"_"+std::to_string(kind)+"_"+std::to_string(p)+".f32");
   std::ifstream f(path,std::ios::binary);need(f.good(),"Missing frozen prior audition render");
   std::vector<float> data(size_t(fs*1.2)*4);
   f.read(reinterpret_cast<char*>(data.data()),data.size()*sizeof(float));need(f.gcount()==std::streamsize(data.size()*sizeof(float)),"Truncated audition file");
   std::vector<float> input(data.size()/4);
   for(size_t i=0;i<input.size();++i)input[i]=data[4*i];
   auto out=render<slimlite::Engine,slimlite::Settings>(input,fs,p==7?0:p,p);
   for(size_t i=0;i<input.size();++i){if(std::memcmp(&out[i],&data[4*i+3],sizeof(float))!=0){std::cerr<<"Audition mismatch "<<fs<<" "<<kind<<" "<<p<<" "<<i<<"\n";throw std::runtime_error("Production differs from frozen Blind A source");}++count;}
   ++cases;
 }
 std::cout<<"PASS FROZEN_BLIND_A rate="<<fs<<" cases="<<cases<<" samples="<<count<<" delta=0\n";
}
static void reproduceAudition(int fs){
 uint64_t count=0;int cases=0;
 std::vector<float> input(size_t(fs*1.2));
 for(int kind=0;kind<8;++kind){
  for(size_t i=0;i<input.size();++i)input[i]=stimulus(kind,i,fs);
  for(int p=0;p<8;++p){
   auto selected=render<audit4::Engine,audit4::Settings>(input,fs,p==7?0:p,p);
   auto final=render<slimlite::Engine,slimlite::Settings>(input,fs,p==7?0:p,p);
   need(std::memcmp(selected.data(),final.data(),final.size()*sizeof(float))==0,"Production differs from regenerated selected 4x");
   count+=final.size();++cases;
  }
 }
 std::cout<<"PASS REGENERATED_BLIND_A rate="<<fs<<" cases="<<cases<<" samples="<<count<<" delta=0\n";
}
static void aliases(int fs,const std::filesystem::path& folder){
 std::filesystem::create_directories(folder);
 for(int freq:{73,311,997,1531,2573,3863,5347,7163}){
  std::vector<float> in(size_t(fs*2));
  for(size_t i=0;i<in.size();i++)in[i]=float(.63*std::sin(2*pi*freq*i/fs));
  for(int p:{0,2,5}){
   auto a=renderOfficial(in,fs,p,p);
   auto b=render<audit6::Engine,audit6::Settings>(in,fs,p,p);
   auto c=render<audit4::Engine,audit4::Settings>(in,fs,p,p);
   auto d=render<audit16::Engine,audit16::Settings>(in,fs,p,p);
   writeInterleaved(folder/("alias_"+std::to_string(fs)+"_"+std::to_string(freq)+"_"+std::to_string(p)+".f32"),{&in,&a,&b,&c,&d});
  }
  std::cout<<"Alias probe "<<fs<<" Hz "<<freq<<" Hz complete\n"<<std::flush;
 }
}
static double cpuNow(){
#if defined(__linux__)
 timespec t{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t);return t.tv_sec+t.tv_nsec*1e-9;
#else
 return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
#endif
}
struct Perf{double cpu=0,wall=0,p99=0;int over=0;};
template<class C> static Perf timeCase(double rate,int block,int layout,int kind,bool automation,double seconds){
 auto sc=scenario(layout,0);Buffer b(block),orig(block);b.n=orig.n=block;orig.channels=b.channels=std::max(sc.in,sc.out);
 const auto init=profile(kind==1?1:0);C processor;processor.prepare(rate,init);
 const int blocks=int(rate*seconds/block);
 // Precompute sources outside callback timing; repeat 0.5 s of input.
 const int nsrc=int(rate*.5);std::vector<float> in0(nsrc),in1(nsrc);
 for(int i=0;i<nsrc;++i){in0[i]=kind==0?0.f:stimulus(kind==1?1:2,i,rate,0);in1[i]=kind==0?0.f:stimulus(kind==1?1:2,i,rate,1);}
 std::vector<double> wall;wall.reserve(blocks);double cpu=0,wallSum=0;
 int over=0;volatile float sink=0;
 for(int j=0;j<blocks;++j){
  for(int i=0;i<block;++i){int k=(j*block+i)%nsrc;orig.ch[0][i]=in0[k];if(orig.channels==2)orig.ch[1][i]=sc.in==1?0.f:sc.duplicate?in0[k]:sc.silentRight?0.f:in1[k];}
  b=orig;auto settings=automation?profile((j/5)%7):init;
  double cpuStart=cpuNow();auto start=Clock::now();processor.run(b,sc.in,sc.out,settings);
  double dt=std::chrono::duration<double>(Clock::now()-start).count();double dc=cpuNow()-cpuStart;
  cpu+=dc;wallSum+=dt;wall.push_back(100*dt/(block/rate));over+=dt>block/rate;sink+=b.ch[0][block-1];
 }
 std::sort(wall.begin(),wall.end());
 double duration=blocks*block/rate;
 return {100*cpu/duration,100*wallSum/duration,wall[size_t(.99*wall.size())],over};
}
static Perf getPerf(int v,double fs,int n,int l,int k,bool a,double t){
 switch(v){
 case 0:return timeCase<OfficialCB>(fs,n,l,k,a,t);case 1:return timeCase<Base>(fs,n,l,k,a,t);
 case 5:return timeCase<Tail8>(fs,n,l,k,a,t);case 2:return timeCase<Opt8>(fs,n,l,k,a,t);case 3:return timeCase<Opt6>(fs,n,l,k,a,t);
 default:return timeCase<Opt4>(fs,n,l,k,a,t);
 }
}
static void final8bench(){
 std::cout<<"rate,buffer,layout,signal,automation,variant,median_thread_cpu_percent_budget,median_wall_percent_budget,median_p99_wall_percent_budget,sum_wall_overruns\n";
 for(int rate:{44100,48000,96000,192000})for(int n:{128,256})for(int layout:{1,4})for(int kind:{0,1}){
  std::array<std::array<Perf,5>,2> m{};
  for(int r=0;r<5;++r)for(int j=0;j<2;++j){int v=(j+r)%2;m[v][r]=getPerf(v==0?0:5,rate,n,layout,kind,false,1.0);}
  for(int v=0;v<2;++v){
   std::array<double,5> cpu{},wall{},p99{};int over=0;for(int i=0;i<5;i++){cpu[i]=m[v][i].cpu;wall[i]=m[v][i].wall;p99[i]=m[v][i].p99;over+=m[v][i].over;}
   std::sort(cpu.begin(),cpu.end());std::sort(wall.begin(),wall.end());std::sort(p99.begin(),p99.end());
   std::cout<<rate<<','<<n<<','<<layout<<','<<kind<<",0,"<<(v==0?"official8":"final8tail")<<','<<std::fixed<<std::setprecision(4)<<cpu[2]<<','<<wall[2]<<','<<p99[2]<<','<<over<<"\n"<<std::flush;
  }
 }
}
static void bench(){
 std::cout<<"rate,buffer,layout,signal,automation,variant,median_thread_cpu_percent_budget,median_wall_percent_budget,median_p99_wall_percent_budget,sum_wall_overruns\n";
 struct Case{int fs,block,layout,kind;bool automation;};
 std::vector<Case> cases;
 for(int block:{128,256})for(int l:{1,2,4,6}){cases.push_back({48000,block,l,1,false});cases.push_back({48000,block,l,0,false});}
 cases.push_back({48000,128,1,2,true});cases.push_back({48000,256,2,2,true});cases.push_back({44100,256,1,1,false});cases.push_back({96000,256,1,1,false});cases.push_back({192000,256,1,1,false});
 const char* names[]={"official8","production4","optimized8","optimized6","audition4"};
 for(auto c:cases){
  std::array<std::array<Perf,5>,5> m{};
  // Rotating order across five repetitions reduces warmup/scheduling bias.
  for(int r=0;r<5;r++)for(int j=0;j<5;j++){int v=(j+r)%5;m[v][r]=getPerf(v,c.fs,c.block,c.layout,c.kind,c.automation,1.0);}
  for(int v=0;v<5;++v){
   std::array<double,5> cpu{},wall{},p99{};int over=0;
   for(int i=0;i<5;i++){cpu[i]=m[v][i].cpu;wall[i]=m[v][i].wall;p99[i]=m[v][i].p99;over+=m[v][i].over;}
   std::sort(cpu.begin(),cpu.end());std::sort(wall.begin(),wall.end());std::sort(p99.begin(),p99.end());
   std::cout<<c.fs<<","<<c.block<<","<<c.layout<<","<<c.kind<<","<<c.automation<<","<<names[v]<<","<<std::fixed<<std::setprecision(4)<<cpu[2]<<","<<wall[2]<<","<<p99[2]<<","<<over<<"\n"<<std::flush;
  }
 }
}
int main(int argc,char** argv){try{
#if defined(__SSE__) || defined(_M_X64)
 _mm_setcsr(_mm_getcsr()|0x8040);
#endif
 if(argc>=3&&std::string(argv[1])=="exact")exactRate(std::stoi(argv[2]));
 else if(argc>=4&&std::string(argv[1])=="tone")toneRenders(std::stoi(argv[2]),argv[3]);
 else if(argc>=4&&std::string(argv[1])=="verify-audition")verifyPriorAudition(std::stoi(argv[2]),argv[3]);
 else if(argc>=3&&std::string(argv[1])=="reproduce-audition")reproduceAudition(std::stoi(argv[2]));
 else if(argc>=4&&std::string(argv[1])=="alias")aliases(std::stoi(argv[2]),argv[3]);
 else if(argc>=2&&std::string(argv[1])=="bench")bench();
 else if(argc>=2&&std::string(argv[1])=="final8bench")final8bench();
 else throw std::runtime_error("audit exact <rate> | tone <rate> <folder> | alias <rate> <folder> | bench");
 return 0;}catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
