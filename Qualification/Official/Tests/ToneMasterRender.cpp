#include "../Source/Engine.h"
#include <cstdio>
int main(){death::ToneMasterVoicing v;v.prepare(48000);float x;while(std::fread(&x,sizeof x,1,stdin)==1){float y=float(v.run(x));if(std::fwrite(&y,sizeof y,1,stdout)!=1)return 1;}return 0;}
