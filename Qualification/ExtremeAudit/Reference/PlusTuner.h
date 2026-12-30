#pragma once
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <mutex>
namespace vtplus {
// Single-producer / single-consumer mailbox. Audio thread uses try-lock only.
class Tuner {
 static constexpr int N=2304, M=512;
 std::array<float,N> samples{}; bool ready=false; std::mutex lock;
 int pos=0, decimation=4, ticks=0; float sum=0; double rate=12000;
public:
 void prepare(double sr){std::lock_guard<std::mutex> guard(lock);decimation=std::max(1,int(std::lround(sr/12000.0)));rate=sr/decimation;pos=ticks=0;sum=0;ready=false;}
 void push(const float* x,int n) noexcept {
  std::unique_lock<std::mutex> guard(lock,std::try_to_lock); if(!guard.owns_lock()||ready)return;
  for(int i=0;i<n;++i){sum+=std::isfinite(x[i])?x[i]:0.f;if(++ticks==decimation){samples[pos++]=sum/decimation;sum=0;ticks=0;if(pos==N){pos=0;ready=true;break;}}}
 }
 static double estimate(const std::array<float,N>& s,double fs){
  double power=0,mean=0;for(float x:s)mean+=x;mean/=N;for(float x:s)power+=(x-mean)*(x-mean);if(power/N<1e-8)return 0;
  int low=std::max(2,int(fs/1200)),high=std::min(M-2,int(fs/38));
  std::array<double,M> d{}; double running=0;
  for(int lag=1;lag<=high+1;++lag){double v=0;for(int i=0;i<N-high-1;++i){double a=s[i]-s[i+lag];v+=a*a;}running+=v;d[lag]=running>1e-20?v*lag/running:1;}
  int best=0;for(int j=low;j<=high;++j)if(d[j]<.14){while(j<high&&d[j+1]<d[j])++j;best=j;break;}
  if(!best||d[best]>.14)return 0;double a=d[best-1],b=d[best],c=d[best+1],den=a-2*b+c;double delta=std::abs(den)>1e-12?std::clamp(.5*(a-c)/den,-.5,.5):0;return fs/(best+delta);
 }
 bool read(double& hz){std::array<float,N> frame;double fs;{std::lock_guard<std::mutex> guard(lock);if(!ready)return false;frame=samples;fs=rate;ready=false;}hz=estimate(frame,fs);return true;}
};
}
