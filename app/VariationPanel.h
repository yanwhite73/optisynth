#pragma once
#include "PatchVariation.h"

// Requests 172, 179 and 180: the Randomise panel with Optimystery-style range controls.
// See docs/architecture/ROLL_RANGES.md. Every slider ignores the scroll wheel (request 55).
class VariationPanel final : public juce::Component {
public:
    using Action=std::function<juce::String(optisynth::Roll,const std::string&)>;
    VariationPanel(const optisynth::RackDocument& doc,const std::string& selected,optisynth::RollSettings initial,Action run,
                   std::function<juce::String()> undo,bool canUndo,std::function<void(const optisynth::RollSettings&)> save,
                   std::function<void(const std::string&,juce::Component*)> locks):settings(initial),store(std::move(save)){
        using optisynth::Roll;
        for(auto* c:std::initializer_list<juce::Component*>{&modules,&one,&lockButton,&restore,&all,&subset,&chain,&wire,&route,&reroll,
                &perFamily,&feedback,&depthTitle,&countTitle,&familyTitle,&movementTitle,&chanceTitle,&warpTitle})addAndMakeVisible(c);
        showModules(doc,selected);
        for(auto* l:{&depthTitle,&countTitle,&familyTitle,&movementTitle}){l->setFont(juce::Font(juce::FontOptions(12.f)).boldened());l->setColour(juce::Label::textColourId,juce::Colours::white.withAlpha(.8f));}
        depthTitle.setText("DEPTH",juce::dontSendNotification);countTitle.setText("COUNTS",juce::dontSendNotification);
        familyTitle.setText("FAMILIES",juce::dontSendNotification);movementTitle.setText("MOVEMENT",juce::dontSendNotification);
        chanceTitle.setText("Chance",juce::dontSendNotification);warpTitle.setText("Warp",juce::dontSendNotification);
        for(auto* l:{&chanceTitle,&warpTitle})l->setJustificationType(juce::Justification::centred);

        amount=slider("Amount","Each rolled control lands anywhere within this share of its range around the saved value. 0 changes nothing; 100 can reach the whole range.",0,100,1,"%",settings.amount,[this](double v){settings.amount=int(v);});
        model=slider("Model change","Chance that a rolled module also switches its model, mode, shape or quality.",0,100,1,"%",settings.modelChance,[this](double v){settings.modelChance=int(v);});
        perFamily.setButtonText("Per-family warp");perFamily.setToggleState(settings.perFamily,juce::dontSendNotification);
        perFamily.setTooltip("On: each family uses its own Warp instead of Amount");
        perFamily.onClick=[this]{settings.perFamily=perFamily.getToggleState();refreshEnabled();changed();};
        controlsMin=counter("Controls","Controls changed per rolled module (panel controls first)",1,16,settings.controlsMin,settings.controlsMax,
                            [this](int a,int b){settings.controlsMin=a;settings.controlsMax=b;});
        modulesMin=counter("Modules","Modules in a selection roll, and the length of an inserted chain",1,8,settings.modulesMin,settings.modulesMax,
                           [this](int a,int b){settings.modulesMin=a;settings.modulesMax=b;});
        routesMin=counter("Routes","Modulation routes added by one routing roll",1,16,settings.routesMin,settings.routesMax,
                          [this](int a,int b){settings.routesMin=a;settings.routesMax=b;});
        for(int f=0;f<optisynth::kRollFamilies;++f){
            auto& row=families[size_t(f)];
            row.name.setText(optisynth::rollFamilyName(f),juce::dontSendNotification);addAndMakeVisible(row.name);
            row.chance=bare(f==optisynth::kSequencers?"Chance a sequencer joins a patch roll (Keep mode: its pitch set and rhythm stay)":
                            "Chance a module of this family joins a patch or selection roll; also its weight in chains. 0 excludes it.",
                            0,100,1,"%",settings.families[size_t(f)].chance,[this,f](double v){settings.families[size_t(f)].chance=int(v);});
            row.warp=bare("Depth for this family when Per-family warp is on",0,100,1,"%",settings.families[size_t(f)].warp,
                          [this,f](double v){settings.families[size_t(f)].warp=int(v);});
        }
        share=slider("Sound share","Share of new routes on sound modules; the rest go to effects. The other side fills in when one has no targets.",0,100,1,"%",settings.soundShare,[this](double v){settings.soundShare=int(v);});
        rateMin=slider("Rate min","Slowest new movement",.01,10,.001," Hz",settings.rateMin,[this](double v){settings.rateMin=float(v);if(settings.rateMax<settings.rateMin){settings.rateMax=settings.rateMin;rateMax->slider.setValue(v,juce::dontSendNotification);}},true);
        rateMax=slider("Rate max","Fastest new movement",.01,10,.001," Hz",settings.rateMax,[this](double v){settings.rateMax=float(v);if(settings.rateMin>settings.rateMax){settings.rateMin=settings.rateMax;rateMin->slider.setValue(v,juce::dontSendNotification);}},true);
        depthMin=slider("Depth min","Smallest movement depth, as a share of the target's range",1,100,1,"%",settings.depthMin,[this](double v){settings.depthMin=int(v);if(settings.depthMax<settings.depthMin){settings.depthMax=settings.depthMin;depthMax->slider.setValue(v,juce::dontSendNotification);}});
        depthMax=slider("Depth max","Largest movement depth, as a share of the target's range",1,100,1,"%",settings.depthMax,[this](double v){settings.depthMax=int(v);if(settings.depthMin>settings.depthMax){settings.depthMin=settings.depthMax;depthMin->slider.setValue(v,juce::dontSendNotification);}});

        auto bind=[&](juce::TextButton& b,Roll mode){
            b.onClick=[this,run,mode]{feedback.setText(run(mode,ids.at(size_t(modules.getSelectedId()-1))),juce::dontSendNotification);};
        };
        bind(one,Roll::module);bind(all,Roll::patch);bind(subset,Roll::subset);bind(route,Roll::modulation);
        bind(wire,Roll::cable);bind(chain,Roll::chain);bind(reroll,Roll::reroll);
        one.setTooltip("Roll the chosen module's controls");all.setTooltip("Roll every module whose family Chance lets it join");
        subset.setTooltip("Roll a weighted selection of Modules min to max");chain.setTooltip("Insert Modules min to max processors into a sounding path");
        wire.setTooltip("Patch a free audio input from an upstream output");route.setTooltip("Add Routes min to max movements");
        reroll.setTooltip("Redraw the rate, shape and depth of movements earlier rolls added, inside the current ranges");
        lockButton.setTooltip("Choose which controls of the chosen module Randomise never changes");
        lockButton.onClick=[this,locks]{if(locks)locks(ids.at(size_t(modules.getSelectedId()-1)),&lockButton);};
        restore.setEnabled(canUndo);
        restore.onClick=[this,undo]{feedback.setText(undo(),juce::dontSendNotification);};
        feedback.setFont(juce::Font(juce::FontOptions(14.f)));feedback.setJustificationType(juce::Justification::topLeft);
        // Explicit colours: the panel paints its own background, so it reads the same in the callout and in captures.
        const auto text=juce::Colour(0xffe8e5d8);
        for(auto* l:{&feedback,&chanceTitle,&warpTitle})l->setColour(juce::Label::textColourId,text);
        for(auto& r:rows)r->label.setColour(juce::Label::textColourId,text);
        for(auto& c:counters)c->label.setColour(juce::Label::textColourId,text);
        for(auto& f:families)f.name.setColour(juce::Label::textColourId,text);
        perFamily.setColour(juce::ToggleButton::textColourId,text);perFamily.setColour(juce::ToggleButton::tickColourId,text);
        for(auto& r:rows)textBox(r->slider);for(auto& b:bareSliders)textBox(*b);
        refreshEnabled();
        setSize(620,646);
    }
    void showModules(const optisynth::RackDocument& doc,const std::string& selected){
        auto choice=modules.getSelectedId()?ids.at(size_t(modules.getSelectedId()-1)):selected;
        modules.clear(juce::dontSendNotification);ids.clear();
        for(const auto& n:doc.graph.nodes){
            modules.addItem(juce::String(n.id)+" / "+optisynth::panel(n.type).name+(doc.rollLocks.count(n.id)?"  (locked)":""),modules.getNumItems()+1);
            ids.push_back(n.id);
            if(n.id==choice)modules.setSelectedId(modules.getNumItems(),juce::dontSendNotification);
        }
        if(!modules.getSelectedId())modules.setSelectedId(1,juce::dontSendNotification);
    }
    void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff1f2427));}
    void setUndoEnabled(bool enabled){restore.setEnabled(enabled);}
    const optisynth::RollSettings& current() const {return settings;}
    juce::Slider* find(const juce::String& name){for(auto& r:rows)if(r->label.getText()==name)return &r->slider;return nullptr;}
    juce::Slider* familySlider(int family,bool warp){return warp?families[size_t(family)].warp:families[size_t(family)].chance;}
    std::vector<juce::Slider*> sliders(){std::vector<juce::Slider*> out;for(auto& r:rows)out.push_back(&r->slider);return out;}
    void resized() override {
        const int w=getWidth()-16;
        modules.setBounds(8,6,236,28);one.setBounds(250,6,120,28);lockButton.setBounds(376,6,110,28);restore.setBounds(492,6,120,28);
        const int b=(w-18)/4;
        all.setBounds(8,40,b,28);subset.setBounds(14+b,40,b,28);chain.setBounds(20+2*b,40,b,28);wire.setBounds(26+3*b,40,b,28);
        int y=76;
        depthTitle.setBounds(8,y,w,16);y+=18;
        place(amount,8,y,w/2-4);perFamily.setBounds(w/2+12,y,w/2-4,24);y+=28;
        place(model,8,y,w/2-4);y+=32;
        countTitle.setBounds(8,y,w,16);y+=18;
        placeCounter(controlsMin,8,y);placeCounter(modulesMin,8+w/2,y);y+=34;
        familyTitle.setBounds(8,y,120,16);chanceTitle.setBounds(120,y,(w-112)/2,16);warpTitle.setBounds(120+(w-112)/2,y,(w-112)/2,16);y+=18;
        for(auto& f:families){f.name.setBounds(8,y,108,22);f.chance->setBounds(120,y,(w-112)/2-6,22);f.warp->setBounds(120+(w-112)/2,y,(w-112)/2-6,22);y+=24;}
        y+=6;movementTitle.setBounds(8,y,w,16);y+=18;
        placeCounter(routesMin,8,y);place(share,8+w/2,y,w/2-4);y+=30;
        place(rateMin,8,y,w/2-4);place(rateMax,12+w/2,y,w/2-4);y+=28;
        place(depthMin,8,y,w/2-4);place(depthMax,12+w/2,y,w/2-4);y+=30;
        route.setBounds(8,y,w/2-4,28);reroll.setBounds(12+w/2,y,w/2-4,28);y+=34;
        feedback.setBounds(8,y,w,getHeight()-y-6);
    }
private:
    struct Row { juce::Label label; juce::Slider slider; };
    struct Counter { juce::Label label; juce::ComboBox low,high; };
    struct FamilyRow { juce::Label name; juce::Slider *chance=nullptr,*warp=nullptr; };
    optisynth::RollSettings settings;
    std::function<void(const optisynth::RollSettings&)> store;
    std::vector<std::unique_ptr<Row>> rows;
    std::vector<std::unique_ptr<juce::Slider>> bareSliders;
    std::vector<std::unique_ptr<Counter>> counters;
    std::array<FamilyRow,optisynth::kRollFamilies> families;
    Row *amount=nullptr,*model=nullptr,*share=nullptr;
    Row *rateMin=nullptr,*rateMax=nullptr,*depthMin=nullptr,*depthMax=nullptr;
    Counter *controlsMin=nullptr,*modulesMin=nullptr,*routesMin=nullptr;
    juce::ComboBox modules;
    juce::TextButton one{"Vary module"},lockButton{"Locks..."},restore{"Undo last roll"},all{"Vary whole patch"},subset{"Vary selection"},
        chain{"Insert chain"},wire{"Add audio cable"},route{"Add modulation routes"},reroll{"Reroll movements"};
    juce::ToggleButton perFamily;
    juce::Label feedback,depthTitle,countTitle,familyTitle,movementTitle,chanceTitle,warpTitle;
    std::vector<std::string> ids;

    void changed(){try{settings.validate();if(store)store(settings);}catch(...){}}
    void style(juce::Slider& s,const juce::String& tip,double lo,double hi,double step,const juce::String& suffix,double value,bool log){
        s.setSliderStyle(juce::Slider::LinearHorizontal);s.setTextBoxStyle(juce::Slider::TextBoxRight,false,64,20);
        s.setScrollWheelEnabled(false);s.setRange(lo,hi,step);if(log)s.setSkewFactorFromMidPoint(std::sqrt(lo*hi));
        s.setTextValueSuffix(suffix);s.setNumDecimalPlacesToDisplay(step<1?2:0);s.setValue(value,juce::dontSendNotification);s.setTooltip(tip);
    }
    Row* slider(const juce::String& name,const juce::String& tip,double lo,double hi,double step,const juce::String& suffix,double value,
                std::function<void(double)> set,bool log=false){
        auto row=std::make_unique<Row>();row->label.setText(name,juce::dontSendNotification);row->label.setTooltip(tip);
        style(row->slider,tip,lo,hi,step,suffix,value,log);
        row->slider.onValueChange=[this,set,s=&row->slider]{set(s->getValue());changed();};
        addAndMakeVisible(row->label);addAndMakeVisible(row->slider);rows.push_back(std::move(row));return rows.back().get();
    }
    juce::Slider* bare(const juce::String& tip,double lo,double hi,double step,const juce::String& suffix,double value,std::function<void(double)> set){
        auto s=std::make_unique<juce::Slider>();style(*s,tip,lo,hi,step,suffix,value,false);
        s->onValueChange=[this,set,p=s.get()]{set(p->getValue());changed();};
        addAndMakeVisible(*s);bareSliders.push_back(std::move(s));return bareSliders.back().get();
    }
    Counter* counter(const juce::String& name,const juce::String& tip,int lo,int hi,int a,int b,std::function<void(int,int)> set){
        auto c=std::make_unique<Counter>();c->label.setText(name,juce::dontSendNotification);c->label.setTooltip(tip);
        for(int i=lo;i<=hi;++i){c->low.addItem("Min "+juce::String(i),i);c->high.addItem("Max "+juce::String(i),i);}
        c->low.setSelectedId(a,juce::dontSendNotification);c->high.setSelectedId(b,juce::dontSendNotification);
        c->low.setTooltip(tip);c->high.setTooltip(tip);
        auto* p=c.get();
        c->low.onChange=[this,p,set]{if(p->low.getSelectedId()>p->high.getSelectedId())p->high.setSelectedId(p->low.getSelectedId(),juce::dontSendNotification);set(p->low.getSelectedId(),p->high.getSelectedId());changed();};
        c->high.onChange=[this,p,set]{if(p->high.getSelectedId()<p->low.getSelectedId())p->low.setSelectedId(p->high.getSelectedId(),juce::dontSendNotification);set(p->low.getSelectedId(),p->high.getSelectedId());changed();};
        for(auto* x:std::initializer_list<juce::Component*>{&c->label,&c->low,&c->high})addAndMakeVisible(x);
        counters.push_back(std::move(c));return counters.back().get();
    }
    static void textBox(juce::Slider& s){
        s.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffe8e5d8));s.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colour(0xff151819));
        s.setColour(juce::Slider::textBoxOutlineColourId,juce::Colour(0xff3a4044));s.setColour(juce::Slider::trackColourId,juce::Colour(0xff86b9c7));
    }
    void place(Row* r,int x,int y,int width){r->label.setBounds(x,y,96,24);r->slider.setBounds(x+98,y,width-98,24);}
    void placeCounter(Counter* c,int x,int y){c->label.setBounds(x,y,80,26);c->low.setBounds(x+82,y,100,26);c->high.setBounds(x+188,y,100,26);}
    void refreshEnabled(){
        amount->slider.setEnabled(!settings.perFamily);
        for(auto& f:families)f.warp->setEnabled(settings.perFamily);
    }
};
