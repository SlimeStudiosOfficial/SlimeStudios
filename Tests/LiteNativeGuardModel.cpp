// Portable model of the native host's exact same synthetic inputs, parameter
// automation, and gross 8x tone guard. Does not substitute for actual VST3 tests.
#define main archived_audit_main
#include "Lite4ProductionAudit.cpp"
#undef main
#include "../Source/LiteParameters.h"
static float nativeInput(int i,double fs,int ch){
 const double t=i/fs,pi=3.14159265358979323846,phase=ch*.34;
 if(t<.025||t>.46)return 0;
 if(t<.15)return float(.36*std::sin(2*pi*55*t+phase)+.09*std::sin(2*pi*110*t));
 if(t<.30)return float(.8*std::exp(-90*std::fmod(t,.027))*(std::sin(2*pi*55*t+phase)+.25*std::sin(2*pi*330*t)));
 return float(.43*std::sin(2*pi*880*t+phase)+.18*std::sin(2*pi*3520*t));
}
static death::Settings toOfficial(const slimlite::RawValues& raw){
 auto a=slimlite::makeSettings(raw);death::Settings b;
#define COPY(x) b.x=a.x
 COPY(input);COPY(gain);COPY(boostGain);COPY(bass);COPY(mid);COPY(treble);COPY(presence);COPY(depth);COPY(volume);COPY(output);COPY(gateThreshold);COPY(scream);COPY(boost);COPY(bite);COPY(contour);COPY(preamp);COPY(cab);COPY(gate);
#undef COPY
 b.comp=false;return b;
}
static void normalized(slimlite::RawValues& raw,slimlite::Param i,float v){
 const auto& s=slimlite::specs[i];float x=s.min+v*(s.max-s.min);
 raw[i]=std::clamp(s.min+s.step*std::floor((x-s.min)/s.step+.5f),s.min,s.max);
}
int main(){try{
#if defined(__SSE__) || defined(_M_X64)
 _mm_setcsr(_mm_getcsr()|0x8040);
#endif
 uint64_t samples=0;int cases=0;double worstLevel=0.,worstError=-300.,peak=0.;
 for(double rate:{44100.,48000.,96000.,192000.})for(int n:{32,64,128,256,512,1024}){
  for(int routing=0;routing<8;++routing)for(int mode:{0,1}){
   int in=routing<2?1:2,out=(routing==0||routing==3||routing==5||routing==7)?1:2;
   bool dup=routing==4||routing==5,silent=routing==6||routing==7;
   auto raw=slimlite::initialValues();auto settings=toOfficial(raw);
   OfficialCB a;Base b;a.prepare(rate,settings);b.prepare(rate,settings);
   Buffer A(n),B(n);A.n=B.n=n;A.channels=B.channels=std::max(in,out);
   double sumRef=0.,sumLite=0.,sumErr=0.;uint64_t count=0;
   int p=0,step=-1;
   while(p<int(rate*.50)){
    int k=int(p/(rate*.125));
    if(mode&&k!=step){
     step=k;float v=k%2?1.f:.02f;
     for(auto x:{slimlite::Gain,slimlite::Bass,slimlite::Treble,slimlite::Input,slimlite::Output,slimlite::Scream,slimlite::Presence,slimlite::Volume,slimlite::Boost,slimlite::Bite,slimlite::Gate})
       normalized(raw,x,slimlite::specs[x].toggle?(k%2?1.f:0.f):v);
     settings=toOfficial(raw);
    }
    for(int c=0;c<A.channels;++c)for(int i=0;i<n;++i){
     float x=c<in?nativeInput(p+i,rate,dup?0:c):0.f;
     if(c==1&&silent)x=0;
     A.ch[c][i]=B.ch[c][i]=x;
    }
    a.run(A,in,out,settings);b.run(B,in,out,settings);
    for(int c=0;c<out;++c)for(int i=0;i<n;++i){
     float x=A.ch[c][i],y=B.ch[c][i];need(std::isfinite(x)&&std::isfinite(y)&&std::abs(y)<=.950001,"Numerical or peak protection regression");
     double d=double(x)-y;sumRef+=double(x)*x;sumLite+=double(y)*y;sumErr+=d*d;peak=std::max(peak,double(std::abs(y)));++count;++samples;
    }
    p+=n;
   }
   double rr=std::sqrt(sumRef/count),rl=std::sqrt(sumLite/count);
   double level=20.*std::log10(std::max(rl,1.e-15)/std::max(rr,1.e-15));
   double error=10.*std::log10(std::max(sumErr,1.e-30)/std::max(sumRef,1.e-30));
   if(rr>1.e-3){
     worstLevel=std::max(worstLevel,std::abs(level));worstError=std::max(worstError,error);
     if(std::abs(level)>1.0||error>-12.0){std::cerr<<"Tone guard fail rate="<<rate<<" buffer="<<n<<" routing="<<routing<<" mode="<<mode<<" level="<<level<<" error="<<error<<"\n";return 2;}
   }else if(rl>=.003){std::cerr<<"Quiet guard failed\n";return 3;}
   ++cases;
  }
 }
 std::cout<<"PASS PORTABLE_NATIVE_GUARD_MODEL cases="<<cases<<" samples="<<samples<<" worst_level_abs_db="<<worstLevel<<" worst_relative_error_dbr="<<worstError<<" peak="<<peak<<"\n";
 return 0;}catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
