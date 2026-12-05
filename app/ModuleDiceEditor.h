#pragma once
#include "PatchIO.h"

class ModuleDiceEditor final : public juce::Component {
public:
    using Range=optisynth::ModuleDiceRange;
    using Update=std::function<void(std::optional<Range>)>;

    ModuleDiceEditor(const juce::String& module,Range defaults,std::optional<Range> stored,bool score,Update save,bool wire,std::function<void(bool)> chooseWiring)
        : inherited(defaults), sequence(score), change(std::move(save)) {
        label(title,module+" dice",16,9,355,28);
        title.setFont(juce::Font(19.f,juce::Font::bold));
        addAndMakeVisible(custom);
        custom.setButtonText("Use custom range for this module");
        custom.setBounds(16,43,355,27);
        custom.setToggleState(stored.has_value(),juce::dontSendNotification);
        label(minimum,"Min",149,80,98,22);label(maximum,"Max",258,80,98,22);
        label(amount,"Amount",16,107,121,30);
        label(count,score?"Score edits":"Controls",16,149,121,30);
        const juce::String hint=score?"Amount sets the share of selected score edits to apply."
                                         :"Amount limits how far each selected knob can move.";
        label(help,hint,16,193,360,24);
        for(size_t i=0;i<fields.size();++i){
            auto& field=fields[i];addAndMakeVisible(field);
            field.setName((i<2?amount:count).getText()+(i%2?" maximum":" minimum"));
            field.setBounds(i%2?257:148,i<2?104:146,103,36);
            field.setSliderStyle(juce::Slider::IncDecButtons);
            field.setTextBoxStyle(juce::Slider::TextBoxLeft,false,60,28);
            field.setScrollWheelEnabled(false);
            field.setRange(i<2?0:1,i<2?100:16,1);
            if(i<2)field.setTextValueSuffix("%");
            field.onValueChange=[this,i]{
                if(!custom.getToggleState())return;
                auto& other=fields[i^1];
                const auto value=fields[i].getValue();
                if((i%2==0 && value>other.getValue()) || (i%2==1 && value<other.getValue()))
                    other.setValue(value,juce::dontSendNotification);
                change(values());
            };
        }
        addAndMakeVisible(routing);
        routing.setButtonText("Roll routing instead of "+juce::String(score?"score":"controls"));
        routing.setBounds(16,227,354,28);
        routing.setToggleState(wire,juce::dontSendNotification);
        routing.onClick=[this,chooseWiring]{
            chooseWiring(routing.getToggleState());
            display(values());
        };
        display(stored.value_or(defaults));
        custom.onClick=[this]{
            display(inherited);
            change(custom.getToggleState()?std::optional<Range>(values()):std::nullopt);
        };
        setSize(382,266);
    }
    void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff252c30));}
    Range values() const {
        return {int(fields[0].getValue()),int(fields[1].getValue()),int(fields[2].getValue()),int(fields[3].getValue())};
    }
    juce::ToggleButton custom,routing;
    std::array<juce::Slider,4> fields;
private:
    Range inherited;
    bool sequence;
    Update change;
    juce::Label title,minimum,maximum,amount,count,help;
    void label(juce::Label& l,const juce::String& text,int x,int y,int w,int h){
        addAndMakeVisible(l);l.setText(text,juce::dontSendNotification);l.setBounds(x,y,w,h);
        l.setColour(juce::Label::textColourId,juce::Colours::whitesmoke);
    }
    void display(Range range){
        const bool wire=routing.getToggleState();
        custom.setEnabled(!wire);
        if(wire)help.setText("Auditions one cable or modulation for this module.",juce::dontSendNotification);
        else if(sequence)help.setText(custom.getToggleState()?"Amount sets the share of selected score edits to apply.":"This sequencer uses its full Keep-mode roll.",juce::dontSendNotification);
        else help.setText("Amount limits how far each selected knob can move.",juce::dontSendNotification);
        for(auto* l:{&minimum,&maximum,&amount,&count})l->setVisible(!wire && (!sequence||custom.getToggleState()));
        const std::array<int,4> values{range.amountMin,range.amountMax,range.countMin,range.countMax};
        for(size_t i=0;i<fields.size();++i){
            fields[i].setValue(values[i],juce::dontSendNotification);
            fields[i].setVisible(!wire && (!sequence||custom.getToggleState()));
            fields[i].setEnabled(!wire && custom.getToggleState());
        }
    }
};
