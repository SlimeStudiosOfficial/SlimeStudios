#pragma once
#include "StartupVisual.h"
#include "IntroVerseIndex.h"
#if JUCE_MAC
#include <dlfcn.h>
#endif
namespace purevisual {
// Find the plugin's own signed bundle, not the REAPER executable or project directory.
inline juce::File introArchiveFile() {
#if JUCE_MAC
    // dladdr on a function defined in this module resolves its actual loaded binary.
    Dl_info info{};
    if(dladdr(reinterpret_cast<const void*>(&introArchiveFile), &info) && info.dli_fname) {
        const auto binary=juce::File(juce::String::fromUTF8(info.dli_fname));
        return binary.getParentDirectory().getParentDirectory().getChildFile("Resources").getChildFile("intro_frames.zip");
    }
#endif
    return {};
}
// Only the current two decoded frames are kept; all file access and drawing are on the message thread.
class IntroPlayback {
    std::unique_ptr<juce::ZipFile> archive;
    juce::Image blood,verse;
    int lastBlood=-2,lastVerse=-2;
    bool attempted=false;
    juce::Image read(const juce::String& folder,int index) {
        if(!archive||index<0) return {};
        const auto path=folder+"/"+juce::String(index).paddedLeft('0',3)+".png";
        const int entry=archive->getIndexOfFileName(path);
        if(entry<0) return {};
        std::unique_ptr<juce::InputStream> in(archive->createStreamForEntry(entry));
        return in?juce::ImageFileFormat::loadFrom(*in):juce::Image{};
    }
public:
    void paint(juce::Graphics& g,const StartupFrame& f,juce::Rectangle<float> bounds) {
        if(!f.active){archive.reset();blood={};verse={};return;}
        if(!attempted){attempted=true;auto file=introArchiveFile();if(file.existsAsFile())archive=std::make_unique<juce::ZipFile>(file);}
        if(!archive) return; // Never substitute the rejected procedural curtain or block interaction.
        const int vi=introVerseIndex[static_cast<size_t>(f.frameIndex)];
        if(f.bloodIndex!=lastBlood){lastBlood=f.bloodIndex;blood=read("blood",lastBlood);}
        if(vi!=lastVerse){lastVerse=vi;verse=read("verse",vi);}
        juce::Graphics::ScopedSaveState save(g);
        g.setOpacity(1.f);g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        if(blood.isValid())g.drawImage(blood,bounds);
        if(verse.isValid())g.drawImage(verse,bounds);
    }
};
}
