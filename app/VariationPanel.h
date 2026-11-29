#pragma once
#include "PatchVariation.h"
#include "Theme.h"

// Requests 172, 179 and 180: the Randomise panel with Optimystery-style range controls.
// See docs/architecture/ROLL_RANGES.md. Every slider ignores the scroll wheel (request 55).
class VariationPanel final : public juce::Component {
public:
    using Action=std::function<juce::String(optisynth::Roll,const std::string&)>;
    VariationPanel(const optisynth::RackDocument& doc,const std::string& selected,optisynth::RollSettings initial,Action run,
                   std::function<juce::String()> undo,bool canUndo,std::function<void(const optisynth::RollSettings&)> save,
                   std::function<void(const std::string&,juce::Component*)> locks,
                   std::function<void(const std::string&)> toggleModule):settings(initial),store(std::move(save)){
        using optisynth::Roll;
        for(auto* c:std::initializer_list<juce::Component*>{&modules,&one,&includeModule,&lockButton,&restore,&all,&subset,&chain,&wire,&route,&reroll,
                &perFamily,&feedback,&depthTitle,&countTitle,&familyTitle,&movementTitle,&chanceTitle})addAndMakeVisible(c);
        includeModule.setButtonText("Include module");
        includeModule.setTooltip("Include this module in variations of the current rack. This choice saves with the patch.");
        includeModule.onClick=[this,toggleModule]{
            const auto i=modules.getSelectedId()-1;
            if(i>=0 && toggleModule)toggleModule(ids.at(size_t(i)));
        };
        modules.onChange=[this]{refreshModule();};
        showModules(doc,selected);
        for(auto* c:{&generate,&overview,&advanced})addAndMakeVisible(c);
        generate.setTooltip("Build and audition a new rack within the module count, using the included families. Undo restores your current patch.");
        generate.setColour(juce::TextButton::buttonColourId,optiui::theme::primary);
        generate.setColour(juce::TextButton::textColourOffId,juce::Colour(0xff151819));
        for(auto* tab:{&overview,&advanced}){
            tab->setClickingTogglesState(true);tab->setRadioGroupId(190);
            tab->setColour(juce::TextButton::buttonOnColourId,optiui::theme::accent);
            tab->setColour(juce::TextButton::textColourOnId,juce::Colours::black);
            tab->onClick=[this]{resized();repaint();};
        }
        overview.setToggleState(true,juce::dontSendNotification);
        for(auto* l:{&depthTitle,&countTitle,&familyTitle,&movementTitle}){l->setFont(juce::Font(juce::FontOptions(12.f)).boldened());l->setColour(juce::Label::textColourId,juce::Colours::white.withAlpha(.8f));}
        depthTitle.setText("CURRENT RACK",juce::dontSendNotification);countTitle.setText("ROLL SIZE",juce::dontSendNotification);
        familyTitle.setText("INCLUDE IN ROLL",juce::dontSendNotification);movementTitle.setText("MOVEMENT",juce::dontSendNotification);
        chanceTitle.setText("Chance",juce::dontSendNotification);
        chanceTitle.setJustificationType(juce::Justification::centred);

        amount=slider("Amount","Each rolled control lands anywhere within this share of its range around the saved value. 0 changes nothing; 100 can reach the whole range.",0,100,1,"%",settings.amount,[this](double v){settings.amount=int(v);});
        model=slider("Model change","Chance that a rolled module also switches its model, mode, shape or quality.",0,100,1,"%",settings.modelChance,[this](double v){settings.modelChance=int(v);});
        perFamily.setButtonText("Per-family warp");perFamily.setToggleState(settings.perFamily,juce::dontSendNotification);
        perFamily.setTooltip("On: each family uses its own Warp instead of Amount");
        perFamily.onClick=[this]{settings.perFamily=perFamily.getToggleState();refreshEnabled();changed();};
        controlsMin=counter("Controls","Controls changed per rolled module (panel controls first)",1,16,settings.controlsMin,settings.controlsMax,
                            [this](int a,int b){settings.controlsMin=a;settings.controlsMax=b;});
        modulesMin=counter("Modules","Total modules in a generated patch, modules in a selection, or processors in an inserted chain",1,8,settings.modulesMin,settings.modulesMax,
                           [this](int a,int b){settings.modulesMin=a;settings.modulesMax=b;});
        routesMin=counter("Routes","Modulation routes added by one routing roll",1,16,settings.routesMin,settings.routesMax,
                          [this](int a,int b){settings.routesMin=a;settings.routesMax=b;});
        for(int f=0;f<optisynth::kRollFamilies;++f){
            auto& row=families[size_t(f)];
            auto& chip=row.include;
            chip.setButtonText(optisynth::rollFamilyName(f));chip.setClickingTogglesState(true);
            chip.setToggleState(settings.families[size_t(f)].included && settings.families[size_t(f)].chance>0,juce::dontSendNotification);
            const auto colour=optiui::familyColour(f);
            chip.setColour(juce::TextButton::buttonOnColourId,colour);
            chip.setColour(juce::TextButton::textColourOnId,juce::Colour(0xff101417));
            chip.setColour(juce::TextButton::buttonColourId,optiui::theme::raised);
            chip.setTooltip("Include or exclude "+juce::String(optisynth::rollFamilyName(f))+" in the roll");
            chip.onClick=[this,f]{
                auto& family=settings.families[size_t(f)];family.included=families[size_t(f)].include.getToggleState();
                if(family.included && !family.chance){family.chance=100;families[size_t(f)].chance->setValue(100,juce::dontSendNotification);}
                refreshEnabled();changed();
            };
            addAndMakeVisible(chip);
            row.chance=bare(f==optisynth::kSequencers?"Chance a sequencer joins a patch roll (Keep mode: its pitch set and rhythm stay)":
                            "Chance a module of this family joins a patch or selection roll; also its weight in chains. 0 excludes it.",
                            0,100,1,"%",settings.families[size_t(f)].chance,[this,f](double v){settings.families[size_t(f)].chance=int(v);families[size_t(f)].include.setToggleState(v>0,juce::dontSendNotification);settings.families[size_t(f)].included=v>0;refreshEnabled();});
            row.warp=bare("Depth for this family when Per-family warp is on",0,100,1,"%",settings.families[size_t(f)].warp,
                          [this,f](double v){settings.families[size_t(f)].warp=int(v);});
        }
        share=slider("Sound share","Share of new routes on sound modules; the rest go to effects. The other side fills in when one has no targets.",0,100,1,"%",settings.soundShare,[this](double v){settings.soundShare=int(v);});
        rateMin=slider("Rate min","Slowest new movement",.01,10,.001," Hz",settings.rateMin,[this](double v){settings.rateMin=float(v);if(settings.rateMax<settings.rateMin){settings.rateMax=settings.rateMin;rateMax->slider.setValue(v,juce::dontSendNotification);}},true);
        rateMax=slider("Rate max","Fastest new movement",.01,10,.001," Hz",settings.rateMax,[this](double v){settings.rateMax=float(v);if(settings.rateMin>settings.rateMax){settings.rateMin=settings.rateMax;rateMin->slider.setValue(v,juce::dontSendNotification);}},true);
        depthMin=slider("Depth min","Smallest movement depth, as a share of the target's range",1,100,1,"%",settings.depthMin,[this](double v){settings.depthMin=int(v);if(settings.depthMax<settings.depthMin){settings.depthMax=settings.depthMin;depthMax->slider.setValue(v,juce::dontSendNotification);}});
        depthMax=slider("Depth max","Largest movement depth, as a share of the target's range",1,100,1,"%",settings.depthMax,[this](double v){settings.depthMax=int(v);if(settings.depthMin>settings.depthMax){settings.depthMin=settings.depthMax;depthMin->slider.setValue(v,juce::dontSendNotification);}});

        auto bind=[&](juce::TextButton& b,Roll mode){
            b.onClick=[this,run,mode]{feedback.setText(run(mode,modules.getSelectedId()?ids.at(size_t(modules.getSelectedId()-1)):std::string{}),juce::dontSendNotification);};
        };
        bind(generate,Roll::newPatch);bind(one,Roll::module);bind(all,Roll::patch);bind(subset,Roll::subset);bind(route,Roll::modulation);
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
        for(auto* l:{&feedback,&chanceTitle})l->setColour(juce::Label::textColourId,text);
        for(auto& r:rows)r->label.setColour(juce::Label::textColourId,text);
        for(auto& c:counters)c->label.setColour(juce::Label::textColourId,text);
        perFamily.setColour(juce::ToggleButton::textColourId,text);perFamily.setColour(juce::ToggleButton::tickColourId,text);
        for(auto& r:rows)textBox(r->slider);for(auto& b:bareSliders)textBox(*b);
        refreshEnabled();
        setSize(640,518);
    }
    void showModules(const optisynth::RackDocument& doc,const std::string& selected){
        auto choice=modules.getSelectedId()?ids.at(size_t(modules.getSelectedId()-1)):selected;
        modules.clear(juce::dontSendNotification);ids.clear();lockedModules=doc.rollLocks;
        for(const auto& n:doc.graph.nodes){
            modules.addItem(juce::String(n.id)+" / "+optisynth::panel(n.type).name+(doc.rollLocks.count(n.id)?"  (locked)":""),modules.getNumItems()+1);
            ids.push_back(n.id);
            if(n.id==choice)modules.setSelectedId(modules.getNumItems(),juce::dontSendNotification);
        }
        if(!modules.getSelectedId())modules.setSelectedId(1,juce::dontSendNotification);
        refreshModule();
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(optiui::theme::surface);
        g.setColour(optiui::theme::raised);
        g.fillRoundedRectangle(6,102,float(getWidth()-12),advanced.getToggleState()?211.f:106.f,5);
        g.fillRoundedRectangle(6,advanced.getToggleState()?319.f:318.f,float(getWidth()-12),advanced.getToggleState()?130.f:116.f,5);
        g.setColour(optiui::theme::line);g.drawHorizontalLine(448,16.f,float(getWidth()-16));
    }
    void setUndoEnabled(bool enabled){restore.setEnabled(enabled);}
    const optisynth::RollSettings& current() const {return settings;}
    juce::Slider* find(const juce::String& name){for(auto& r:rows)if(r->label.getText()==name)return &r->slider;return nullptr;}
    juce::Slider* familySlider(int family,bool warp){return warp?families[size_t(family)].warp:families[size_t(family)].chance;}
    std::vector<juce::Slider*> sliders(){std::vector<juce::Slider*> out;for(auto& r:rows)out.push_back(&r->slider);return out;}
    void resized() override {
        const int x=16,w=getWidth()-2*x,half=(w-12)/2;
        const bool details=advanced.getToggleState();
        // Keep the main actions and their result in place when switching pages.
        for(auto* child:getChildren())child->setVisible(false);
        auto box=[](juce::Component& c,int left,int top,int width,int height){
            c.setVisible(true);c.setBounds(left,top,width,height);
        };
        box(generate,x,12,190,38);box(all,x+198,12,158,38);box(restore,x+w-134,12,134,38);
        box(overview,x,62,126,27);box(advanced,x+130,62,155,27);
        if(!details){
            box(familyTitle,x,108,w,18);
            for(int i=0;i<optisynth::kRollFamilies;++i){
                const int width=(w-18)/4;
                box(families[size_t(i)].include,x+(i%4)*(width+6),132+(i/4)*34,width,29);
            }
            box(countTitle,x,217,w,18);
            placeCounter(modulesMin,x,241);placeCounter(controlsMin,x+half+12,241);
            place(amount,x,277,half);place(model,x+half+12,277,half);
            box(depthTitle,x,327,w,18);
            box(modules,x,351,158,28);box(includeModule,x+163,351,119,28);box(one,x+285,351,100,28);
            box(lockButton,x+391,351,82,28);box(subset,x+479,351,w-479,28);
            box(chain,x,393,124,28);box(wire,x+130,393,126,28);
            box(route,x+262,393,170,28);box(reroll,x+438,393,w-438,28);
        }else{
            box(familyTitle,x,105,126,18);box(chanceTitle,x+134,105,180,18);
            box(perFamily,x+345,99,200,27);
            for(int f=0;f<optisynth::kRollFamilies;++f){
                auto& row=families[size_t(f)];const int y=132+f*25;
                box(row.include,x,y,124,23);box(*row.chance,x+134,y,214,22);box(*row.warp,x+361,y,w-361,22);
            }
            box(movementTitle,x,326,w,18);
            placeCounter(routesMin,x,350);place(share,x+half+12,350,half);
            place(rateMin,x,384,half);place(rateMax,x+half+12,384,half);
            place(depthMin,x,414,half);place(depthMax,x+half+12,414,half);
        }
        box(feedback,x,455,w,54);
    }
private:
    struct Row { juce::Label label; juce::Slider slider; };
    struct Counter { juce::Label label; juce::ComboBox low,high; };
    struct FamilyRow { juce::TextButton include; juce::Slider *chance=nullptr,*warp=nullptr; };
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
    juce::TextButton generate{"Generate new patch"},overview{"Patch & routing"},advanced{"Family & LFO ranges"};
    juce::TextButton one{"Vary module"},lockButton{"Locks..."},restore{"Undo last roll"},all{"Vary whole patch"},subset{"Vary selection"},
        chain{"Insert chain"},wire{"Add audio cable"},route{"Add modulation routes"},reroll{"Reroll movements"};
    juce::ToggleButton perFamily,includeModule;
    std::set<std::string> lockedModules;
    juce::Label feedback,depthTitle,countTitle,familyTitle,movementTitle,chanceTitle;
    std::vector<std::string> ids;

    void refreshModule(){
        const auto i=modules.getSelectedId()-1;
        const bool hasSelection=i>=0 && size_t(i)<ids.size();
        const bool included=hasSelection && !lockedModules.count(ids[size_t(i)]);
        includeModule.setEnabled(hasSelection);includeModule.setToggleState(included,juce::dontSendNotification);
        one.setEnabled(included);lockButton.setEnabled(hasSelection);
    }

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
    void place(Row* r,int x,int y,int width){r->label.setVisible(true);r->slider.setVisible(true);r->label.setBounds(x,y,96,24);r->slider.setBounds(x+98,y,width-98,24);}
    void placeCounter(Counter* c,int x,int y){c->label.setVisible(true);c->low.setVisible(true);c->high.setVisible(true);c->label.setBounds(x,y,80,26);c->low.setBounds(x+82,y,100,26);c->high.setBounds(x+188,y,100,26);}
    void refreshEnabled(){
        amount->slider.setEnabled(!settings.perFamily);
        for(auto& f:families){f.warp->setEnabled(settings.perFamily&&f.include.getToggleState());f.chance->setEnabled(f.include.getToggleState());}
    }
};
