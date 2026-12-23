#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdlib>
#include "Engine.h"
#include "PlusTuner.h"
#include "ClipVisual.h"
#include "StartupPreset.h"
#include "VisualTelemetry.h"
#include "BinaryData.h"
using namespace juce;
class Processor final : public AudioProcessor {
public:
    AudioProcessorValueTreeState state;
    std::array<death::Engine,2> engines;
    vtplus::Tuner tuner;
    std::atomic<float> meterIn{0},meterOut{0},gateActivity{1},meterRawOut{0};
    std::atomic<float> clipVisualLevel{0},compGr{0};
    std::atomic<unsigned> clipVisualTick{0};
    purevisual::ClipMonitor clipMonitor;
    chug::Telemetry visual;
    Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"PARAMETERS",layout()) {setLatencySamples(death::Engine::latency);}
    static AudioProcessorValueTreeState::ParameterLayout layout(){
        AudioProcessorValueTreeState::ParameterLayout l;
        auto f=[&](const char* id,const char* name,float lo,float hi,float step){l.add(std::make_unique<AudioParameterFloat>(ParameterID{id,1},name,NormalisableRange<float>(lo,hi,step),purepreset::value(id)));};
        auto b=[&](const char* id,const char* name){l.add(std::make_unique<AudioParameterBool>(ParameterID{id,1},name,purepreset::value(id)>.5f));};
        f("input","Input (dB)",-24,18,.1f);f("gain","Gain",0,1,.001f);f("boostGain","Boost Gain",0,1,.001f);f("bass","Bass (dB)",-16,16,.1f);f("mid","Mid (dB)",-16,16,.1f);f("treble","Treble (dB)",-16,16,.1f);f("presence","Presence",0,1,.001f);f("depth","Depth",0,1,.001f);f("volume","Volume",0,1,.001f);f("output","Output (dB)",-30,6,.1f);
        f("gateThreshold","Gate Threshold (dB)",-90,-20,.1f);b("boost","Boost");b("bite","Bite");b("contour","Contour");b("preamp","Preamp mode");b("cab","Cabinet");b("gate","Gate");f("scream","Scream",0,1,.001f);b("comp","Studio Comp");return l;
    }
    float get(const char* id){return state.getRawParameterValue(id)->load();}
    death::Settings settings(){death::Settings s;s.input=get("input");s.gain=get("gain");s.boostGain=get("boostGain");s.bass=get("bass");s.mid=get("mid");s.treble=get("treble");s.presence=get("presence");s.depth=get("depth");s.volume=get("volume");s.output=get("output");s.boost=get("boost")>.5;s.bite=get("bite")>.5;s.contour=get("contour")>.5;s.preamp=false;s.cab=true;s.gate=get("gate")>.5;s.gateThreshold=get("gateThreshold");s.scream=get("scream");s.comp=get("comp")>.5;return s;}
    void prepareToPlay(double rate,int) override {tuner.prepare(rate);visual.prepare(rate);for(auto& e:engines)e.prepare(rate,settings(),true);meterIn=0;meterOut=0;meterRawOut=0;gateActivity=1;clipMonitor.reset();clipVisualLevel=0;compGr=0;clipVisualTick.fetch_add(1,std::memory_order_relaxed);}
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {auto out=l.getMainOutputChannelSet();const auto in=l.getMainInputChannelSet();return (out==AudioChannelSet::mono()||out==AudioChannelSet::stereo())&&(in==AudioChannelSet::mono()||in==AudioChannelSet::stereo());}
    void processBlock(AudioBuffer<float>& buf,MidiBuffer&) override {ScopedNoDenormals no;auto s=settings();float ip=0,op=0,go=0,rawPeak=0,overloadPeak=0,cg=0;int clippedSamples=0;auto nc=std::min(2,getTotalNumInputChannels());
        // Read the strongest raw input channel before gate, gain or distortion. No audio writes.
        const int tuneChannels=std::min(nc,buf.getNumChannels());
        if(tuneChannels>0 && buf.getNumSamples()>0){int selected=0;if(tuneChannels>1 && buf.getMagnitude(1,0,buf.getNumSamples())>buf.getMagnitude(0,0,buf.getNumSamples()))selected=1;tuner.push(buf.getReadPointer(selected),buf.getNumSamples());visual.input(buf.getReadPointer(selected),buf.getNumSamples());}
        if(nc==1&&getTotalNumOutputChannels()==2&&buf.getNumChannels()>=2){buf.copyFrom(1,0,buf,0,0,buf.getNumSamples());nc=2;}for(int ch=0;ch<nc;++ch){auto* p=buf.getWritePointer(ch);auto& e=engines[(size_t)ch];e.settings(s);for(int i=0;i<buf.getNumSamples();++i){float x=std::isfinite(p[i])?p[i]:0;auto y=e.run(x);const float inputMagnitude=(float)std::abs(x*e.inG.v);ip=std::max(ip,inputMagnitude);const float rawMagnitude=(float)std::abs(e.rawOutput);rawPeak=std::max(rawPeak,rawMagnitude);const float overload=purevisual::overloadMagnitude(inputMagnitude,rawMagnitude,(float)death::Engine::outputKnee);overloadPeak=std::max(overloadPeak,overload);clippedSamples+=(overload>=1.f);p[i]=std::isfinite(y)?(float)y:0;op=std::max(op,std::abs(p[i]));}go=std::max(go,(float)e.gateEnv);cg=std::max(cg,(float)e.compGr);}if(nc==2&&getTotalNumOutputChannels()==1&&buf.getNumChannels()>=2){buf.applyGain(0,0,buf.getNumSamples(),.5f);buf.addFrom(0,0,buf,1,0,buf.getNumSamples(),.5f);buf.clear(1,0,buf.getNumSamples());op=buf.getMagnitude(0,0,buf.getNumSamples());}if(buf.getNumChannels()>0 && buf.getNumSamples()>0)visual.output(buf.getReadPointer(0),buf.getNumSamples());gateActivity.store(go);for(int ch=nc;ch<buf.getNumChannels();++ch)buf.clear(ch,0,buf.getNumSamples());const auto decay=(float)std::exp(-buf.getNumSamples()/(getSampleRate()*.24));meterIn.store(std::max(ip,meterIn.load()*decay));meterOut.store(std::max(op,meterOut.load()*decay));meterRawOut.store(std::max(rawPeak,meterRawOut.load()*decay));compGr.store(std::max(cg,compGr.load()*decay),std::memory_order_relaxed);clipVisualLevel.store(clipMonitor.update(overloadPeak,clippedSamples,nc*buf.getNumSamples(),float(buf.getNumSamples()/getSampleRate())),std::memory_order_relaxed);clipVisualTick.fetch_add(1,std::memory_order_relaxed);}
    void getStateInformation(MemoryBlock& dest) override {if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,dest);}
    void setStateInformation(const void* data,int size) override {if(auto xml=getXmlFromBinary(data,size))if(xml->hasTagName(state.state.getType())){auto restored=ValueTree::fromXml(*xml);if(!restored.getChildWithProperty("id","scream").isValid()){ValueTree param("PARAM");param.setProperty("id","scream",nullptr);param.setProperty("value",0.f,nullptr);restored.appendChild(param,nullptr);}if(!restored.getChildWithProperty("id","comp").isValid()){ValueTree param("PARAM");param.setProperty("id","comp",nullptr);param.setProperty("value",0.f,nullptr);restored.appendChild(param,nullptr);}state.replaceState(restored);state.getParameter("preamp")->setValueNotifyingHost(0.f);state.getParameter("cab")->setValueNotifyingHost(1.f);}}
    const String getName() const override{return "CHUGZILLA Winter Rampage";} bool acceptsMidi() const override{return false;} bool producesMidi() const override{return false;} bool isMidiEffect() const override{return false;} double getTailLengthSeconds() const override{return .3;} int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const String getProgramName(int) override{return {};} void changeProgramName(int,const String&) override{} bool hasEditor() const override{return true;} AudioProcessorEditor* createEditor() override;
};
#include "ChugEditor.h"
AudioProcessorEditor* Processor::createEditor(){
    return new Editor(*this);
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
