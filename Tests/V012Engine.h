#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace v012 {
constexpr double pi=3.14159265358979323846;
inline double db(double x){return std::pow(10.0,x/20.0);}
struct Settings {
    double input=0, gain=.68, boostGain=.45, bass=0, mid=0, treble=0, presence=.55, depth=.45, volume=.5, output=-6, gateThreshold=-60;
    double scream=0;
    bool boost=false,bite=false,contour=false,preamp=true,cab=true,gate=true;
};
struct Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    void clear(){z1=z2=0;}
    double run(double x){double y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y;}
    enum Type{LP,HP,Peak,LowShelf,HighShelf};
    void set(Type t,double fs,double f,double q=.707,double gain=0){
        f=std::clamp(f,10.,fs*.45); double w=2*pi*f/fs,c=std::cos(w),s=std::sin(w),a=s/(2*q),A=std::pow(10.,gain/40.), B=2*std::sqrt(A)*a;
        double n0=1,n1=0,n2=0,d0=1,d1=0,d2=0;
        switch(t){
        case LP:n0=n2=(1-c)/2;n1=1-c;d0=1+a;d1=-2*c;d2=1-a;break;
        case HP:n0=n2=(1+c)/2;n1=-(1+c);d0=1+a;d1=-2*c;d2=1-a;break;
        case Peak:n0=1+a*A;n1=-2*c;n2=1-a*A;d0=1+a/A;d1=-2*c;d2=1-a/A;break;
        case LowShelf:n0=A*((A+1)-(A-1)*c+B);n1=2*A*((A-1)-(A+1)*c);n2=A*((A+1)-(A-1)*c-B);d0=(A+1)+(A-1)*c+B;d1=-2*((A-1)+(A+1)*c);d2=(A+1)+(A-1)*c-B;break;
        case HighShelf:n0=A*((A+1)+(A-1)*c+B);n1=-2*A*((A-1)+(A+1)*c);n2=A*((A+1)+(A-1)*c-B);d0=(A+1)-(A-1)*c+B;d1=2*((A-1)-(A+1)*c);d2=(A+1)-(A-1)*c-B;break;
        } b0=n0/d0;b1=n1/d0;b2=n2/d0;a1=d1/d0;a2=d2/d0;
    }
};
// 8x interpolation and decimation with a 257-tap Blackman-windowed sinc.
// Combined linear phase delay is 32 host samples.
struct Oversampler {
    static constexpr int L=8,N=257,H=33,latency=(N-1)/L;
    std::array<double,N> h{}; std::array<double,N+L> down{}; std::array<double,H> up{}; int ui=0,di=0;
    void prepare(){double sum=0;for(int i=0;i<N;++i){double k=i-(N-1)/2.;double fc=.445/L;double sinc=k==0?2*fc:std::sin(2*pi*fc*k)/(pi*k);h[i]=sinc*(.42-.5*std::cos(2*pi*i/(N-1))+.08*std::cos(4*pi*i/(N-1)));sum+=h[i];}for(auto& v:h)v/=sum;up.fill(0);down.fill(0);ui=di=0;}
    template<class F> double run(double x,F&& f){up[ui]=x;for(int p=0;p<L;++p){double v=0;int j=ui;for(int k=p;k<N;k+=L){v+=h[k]*up[j];if(--j<0)j=H-1;}down[di]=f(v*L);if(++di==N+L)di=0;}if(++ui==H)ui=0;double y=0;int j=di-1;if(j<0)j=N+L-1; // phase 0 of current host sample, not phase 7
        j-=L-1;if(j<0)j+=N+L;for(int k=0;k<N;++k){y+=h[k]*down[j];if(--j<0)j=N+L-1;}return y;}
};
struct Smooth {double v=0,t=0,k=.001;void init(double x,double fs,double ms=15){v=t=x;k=1-std::exp(-1/(fs*ms*.001));} double step(){return v+=(t-v)*k;}};
struct Engine {
    double fs=48000,os=384000,env=0,gateEnv=1,sag=0,attack=0,release=0,gopen=0,gclose=0,sagK=0; int hold=0; bool gateLatched=false;
    double rawOutput=0, voicedOutput=0, limiterGain=1, limiterRelease=0; int limiterHold=0;
    double postGate=1, postOpen=0, postClose=0;
    std::array<double,7> eqLast{}; bool eqReady=false;
    static constexpr double outputKnee=.95;
    // Static setting-dependent headroom, not a compressor or tone filter.
    static double headroomDb(double bass,double mid,double treble,double volume,double preamp,double cab){
        const double eq=std::max({0.,bass,mid,treble});
        return .60*eq*(1.-cab) + 12.*std::max(0.,volume-.5) + 3.*(1.-preamp);
    }
    Oversampler over; Biquad dc, tight, preShape, boostCut, inter1, inter2, stageLP, bass,mid,treble,biteEQ,pres,depth,postDC,cabHP,cabBody,cabMid,cabAttack,cabLP1,cabLP2,cabNotch,cabRes,cabEdge,distShape,distPres,distDepth,screamLow,screamMid,screamEdge;
    Smooth inG,gain,boostG,boostMix,volume,outG,cabMix,gateMix,modeMix,biteMix,contourMix,bassDb,midDb,trebleDb,presDb,depthDb,gateScale,screamMix; unsigned tick=0;
    void prepare(double rate,const Settings& s={}){
        *this=Engine{};fs=rate;os=fs*Oversampler::L;over.prepare();gateEnv=s.gate?0.:1.;postGate=gateEnv;
        postOpen=1-std::exp(-1/(fs*.00065));postClose=1-std::exp(-1/(fs*.045));
        limiterRelease=1-std::exp(-1/(fs*.090));
        dc.set(Biquad::HP,fs,29);tight.set(Biquad::LowShelf,os,145,.707,-10.0);preShape.set(Biquad::Peak,os,850,.75,3.0);boostCut.set(Biquad::LowShelf,os,280,.707,-9.0);inter1.set(Biquad::HP,os,62);inter2.set(Biquad::LowShelf,os,240,.707,-5.0);stageLP.set(Biquad::LP,os,10500);postDC.set(Biquad::HP,fs,28);
        cabHP.set(Biquad::HP,fs,57,.78);cabBody.set(Biquad::Peak,fs,105,1.05,2.0);cabMid.set(Biquad::Peak,fs,430,.85,-4.0);cabAttack.set(Biquad::Peak,fs,2350,.9,3.5);cabLP1.set(Biquad::LP,fs,4900,.8);cabLP2.set(Biquad::LP,fs,5300,.8);cabNotch.set(Biquad::Peak,fs,3300,2.1,-1.5);cabRes.set(Biquad::Peak,fs,1750,1.3,1.7);cabEdge.set(Biquad::Peak,fs,4100,1.0,2.5);distShape.set(Biquad::Peak,fs,900,.8,-4.5);
        screamLow.set(Biquad::LowShelf,os,230,.707,-11.0);screamMid.set(Biquad::Peak,os,850,.85,5.5);screamEdge.set(Biquad::Peak,os,2400,.85,2.5);
        attack=1-std::exp(-1/(fs*.0015));release=1-std::exp(-1/(fs*.060));gopen=1-std::exp(-1/(fs*.0008));gclose=1-std::exp(-1/(fs*.065));sagK=1-std::exp(-1/(os*.035));
        inG.init(db(s.input),fs);gain.init(s.gain,fs);boostG.init(s.boostGain,fs);boostMix.init(s.boost,fs);volume.init(s.volume,fs);outG.init(db(s.output),fs);cabMix.init(s.cab,fs);gateMix.init(s.gate,fs);modeMix.init(s.preamp,fs);biteMix.init(s.bite,fs);contourMix.init(s.contour,fs);bassDb.init(s.bass,fs);midDb.init(s.mid,fs);trebleDb.init(s.treble,fs);presDb.init((s.presence-.5)*10,fs);depthDb.init((s.depth-.5)*10,fs);gateScale.init(db(s.gateThreshold),fs);screamMix.init(s.scream,fs);updateEQ();
    }
    void settings(const Settings& s){inG.t=db(s.input);gain.t=s.gain;boostG.t=s.boostGain;boostMix.t=s.boost;volume.t=s.volume;outG.t=db(s.output);cabMix.t=s.cab;gateMix.t=s.gate;modeMix.t=s.preamp;biteMix.t=s.bite;contourMix.t=s.contour;bassDb.t=s.bass;midDb.t=s.mid;trebleDb.t=s.treble;presDb.t=(s.presence-.5)*10;depthDb.t=(s.depth-.5)*10;gateScale.t=db(s.gateThreshold);screamMix.t=std::clamp(s.scream,0.,1.);}
    void updateEQ(){const std::array<double,7> current{bassDb.v,midDb.v,trebleDb.v,contourMix.v,biteMix.v,presDb.v,depthDb.v}; if(eqReady && current==eqLast)return;eqLast=current;eqReady=true;bass.set(Biquad::LowShelf,fs,145,.707,bassDb.v);mid.set(Biquad::Peak,fs,1000,.78,midDb.v);treble.set(Biquad::HighShelf,fs,2500+1500*contourMix.v,.707,trebleDb.v);const double highBudget=1.0/(1.0+std::max(0.,trebleDb.v)/12.0);biteEQ.set(Biquad::Peak,fs,2200-700*contourMix.v,.85,3.5*biteMix.v*highBudget);const double presenceGain=presDb.v>0?presDb.v*highBudget:presDb.v;pres.set(Biquad::HighShelf,os,3300,.707,presenceGain);depth.set(Biquad::LowShelf,os,100,.707,depthDb.v);distPres.set(Biquad::HighShelf,os,3300,.707,presenceGain*.8);distDepth.set(Biquad::LowShelf,os,100,.707,depthDb.v*.8);}
    static double tube(double x,double bias){return std::tanh(x+bias)-std::tanh(bias);}
    double run(double input){
        const double ig=inG.step(),g=gain.step(),bg=boostG.step(),bm=boostMix.step(),v=volume.step(),og=outG.step(),cm=cabMix.step(),gm=gateMix.step(),mm=modeMix.step();
        biteMix.step();contourMix.step();bassDb.step();midDb.step();trebleDb.step();presDb.step();depthDb.step();if((tick++&31)==0)updateEQ();
        // Peak detector uses the post-input-trim signal, calibrated in dBFS.
        const double trimmed=input*ig; double x=dc.run(trimmed);double mag=std::abs(trimmed);env=std::max(mag,env*(1-release));const double gs=gateScale.step();if(env>=gs){gateLatched=true;hold=int(.080*fs);}else if(hold>0)--hold;else if(env<gs*.39810717055)gateLatched=false;double target=gateLatched?1.:0.;gateEnv+=(target-gateEnv)*(target>gateEnv?gopen:gclose);x*=1-gm+gm*gateEnv;
        const double sc=screamMix.step(), screamDrive=db(12*sc);
        const double drive1=db(6+30*g),drive2=db(0+20*g),drive3=db(-1+13*g);
        const double boostDrive=db(4+18*bg), powerDrive=.75+1.9*v;
        double y=over.run(x,[&](double u){
            // Optional tightening / mid-drive before the original preamp. At zero the original path is exact.
            const double voiced=screamEdge.run(screamMid.run(screamLow.run(u)));
            if(sc>1e-12){const double driven=voiced*screamDrive;u+=(tube(driven,.025)-u)*sc;}
            u=preShape.run(tight.run(u));double bu=boostCut.run(u);bu=tube(bu*boostDrive,.04)*.95;u+=(bu-u)*bm;
            double a=tube(u*drive1,.075);a=inter1.run(a);double b=tube(a*drive2,.14);b=inter2.run(b);double c=tube(b*drive3,-.09);c=stageLP.run(c);
            double shaped=pres.run(depth.run(c));sag+=(std::abs(shaped)-sag)*sagK;double pa=tube(shaped*powerDrive/(1+.32*v*sag),.035)/std::max(1.,powerDrive*.72);double dist=distPres.run(distDepth.run(c));return dist+(pa-dist)*mm;
        });
        y=postDC.run(y);y=biteEQ.run(treble.run(mid.run(bass.run(y))));double alt=distShape.run(y);y=alt+(y-alt)*mm;
        double cabY=cabLP2.run(cabLP1.run(cabEdge.run(cabNotch.run(cabRes.run(cabAttack.run(cabMid.run(cabBody.run(cabHP.run(y)))))))));y+=(cabY-y)*cm;
        // Linked input/output gate; slower release and wider hysteresis for sustain.
        // Linked output attenuation follows the same calibrated input latch.
        postGate+=(target-postGate)*(target>postGate?postOpen:postClose);
        if(postGate>1.-1e-9)postGate=1.; else if(postGate<1e-9)postGate=0.;
        y*=1-gm+gm*postGate;
        voicedOutput=y; // test tap before output trim/protection
        const double trim=headroomDb(bassDb.v,midDb.v,trebleDb.v,v,mm,cm);
        const double raw=y*db(-21+25*v-trim)*og*.65;
        rawOutput=raw; // read-only telemetry for visual overload detection
        // Peak gain control rather than per-sample waveshaping; 12 ms hold,
        // 90 ms release. No lookahead or added latency.
        const double magnitude=std::abs(raw);
        const double required=magnitude>outputKnee?outputKnee/magnitude:1.;
        if(required<limiterGain){limiterGain=required;limiterHold=int(.012*fs);}
        else if(limiterHold>0)--limiterHold;
        else limiterGain=std::min(required,limiterGain+(1.-limiterGain)*limiterRelease);
        if(limiterGain>1.-1e-12)limiterGain=1.;
        return raw*limiterGain;
    }
};
}
