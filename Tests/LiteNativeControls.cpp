// Direct native editor test; uses the exact production processor/editor sources.
// No install, no writes to either edition's user preset bank.
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Source/LiteParameters.h"
#include "../Source/LitePresets.h"
#include <iostream>
#include <stdexcept>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static void require(bool b,const char* error){if(!b)throw std::runtime_error(error);}
static RangedAudioParameter* parameter(AudioProcessor& p,const String& name){
 for(auto* raw:p.getParameters())if(raw->getName(128)==name)return dynamic_cast<RangedAudioParameter*>(raw);
 return nullptr;
}
int main(int argc,char**argv){
 try{
  ScopedJuceInitialiser_GUI gui;
  std::unique_ptr<AudioProcessor> p(createPluginFilter());
  require(p!=nullptr&&p->getName()=="Lil Slam2 Lite","Wrong processor");
  require(p->getParameters().size()==18,"Unexpected parameter count");
  std::unique_ptr<AudioProcessorEditor> editor(p->createEditorIfNeeded());
  require(editor!=nullptr,"Editor construction failed");
  int knobs=0,switches=0,buttons=0;
  auto pump=[](){MessageManager::getInstance()->runDispatchLoopUntil(70);};
  for(int i=0;i<editor->getNumChildComponents();++i){
   auto* c=editor->getChildComponent(i);
   if(auto* slider=dynamic_cast<Slider*>(c)){
    ++knobs;auto* param=parameter(*p,slider->getName());require(param!=nullptr,"Unbound knob");
    slider->setValue(slider->getMaximum(),sendNotificationSync);pump();
    require(std::abs(param->getValue()-1.f)<.002f,"Knob-to-processor binding broken");
    param->setValueNotifyingHost(.25f);pump();
    require(std::abs(slider->getValue()-param->convertFrom0to1(.25f))<.101,"Host-to-knob binding broken");
    param->setValueNotifyingHost(param->getDefaultValue());pump();
   }else if(auto* toggle=dynamic_cast<ToggleButton*>(c)){
    ++switches;auto* param=parameter(*p,toggle->getButtonText());require(param!=nullptr,"Unbound switch");
    toggle->setToggleState(!toggle->getToggleState(),sendNotificationSync);pump();
    require((param->getValue()>.5f)==toggle->getToggleState(),"Switch-to-processor binding broken");
    param->setValueNotifyingHost(0.f);pump();require(!toggle->getToggleState(),"Host-to-switch binding broken");
    param->setValueNotifyingHost(param->getDefaultValue());pump();
   }else if(dynamic_cast<TextButton*>(c))++buttons;
  }
  require(knobs==10&&switches==3&&buttons==3,"Missing native amp control");
  for(auto bounds:{Rectangle<int>(0,0,896,504),Rectangle<int>(0,0,1280,720),Rectangle<int>(0,0,1920,1080)}){
   editor->setBounds(bounds);pump();
   for(int j=0;j<editor->getNumChildComponents();++j){
    auto* c=editor->getChildComponent(j);
    if(dynamic_cast<Slider*>(c)||dynamic_cast<Button*>(c))require(editor->getLocalBounds().contains(c->getBounds()),"Control clipped at a supported size");
   }
  }
  editor->setSize(1280,720);pump();
  auto screenshot=editor->createComponentSnapshot(editor->getLocalBounds(),true,1.0f);
  require(screenshot.isValid(),"Native screenshot failed");
  if(argc>1){
   File destination(String::fromUTF8(argv[1]));auto stream=destination.createOutputStream();PNGImageFormat png;
   require(stream!=nullptr&&stream->openedOk()&&png.writeImageToStream(screenshot,*stream),"Native UI screenshot could not be saved");
  }
  const auto directory=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("LilSlam2LitePresetTest","",false);
  require(directory.createDirectory().wasOk(),"Cannot create private preset test directory");
  auto preset=directory.getChildFile("Test.liteslampreset");auto expected=slimlite::initialValues();auto xml=slimlite::makePreset(expected);
  require(xml.writeTo(preset),"Cannot save test preset");
  slimlite::RawValues values{};require(slimlite::readPreset(preset,values)&&slimlite::matches(values,expected),"Preset file round trip failed");
  require(preset.deleteFile()&&directory.deleteFile(),"Cannot clean only the private preset test files");
  std::cout<<"PASS 10 bidirectional knobs, 3 bidirectional switches, 3 preset controls, resize bounds, native screenshot, isolated file preset round trip\n";
  return 0;
 }catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
