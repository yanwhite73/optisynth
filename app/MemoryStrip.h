#pragma once
#include <JuceHeader.h>
#include "../src/modular/memory_sequence.h"

namespace optiui {
class MemoryStrip final:public juce::Component {
    std::shared_ptr<optisynth::Controls> handle;
    std::function<void(const std::string&,float)> change;
    std::array<juce::TextButton,4> buttons;
public:
    MemoryStrip(std::shared_ptr<optisynth::Controls> h,std::function<void(const std::string&,float)> edit)
        :handle(std::move(h)),change(std::move(edit)){
        const char* names[]={"Catch rhythm","Change one","Catch pitch","Change one"};
        for(int i=0;i<4;++i){
            auto& b=buttons[size_t(i)];addAndMakeVisible(b);b.setButtonText(names[i]);b.setEnabled(bool(handle)&&bool(change));
            b.setTooltip(i%2?"Revise one remembered decision in this lane and keep the result":"Hold this lane at its current take; Save recalls exactly this loop");
            b.setWantsKeyboardFocus(false);b.onClick=[this,i]{capture(i/2,(i%2)!=0);};
        }
    }
    void capture(int lane,bool mutate){
        using namespace optisynth;
        if(!handle||!change)return;
        const int drift=lane?MemPitchDrift:MemRhythmDrift,base=lane?MemPitchTake:MemRhythmTake;
        const int heard=handle->values[drift].load()>0?handle->laneHeads[lane].load():int(handle->values[base].load());
        const auto& ps=memoryPanel().parameters;
        handle->editRevision.fetch_add(1);
        change(ps[base].id,float((heard+int(mutate))&65535));
        change(ps[drift].id,0);
        handle->editRevision.fetch_add(1);repaint();
    }
    void resized()override{
        auto area=getLocalBounds().removeFromBottom(25);
        for(auto& b:buttons)b.setBounds(area.removeFromLeft(getWidth()/4).reduced(1,1));
    }
    void paint(juce::Graphics& g)override{
        using namespace optisynth;
        auto area=getLocalBounds().withTrimmedBottom(26);
        g.setColour(juce::Colour(0xff202a30));g.fillRoundedRectangle(area.toFloat(),4.f);
        if(!handle){g.setColour(juce::Colours::white);g.drawText("Connect a memory output to see the loop",area,juce::Justification::centred);return;}
        auto read=[&](int k){return handle->values[size_t(k)].load(std::memory_order_relaxed);};
        const int n=std::clamp(int(read(MemLength)),1,32);
        const unsigned rt=unsigned(read(MemRhythmDrift)>0?handle->laneHeads[0].load():int(read(MemRhythmTake)));
        const unsigned pt=unsigned(read(MemPitchDrift)>0?handle->laneHeads[1].load():int(read(MemPitchTake)));
        area.reduce(5,4);auto rhythm=area.removeFromTop(area.getHeight()/2);auto pitch=area;
        g.setColour(juce::Colour(0xfff1d692));g.setFont(juce::Font(juce::FontOptions(12.f)));
        g.drawText("Rhythm",rhythm.removeFromLeft(48),juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xffacd8cf));g.drawText("Pitch",pitch.removeFromLeft(48),juce::Justification::centredLeft);
        const float width=float(rhythm.getWidth())/n;const int head=handle->playhead.load();
        for(int s=0;s<n;++s){
            auto c=memoryCell(unsigned(read(MemSeed)),n,s,rt,pt,read(MemDensity),int(read(MemRoot)),int(read(MemScale)),int(read(MemSpread)));
            const float x=rhythm.getX()+s*width,w=std::max(1.f,width-1.f);
            g.setColour(c.hit?juce::Colour(0xfff1d692).withMultipliedBrightness(c.accent+.16f):juce::Colour(0xff435056));
            g.fillRect(x,float(rhythm.getY()+2),w,float(rhythm.getHeight()-4));
            const float h=std::clamp((c.pitch-read(MemRoot))/std::max(1.f,read(MemSpread)),0.f,1.f)*(pitch.getHeight()-5)+2;
            g.setColour(juce::Colour(0xffacd8cf));g.fillRect(x,float(pitch.getBottom())-h,w,h);
            if(s==head){g.setColour(juce::Colours::white);g.drawRect(x,float(rhythm.getY()),w,float(pitch.getBottom()-rhythm.getY()),1.f);}
        }
    }
};
}
