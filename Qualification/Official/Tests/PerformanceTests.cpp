#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
#include "Engine.h"
#include "PerformanceEngine.h"
#include "PerformanceRouting.h"
#include <limits>
#include <stdexcept>
#include <type_traits>
static constexpr double pi=3.14159265358979323846;
struct Controls {
 double input,gain,scream,threshold,bass,mid,treble,presence,volume,output,boostGain,depth;
 bool boost,bite,gate,contour,comp;
};
static Controls preset(int type){
 Controls c{0,.9f,.6f,-60,4,-4,5,.8f,.85f,-18,.65f,.45f,true,true,true,false,false};
 switch(type) {
   case 1:c.bass=15.5;c.gain=1;c.input=4;c.volume=.95;c.output=-8;break;
   case 2:c.bass=16;c.mid=16;c.treble=16;c.gain=1;c.input=18;c.scream=1;c.boostGain=1;c.presence=1;c.depth=1;c.volume=1;c.output=6;c.contour=true;break;
   case 3:c.boost=false;c.bite=false;c.gain=.1;c.scream=0;break;
   case 4:c.comp=true;break;
   case 5:c.threshold=-28;break;
   case 6:c.input=-20;c.gate=false;c.boost=false;c.scream=0;c.gain=.4;c.bass=-8;c.treble=-8;break;
   case 7:c.gain=1;c.bass=15;c.treble=14;c.input=8;c.gate=false;c.comp=true;break;
 }
 return c;
}
template<class S> static S settings(Controls c){
 S s;s.input=c.input;s.gain=c.gain;s.scream=c.scream;s.gateThreshold=c.threshold;s.bass=c.bass;s.mid=c.mid;s.treble=c.treble;s.presence=c.presence;s.volume=c.volume;s.output=c.output;s.boostGain=c.boostGain;s.depth=c.depth;s.boost=c.boost;s.bite=c.bite;s.gate=c.gate;s.contour=c.contour;s.comp=c.comp;s.preamp=false;s.cab=true;return s;
}
static std::vector<double> testSignal(double sr,double seconds,int type){
 size_t n=size_t(sr*seconds);std::vector<double> x(n);
 const double notes[]={55,61.735,73.416,110,329.628,440,82.407,65.406};
 for(size_t i=0;i<n;++i){
   double t=i/sr;int p=int(t/.17);double beat=t-p*.17, f=notes[p%8];double a=0;
   for(int h=1;h<=18;++h){double amp=1./h;if(p%8==4||p%8==5)amp+=(h==5||h==7?.28:0);a+=amp*std::sin(2*pi*f*h*beat+.071*h*h)*std::exp(-beat*(4+.9*h));}
   double level=type>=1&&type<=2?.25:(type==7?.18:.075);
   if(type==6)level=.0005;
   x[i]=(beat>.13||p%13==12)?0:level*a*(1-std::exp(-beat*650));
 }
 return x;
}
struct Stats {
 long double error2=0, signal2=0;
 double maxErr=0, maxPeak=0,maxTelemetryError=0;
 uint64_t samples=0, doubleDiff=0,floatDiff=0,bad=0,clip=0,gateDiff=0,teleDiff=0;
 void add(double a,double b,double rawA,double rawB,double grA,double grB,double limitA,double limitB,bool gateA,bool gateB){
   ++samples;doubleDiff+=a!=b;floatDiff+=float(a)!=float(b);
   if(!std::isfinite(b))++bad;
   if(std::abs(b)>.95000000001)++clip;
   const double diff=a-b;error2+=(long double)diff*diff;signal2+=(long double)a*a;
   maxErr=std::max(maxErr,std::abs(diff));maxPeak=std::max(maxPeak,std::abs(b));
   maxTelemetryError=std::max({maxTelemetryError,std::abs(rawA-rawB),std::abs(grA-grB),std::abs(limitA-limitB)});
   gateDiff+=gateA!=gateB;teleDiff+=(rawA!=rawB||grA!=grB||limitA!=limitB);
 }
 double nullDb()const{return 10*std::log10(double(std::max((long double)1e-30,error2)/std::max((long double)1e-30,signal2)));}
};

static void require(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
#ifdef LILSLAM_PERF_EXACT
static constexpr bool exact=true;
#else
static constexpr bool exact=false;
#endif

// A minimal portable implementation of the buffer operations used by the
// production Router. Tests exercise the same routing code the JUCE wrapper calls.
struct Buffer {
    std::array<std::vector<float>,2> ch;
    int channels,n;
    Buffer(int c,int count):channels(c),n(count){for(auto& x:ch)x.resize(n);}
    int getNumSamples()const{return n;}
    int getNumChannels()const{return channels;}
    float* getWritePointer(int c){return ch[c].data();}
    void copyFrom(int d,int ds,const Buffer& from,int s,int ss,int len){std::copy_n(from.ch[s].begin()+ss,len,ch[d].begin()+ds);}
    void applyGain(int c,int start,int len,float gain){for(int i=start;i<start+len;++i)ch[c][i]*=gain;}
    void addFrom(int d,int ds,const Buffer& from,int s,int ss,int len,float gain){for(int i=0;i<len;++i)ch[d][ds+i]+=from.ch[s][ss+i]*gain;}
    void clear(int c,int start,int len){std::fill_n(ch[c].begin()+start,len,0.f);}
    float getMagnitude(int c,int start,int len){float v=0;for(int i=start;i<start+len;++i)v=std::max(v,std::abs(ch[c][i]));return v;}
};
// Independent reference uses the original processor's copy-before-DSP behavior.
static deathperf::ChannelStats referenceRoute(Buffer& buf,int input,int output,
                       std::array<death::Engine,2>& engines,const death::Settings& s){
    deathperf::ChannelStats st;st.nc=input;
    int n=buf.getNumSamples();
    if(st.nc==1&&output==2&&buf.getNumChannels()>=2){buf.copyFrom(1,0,buf,0,0,n);st.nc=2;}
    for(int ch=0;ch<st.nc;++ch){
        auto* p=buf.getWritePointer(ch);auto& e=engines[ch];e.settings(s);
        for(int i=0;i<n;++i){
            float x=std::isfinite(p[i])?p[i]:0;auto y=e.run(x);
            const float inputMagnitude=(float)std::abs(x*e.inG.v);
            st.ip=std::max(st.ip,inputMagnitude);
            const float rawMagnitude=(float)std::abs(e.rawOutput);
            st.rawPeak=std::max(st.rawPeak,rawMagnitude);
            const float overload=purevisual::overloadMagnitude(inputMagnitude,rawMagnitude,(float)death::Engine::outputKnee);
            st.overloadPeak=std::max(st.overloadPeak,overload);st.clippedSamples+=(overload>=1.f);
            p[i]=std::isfinite(y)?(float)y:0;st.op=std::max(st.op,std::abs(p[i]));
        }
        st.go=std::max(st.go,(float)e.gateEnv);st.cg=std::max(st.cg,(float)e.compGr);
    }
    if(st.nc==2&&output==1&&buf.getNumChannels()>=2){
        buf.applyGain(0,0,n,.5f);buf.addFrom(0,0,buf,1,0,n,.5f);buf.clear(1,0,n);st.op=buf.getMagnitude(0,0,n);
    }
    return st;
}
static void routingTest(){
    int blocks=0; double worst=0; unsigned long long processed=0;
    for(double sr:{44100.,48000.,96000.,192000.}){
        auto x=testSignal(sr,1.6,2); auto z=testSignal(sr,1.6,0);
        for(int scenario=0;scenario<5;++scenario){
            std::array<death::Engine,2> ref;
            std::array<deathperf::Engine,2> opt;
            deathperf::Router router;
            auto s=settings<death::Settings>(preset(0));
            for(auto& e:ref)e.prepare(sr,s,true);
            for(auto& e:opt)e.prepare(sr,s,true,true);
            size_t pos=0;int b=0;
            while(pos<x.size()){
                int in=1,out=2;
                if(scenario==1){in=2;out=2;}
                if(scenario==2){in=2;out=1;}
                if(scenario==3){in=1;out=1;}
                if(scenario==4){if(b<30){in=1;out=2;}else if(b<60){in=2;out=2;}else if(b<90){in=1;out=1;}else{in=1;out=2;}}
                int len=std::min<int>(int(x.size()-pos),std::array<int,5>{1,16,64,257,1024}[b%5]);
                Buffer a(std::max(in,out),len);
                for(int i=0;i<len;++i){
                    a.ch[0][i]=float(x[pos+i]);a.ch[1][i]=float(z[pos+i]*.63);
                }
                if(b%97==0){a.ch[0][0]=std::numeric_limits<float>::quiet_NaN();if(in==2)a.ch[1][0]=std::numeric_limits<float>::infinity();}
                Buffer f=a;s=settings<death::Settings>(preset((b/11)%8));
                auto ra=referenceRoute(a,in,out,ref,s);auto rb=router.process(f,in,out,opt,s);
                require(ra.nc==rb.nc,"routing channel count");require(ra.clippedSamples==rb.clippedSamples,"routing clipping count");
                const double tol=exact?0:2e-5;
                require(std::abs(ra.ip-rb.ip)<=tol&&std::abs(ra.op-rb.op)<=tol&&std::abs(ra.rawPeak-rb.rawPeak)<=tol&&std::abs(ra.overloadPeak-rb.overloadPeak)<=tol&&std::abs(ra.go-rb.go)<=tol&&std::abs(ra.cg-rb.cg)<=tol,"routing meter/telemetry");
                for(int c=0;c<out;++c)for(int i=0;i<len;++i){
                    require(std::isfinite(f.ch[c][i]),"nonfinite route output");
                    double d=std::abs(double(a.ch[c][i])-f.ch[c][i]);worst=std::max(worst,d);require(d<=(exact?0:1e-6),"route output mismatch");++processed;
                }
                if(scenario==0) for(int i=0;i<len;++i)require(f.ch[0][i]==f.ch[1][i],"mono stereo copy mismatch");
                if(out==1 && f.channels==2)require(f.getMagnitude(1,0,len)==0,"stereo-to-mono right channel not cleared");
                ++blocks;++b;pos+=len;
            }
        }
    }
    printf("PASS routing: %d blocks, %llu output samples, max float error %.9g (mixed layouts, NaN/Inf, automation, telemetry)\n",blocks,processed,worst);
}
static void quality(){
    static_assert(deathperf::Oversampler::L==8 && deathperf::Oversampler::N==257, "oversampling changed");
    static_assert(deathperf::Engine::latency==96 && death::Engine::latency==96, "latency changed");
    double tanhErr=0;
    for(int i=-1200000;i<=1200000;++i){double x=i/50000.;tanhErr=std::max(tanhErr,std::abs(std::tanh(x)-deathperf::TanhTable::eval(x)));}
    require(tanhErr<2e-15,"tanh grid accuracy");printf("PASS tanh dense grid max abs error %.17g\n",tanhErr);
    Stats total;
    for(double sr:{44100.,48000.,96000.,192000.}) {
        for(int c=0;c<=9;++c){
            bool dyn=c>=8;bool general=c==9;
            auto x=testSignal(sr,dyn?1.42:.58,dyn?2:c);
            death::Engine ref;deathperf::Engine opt;
            auto s=settings<death::Settings>(preset(dyn?0:c));
            ref.prepare(sr,s,true); opt.prepare(sr,s,true,!general);
            Stats stats;
            for(size_t i=0;i<x.size();++i){
                int interval=int(sr*.13);
                if(dyn&&i%interval==0){s=settings<death::Settings>(preset((int(i)/interval)%8));if(general)s.preamp=((int(i)/interval)%3)==1;ref.settings(s);opt.settings(s);}
                double a=ref.run(x[i]),b=opt.run(x[i]);
                stats.add(a,b,ref.rawOutput,opt.rawOutput,ref.compGr,opt.compGr,ref.limiterGain,opt.limiterGain,ref.gateLatched,opt.gateLatched);
                require(std::isfinite(a)&&std::isfinite(b),"nonfinite engine sample");
            }
            require(stats.bad==0&&stats.clip==0&&stats.gateDiff==0,"invalid output, ceiling or gate divergence");
            require(stats.maxErr<=(exact?0:1e-7),"max engine error");
            require(stats.maxTelemetryError<=(exact?0:1e-5),"engine telemetry error");
            require(exact?stats.doubleDiff==0:stats.nullDb()<-130,"null threshold");
            printf("PASS %.0f Hz case %d: %llu samples, %.2f dB null, max abs %.9g\n",sr,c,(unsigned long long)stats.samples,stats.nullDb(),stats.maxErr);
            total.samples+=stats.samples;total.doubleDiff+=stats.doubleDiff;total.floatDiff+=stats.floatDiff;
            total.error2+=stats.error2;total.signal2+=stats.signal2;total.maxErr=std::max(total.maxErr,stats.maxErr);total.maxTelemetryError=std::max(total.maxTelemetryError,stats.maxTelemetryError);
        }fflush(stdout);
    }
    printf("TOTAL %s: %llu samples, %llu double differences, %llu float differences; null %.2f dB, max abs %.17g, max telemetry %.17g\n",exact?"exact":"combined",(unsigned long long)total.samples,(unsigned long long)total.doubleDiff,(unsigned long long)total.floatDiff,total.nullDb(),total.maxErr,total.maxTelemetryError);
    routingTest();
}
template<class E> static double speed(const std::vector<double>& x,int c,int count){
    std::array<E,2> engines;
    auto s=settings<death::Settings>(preset(c));
    for(auto& e:engines){if constexpr(std::is_same_v<E,deathperf::Engine>)e.prepare(48000,s,true,true);else e.prepare(48000,s,true);}
    auto start=std::chrono::steady_clock::now();double keep=0;
    for(size_t i=0;i<x.size();++i)for(int ch=0;ch<count;++ch){double y=engines[ch].run(x[i]);if(i%256==0)keep+=y;}
    volatile double sink=keep;(void)sink;
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
static void bench(){
    for(int c:{0,1,2,3,4,7}){
        auto x=testSignal(48000,2.2,c);std::array<double,5> a{},b{},stereoA{},stereoB{};
        for(int j=0;j<5;++j){
            if(j%2==0){a[j]=speed<death::Engine>(x,c,1);b[j]=speed<deathperf::Engine>(x,c,1);}
            else{b[j]=speed<deathperf::Engine>(x,c,1);a[j]=speed<death::Engine>(x,c,1);}
            stereoA[j]=speed<death::Engine>(x,c,2);stereoB[j]=speed<deathperf::Engine>(x,c,2);
        }
        for(auto* t:{&a,&b,&stereoA,&stereoB})std::sort(t->begin(),t->end());
        printf("BENCH case=%d original=%.3fms optimized=%.3fms reduction=%.2f%% true_stereo_reduction=%.2f%% projected_mono_to_stereo_reduction=%.2f%%\n",c,a[2],b[2],100*(1-b[2]/a[2]),100*(1-stereoB[2]/stereoA[2]),100*(1-b[2]/stereoA[2]));fflush(stdout);
    }
}
// Measured wrapper routing benchmark: same buffer fills, meter reductions,
 // original two-engine routing versus the actual candidate Router.
template<bool Candidate> static double routeSpeed(const std::vector<double>& x,int c,int inputs){
    using E=std::conditional_t<Candidate,deathperf::Engine,death::Engine>;
    std::array<E,2> engines;
    auto settingsNow=settings<death::Settings>(preset(c));
    for(auto& e:engines){if constexpr(Candidate)e.prepare(48000,settingsNow,true,true);else e.prepare(48000,settingsNow,true);}
    deathperf::Router router;Buffer buf(2,128);
    double sink=0;auto start=std::chrono::steady_clock::now();
    for(size_t pos=0;pos+128<=x.size();pos+=128){
        for(int j=0;j<128;++j){buf.ch[0][j]=float(x[pos+j]);buf.ch[1][j]=inputs==2?float(x[pos+j]*.74):0.f;}
        deathperf::ChannelStats st;
        if constexpr(Candidate)st=router.process(buf,inputs,2,engines,settingsNow);
        else st=referenceRoute(buf,inputs,2,engines,settingsNow);
        sink+=buf.ch[0][0]+buf.ch[1][0]+st.ip+st.op+st.cg+st.overloadPeak;
    }
    volatile double preventOptimizing=sink;(void)preventOptimizing;
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
static void routeBench(){
    for(int c:{0,1,2,3,4,7}){
        auto x=testSignal(48000,1.6,c);
        for(int input:{1,2}){
            std::array<double,3> a{},b{};
            for(int r=0;r<3;++r){
                if(r%2==0){a[r]=routeSpeed<false>(x,c,input);b[r]=routeSpeed<true>(x,c,input);}
                else{b[r]=routeSpeed<true>(x,c,input);a[r]=routeSpeed<false>(x,c,input);}
            }
            std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
            printf("ROUTE case=%d inputs=%d outputs=2 original=%.3fms optimized=%.3fms reduction=%.2f%%\n",c,input,a[1],b[1],100*(1-b[1]/a[1]));fflush(stdout);
        }
    }
}
int main(int argc,char**argv){
#if defined(__SSE__)
    _mm_setcsr(_mm_getcsr()|0x8040);
#endif
    try{if(argc>1&&std::strcmp(argv[1],"--bench")==0){bench();routeBench();}else if(argc>1&&std::strcmp(argv[1],"--route-bench")==0)routeBench();else quality();return 0;}
    catch(const std::exception& e){fprintf(stderr,"FAIL: %s\n",e.what());return 1;}
}
