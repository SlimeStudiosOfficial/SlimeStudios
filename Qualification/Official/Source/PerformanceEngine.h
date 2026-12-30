#pragma once
// Isolated Lil Slam2 3.7.6 performance candidate; derived from the original AGPL-3.0 engine.
// Original tone, signal flow, filter coefficients, oversampling and latency are preserved.
#include "Engine.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace deathperf {
constexpr double pi=3.14159265358979323846;
inline double db(double x){return std::pow(10.0,x/20.0);}

struct TanhTable {
    inline static const std::array<double,321> table=[](){
       std::array<double,321> t{};
       for(int i=0;i<=320;++i)t[i]=std::tanh(i/16.0);
       return t;
    }();
    static double eval(double x) noexcept {
        const double ax=std::abs(x);
        if(ax>=20.)return std::copysign(1.,x);
        if(!(ax<20.))return x;  // NaN
        const int i=int(ax*16.+.5);
        const double d=ax-i*(1./16.), z=d*d;
        const double q=d*(1.+z*(-1./3.+z*(2./15.+z*(-17./315.+z*(62./2835.)))));
        const double t=table[i];
        return std::copysign((t+q)/(1.+t*q),x);
    }
};

using Settings = death::Settings;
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
// Final output voicing: bass punch with preserved attack and harmonic definition.
struct ToneMasterVoicing {
    Biquad low, warm, edge;
    void prepare(double fs){low.set(Biquad::LowShelf,fs,210,.707,4.5);warm.set(Biquad::HighShelf,fs,5800,.707,-2.0);edge.set(Biquad::Peak,fs,3600,1.6,-2.5);low.clear();warm.clear();edge.clear();}
    double run(double x){return edge.run(warm.run(low.run(x)));}
};
// 8x interpolation and decimation with a 257-tap Blackman-windowed sinc.
// Combined linear phase delay is 32 host samples.
struct Oversampler {
    static constexpr int L=8,N=257,H=33,latency=(N-1)/L,R=264;
    std::array<double,N> h{}; std::array<double,2*R> down{}; std::array<double,2*H> up{}; int ui=0,di=0;
    void prepare(){double sum=0;for(int i=0;i<N;++i){double k=i-(N-1)/2.;double fc=.445/L;double sinc=k==0?2*fc:std::sin(2*pi*fc*k)/(pi*k);h[i]=sinc*(.42-.5*std::cos(2*pi*i/(N-1))+.08*std::cos(4*pi*i/(N-1)));sum+=h[i];}for(auto& v:h)v/=sum;up.fill(0);down.fill(0);ui=di=0;}
    template<class F> double run(double x,F&& f){
        up[ui]=up[ui+H]=x;
        alignas(32) double v[L]{};
        for(int t=0;t<32;++t){
            const double s=up[ui+H-t];
            for(int p=0;p<L;++p) v[p]+=h[t*L+p]*s;
        }
        v[0]+=h[256]*up[ui+H-32];
        for(int p=0;p<L;++p){
            const double w=f(v[p]*L);
            down[di+p]=down[di+p+R]=w;
        }
        di+=L;if(di==R)di=0;
        if(++ui==H)ui=0;
        int j=di-L;if(j<0)j+=R;j+=R;
#ifdef LILSLAM_PERF_EXACT
        double y=0; for(int k=0;k<N;++k)y+=h[k]*down[j-k]; return y;
#else
        // Four independent accumulators expose parallelism without reducing FIR length.
        double y0=0,y1=0,y2=0,y3=0;
        for(int k=0;k<256;k+=4){y0+=h[k]*down[j-k];y1+=h[k+1]*down[j-k-1];y2+=h[k+2]*down[j-k-2];y3+=h[k+3]*down[j-k-3];}
        return ((y0+y1)+(y2+y3))+h[256]*down[j-256];
#endif
    }
};
struct Smooth {double v=0,t=0,k=.001;void init(double x,double fs,double ms=15){v=t=x;k=1-std::exp(-1/(fs*ms*.001));} double step(){return v+=(t-v)*k;}};
// Linear-phase, constant-delay input conditioning. No level-dependent gating.
// Filtering precedes all nonlinear stages; the input knob and gate calibration remain intact.
struct InputConditioner {
    static constexpr int delay=64, size=2*delay+1;
    std::array<double,size> h{}; std::array<double,2*size> history{}; int pos=0;
    double filtered=0, delayed=0;
    void prepare(double fs){
        // At elevated sample rates, widen the transition to retain the guitar's useful band.
        const double cutoff=std::max(4200.,fs*.026), fc=cutoff/fs;
        double sum=0; for(int i=0;i<size;++i){double k=i-delay;h[i]=(k==0?2*fc:std::sin(2*pi*fc*k)/(pi*k))*(.42-.5*std::cos(2*pi*i/(size-1))+.08*std::cos(4*pi*i/(size-1)));sum+=h[i];}
        for(auto& v:h)v/=sum;history.fill(0);pos=0;filtered=delayed=0;
    }
    static double strength(double gain,double treble,double inputGain){
        const double highGain=std::clamp((gain-.75)/.25,0.,1.);
        const double demand=std::max(std::clamp((treble-4.)/8.,0.,1.),std::clamp((inputGain-1.)/1.5,0.,1.));
        return .94*highGain*demand;
    }
    double run(double x,double mix){
        history[pos]=history[pos+size]=x;const int center=pos+size-delay;delayed=history[center];
        if(mix>0){double y=h[delay]*delayed;const int a=pos+size,b=pos+1;
#ifdef LILSLAM_PERF_EXACT
            for(int i=0;i<delay;++i)y+=h[i]*(history[a-i]+history[b+i]);
#else
            double a0=0,a1=0,a2=0,a3=0;
            for(int i=0;i<delay;i+=4){a0+=h[i]*(history[a-i]+history[b+i]);a1+=h[i+1]*(history[a-i-1]+history[b+i+1]);a2+=h[i+2]*(history[a-i-2]+history[b+i+2]);a3+=h[i+3]*(history[a-i-3]+history[b+i+3]);}
            y+=((a0+a1)+(a2+a3));
#endif
            filtered=y;
        }else filtered=delayed;
        if(++pos==size)pos=0;return delayed+mix*(filtered-delayed);
    }
};
// Zero-latency studio dynamics processor:
//   - Pre-amp input leveler: transparent FET/Opto soft-knee sustain & pick consistency right after INPUT LEVEL.
//   - Post-cab studio bus glue: 125 Hz sidechain HPF (tight palm-mutes with zero low-end pumping),
//     hybrid RMS/Peak detector, 11 ms punch-preserving attack, program-dependent 48-175 ms auto-release,
//     6 dB quadratic soft knee, 3.5:1 ratio, and 82% parallel punch blend with calibrated unity makeup.
struct StudioCompressor {
    Biquad scHP;
    double inEnv=0, inAtk=0, inRel=0;
    double rmsSq=0, rmsK=0, fastEnv=0, slowEnv=0;
    double busAtk=0, fastRel=0, slowRel=0, progK=0, progLevel=0;
    double grDb=0; // Live read-only gain reduction telemetry in dB (0..18)

    static double softKneeGrDb(double levelDb, double threshDb, double ratio, double kneeDb) noexcept {
        const double slope = 1.0 - (1.0 / ratio);
        const double over = levelDb - threshDb;
        const double halfK = 0.5 * kneeDb;
        if (over <= -halfK) return 0.0;
        if (over >=  halfK) return over * slope;
        const double d = over + halfK;
        return slope * (d * d) / (2.0 * kneeDb);
    }

    void prepare(double fs) {
        scHP.set(Biquad::HP, fs, 125.0, 0.707);
        scHP.clear();
        inEnv = 0.0;
        inAtk = 1.0 - std::exp(-1.0 / (fs * 0.014));
        inRel = 1.0 - std::exp(-1.0 / (fs * 0.120));
        rmsSq = 0.0;
        rmsK  = 1.0 - std::exp(-1.0 / (fs * 0.010));
        fastEnv = 0.0;
        slowEnv = 0.0;
        busAtk  = 1.0 - std::exp(-1.0 / (fs * 0.011));
        fastRel = 1.0 - std::exp(-1.0 / (fs * 0.048));
        slowRel = 1.0 - std::exp(-1.0 / (fs * 0.175));
        progK   = 1.0 - std::exp(-1.0 / (fs * 0.085));
        progLevel = 0.0;
        grDb = 0.0;
    }

    // Stage 1: Transparent pre-amp input leveler (responds directly to INPUT LEVEL & pick dynamics)
    double runInput(double x, double mix) {
        const double a = std::abs(x);
        inEnv += (a - inEnv) * (a > inEnv ? inAtk : inRel);
        const double lvlDb = 20.0 * std::log10(inEnv + 1e-9);
        const double gr = softKneeGrDb(lvlDb, -20.0, 2.4, 6.0);
        const double wet = x * db(1.6 - gr);
        return x + (wet - x) * mix;
    }

    // Stage 2: Post-cab studio bus glue compressor (calibrated to voicedOutput internal bus)
    double runBus(double y, double mix) {
        const double sc = scHP.run(y);
        const double scAbs = std::abs(sc);
        rmsSq += (sc * sc - rmsSq) * rmsK;
        const double scRms = std::sqrt(std::max(0.0, rmsSq));
        // Hybrid RMS + Peak detector for tight, distortion-free metal glue
        const double det = 0.62 * scRms + 0.38 * scAbs;

        // Program-dependent auto-release: quick 48 ms recovery on tight palm-mutes, smooth 175 ms on ringing chords
        progLevel += (scRms - progLevel) * progK;
        const double sustainFactor = std::clamp((progLevel - 0.18) / 0.75, 0.0, 1.0);
        const double relK = fastRel + sustainFactor * (slowRel - fastRel);

        fastEnv += (det - fastEnv) * (det > fastEnv ? busAtk : relK);
        slowEnv += (det - slowEnv) * (det > slowEnv ? (busAtk * 0.35) : slowRel);
        const double env = std::max(fastEnv, slowEnv * 0.82);

        const double lvlDb = 20.0 * std::log10(env + 1e-9);
        const double gr = std::min(14.0, softKneeGrDb(lvlDb, -3.5, 3.5, 6.0));
        grDb = gr * mix;

        // 82% wet / 18% dry NY parallel punch blend with calibrated unity makeup (+2.6 dB)
        const double compressed = y * db(2.6 - gr);
        const double wet = 0.82 * compressed + 0.18 * y;
        return y + (wet - y) * mix;
    }
};
struct Engine {
    double fs=48000,os=384000,env=0,gateEnv=1,sag=0,attack=0,release=0,gopen=0,gclose=0,sagK=0; int hold=0; bool gateLatched=false;
    double rawOutput=0, voicedOutput=0, preVoicingOutput=0, compGr=0, limiterGain=1, limiterRelease=0; int limiterHold=0;
    double postGate=1, postOpen=0, postClose=0;
    // Studio recovery is enabled only on the current live voicing path.
    double limiterEnvelope=0, limiterEnvelopeDecay=0, limiterQuietRelease=0;
    double lastG=-1,lastBG=-1,lastSC=-1,lastVolume=-1,lastTrim=-1;
    double drive1=1,drive2=1,drive3=1,boostDrive=1,screamDrive=1,outputDrive=1;
    std::array<double,7> eqLast{}; bool eqReady=false;
    static constexpr double outputKnee=.95;
    // Static setting-dependent headroom, not a compressor or tone filter.
    static double headroomDb(double bass,double mid,double treble,double volume,double preamp,double cab){
        const double eq=std::max({0.,bass,mid,treble});
        return .60*eq*(1.-cab) + 12.*std::max(0.,volume-.5) + 3.*(1.-preamp);
    }
    static constexpr int latency=Oversampler::latency+InputConditioner::delay;
    bool fixedDesktopPath=false; // opt in only for the desktop processor that permanently disables preamp mode
    bool toneMasterEnabled=false; ToneMasterVoicing toneMaster; StudioCompressor studioComp;
    InputConditioner inputConditioner; Oversampler over; Biquad dc, tight, preShape, boostCut, inter1, inter2, stageLP, bass,mid,treble,biteEQ,forwardEQ,fizzEQ,pres,depth,postDC,cabHP,cabBody,cabMid,cabAttack,cabLP1,cabLP2,cabNotch,cabRes,cabEdge,distShape,distPres,distDepth,screamLow,screamMid,screamEdge;
    Smooth inG,gain,boostG,boostMix,volume,outG,cabMix,gateMix,modeMix,biteMix,contourMix,bassDb,midDb,trebleDb,presDb,depthDb,gateScale,screamMix,compMix; unsigned tick=0;
    void prepare(double rate,const Settings& s={},bool master=false,bool desktopOnly=false){
        *this=Engine{};fixedDesktopPath=desktopOnly;
#ifndef LILSLAM_PERF_EXACT
        // Force the static table to initialize before the real-time callback.
        volatile double warm=TanhTable::eval(.123); (void)warm;
#endif
        fs=rate;os=fs*Oversampler::L;over.prepare();inputConditioner.prepare(fs);toneMasterEnabled=master;toneMaster.prepare(fs);studioComp.prepare(fs);gateEnv=s.gate?0.:1.;postGate=gateEnv;
        postOpen=1-std::exp(-1/(fs*.00065));postClose=1-std::exp(-1/(fs*.045));
        limiterRelease=1-std::exp(-1/(fs*.090));
        limiterEnvelopeDecay=std::exp(-1/(fs*.008));
        limiterQuietRelease=1-std::exp(-1/(fs*.024));
        dc.set(Biquad::HP,fs,29);tight.set(Biquad::LowShelf,os,145,.707,-10.0);preShape.set(Biquad::Peak,os,850,.75,3.0);boostCut.set(Biquad::LowShelf,os,280,.707,-9.0);inter1.set(Biquad::HP,os,62);inter2.set(Biquad::LowShelf,os,240,.707,-5.0);stageLP.set(Biquad::LP,os,10500);postDC.set(Biquad::HP,fs,28);
        // V0.25: original analytical cabinet voicing, tuned toward the supplied Theory of Mind stereo mix.
        // No measured cabinet IR or proprietary amplifier capture is used.
        cabHP.set(Biquad::HP,fs,78,.78);cabBody.set(Biquad::Peak,fs,135,1.05,12.0);cabMid.set(Biquad::Peak,fs,340,1.0,-3.8);cabAttack.set(Biquad::Peak,fs,2300,.85,0.5);cabLP1.set(Biquad::LP,fs,6100,.74);cabLP2.set(Biquad::LP,fs,6500,.71);cabNotch.set(Biquad::Peak,fs,4200,2.0,-0.6);cabRes.set(Biquad::Peak,fs,830,1.05,0.5);cabEdge.set(Biquad::Peak,fs,3650,1.25,2.6);distShape.set(Biquad::Peak,fs,900,.8,-4.5);
        screamLow.set(Biquad::LowShelf,os,230,.707,-11.0);screamMid.set(Biquad::Peak,os,850,.85,5.5);screamEdge.set(Biquad::Peak,os,2400,.85,2.5);
        attack=1-std::exp(-1/(fs*.0015));release=1-std::exp(-1/(fs*.060));gopen=1-std::exp(-1/(fs*.0008));gclose=1-std::exp(-1/(fs*.065));sagK=1-std::exp(-1/(os*.035));
        inG.init(db(s.input),fs);gain.init(s.gain,fs);boostG.init(s.boostGain,fs);boostMix.init(s.boost,fs);volume.init(s.volume,fs);outG.init(db(s.output),fs);cabMix.init(s.cab,fs);gateMix.init(s.gate,fs);modeMix.init(fixedDesktopPath?false:s.preamp,fs);biteMix.init(s.bite,fs);contourMix.init(s.contour,fs);bassDb.init(s.bass,fs);midDb.init(s.mid,fs);trebleDb.init(s.treble,fs);presDb.init((s.presence-.5)*10,fs);depthDb.init((s.depth-.5)*10,fs);gateScale.init(db(s.gateThreshold),fs);screamMix.init(s.scream,fs);compMix.init(s.comp?1.:0.,fs);updateEQ();
    }
    void settings(const Settings& s){inG.t=db(s.input);gain.t=s.gain;boostG.t=s.boostGain;boostMix.t=s.boost;volume.t=s.volume;outG.t=db(s.output);cabMix.t=s.cab;gateMix.t=s.gate;modeMix.t=fixedDesktopPath?false:s.preamp;biteMix.t=s.bite;contourMix.t=s.contour;bassDb.t=s.bass;midDb.t=s.mid;trebleDb.t=s.treble;presDb.t=(s.presence-.5)*10;depthDb.t=(s.depth-.5)*10;gateScale.t=db(s.gateThreshold);screamMix.t=std::clamp(s.scream,0.,1.);compMix.t=s.comp?1.:0.;}
    void updateEQ(){const std::array<double,7> current{bassDb.v,midDb.v,trebleDb.v,contourMix.v,biteMix.v,presDb.v,depthDb.v}; if(eqReady && current==eqLast)return;eqLast=current;eqReady=true;bass.set(Biquad::LowShelf,fs,145,.707,bassDb.v);mid.set(Biquad::Peak,fs,1000,.78,midDb.v);treble.set(Biquad::HighShelf,fs,2500+1500*contourMix.v,.707,trebleDb.v);const double highBudget=1.0/(1.0+std::max(0.,trebleDb.v)/12.0);biteEQ.set(Biquad::Peak,fs,2200-700*contourMix.v,.85,3.5*biteMix.v*highBudget);const double presenceGain=presDb.v>0?presDb.v*highBudget:presDb.v;pres.set(Biquad::HighShelf,os,3300,.707,presenceGain);depth.set(Biquad::LowShelf,os,100,.707,depthDb.v);distPres.set(Biquad::HighShelf,os,3300,.707,presenceGain*.8);distDepth.set(Biquad::LowShelf,os,100,.707,depthDb.v*.8);forwardEQ.set(Biquad::Peak,fs,2500+500*contourMix.v,1.2,2.5*std::max(0.,trebleDb.v)/16.+3*std::max(0.,presDb.v)/5.);fizzEQ.set(Biquad::HighShelf,fs,5900,.707,-3*std::max(0.,trebleDb.v)/16.);}
    static double tube(double x,double bias){
#ifdef LILSLAM_PERF_EXACT
        return std::tanh(x+bias)-std::tanh(bias);
#else
        return x==0.?0.:TanhTable::eval(x+bias)-std::tanh(bias);
#endif
    }
    double run(double input){
        const double ig=inG.step(),g=gain.step(),bg=boostG.step(),bm=boostMix.step(),v=volume.step(),og=outG.step(),cm=cabMix.step(),gm=gateMix.step(),mm=modeMix.step();
        biteMix.step();contourMix.step();bassDb.step();midDb.step();trebleDb.step();presDb.step();depthDb.step();if((tick++&31)==0)updateEQ();
        // Peak detector uses the post-input-trim signal, calibrated in dBFS.
        const double filteredInput=inputConditioner.run(input,InputConditioner::strength(g,trebleDb.v,ig));
        const double trimmed=inputConditioner.delayed*ig; double x=dc.run(filteredInput*ig);double mag=std::abs(trimmed);env=std::max(mag,env*(1-release));const double gs=gateScale.step();if(env>=gs){gateLatched=true;hold=int(.080*fs);}else if(hold>0)--hold;else if(env<gs*.39810717055)gateLatched=false;double target=gateLatched?1.:0.;gateEnv+=(target-gateEnv)*(target>gateEnv?gopen:gclose);x*=1-gm+gm*gateEnv;
        double cMix=compMix.step(); if(compMix.t<.5&&cMix<1e-6){cMix=compMix.v=0.;} else if(compMix.t>.5&&cMix>1.-1e-6){cMix=compMix.v=1.;}
        if(cMix>1e-12) x=studioComp.runInput(x,cMix);
        const double sc=screamMix.step();
        if(sc!=lastSC){lastSC=sc;screamDrive=db(12*sc);}
        if(g!=lastG){lastG=g;drive1=db(6+30*g);drive2=db(0+20*g);drive3=db(-1+13*g);}
        if(bg!=lastBG){lastBG=bg;boostDrive=db(4+18*bg);}
        const double powerDrive=.75+1.9*v;
        double y=over.run(x,[&](double u){
            // Optional tightening / mid-drive before the original preamp. At zero the original path is exact.
            const double voiced=screamEdge.run(screamMid.run(screamLow.run(u)));
            if(sc>1e-12){const double driven=voiced*screamDrive;u+=(tube(driven,.025)-u)*sc;}
            u=preShape.run(tight.run(u));double bu=boostCut.run(u);if (bm != 0.) { bu=tube(bu*boostDrive,.04)*.95;u+=(bu-u)*bm; }
            double a=tube(u*drive1,.075);a=inter1.run(a);double b=tube(a*drive2,.14);b=inter2.run(b);double c=tube(b*drive3,-.09);c=stageLP.run(c);
            if (fixedDesktopPath && mm == 0. && modeMix.t == 0.) return distPres.run(distDepth.run(c));
            double shaped=pres.run(depth.run(c));sag+=(std::abs(shaped)-sag)*sagK;double pa=tube(shaped*powerDrive/(1+.32*v*sag),.035)/std::max(1.,powerDrive*.72);double dist=distPres.run(distDepth.run(c));return dist+(pa-dist)*mm;
        });
        y=postDC.run(y);y=biteEQ.run(treble.run(mid.run(bass.run(y))));double alt=distShape.run(y);y=alt+(y-alt)*mm;
        preVoicingOutput=y; // diagnostic tap before the V0.23 voicing
        y=fizzEQ.run(forwardEQ.run(y));
        double cabY=cabLP2.run(cabLP1.run(cabEdge.run(cabNotch.run(cabRes.run(cabAttack.run(cabMid.run(cabBody.run(cabHP.run(y)))))))));y+=(cabY-y)*cm;
        if(toneMasterEnabled)y=toneMaster.run(y);
        // Linked input/output gate; slower release and wider hysteresis for sustain.
        // Linked output attenuation follows the same calibrated input latch.
        postGate+=(target-postGate)*(target>postGate?postOpen:postClose);
        if(postGate>1.-1e-9)postGate=1.; else if(postGate<1e-9)postGate=0.;
        y*=1-gm+gm*postGate;
        if(cMix>1e-12){ y=studioComp.runBus(y,cMix); compGr=std::clamp(studioComp.grDb/9.0,0.0,1.0); } else { compGr=0.0; }
        voicedOutput=y; // test tap before output trim/protection
        const double forwardTrim=2.5*std::max(0.,trebleDb.v)/16.+3*std::max(0.,presDb.v)/5.;
        const double trim=headroomDb(bassDb.v,midDb.v,trebleDb.v,v,mm,cm)+cm*(2.7+forwardTrim*.65)+(1.-cm)*forwardTrim*.20;
        if(v!=lastVolume||trim!=lastTrim){lastVolume=v;lastTrim=trim;outputDrive=db(-21+25*v-trim);}
        const double raw=y*outputDrive*og*.65;
        rawOutput=raw; // read-only telemetry for visual overload detection
        // Peak gain control rather than per-sample waveshaping; 12 ms hold,
        // 90 ms release. No lookahead or added latency.
        const double magnitude=std::abs(raw);
        if(toneMasterEnabled)limiterEnvelope=std::max(magnitude,limiterEnvelope*limiterEnvelopeDecay);
        const double required=magnitude>outputKnee?outputKnee/magnitude:1.;
        if(required<limiterGain){limiterGain=required;limiterHold=int(.012*fs);}
        else if(limiterHold>0)--limiterHold;
        else {
            // Recover faster in genuine gaps, not during sustained bass or harmonics.
            // The peak ceiling, hold, and normal sustained release remain unchanged.
            double recovery=limiterRelease;
            if(toneMasterEnabled){
                const double quiet=std::clamp((.18-limiterEnvelope)/.12,0.,1.);
                recovery+=quiet*quiet*(limiterQuietRelease-limiterRelease);
            }
            limiterGain=std::min(required,limiterGain+(1.-limiterGain)*recovery);
        }
        if(limiterGain>1.-1e-12)limiterGain=1.;
        return raw*limiterGain;
    }
};
}
