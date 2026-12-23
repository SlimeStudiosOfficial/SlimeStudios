// Offline full-engine renderer, for synthetic or clean DI float32 mono at 48 kHz.
#include "../Source/Engine.h"
#include "V122Engine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
template<class E,class S> int render(int argc,char**argv){S s;s.preamp=false;s.cab=true;s.gate=false;s.gain=.8;s.scream=.4;s.boost=true;s.bite=true;s.bass=argc>2?std::atof(argv[2]):0;s.mid=0;s.treble=3;s.presence=.65;s.volume=.85;s.output=argc>3?std::atof(argv[3]):-12;E e;e.prepare(48000,s,true);float x;while(std::fread(&x,sizeof x,1,stdin)==1){float y=float(e.run(x));if(std::fwrite(&y,sizeof y,1,stdout)!=1)return 1;}return 0;}
int main(int argc,char**argv){if(argc>1&&std::strcmp(argv[1],"old")==0)return render<v122::Engine,v122::Settings>(argc,argv);return render<death::Engine,death::Settings>(argc,argv);}
