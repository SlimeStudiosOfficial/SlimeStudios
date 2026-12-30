#pragma once
#include "LiteParameters.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdlib>
#include <cmath>
#include <algorithm>
namespace slimlite {
inline juce::File presetDirectory(){
    #if JUCE_MAC
    auto root=juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile("Library/Application Support");
#else
    auto root=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#endif
    return root.getChildFile("Slime Studios").getChildFile("Lil Slam2 Lite 4x Release").getChildFile("Presets");
}
inline bool parsePreset(const juce::XmlElement& xml,RawValues& values){
    const bool native=xml.hasTagName("LILSLAM2_LITE_RELEASE4X_PRESET")||xml.hasTagName("LILSLAM2_LITE_4X_TEST_PRESET")||xml.hasTagName("LILSLAM2_LITE_PRESET");
    const bool legacy=xml.hasTagName("CHUGZILLA_PRESET");
    if((!native&&!legacy)||xml.getIntAttribute("version")!=1)return false;
    // Never silently substitute a compressor-off tone for a comp-on preset.
    if(xml.hasAttribute("comp")){
        auto text=xml.getStringAttribute("comp").toStdString();char* end=nullptr;
        const double comp=std::strtod(text.c_str(),&end);
        if(end==text.c_str()||end!=text.c_str()+text.size()||!std::isfinite(comp)||comp!=0.)return false;
    }
    RawValues tmp{};
    for(size_t i=0;i<specs.size();++i){
        const auto& q=specs[i];if(!xml.hasAttribute(q.id))return false;
        auto str=xml.getStringAttribute(q.id).toStdString();char* end=nullptr;double v=std::strtod(str.c_str(),&end);
        if(end==str.c_str()||end!=str.c_str()+str.size()||!std::isfinite(v)||v<q.min-1e-5||v>q.max+1e-5)return false;
        tmp[i]=float(std::clamp(v,double(q.min),double(q.max)));
    }
    tmp[Preamp]=0;tmp[Cab]=1;values=tmp;return true;
}
inline bool readPreset(const juce::File& f,RawValues& out){
    if(!f.existsAsFile()||f.getSize()<=0||f.getSize()>65536)return false;
    if(auto xml=juce::XmlDocument::parse(f))return parsePreset(*xml,out);
    return false;
}
inline juce::XmlElement makePreset(RawValues values){
    juce::XmlElement xml("LILSLAM2_LITE_RELEASE4X_PRESET");xml.setAttribute("version",1);
    values[Preamp]=0;values[Cab]=1;
    for(size_t i=0;i<specs.size();++i)xml.setAttribute(specs[i].id,double(values[i]));
    return xml;
}
inline void applyPreset(juce::AudioProcessorValueTreeState& state,const RawValues& values){
    for(size_t i=0;i<specs.size();++i)if(auto* p=state.getParameter(specs[i].id)){
        p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(values[i]));p->endChangeGesture();
    }
}
inline bool matches(RawValues a,RawValues b){
    a[Cab]=b[Cab]=1;a[Preamp]=b[Preamp]=0;
    for(size_t i=0;i<a.size();++i)if(std::abs(a[i]-b[i])>0.00011f)return false;return true;
}
}
