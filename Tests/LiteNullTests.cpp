#include "../Source/LiteRouting.h"
#include "../Qualification/ExtremeAudit/Source/Routing_4raw.h"
#include "../Source/FreshDefaults.h"
#include "../Qualification/Official/Source/PerformanceRouting.h"
#include "../Qualification/Official/Source/PlusTuner.h"
#include "../Qualification/Official/Source/VisualTelemetry.h"
#include <atomic>
#include <chrono>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>
#include <stdexcept>
#include <iomanip>
#include <limits>
#if defined(__linux__)
#include <time.h>
#endif
#if defined(__SSE__) || defined(_M_X64) || defined(_M_IX86)
#include <xmmintrin.h>
#endif
using Clock=std::chrono::steady_clock;
constexpr double pi=3.141592653589793238462643;
static void check(bool c,const char* m){if(!c)throw std::runtime_error(m);}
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
static slimlite::Settings lite(const death::Settings& a){
 slimlite::Settings b;
#define COPY(field) b.field=a.field
 COPY(input);COPY(gain);COPY(boostGain);COPY(bass);COPY(mid);COPY(treble);COPY(presence);COPY(depth);COPY(volume);COPY(output);COPY(gateThreshold);COPY(scream);COPY(boost);COPY(bite);COPY(contour);COPY(preamp);COPY(cab);COPY(gate);
#undef COPY
 return b;
}
static death::Settings defaults(){
 death::Settings s;
#define V(field,id) s.field=purepreset::startupValue(id)
 V(input,"input");V(gain,"gain");V(boostGain,"boostGain");V(bass,"bass");V(mid,"mid");V(treble,"treble");V(presence,"presence");V(depth,"depth");V(volume,"volume");V(output,"output");V(gateThreshold,"gateThreshold");V(scream,"scream");
#undef V
 s.boost=purepreset::startupValue("boost")>.5f;s.bite=purepreset::startupValue("bite")>.5f;s.gate=purepreset::startupValue("gate")>.5f;s.contour=false;s.preamp=false;s.cab=true;s.comp=false;return s;
}
static death::Settings automated(double t,int pattern){
 auto s=defaults();
 if(pattern==0)return s;
 if(t>.06){s.gain=.96;s.bass=16;s.mid=-14;s.treble=15;s.input=14;s.output=6;s.volume=.98;s.scream=.87;s.gateThreshold=-38;}
 if(t>.18){s.boost=false;s.bite=false;s.scream=0.;s.bass=-16;s.mid=13;s.treble=-16;s.input=-9;s.output=-20;s.gate=false;}
 if(t>.25){s.boost=true;s.bite=true;s.scream=1;s.bass=16;s.treble=16;s.presence=1;s.depth=1;s.volume=1;s.output=6;s.input=18;s.gate=true;s.gateThreshold=-32;}
 if(t>.38){s.gain=.2;s.input=-24;s.bass=-16;s.presence=0;s.depth=.1;s.gateThreshold=-90;s.contour=true;s.boostGain=.1;s.volume=.43;s.output=-30;}
 return s;
}
static float signal(size_t i,double fs,int ch,int pattern){
 const double t=i/fs, phase=ch*.123; double x=0;
 if(t<.025||t>.44)return 0;
 if(t<.12) x=.12*(std::sin(2*pi*55*t+phase)+.43*std::sin(2*pi*110*t+.4+phase)+.28*std::sin(2*pi*164.8*t+phase));
 else if(t<.25){double p=std::fmod(t,.024);x=.87*std::exp(-p*90)*(std::sin(2*pi*55*t+phase)+.24*std::sin(2*pi*330*t)+.09*std::sin(2*pi*1350*t));}
 else if(t<.34) x=.43*std::sin(2*pi*880*t+phase)+.18*std::sin(2*pi*1760*t)+.1*std::sin(2*pi*3520*t);
 else if(t<.40) x=(t<.365?.000001:.06)*std::sin(2*pi*73*t+phase);
 else x=.4*std::sin(2*pi*82.4*t+phase);
 if(pattern==2)x+=.045*std::sin(2*pi*7017*t);
 return float(x);
}
// Full official callback's read-only telemetry reproduced from pinned Plugin.cpp.
// This intentionally excludes the WebView/message-thread work in the portable benchmark.
struct OfficialCB{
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
  meterIn.store(std::max(st.ip,meterIn.load()*decay));meterOut.store(std::max(st.op,meterOut.load()*decay));meterRawOut.store(std::max(st.rawPeak,meterRawOut.load()*decay));compGr.store(std::max(st.cg,compGr.load()*decay),std::memory_order_relaxed);
  clipVisualLevel.store(monitor.update(st.overloadPeak,st.clippedSamples,nc*b.n,float(b.n/rate)),std::memory_order_relaxed);tick.fetch_add(1,std::memory_order_relaxed);
 }
};
// Independently audited rate-change-only control: exact 4x reference, not original 8x.
static audit4raw::Settings raw4(const death::Settings& a){
 audit4raw::Settings b;
#define COPY(field) b.field=a.field
 COPY(input);COPY(gain);COPY(boostGain);COPY(bass);COPY(mid);COPY(treble);COPY(presence);COPY(depth);COPY(volume);COPY(output);COPY(gateThreshold);COPY(scream);COPY(boost);COPY(bite);COPY(contour);COPY(preamp);COPY(cab);COPY(gate);
#undef COPY
 return b;
}
struct Reference4CB{
 audit4raw::Router router;std::array<audit4raw::Engine,2> e;
 void prepare(double fs,const death::Settings& s){router.reset();for(auto& v:e)v.prepare(fs,raw4(s),true,true);}
 void run(Buffer& b,int in,int out,const death::Settings& s){int nc=router.process(b,in,out,e,raw4(s));for(int ch=nc;ch<b.channels;++ch)b.clear(ch,0,b.n);}
};
struct LiteCB{
 slimlite::Router router;std::array<slimlite::Engine,2> e;
 void prepare(double fs,const death::Settings& s){router.reset();for(auto& v:e)v.prepare(fs,lite(s),true,true);}
 void run(Buffer& b,int in,int out,const death::Settings& s){int nc=router.process(b,in,out,e,lite(s));for(int ch=nc;ch<b.channels;++ch)b.clear(ch,0,b.n);}
};
static_assert(slimlite::Engine::latency==deathperf::Engine::latency&&slimlite::Engine::latency==96,"latency");
static_assert(slimlite::Oversampler::L==4&&slimlite::Oversampler::N==129&&slimlite::InputConditioner::size==129,"filter lengths");
struct Acc{uint64_t samples=0,blocks=0;double maxDiff=0,peak=0,energy=0;};
static void compare(const Buffer& a,const Buffer& b,Acc& acc){
 ++acc.blocks;for(int c=0;c<a.channels;++c)for(int i=0;i<a.n;++i){float x=a.ch[c][i],y=b.ch[c][i];double d=std::abs(double(x)-y);acc.maxDiff=std::max(acc.maxDiff,d);acc.peak=std::max(acc.peak,double(std::abs(y)));acc.energy+=double(y)*y;++acc.samples;
 check(std::isfinite(y)&&std::abs(y)<=.950001,"nonfinite or limiter regression");
 if(std::memcmp(&x,&y,sizeof(float))!=0){std::cerr<<"Null mismatch: raw4="<<std::hexfloat<<x<<" lite="<<y<<std::defaultfloat<<" delta="<<d<<" at sample "<<acc.samples<<'\n';throw std::runtime_error("strict null test failed");}
 }
}
static void quality(){
 Acc all;size_t cases=0;
 for(double fs:{44100.,48000.,96000.,192000.}){
  Acc rateAcc;
  for(int n:{32,64,128,256,512,1024})for(int layout:{0,1,2,3,4})for(int mode:{0,1}){
   Reference4CB a;LiteCB b;auto init=automated(0,mode);a.prepare(fs,init);b.prepare(fs,init);
   Buffer A(n),B(n);size_t index=0;
   while(index<size_t(fs*.50)){
    int in=layout==0||layout==1?1:2,out=layout==0||layout==3?1:2;
    if(layout==4){int phase=int(index/(fs*.125));in=(phase==0||phase==2)?1:2;out=phase==2?1:2;}
    A.channels=B.channels=std::max(in,out);A.n=B.n=std::min(n,int(fs*.50-index));
    for(int k=0;k<A.n;++k)for(int c=0;c<A.channels;++c){float x=c<in?signal(index+k,fs,c,mode):.72f;
     if(mode==1&&index+k==2001&&c==0)x=std::numeric_limits<float>::quiet_NaN();
     if(mode==1&&index+k==4001&&c==0)x=std::numeric_limits<float>::infinity();
     A.ch[c][k]=B.ch[c][k]=x;}
    auto s=automated(index/fs,mode);a.run(A,in,out,s);b.run(B,in,out,s);
    // Optimized router may defer additional bit-identical stereo histories. Output equality, including later divergent layouts, is the invariant.
    compare(A,B,rateAcc);index+=A.n;
   }
   ++cases;
  }
  check(rateAcc.energy>0.01,"silent suite");
  std::cout<<"PASS "<<fs<<" Hz: "<<rateAcc.samples<<" samples, "<<rateAcc.blocks<<" blocks, exact bits, peak "<<rateAcc.peak<<"\n"<<std::flush;
  all.samples+=rateAcc.samples;all.blocks+=rateAcc.blocks;all.maxDiff=std::max(all.maxDiff,rateAcc.maxDiff);
 }
 std::cout<<"PASS "<<cases<<" configurations, "<<all.samples<<" sample comparisons, "<<all.blocks<<" blocks, maximum difference "<<all.maxDiff<<" (digital null versus independent raw4 control)\n";
 std::cout<<"Engine state bytes (official8/candidate4): "<<sizeof(deathperf::Engine)<<"/"<<sizeof(slimlite::Engine)<<"\n";
}
template<class P>static double measure(P& proc,double rate,int n,int channels,bool sustained,int rounds){
 Buffer buf(n);buf.channels=channels;buf.n=n;
 const auto s=automated(sustained?.28:0.,1);proc.prepare(rate,s);std::vector<float> in(static_cast<size_t>(rate),0.f);
 for(size_t i=0;i<in.size();++i)in[i]=sustained?float(.44*std::sin(2*pi*55*i/rate)+.12*std::sin(2*pi*165*i/rate)):0;
 double time=0;volatile float sink=0;
 for(int r=0;r<rounds;++r)for(size_t pos=0;pos+n<=in.size();pos+=n){
   for(int c=0;c<channels;++c)std::copy_n(in.data()+pos,n,buf.ch[c].data());
   auto t=Clock::now();proc.run(buf,channels,channels,s);time+=std::chrono::duration<double>(Clock::now()-t).count();sink=sink+buf.ch[0][n-1];
 }
 return time/(rounds*(in.size()/n)*n/rate)*100.;
}
static void benchmark(){
 std::cout<<"Portable DSP callback processing time % of real-time budget; no GUI, no device, shared CPU. Three runs median.\n";
 std::cout<<"rate,buffer,channels,signal,official_percent,lite_percent,reduction_percent\n";
 for(double rate:{48000.,96000.,192000.})for(int n:{64,256})for(int c:{1,2})for(bool sig:{false,true}){
  std::array<double,3>x{},y{};for(int j=0;j<3;++j){OfficialCB a;LiteCB b;if(j%2){y[j]=measure(b,rate,n,c,sig,1);x[j]=measure(a,rate,n,c,sig,1);}else{x[j]=measure(a,rate,n,c,sig,1);y[j]=measure(b,rate,n,c,sig,1);}}
  std::sort(x.begin(),x.end());std::sort(y.begin(),y.end());
  std::cout<<rate<<','<<n<<','<<c<<','<<(sig?"sustained":"idle")<<','<<std::fixed<<std::setprecision(3)<<x[1]<<','<<y[1]<<','<<(1-y[1]/x[1])*100<<"\n"<<std::flush;
 }
}

static double threadCpuSeconds(){
#if defined(__linux__)
 timespec ts{};clock_gettime(CLOCK_THREAD_CPUTIME_ID,&ts);return double(ts.tv_sec)+ts.tv_nsec*1e-9;
#else
 return -1.;
#endif
}
static void stress(){
 std::cout<<"Sustained synthetic guitar / chug, silence and automation: mono input -> stereo output. Offline callbacks, no device or UI.\n";
 std::cout<<"rate,buffer,seconds,blocks,peak,mean_wall_budget_percent,p99_wall_budget_percent,wall_overruns,thread_cpu_overruns,p99_thread_cpu_budget_percent,max_difference\n";
 for(double rate:{44100.,48000.})for(int n:{128,256}){
  Reference4CB a; LiteCB b; auto init=defaults();a.prepare(rate,init);b.prepare(rate,init);
  Buffer A(n),B(n);A.channels=B.channels=2;A.n=B.n=n;
  Acc acc;std::vector<double> timings;timings.reserve(size_t(30*rate/n)+1);std::vector<double> cpuTimings;cpuTimings.reserve(timings.capacity());int over=0,cpuOver=0;double sum=0;
  for(size_t p=0;p+n<=size_t(rate*30);p+=n){
    auto s=automated(std::fmod(p/rate,.5),1);
    for(int i=0;i<n;++i){
      auto q=(p+i)%size_t(.5*rate);A.ch[0][i]=B.ch[0][i]=signal(q,rate,0,1);A.ch[1][i]=B.ch[1][i]=.3f;
    }
    a.run(A,1,2,s);double cpuStart=threadCpuSeconds();auto start=Clock::now();b.run(B,1,2,s);double pct=100.*std::chrono::duration<double>(Clock::now()-start).count()/(n/rate);double cpuPct=100.*(threadCpuSeconds()-cpuStart)/(n/rate);if(cpuStart>=0){cpuTimings.push_back(cpuPct);cpuOver+=(cpuPct>100.);}
    timings.push_back(pct);sum+=pct;over+=(pct>100.);compare(A,B,acc);
  }
  std::sort(timings.begin(),timings.end());std::sort(cpuTimings.begin(),cpuTimings.end());
  std::cout<<rate<<','<<n<<",30,"<<acc.blocks<<','<<acc.peak<<','<<sum/timings.size()<<','<<timings[size_t(.99*timings.size())]<<','<<over<<','<<(cpuTimings.empty()?-1:cpuOver)<<','<<(cpuTimings.empty()?-1.:cpuTimings[size_t(.99*cpuTimings.size())])<<','<<acc.maxDiff<<"\n"<<std::flush;
 }
}
int main(int argc,char**argv){try{
#if defined(__SSE__) || defined(_M_X64) || defined(_M_IX86)
 _mm_setcsr(_mm_getcsr()|0x8040);
#endif
 if(argc>1&&std::strcmp(argv[1],"--bench")==0)benchmark();else if(argc>1&&std::strcmp(argv[1],"--stress")==0)stress();else quality();
 return 0;}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}
