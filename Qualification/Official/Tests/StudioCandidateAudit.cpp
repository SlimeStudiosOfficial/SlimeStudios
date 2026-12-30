#include "../Source/Engine.h"
#include "Candidate16.h"
#include <cstdio>
#include <cmath>
#include <complex>
#include <chrono>
template<class E,class S> void run(const char* name){double fs=48000;S s;s.preamp=false;s.cab=true;s.gate=false;s.gain=.9;s.scream=.6;s.boost=true;s.bite=true;s.bass=4;s.mid=-4;s.treble=5;s.presence=.8;s.volume=.85;s.output=-18;E e;e.prepare(fs,s,true);auto t0=std::chrono::steady_clock::now();double total=0;for(int i=0;i<48000;i++){double x=.09*sin(2*death::pi*5000*i/fs),y=e.run(x);if(i>=24000)total+=y*y;}double rms=sqrt(total/24000);auto t1=std::chrono::steady_clock::now();e.prepare(fs,s,true);std::complex<double> d[25]{};for(int i=0;i<48000;i++){double x=.09*sin(2*death::pi*5000*i/fs),y=e.run(x);if(i>=24000)for(int k=1;k<=24;k++)d[k]+=y*std::polar(1.,-2*death::pi*k*1000*i/fs);}double spur=0;for(int k=1;k<=24;k++)if(k%5)spur+=std::norm(d[k]/12000.);printf("%s 5 kHz stress: RMS %.2f dBFS, non-harmonic bin sum %.2f dBFS, CPU time %.3f s/1s mono\n",name,20*log10(rms),10*log10(spur),std::chrono::duration<double>(t1-t0).count());}
int main(){run<death::Engine,death::Settings>("8x");run<candidate16::Engine,candidate16::Settings>("16x");for(double q:{.8,1.05,1.35}){death::Biquad b;b.set(death::Biquad::Peak,48000,135,q,12);printf("cab resonance Q %.2f:",q);for(double hz:{60.,82.,100.,135.,180.,210.,250.}){auto z=std::polar(1.,-2*death::pi*hz/48000);printf(" %.2f",20*log10(std::abs((b.b0+b.b1*z+b.b2*z*z)/(1.+b.a1*z+b.a2*z*z))));}puts("");}}
