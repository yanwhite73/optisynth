#pragma once
#include <JuceHeader.h>

namespace optiui {
// A DAW owns the plug-in window. Keep rack tools inside that editor so they
// follow its visibility, scale and stacking order for this instance.
class RackToolWindow : public juce::DocumentWindow {
public:
    RackToolWindow(juce::Component& opener,const juce::String& title,juce::Colour colour)
        : DocumentWindow(title,colour,DocumentWindow::closeButton,
                         opener.findParentComponentOfClass<juce::AudioProcessorEditor>()==nullptr),
          host(opener.findParentComponentOfClass<juce::AudioProcessorEditor>()){
        setUsingNativeTitleBar(host==nullptr);
        if(host){
            setTitleBarButtonsRequired(0,false);
            closeTool.setTitle("Close "+title);
            closeTool.onClick=[this]{closeButtonPressed();};
            addAndMakeVisible(closeTool);
        }
    }
    void positionTool(int width,int height){
        if(!host){centreWithSize(width,height);return;}
        setResizable(false,false);
        setSize(width,height);
        host->addChildComponent(this);
        fitToHost();
    }
    void resized() override {
        DocumentWindow::resized();
        if(host)closeTool.setBounds(getWidth()-74,3,68,std::max(18,getTitleBarHeight()-6));
    }
    void parentSizeChanged() override { if(host)fitToHost(); }
    void closeButtonPressed() override {setVisible(false);}
private:
    void fitToHost(){
        if(getWidth()<=0 || getHeight()<=0)return;
        const float w=float(host->getWidth()),h=float(host->getHeight());
        const float scale=std::min({1.f,w/getWidth(),h/getHeight()});
        if(scale<=0)return;
        setTopLeftPosition(0,0);
        setTransform(juce::AffineTransform::scale(scale).translated((w-scale*getWidth())*.5f,(h-scale*getHeight())*.5f));
    }
    juce::Component::SafePointer<juce::AudioProcessorEditor> host;
    juce::TextButton closeTool{"Close"};
};
}
