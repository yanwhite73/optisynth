#pragma once
#include <JuceHeader.h>

class MixerReadout final:public juce::Component {
public:
    MixerReadout(){
        addAndMakeVisible(clear);
        clear.setTooltip("Clear the latched full-scale indicators for this mixer");
        clear.onClick=[this]{if(handle){handle->meters[2]=0;handle->meters[3]=0;}};
    }
    void bind(std::shared_ptr<optisynth::Controls> c,bool isStereo){
        handle=std::move(c);stereo=isStereo;levels.fill(0);clipped.fill(false);clear.setEnabled(false);
    }
    void display(float left,float right,bool clipL,bool clipR,float fall){
        std::array<float,2> next{std::max(left,levels[0]*fall),std::max(right,levels[1]*fall)};
        for(auto& n:next)if(n<.0035f)n=0;
        std::array<bool,2> clips{clipL,clipR};
        if(next==levels&&clips==clipped)return;
        levels=next;clipped=clips;clear.setEnabled(clipL||clipR);repaint();
    }
    void resized() override {clear.setBounds(getWidth()-75,3,71,21);}
    void paint(juce::Graphics& g) override {
        using namespace juce;
        g.setColour(Colour(0xff192125));g.fillRoundedRectangle(getLocalBounds().toFloat(),4);
        g.setColour(Colour(0xffe5e5df));g.setFont(Font(FontOptions(12.f)));
        g.drawText("MIX OUT   dBFS",8,3,getWidth()-85,21,Justification::centredLeft);
        const int left=23,width=getWidth()-103;
        auto xpos=[&](float db){return left+int(std::lround(width*(std::clamp(db,-48.f,6.f)+48.f)/54.f));};
        for(int ch=0;ch<(stereo?2:1);++ch){
            const int y=29+ch*18;const float db=levels[ch]>0?20.f*std::log10(levels[ch]):-100.f;
            g.setColour(Colour(0xffd5dddf));g.drawText(stereo?(ch?"R":"L"):"M",5,y-3,16,16,Justification::centred);
            g.setColour(Colour(0xff394449));g.fillRect(left,y,width,10);
            auto bar=[&](float from,float to,Colour colour){const int w=xpos(std::min(db,to))-xpos(from);if(w>0){g.setColour(colour);g.fillRect(xpos(from),y,w,10);}};
            bar(-48,-6,Colour(0xff8dc7ae));bar(-6,0,Colour(0xffefc26c));bar(0,6,Colour(0xfffa8576));
            g.setColour(clipped[ch]?Colour(0xffff8e7a):Colour(0xff596569));
            g.drawText("CLIP",getWidth()-34,y-3,30,16,Justification::centred);
            g.setColour(Colour(0xffe5e5df));g.drawText(db<=-48?String("--"):(db>0?String("+"):String())+String(db,1),left+width+1,y-3,42,16,Justification::centred);
        }
        const int y=stereo?62:45;
        g.setColour(Colour(0xffc5cfd0));g.setFont(Font(FontOptions(11.f)));
        for(int db:{-48,-24,-12,0})if(db!=-12||width>=120)g.drawText(String(db),xpos(float(db))-12,y,24,14,Justification::centred);
    }
    juce::TextButton clear{"Clear clip"};
private:
    std::shared_ptr<optisynth::Controls> handle;
    std::array<float,2> levels{};std::array<bool,2> clipped{};bool stereo=false;
};
