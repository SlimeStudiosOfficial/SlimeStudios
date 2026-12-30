#pragma once
#include "LitePresets.h"

// No timer, WebView, animation, audio telemetry, DSP inspection or audio thread
// UI calls. JUCE attachments deliver parameter changes via its message queue.
class Editor final : public juce::AudioProcessorEditor,
                     private juce::ValueTree::Listener, private juce::AsyncUpdater {
    using Param=slimlite::Param;
    struct Position { Param param; float x,y,r; };
    static constexpr std::array<Position,10> knobs{{
        {Param::Input,.1890f,.6944f,.0268f}, {Param::Gain,.2664f,.6944f,.0253f},
        {Param::Scream,.3326f,.6944f,.0238f}, {Param::Threshold,.4003f,.6918f,.0238f},
        {Param::Bass,.4665f,.6944f,.0238f}, {Param::Mid,.5327f,.6918f,.0238f},
        {Param::Treble,.5990f,.6918f,.0238f}, {Param::Presence,.6652f,.6944f,.0238f},
        {Param::Volume,.7329f,.6918f,.0238f}, {Param::Output,.8103f,.6944f,.0268f}
    }};
    static constexpr std::array<Position,3> switches{{
        {Param::Boost,.4263f,.8479f,.0156f}, {Param::Bite,.4993f,.8479f,.0156f},
        {Param::Gate,.5729f,.8479f,.0158f}
    }};
    static juce::Image crop(const juce::Image& img,Position pos,float ratio) {
        const int x=juce::roundToInt(pos.x*img.getWidth()),y=juce::roundToInt(pos.y*img.getHeight());
        const int r=juce::roundToInt(pos.r*img.getWidth()*ratio);
        return img.getClippedImage({x-r,y-r,2*r,2*r}).createCopy();
    }
    static void rotateFace(juce::Graphics& g,const juce::Image& img,float cx,float cy,float r,float angle) {
        if(!img.isValid())return;
        juce::Graphics::ScopedSaveState saved(g);
        juce::Path circle;circle.addEllipse(cx-r,cy-r,2*r,2*r);g.reduceClipRegion(circle);
        g.drawImageTransformed(img,juce::AffineTransform::translation(-img.getWidth()*.5f,-img.getHeight()*.5f)
                                .scaled(2*r/img.getWidth()).rotated(angle).translated(cx,cy));
    }
    class Knob final : public juce::Slider {
    public:
        Knob(juce::Image img,Position v):face(std::move(img)),pos(v){
            const auto& spec=slimlite::specs[pos.param];
            setName(spec.name);setTitle(spec.name);setWantsKeyboardFocus(true);
            setSliderStyle(juce::Slider::RotaryVerticalDrag);setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
            setRange(spec.min,spec.max,spec.step);setDoubleClickReturnValue(true,slimlite::defaultFor(pos.param));
            setRotaryParameters(1.25f*juce::MathConstants<float>::pi,2.75f*juce::MathConstants<float>::pi,true);
        }
        void paint(juce::Graphics& g) override{
            const float scale=getWidth()/76.f, cx=getWidth()*.5f, cy=38*scale;
            const float radius=pos.r*1280*.82f*scale;
            const float frac=float((getValue()-getMinimum())/(getMaximum()-getMinimum()));
            rotateFace(g,face,cx,cy,radius,(frac-.5f)*1.5f*juce::MathConstants<float>::pi);
            const auto& spec=slimlite::specs[pos.param];
            const bool db=spec.min<0;
            auto value=juce::String(db?getValue():getValue()*10.,1)+(db?" dB":"");
            g.setColour(juce::Colour(0xffd7d3cc));g.setFont(juce::Font(11.5f*scale,juce::Font::bold));
            g.drawText(value,0,juce::roundToInt(73*scale),getWidth(),juce::roundToInt(15*scale),juce::Justification::centred);
            if(hasKeyboardFocus(false)){g.setColour(juce::Colour(0xffc68af1));g.drawEllipse(cx-radius-2,cy-radius-2,2*radius+4,2*radius+4,1);}
        }
    private:juce::Image face;Position pos;
    };
    class Switch final : public juce::ToggleButton {
    public:
        Switch(juce::Image img,Position pos):face(std::move(img)){
            setButtonText(slimlite::specs[pos.param].name);setTitle(slimlite::specs[pos.param].name);
            setClickingTogglesState(true);setWantsKeyboardFocus(true);
        }
        void paintButton(juce::Graphics& g,bool,bool) override{
            const float s=getWidth()/56.f,cx=getWidth()*.5f,cy=27*s,r=16*s;
            rotateFace(g,face,cx,cy,r,getToggleState()?0.f:juce::MathConstants<float>::pi);
            g.setColour(juce::Colour(0xffd7d3cc));g.setFont(juce::Font(10.5f*s,juce::Font::bold));
            g.drawText(getToggleState()?"ON":"OFF",0,juce::roundToInt(47*s),getWidth(),juce::roundToInt(12*s),juce::Justification::centred);
            if(hasKeyboardFocus(false)){g.setColour(juce::Colour(0xffc68af1));g.drawEllipse(cx-r-2,cy-r-2,2*r+4,2*r+4,1);}
        }
    private:juce::Image face;
    };
    class SurfaceButton final : public juce::TextButton {
    public:
        explicit SurfaceButton(juce::String caption,bool display=false):juce::TextButton(caption),showText(display){setWantsKeyboardFocus(true);}
        void paintButton(juce::Graphics& g,bool hot,bool down) override{
            if(showText){g.setColour(juce::Colour(0xffdcd1e1));g.setFont(juce::Font(getHeight()*.35f,juce::Font::bold));
                g.drawFittedText(getButtonText(),getLocalBounds().reduced(7,3),juce::Justification::centred,1,.65f);}
            if(hot||down||hasKeyboardFocus(false)){g.setColour(juce::Colour(0xffb776d5));g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(2),3,1);}
        }
    private:bool showText;
    };
public:
    explicit Editor(Processor& processor):AudioProcessorEditor(processor),p(processor),
        art(juce::ImageFileFormat::loadFrom(BinaryData::LiteBackground_jpg,BinaryData::LiteBackground_jpgSize)) {
        setOpaque(true);
        for(size_t i=0;i<knobs.size();++i){
            const auto pos=knobs[i]; knobControls[i]=std::make_unique<Knob>(crop(art,pos,.82f),pos);
            addAndMakeVisible(*knobControls[i]);
            knobAttach[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state,slimlite::specs[pos.param].id,*knobControls[i]);
        }
        for(size_t i=0;i<switches.size();++i){
            const auto pos=switches[i]; switchControls[i]=std::make_unique<Switch>(crop(art,pos,.80f),pos);
            addAndMakeVisible(*switchControls[i]);
            switchAttach[i]=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state,slimlite::specs[pos.param].id,*switchControls[i]);
        }
        addAndMakeVisible(preset);addAndMakeVisible(save);addAndMakeVisible(remove);
        preset.setTitle("Select preset");save.setTitle("Save preset");remove.setTitle("Delete selected preset");
        preset.onClick=[this]{showPresets();}; save.onClick=[this]{savePrompt();}; remove.onClick=[this]{deletePrompt();};
        p.state.state.addListener(this);refreshPreset();
        setResizable(true,true);setResizeLimits(896,504,1920,1080);
        if(auto* c=getConstrainer())c->setFixedAspectRatio(16./9.);
        setSize(1120,630);
    }
    ~Editor() override {p.state.state.removeListener(this);cancelPendingUpdate();}
    void paint(juce::Graphics& g) override{
        g.fillAll(juce::Colours::black);
        if(art.isValid())g.drawImage(art,getLocalBounds().toFloat());
    }
    void resized() override{
        auto rect=[this](float x,float y,float w,float h){
            return juce::Rectangle<int>{juce::roundToInt(x/1280*getWidth()),juce::roundToInt(y/720*getHeight()),
                juce::roundToInt(w/1280*getWidth()),juce::roundToInt(h/720*getHeight())};
        };
        for(size_t i=0;i<knobs.size();++i)knobControls[i]->setBounds(rect(knobs[i].x*1280-38,knobs[i].y*720-38,76,89));
        for(size_t i=0;i<switches.size();++i)switchControls[i]->setBounds(rect(switches[i].x*1280-28,switches[i].y*720-27,56,60));
        preset.setBounds(rect(.771f*1280,.193f*720,.138f*1280,.056f*720));
        save.setBounds(rect(.770f*1280,.260f*720,.067f*1280,.052f*720));
        remove.setBounds(rect(.840f*1280,.260f*720,.069f*1280,.052f*720));
    }
private:
    Processor& p;juce::Image art;
    std::array<std::unique_ptr<Knob>,knobs.size()> knobControls;
    std::array<std::unique_ptr<Switch>,switches.size()> switchControls;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,knobs.size()> knobAttach;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,switches.size()> switchAttach;
    SurfaceButton preset{"NO PRESET",true},save{"SAVE"},remove{"DELETE"};
    juce::String currentName;juce::File selected;slimlite::RawValues reference{};bool hasReference=false;
    std::unique_ptr<juce::AlertWindow> dialog;
    void valueTreePropertyChanged(juce::ValueTree&,const juce::Identifier&)override{triggerAsyncUpdate();}
    void valueTreeRedirected(juce::ValueTree&)override{triggerAsyncUpdate();}
    void handleAsyncUpdate()override{refreshPreset();}
    static bool validFileName(const juce::String& n){
        return n.isNotEmpty()&&juce::File::createLegalFileName(n)==n
            &&(n.endsWithIgnoreCase(".liteslampreset")||n.endsWithIgnoreCase(".chugpreset"));
    }
    void refreshPreset(){
        auto name=p.state.state.getProperty("litePresetName").toString();
        if(name!=currentName){
            currentName=name;selected=juce::File();hasReference=false;
            if(validFileName(name)){selected=slimlite::presetDirectory().getChildFile(name);hasReference=slimlite::readPreset(selected,reference);}
        }
        preset.setButtonText(hasReference?selected.getFileNameWithoutExtension()+(slimlite::matches(p.values(),reference)?"":" *"):"NO PRESET");
        remove.setEnabled(hasReference);
    }
    void choose(const juce::File& file){
        slimlite::RawValues vals{};
        if(!file.isAChildOf(slimlite::presetDirectory())||!slimlite::readPreset(file,vals)){
            warn("This file is invalid or requires Studio Comp. No parameters changed.");return;
        }
        slimlite::applyPreset(p.state,vals);p.state.state.setProperty("litePresetName",file.getFileName(),nullptr);refreshPreset();
    }
    void showPresets(){
        auto dir=slimlite::presetDirectory();if(!dir.createDirectory().wasOk()){warn("Unable to create the Lite preset directory.");return;}
        auto files=dir.findChildFiles(juce::File::findFiles,false,"*.liteslampreset;*.chugpreset");
        juce::PopupMenu menu;
        menu.addItem(1,"Centered defaults");
        for(int i=0;i<files.size();++i)menu.addItem(i+2,files[i].getFileNameWithoutExtension());
        juce::Component::SafePointer<Editor> safe(this);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&preset),[safe,files](int id){
            if(safe==nullptr||id<=0)return;
            if(id==1){slimlite::applyPreset(safe->p.state,slimlite::initialValues());safe->p.state.state.removeProperty("litePresetName",nullptr);safe->refreshPreset();}
            else if(id-2<files.size())safe->choose(files[id-2]);
        });
    }
    static void warn(const juce::String& msg){juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,"Lil Slam2 Lite",msg,"OK");}
    void savePrompt(){
        if(dialog)return;
        dialog=std::make_unique<juce::AlertWindow>("Save Lite preset","Save the current settings in the separate Lite preset bank.",juce::MessageBoxIconType::NoIcon,this);
        dialog->addTextEditor("name",hasReference?selected.getFileNameWithoutExtension():"My preset","Name");
        dialog->addButton("Save",1,juce::KeyPress(juce::KeyPress::returnKey));dialog->addButton("Cancel",0,juce::KeyPress(juce::KeyPress::escapeKey));
        juce::Component::SafePointer<Editor> safe(this);
        dialog->enterModalState(true,juce::ModalCallbackFunction::create([safe](int result){
            if(safe==nullptr||!safe->dialog)return;
            if(result==1){
                auto name=juce::File::createLegalFileName(safe->dialog->getTextEditorContents("name").trim()).substring(0,70);
                auto dir=slimlite::presetDirectory();
                if(name.isEmpty()||!dir.createDirectory().wasOk())warn("Preset not saved.");
                else{
                    auto file=dir.getNonexistentChildFile(name,".liteslampreset",false);
                    auto xml=slimlite::makePreset(safe->p.values());
                    if(!xml.writeTo(file))warn("Preset not saved.");
                    else{safe->p.state.state.setProperty("litePresetName",file.getFileName(),nullptr);safe->refreshPreset();}
                }
            }
            juce::MessageManager::callAsync([safe]{if(safe!=nullptr)safe->dialog.reset();});
        }),false);
    }
    void deletePrompt(){
        if(!hasReference||dialog||!selected.isAChildOf(slimlite::presetDirectory()))return;
        auto file=selected;
        juce::Component::SafePointer<Editor> safe(this);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon,"Delete Lite preset","Move "+file.getFileNameWithoutExtension()+" to Trash?","Delete","Cancel",this,
            juce::ModalCallbackFunction::create([safe,file](int result){
                if(safe==nullptr||result!=1)return;
                if(!file.isAChildOf(slimlite::presetDirectory())||!file.moveToTrash()){warn("Preset not deleted.");return;}
                if(safe->selected==file){safe->p.state.state.removeProperty("litePresetName",nullptr);safe->refreshPreset();}
            }));
    }
};
