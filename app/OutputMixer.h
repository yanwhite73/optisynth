#pragma once
#include "Theme.h"
#include "PatchIO.h"

namespace optiui {

// Audio ancestry only. A mixer used as a modulation source is outside the output mix.
inline std::set<std::string> outputAudioNodes(const optisynth::GraphSpec& graph,const optisynth::Registry& registry){
    using namespace optisynth;
    std::map<std::string,const ModuleType*> types;
    for(const auto& node:graph.nodes)for(const auto& type:registry)if(type.id==node.type){types[node.id]=&type;break;}
    std::vector<std::string> pending;
    for(const auto& out:graph.outputs)pending.push_back(out.node);
    std::set<std::string> result;
    while(!pending.empty()){
        auto id=std::move(pending.back());pending.pop_back();
        if(!result.insert(id).second)continue;
        auto type=types.find(id);
        if(type==types.end())continue;
        for(const auto& cable:graph.connections)if(cable.destination.node==id){
            for(const auto& port:type->second->inputs)if(port.id==cable.destination.port && port.type==SignalType::Audio){
                pending.push_back(cable.source.node);break;
            }
        }
    }
    return result;
}

class OutputMixer final : public juce::Component,private juce::Timer {
public:
    using Adjust=std::function<void(float,bool)>; // effective live level, whether to store the edit
    explicit OutputMixer(std::function<float()> meter):readPeak(std::move(meter)){
        addAndMakeVisible(scroll);scroll.setViewedComponent(&body,false);scroll.setScrollBarsShown(true,false);
        body.addAndMakeVisible(peak);peak.setJustificationType(juce::Justification::centredRight);
        timerCallback();startTimerHz(15);
    }
    ~OutputMixer() override {
        stopListening();
        scroll.setViewedComponent(nullptr,false);
    }
    void stopListening(){
        if(monitor)monitor->listenPoint=-1;
        for(auto& row:rows)if(soloGroup(row->group))row->adjust(row->gain,false);
        for(auto& row:rows)row->listening=false;
    }
    void listenAfter(std::shared_ptr<optisynth::RouteControls> binding){
        monitor=std::move(binding);
        heading("LISTEN AFTER");
        listen.setComponentID("listen");listen.setName("Listen after");listen.addItem("Finished patch",1);
        for(size_t i=0;i<monitor->listenPoints.size();++i){
            const auto& e=monitor->listenPoints[i];
            listen.addItem(e.node+" / "+e.port,int(i)+2);
        }
        listen.setSelectedId(1,juce::dontSendNotification);
        listen.onChange=[this]{monitor->listenPoint=listen.getSelectedId()-2;};
        listen.setBounds(14,y,425,26);body.addAndMakeVisible(listen);y+=33;
    }
    void heading(const juce::String& title){
        auto label=std::make_unique<juce::Label>();
        label->setText(title,juce::dontSendNotification);
        label->setColour(juce::Label::textColourId,juce::Colour(0xffa3d1d3));
        label->setBounds(10,y,392,24);body.addAndMakeVisible(*label);headers.push_back(std::move(label));y+=25;
    }
    void channel(const juce::String& title,const juce::String& group,float initial,float maximum,bool allowSolo,Adjust adjust){
        auto row=std::make_unique<Row>();auto* r=row.get();
        const auto channelId=group+"/"+juce::String(int(std::count_if(rows.begin(),rows.end(),[&](const auto& item){return item->group==group;})));
        r->gainControl.setComponentID(channelId+"/level");r->solo.setComponentID(channelId+"/solo");
        r->group=group;r->gain=initial;r->adjust=std::move(adjust);
        r->name.setText(title,juce::dontSendNotification);r->name.setBounds(12,y,435,20);
        r->gainControl.setName(title);r->gainControl.setRange(-60,juce::Decibels::gainToDecibels(maximum),.1);
        r->gainControl.setScrollWheelEnabled(false);r->gainControl.setSliderStyle(juce::Slider::LinearHorizontal);
        r->gainControl.setTextBoxStyle(juce::Slider::TextBoxRight,true,72,22);
        r->gainControl.textFromValueFunction=[](double db){return db<=-60?juce::String("Mute"):juce::String(db,1)+" dB";};
        r->gainControl.setValue(juce::Decibels::gainToDecibels(double(initial),-60.),juce::dontSendNotification);
        r->gainControl.updateText();r->gainControl.setDoubleClickReturnValue(true,0);r->gainControl.setBounds(14,y+20,allowSolo?349:425,27);
        r->gainControl.onValueChange=[this,r]{
            r->gain=juce::Decibels::decibelsToGain(float(r->gainControl.getValue()),-60.f);
            r->adjust(r->gain,true);
            if(soloGroup(r->group)&&!r->listening)r->adjust(0,false);
        };
        body.addAndMakeVisible(r->name);body.addAndMakeVisible(r->gainControl);
        if(allowSolo){
            r->solo.setName("Solo "+title);r->solo.setButtonText("Solo");r->solo.setBounds(372,y+20,66,26);body.addAndMakeVisible(r->solo);
            r->solo.onClick=[this,r]{
                bool turnOn=!r->listening;
                for(auto& other:rows)if(other->group==r->group){
                    other->listening=turnOn && other.get()==r;
                    other->solo.setToggleState(other->listening,juce::dontSendNotification);
                    other->adjust(turnOn && !other->listening?0.f:other->gain,false);
                }
            };
        }
        rows.push_back(std::move(row));y+=51;
    }
    void finish(){body.setSize(456,y+8);setSize(476,std::min(y+12,490));}
    void resized() override {scroll.setBounds(getLocalBounds());peak.setBounds(308,4,130,22);}
    void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff222b30));}
private:
    struct Row {
        juce::Label name;juce::Slider gainControl;MonitorButton solo;juce::String group;float gain=1;bool listening=false;Adjust adjust;
    };
    bool soloGroup(const juce::String& group) const {
        return std::any_of(rows.begin(),rows.end(),[&](const auto& row){return row->group==group && row->listening;});
    }
    void timerCallback() override {
        float db=juce::Decibels::gainToDecibels(readPeak(),-96.f);
        peak.setText(db<=-96?"Silent":juce::String(db,1)+" dBFS",juce::dontSendNotification);
    }
    std::shared_ptr<optisynth::RouteControls> monitor;juce::ComboBox listen;
    int y=4;std::function<float()> readPeak;juce::Viewport scroll;juce::Component body;juce::Label peak;
    std::vector<std::unique_ptr<juce::Label>> headers;std::vector<std::unique_ptr<Row>> rows;
};
}
