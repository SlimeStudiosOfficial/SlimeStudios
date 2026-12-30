// Native VST3 host. Exact control is an isolated rate-change-only 4x binary.
// Original shipped 8x is examined separately for tonal/CPU differences, read-only.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/LiteParameters.h"
#include "../Source/LitePresets.h"
#include <chrono>
#include <thread>
#include <atomic>
#include <iostream>
#include <iomanip>
#include <numeric>
#include <cstring>
#include <stdexcept>
#include <vector>
#include <algorithm>
#include <memory>
#if JUCE_MAC
#include <sys/resource.h>
#include <mach/mach.h>
#elif JUCE_WINDOWS
#include <windows.h>
#include <psapi.h>
#endif
using namespace juce;
using Clock=std::chrono::steady_clock;
static void require(bool b,const std::string& message){if(!b)throw std::runtime_error(message);}
static double nowSeconds(){return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();}
struct ProcessStats{double cpu=0,rssMB=0;};
static ProcessStats stats(){
#if JUCE_MAC
  rusage ru{};getrusage(RUSAGE_SELF,&ru);
  mach_task_basic_info info{};mach_msg_type_number_t count=MACH_TASK_BASIC_INFO_COUNT;
  task_info(mach_task_self(),MACH_TASK_BASIC_INFO,reinterpret_cast<task_info_t>(&info),&count);
  return {double(ru.ru_utime.tv_sec+ru.ru_stime.tv_sec)+(ru.ru_utime.tv_usec+ru.ru_stime.tv_usec)*1.e-6,double(info.resident_size)/1048576.};
#elif JUCE_WINDOWS
  FILETIME create{},exit{},kernel{},user{};GetProcessTimes(GetCurrentProcess(),&create,&exit,&kernel,&user);
  auto sec=[](FILETIME t){ULARGE_INTEGER x{};x.LowPart=t.dwLowDateTime;x.HighPart=t.dwHighDateTime;return x.QuadPart*1.e-7;};
  PROCESS_MEMORY_COUNTERS m{};GetProcessMemoryInfo(GetCurrentProcess(),&m,sizeof(m));
  return {sec(kernel)+sec(user),double(m.WorkingSetSize)/1048576.};
#else
  return {};
#endif
}
enum class Edition { Official8, Candidate4, Raw4 };
static const char* editionName(Edition e){
 switch(e){case Edition::Official8:return "Lil Slam2";case Edition::Candidate4:return "Lil Slam2 Lite";default:return "Lil Slam2 Lite 4x Reference";}
}
struct Host {
 AudioPluginFormatManager manager;
 PluginDescription description;
 std::unique_ptr<AudioPluginInstance> plugin;
 Host(const std::string& path,Edition edition,double rate,int block){
  auto* format=new VST3PluginFormat();manager.addFormat(format);
  OwnedArray<PluginDescription> list;format->findAllTypesForFile(list,String::fromUTF8(path.c_str()));
  require(list.size()==1,"Expected one VST3 component in "+path);description=*list[0];
  require(description.version=="3.8.0","Baseline/candidate must both identify version 3.8.0");
  require(description.name==editionName(edition),"Wrong VST3 edition: "+description.name.toStdString());
  String error;plugin=manager.createPluginInstance(description,rate,block,error);
  require(plugin!=nullptr,"VST3 loading failed: "+error.toStdString());
 }
 AudioProcessorParameter* param(const char* name){
  for(auto* p:plugin->getParameters())if(p->getName(128)==name)return p;
  return nullptr;
 }
 void set(int i,float normalized){
  auto* p=param(slimlite::specs[(size_t)i].name);require(p!=nullptr,"Missing parameter "+std::string(slimlite::specs[(size_t)i].name));
  p->setValueNotifyingHost(normalized);
 }
 void resetSettings(Edition edition){
  for(int i=0;i<(int)slimlite::Count;++i){
    auto* p=param(slimlite::specs[(size_t)i].name);require(p!=nullptr,"Missing original parameter");p->setValueNotifyingHost(p->getDefaultValue());
  }
  auto* comp=param("Studio Comp");
  require(edition==Edition::Official8?comp!=nullptr:comp==nullptr,"Unexpected Studio Comp parameter");
  if(comp)comp->setValueNotifyingHost(0.f);
 }
 void prepare(double rate,int block,int ins,int outs){
  auto l=plugin->getBusesLayout();
  l.inputBuses.set(0,ins==1?AudioChannelSet::mono():AudioChannelSet::stereo());
  l.outputBuses.set(0,outs==1?AudioChannelSet::mono():AudioChannelSet::stereo());
  require(plugin->setBusesLayout(l),"Host rejected channel layout");
  plugin->setRateAndBufferSizeDetails(rate,block);plugin->prepareToPlay(rate,block);
  require(plugin->getLatencySamples()==96,"Latency is not the original 96 samples");
 }
};
static float inputSignal(int i,double fs,int ch){
 const double t=i/fs,pi=3.14159265358979323846,phase=ch*.34;
 if(t<.025||t>.46)return 0;
 if(t<.15)return float(.36*std::sin(2*pi*55*t+phase)+.09*std::sin(2*pi*110*t));
 if(t<.30)return float(.8*std::exp(-90*std::fmod(t,.027))*(std::sin(2*pi*55*t+phase)+.25*std::sin(2*pi*330*t)));
 return float(.43*std::sin(2*pi*880*t+phase)+.18*std::sin(2*pi*3520*t));
}
static void pump(int milliseconds){MessageManager::getInstance()->runDispatchLoopUntil(milliseconds);}
static void comparison(const std::string& reference,const std::string& lite,bool strict){
 const Edition refEdition=strict?Edition::Raw4:Edition::Official8;
 uint64_t count=0;int cases=0;double worstError=-300.,worstLevel=0.,maxPeak=0.;
 for(double rate:{44100.,48000.,96000.,192000.})for(int n:{32,64,128,256,512,1024}){
  Host a(reference,refEdition,rate,n),b(lite,Edition::Candidate4,rate,n);
  require(a.description.uniqueId!=b.description.uniqueId,"VST3 identities collide");
  for(int routing=0;routing<8;++routing)for(int mode:{0,1}){
   const int in=routing<2?1:2;
   const int out=(routing==0||routing==3||routing==5||routing==7)?1:2;
   const bool duplicate=routing==4||routing==5;
   const bool silentRight=routing==6||routing==7;
   a.resetSettings(refEdition);b.resetSettings(Edition::Candidate4);
   for(const auto& spec:slimlite::specs)require(std::abs(a.param(spec.name)->getValue()-b.param(spec.name)->getValue())<1.e-6f,"Reference and candidate startup defaults differ");
   a.prepare(rate,n,in,out);b.prepare(rate,n,in,out);
   AudioBuffer<float> A(std::max(in,out),n),B(std::max(in,out),n);MidiBuffer m1,m2;
   double sumRef=0.,sumLite=0.,sumErr=0.;uint64_t local=0;
   int p=0,step=-1;
   while(p<(int)(rate*.50)){
    const int k=int(p/(rate*.125));
    if(mode&&k!=step){
     step=k;float val=k%2?1.f:.02f;
     for(auto x:{slimlite::Gain,slimlite::Bass,slimlite::Treble,slimlite::Input,slimlite::Output,slimlite::Scream,slimlite::Presence,slimlite::Volume,slimlite::Boost,slimlite::Bite,slimlite::Gate}){
      const auto v=slimlite::specs[x].toggle?(k%2?1.f:0.f):val;a.set(x,v);b.set(x,v);
     }
    }
    for(int c=0;c<A.getNumChannels();++c)for(int i=0;i<n;++i){
       float x=c<in?inputSignal(p+i,rate,duplicate?0:c):0.f;
       if(c==1&&silentRight)x=0.f;
       A.setSample(c,i,x);B.setSample(c,i,x);
    }
    a.plugin->processBlock(A,m1);b.plugin->processBlock(B,m2);
    for(int c=0;c<out;++c)for(int i=0;i<n;++i){
     const float x=A.getSample(c,i),y=B.getSample(c,i);
     require(std::isfinite(x)&&std::isfinite(y)&&std::abs(y)<=.950001f,"Nonfinite sample or limiter regression");
     if(strict&&std::memcmp(&x,&y,sizeof(float))!=0){
       std::cerr<<"Strict 4x reference mismatch at "<<rate<<" Hz buffer "<<n<<" layout "<<in<<"/"<<out<<" mode "<<mode<<" sample "<<p+i<<" channel "<<c<<" raw4 "<<std::hexfloat<<x<<" candidate "<<y<<std::defaultfloat<<"\n";
       throw std::runtime_error("Actual VST3 strict 4x null test failed");
     }
     const double delta=double(x)-y;sumRef+=double(x)*x;sumLite+=double(y)*y;sumErr+=delta*delta;maxPeak=std::max(maxPeak,double(std::abs(y)));++local;++count;
    }
    p+=n;
   }
   if(!strict){
     double rmsRef=std::sqrt(sumRef/std::max<uint64_t>(1,local));double rmsLite=std::sqrt(sumLite/std::max<uint64_t>(1,local));
     double level=20.*std::log10(std::max(rmsLite,1.e-15)/std::max(rmsRef,1.e-15));
     double error=10.*std::log10(std::max(sumErr,1.e-30)/std::max(sumRef,1.e-30));
     if(rmsRef>1.e-3){
       worstLevel=std::max(worstLevel,std::abs(level));worstError=std::max(worstError,error);
       // Gross tonal guard only, NOT an audibility criterion. Exact audio
       // preservation is independently enforced against the chosen raw4 control.
       require(std::abs(level)<=1.0&&error<=-12.0,"Unexpected large deviation from official 8x; investigate before packaging");
     }else require(rmsLite<.003,"Unexpected output during quiet original case");
     std::cout<<"TONE8,"<<rate<<','<<n<<','<<routing<<','<<mode<<','<<rmsRef<<','<<rmsLite<<','<<level<<','<<error<<"\n";
   }
   a.plugin->releaseResources();b.plugin->releaseResources();++cases;
  }
  std::cout<<(strict?"Native strict 4x comparison ":"Native 8x tonal comparison ")<<rate<<" Hz, "<<n<<" samples passed\n"<<std::flush;
 }
 if(strict)std::cout<<"PASS NATIVE_VST3_4X_NULL cases="<<cases<<" samples="<<count<<" delta=0 peak="<<maxPeak<<"\n";
 else std::cout<<"PASS NATIVE_8X_GROSS_TONAL_GUARD cases="<<cases<<" samples="<<count<<" worst_level_delta_db="<<worstLevel<<" worst_relative_error_dbr="<<worstError<<" peak="<<maxPeak<<"\n";
}
static void stateTest(const std::string& path){
 Host h(path,Edition::Candidate4,48000,128);h.resetSettings(Edition::Candidate4);h.prepare(48000,128,1,2);
 MemoryBlock saved;h.plugin->getStateInformation(saved);require(saved.getSize()>0,"Empty saved state");
 auto* gain=h.param("Gain");auto initial=gain->getValue();
 h.set(slimlite::Gain,.91f);require(std::abs(gain->getValue()-initial)>.1,"Parameter did not change");
 h.plugin->setStateInformation(saved.getData(),(int)saved.getSize());pump(100);
 require(std::abs(gain->getValue()-initial)<.002,"Host state failed to round trip");
 const char junk[]="invalid";h.plugin->setStateInformation(junk,sizeof junk);pump(100);
 require(std::abs(gain->getValue()-initial)<.002,"Malformed state modified control");
 auto defaults=slimlite::initialValues();auto xml=slimlite::makePreset(defaults);slimlite::RawValues parsed{};
 require(slimlite::parsePreset(xml,parsed)&&slimlite::matches(defaults,parsed),"Preset round trip failed");
 xml.setAttribute("comp",1);require(!slimlite::parsePreset(xml,parsed),"Compressor-on preset accepted");
 auto directory=slimlite::presetDirectory();require(directory.getFullPathName().contains("Lil Slam2 Lite 4x Release"),"Preset storage not isolated");
 // Host controls also exercised by the open-window benchmark and pluginval.
 h.plugin->releaseResources();
 std::cout<<"PASS NATIVE_STATE_AND_PRESET\n";
}
class BenchWindow final:public DocumentWindow{
public:explicit BenchWindow(AudioProcessorEditor* editor):DocumentWindow("Lil Slam2 qualification",Colours::black,DocumentWindow::closeButton){
 setUsingNativeTitleBar(true);setContentOwned(editor,true);centreWithSize(editor->getWidth(),editor->getHeight());setVisible(true);}
 void closeButtonPressed()override{setVisible(false);}
};
static double percentile(std::vector<double> v,double q){
 if(v.empty())return 0;std::sort(v.begin(),v.end());return v[(size_t)std::min(double(v.size()-1),std::ceil(q*v.size())-1)];
}
static void bench(const std::string& path,bool lite,bool open,bool playing,int block,int seconds){
 constexpr double rate=48000.;
 const auto edition=lite?Edition::Candidate4:Edition::Official8;Host host(path,edition,rate,block);host.resetSettings(edition);host.prepare(rate,block,1,2);
 if(playing){host.set(slimlite::Boost,1);host.set(slimlite::Bite,1);host.set(slimlite::Gain,.9f);host.set(slimlite::Bass,.8f);}
 std::unique_ptr<BenchWindow> window;
 if(open){auto* ed=host.plugin->createEditorIfNeeded();require(ed!=nullptr,"Failed to open plugin editor");window=std::make_unique<BenchWindow>(ed);}
 // Warm up the real editor and DSP. Track process-only CPU and memory; external
 // WebView helper CPU/memory are not included and cannot be claimed as measured.
 AudioBuffer<float> b(2,block);MidiBuffer m;
 std::vector<float> samples((size_t)rate);for(size_t i=0;i<samples.size();++i)samples[i]=playing?float(.47*std::sin(2*3.141592653589793*55*i/rate)+.12*std::sin(2*3.141592653589793*165*i/rate)):0.f;
 std::vector<double> times;times.reserve(size_t(seconds+4)*rate/block+100);
 auto ping=std::make_shared<std::vector<double>>();ping->reserve(size_t(seconds+4)*5);
 std::atomic<bool> stop{false},record{false};std::atomic<int> overruns{0},late{0};std::atomic<bool> badAudio{false};
 std::thread audio([&]{
  size_t pos=0,iteration=0;auto next=Clock::now();const auto period=std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(block/rate));
  while(!stop.load()){
   auto startSchedule=next; next+=period;
   auto* p=b.getWritePointer(0);for(int i=0;i<block;++i)p[i]=samples[(pos++)%samples.size()];b.clear(1,0,block);
   auto start=Clock::now();host.plugin->processBlock(b,m);auto end=Clock::now();
   if(record.load()){
    const double us=std::chrono::duration<double,std::micro>(end-start).count();
    times.push_back(us);if(us>block/rate*1.e6)++overruns;if(end>next)++late;
    for(int c=0;c<2;++c)for(int i=0;i<block;++i)if(!std::isfinite(b.getSample(c,i))||std::abs(b.getSample(c,i))>.950001f)badAudio=true;
    if(iteration++%std::max(1,int(rate/block*.25))==0){
      double t=nowSeconds();MessageManager::callAsync([ping,t]{ping->push_back((nowSeconds()-t)*1000.);});
    }
   }
   if(end>next+period*4)next=end;
   std::this_thread::sleep_until(next);
  }
 });
 pump(2500);auto before=stats();const double start=nowSeconds();record=true;
 pump(seconds*1000);record=false;const double elapsed=nowSeconds()-start;auto after=stats();stop=true;audio.join();pump(100);
 require(!badAudio.load()&&!times.empty(),"Benchmark audio invalid");
 const double average=std::accumulate(times.begin(),times.end(),0.)/times.size();
 std::cout<<std::fixed<<std::setprecision(3)<<"BENCH,"<<(lite?"lite":"official")<<','<<(open?"open":"closed")<<','<<(playing?"playing":"idle")<<','<<block<<','<<times.size()<<','<<100.*(after.cpu-before.cpu)/elapsed<<','<<after.rssMB<<','<<100*average/(block/rate*1.e6)<<','<<100*percentile(times,.99)/(block/rate*1.e6)<<','<<overruns.load()<<','<<late.load()<<','<<percentile(*ping,.99)<<"\n";
 window.reset();host.plugin->releaseResources();
}
int main(int argc,char**argv){
 try{
  ScopedJuceInitialiser_GUI gui;
  if(argc==4&&std::string(argv[1])=="--null4")comparison(argv[2],argv[3],true);
  else if(argc==4&&std::string(argv[1])=="--compare8")comparison(argv[2],argv[3],false);
  else if(argc==3&&std::string(argv[1])=="--state")stateTest(argv[2]);
  else if(argc==8&&std::string(argv[1])=="--bench")bench(argv[2],std::string(argv[3])=="lite",std::string(argv[4])=="open",std::string(argv[5])=="playing",std::stoi(argv[6]),std::stoi(argv[7]));
  else throw std::runtime_error("Invalid arguments");
  return 0;
 }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
