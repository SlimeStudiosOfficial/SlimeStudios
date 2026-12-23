#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace v02 {
constexpr double pi=3.14159265358979323846;
inline double db(double x){return std::pow(10.0,x/20.0);}
struct Settings {
    double input=0, gain=.68, boostGain=.45, bass=0, mid=0, treble=0, presence=.55, depth=.45, volume=.5, output=-6, gateThreshold=-60;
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
    double fs=48000,os=384000,env=0,gateEnv=1,sag=0,attack=0,release=0,gopen=0,gclose=0,sagK=0; int hold=0;
    Oversampler over; Biquad dc, tight, preShape, boostCut, inter1, inter2, stageLP, bass,mid,treble,biteEQ,pres,depth,postDC,cabHP,cabBody,cabMid,cabAttack,cabLP1,cabLP2,distShape;
    Smooth inG,gain,boostG,boostMix,volume,outG,cabMix,gateMix,modeMix,biteMix,contourMix,bassDb,midDb,trebleDb,presDb,depthDb,gateScale; unsigned tick=0;
    void prepare(double rate,const Settings& s={}){
        *this=Engine{};fs=rate;os=fs*Oversampler::L;over.prepare();
        dc.set(Biquad::HP,fs,29);tight.set(Biquad::LowShelf,os,145,.707,-10);preShape.set(Biquad::Peak,os,850,.75,3);boostCut.set(Biquad::LowShelf,os,280,.707,-9);inter1.set(Biquad::HP,os,78);inter2.set(Biquad::LowShelf,os,240,.707,-5);stageLP.set(Biquad::LP,os,9200);postDC.set(Biquad::HP,fs,28);
        cabHP.set(Biquad::HP,fs,65,.8);cabBody.set(Biquad::Peak,fs,115,.85,3.2);cabMid.set(Biquad::Peak,fs,560,.8,-3.5);cabAttack.set(Biquad::Peak,fs,2450,.9,4.0);cabLP1.set(Biquad::LP,fs,5200,.707);cabLP2.set(Biquad::LP,fs,5600,.707);distShape.set(Biquad::Peak,fs,900,.8,-3);
        attack=1-std::exp(-1/(fs*.0015));release=1-std::exp(-1/(fs*.045));gopen=1-std::exp(-1/(fs*.0008));gclose=1-std::exp(-1/(fs*.025));sagK=1-std::exp(-1/(os*.035));
        inG.init(db(s.input),fs);gain.init(s.gain,fs);boostG.init(s.boostGain,fs);boostMix.init(s.boost,fs);volume.init(s.volume,fs);outG.init(db(s.output),fs);cabMix.init(s.cab,fs);gateMix.init(s.gate,fs);modeMix.init(s.preamp,fs);biteMix.init(s.bite,fs);contourMix.init(s.contour,fs);bassDb.init(s.bass,fs);midDb.init(s.mid,fs);trebleDb.init(s.treble,fs);presDb.init((s.presence-.5)*14,fs);depthDb.init((s.depth-.5)*14,fs);gateScale.init(db(s.gateThreshold+60),fs);updateEQ();
    }
    void settings(const Settings& s){inG.t=db(s.input);gain.t=s.gain;boostG.t=s.boostGain;boostMix.t=s.boost;volume.t=s.volume;outG.t=db(s.output);cabMix.t=s.cab;gateMix.t=s.gate;modeMix.t=s.preamp;biteMix.t=s.bite;contourMix.t=s.contour;bassDb.t=s.bass;midDb.t=s.mid;trebleDb.t=s.treble;presDb.t=(s.presence-.5)*14;depthDb.t=(s.depth-.5)*14;gateScale.t=db(s.gateThreshold+60);}
    void updateEQ(){bass.set(Biquad::LowShelf,fs,145,.707,bassDb.v);mid.set(Biquad::Peak,fs,1000,.78,midDb.v);treble.set(Biquad::HighShelf,fs,2200+1800*contourMix.v,.707,trebleDb.v);biteEQ.set(Biquad::Peak,fs,2200-900*contourMix.v,.85,5*biteMix.v);pres.set(Biquad::HighShelf,os,3000,.707,presDb.v);depth.set(Biquad::LowShelf,os,105,.707,depthDb.v);}
    static double tube(double x,double bias){return std::tanh(x+bias)-std::tanh(bias);}
    double run(double input){
        const double ig=inG.step(),g=gain.step(),bg=boostG.step(),bm=boostMix.step(),v=volume.step(),og=outG.step(),cm=cabMix.step(),gm=gateMix.step(),mm=modeMix.step();
        biteMix.step();contourMix.step();bassDb.step();midDb.step();trebleDb.step();presDb.step();depthDb.step();if((tick++&31)==0)updateEQ();
        double x=dc.run(input*ig);double mag=std::abs(x);env+=(mag-env)*(mag>env?attack:release);const double gs=gateScale.step();if(env>.006*gs)hold=int(.035*fs);else if(hold>0)--hold;double target=(hold>0||env>.0025*gs)?1.:0.;gateEnv+=(target-gateEnv)*(target>gateEnv?gopen:gclose);x*=1-gm+gm*gateEnv;
        const double drive1=db(10+24*g),drive2=db(4+14*g),drive3=db(1+8*g);
        double y=over.run(x,[&](double u){
            u=preShape.run(tight.run(u));double bu=boostCut.run(u);bu=tube(bu*db(5+17*bg),.04)*.85;u+=(bu-u)*bm;
            double a=tube(u*drive1,.075);a=inter1.run(a);double b=tube(a*drive2,.14);b=inter2.run(b);double c=tube(b*drive3,-.09);c=stageLP.run(c);
            double shaped=pres.run(depth.run(c));sag+=(std::abs(shaped)-sag)*sagK;double powerDrive=.75+1.9*v;double pa=tube(shaped*powerDrive/(1+.32*v*sag),.035)/std::max(1.,powerDrive*.72);return c+(pa-c)*mm;
        });
        y=postDC.run(y);y=biteEQ.run(treble.run(mid.run(bass.run(y))));double alt=distShape.run(y);y=alt+(y-alt)*mm;
        double cabY=cabLP2.run(cabLP1.run(cabAttack.run(cabMid.run(cabBody.run(cabHP.run(y))))));y+=(cabY-y)*cm;
        return y*db(-21+25*v)*og*.65;
    }
};
}
