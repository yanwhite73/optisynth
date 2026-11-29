#pragma once
#include "PatchVariation.h"

class VariationPanel final : public juce::Component {
public:
    using Action=std::function<juce::String(optisynth::Roll,const std::string&,int,int)>;
    VariationPanel(const optisynth::RackDocument& doc,const std::string& selected,int low,int high,Action run,
                   std::function<juce::String()> undo,bool canUndo,std::function<void(int,int)> saveRange){
        for(auto* c:std::initializer_list<juce::Component*>{&modules,&one,&all,&subset,&route,&wire,&chain,&restore,&minimum,&maximum,&range,&feedback})
            addAndMakeVisible(c);
        showModules(doc,selected);
        range.setText("Module count",juce::dontSendNotification);
        minimum.setTooltip("Minimum modules for a selection or a new chain");
        maximum.setTooltip("Maximum modules for a selection or a new chain");
        for(int i=1;i<=8;++i){minimum.addItem("Min "+juce::String(i),i);maximum.addItem("Max "+juce::String(i),i);}
        minimum.setSelectedId(low,juce::dontSendNotification);maximum.setSelectedId(high,juce::dontSendNotification);
        minimum.onChange=[this,saveRange]{if(minimum.getSelectedId()>maximum.getSelectedId())maximum.setSelectedId(minimum.getSelectedId(),juce::dontSendNotification);saveRange(minimum.getSelectedId(),maximum.getSelectedId());};
        maximum.onChange=[this,saveRange]{if(maximum.getSelectedId()<minimum.getSelectedId())minimum.setSelectedId(maximum.getSelectedId(),juce::dontSendNotification);saveRange(minimum.getSelectedId(),maximum.getSelectedId());};
        auto bind=[&](juce::TextButton& b,optisynth::Roll mode){
            b.onClick=[this,run,mode]{feedback.setText(run(mode,ids.at(size_t(modules.getSelectedId()-1)),minimum.getSelectedId(),maximum.getSelectedId()),juce::dontSendNotification);};
        };
        using optisynth::Roll;
        bind(one,Roll::module);bind(all,Roll::patch);bind(subset,Roll::subset);
        bind(route,Roll::modulation);bind(wire,Roll::cable);bind(chain,Roll::chain);
        restore.setEnabled(canUndo);
        restore.onClick=[this,undo]{feedback.setText(undo(),juce::dontSendNotification);};
        feedback.setFont(juce::Font(14.f));
        setSize(376,267);
    }
    void showModules(const optisynth::RackDocument& doc,const std::string& selected){
        auto choice=modules.getSelectedId()?ids.at(size_t(modules.getSelectedId()-1)):selected;
        modules.clear(juce::dontSendNotification);ids.clear();
        for(const auto& n:doc.graph.nodes){
            modules.addItem(juce::String(n.id)+" / "+optisynth::panel(n.type).name,modules.getNumItems()+1);
            ids.push_back(n.id);
            if(n.id==choice)modules.setSelectedId(modules.getNumItems(),juce::dontSendNotification);
        }
        if(!modules.getSelectedId())modules.setSelectedId(1,juce::dontSendNotification);
    }
    void setUndoEnabled(bool enabled){restore.setEnabled(enabled);}
    void resized() override {
        modules.setBounds(8,6,217,29);one.setBounds(231,6,137,29);
        all.setBounds(8,43,177,30);subset.setBounds(191,43,177,30);
        range.setBounds(9,79,120,28);minimum.setBounds(133,79,107,28);maximum.setBounds(246,79,122,28);
        route.setBounds(8,119,177,30);wire.setBounds(191,119,177,30);
        chain.setBounds(8,155,177,30);restore.setBounds(191,155,177,30);
        feedback.setBounds(8,193,360,65);
    }
private:
    juce::ComboBox modules,minimum,maximum;
    juce::TextButton one{"Vary module"},all{"Vary whole patch"},subset{"Vary module selection"},
        route{"Add modulation route"},wire{"Add audio cable"},chain{"Insert module chain"},restore{"Undo last roll"};
    juce::Label range,feedback;
    std::vector<std::string> ids;
};
