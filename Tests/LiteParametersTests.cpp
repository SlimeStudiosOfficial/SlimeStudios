#include "../Source/LiteParameters.h"
#include <iostream>
#include <cmath>
#include <cstring>
int main(){
 using namespace slimlite;
 auto vals=initialValues();
 int count=0;
 for(size_t i=0;i<specs.size();++i){
   auto& s=specs[i];
   if(!s.toggle&&std::abs(vals[i]-(s.min+s.max)/2)>0.00001)return 1;
   if(vals[i]<s.min||vals[i]>s.max||std::strcmp(s.id,"comp")==0)return 2;
   for(size_t j=i+1;j<specs.size();++j)if(std::strcmp(s.id,specs[j].id)==0)return 3;
   ++count;
 }
 auto v=makeSettings(vals);
 if(!v.cab||v.preamp||count!=18||v.input!=-3||v.output!=-12||v.gateThreshold!=-55)return 4;
 std::cout<<"PASS 18 original parameter IDs/defaults, continuous midpoint defaults, no Studio Comp, fixed cabinet path\n";
}
