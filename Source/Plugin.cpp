#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdlib>
#include <cmath>
#include "LiteRouting.h"
#include "LiteParameters.h"
#if defined(LITE_RAW4_REFERENCE)
#include "../Qualification/ExtremeAudit/Source/Routing_4raw.h"
using ActiveEngine=audit4raw::Engine;
using ActiveRouter=audit4raw::Router;
static audit4raw::Settings activeSettings(const slimlite::Settings& a){
    audit4raw::Settings b;
#define COPY(x) b.x=a.x
    COPY(input);COPY(gain);COPY(boostGain);COPY(bass);COPY(mid);COPY(treble);COPY(presence);COPY(depth);
    COPY(volume);COPY(output);COPY(gateThreshold);COPY(scream);COPY(boost);COPY(bite);COPY(contour);COPY(preamp);COPY(cab);COPY(gate);
#undef COPY
    return b;
}
static constexpr const char* productName="Lil Slam2 Lite 4x Reference";
static constexpr const char* stateTag="LILSLAM2_LITE_4X_REFERENCE_PARAMETERS";
#else
#include "BinaryData.h"
using ActiveEngine=slimlite::Engine;
using ActiveRouter=slimlite::Router;
static slimlite::Settings activeSettings(const slimlite::Settings& s) noexcept{return s;}
static constexpr const char* productName="Lil Slam2 Lite";
static constexpr const char* stateTag="LILSLAM2_LITE_RELEASE4X_PARAMETERS";
#endif
static_assert(ActiveEngine::latency==96, "Original reported latency must remain unchanged");
using namespace juce;
class Processor final : public AudioProcessor {
public:
    AudioProcessorValueTreeState state;
    Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),
        state(*this,nullptr,stateTag,layout()) {
        for(size_t i=0;i<slimlite::Count;++i){raw[i]=state.getRawParameterValue(slimlite::specs[i].id);jassert(raw[i]!=nullptr);}
        setLatencySamples(ActiveEngine::latency);
    }
    static AudioProcessorValueTreeState::ParameterLayout layout() {
        AudioProcessorValueTreeState::ParameterLayout l;
        for(const auto& p:slimlite::specs){
            const float def=purepreset::startupValue(p.id);
            if(p.toggle)l.add(std::make_unique<AudioParameterBool>(ParameterID{p.id,1},p.name,def>.5f));
            else l.add(std::make_unique<AudioParameterFloat>(ParameterID{p.id,1},p.name,NormalisableRange<float>(p.min,p.max,p.step),def));
        }
        return l;
    }
    slimlite::RawValues values() const noexcept{
        slimlite::RawValues a{};for(size_t i=0;i<a.size();++i)a[i]=raw[i]->load(std::memory_order_relaxed);return a;
    }
    slimlite::Settings settings() const noexcept{return slimlite::makeSettings(values());}
    void prepareToPlay(double rate,int) override{
        const auto s=activeSettings(settings());for(auto& e:engines)e.prepare(rate,s,true,true);router.reset();
        setLatencySamples(ActiveEngine::latency);
    }
    void releaseResources() override{}
    bool isBusesLayoutSupported(const BusesLayout& l) const override{
        auto out=l.getMainOutputChannelSet(),in=l.getMainInputChannelSet();
        return (out==AudioChannelSet::mono()||out==AudioChannelSet::stereo())&&(in==AudioChannelSet::mono()||in==AudioChannelSet::stereo());
    }
    void processBlock(AudioBuffer<float>& buf,MidiBuffer&) override{
        ScopedNoDenormals no;
        const auto s=activeSettings(settings());
        const auto nc=router.process(buf,std::min(2,getTotalNumInputChannels()),getTotalNumOutputChannels(),engines,s);
        for(int ch=nc;ch<buf.getNumChannels();++ch)buf.clear(ch,0,buf.getNumSamples());
    }
    void getStateInformation(MemoryBlock& dest) override{
        if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,dest);
    }
    void setStateInformation(const void* data,int size) override{
        if(data==nullptr||size<=0||size>1024*1024)return;
        if(auto xml=getXmlFromBinary(data,size)){
            if(!xml->hasTagName(state.state.getType()))return;
            auto restored=ValueTree::fromXml(*xml);
            for(const auto& spec:slimlite::specs){
                auto child=restored.getChildWithProperty("id",spec.id);
                if(!child.isValid()||!child.hasProperty("value"))return;
                auto text=child.getProperty("value").toString().toStdString();char* end=nullptr;double v=std::strtod(text.c_str(),&end);
                if(end==text.c_str()||end!=text.c_str()+text.size()||!std::isfinite(v)||v<spec.min-1e-5||v>spec.max+1e-5)return;
                if(String(spec.id)=="cab")child.setProperty("value",1.f,nullptr);
                if(String(spec.id)=="preamp")child.setProperty("value",0.f,nullptr);
            }
            state.replaceState(restored);
        }
    }
    const String getName()const override{return productName;}
    bool acceptsMidi()const override{return false;}bool producesMidi()const override{return false;}bool isMidiEffect()const override{return false;}
    double getTailLengthSeconds()const override{return .3;}int getNumPrograms() override{return 1;}int getCurrentProgram() override{return 0;}
    void setCurrentProgram(int)override{}const String getProgramName(int)override{return {};}void changeProgramName(int,const String&)override{}
    #if defined(LITE_RAW4_REFERENCE)
    bool hasEditor()const override{return false;}AudioProcessorEditor* createEditor() override{return nullptr;}
#else
    bool hasEditor()const override{return true;}AudioProcessorEditor* createEditor() override;
#endif
private:
    std::array<std::atomic<float>*,slimlite::Count> raw{};
    std::array<ActiveEngine,2> engines;
    ActiveRouter router;
};
#if !defined(LITE_RAW4_REFERENCE)
#include "LiteEditor.h"
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);}
#endif
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
