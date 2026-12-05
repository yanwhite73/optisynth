#pragma once
#include "PatchVariation.h"
#include "Theme.h"
#include "Icons.h"
#include "RollChanges.h"

// Requests 172, 179 and 180: the Randomise panel with Optimystery-style range controls.
// See docs/architecture/ROLL_RANGES.md. Every slider ignores the scroll wheel (request 55).
class VariationPanel final : public juce::Component {
public:
    using Action=std::function<juce::String(optisynth::Roll,const std::string&)>;
    struct ModuleRow final : juce::Component {
        std::string id;
        juce::Label moduleName;
        optiui::ModuleDiceButton die;juce::TextButton wire{"Route"},lock,bypass,controls{"Protect controls..."};
        ModuleRow(const std::string& node):id(node){
            addAndMakeVisible(moduleName);addAndMakeVisible(die);addAndMakeVisible(wire);addAndMakeVisible(lock);addAndMakeVisible(bypass);addAndMakeVisible(controls);
            optiui::HeaderLook::set(die,optiui::Icon::dice);
            die.setButtonText("Roll");die.setTitle("Roll "+juce::String(id));die.setTooltip("Roll only "+juce::String(id)+". Right-click or Control-click for dice settings.");
        }
        void resized() override {
            auto row=getLocalBounds().reduced(1,2);
            controls.setBounds(row.removeFromRight(121));row.removeFromRight(8);
            bypass.setBounds(row.removeFromRight(89));row.removeFromRight(5);
            lock.setBounds(row.removeFromRight(89));row.removeFromRight(8);
            wire.setBounds(row.removeFromRight(55));row.removeFromRight(4);
            die.setBounds(row.removeFromRight(72));row.removeFromRight(8);
            moduleName.setBounds(row);
        }
    };
    ModuleRow* moduleRow(const std::string& id) const {
        for(const auto& row:moduleRows)if(row->id==id)return row.get();
        return nullptr;
    }
    VariationPanel(const optisynth::RackDocument& doc,const std::string& selected,optisynth::RollSettings initial,Action run,
                   std::function<juce::String()> undo,bool canUndo,std::function<void(const optisynth::RollSettings&)> save,
                   std::function<void(const std::string&,juce::Component*)> locks, std::function<void(const std::string&,juce::Component*)> diceSettings,
                   std::function<void(const std::string&)> toggleModule,std::function<void(const std::string&)> bypassModule):settings(initial),store(std::move(save)),runAction(run),showControls(std::move(locks)),editDice(std::move(diceSettings)),toggleLock(std::move(toggleModule)),toggleBypass(std::move(bypassModule)){
        using optisynth::Roll;
        // Request 214: Vary patch can also reroll the routing.
        evenDevices.setButtonText("Even device odds");
        evenDevices.setToggleState(settings.evenDevices,juce::dontSendNotification);
        evenDevices.setTooltip("Give eligible voices, chain processors and existing non-LFO devices equal odds within their role. Family exclusions, optional slots and LFO settings still apply.");
        evenDevices.setColour(juce::ToggleButton::textColourId,optiui::theme::text);
        evenDevices.setColour(juce::ToggleButton::tickColourId,optiui::theme::primary);
        evenDevices.onClick=[this]{settings.evenDevices=evenDevices.getToggleState();changed();};
        addAndMakeVisible(evenDevices);
        favourites.setButtonText("Prefer ranges from favourites");
        favourites.setToggleState(settings.preferFavourites,juce::dontSendNotification);
        favourites.setColour(juce::ToggleButton::textColourId,optiui::theme::text);
        favourites.setColour(juce::ToggleButton::tickColourId,optiui::theme::primary);
        favourites.setTooltip("Bias knob values toward the ranges used by your starred patches and multis. Amount still limits each move.");
        favourites.onClick=[this]{settings.preferFavourites=favourites.getToggleState();changed();};
        addAndMakeVisible(favourites);
        varyRoutes.setButtonText("Vary patch rerolls routes too");varyRoutes.setToggleState(settings.varyRoutes,juce::dontSendNotification);
        varyRoutes.setTooltip("When on, Vary patch also gives the routes made by rolls new targets, or adds routes from the LFO range if there are none. A participating sequencer can also patch its outputs.");
        varyRoutes.setColour(juce::ToggleButton::textColourId,optiui::theme::text);varyRoutes.setColour(juce::ToggleButton::tickColourId,optiui::theme::accent);
        varyRoutes.onClick=[this]{settings.varyRoutes=varyRoutes.getToggleState();changed();};
        for(auto* c:std::initializer_list<juce::Component*>{&moduleList,&restore,&all,&chain,&wire,&route,&rerollRoutes,&reroll,&varyRoutes,
                &perFamily,&feedback,&depthTitle,&countTitle,&familyTitle,&movementTitle,&chanceTitle,&wiringTitle,&chainHint,&wireHint,
                &cv,&repair,&cvHint,&repairHint})addAndMakeVisible(c);
        moduleList.setScrollBarsShown(true,false);
        moduleList.setViewedComponent(&moduleContent,false);
        showModules(doc,selected);
        for(auto* c:{&generate,&overview,&advanced,&toolsTab})addAndMakeVisible(c);
        changesView.setViewedComponent(&changes,false);changesView.setScrollBarsShown(true,false);addAndMakeVisible(changesView);changes.clear();
        generate.setTooltip("Build and audition a new rack within the module count, using the included families. Undo restores your current patch.");
        generate.setColour(juce::TextButton::buttonColourId,optiui::theme::primary);
        generate.setColour(juce::TextButton::textColourOffId,juce::Colour(0xff151819));
        for(auto* tab:{&overview,&advanced,&toolsTab}){
            tab->setClickingTogglesState(true);tab->setRadioGroupId(190);
            tab->setColour(juce::TextButton::buttonOnColourId,optiui::theme::accent);
            tab->setColour(juce::TextButton::textColourOnId,juce::Colours::black);
            tab->onClick=[this]{resized();repaint();};
        }
        overview.setToggleState(true,juce::dontSendNotification);
        for(auto* l:{&depthTitle,&countTitle,&familyTitle,&movementTitle,&wiringTitle}){l->setFont(juce::Font(juce::FontOptions(12.f)).boldened());l->setColour(juce::Label::textColourId,juce::Colours::white.withAlpha(.8f));}
        depthTitle.setText("MODULES IN THIS PATCH",juce::dontSendNotification);countTitle.setText("VARIATION RANGE",juce::dontSendNotification);
        familyTitle.setText("INCLUDE IN ROLL",juce::dontSendNotification);movementTitle.setText("LFO MOVEMENT",juce::dontSendNotification);
        wiringTitle.setText("CHANGE AUDIO WIRING",juce::dontSendNotification);
        chainHint.setText("Add processors in series along a sounding path.",juce::dontSendNotification);
        wireHint.setText("Connect an output to a compatible unused input.",juce::dontSendNotification);
        cvHint.setText("Patch a compatible CV, pitch or gate output into a free socket. Linked depth controls are set with the cable.",juce::dontSendNotification);
        repairHint.setText("Move movements that sit on an amount knob with no cable onto the knob itself, so they are heard.",juce::dontSendNotification);
        chanceTitle.setText("Chance",juce::dontSendNotification);
        chanceTitle.setJustificationType(juce::Justification::centred);

        amount=slider("Amount","Each rolled control lands anywhere within this share of its range around the saved value. 0 changes nothing; 100 can reach the whole range.",0,100,1,"%",settings.amount,[this](double v){settings.amount=int(v);});
        model=slider("Model change","Chance that a rolled module also switches its model, mode, shape or quality.",0,100,1,"%",settings.modelChance,[this](double v){settings.modelChance=int(v);});
        perFamily.setButtonText("Per-family warp");perFamily.setToggleState(settings.perFamily,juce::dontSendNotification);
        perFamily.setTooltip("On: each family uses its own Warp instead of Amount");
        perFamily.onClick=[this]{settings.perFamily=perFamily.getToggleState();refreshEnabled();changed();};
        // Request 205: Controls is a share of each module's rollable controls; Modules has All; LFOs is its own range.
        settings.share=true;
        {std::vector<int> v;for(int i=5;i<=100;i+=5)v.push_back(i);
         controlsMin=counter("Controls","Share of each rolled module's controls that change (at least one). Panel controls come first.",v,
                             [](int i){return juce::String(i)+"%";},std::clamp(settings.shareMin/5*5,5,100),std::clamp(settings.shareMax/5*5,5,100),
                             [this](int a,int b){settings.share=true;settings.shareMin=a;settings.shareMax=b;});}
        {std::vector<int> v;for(int i=1;i<=optisynth::RollSettings::kAllModules;++i)v.push_back(i);
         modulesMin=counter("Modules","Modules Vary patch changes (All: every included module), processors an inserted chain adds, and the size of a generated patch. LFOs are counted separately.",v,
                            [](int i){return i==optisynth::RollSettings::kAllModules?juce::String("All"):juce::String(i);},settings.modulesMin,settings.modulesMax,
                            [this](int a,int b){settings.modulesMin=std::min(a,8);settings.modulesMax=b;});}
        {std::vector<int> v;for(int i=0;i<=16;++i)v.push_back(i);
         routesMin=counter("LFOs","LFO movements in a generated patch, and routes added by Add routes (at least one)",v,
                           [](int i){return juce::String(i);},settings.routesMin,std::max(1,settings.routesMax),
                           [this](int a,int b){settings.routesMin=a;settings.routesMax=std::max(1,b);});}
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
        share=slider("Sound / FX","How new LFO routes split between sound modules (sources, resonators, filters, envelopes) and effects. 60 / 40 sends 60% to sound modules. If one side has nothing to move, the other takes all.",0,100,1,"",settings.soundShare,[this](double v){settings.soundShare=int(v);});
        share->slider.textFromValueFunction=[](double v){return juce::String(int(v))+" / "+juce::String(100-int(v));};share->slider.updateText();
        rateMin=slider("Rate min","Slowest LFO rate Randomise can set or assign",.01,10,.001," Hz",settings.rateMin,[this](double v){settings.rateMin=float(v);if(settings.rateMax<settings.rateMin){settings.rateMax=settings.rateMin;rateMax->slider.setValue(v,juce::dontSendNotification);}},true);
        rateMax=slider("Rate max","Fastest LFO rate Randomise can set or assign",.01,10,.001," Hz",settings.rateMax,[this](double v){settings.rateMax=float(v);if(settings.rateMin>settings.rateMax){settings.rateMin=settings.rateMax;rateMin->slider.setValue(v,juce::dontSendNotification);}},true);
        depthMin=slider("Amount min","Smallest movement depth, as a share of the target's range",1,100,1,"%",settings.depthMin,[this](double v){settings.depthMin=int(v);if(settings.depthMax<settings.depthMin){settings.depthMax=settings.depthMin;depthMax->slider.setValue(v,juce::dontSendNotification);}});
        depthMax=slider("Amount max","Largest movement depth, as a share of the target's range",1,100,1,"%",settings.depthMax,[this](double v){settings.depthMax=int(v);if(settings.depthMin>settings.depthMax){settings.depthMin=settings.depthMax;depthMin->slider.setValue(v,juce::dontSendNotification);}});

        auto bind=[&](juce::TextButton& b,Roll mode){
            b.onClick=[this,run,mode]{feedback.setText(run(mode,{}),juce::dontSendNotification);};
        };
        bind(generate,Roll::newPatch);bind(all,Roll::patch);bind(route,Roll::modulation);
        bind(wire,Roll::cable);bind(chain,Roll::chain);bind(reroll,Roll::reroll);bind(rerollRoutes,Roll::rerollRoutes);bind(cv,Roll::cv);bind(repair,Roll::repair);
        cv.setTooltip("Patch a random CV cable into a free control socket and set its amount");
        repair.setTooltip("Retarget silent movements from idle amount knobs to the knobs themselves");
        all.setTooltip("Roll Modules min to max of the included modules, chosen by family Chance (All: every included module)");
        chain.setTooltip("Insert Modules min to max processors into a sounding path");
        wire.setTooltip("Patch a free audio input from an upstream output");route.setTooltip("Add Routes min to max movements");
        restore.setEnabled(canUndo);
        restore.onClick=[this,undo]{feedback.setText(undo(),juce::dontSendNotification);};
        feedback.setFont(juce::Font(juce::FontOptions(14.f)));feedback.setJustificationType(juce::Justification::topLeft);
        // Explicit colours: the panel paints its own background, so it reads the same in the callout and in captures.
        const auto text=juce::Colour(0xffe8e5d8);
        for(auto* l:{&feedback,&chanceTitle,&chainHint,&wireHint,&cvHint,&repairHint})l->setColour(juce::Label::textColourId,text);
        for(auto* l:{&cvHint,&repairHint})l->setMinimumHorizontalScale(.8f);
        for(auto& r:rows)r->label.setColour(juce::Label::textColourId,text);
        for(auto& c:counters)c->label.setColour(juce::Label::textColourId,text);
        perFamily.setColour(juce::ToggleButton::textColourId,text);perFamily.setColour(juce::ToggleButton::tickColourId,text);
        for(auto& r:rows)textBox(r->slider);for(auto& b:bareSliders)textBox(*b);
        refreshEnabled();
        setSize(640,820);   // the CV cable rows (request 203) and the last-roll change list (request 205)
    }
    void showModules(const optisynth::RackDocument& doc,const std::string& selected){
        const bool same=doc.graph.nodes.size()==moduleRows.size() &&
            std::equal(moduleRows.begin(),moduleRows.end(),doc.graph.nodes.begin(),[](const auto& row,const auto& n){return row->id==n.id;});
        if(!same)moduleRows.clear();
        if(!same){
            for(const auto& n:doc.graph.nodes){
                auto row=std::make_unique<ModuleRow>(n.id);
                row->die.editSettings=[this,id=n.id,anchor=&row->die]{editDice(id,anchor);};
                row->die.onClick=[this,id=n.id]{feedback.setText(runAction(optisynth::Roll::module,id),juce::dontSendNotification);};
                row->wire.setTooltip("Audition one new routing for "+juce::String(n.id));
                row->wire.onClick=[this,id=n.id]{feedback.setText(runAction(optisynth::Roll::deviceRouting,id),juce::dontSendNotification);};
                row->lock.onClick=[this,id=n.id]{toggleLock(id);};
                row->bypass.onClick=[this,id=n.id]{toggleBypass(id);};
                row->controls.onClick=[this,id=n.id,anchor=&row->controls]{showControls(id,anchor);};
                moduleContent.addAndMakeVisible(*row);moduleRows.push_back(std::move(row));
            }
        }
        for(size_t i=0;i<moduleRows.size();++i){
            const auto& n=doc.graph.nodes[i];auto& row=*moduleRows[i];
            row.moduleName.setText(juce::String(optisynth::panel(n.type).name)+"  /  "+n.id,juce::dontSendNotification);
            const bool locked=doc.rollLocks.count(n.id)>0;
            row.bypass.setButtonText(n.bypassed?"Bypassed":"Bypass");
            optiui::HeaderLook::moduleBypass(row.bypass,n.bypassed,juce::String(n.id));
            row.lock.setButtonText(locked?"Locked":"Unlocked");
            optiui::HeaderLook::moduleLock(row.lock,locked,juce::String(n.id));
            row.wire.setEnabled(!locked && !n.bypassed);
            row.die.setButtonText(doc.routingDice.count(n.id)?"Routing":"Roll");
            row.die.setEnabled(!locked && !n.bypassed && (doc.routingDice.count(n.id)||optisynth::PatchVariation::canRoll(doc,n)));
            row.controls.setTooltip("Choose individual controls to protect on "+juce::String(n.id));
            row.controls.setEnabled(!locked);
        }
        layoutModuleList();
        if(!same)if(auto* initial=moduleRow(selected))moduleList.setViewPosition(0,initial->getY());
        const bool hasGeneratedLfo=std::any_of(doc.graph.nodes.begin(),doc.graph.nodes.end(),[&](const auto& n){
            return n.type=="mod.lfo" && optisynth::PatchVariation::rollMovement(n.id) && !doc.rollLocks.count(n.id);
        });
        const bool hasGeneratedRoute=std::any_of(doc.graph.modulations.begin(),doc.graph.modulations.end(),[&](const auto& m){
            return optisynth::PatchVariation::rollMovement(m.source.node) && !optisynth::PatchVariation::locked(doc,m.destination.node,m.destination.port);
        });
        reroll.setEnabled(hasGeneratedLfo || hasGeneratedRoute);
        reroll.setTooltip(reroll.isEnabled()?"Keep the targets; change the speed, shape and depth of the LFOs added by rolls.":"This patch has no generated movements available to reroll.");
        // Request 212: new targets for the routes rolls added.
        rerollRoutes.setEnabled(hasGeneratedRoute);
        rerollRoutes.setTooltip(hasGeneratedRoute?"Replace the routes added by rolls with the same number of new targets. Locked controls and CV cables stay.":"This patch has no routes from earlier rolls to reroll.");
    }
    void paint(juce::Graphics& g) override {
        g.fillAll(optiui::theme::surface);
        g.setColour(optiui::theme::raised);
        if(toolsTab.getToggleState()){
            g.fillRoundedRectangle(6,102,float(getWidth()-12),248,5);
            g.fillRoundedRectangle(6,361,float(getWidth()-12),195,5);
        }else{
            g.fillRoundedRectangle(6,102,float(getWidth()-12),advanced.getToggleState()?211.f:106.f,5);
            g.fillRoundedRectangle(6,317,float(getWidth()-12),161,5);
        }
        g.setColour(optiui::theme::line);g.drawHorizontalLine(toolsTab.getToggleState()?565:487,16.f,float(getWidth()-16));
    }
    void setFeedback(const juce::String& text){feedback.setText(text,juce::dontSendNotification);}
    void setUndoEnabled(bool enabled){restore.setEnabled(enabled);}
    void showChanges(const optisynth::RackDocument& before,const optisynth::RackDocument& after){changes.show(before,after);resized();}
    void clearChanges(const juce::String& note){changes.clear(note);resized();}
    const RollChanges& lastChanges() const {return changes;}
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
        box(overview,x,62,120,29);box(advanced,x+126,62,146,29);box(toolsTab,x+278,62,172,29);
        box(evenDevices,x+w-153,62,153,29);
        const int feedbackTop=toolsTab.getToggleState()?573:495;
        box(feedback,x,feedbackTop,w,40);
        box(changesView,x,feedbackTop+42,w,getHeight()-feedbackTop-50);
        changes.setSize(w-changesView.getScrollBarThickness(),std::max(changes.preferredHeight(),changesView.getHeight()));
        if(toolsTab.getToggleState()){
            box(depthTitle,x,111,w,20);
            box(moduleList,x,138,w,202);layoutModuleList();
            box(wiringTitle,x,365,w,20);
            box(chain,x,392,180,29);box(chainHint,x+190,392,w-190,29);
            box(wire,x,431,180,29);box(wireHint,x+190,431,w-190,29);
            box(cv,x,470,180,29);box(cvHint,x+190,466,w-190,37);
            box(repair,x,512,180,29);box(repairHint,x+190,508,w-190,37);
            return;
        }
        if(!details){
            box(familyTitle,x,108,w-235,18);box(favourites,x+w-230,102,230,26);
            for(int i=0;i<optisynth::kRollFamilies;++i){
                const int width=(w-18)/4;
                box(families[size_t(i)].include,x+(i%4)*(width+6),132+(i/4)*34,width,29);
            }
            box(countTitle,x,214,half,23);box(varyRoutes,x+half+12,213,half,24);
            placeCounter(modulesMin,x,241);placeCounter(controlsMin,x+half+12,241);
            place(amount,x,277,half);place(model,x+half+12,277,half);
        }else{
            box(familyTitle,x,105,126,18);box(chanceTitle,x+134,105,180,18);
            box(perFamily,x+345,99,200,27);
            for(int f=0;f<optisynth::kRollFamilies;++f){
                auto& row=families[size_t(f)];const int y=132+f*25;
                box(row.include,x,y,124,23);box(*row.chance,x+134,y,214,22);box(*row.warp,x+361,y,w-361,22);
            }
        }
        box(movementTitle,x,324,w,18);
        place(rateMin,x,347,half);place(rateMax,x+half+12,347,half);
        place(depthMin,x,375,half);place(depthMax,x+half+12,375,half);
        placeCounter(routesMin,x,405);place(share,x+half+12,405,half);
        {const int third=(w-24)/3;box(route,x,441,third,29);box(rerollRoutes,x+third+12,441,third,29);box(reroll,x+2*third+24,441,w-2*third-24,29);}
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
    Action runAction;
    std::function<void(const std::string&,juce::Component*)> showControls,editDice;
    std::function<void(const std::string&)> toggleLock,toggleBypass;
    juce::Component moduleContent;
    juce::Viewport moduleList;
    std::vector<std::unique_ptr<ModuleRow>> moduleRows;
    juce::TextButton generate{"Generate new patch"},overview{"Patch"},advanced{"Family weights"},toolsTab{"Module & wiring"};
    juce::TextButton restore{"Undo last roll"},all{"Vary patch"},
        chain{"Insert processors"},wire{"Connect a free input"},route{"Add routes"},rerollRoutes{"Reroll LFO routes"},reroll{"Reroll rates & depths"},
        cv{"Patch a CV cable"},repair{"Fix silent movements"};
    juce::ToggleButton perFamily;
    juce::Label feedback,depthTitle,countTitle,familyTitle,movementTitle,chanceTitle,wiringTitle,chainHint,wireHint,cvHint,repairHint;
    RollChanges changes;juce::Viewport changesView;juce::ToggleButton varyRoutes,evenDevices,favourites;



    void layoutModuleList(){
        const int height=int(moduleRows.size())*34;
        const int width=std::max(0,moduleList.getWidth()-(height>moduleList.getHeight()?moduleList.getScrollBarThickness():0));
        moduleContent.setSize(width,height);
        for(size_t i=0;i<moduleRows.size();++i)moduleRows[i]->setBounds(0,int(i)*34,width,34);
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
        std::vector<int> v;for(int i=lo;i<=hi;++i)v.push_back(i);
        return counter(name,tip,v,[](int i){return juce::String(i);},a,b,std::move(set));
    }
    // Combo ids are value+1 so a 0 value (no LFOs) is selectable.
    Counter* counter(const juce::String& name,const juce::String& tip,const std::vector<int>& values,std::function<juce::String(int)> text,int a,int b,std::function<void(int,int)> set){
        auto c=std::make_unique<Counter>();c->label.setText(name,juce::dontSendNotification);c->label.setTooltip(tip);
        for(int i:values){c->low.addItem("Min "+text(i),i+1);c->high.addItem("Max "+text(i),i+1);}
        a+=1;b+=1;
        auto chosen=[set](int low,int high){set(low-1,high-1);};
        c->low.setSelectedId(a,juce::dontSendNotification);c->high.setSelectedId(b,juce::dontSendNotification);
        c->low.setTooltip(tip);c->high.setTooltip(tip);
        auto* p=c.get();
        c->low.onChange=[this,p,chosen]{if(p->low.getSelectedId()>p->high.getSelectedId())p->high.setSelectedId(p->low.getSelectedId(),juce::dontSendNotification);chosen(p->low.getSelectedId(),p->high.getSelectedId());changed();};
        c->high.onChange=[this,p,chosen]{if(p->high.getSelectedId()<p->low.getSelectedId())p->low.setSelectedId(p->high.getSelectedId(),juce::dontSendNotification);chosen(p->low.getSelectedId(),p->high.getSelectedId());changed();};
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
