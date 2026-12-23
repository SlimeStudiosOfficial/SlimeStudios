#include "../Source/Engine.h"
#include <complex>
#include <iostream>
using namespace death;
double response(const Biquad& b,double fs,double f){auto z=std::polar(1.,-2*pi*f/fs);return std::abs((b.b0+b.b1*z+b.b2*z*z)/(1.+b.a1*z+b.a2*z*z));}
int main(){
 for(double fs:{44100.,48000.,96000.,192000.})for(double bass:{-16.,0.,4.,16.}){
  Settings s;s.bass=bass;Engine e;e.prepare(fs,s);Biquad before;before.set(Biquad::Peak,fs,135,1.05,10.5);
  auto change=[&](double hz){return 20*std::log10(response(e.cabBody,fs,hz)/response(before,fs,hz));};
  double lo=change(135),mid=change(1000),hi=change(4000);
  if(std::abs(lo-1.5)>.001||std::abs(mid)>.10||std::abs(hi)>.01){std::cerr<<"Unexpected bass response "<<fs<<" "<<bass<<" "<<lo<<" "<<mid<<" "<<hi<<"\n";return 1;}
  if(fs==48000&&bass==4)std::cout<<"Extra cabinet EQ at 135 Hz: "<<lo<<" dB, 1 kHz: "<<mid<<" dB, 4 kHz: "<<hi<<" dB\n";
  for(int i=0;i<int(.12*fs);++i){double y=e.run(.1*(std::sin(2*pi*82.4069*i/fs)+.3*std::sin(2*pi*123.471*i/fs)));if(!std::isfinite(y)||std::abs(y)>.950000001)return 2;}
 }
 std::cout<<"16 filter/engine response and bounded-output cases passed\n";
}
