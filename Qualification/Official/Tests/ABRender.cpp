#include "../Source/Engine.h"
#include "V02Engine.h"
#include <fstream>
#include <random>
#include <vector>
#include <iostream>
using namespace std;
// Deterministic synthetic picked strings, not a real clean DI. Multiple pitches, levels, power chords, and short decays.
vector<float> stimulus(bool alternate){vector<float> x; mt19937 rng(alternate?2026:1984);uniform_real_distribution<double> d(-1,1);const double notes[]={73.416,82.407,92.499,110.,123.471,146.832,82.407,73.416};for(int n=0;n<24;n++){double f=notes[n%8],length=n%4==3?.64:.22,amp=n%3==0?.035:n%3==1?.075:.15;if(alternate){f*=pow(2.,(n%3-1)/12.);amp*=n%2?.75:1.4;}int count=round((length+.06)*48000);for(int i=0;i<count;i++){double t=i/48000.;double y=0;if(t<length){double env=(1-exp(-t/.0007))*exp(-t/(n%4==3?.30:.075))*min(1.,(length-t)/.012);for(int k=1;k<=20;k++){double w=pow(k,alternate?-.95:-1.2)*exp(-t*k/1.1)*sin(2*death::pi*k*f*t+.11*k);if(n%4==3)w+=.55*pow(k,alternate?-.95:-1.2)*exp(-t*k/1.1)*sin(2*death::pi*k*f*1.5*t+.15*k);y+=w;}y=amp*env*(y+.12*d(rng)*exp(-t/.007));}x.push_back(y);}}return x;}
template<class E,class S> void run(const vector<float>& x,string name,bool opening){E e;S s;s.gate=false;s.boost=true;if(opening){s.gain=1;s.boostGain=.88;s.bass=-3.9;s.mid=-7.4;s.treble=10.8;s.presence=1;s.depth=.64;s.volume=.56;s.bite=true;}else{s.gain=.8;s.boostGain=.55;s.bass=0;s.mid=0;s.treble=0;s.presence=.5;s.depth=.5;s.volume=.5;}e.prepare(48000,s);ofstream out(name,ios::binary);for(float v:x){float y=e.run(v);out.write(reinterpret_cast<char*>(&y),4);}}
int main(){for(bool alt:{false,true}){auto x=stimulus(alt);string prefix=alt?"alt_":"";ofstream f(prefix+"di.raw",ios::binary);f.write((char*)x.data(),x.size()*4);for(bool o:{false,true}){string suffix=o?"_opening.raw":"_neutral.raw";run<v02::Engine,v02::Settings>(x,prefix+"old"+suffix,o);run<death::Engine,death::Settings>(x,prefix+"new"+suffix,o);}}}
