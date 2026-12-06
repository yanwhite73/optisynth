#pragma once
#include "Panel.h"
#include "HostedRack.h"
#include "PatchIO.h"
#include "VariationPanel.h"
#include "ModuleDiceEditor.h"
#include "ModuleBrowser.h"
#include "Icons.h"
#include "SequenceRoll.h"
#include "SampleLoader.h"
#include "ModulationEditor.h"
#include "SynthPanel.h"
#include "MovementEditor.h"
#include "DrumStrokeMap.h"
#include "SignalFlow.h"
#include "PresetBrowser.h"
#include "FavouriteRanges.h"
#include "LayerMixer.h"
#include "OutputMixer.h"
#include "MultiSaveDialog.h"
#include <chrono>
#include <fstream>
#include <future>

namespace {
// Request 210: DSP load of the rendered audio, shown only while device callbacks arrive.
struct LoadMeter final : juce::Component, juce::SettableTooltipClient {
    bool on=false;float load=0;
    LoadMeter(){setTooltip("DSP: time spent rendering the patch, as a share of real time");}
    void set(bool flowing,float value){
        const float shown=flowing?std::clamp(value,0.f,9.99f):0.f;
        if(flowing==on&&std::abs(shown-load)<.005f)return;on=flowing;load=shown;repaint();
    }
    void paint(Graphics& g) override {
        auto r=getLocalBounds().toFloat().reduced(.5f);
        g.setColour(Colour(0xff111416));g.fillRoundedRectangle(r,4);g.setColour(Colour(0xff3c4449));g.drawRoundedRectangle(r,4,1);
        g.setColour(paper.withAlpha(.6f));g.setFont(font(10.5f));g.drawText("DSP",8,0,28,getHeight(),Justification::centredLeft);
        const auto bar=Rectangle<float>(36,getHeight()*.5f-3,float(getWidth()-80),6);
        g.setColour(Colour(0xff2b3338));g.fillRoundedRectangle(bar,3);
        if(on){g.setColour(load>.7f?Colour(0xffffb180):teal);g.fillRoundedRectangle(bar.withWidth(bar.getWidth()*std::min(1.f,load)),3);}
        g.setColour(on?paper:paper.withAlpha(.4f));g.setFont(font(12));
        g.drawText(on?String(int(std::lround(load*100)))+"%":String::fromUTF8("\xe2\x80\x94"),getWidth()-42,0,36,getHeight(),Justification::centredRight);
    }
};
// Header preset display: name, modified mark, category and tags; click to browse.
struct PresetDisplay final : Button {
    String title="Untitled",detail;bool modified=false;
    PresetDisplay():Button("Preset"){setTooltip("Browse presets: categories, tags, favourites, search");}
    void paintButton(Graphics& g,bool over,bool) override {
        auto r=getLocalBounds().toFloat().reduced(.5f);
        g.setColour(Colour(0xff111416));g.fillRoundedRectangle(r,4);
        g.setColour(getToggleState()||over?teal:Colour(0xff3c4449));g.drawRoundedRectangle(r,4,1.2f);
        g.setColour(Colour(0xff8fd0c2));g.setFont(font(15));g.drawText(title,12,3,getWidth()-(modified?104:46),19,Justification::centredLeft,true);
        if(modified){const auto tag=Rectangle<float>(float(getWidth()-90),6,54,15);g.setColour(Colour(0xffe0a458).withAlpha(.2f));g.fillRoundedRectangle(tag,7);
            g.setColour(Colour(0xffe0a458));g.setFont(font(10));g.drawText("edited",tag,Justification::centred);}
        g.setColour(paper.withAlpha(.55f));g.setFont(font(10.5f));g.drawText(detail,12,21,getWidth()-46,14,Justification::centredLeft,true);
        Path arrow;const float x=float(getWidth()-24),y=getHeight()*.5f;
        if(getToggleState())arrow.addTriangle(x,y+3,x+10,y+3,x+5,y-3);else arrow.addTriangle(x,y-3,x+10,y-3,x+5,y+3);
        g.setColour(paper.withAlpha(.7f));g.fillPath(arrow);
    }
};
class RackSynth : public AudioAppComponent, private Timer,
                        private MidiKeyboardState::Listener, private ListBoxModel, private MidiInputCallback {
public:
    RackSynth(const File& settingsFile,const File& libraryFolder, HostedRack* host=nullptr)
        : hosted(host), prefs(settingsFile), browser(prefs,libraryFolder,host==nullptr),
          ownPlayer(host?nullptr:std::make_unique<Player>()), player(host?host->engine():*ownPlayer),
        keyboard(keys,MidiKeyboardComponent::horizontalKeyboard), rack("Modules",this) {
        setWantsKeyboardFocus(true);setSize(1440,940);
        for(auto* c:std::initializer_list<juce::Component*>{&rack,&editor,&add,&remove,&audio,&silence,&gain,&keyboard,&output,&routes,&status,&keyboardHelp,&rackView,&focusMode,&matrixButton,&play,&restart,&tempo,&position,&dspMeter,&outputLabel,&viewHint,
            &prevPreset,&nextPreset,&favouriteButton,&presetDisplay,&browseButton,&savePreset,&panelViewButton,&modularViewButton,&viewMenu,&variationButton,&seqRollButton,&seqWindowButton,&drumWindowButton,&zoomOut,&zoomLabel,&zoomIn,&zoomFit,&synthPanel})addAndMakeVisible(c);
        addChildComponent(flow);
        addAndMakeVisible(flowButton);flowButton.setClickingTogglesState(true);
        flowButton.setColour(TextButton::buttonOnColourId,teal);
        flowButton.setColour(TextButton::textColourOnId,ink);
        flowButton.setTooltip("Flow: trace audio, note and modulation connections in this patch");
        flowButton.onClick=[this]{
            if(flowButton.getToggleState()){showBrowser(false);flow.rebuild(document.graph,registry,selected);}
            resized();repaint();
        };
        addAndMakeVisible(cablesButton);
        cablesButton.setClickingTogglesState(true);
        if(!hosted){player.masterOutput.store(float(std::clamp(prefs.number("masterOutput",1),0.,1.)));
        player.masterDynamicsEnabled.store(prefs.number("masterDynamics",1)!=0);}
        hardware.showCables=prefs.number("showRackCables",1)!=0;
        cablesButton.setToggleState(hardware.showCables,dontSendNotification);
        cablesButton.setColour(TextButton::buttonOnColourId,teal);
        cablesButton.setColour(TextButton::textColourOnId,ink);
        cablesButton.setTooltip("Show patch cables between rack sockets");
        cablesButton.onClick=[this]{
            hardware.showCables=cablesButton.getToggleState();
            prefs.set("showRackCables",int(hardware.showCables));hardware.repaint();
        };
        hardware.connect=[this](const HardwareRack::CableEdit& edit){
            auto next=document;
            if(!edit.unplug.node.empty())setRackConnection(next.graph,edit.unplug,{});
            const auto& c=edit.plug;
            if(!c.destination.node.empty())setRackConnection(next.graph,c.destination,c.source);
            commit(std::move(next),c.destination.node.empty()?edit.unplug.node:c.destination.node);
        };
        addChildComponent(browser);
        rackView.setViewedComponent(&hardware,false);rackView.setScrollBarsShown(true,true);rackView.setScrollBarThickness(12);
        hardware.knob=std::clamp(int(prefs.number("rackKnob",44)),densityKnobs.front(),densityKnobs.back());
        synthPanel.preferKnob(std::clamp(int(prefs.number("panelKnob",0)),0,72));
        hardware.magnified=[this](float scale){pinch(scale);};
        zoomOut.onClick=[this]{setDensity(stepDensity(-1));};zoomIn.onClick=[this]{setDensity(stepDensity(1));};zoomLabel.onClick=[this]{setDensity(44);};zoomFit.onClick=[this]{fitDensity();};
        zoomOut.setTooltip("Denser controls: smaller knobs and spacing; text keeps its size (Cmd -, or pinch)");zoomIn.setTooltip("Roomier controls (Cmd =)");
        zoomLabel.setTooltip("Back to Normal (Cmd 0)");zoomFit.setTooltip("Fit controls to the available space");
        prevPreset.onClick=[this]{stepPreset(-1);};nextPreset.onClick=[this]{stepPreset(1);};
        prevPreset.setTooltip("Previous preset in the browser's current list");nextPreset.setTooltip("Next preset in the browser's current list");
        favouriteButton.onClick=[this]{browser.cycleRating(multiMode?multiKey:presetKey);updatePresetDisplay();};favouriteButton.setTooltip("Rate this preset: each click cycles through one, two, three and no stars.");
        presetDisplay.onClick=[this]{showBrowser(!browser.isVisible());};
        savePreset.onClick=[this]{showSaveForm();};savePreset.setTooltip("Save the current sound to the preset library (Cmd S)");
        for(auto* b:{&panelViewButton,&modularViewButton}){b->setRadioGroupId(71);b->setClickingTogglesState(true);
            b->setColour(TextButton::buttonOnColourId,teal);b->setColour(TextButton::textColourOnId,ink);}
        panelViewButton.onClick=[this]{setView("panel",true);};modularViewButton.onClick=[this]{setView("modular",true);};
        // Request 210: Panel, Modular and Flow are one segmented switch.
        panelViewButton.setConnectedEdges(Button::ConnectedOnRight);modularViewButton.setConnectedEdges(Button::ConnectedOnLeft|Button::ConnectedOnRight);
        flowButton.setConnectedEdges(Button::ConnectedOnLeft);flowButton.setButtonText("Flow");
        prevPreset.setConnectedEdges(Button::ConnectedOnRight);nextPreset.setConnectedEdges(Button::ConnectedOnLeft);
        zoomOut.setConnectedEdges(Button::ConnectedOnRight);zoomLabel.setConnectedEdges(Button::ConnectedOnLeft|Button::ConnectedOnRight);zoomIn.setConnectedEdges(Button::ConnectedOnLeft);
        variationButton.setColour(TextButton::buttonColourId,Colour(0xff2f8a7c));variationButton.setColour(TextButton::textColourOffId,Colours::white);
        panelViewButton.setTooltip("Synth panel: the patch's playing controls on one front panel");modularViewButton.setTooltip("Modular rack: every module, socket and route");
        variationButton.setTooltip("Vary a module, a patch, or its connections");
        seqRollButton.setTooltip("Roll a sequencer pattern, keep its mode or choose a new one");
        seqRollButton.onClick=[this]{showSequenceRoll();};
        // Request 232: header shortcuts to the sequencer and Optidrummer windows.
        seqWindowButton.onClick=[this]{openFirstWindow(false);};
        drumWindowButton.onClick=[this]{openFirstWindow(true);};
        // Request 234: layers A–D and their mixer.
        for(int i=0;i<Player::layerCount;++i){auto& b=layerButtons[size_t(i)];
            b.setButtonText(String::charToString(juce_wchar('A'+i)));
            b.setColour(TextButton::buttonOnColourId,teal);b.setColour(TextButton::textColourOnId,ink);
            b.setConnectedEdges((i>0?Button::ConnectedOnLeft:0)|(i<Player::layerCount-1?Button::ConnectedOnRight:0));
            b.onClick=[this,i]{selectLayer(i);};addAndMakeVisible(b);}
        mixButton.setTooltip("Mixer: level, pan, mute, solo and keys for layers A to D");
        mixButton.onClick=[this]{showMixer();};addAndMakeVisible(mixButton);
        // Request 241: Multi is an option. Off, one patch plays; on, layers A–D and Mix.
        multiButton.setClickingTogglesState(false);multiButton.setColour(TextButton::buttonOnColourId,teal);multiButton.setColour(TextButton::textColourOnId,ink);
        multiButton.onClick=[this]{setMultiMode(!multiMode);};addAndMakeVisible(multiButton);
        layers[0].used=true;
        // Request 236: back up the preset library once a day.
        presetBackupLibrary()=browser.libraryFolder();if(!hosted)backupPresetLibrary();
        variationButton.onClick=[this]{showVariations(selected);};
        // Request 184: icons, a Browse button, one settings menu, and a browser that closes when you click away.
        {
            using optiui::Icon;using optiui::HeaderLook;
            for(auto [b,icon]:std::initializer_list<std::pair<TextButton*,Icon>>{{&prevPreset,Icon::prev},{&nextPreset,Icon::next},{&browseButton,Icon::browse},
                    {&savePreset,Icon::save},{&variationButton,Icon::dice},{&seqRollButton,Icon::dice},{&seqWindowButton,Icon::steps},{&drumWindowButton,Icon::drum},{&viewMenu,Icon::gear},{&audio,Icon::power},{&add,Icon::plus},
                    {&silence,Icon::mute},{&play,Icon::play},{&restart,Icon::restart},{&flowButton,Icon::flow},{&cablesButton,Icon::cables},
                    {&zoomOut,Icon::minus},{&zoomIn,Icon::plus},{&zoomFit,Icon::fit},{&matrixButton,Icon::matrix}})HeaderLook::set(*b,icon);
            for(auto* b:{&prevPreset,&nextPreset,&viewMenu,&zoomOut,&zoomIn,&restart})b->setButtonText({});
            browseButton.setClickingTogglesState(false);browseButton.setColour(TextButton::buttonOnColourId,teal);browseButton.setColour(TextButton::textColourOnId,ink);
            browseButton.setTooltip("Browse presets: collections, categories, tags, favourites and search");
            browseButton.onClick=[this]{showBrowser(!browser.isVisible());};
            clickAway.pressed=[this](Component* c){browserClickAway(c);};
            Desktop::getInstance().addGlobalMouseListener(&clickAway);
        }
        viewMenu.onClick=[this]{showSettingsMenu();};viewMenu.setTooltip("Settings: view on load, default LFO rate, control size, cables, presets, audio and MIDI devices");
        synthPanel.canRoll=[this](const std::string& id){return moduleCanRoll(id);};
        synthPanel.isLocked=[this](const std::string& id){return PatchVariation::locked(document,id);};
        synthPanel.isBypassed=[this](const std::string& id){return moduleBypassed(id);};
        synthPanel.lockSection=[this](const auto& ids,TextButton& anchor){sectionSwitch(ids,anchor,false);};
        synthPanel.bypassSection=[this](const auto& ids,TextButton& anchor){sectionSwitch(ids,anchor,true);};
        synthPanel.rollSection=[this](const std::vector<std::string>& ids,const PanelSection& section,TextButton& button,bool edit){
            auto roll=[safe=SafePointer<RackSynth>(this),anchor=SafePointer<Component>(&button),edit,section](const std::string& id){
                if(!safe || !anchor)return;
                if(edit){safe->showDiceSettings(id,anchor.getComponent());return;}
                std::vector<std::string> displayed;
                for(const auto& c:section.controls)if(c.node==id && !c.parameter.empty())displayed.push_back(c.parameter);
                safe->rollModule(id,displayed);
            };
            if(ids.size()==1){roll(ids.front());return;}
            PopupMenu menu;menu.addSectionHeader(edit?"Dice settings for module":"Roll one module");
            for(size_t i=0;i<ids.size();++i)menu.addItem(int(i)+1,String(ids[i])+" / "+panel(modelOf(ids[i])).name,moduleCanRoll(ids[i]));
            menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&button),[roll,ids](int result){
                if(result>0 && result<=int(ids.size()))roll(ids[size_t(result-1)]);
            });
        };
        synthPanel.openMovement=[this](const std::string& node,const std::string& key){showMovement(MovementView::panel,{node,key});};
        synthPanel.movementOffset=[this](const MovementLink& link){return movementOffset(link);};
        editor.openMovement=[this](const std::string& node,const std::string& key){showMovement(MovementView::focus,{node,key});};
        editor.movementOffset=synthPanel.movementOffset;
        synthPanel.changed=[this](const std::string& node,const std::string& key,float value){setParameter(node,key,value);};
        synthPanel.openEditor=[this](const std::string& node){if(handdrum::isHandDrum(modelOf(node)))showDrumMap(node);else if(auto* card=hardware.find(node))card->openSequencerWindow();};
        browser.load=[this](const PresetEntry& e){loadPreset(e);};
        browser.close=[this]{showBrowser(false);};
        browser.importFile=[this]{chooseFile(false);};browser.exportFile=[this]{chooseFile(true);};
        browser.saveCurrent=[this](const PresetInfo& info,bool panelView,bool overwrite){return saveToLibrary(info,panelView,overwrite);};

        browser.kindChanged=[this](bool multis){browser.setCurrent(multis?multiKey:presetKey);};   // request 242
        browser.requestSaveForm=[this]{if(browser.showingMultis())showMultiSaveDialog();else showPatchSaveForm();};   // request 241
        browser.infoEdited=[this](const std::string& key,const PresetInfo& info){if(key==presetKey){document.info=info;synthPanel.build(document);refreshVcoActivity();updatePresetDisplay();}};
        browser.favouritesChanged=[this]{updatePresetDisplay();};
        focusMode.setClickingTogglesState(true);focusMode.onClick=[this]{showSelected();};
        rack.setRowHeight(62);rack.setColour(ListBox::backgroundColourId,Colour(0xff25343a));
        rack.setColour(ListBox::outlineColourId,Colours::transparentBlack);
        add.onClick=[this]{openModuleBrowser(&add);};
        // Request 207: the next free slot in the rack and on the synth panel opens the same browser.
        hardware.addModule=[this](Component* tile){openModuleBrowser(tile);};
        synthPanel.addModule=[this](Component* tile){openModuleBrowser(tile);};
        remove.onClick=[this]{removeSelected();};
        editor.selectionChanged=[this]{
            if(refreshing||selected.empty())return;
            replaceModule(selected,editor.selected());
        };
        output.onChange=[this]{
            const int index=output.getSelectedId()-1;if(refreshing||index<0)return;
            auto next=document;next.graph.outputs={outputPorts[size_t(index)]};commit(std::move(next),selected);
        };
        matrixButton.onClick=[this]{showMatrix();};
        audio.onClick=[this]{toggleAudio();};silence.onClick=[this]{silenceNotes();};
        audio.setColour(TextButton::buttonOnColourId,Colour(0xff2f5d57));audio.setColour(TextButton::textColourOnId,paper);
        audio.setTooltip("Audio: open or close the output device. On only while the device is delivering audio.");
        silence.setTooltip("Silence: stop the sequencers and release every note. Audio stays on and effect tails ring out; switch Audio off to stop everything.");
        outputLabel.setText("Output",dontSendNotification);outputLabel.setFont(font(12));outputLabel.setColour(Label::textColourId,paper.withAlpha(.75f));outputLabel.setJustificationType(Justification::centredRight);
        viewHint.setFont(font(12));viewHint.setColour(Label::textColourId,paper.withAlpha(.6f));viewHint.setMinimumHorizontalScale(1.f);
        play.onClick=[this]{if(!running)toggleAudio();if(running){player.cancelAudition();player.playing.store(!player.playing.load());updateTransport();}};
        restart.onClick=[this]{player.restart();};restart.setTooltip("Restart: return all sequencers to beat one; keep the play/stop state");
        // Request 210: tempo is a drag field. Drag sideways to change it, click to type a value.
        tempo.setScrollWheelEnabled(false);tempo.setSliderStyle(Slider::LinearBar);tempo.setRange(20,300,.1);tempo.setValue(120);
        tempo.setTextBoxStyle(Slider::TextBoxLeft,false,112,32);tempo.setTextValueSuffix(" BPM");
        tempo.setSliderSnapsToMousePosition(false);tempo.setVelocityBasedMode(true);tempo.setVelocityModeParameters(.35,1,.02,false);
        tempo.setColour(Slider::trackColourId,Colours::transparentBlack);tempo.setColour(Slider::textBoxBackgroundColourId,Colour(0xff111416));
        tempo.setColour(Slider::textBoxOutlineColourId,Colour(0xff3c4449));tempo.setColour(Slider::textBoxTextColourId,paper);
        tempo.setTooltip("Tempo: drag sideways to change, click to type");
        tempo.onValueChange=[this]{
            if(hosted && !document.usePatchTempo)return;
            cancelLoading();
            document.tempo=float(tempo.getValue());player.tempo.store(document.tempo);
            if(hosted){presetDirty=true;updatePresetDisplay();}
        };
        position.setFont(Font(FontOptions(Font::getDefaultMonospacedFontName(),13.f,Font::plain)));position.setColour(Label::textColourId,Colour(0xff8fd0c2));
        position.setJustificationType(Justification::centred);position.setTooltip("Position: bar . beat . sixteenth");
        position.setColour(Label::backgroundColourId,Colour(0xff111416));position.setColour(Label::outlineColourId,Colour(0xff3c4449));
        outputMixButton.setTooltip("Master output and levels for the selected patch’s signal paths");
        outputMixButton.onClick=[this]{showOutputMixer();};addAndMakeVisible(outputMixButton);
        gain.setTooltip("Selected patch volume");
        gain.setScrollWheelEnabled(false);gain.setSliderStyle(Slider::LinearHorizontal);gain.setRange(0,1,.001);gain.setValue(document.gain);
        gain.setTextBoxStyle(Slider::TextBoxRight,false,55,24);gain.setColour(Slider::trackColourId,teal);
        gain.onValueChange=[this]{cancelLoading();document.gain=float(gain.getValue());if(hosted)recordHostEdit();else player.gain.store(document.gain);};
        keyboard.setAvailableRange(24,96);keyboard.setLowestVisibleKey(24);keyboard.setOctaveForMiddleC(4);keyboard.clearKeyMappings();
        keys.addListener(this);
        routes.setMultiLine(true);routes.setReadOnly(true);routes.setScrollbarsShown(true);
        routes.setColour(TextEditor::backgroundColourId,Colour(0xff243238));routes.setColour(TextEditor::textColourId,paper);
        routes.setColour(TextEditor::outlineColourId,Colours::transparentBlack);routes.setFont(font(12));
        status.setFont(font(12.5f));status.setColour(Label::textColourId,paper);status.setMinimumHorizontalScale(1.f);
        keyboardHelp.setFont(font(12));keyboardHelp.setColour(Label::textColourId,paper.withAlpha(.8f));
        if(hosted){
            for(auto* button:{&audio,&restart,&play})button->setEnabled(false);
            audio.setTooltip("Audio is supplied by the host");
            play.setTooltip("Use the host transport");
            multiButton.setTooltip("Play up to four layers on this instrument track");
            play.setVisible(false);restart.setVisible(false);
            addAndMakeVisible(tempoSource);
            tempoSource.setClickingTogglesState(true);
            tempoSource.setColour(TextButton::buttonOnColourId,teal);
            tempoSource.setColour(TextButton::textColourOnId,ink);
            tempoSource.setTooltip("Use this patch's saved BPM for delays and sequencers. When off, follow the host BPM.");
            tempoSource.onClick=[this]{
                cancelLoading();
                document.usePatchTempo=tempoSource.getToggleState();
                presetDirty=true;updatePresetDisplay();updateTransport();
            };
            syncHostedRack();
        }else{
            loadFactory(0);
            setMultiMode(prefs.number("multiMode",0)!=0);
        }   // request 241: remember the option
        startTimerHz(60);
    }
    ~RackSynth() override {if(hosted)keys.allNotesOff(1);if(rollWorker)rollWorker->removeAllJobs(false,-1);Desktop::getInstance().removeGlobalMouseListener(&clickAway);stopTimer();deviceManager.removeMidiInputDeviceCallback({},this);shutdownAudio();keys.removeListener(this);rack.setModel(nullptr);rackView.setViewedComponent(nullptr,false);}
    void prepareToPlay(int,double rate) override {converter.prepare(rate);}
    void releaseResources() override {}
    void showSampleDemo(){loadFactory(4);}
    void showSpectralDemo(){loadFactory(6);}
    void showReferenceDemo(){openReferenceWhenReady=true;loadFactory(17);}
    void showSequencerDemo(){openPerformanceWhenReady=true;loadFactory(13);}
    void getNextAudioBlock(const AudioSourceChannelInfo& block) override {
        callbacks.fetch_add(1,std::memory_order_relaxed);   // request 211: the Audio state follows real callbacks
        if(block.buffer->getNumChannels()<1)return;
        if(block.buffer->getNumChannels()>1)converter.render(player,block.buffer->getWritePointer(0,block.startSample),block.buffer->getWritePointer(1,block.startSample),block.numSamples);
        else converter.render(player,block.buffer->getWritePointer(0,block.startSample),block.numSamples);
        for(int c=2;c<block.buffer->getNumChannels();++c)block.buffer->clear(c,block.startSample,block.numSamples);
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff222426));
        // Request 210: a band for the patch and playing rows, a toolbar strip for the view, raised wells for groups.
        const int width=getWidth();const bool narrow=width<1300;
        g.setColour(Colour(0xff1a1c1e));g.fillRect(0,0,width,rowThree-7);
        g.setColour(Colour(0xff33383c));g.drawHorizontalLine(rowThree-7,0.f,float(width));
        g.setColour(Colour(0xff2a2e31));g.fillRoundedRectangle(Rectangle<float>(24.f,float(rowThree-3),float(width-48),float(rowHeight+6)),5);
        auto well=[&](Component& a,Component& b){
            if(!a.isVisible()||!b.isVisible())return;
            const auto r=a.getBounds().getUnion(b.getBounds()).toFloat().expanded(5,4);
            g.setColour(Colour(0xff24282b));g.fillRoundedRectangle(r,6);g.setColour(Colour(0xff30363a));g.drawRoundedRectangle(r,6,1);};
        well(prevPreset,savePreset);well(hosted?tempoSource:play,position);well(audio,silence);
        g.setColour(paper);g.setFont(font(narrow?19.f:23.f));g.drawText("OPTISYNTH",24,rowOne-4,170,26,Justification::centredLeft);
        g.setFont(font(10.5f));g.setColour(teal);g.drawText("MODULAR  /  "+String(ProjectInfo::versionString),25,rowOne+21,170,14,Justification::centredLeft);
        const int right=getWidth()-324,top=bodyTop();
        g.setColour(paper);g.setFont(font(12));
        if(currentView!="panel" && !flow.isVisible()){
            if(focusMode.getToggleState()){
                g.drawText("INPUTS  /  "+String(selected),right,top+5,300,20,Justification::centredLeft);
                g.drawText("CONNECTIONS",right,top+173,300,20,Justification::centredLeft);
            }
        }

        const float peak=player.peak.load(std::memory_order_relaxed);
        g.setColour(Colour(0xff34464c));g.fillRoundedRectangle(340.f,float(getHeight()-150),160,8,4);
        g.setColour(peak>.9f?orange:teal);g.fillRoundedRectangle(340.f,float(getHeight()-150),160*std::min(1.f,peak),8,4);
        g.setColour(paper.withAlpha(.5f));g.setFont(font(11));
        // The status bar holds messages; in the Modular view the rack summary sits at its right.
        if(currentView=="panel"||flow.isVisible())return;
        const String summary=flow.isVisible()?"Select a module to trace its input and output connections.":currentView=="panel"
            ?String(int(synthPanel.controlCount()))+" panel controls in "+String(int(synthPanel.sectionCount()))+" sections  |  "+(synthPanel.isCurated()?"layout saved with the patch":"automatic layout: one section per module")+"   |   Patching and module changes are in the Modular view."
            :String(activeCount)+" active / "+String(int(document.graph.nodes.size()))+" modules  |  Drag a patched input to another jack to reroute, or onto empty rack space to unplug.   |   Right-click a module (or its dots button) for rows.   |   Size: Cmd - / = / 0 or pinch.";
        const int left=status.getRight()+16;
        g.drawText(summary,left,bodyBottom()+2,getWidth()-24-left,20,Justification::centredRight,true);
    }
    void resized() override {
        const int w=getWidth(),right=w-324,bottom=bodyBottom(),top=bodyTop();
        const bool tracing=flowButton.getToggleState();
        const bool modular=currentView!="panel" && !tracing,focused=modular&&focusMode.getToggleState();
        // Request 210: three rows laid out by FlexBox. Row 1 is the patch, row 2 playing, row 3 the current view.
        const bool narrow=w<1300;
        panelViewButton.setToggleState(currentView=="panel"&&!tracing,dontSendNotification);
        modularViewButton.setToggleState(currentView!="panel"&&!tracing,dontSendNotification);
        browseButton.setButtonText(narrow?"":"Browse");savePreset.setButtonText(narrow?"":"Save");silence.setButtonText(narrow?"":"Silence");
        auto fixed=[](Component& c,float width,float left=0,float height=float(rowHeight)){
            return FlexItem(c).withWidth(width).withHeight(height).withFlex(0,0).withMargin(FlexItem::Margin(0,0,0,left));};
        auto gap=[](float width){return FlexItem().withWidth(width).withHeight(1).withFlex(0,0);};
        auto space=[]{return FlexItem().withHeight(1).withFlex(1,1);};
        auto lay=[&](int y,std::vector<FlexItem> items){
            FlexBox box;box.flexWrap=FlexBox::Wrap::noWrap;box.alignItems=FlexBox::AlignItems::center;
            for(const auto& i:items)box.items.add(i);
            box.performLayout(Rectangle<float>(24.f,float(y),float(w-48),float(rowHeight)));};
        lay(rowOne,{gap(narrow?132.f:168.f),fixed(prevPreset,30),fixed(nextPreset,30),fixed(favouriteButton,42,8),
            FlexItem(presetDisplay).withHeight(38).withMinWidth(240).withMaxWidth(560).withFlex(1,1).withMargin(FlexItem::Margin(0,0,0,6)),
            fixed(browseButton,narrow?36.f:100.f,6),fixed(savePreset,narrow?36.f:84.f,6),fixed(variationButton,132,16),space(),
            fixed(panelViewButton,narrow?66.f:74.f),fixed(modularViewButton,narrow?86.f:94.f),fixed(flowButton,narrow?62.f:74.f),fixed(viewMenu,36,14)});
        seqWindowButton.setButtonText(narrow?"":"Sequencer");drumWindowButton.setButtonText(narrow?"":"Drums");
        {   // Request 241: the layers and Mix show only with Multi on.
            seqRollButton.setButtonText(narrow?"":"Roll seq");   // icon only at narrow widths, like Browse and Save
            std::vector<FlexItem> two;
            if(hosted)two.push_back(fixed(tempoSource,140));
            else{two.push_back(fixed(play,100));two.push_back(fixed(restart,34,6));}
            two.insert(two.end(),{fixed(tempo,116,6),fixed(seqRollButton,narrow?36.f:110.f,6),fixed(position,96,10),
                fixed(seqWindowButton,narrow?36.f:112.f,10),fixed(drumWindowButton,narrow?36.f:88.f,6),fixed(multiButton,narrow?52.f:64.f,12)});
            for(auto& b:layerButtons)b.setVisible(multiMode);mixButton.setVisible(multiMode);
            if(multiMode){two.push_back(fixed(layerButtons[0],30,4));for(int i=1;i<Player::layerCount;++i)two.push_back(fixed(layerButtons[size_t(i)],30));
                two.push_back(fixed(mixButton,narrow?44.f:56.f,6));}
            for(auto item:{space(),fixed(audio,narrow?124.f:132.f),fixed(dspMeter,118,6),fixed(silence,narrow?36.f:106.f,6)})two.push_back(item);
            lay(rowTwo,two);
        }
        for(auto* c:std::initializer_list<juce::Component*>{&add,&remove,&output,&outputLabel,&matrixButton,&focusMode,&cablesButton})c->setVisible(modular);
        viewHint.setVisible(!modular);
        for(auto* b:{&zoomOut,&zoomIn,&zoomLabel,&zoomFit})b->setVisible(!tracing);
        if(modular)lay(rowThree,{fixed(add,132),fixed(remove,88,6),fixed(cablesButton,96,16),fixed(outputLabel,56,10),fixed(output,190,6),
            fixed(matrixButton,92,14),fixed(focusMode,130,6),space(),fixed(zoomOut,30),fixed(zoomLabel,76),fixed(zoomIn,30),fixed(zoomFit,58,6)});
        else if(!tracing)lay(rowThree,{FlexItem(viewHint).withHeight(float(rowHeight)).withFlex(1,1).withMargin(FlexItem::Margin(0,0,0,12)),
            fixed(zoomOut,30),fixed(zoomLabel,76),fixed(zoomIn,30),fixed(zoomFit,58,6)});
        else lay(rowThree,{FlexItem(viewHint).withHeight(float(rowHeight)).withFlex(1,1).withMargin(FlexItem::Margin(0,0,0,12))});
        viewHint.setText(tracing?"Flow: select a module to trace its input and output connections.":
            String(int(synthPanel.controlCount()))+" panel controls in "+String(int(synthPanel.sectionCount()))+" sections   |   "
            +(synthPanel.isCurated()?"layout saved with the patch":"automatic layout: one section per module")+"   |   Patching and module changes are in the Modular view",dontSendNotification);
        status.setBounds(24,bodyBottom()+2,(w-48)*(modular?3:5)/5,20);
        // Body.
        rack.setBounds(24,top+5,220,bottom-top-5);editor.setBounds(260,top+5,right-276,bottom-top-5);
        rack.setVisible(focused);editor.setVisible(focused);routes.setVisible(focused);rackView.setVisible(modular&&!focused);
        int y=top+34;for(size_t i=0;i<inputs.size();++i){auto& row=*inputs[i];const bool visible=focused&&!selected.empty()&&i<type(editor.current).inputs.size();row.label.setVisible(visible);row.choice.setVisible(visible);row.label.setBounds(right,y,300,20);row.choice.setBounds(right,y+23,300,32);y+=65;}
        routes.setBounds(right,top+200,300,std::max(40,bottom-top-200));
        rackView.setBounds(24,top,w-48,bottom-top);arrangeRack();
        flow.setVisible(tracing);flow.setBounds(24,top,w-48,bottom-top);
        synthPanel.setVisible(!modular&&!tracing);synthPanel.setBounds(24,top,w-48,bottom-top);
        browser.setBounds(24,rowThree,w-48,bottom-rowThree);
        outputMixButton.setBounds(24,getHeight()-158,100,26);gain.setBounds(128,getHeight()-158,190,27);keyboardHelp.setBounds(525,getHeight()-163,getWidth()-549,38);
        keyboard.setBounds(24,getHeight()-113,getWidth()-48,89);keyboard.setKeyWidth(float(getWidth()-48)/43.f);
    }
    void mouseMagnify(const MouseEvent&,float scale) override {pinch(scale);}
    bool keyPressed(const KeyPress& key) override {
        // Left / right step presets like the header arrows (browser closed, no modifiers).
        if(!browser.isVisible()&&key.getModifiers().isAnyModifierKeyDown()==false){
            if(key==KeyPress::leftKey){stepPreset(-1);return true;}
            if(key==KeyPress::rightKey){stepPreset(1);return true;}
        }
        if(!key.getModifiers().isCommandDown())return !hosted && !browser.isVisible() && optiui::handlesPlayingKey(key);
        const int code=key.getKeyCode();
        if(code=='S'||code=='s'){if(hosted)return false;showSaveForm();return true;}
        if(browser.isVisible()||flow.isVisible())return false;
        if(code=='='||code=='+'){setDensity(stepDensity(1));return true;}
        if(code=='-'||code=='_'){setDensity(stepDensity(-1));return true;}
        if(code=='0'){setDensity(44);return true;}
        return false;
    }
    // Use window-relative hit testing and the JUCE button's press/release path.
    // Also deliver the down to ModulePanel, which listens to descendant presses.
    // Native peer injection is discarded by macOS if another window covers the test window.
    static void clickVisibleDie(TextButton& button,int modifiers=ModifierKeys::leftButtonModifier){
        auto* window=button.getTopLevelComponent();
        if(!window || !button.isShowing())throw std::runtime_error("Module die is not showing");
        auto pos=window->getLocalPoint(&button,button.getLocalBounds().getCentre());
        auto* hit=window->getComponentAt(pos);
        if(hit!=&button)throw std::runtime_error("Module die is covered: "+button.getTitle().toStdString());
        const auto point=hit->getLocalPoint(window,pos).toFloat();
        auto time=Time::getCurrentTime();
        const MouseEvent down(Desktop::getInstance().getMainMouseSource(),point,modifiers,
                              0,0,0,0,0,hit,hit,time,point,time,1,false);
        hit->mouseEnter(down);hit->mouseDown(down);
        if(auto* panel=hit->findParentComponentOfClass<ModulePanel>())panel->mouseDown(down);
        if((!down.mods.isPopupMenu() && !button.isDown()) || window->getComponentAt(pos)!=hit)throw std::runtime_error("Module die lost the pointer before release");
        hit->mouseUp(down);
    }
    // Request 216: the grain sampler in the app (docs/architecture/GRAIN_SAMPLER.md).
    void grainSamplerChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error(why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"Sample worker timed out");};
        auto capture=[&](const String& name){FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"Grain capture");};
        std::string levels;
        for(int which:{52,53,54}){
            // Render the patch as shipped: loading in the app may keep the current sequencer.
            auto shipped=factoryDocument(which,RackDocument{}.gain);prepareSamples(shipped);
            const auto ref=shipped.samples.find("grains");
            require(ref!=shipped.samples.end()&&ref->second.data&&!ref->second.data->left.empty(),"The built-in vowels load in stereo");
            const auto heard=rollListen(shipped);
            if(const auto* f=factoryPreset(which))shipped.info=f->info;
            levels+=shipped.info.name+": rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"\n";
            std::printf("%s: rms %.4f peak %.4f\n",shipped.info.name.c_str(),heard.rms,heard.peak);
            require(heard.finite&&heard.rms>std::pow(10.0,-40/20.0)&&heard.peak<.99f,"Grain factory patch sounds: "+shipped.info.name+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak));
        }
        require(loadFactory(52),"Grain card fixture");drain();
        focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
        auto* card=hardware.find("grains");require(card&&card->isShowing(),"The grain sampler card shows in the rack");
        require(card->sampleButton.isVisible()&&card->sampleName.getText()=="Built-in vowels","The card offers Load WAV and names the recording");
        // The waveform follows the scan point and the latest grain.
        card->grainControls->meters[kGrainScan].store(.61f);card->grainControls->meters[kGrainLastStart].store(.6f);card->grainControls->meters[kGrainEnvelope].store(.9f);
        card->tickMovement();require(std::abs(card->grainShown[0]-.61f)<1e-4f&&std::abs(card->grainShown[2]-.9f)<1e-4f,"The waveform follows the playing voice");
        rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("grain-card.png");
        setSize(1120,800);resized();rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("grain-card-minimum.png");setSize(1440,940);resized();
        card->grainControls->meters[kGrainEnvelope].store(0.f);
        // Load a stereo WAV through the panel path, then save and recall the reference.
        {
            const auto wav=directory.getChildFile("grain-stereo-fixture.wav");wav.deleteFile();
            std::unique_ptr<FileOutputStream> stream(wav.createOutputStream());require(stream!=nullptr,"Fixture stream");
            WavAudioFormat format;std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,16,{},0));require(writer!=nullptr,"Fixture writer");stream.release();
            AudioBuffer<float> audio(2,48000);for(int i=0;i<48000;++i){audio.setSample(0,i,.4f*std::sin(.02f*float(i)));audio.setSample(1,i,.4f*std::sin(.031f*float(i)));}
            require(writer->writeFromAudioSampleBuffer(audio,0,48000),"Fixture write");writer.reset();
            card->sampleDropped(wav);drain();
            const auto ref=document.samples.find("grains");
            require(ref!=document.samples.end()&&ref->second.path==wav.getFullPathName().toStdString()&&ref->second.data&&ref->second.data->left.size()==48000,"A dropped stereo WAV replaces the recording in stereo");
            const auto again=readRack(rackJSON(document));
            require(again.samples.count("grains")&&again.samples.at("grains").path==ref->second.path,"The recording reference saves and recalls with the patch");
            require(rollListen(document).rms>1e-3,"The grain sampler plays the dropped WAV");
        }
        setView("panel",false);resized();capture("grain-panel.png");
        // Request 218: the keyboard hint explains silence; offline checks never open the device from a note.
        showBrowser(true);timerCallback();require(keyboardHelp.getText().startsWith("Browser open"),"The keyboard hint says the browser blocks typing");
        showBrowser(false);timerCallback();require(keyboardHelp.getText().contains("a key starts audio"),"The keyboard hint says a key starts audio");
        keys.noteOn(1,60,.8f);keys.noteOff(1,60,0);require(!running,"Offline checks keep the audio device closed when a note plays");
        player.note(60,false);player.releaseAll();
        require(directory.getChildFile("grain-sampler-check.txt").replaceWithText("PASS: three grain factory patches sound (the roll audit checks them through the master); card with Load WAV, waveform following the voice, normal and minimum captures; dropped stereo WAV, save and recall.\n"+levels),"Grain receipt");
    }
    // Request 268: Agate, the open Marbles random sampler.
    void marblesChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Agate: "+why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"sample worker timed out");};
        auto capture=[&](const String& name){FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"capture "+name.toStdString());};
        std::string levels;
        for(int which:{70,71}){
            auto shipped=factoryDocument(which,RackDocument{}.gain);prepareSamples(shipped);
            const auto heard=rollListen(shipped);
            if(const auto* f=factoryPreset(which))shipped.info=f->info;
            levels+=shipped.info.name+": rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"\n";
            std::printf("%s: rms %.4f peak %.4f\n",shipped.info.name.c_str(),heard.rms,heard.peak);
            require(heard.finite&&heard.rms>std::pow(10.0,-40/20.0)&&heard.peak<.99f,"factory patch sounds: "+shipped.info.name+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak));
        }
        require(loadFactory(70),"open Generative bells");drain();
        focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
        auto* card=hardware.find("sampler");require(card&&card->isShowing(),"the Agate card shows in the rack");
        for(const char* id:{"rate","t_bias","jitter","deja_vu","length","spread","x_bias","steps","t_model","t_range","t_deja_vu","x_deja_vu",
                            "x_mode","x_range","x_external","scale","gate_length","gate_random","y_rate","y_spread","y_bias","y_steps","reset_mode"})
            require(card->control(id)&&card->control(id)->isVisible(),std::string("control on the card: ")+id);
        rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("agate-card.png");
        setView("panel",false);resized();capture("agate-panel.png");
        require(directory.getChildFile("agate-check.txt").replaceWithText(
            "PASS: Agate factory patches 70 and 71 sound; the card shows all 23 controls, including the settings the hardware hides behind button holds. "
            "Clock rate, external clock lock, ranges, scale quantisation, deja vu loops and callback independence: tests/marbles_checks.h.\n"+levels),"receipt");
    }
    // Request 324: playable patches after the Prophet-5's factory programmes, measured before failing.
    void classicPatchChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Classic patches: "+why);};
        std::string levels,failed;
        for(int which=97;which<=102;++which){
            auto shipped=factoryDocument(which,RackDocument{}.gain);prepareSamples(shipped);
            const auto heard=rollListen(shipped);
            if(const auto* f=factoryPreset(which))shipped.info=f->info;
            levels+=shipped.info.name+": rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"\n";
            std::printf("%s: rms %.4f peak %.4f\n",shipped.info.name.c_str(),heard.rms,heard.peak);
            if(!(heard.finite&&heard.rms>std::pow(10.0,-40/20.0)&&heard.peak<.99f))failed+=shipped.info.name+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"; ";
        }
        require(failed.empty(),"patches sound from the keyboard without clipping: "+failed);
        require(directory.getChildFile("classic-patches-check.txt").replaceWithText("PASS: Prophet patches 97-102 sound from the keyboard without clipping.\n"+levels),"receipt");
    }
    // Request 305: example patches for the macro oscillator (Braids) and for modules that had none.
    // Request 306: ported modules show the design they follow.
    void examplePatchChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Example patches: "+why);};
        std::string levels,failed;
        for(int which=84;which<=96;++which){
            auto shipped=factoryDocument(which,RackDocument{}.gain);prepareSamples(shipped);
            const auto heard=rollListen(shipped);
            if(const auto* f=factoryPreset(which))shipped.info=f->info;
            levels+=shipped.info.name+": rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"\n";
            std::printf("%s: rms %.4f peak %.4f\n",shipped.info.name.c_str(),heard.rms,heard.peak);
            if(!(heard.finite&&heard.rms>std::pow(10.0,-40/20.0)&&heard.peak<.99f))failed+=shipped.info.name+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"; ";
        }
        require(failed.empty(),"factory patches sound without clipping: "+failed);
        ModulePanel probe("all");Values values;probe.instance="probe";probe.show("osc.skein",values,{});
        require(probe.choice.getText()==String::fromUTF8("Macro oscillator  \xc2\xb7  after Braids"),"the card names the design it follows: "+probe.choice.getText().toStdString());
        require(directory.getChildFile("example-patches-check.txt").replaceWithText(
            "PASS: example patches 84-96 sound without clipping; the macro oscillator card reads \"Macro oscillator \xc2\xb7 after Braids\".\n"+levels),"receipt");
    }
    // Request 299: Skein, the open Braids macro oscillator.
    void skeinChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Skein: "+why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"sample worker timed out");};
        auto capture=[&](const String& name){FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"capture "+name.toStdString());};
        std::string levels;
        for(int which:{82,83}){
            auto shipped=factoryDocument(which,RackDocument{}.gain);prepareSamples(shipped);
            const auto heard=rollListen(shipped);
            if(const auto* f=factoryPreset(which))shipped.info=f->info;
            levels+=shipped.info.name+": rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"\n";
            std::printf("%s: rms %.4f peak %.4f\n",shipped.info.name.c_str(),heard.rms,heard.peak);
            require(heard.finite&&heard.rms>std::pow(10.0,-40/20.0)&&heard.peak<.99f,"factory patch sounds: "+shipped.info.name+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak));
        }
        require(loadFactory(82),"open Sync bass");drain();
        focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
        auto* card=hardware.find("bass");require(card&&card->isShowing(),"the Skein card shows in the rack");
        for(const auto& p:panel("osc.skein").parameters)require(card->control(p.id)&&card->control(p.id)->isVisible(),"control on the card: "+p.id);
        rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("skein-card.png");
        setView("panel",false);resized();capture("skein-panel.png");
        require(directory.getChildFile("skein-check.txt").replaceWithText(
            "PASS: Skein factory patches 82 and 83 sound; the card shows all 26 controls, including the settings the hardware keeps in its menu. "
            "Models, pitch, quantizer, rate reduction, envelope, triggers and callback independence: tests/skein_checks.h.\n"+levels),"receipt");
    }
    // Request 268: Twill, the open Warps meta-modulator.
    void warpsChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Twill: "+why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"sample worker timed out");};
        auto capture=[&](const String& name){FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"capture "+name.toStdString());};
        std::string levels;
        for(int which:{68,69}){
            auto shipped=factoryDocument(which,RackDocument{}.gain);prepareSamples(shipped);
            const auto heard=rollListen(shipped);
            if(const auto* f=factoryPreset(which))shipped.info=f->info;
            levels+=shipped.info.name+": rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"\n";
            std::printf("%s: rms %.4f peak %.4f\n",shipped.info.name.c_str(),heard.rms,heard.peak);
            require(heard.finite&&heard.rms>std::pow(10.0,-40/20.0)&&heard.peak<.99f,"factory patch sounds: "+shipped.info.name+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak));
        }
        require(loadFactory(68),"open Ring-mod percussion");drain();
        focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
        auto* card=hardware.find("modulator");require(card&&card->isShowing(),"the Twill card shows in the rack");
        for(const char* id:{"algorithm","timbre","level1","level2","oscillator","mode"})require(card->control(id)&&card->control(id)->isVisible(),std::string("control on the card: ")+id);
        rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("twill-card.png");
        setView("panel",false);resized();capture("twill-panel.png");
        require(directory.getChildFile("twill-check.txt").replaceWithText(
            "PASS: Twill factory patches 68 and 69 sound; the card shows Algorithm, Timbre, both levels, the oscillator and the mode. "
            "Ring modulation, crossfade, internal oscillator, frequency shifter and vocoder: tests/warps_checks.h.\n"+levels),"receipt");
    }
    // Requests 253-254: Murmur, the open Ensemble Oscillator with its FM voice section.
    void murmurChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Murmur: "+why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"sample worker timed out");};
        auto capture=[&](const String& name){FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"capture "+name.toStdString());};
        std::string levels;
        for(int which:{64,65}){
            auto shipped=factoryDocument(which,RackDocument{}.gain);prepareSamples(shipped);
            const auto heard=rollListen(shipped);
            if(const auto* f=factoryPreset(which))shipped.info=f->info;
            levels+=shipped.info.name+": rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"\n";
            std::printf("%s: rms %.4f peak %.4f\n",shipped.info.name.c_str(),heard.rms,heard.peak);
            require(heard.finite&&heard.rms>std::pow(10.0,-40/20.0)&&heard.peak<.99f,"factory patch sounds: "+shipped.info.name+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak));
        }
        require(loadFactory(64),"open Hypnotic FM bass");drain();
        focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
        auto* card=hardware.find("bass");require(card&&card->isShowing(),"the Murmur card shows in the rack");
        for(const char* id:{"root","cross_fm","warp","knock_fm","lfo1_rate","glide"})require(card->control(id)&&card->control(id)->isVisible(),std::string("control on the card: ")+id);
        rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("murmur-card.png");
        setSize(1120,800);resized();rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("murmur-card-minimum.png");setSize(1440,940);resized();
        setView("panel",false);resized();capture("murmur-panel.png");
        require(directory.getChildFile("murmur-check.txt").replaceWithText(
            "PASS: Murmur factory patches 64 and 65 sound; the card shows the hardware controls and the voice section (knock, movement, glide); "
            "normal, minimum and panel captures. Engine laws, notes, knock brightness, glide, drone and graph: tests/murmur_checks.h.\n"+levels),"receipt");
    }
    // Request 245: Carillon, the open SMR design. Firmware fidelity is tools/compare_smr_firmware.py.
    void carillonChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Carillon: "+why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"sample worker timed out");};
        auto capture=[&](const String& name){FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"capture "+name.toStdString());};
        std::string levels;
        for(int which:{62,63}){
            auto shipped=factoryDocument(which,RackDocument{}.gain);prepareSamples(shipped);
            const auto heard=rollListen(shipped);
            if(const auto* f=factoryPreset(which))shipped.info=f->info;
            levels+=shipped.info.name+": rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak)+"\n";
            std::printf("%s: rms %.4f peak %.4f\n",shipped.info.name.c_str(),heard.rms,heard.peak);
            require(heard.finite&&heard.rms>std::pow(10.0,-40/20.0)&&heard.peak<.99f,"factory patch sounds: "+shipped.info.name+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak));
        }
        require(loadFactory(62),"open Struck chords");drain();
        focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
        auto* card=hardware.find("bells");require(card&&card->isShowing()&&card->isCarillon(),"the Carillon card shows in the rack");
        require(card->carRing.isVisible()&&card->carRotCW.isVisible()&&card->carLock[5].isVisible(),"ring, rotation and lock buttons are on the card");
        for(const char* hidden:{"position","forbidden","lock1","qhold1"})if(auto* c=card->control(hidden))require(!c->isVisible(),std::string("gesture state stays hidden: ")+hidden);
        const float start=card->tapeValue("position");
        card->carRotCW.onClick();require(std::abs(card->tapeValue("position")-std::fmod(start+1.f,20.f))<1e-4f,"Rotate > steps the rotation control");
        card->carRotCCW.onClick();require(std::abs(card->tapeValue("position")-start)<1e-4f,"Rotate < steps back");
        card->carLock[0].onClick();require(card->tapeValue("lock1")>=.5f,"Lock 1 toggles channel 1's lock");card->carLock[0].onClick();
        const int note=card->carControls?card->carControls->display[0].load()&31:-1;
        require(note>=0&&note<20,"channel 1 publishes its note");
        card->carForbid[0].onClick();require(int(std::lround(card->tapeValue("forbidden")))==(1<<note),"Forbid 1 blocks channel 1's note");
        card->tickMovement();require(card->carForbid[0].glow>0,"the Forbid light shows the blocked note");
        card->carClear.onClick();require(card->tapeValue("forbidden")==0,"Clear allows every note again");
        card->carQ[2].onClick();require(card->tapeValue("qlock3")>=.5f&&std::abs(card->tapeValue("qhold3")-card->tapeValue("res"))<1e-4f,"Q 3 locks channel 3 at the current Res");
        card->carQ[2].onClick();
        rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("carillon-card.png");
        setSize(1120,800);resized();rackView.setViewPosition(0,std::max(0,card->getY()-8));capture("carillon-card-minimum.png");setSize(1440,940);resized();
        setView("panel",false);resized();capture("carillon-panel.png");
        require(directory.getChildFile("carillon-check.txt").replaceWithText(
            "PASS: Carillon factory patches 62 and 63 sound; the card shows the ring and the rotation, scale, lock, Q-lock and forbid buttons, "
            "with gesture state hidden; Rotate, Lock, Forbid, Clear and Q-lock write their controls; normal, minimum and panel captures. "
            "Firmware fidelity: tools/compare_smr_firmware.py (all seven scenarios identical).\n"+levels),"receipt");
    }
    // Requests 231–232: Optidrummer in the app, and the header shortcuts to its window and the sequencer's.
    void optidrummerChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Optidrummer: "+why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"sample worker timed out");};
        auto snap=[&](Component& c,const String& name){
            FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds()),stream),"capture "+name.toStdString());
        };
        // Start cold. The browser builds sampled drum kits on SampleLoader's
        // worker, whose macOS stack is much smaller than the main thread's.
        for(int index:{66,67,66}){
            const auto key="factory:"+std::to_string(index);
            const auto* entry=browser.entry(key);
            require(entry!=nullptr,"sampled drum preset in browser");
            loadPreset(*entry);
            require(loading,"browser queues a sampled drum preset on its worker");
            drain();
            require(presetKey==key && handles.count("drums") && handles.at("drums")->drum,"worker installed the selected drum kit");
            require(document.samples.size()==2 && document.samples.begin()->second.data && document.samples.rbegin()->second.data,"both stroke recordings loaded");
            const auto& parts=document.graph.nodes.front().drum->parts;
            require(parts[0].lanes[0]==parts[1].lanes[0],"sampled kit preserves bass anchor");
            auto heard=rollListen(document,2.);
            require(heard.finite && heard.peak>.01 && heard.peak<1,"loaded drum preset renders with headroom");
        }
        require(loadFactory(55),"open the Organic drift starter");drain();
        auto* card=hardware.find("drums");
        require(card&&card->drum&&handles.at("drums")&&handles.at("drums")->drum,"the card has a launcher and the node an exchange");
        require(drumWindowButton.isEnabled()&&!seqWindowButton.isEnabled(),"only the Drums shortcut is enabled without a sequencer");
        drumWindowButton.onClick();
        require(card->drum->isEditorOpen(),"the Drums shortcut opens the editor");
        auto* view=card->drum->openEditor();   // already open: returns the editor and keeps it visible
        require(view!=nullptr,"editor instance");
        {
            const auto original=view->data();
            require(view->createVariation(drum::Variation::GhostAnswers),"write ghost answers to a new part");
            require(view->data().parts.back().lanes[0]==original.parts.front().lanes[0],"variation preserves doum");
            require(view->data().parts.back().name=="Ghost answers" && view->data().parts.size()==original.parts.size()+1,"new part selected");
            view->undo();require(view->data()==original && view->editingPart()==0,"undo restores original arrangement and editing position");
        }
        int sampled=0;
        if(auto bank=drumSample("HDrumL_Hit_v2_rr1_Sum.wav"))sampled=int(bank->frames());
        snap(*view,"optidrummer-editor.png");
        view->setSize(1180,760);snap(*view,"optidrummer-editor-minimum.png");view->setSize(1280,860);
        snap(*card,"optidrummer-card.png");
        {
            RollSettings settings;settings.controlsMin=settings.controlsMax=6;settings.families[kSequencers].chance=100;
            auto original=rackJSON(document);
            const auto old=document.graph.nodes.front().drum;
            const auto result=rollForCheck(Roll::module,"drums",settings);
            require(rollUndo.has_value() && document.graph.nodes.front().drum!=old,"module die rolls the arrangement: "+result.toStdString());
            const auto& rolled=*document.graph.nodes.front().drum;
            require(handles.at("drums")->drum->consume()==rolled,"rolled arrangement reached the audio engine");
            require(rolled.parts.front().lanes[0]==old->parts.front().lanes[0],"organic bass anchor preserved");
            require(*readRack(rackJSON(document)).graph.nodes.front().drum==rolled,"rolled hits survive recall");
            undoRoll();
            require(JSON::toString(rackJSON(document))==JSON::toString(original),"Undo restores the exact pre-roll kit");
            const auto restored=document.graph.nodes.front().drum;
            settings.families[kSequencers].included=false;
            PatchVariation g(255);auto sound=document;
            g.apply(sound,Roll::module,"drums",settings,registry);
            require(sound.graph.nodes.front().drum==restored,"sound-only roll preserves hits");
            settings.families[kSources].included=false;auto excluded=document;
            bool refused=false;
            try{g.apply(excluded,Roll::patch,"",settings,registry);}catch(const std::invalid_argument&){refused=true;}
            require(refused && JSON::toString(rackJSON(excluded))==JSON::toString(original),"Sources off excludes Optidrummer");
            settings.families[kSources].included=true;settings.families[kResonators].included=false;
            settings.modulesMin=settings.modulesMax=1;
            bool found=false;
            for(int i=0;i<128 && !found;++i){
                std::string summary;auto generated=g.generate(settings,registry,summary);
                if(generated.graph.nodes.front().type!="drum.machine")continue;
                found=true;
                require(hasClockedPattern(generated) && generated.info.category=="Drums","generated drum kit uses clock preview");
                auto take=rollListen(generated);
                require(take.finite && take.rms>.005,"generated drum pattern produces audio");
            }
            require(found,"generator can draw Optidrummer");
        }
        // Step edits reach the patch, undo restores it, and the text survives a save.
        const auto before=*document.graph.nodes.front().drum;
        const bool wasOn=before.parts[0].lanes[0].steps[1].on();
        view->toggleStep(0,1);
        const auto& after=*document.graph.nodes.front().drum;
        require(after.parts[0].lanes[0].steps[1].on()!=wasOn&&presetDirty,"a step click edits the saved pattern");
        const auto recalled=readRack(rackJSON(document));
        require(recalled.graph.nodes.front().drum&&*recalled.graph.nodes.front().drum==after,"patterns survive save and load");
        view->undo();
        require(*document.graph.nodes.front().drum==before,"undo restores the pattern");
        // The patch plays offline with the transport, in stereo.
        {
            Runtime offline(document.graph);offline.clock.tempo(document.tempo);offline.clock.play(true);
            std::vector<float> l(48000*2),r(l.size());
            for(size_t p=0;p<l.size();p+=480)offline.render(l.data()+p,r.data()+p,480,Note{});
            double e=0;for(size_t i=0;i<l.size();++i){require(std::isfinite(l[i])&&std::isfinite(r[i]),"finite audio");e+=double(l[i])*l[i]+double(r[i])*r[i];}
            require(e>1.0,"the starter is audible");
        }
        // Request 244: the named factory example is exactly reproducible through the hit controls.
        require(loadFactory(61),"open Fourth-cycle rim");drain();
        card=hardware.find("drums");view=card->drum->openEditor();
        auto arrangement=[&]()->const drum::Arrangement&{return *document.graph.nodes.front().drum;};
        const auto example=arrangement();
        require(rollListen(document).rms>.001,"rolls measure the running drum transport");
        view->inspectHit(2,14);
        require(example==arrangement(),"inspecting an existing hit preserves the pattern");
        auto field=[&](const String& id)->Slider&{
            for(auto* c:view->getChildren())if(auto* s=dynamic_cast<Slider*>(c->findChildWithID(id)))return *s;
            throw std::runtime_error("Missing hit control "+id.toStdString());};
        const auto& answer=example.parts[0].lanes[2].steps[14];
        require(answer.every==4&&answer.of==4&&answer.lastRepeatSend&&answer.ratchet==2,"fourth-cycle rim example");
        field("PROBABILITY %").setValue(56,sendNotificationSync);
        require(std::abs(arrangement().parts[0].lanes[2].steps[14].probability-.56f)<.001f &&
                arrangement().parts[0].lanes[0]==before.parts[0].lanes[0],"editing the rim preserves the doum");
        view->undo();require(example==arrangement(),"undo restores the exact rim step");
        view->toggleStep(2,14);
        require(arrangement().parts[0].lanes[2].steps[14].muted,"mute retains the programmed step");
        require(*readRack(rackJSON(document)).graph.nodes[0].drum==arrangement(),"muted locks and conditional throw survive save/load");
        view->toggleStep(2,14);require(example==arrangement(),"unmuting restores all hit settings");
        snap(*view,"optidrummer-hit-editor.png");
        view->setSize(1180,760);snap(*view,"optidrummer-hit-minimum.png");view->setSize(1280,860);
        // Render the same saved phrase twice. The only difference is the final repeat's added send.
        {
            std::vector<float> reference; const int frames=540000;
            for(bool wet:{false,true}){
                auto doc=readRack(rackJSON(document));
                auto data=std::make_shared<drum::Arrangement>(*doc.graph.nodes[0].drum);
                if(!wet)data->parts[0].lanes[2].steps[14].send=0;
                doc.graph.nodes[0].drum=data;
                Runtime runtime(doc.graph);runtime.clock.tempo(doc.tempo);runtime.clock.play(true);
                AudioBuffer<float> audio(2,frames);
                for(int pos=0;pos<frames;pos+=480)
                    runtime.render(audio.getWritePointer(0,pos),audio.getWritePointer(1,pos),std::min(480,frames-pos),Note{});
                audio.applyGain(doc.gain);
                if(!wet)reference.assign(audio.getReadPointer(0),audio.getReadPointer(0)+frames);
                else{
                    const auto* l=audio.getReadPointer(0);
                    require(std::equal(reference.begin(),reference.begin()+491250,l),"earlier cycles and dry anchor are identical");
                    double diff=0;for(int i=491250;i<frames;++i)diff+=std::pow(double(l[i]-reference[size_t(i)]),2);
                    require(diff>.0001,"the final repeat produces an audible return");
                }
                auto file=directory.getChildFile(wet?"Fourth-cycle rim - throw.wav":"Fourth-cycle rim - dry.wav");
                auto stream=file.createOutputStream();require(bool(stream),"create audition");
                stream->setPosition(0);stream->truncate();
                WavAudioFormat fmt;std::unique_ptr<AudioFormatWriter> w(fmt.createWriterFor(stream.get(),48000,2,24,{},0));require(bool(w),"audition writer");stream.release();
                require(w->writeFromAudioSampleBuffer(audio,0,frames),"write rim audition");
            }
        }
        // Repeat the player gesture after the undo stack is full. Ka is a stochastic ghost-hand role.
        view->setHitMode(false); view->selectPart(1);
        for(int i=0;i<66;++i)view->toggleStep(3,1);
        auto roleLane=[&]{return arrangement().parts[1].lanes[3];};
        const auto originalRole=roleLane();
        TextButton* rollHits=nullptr;
        for(auto* child:view->getChildren())
            if(auto* b=dynamic_cast<TextButton*>(child);b&&b->getButtonText()=="Roll role hits")rollHits=b;
        require(rollHits&&rollHits->isEnabled(),"roll role hits is available for Ka");
        rollHits->onClick();const auto firstRoll=roleLane();
        rollHits->onClick();const auto secondRoll=roleLane();
        require(firstRoll.steps!=secondRoll.steps,"independent ghost rolls at full undo depth");
        auto preserved=secondRoll;preserved.steps=originalRole.steps;
        require(preserved==originalRole,"hits-only roll keeps timing and evolution");
        view->undo();require(roleLane()==firstRoll,"undo restores the exact preceding roll");
        // A kit change rebuilds the node with that kit's patterns and keeps the window open.
        require(changeDrumKit("drums",5),"change to Teentaal");
        card=hardware.find("drums");
        int kit=-1;for(const auto& p:document.graph.nodes.front().parameters)if(p.first=="kit")kit=int(p.second);
        require(kit==5&&*document.graph.nodes.front().drum==*drumFactoryArrangement(5),"the kit change loads the kit's patterns");
        require(card&&card->drum&&card->drum->isEditorOpen(),"the editor stays open across the kit change");
        if(auto* v=card->drum->openEditor())snap(*v,"optidrummer-editor-teentaal.png");
        card->drum->openEditor(false);   // close before the next fixture
        // With a sequencer patch, the Sequencer shortcut opens its window instead.
        require(loadFactory(13),"open a performance starter");drain();
        require(seqWindowButton.isEnabled()&&!drumWindowButton.isEnabled(),"only the Sequencer shortcut is enabled");
        seqWindowButton.onClick();
        auto* seq=hardware.find("sequence");
        require(seq&&seq->sequencerWindowOpen(),"the Sequencer shortcut opens the sequencer window");
        if(seq&&seq->performance)seq->performance->openEditor(false);
        require(directory.getChildFile("optidrummer-check.txt").replaceWithText(
            "PASS: Organic drift starter with launcher and exchange; Drums shortcut opens the editor; captures at 1280 x 860 and 1180 x 760 and of the card; "
            "a step click edits the saved pattern, survives save and load, and undo restores it; the starter plays offline in stereo; "
            "Fourth-cycle rim inspector, probability, mute, exact recall and Undo, four-cycle dry/throw comparison, independent role rolls after 64 edits; "
            "a kit change loads Teentaal and its patterns with the window kept open; the Sequencer shortcut opens a performance sequencer. "
            "Bundled sample check: "+String(sampled>0?"factory samples found":"factory samples NOT found")+" in "+String(drumSampleFolder())+".\n"),"receipt");
    }
    // Requests 240–241: Multi is an option; multis save in their own dialog and list separately.
    void multiChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Multis: "+why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"sample worker timed out");};
        auto snap=[&](Component& c,const String& name){FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds()),stream),"capture "+name.toStdString());};
        require(!multiMode&&!layerButtons[0].isVisible()&&!mixButton.isVisible()&&player.selectedOnly.load(),"Multi is off by default: no layers or Mix, one patch plays");
        showSaveForm();require(browser.isVisible()&&!browser.showingMultis()&&multiSaveDialog()==nullptr,"with Multi off, Save saves a patch");showBrowser(false);
        setMultiMode(true);
        require(multiButton.getToggleState()&&layerButtons[0].isVisible()&&mixButton.isVisible()&&!player.selectedOnly.load(),"Multi on shows the layers and Mix and plays every layer");
        require(loadFactory(1),"A: modal percussion");drain();
        selectLayer(1);require(loadFactory(56),"B: Psychedelic 126");drain();selectLayer(0);
        showSaveForm();
        auto* d=multiSaveDialog();
        require(d!=nullptr&&!browser.isVisible(),"with Multi on, Save opens the Save multi dialog");
        d->typeTags("drum-ma");const auto s=d->suggestions();
        require(!s.empty()&&s.front()=="drum-machine","the multi dialog completes tags too");
        d->setFields("Multi check","Drums","techno, layered","Modal percussion over Psychedelic 126.");
        snap(*d,"multi-save-dialog.png");
        const auto result=d->attempt(true);
        if(multiDialog){multiDialog->setVisible(false);delete multiDialog.getComponent();}
        const auto file=browser.libraryFolder().getChildFile("Multis").getChildFile("Multi check.optisynthset");
        require(file.existsAsFile(),"the multi is saved in Presets/Multis ("+result+")");
        browser.rescan();
        const PresetEntry* found=nullptr;for(const auto& e:browser.allEntries())if(e.multi&&e.info.name=="Multi check")found=&e;
        require(found&&found->info.category=="Drums"&&String(found->layers).contains("B Optidrummer / Psychedelic 126"),"the multi is listed with its layers");
        const auto entry=*found;found=nullptr;   // copy now: opening the browser rescans its list
        {PresetFilter f;int n=0;for(const auto& e:browser.allEntries())n+=presetMatches(e,f,{})&&e.multi?1:0;require(n==0,"the patch list never shows multis");}
        {PresetFilter f;f.multis=true;int n=0,patches=0;for(const auto& e:browser.allEntries())if(presetMatches(e,f,{})){++n;patches+=e.multi?0:1;}
         require(n>=1&&patches==0,"the Multis list shows only multis");}
        showBrowser(true);browser.showKind(true);
        require(browser.visibleCount()==1&&!browser.isSaving(),"the Multis tab lists only the multi, with no stale save form");
        showBrowser(false);
        showBrowser(true);browser.showKind(true);snap(browser,"multi-list.png");showBrowser(false);
        {   // Request 242: editing a multi, the browser opens on Patches and loads into the edited layer.
            browser.showKind(true);selectLayer(2);showBrowser(true);
            require(!browser.showingMultis()&&browser.loadText()=="Load into C","with Multi on the browser opens on Patches, loading into layer C");
            require(browser.suggestionsHidden(),"no stray tag suggestions without a form");
            snap(browser,"multi-browse-patches.png");
            showBrowser(false);selectLayer(0);
            browser.showKind(false);stepPreset(1);drain();
            require(multiMode&&multiInfo.name=="Multi check"&&!browser.showingMultis(),"the header arrows step through multis without changing the browser tab");
        }
        clearLayer(1);require(!player.mix(1).loaded,"clear B");
        loadPreset(entry);drain();
        require(layers[1].used&&layers[1].document.info.name=="Optidrummer / Psychedelic 126"&&player.mix(1).loaded,"loading the multi restores every layer");
        require(presetDisplay.title=="Multi check"&&presetDisplay.detail.startsWith("Multi"),"the header names the multi");
        setMultiMode(false);
        require(!layerButtons[1].isVisible()&&player.selectedOnly.load()&&layers[1].used,"Multi off hides the layers and plays one patch; the others are kept");
        setMultiMode(true);require(layerButtons[1].isVisible()&&layers[1].used,"Multi on brings the layers back");
        loadPreset(entry);drain();   // load once more with Multi off to check it switches on
        file.deleteFile();browser.rescan();
        for(int i=1;i<Player::layerCount;++i)clearLayer(i);
        setMultiMode(false);showBrowser(false);
        require(directory.getChildFile("multis-check.txt").replaceWithText(
            "PASS: Multi is an option (off: no layers or Mix, one patch plays, Save saves a patch; on: layers and Mix, every layer plays); "
            "with Multi on Save opens the separate Save multi dialog (tags complete there too); the multi is saved to Presets/Multis and listed with its layers; "
            "the patch list never shows multis and the Multis list shows only multis; loading a multi restores every layer and names it in the header; "
            "Multi off keeps the other layers for when it is on again; with Multi on the browser opens on Patches and loads into the edited layer (request 242); "
            "the header arrows step through multis without changing the browser tab.\n"),"receipt");
    }
    // Request 236: preset backups.
    void presetBackupChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Preset backups: "+why);};
        const auto root=presetBackupRoot();
        require(root!=File()&&presetBackupDay().isDirectory(),"today's backup exists from startup");
        require(loadFactory(1),"fixture");
        auto save=[&](const char* notes){showSaveForm();browser.setFormFields("Backup check","Percussion","modal",notes);browser.saveFromForm(true);};
        save("First version.");
        const auto file=presetFileFor(browser.userFolder(),"Backup check");
        require(file.existsAsFile(),"the preset is saved");
        const auto relative=file.getRelativePathFrom(browser.libraryFolder());
        require(presetBackupDay().getChildFile(relative).existsAsFile(),"the saved preset joins today's backup");
        const auto first=file.loadFileAsString();
        save("Second version.");
        bool kept=false;
        for(const auto& f:root.getChildFile("Replaced").findChildFiles(File::findFiles,false,"Backup check*"))kept|=f.loadFileAsString()==first;
        require(kept&&file.loadFileAsString()!=first,"replacing a preset keeps the previous version");
        for(int i=0;i<35;++i)root.getChildFile("2019-"+String(i<31?1:2).paddedLeft('0',2)+"-"+String(i<31?i+1:i-30).paddedLeft('0',2)).createDirectory();
        root.getChildFile("Notes").createDirectory();
        const auto now=backupPresetLibrary(true);
        require(now.isDirectory()&&now.getChildFile(relative).existsAsFile(),"Back up now copies the library");
        int dated=0;for(const auto& d:root.findChildFiles(File::findDirectories,false))dated+=d.getFileName().startsWith("20");
        require(dated==30&&root.getChildFile("Notes").isDirectory()&&presetBackupDay().isDirectory(),"the 30 newest dated backups are kept and nothing else is touched");
        for(const auto& f:browser.libraryFolder().findChildFiles(File::findFiles,true,"Backup check*"))f.deleteFile();
        browser.rescan();showBrowser(false);
        require(directory.getChildFile("preset-backups-check.txt").replaceWithText(
            "PASS: a dated backup is made at startup; a saved preset joins today's backup; replacing it keeps the previous version in Replaced; "
            "Back up now copies the library into a time-stamped folder; the 30 newest dated folders are kept and other folders are left alone.\n"),"receipt");
    }
    // Request 235: new categories, and tags that complete as you type.
    void categoryTagChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Categories and tags: "+why);};
        require(loadFactory(55),"open a fixture");
        showSaveForm();
        browser.typeTags("drum-ma");
        auto s=browser.tagSuggestions();
        require(!s.empty()&&s.front()=="drum-machine","typing suggests a tag already in use");
        require(browser.acceptTagSuggestion(0),"a suggestion completes the word");
        browser.typeTags("drum-machine, poly");
        s=browser.tagSuggestions();
        require(!s.empty()&&std::find(s.begin(),s.end(),"polyrhythm")!=s.end()&&std::find(s.begin(),s.end(),"drum-machine")==s.end(),
                "suggestions follow the last word and skip tags already listed");
        {FileOutputStream stream(directory.getChildFile("preset-save-tags.png"));stream.setPosition(0);stream.truncate();
         require(PNGImageFormat().writeImageToStream(browser.createComponentSnapshot(browser.getLocalBounds()),stream),"save form capture");}
        browser.setFormFields("Category check","Field recordings","drum-machine, texture","Saved by the native check.");
        const auto result=browser.saveFromForm(true);
        browser.rescan();
        const auto c=browser.categoryChoices();
        require(std::find(c.begin(),c.end(),"Field recordings")!=c.end(),"a new category is offered once a preset uses it ("+result+")");
        // Request 237: module names belong in the details; tags describe the sound.
        const auto* frame=browser.entry("factory:28");
        require(frame&&frame->info.tags==std::vector<std::string>{"multisample","physical-model","hand-percussion"}&&String(frame->modules).contains("Frame drum"),
                "Frame drum / Skin and rim: descriptive tags, with its modules in the details");
        {PresetFilter f;f.search="optidrummer";int n=0;for(const auto& e:browser.allEntries())n+=presetMatches(e,f,{})?1:0;
         require(n>=6,"searching a module name finds its presets through the module list");}
        for(const auto& e:browser.allEntries())if(e.factory())
            for(const auto& m:StringArray::fromTokens(String(e.modules),",",""))
                require(std::find(e.info.tags.begin(),e.info.tags.end(),normaliseTag(m.trim().toStdString()))==e.info.tags.end(),
                        "factory tag repeats a module name: "+e.info.name+" / "+m.trim().toStdString());
        // Remove the fixture so later checks see the library as they left it.
        for(const auto& f:browser.libraryFolder().findChildFiles(File::findFiles,true,"Category check*"))f.deleteFile();
        browser.rescan();
        showBrowser(false);
        require(directory.getChildFile("categories-tags-check.txt").replaceWithText(
            "PASS: tags suggest known words while typing (drum-ma -> drum-machine), a suggestion completes the word, suggestions skip listed tags; "
            "a preset saved with a new category puts that category in the save form's list; "
            "Frame drum / Skin and rim has descriptive tags and lists its modules; module names are searchable; no factory tag repeats one of its modules.\n"),"receipt");
    }
    // Request 234: layers A–D play together, with a mixer and sets.
    void layerChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error("Layers: "+why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"sample worker timed out");};
        {
            require(loadFactory(15),"open an analog two-oscillator patch");drain();
            const auto chorusOut=type("fx.chorus").outputs.front();
            applySocketChoice("chorus",chorusOut,true,2,{});drain();
            require(document.graph.outputs.size()==2 && document.graph.outputs.back().trim==0,"extra output joins silently");
            applySocketChoice("chorus",chorusOut,true,3,{});drain();
            require(document.graph.outputs.size()==1 && document.graph.outputs.front().node=="reverb","removing a tap keeps the final return");
            auto roundtrip=document;
            for(auto& n:roundtrip.graph.nodes)if(isAudioMixer(n.type))n.inputTrims={.3f,.7f};
            roundtrip.graph.outputs.front().trim=.65f;
            auto decoded=readRack(rackJSON(roundtrip));
            require(decoded.graph.outputs.front().trim==.65f && std::any_of(decoded.graph.nodes.begin(),decoded.graph.nodes.end(),
                [](const NodeSpec& n){return isAudioMixer(n.type) && n.inputTrims[0]==.3f && n.inputTrims[1]==.7f;}),"output mixer trim recall");
            outputMixButton.onClick();
            auto* box=outputMixBox.getComponent();
            auto* mixer=box?dynamic_cast<optiui::OutputMixer*>(box->getChildComponent(0)):nullptr;
            require(mixer!=nullptr,"output mixer opens in single-patch mode");
            std::function<Component*(Component&,const String&)> find=[&](Component& parent,const String& name)->Component*{
                for(auto* child:parent.getChildren()){
                    if(child->getComponentID()==name)return child;
                    if(auto* nested=find(*child,name))return nested;
                }
                return nullptr;
            };
            auto* feed=dynamic_cast<Slider*>(find(*mixer,"input/osc_mix/0/level"));
            auto* solo=dynamic_cast<TextButton*>(find(*mixer,"input/osc_mix/1/solo"));
            auto* tap=dynamic_cast<ComboBox*>(find(*mixer,"listen"));
            require(feed,"physical source A fader");
            require(solo,"physical source B solo");
            require(tap && tap->getNumItems()>2,"connected stages available to listen after");
            feed->setValue(-6,sendNotificationSync);const float trim=handles.at("osc_mix")->inputTrims[0].load();
            require(std::abs(trim-.5012f)<.001f,"live source trim in dB");
            solo->onClick();require(handles.at("osc_mix")->inputTrims[0]==0,"solo isolates the other input");
            require(solo->getToggleState(),"solo button reports its latched state");
            {
                FileOutputStream stream(directory.getChildFile("output-mixer-solo.png"));stream.setPosition(0);stream.truncate();
                require(PNGImageFormat().writeImageToStream(mixer->createComponentSnapshot(mixer->getLocalBounds()),stream),"solo on beside solo off capture");
            }
            require(nodeParameter(document.graph,"osc_mix","gain_a",0)>.6f,"creative mix gain preserved");
            tap->setSelectedId(2,sendNotificationSync);require(routeHandles->listenPoint==0,"listen to a running stage");
            solo->onClick();tap->setSelectedId(1,sendNotificationSync);mixer->stopListening();
            require(handles.at("osc_mix")->inputTrims[0]==trim && routeHandles->listenPoint==-1,"ending audition restores the balance");
            FileOutputStream stream(directory.getChildFile("output-mixer.png"));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(mixer->createComponentSnapshot(mixer->getLocalBounds()),stream),"output mixer capture");
            box->setVisible(false);box->dismiss();
        }
        {
            auto rack=factoryDocument(41,.25f);
            require(commit(std::move(rack),"granular"),"load modulated Mala");drain();
            const auto unrelated=std::count_if(document.graph.modulations.begin(),document.graph.modulations.end(),
                [](const auto& m){return m.destination.node!="granular";});
            require(unrelated>0,"fixture has unrelated modulation");
            const auto expectedInput=std::find_if(document.graph.connections.begin(),document.graph.connections.end(),
                [](const auto& c){return c.destination.node=="granular" && c.destination.port=="in";});
            require(expectedInput!=document.graph.connections.end(),"fixture has a stereo input");
            const auto upstream=expectedInput->source;
            editor.select("resonator.carillon");editor.choice.onChange();drain();
            require(modelOf("granular")=="resonator.carillon" && hardware.find("granular")->isCarillon() && handles.at("granular"),"device dropdown installed Carillon");
            require(document.graph.outputs.front().node=="granular" && document.graph.outputs.front().port=="out" &&
                std::any_of(document.graph.connections.begin(),document.graph.connections.end(),[&](const auto& c){
                    return c.destination.node=="granular" && c.destination.port=="in" && c.source.node==upstream.node && c.source.port==upstream.port;
                }),"replacement retained the stereo path");
            require(int(document.graph.modulations.size())==unrelated && status.getText().contains("removed"),"replacement reported and dropped incompatible assignments");
            auto recalled=readRack(rackJSON(document));
            const auto heard=rollListen(recalled);
            require(recalled.graph.outputs.front().node=="granular" && heard.finite && heard.rms>.0001,"recalled replacement produces finite audible output");
            require(directory.getChildFile("device-replacement-check.txt").replaceWithText(
                "Passed Mala to Carillon from the device dropdown. Connected stereo input and output survived, as did unrelated modulation. "
                "Removed unavailable movement and gate targets. Recalled output RMS "+String(heard.rms,5)+"."),"replacement receipt");
        }
        setMultiMode(true);   // request 241: layers live in Multi mode
        require(loadFactory(1),"A: modal percussion");drain();
        const auto aName=document.info.name;const double startTempo=tempo.getValue();
        selectLayer(1);drain();
        require(layer==1&&player.selectedLayer()==1&&player.mix(0).loaded&&!player.mix(1).loaded&&layers[0].used&&layerEmpty()&&hardware.modules.empty(),
                "B starts empty and silent while A keeps playing (request 239)");
        require(rollForCheck(Roll::patch,"")=="This layer is empty","an empty layer refuses a roll");
        showSaveForm();   // request 241: with Multi on, Save opens the Save multi dialog
        require(multiSaveDialog()!=nullptr&&!browser.isVisible()&&!saveToLibrary(document.info,false,true).empty(),"with Multi on, Save saves a multi; an empty layer is never saved as a patch");
        if(multiDialog){multiDialog->setVisible(false);delete multiDialog.getComponent();}
        require(loadFactory(55),"B: Optidrummer");drain();
        require(player.mix(1).loaded&&!layerEmpty(),"loading a preset fills the empty layer");
        selectLayer(2);require(layerEmpty()&&!player.mix(2).loaded&&!layers[1].document.graph.nodes.empty(),"C stays empty; B is kept");
        selectLayer(1);require(!layerEmpty()&&document.graph.nodes.front().type=="drum.machine","B returns with its drums");
        require(std::abs(tempo.getValue()-startTempo)<1e-3,"a preset loaded beside another layer keeps the shared tempo");
        require(!document.graph.nodes.empty()&&document.graph.nodes.front().type=="drum.machine"&&drumWindowButton.isEnabled(),"B holds the drums, and Drums follows the edited layer");
        selectLayer(0);
        require(document.info.name==aName&&layers[1].used&&layers[1].document.graph.nodes.front().type=="drum.machine","A returns and B is kept");
        require(!drumWindowButton.isEnabled()&&layerButtons[0].getToggleState()&&!layerButtons[1].getToggleState(),"the header shows A selected and no drums in A");
        showMixer();
        optiui::LayerMixer* mixer=nullptr;
        if(auto* box=mixerBox.getComponent())for(auto* c:box->getChildren())if(auto* m=dynamic_cast<optiui::LayerMixer*>(c))mixer=m;
        require(mixer!=nullptr,"the Mix button opens the mixer");
        mixer->muteButton(1).setToggleState(true,dontSendNotification);mixer->muteButton(1).onClick();
        mixer->levelSlider(0).setValue(.8,sendNotificationSync);
        require(player.mix(1).mute.load()&&std::abs(player.mix(0).level.load()-.8f)<1e-6,"mute and fader reach the player");
        require(!mixer->lowCutButton(2).isEnabled() && !mixer->thresholdSlider(0).isEnabled(),"empty and bypassed strip controls");
        mixer->lowCutButton(1).setToggleState(true,dontSendNotification);mixer->lowCutButton(1).onClick();
        mixer->cutoffSlider(1).setValue(145,sendNotificationSync);
        mixer->compressorButton(0).setToggleState(true,dontSendNotification);mixer->compressorButton(0).onClick();
        mixer->thresholdSlider(0).setValue(-24,sendNotificationSync);
        require(player.mix(1).lowCut && player.mix(1).cutoffHz==145 && player.mix(0).compress && player.mix(0).thresholdDb==-24,"strip edits reach the player");
        {FileOutputStream stream(directory.getChildFile("layer-mixer.png"));stream.setPosition(0);stream.truncate();
         require(PNGImageFormat().writeImageToStream(mixer->createComponentSnapshot(mixer->getLocalBounds()),stream),"mixer capture");}
        if(auto* box=mixerBox.getComponent()){box->setVisible(false);box->dismiss();}
        const auto file=directory.getChildFile("check.optisynthset");
        require(saveSet(file),"save the set");
        player.mix(1).mute=false;player.mix(0).level=1;
        clearLayer(1);
        require(!player.mix(1).loaded&&!layers[1].used,"Clear frees layer B");
        require(openSet(file),"open the set");drain();
        require(layers[1].used&&layers[1].document.graph.nodes.front().type=="drum.machine"&&player.mix(1).loaded,"the set restores layer B");
        require(player.mix(1).mute.load()&&std::abs(player.mix(0).level.load()-.8f)<1e-6,"the set restores the mixer");
        require(player.mix(1).lowCut && player.mix(1).cutoffHz==145 && player.mix(0).compress && player.mix(0).thresholdDb==-24,"set recalls layer inserts");
        auto legacy=JSON::parse(file);
        for(auto& entry:*legacy["layers"].getArray()){
            auto* settings=entry["mix"].getDynamicObject();
            for(auto key:{"lowCut","cutoffHz","compress","thresholdDb"})settings->removeProperty(key);
        }
        const auto oldFile=directory.getChildFile("legacy-mixer.optisynthset");
        require(oldFile.replaceWithText(JSON::toString(legacy)) && openSet(oldFile),"open older mixer settings");drain();
        require(!player.mix(0).compress && !player.mix(1).lowCut && player.mix(1).cutoffHz==80 && player.mix(0).thresholdDb==-18,"old multis recall bypassed");
        require(layer==0&&document.info.name==aName,"the set restores the edited layer");
        selectLayer(1);clearLayer(1);
        require(layerEmpty()&&!player.mix(1).loaded&&!layers[1].used,"Clear empties the layer being edited");
        selectLayer(0);
        for(int i=1;i<Player::layerCount;++i)clearLayer(i);
        player.mix(0).level=1;player.mix(0).mute=false;
        setMultiMode(false);
        require(directory.getChildFile("layers-check.txt").replaceWithText(
            "PASS: B starts empty and silent while A keeps playing; an empty layer refuses rolls, and with Multi on Save opens the Save multi dialog; loading a preset fills it; C stays empty; Clear empties the edited layer; a preset loaded into B keeps the shared tempo; the Drums shortcut follows the edited layer; "
            "returning to A restores its editor and keeps B; the header shows the edited layer; the mixer's mute and fader reach the player; "
            "a set saves and reopens with its layers, mixer and edited layer; Clear frees a layer.\n"),"receipt");
    }
    // Request 210: the header at the minimum and normal window sizes (docs/ui/HEADER_REDESIGN.md).
    void headerChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error(why);};
        const std::vector<std::pair<Component*,const char*>> header{{&prevPreset,"previous"},{&nextPreset,"next"},{&favouriteButton,"favourite"},{&presetDisplay,"preset"},
            {&browseButton,"browse"},{&savePreset,"save"},{&variationButton,"randomise"},{&panelViewButton,"panel"},{&modularViewButton,"modular"},{&flowButton,"flow"},
            {&viewMenu,"settings"},{&play,"play"},{&restart,"restart"},{&tempo,"tempo"},{&seqRollButton,"roll seq"},{&position,"position"},{&seqWindowButton,"sequencer window"},{&drumWindowButton,"drum window"},{&multiButton,"multi"},{&layerButtons[0],"layer A"},{&layerButtons[1],"layer B"},{&layerButtons[2],"layer C"},{&layerButtons[3],"layer D"},{&mixButton,"mix"},{&audio,"audio"},
            {&dspMeter,"dsp"},{&silence,"silence"},{&add,"add"},{&remove,"remove"},{&cablesButton,"cables"},{&outputLabel,"output label"},{&output,"output"},
            {&matrixButton,"matrix"},{&focusMode,"focus"},{&zoomOut,"zoom out"},{&zoomLabel,"zoom"},{&zoomIn,"zoom in"},{&zoomFit,"fit"},{&viewHint,"hint"}};
        auto verify=[&](const std::string& where){
            for(size_t i=0;i<header.size();++i){
                auto* a=header[i].first;if(!a->isVisible())continue;
                require(a->getX()>=24&&a->getRight()<=getWidth()-24&&a->getY()>=0&&a->getBottom()<=bodyTop()&&a->getWidth()>0,
                        std::string("Header control outside the header (")+where+"): "+header[i].second);
                for(size_t j=i+1;j<header.size();++j){auto* b=header[j].first;
                    if(b->isVisible()&&a->getBounds().intersects(b->getBounds()))
                        throw std::runtime_error(std::string("Header controls overlap (")+where+"): "+header[i].second+" and "+header[j].second);}
            }
            require(presetDisplay.getWidth()>=240,"The preset field keeps at least 240 pt ("+where+")");
            require(status.isVisible()&&status.getY()>=bodyBottom(),"Messages sit in the status bar ("+where+")");
        };
        auto capture=[&](const String& name){
            FileOutputStream stream(directory.getChildFile(name));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"Header capture");};
        require(loadFactory(0),"Header fixture loads");
        const auto savedView=currentView;
        for(auto [w,h]:std::initializer_list<std::pair<int,int>>{{1120,800},{1440,940}}){
            setSize(w,h);
            for(const char* view:{"panel","modular"}){
                setView(view,true);resized();verify(std::string(view)+" "+std::to_string(w));
                require(zoomFit.isVisible()&&zoomFit.getRight()==getWidth()-24&&zoomFit.getY()>=rowThree-1,"Zoom ends row 3 in every view");
                capture("header-"+String(view)+"-"+String(w)+".png");
            }
            setMultiMode(true);resized();verify("multi "+std::to_string(w));capture("header-multi-"+String(w)+".png");setMultiMode(false);resized();   // request 241
            flowButton.setToggleState(true,sendNotificationSync);resized();verify("flow "+std::to_string(w));
            require(!panelViewButton.getToggleState()&&!modularViewButton.getToggleState()&&flow.isVisible()&&viewHint.isVisible(),"Flow is the third view of the switch");
            panelViewButton.onClick();
            require(!flowButton.getToggleState()&&panelViewButton.getToggleState()&&!flow.isVisible()&&synthPanel.isVisible(),"Panel leaves Flow");
        }
        // Request 211: the Audio state follows device callbacks, not the Start audio flag.
        {
            const bool wasRunning=running;running=true;
            callbacks.fetch_add(1);updateTransport();require(audio.getButtonText()=="Audio on"&&dspMeter.on,"Audio on while callbacks arrive");
            lastCallbackAt=Time::getMillisecondCounterHiRes()-1000;updateTransport();require(audio.getButtonText()=="Audio stalled"&&!dspMeter.on,"Stalled when callbacks stop");
            running=wasRunning;updateTransport();require(audio.getButtonText()=="Audio off"&&!audio.getToggleState(),"Audio off when the device is closed");
        }
        player.playing.store(true);silenceNotes();require(!player.playing.load()&&running==false&&status.getText().startsWith("Silenced"),"Silence stops sequencers and leaves the device alone");
        require(!tempo.isScrollWheelEnabled()&&tempo.getSliderStyle()==Slider::LinearBar,"Tempo is a drag field without wheel editing");
        tempo.setValue(93.5,sendNotificationSync);require(std::abs(document.tempo-93.5f)<1e-4f,"The tempo field sets the patch tempo");
        player.beat.store(10.6);updateTransport();require(position.getText()=="3.3.3","Position reads bar.beat.sixteenth");
        message("Route unchanged: test",true);require(status.getTooltip()=="Route unchanged: test"&&status.findColour(Label::textColourId)==Colour(0xffffb180),"Errors show orange in the status bar");
        setSize(1440,940);setView(savedView,false);resized();
        require(directory.getChildFile("header-check.txt").replaceWithText(
            "PASS: header rows at 1120 x 800 and 1440 x 940 in Panel, Modular and Flow without overlap or clipping; one view switch; zoom ends row 3; Audio on, stalled and off from callbacks; Silence keeps the device; tempo field; bar.beat.sixteenth; status bar.\n"),"Header receipt");
    }
    // Requests 179 and 180: the acceptance checks in docs/architecture/ROLL_RANGES.md.
    // Requests 205 and 206: control shares, Vary patch with Modules or All, LFOs outside the module
    // budget, analog pads in generated patches, the last-roll change list and the clearer labels.
    void rollClarityChecks(const File& directory){
        auto require=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(10);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"Sample worker timed out");};
        auto changedControls=[](const RackDocument& a,const RackDocument& b,const std::string& id){
            int n=0;const NodeSpec* x=nullptr;const NodeSpec* y=nullptr;
            for(const auto& v:a.graph.nodes)if(v.id==id)x=&v;for(const auto& v:b.graph.nodes)if(v.id==id)y=&v;
            if(!x||!y)return 0;
            for(const auto& p:panel(x->type).parameters){auto val=[&](const NodeSpec& m){for(const auto& e:m.parameters)if(e.first==p.id)return e.second;return p.initial;};n+=val(*x)!=val(*y);}
            return n;};
        const auto aether=starterDocument(45,.25f);
        // 1. A 20% share changes at least one and at most 20% (rounded) of the rollable controls.
        {
            PatchVariation g(61);RollSettings s;s.share=true;s.shareMin=s.shareMax=20;s.amount=50;
            const auto eligible=PatchVariation::controls(aether,aether.graph.nodes.front()).size();
            const int most=std::max(1,int(std::lround(double(eligible)*.2)));
            for(int i=0;i<20;++i){auto t=aether;g.apply(t,Roll::module,"modal_synth",s,registry);const int n=changedControls(aether,t,"modal_synth");
                require(n>=1&&n<=most+1,"A control share bounds the changed controls");}   // +1: an occasional model switch
        }
        // 2. Vary patch rolls Modules min-max modules, or all included modules with All.
        {
            auto pair=starterDocument(42,.25f);PatchVariation g(67);RollSettings one;one.modulesMin=one.modulesMax=1;one.share=true;
            for(int i=0;i<10;++i){auto t=pair;g.apply(t,Roll::patch,"",one,registry);
                int moved=0;for(const auto& n:pair.graph.nodes)moved+=changedControls(pair,t,n.id)>0;require(moved==1,"Vary patch with Modules 1 changes one module");}
            RollSettings all;all.modulesMin=1;all.modulesMax=RollSettings::kAllModules;all.share=true;int most=0;
            for(int i=0;i<10;++i){auto t=pair;g.apply(t,Roll::patch,"",all,registry);int moved=0;for(const auto& n:pair.graph.nodes)moved+=changedControls(pair,t,n.id)>0;most=std::max(most,moved);}
            require(most>=2,"Vary patch with All reaches every included module");
        }
        // 3. LFOs have their own range; 4. analog pads appear in generated patches and sound.
        {
            PatchVariation g(71);RollSettings s;s.modulesMin=s.modulesMax=2;s.routesMin=s.routesMax=3;s.families[kResonators].included=false;
            int pads=0,others=0;
            for(int i=0;i<40;++i){
                std::string summary;RackDocument d;
                try{d=g.generate(s,registry,summary);}catch(const std::exception&){continue;}
                const int lfos=int(std::count_if(d.graph.nodes.begin(),d.graph.nodes.end(),[](const NodeSpec& n){return PatchVariation::rollMovement(n.id);}));
                const bool pad=std::any_of(d.graph.nodes.begin(),d.graph.nodes.end(),[](const NodeSpec& n){return n.type=="voice.mix";});
                if(pad){++pads;continue;}
                ++others;
                require(int(d.graph.nodes.size())-lfos<=2&&lfos<=3,"LFOs sit outside the module budget");
            }
            require(pads>=5&&others>=5,"Generated patches include analog pads as well as other voices");
            PatchVariation h(73);int sounding=0;
            for(int i=0;i<12&&sounding<2;++i){auto out=generateChecked(h,s,registry);
                if(out.doc&&std::any_of(out.doc->graph.nodes.begin(),out.doc->graph.nodes.end(),[](const NodeSpec& n){return n.type=="voice.mix";})){
                    const auto l=rollListen(*out.doc);require(l.finite&&l.rms>std::pow(10.0,-45/20.0)&&l.peak<.99f,"A generated pad sounds");++sounding;}}
            require(sounding>=1,"A generated pad passes the level check");
            std::printf("Generated: %d pads, %d other voices\n",pads,others);
        }
        // 5. The panel: clearer labels, one Vary patch, and the change list after a roll.
        {
            require(loadFactory(0),"Change list fixture loads");drain();
            showVariations("source");
            const ScopedValueSetter<PatchVariation> fixtureDice(variation,PatchVariation(71));
            require(variations&&variations->find("Sound / FX")&&variations->find("Sound / FX")->getTextFromValue(60)=="60 / 40","Sound / FX names the split");
            bool varyPatch=false,oldButton=false;
            for(auto* c:variations->getChildren())if(auto* b=dynamic_cast<TextButton*>(c)){
                if(b->getButtonText()=="Vary patch"&&b->isVisible())varyPatch=true;
                if(b->getButtonText().contains("random module")&&b->isVisible())oldButton=true;}
            require(varyPatch&&!oldButton,"One Vary patch button");
            RollSettings one;one.routesMin=one.routesMax=2;
            one.rateMin=.5f;one.rateMax=2;one.depthMin=35;one.depthMax=60;
            rollForCheck(Roll::modulation,"",one);drain();
            require(variations->lastChanges().addedCount()>=1&&variations->lastChanges().linkCount()>=int(document.graph.connections.size()),
                    "The change list shows the new movements among the active connections");
            {FileOutputStream stream(directory.getChildFile("roll-changes.png"));stream.setPosition(0);stream.truncate();
             require(PNGImageFormat().writeImageToStream(variations->createComponentSnapshot(variations->getLocalBounds()),stream),"Change list capture");}
            undoRoll();drain();
            require(variations->lastChanges().linkCount()==0,"Undo clears the change list");
            if(auto* box=variations->findParentComponentOfClass<CallOutBox>()){box->setVisible(false);box->dismiss();}
        }
        // 6a. Requests 213-214: Vary patch keeps every cable and route unless its routing option is on.
        {
            auto wiring=[](const RackDocument& x){std::string w;
                for(const auto& n:x.graph.nodes)if(PatchVariation::rollMovement(n.id))for(const auto& p:n.parameters)w+=n.id+"."+p.first+"="+std::to_string(p.second)+";";
                for(const auto& c:x.graph.connections)w+=c.source.node+"."+c.source.port+">"+c.destination.node+"."+c.destination.port+";";
                for(const auto& m:x.graph.modulations)w+=m.source.node+"."+m.source.port+"~"+m.destination.node+"."+m.destination.port+"="+std::to_string(m.amount)+";";
                return w;};
            require(loadFactory(42),"Routing fixture loads");drain();
            showVariations("physical");showMatrix();
            variation=PatchVariation(295);
            RollSettings routes;routes.routesMin=routes.routesMax=3;routes.depthMin=routes.depthMax=40;
            const auto routeResult=rollForCheck(Roll::modulation,"",routes);drain();
            // Request 215: the open matrix follows the roll; the mini matrix marks the new routes.
            require(matrixWindow->editor->routeRows()==int(document.graph.modulations.size())&&matrixWindow->cables->cableCount()==int(document.graph.connections.size()),
                    "The open Matrix window shows the routes a roll added");
            if(!variations||variations->lastChanges().addedCount()<3)throw std::runtime_error("Last roll marks the added routes: "+routeResult.toStdString());
            {
                RollSettings keep;keep.share=true;keep.amount=50;
                rollForCheck(Roll::patch,"",keep);drain();
                const auto& last=variations->lastChanges();
                require(!last.changedRouting()&&last.keptCount()==last.linkCount()&&last.linkCount()==int(document.graph.connections.size()+document.graph.modulations.size()),
                        "After Vary patch, Last roll shows every connection as active and says routing is unchanged");
                require(matrixWindow->editor->routeRows()==int(document.graph.modulations.size())&&matrixWindow->cables->cableCount()==int(document.graph.connections.size()),
                        "After Vary patch, the Matrix window keeps every route and cable");
                auto save=[&](Component& c,const char* file){FileOutputStream stream(directory.getChildFile(file));stream.setPosition(0);stream.truncate();
                    require(PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds()),stream),"Vary patch capture");};
                save(*variations,"roll-changes-vary.png");
                matrixWindow->tabs->show(false);save(*matrixWindow->tabs,"matrix-movements-after-vary.png");
                matrixWindow->tabs->show(true);save(*matrixWindow->tabs,"matrix-cables-after-vary.png");
            }
            require(std::count_if(document.graph.modulations.begin(),document.graph.modulations.end(),[](const Modulation& m){return PatchVariation::rollMovement(m.source.node);})>=1,"Routing fixture has rolled routes");
            for(int i=0;i<6;++i){
                RollSettings keep;keep.share=true;keep.amount=60;keep.modulesMin=1;keep.modulesMax=RollSettings::kAllModules;keep.varyRoutes=false;
                const auto before=wiring(document);rollForCheck(Roll::patch,"",keep);drain();
                require(wiring(document)==before,"Vary patch without its routing option keeps every cable, route and roll-made LFO");
            }
            bool rerouted=false,liveKnobsChanged=false;
            for(int i=0;i<6;++i){
                RollSettings reroute;reroute.share=true;reroute.amount=81;reroute.varyRoutes=true;
                const auto generated=[&]{return std::count_if(document.graph.modulations.begin(),document.graph.modulations.end(),[](const Modulation& m){return PatchVariation::rollMovement(m.source.node);});};
                const auto count=generated();const auto before=wiring(document);
                const auto previous=document.graph;
                rollForCheck(Roll::patch,"",reroute);drain();
                require(generated()==count,"Vary patch with routing rerolls as many routes");
                rerouted|=wiring(document)!=before;
                Runtime expected(document.graph,sampleBank(document),document.spectral);
                for(const auto& node:document.graph.nodes){
                    auto want=expected.controls(node.id),live=handles.at(node.id);
                    if(!want)continue;
                    require(bool(live),"Rerolled active module has live controls");
                    for(size_t k=0;k<panel(node.type).parameters.size();++k)
                        require(live->values[k].load()==want->values[k].load(),"Playing control matches accepted Vary patch");
                    for(const auto& old:previous.nodes)
                        if(old.id==node.id&&old.parameters!=node.parameters&&!PatchVariation::rollMovement(node.id))
                            liveKnobsChanged=true;
                }
            }
            require(liveKnobsChanged,"Vary and reroute exercised existing module controls");
            require(rerouted,"Vary patch with routing gives routes new targets");
            matrixWindow->setVisible(false);
            if(auto* box=variations->findParentComponentOfClass<CallOutBox>()){box->setVisible(false);box->dismiss();}
        }
        // 6. Request 207: a + tile in the next slot of the rack and of the synth panel opens the module browser.
        {
            require(loadFactory(42),"Add tile fixture loads");drain();
            auto openFrom=[&](optiui::AddTile& tile,const char* where){
                require(tile.isShowing(),where);
                moduleBrowser=nullptr;tile.onClick();   // triggerClick posts asynchronously
                require(moduleBrowser!=nullptr,"The + tile opens the module browser");
                if(auto* box=moduleBrowser->findParentComponentOfClass<CallOutBox>()){box->exitModalState(0);box->setVisible(false);box->dismiss();}
            };
            focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
            int lastRight=0,lastBottom=0;for(const auto& m:hardware.modules){lastBottom=std::max(lastBottom,m->getBottom());}
            for(const auto& m:hardware.modules)if(m->getBottom()==lastBottom||m->getY()>=hardware.addTile.getY()-1)lastRight=std::max(lastRight,m->getRight());
            require(hardware.addTile.getX()>=lastRight-1||hardware.addTile.getY()>=lastBottom-1,"The rack tile sits after the last module");
            openFrom(hardware.addTile,"The rack shows a + tile");
            setView("panel",false);resized();
            openFrom(synthPanel.addTile,"The synth panel shows a + tile");
            {FileOutputStream stream(directory.getChildFile("add-tile.png"));stream.setPosition(0);stream.truncate();
             require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"Add tile capture");}
            const auto sectionsBefore=synthPanel.sectionCount();
            require(!document.panel.sections.empty(),"Add tile fixture has a curated panel");
            addModule("fx.delay");drain();
            require(synthPanel.sectionCount()==sectionsBefore+1,"A module added to a curated panel appears on it");
            require(synthPanel.addTile.isShowing(),"The + tile follows the new section");
            setView("modular",false);resized();
            {FileOutputStream stream(directory.getChildFile("add-tile-modular.png"));stream.setPosition(0);stream.truncate();
             require(PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),stream),"Modular add tile capture");}
        }
        require(directory.getChildFile("roll-clarity-check.txt").replaceWithText(
            "PASS: control share, Vary patch with Modules and All, LFOs outside the module budget, analog pads generated and sounding, Sound / FX label, one Vary patch, change list and undo, + tiles in the rack and synth panel open the module browser.\n"),"Write clarity receipt");
    }
    // Request 204: the Cables view shows every connection as a pin and patches or unplugs on a click.
    void patchMatrixChecks(const File& directory){
        auto require=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(10);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"Sample worker timed out");};
        require(loadFactory(42),"Matrix fixture loads");drain();
        showMatrix();matrixWindow->tabs->show(true);
        auto* grid=matrixWindow->cables;
        require(matrixWindow->tabs->showingCables()&&grid->cableCount()==int(document.graph.connections.size()),"Every cable has a pin");
        const Endpoint source{"physical","out"},destination{"texture","in"};
        const auto at=grid->cellCentre(source,destination);
        require(at.x>=0,"The Halo to Cumulus cable has a cell");
        const auto before=document.graph.connections.size();
        require(grid->click(at)&&document.graph.connections.size()==before-1,"Clicking a pin unplugs the cable");drain();
        require(grid->click(grid->cellCentre(source,destination))&&document.graph.connections.size()==before,"Clicking the ring patches it again");drain();
        require(grid->cableCount()==int(document.graph.connections.size()),"The grid follows the patch");
        auto image=matrixWindow->tabs->createComponentSnapshot(matrixWindow->tabs->getLocalBounds());
        FileOutputStream stream(directory.getChildFile("patch-matrix.png"));stream.setPosition(0);stream.truncate();
        require(PNGImageFormat().writeImageToStream(image,stream),"Patch matrix capture");
        matrixWindow->setVisible(false);
        require(directory.getChildFile("patch-matrix-check.txt").replaceWithText("PASS: every cable has a pin; clicking unplugs and re-patches; the grid follows the patch.\n"),"Write patch matrix receipt");
    }
    // Request 203: idle amount knobs, random CV cables, silent-movement repair, the 0% dice range and bypass.
    void cvCableChecks(const File& directory){
        auto require=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        auto node=[](RackDocument& d,const std::string& id)->NodeSpec&{
            auto it=std::find_if(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id;});
            if(it==d.graph.nodes.end())throw std::runtime_error("Missing node "+id);return *it;};
        auto has=[](const std::vector<const Parameter*>& list,const char* id){return std::any_of(list.begin(),list.end(),[&](const Parameter* p){return p->id==id;});};
        auto strings=starterDocument(43,.25f),aether=starterDocument(45,.25f);
        // 1. Amount knobs with empty, unnormalled sockets are idle; Halo's FM is normalled and stays.
        {
            const auto c=PatchVariation::controls(strings,node(strings,"physical"));
            require(!has(c,"structure_amt")&&!has(c,"brightness_amt")&&!has(c,"damping_amt")&&!has(c,"position_amt")&&has(c,"fm_amt")&&has(c,"brightness"),
                    "Halo's idle amount knobs are not rollable; its normalled FM amount is");
            auto patched=strings;patched.graph.nodes.push_back({"cv_lfo","mod.lfo",{}});patched.graph.connections.push_back({{"cv_lfo","out"},{"physical","struc"}});
            require(has(PatchVariation::controls(patched,node(patched,"physical")),"structure_amt"),"Patching a socket makes its amount knob rollable");
            const auto a=PatchVariation::controls(aether,node(aether,"modal_synth"));
            require(std::none_of(a.begin(),a.end(),[](const Parameter* p){return p->id.size()>4&&p->id.compare(p->id.size()-4,4,"_amt")==0;}),"Aether's unpatched attenuverters are idle");
        }
        // 2. A CV cable goes into a free control socket and turns its amount knob up.
        {
            PatchVariation g(41);RollSettings s;int linked=0,direct=0;
            for(int preset:{43,45,42,0})for(int i=0;i<12;++i){
                auto t=starterDocument(preset,.25f);const auto before=t.graph.connections;
                try{g.apply(t,Roll::cv,"",s,registry);}catch(const std::exception&){continue;}
                require(t.graph.connections.size()==before.size()+1,"One CV cable added");
                const auto& c=t.graph.connections.back();
                const auto& dest=node(t,c.destination.node);
                const auto& def=*std::find_if(registry.begin(),registry.end(),[&](const ModuleType& m){return m.id==dest.type;});
                const auto port=std::find_if(def.inputs.begin(),def.inputs.end(),[&](const Port& p){return p.id==c.destination.port;});
                require(port!=def.inputs.end()&&(cvSocket(*port)||PatchVariation::pulsePort(c.source.port)||port->id=="v_oct"),"The cable lands on a free control socket that shapes the sound");
                if(const auto* link=socketLink(dest.type,c.destination.port)){
                    const auto& ps=panel(dest.type).parameters;
                    const auto p=std::find_if(ps.begin(),ps.end(),[&](const Parameter& x){return x.id==link->amount;});
                    float v=p->initial;for(const auto& e:dest.parameters)if(e.first==p->id)v=e.second;
                    require(std::abs(v)>=.35f*std::max(std::abs(p->minimum),std::abs(p->maximum))-1e-4f,"The socket's amount knob is turned up");
                    ++linked;
                }else ++direct;
                validateRack(t.graph);
                Runtime r(t.graph);std::array<float,960> l{},rr{};r.render(l.data(),rr.data(),960,{57,.8f,true,true});
                for(size_t k=0;k<l.size();++k)require(std::isfinite(l[k])&&std::isfinite(rr[k]),"A patched CV cable renders finite");
            }
            require(linked>0,"CV cables reach amount-linked sockets");
            RackDocument fixedTone;fixedTone.graph.nodes={{"tone","osc.sine",{}}};fixedTone.graph.outputs={{"tone","out"}};
            s.rateMin=.5f;s.rateMax=2;
            PatchVariation h(43);const auto checked=rollChecked(h,fixedTone,Roll::cv,"",s,registry);
            require(checked.doc && checked.audibilityJudged && checked.moved>=-36,"A checked CV cable is heard");
            std::printf("CV cables: %d linked, %d direct; checked cable moved the sound by %.1f dB\n",linked,direct,checked.moved);
        }
        // 3. Silent movements move onto the knob itself; a normalled FM movement stays.
        {
            auto t=strings;t.graph.nodes.push_back({"movement_9","mod.lfo",{{"rate",.05f}}});
            t.graph.modulations.push_back({{"movement_9","out"},{"physical","brightness_amt"},.2f});
            t.graph.modulations.push_back({{"movement_9","out"},{"physical","fm_amt"},.2f});
            PatchVariation g(47);g.apply(t,Roll::repair,"",RollSettings{},registry);
            require(std::any_of(t.graph.modulations.begin(),t.graph.modulations.end(),[](const Modulation& m){return m.destination.port=="brightness";})
                    &&std::none_of(t.graph.modulations.begin(),t.graph.modulations.end(),[](const Modulation& m){return m.destination.port=="brightness_amt";})
                    &&std::any_of(t.graph.modulations.begin(),t.graph.modulations.end(),[](const Modulation& m){return m.destination.port=="fm_amt";}),
                    "Repair moves silent movements and keeps audible ones");
        }
        {
            RackDocument phrase;
            phrase.graph.nodes={{"sequence","seq.pattern",{{"step1_cv1",.95f},{"step2_cv1",-.9f},{"cv1_length",2}}},
                                {"tone","osc.variable",{{"shape",.8f},{"pulse_width",.45f}}},
                                {"colour","mutable.lowpass",{{"cutoff_hz",620},{"env_octaves",3}}}};
            phrase.graph.connections={{{"sequence","notes"},{"tone","notes"}},{{"tone","out"},{"colour","in"}}};
            phrase.graph.outputs={{"colour","out"}};
            require(commit(phrase,"sequence"),"Load score for routing die");
            document.routingDice.insert("sequence");rollUndo.reset();
            const ScopedValueSetter<PatchVariation> fixtureDice(variation,PatchVariation(507));
            rollModule("sequence");waitForRollCheck();
            require(rollUndo && rollUndo->structural,"Routing die commits an undoable graph edit");
            const auto& after=rollUndo->after;
            require(after.graph.nodes.size()==phrase.graph.nodes.size() && after.graph.nodes[0].parameters==phrase.graph.nodes[0].parameters,
                    "Sequencer die in routing mode preserves the score");
            bool fromScore=false;
            for(const auto& c:after.graph.connections)if(c.source.node=="sequence" && c.source.port!="notes")fromScore=true;
            for(const auto& m:after.graph.modulations)if(m.source.node=="sequence")fromScore=true;
            require(fromScore && rollDifference(rollRender(phrase).samples,rollRender(after).samples)>-36,
                    "Targeted die audibly patches the selected sequencer output");
            undoRoll();
        }
        // 4. A dice range starting at 0% never fails a draw; a bypassed module says so.
        {
            auto t=aether;t.diceRanges["modal_synth"]={0,15,1,1};PatchVariation g(53);int failures=0;
            for(int i=0;i<40;++i){auto x=t;try{g.apply(x,Roll::module,"modal_synth",RollSettings{},registry);}catch(const std::exception&){++failures;}}
            require(failures==0,"A 0% dice minimum never fails a draw");
            auto b=aether;node(b,"modal_synth").bypassed=true;bool said=false;
            try{g.apply(b,Roll::module,"modal_synth",RollSettings{},registry);}catch(const std::exception& e){said=String(e.what()).contains("bypassed");}
            require(said,"A die on a bypassed module says it is bypassed");
        }
        require(directory.getChildFile("cv-cable-check.txt").replaceWithText(
            "PASS: idle amount knobs excluded and re-enabled by a cable, CV cables into free control sockets with amount turned up, checked cable heard, silent-movement repair, 0% dice minimum, bypassed die.\n"),"Write CV cable receipt");
    }
    void knobScrollCheck(const File& directory){
        RackDocument fixture;
        for(int i=0;i<10;++i){
            const auto id="voice"+std::to_string(i);
            fixture.graph.nodes.push_back({id,"analog.vco",{}});
            fixture.rows.push_back({id});
        }
        const std::string target="voice7",key="pulse_width";
        fixture.graph.outputs={{target,"out"}};
        if(!commit(std::move(fixture),"voice0"))throw std::runtime_error("Could not load knob scroll fixture");
        setView("modular",false);
        auto drag=[&](Control* control,ModulePanel* card){
            if(!control)throw std::runtime_error("Missing scroll-test knob");
            auto& slider=control->slider;
            auto* viewport=slider.findParentComponentOfClass<Viewport>();
            if(!viewport||!slider.isShowing())throw std::runtime_error("Knob not visible in a viewport");
            auto* content=viewport->getViewedComponent();
            const auto point=slider.getLookAndFeel().getSliderLayout(slider).sliderBounds.getCentre();
            const auto anchor=content->getLocalPoint(&slider,point);
            viewport->setViewPosition(0,anchor.y-32);
            const auto initial=viewport->getViewPosition();
            const auto screen=slider.localPointToGlobal(point);
            if(initial.y<=0||!viewport->getViewArea().contains(anchor)||(card&&initial.y<=card->getY()))
                throw std::runtime_error("Scroll fixture did not expose the lower knob on a partially visible card");
            const auto now=Time::getCurrentTime();
            auto event=[&](juce::Point<int> p,bool moved){
                return MouseEvent(Desktop::getInstance().getMainMouseSource(),p.toFloat(),ModifierKeys::leftButtonModifier,
                    0,0,0,0,0,&slider,&slider,now,point.toFloat(),now,1,moved);
            };
            const auto before=slider.getValue();
            const auto down=event(point,false);
            slider.mouseDown(down);
            if(card)card->mouseDown(down);
            const auto afterDown=viewport->getViewPosition();
            const auto up=event(point.translated(18,-18),true);
            slider.mouseDrag(up);slider.mouseUp(up);
            const auto value=nodeParameter(document.graph,target,key,0);
            if(afterDown!=initial||viewport->getViewPosition()!=initial||slider.localPointToGlobal(point)!=screen)
                throw std::runtime_error("Editing a lower knob moved the viewport or the knob under the pointer");
            if(slider.getValue()==before||std::abs(value-slider.getValue())>.0001)
                throw std::runtime_error("The drag did not edit the intended knob");
            return initial.y;
        };
        auto* card=hardware.find(target);
        const int rackY=drag(card->control(key),card);
        if(selected!=target)throw std::runtime_error("Clicking a rack knob did not select its module");
        setView("panel",false);
        const int panelY=drag(synthPanel.control(target,key),nullptr);
        if(!directory.getChildFile("knob-scroll.txt").replaceWithText("Rack and synth panel drag retained scroll offsets "+
            String(rackY)+" and "+String(panelY)+" pixels and updated the saved control.\n"))
            throw std::runtime_error("Could not save knob scroll receipt");
    }
    void rollPresentationCheck(const File& directory){
        ScopedValueSetter<bool> offline(offlineChecks,true),active(running,true);
        const auto now=[] {return Time::getMillisecondCounterHiRes();};
        if(!loadFactory(70))throw std::runtime_error("Could not open Agate for presentation timing");
        RollSettings s;s.amount=58;s.modulesMin=8;s.modulesMax=9;s.share=true;s.shareMin=10;s.shareMax=100;
        s.modelChance=38;s.routesMin=12;s.routesMax=16;s.varyRoutes=true;s.evenDevices=true;
        s.rateMin=.03f;s.rateMax=.5f;s.depthMin=5;s.depthMax=13;
        setView("modular",false);showVariations("");
        String rows="action,nodes,routes,click_to_audio_publish_ms,publish_to_ui_ready_ms,offscreen_paint_ms,total_ms\n";
        for(auto mode:{Roll::newPatch,Roll::patch,Roll::newPatch}){
            rollUndo.reset();
            variation=PatchVariation(mode==Roll::patch?277:276+int(document.graph.nodes.size()));
            const double start=now();double published=0;
            ScopedValueSetter<double*> trace(timedPublication,&published);
            rollPatch(mode,"",s);
            while((pendingRoll.valid()||loading)&&now()-start<30000){
                collectRoll();collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if(!rollUndo||!published)throw std::runtime_error("Timing needs an accepted structural roll: "+status.getText().toStdString());
            const double ready=now();
            // Consume the running graph and paint the complete rack and open drawer.
            std::array<float,480> left{},right{};player.render(left.data(),right.data(),480);
            const double paintStart=now();
            const auto frame=createComponentSnapshot(getLocalBounds());
            if(!frame.isValid()||!variations||!variations->isShowing())throw std::runtime_error("Missing roll presentation");
            const double painted=now();
            rows+=(mode==Roll::patch?String("Vary"):String("Generate"))+","+String(int(document.graph.nodes.size()))+
                ","+String(int(document.graph.modulations.size()))+","+String(published-start,1)+","+String(ready-published,1)+
                ","+String(painted-paintStart,1)+","+String(painted-start,1)+"\n";
            if(!directory.getChildFile("roll-presentation.csv").replaceWithText(rows))throw std::runtime_error("Could not save roll presentation timings");
        }
    }
    bool generatedPatchReady() const {return !loading&&!pendingRoll.valid()&&rollUndo&&rollUndo->generated;}
    void rollResponsivenessCheck(const File& directory){
        if(!loadFactory(70))throw std::runtime_error("Could not open Agate for the roll latency check");
        using Clock=std::chrono::steady_clock;
        auto elapsed=[](Clock::time_point start){return std::chrono::duration<double,std::milli>(Clock::now()-start).count();};
        RollSettings settings;settings.amount=58;settings.modulesMin=8;settings.modulesMax=9;
        settings.share=true;settings.shareMin=10;settings.shareMax=100;settings.modelChance=38;
        settings.routesMin=12;settings.routesMax=16;settings.varyRoutes=true;settings.evenDevices=true;
        settings.rateMin=.03f;settings.rateMax=.5f;settings.depthMin=5;settings.depthMax=13;
        PatchVariation baseline(271);
        auto start=Clock::now();
        rollChecked(baseline,document,Roll::patch,"",settings,registry);
        const auto synchronous=elapsed(start);
        variation=PatchVariation(271);
        start=Clock::now();
        rollPatch(Roll::patch,"",settings);
        const auto dispatch=elapsed(start);
        if(!pendingRoll.valid())throw std::runtime_error("The roll did not return to the editor before publication");
        const auto duplicate=rollPatch(Roll::patch,"",settings);
        if(duplicate!="Checking the current roll...")throw std::runtime_error("Unexpected response to a second roll: "+duplicate.toStdString());
        // A knob remains editable while the offline audition runs. Its value must survive the worker.
        setParameter("sampler","spread",.32f);
        if(!waitForRollCheck().contains("discarded")||std::abs(nodeParameter(document.graph,"sampler","spread",0)-.32f)>.0001f)
            throw std::runtime_error("A completed roll overwrote an intervening edit");
        const auto completion=elapsed(start);
        if(!directory.getChildFile("randomise-latency.txt").replaceWithText(
            "Random sampler / Generative bells, 8 to 9 modules, 12 to 16 routes. Synchronous audition: "+String(synchronous,2)+
            " ms. Editor dispatch: "+String(dispatch,2)+" ms. Worker and stale-result check: "+String(completion,2)+
            " ms. Duplicate clicks coalesced; intervening knob edit retained.\n"))
            throw std::runtime_error("Could not write Randomise timing receipt");
    }
    void rollRangeChecks(const File& directory){
        auto require=[](bool ok,const std::string& why){if(!ok)throw std::runtime_error(why);};
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(10);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"Sample worker timed out");};
        {
            RollTake bass,brighter,louder;
            for(int i=0;i<48000;++i){
                const float low=std::sin(i*(2.f*juce::MathConstants<float>::pi*100.f/48000.f));
                const float high=std::sin(i*(2.f*juce::MathConstants<float>::pi*3200.f/48000.f));
                for(int ch=0;ch<2;++ch){bass.samples.push_back(low);louder.samples.push_back(2*low);brighter.samples.push_back(high);}
            }
            const auto ref=rollProfile(bass);
            require(rollProfileDistance(ref,rollProfile(louder))<1e-6,"Turning up the same sound cannot satisfy Vary");
            require(rollProfileDistance(ref,rollProfile(brighter))>.3,"Equal-level tone changes register in Vary");
        }
        auto node=[](const RackDocument& d,const std::string& id)->const NodeSpec&{
            auto it=std::find_if(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id;});
            if(it==d.graph.nodes.end())throw std::runtime_error("Missing node "+id);return *it;};
        auto value=[&](const RackDocument& d,const std::string& id,const Parameter& p){
            for(const auto& e:node(d,id).parameters)if(e.first==p.id)return e.second;return p.initial;};
        auto spec=[](const std::string& type,const std::string& id)->const Parameter&{
            const auto& ps=panel(type).parameters;auto it=std::find_if(ps.begin(),ps.end(),[&](const Parameter& p){return p.id==id;});
            if(it==ps.end())throw std::runtime_error("Missing parameter "+id);return *it;};
        // Largest normalised move of any parameter of one module, and how many moved.
        auto moved=[&](const RackDocument& a,const RackDocument& b,const std::string& id,float* largest=nullptr){
            int count=0;float most=0;const auto& type=node(a,id).type;
            for(const auto& p:panel(type).parameters){
                const float x=value(a,id,p),y=value(b,id,p);
                if(x==y)continue;++count;
                most=std::max(most,std::abs(PatchVariation::normalise(p,y)-PatchVariation::normalise(p,x)));
            }
            if(largest)*largest=most;return count;};
        auto attempt=[&](PatchVariation& g,RackDocument& d,Roll mode,const std::string& focus,const RollSettings& s){
            try{g.apply(d,mode,focus,s,registry);return true;}catch(const std::exception&){return false;}};
        const auto aether=starterDocument(45,.25f),pairing=starterDocument(42,.25f);

        // Sound-shaping controls must survive selection, not just appear on the panel.
        {
            const auto bass=factoryDocument(89,.25f);
            RollSettings s;s.share=false;s.controlsMin=s.controlsMax=16;s.amount=58;s.modelChance=0;
            std::set<std::string> reached;
            for(int seed=1;seed<=32;++seed){
                auto d=bass;PatchVariation dice(seed);
                require(attempt(dice,d,Roll::module,"bass",s),"Macro oscillator control roll");
                for(const auto& p:panel("osc.skein").parameters)
                    if(value(d,"bass",p)!=value(bass,"bass",p))reached.insert(p.id);
            }
            for(const auto* id:{"bits","rate","signature","env_attack","env_decay","env_fm","env_color","env_timbre"})
                require(reached.count(id)!=0,std::string("Macro oscillator dice reach ")+id);
            for(const auto* id:{"coarse","fine","model","fm_amount","modulation","keys","root","pitch_range"})
                require(!reached.count(id),std::string("Protected or unpatched control kept: ")+id);
            // Exactly two shown and one deeper knob. Reserve one displayed edit;
            // the other place must be able to draw the single deeper control.
            auto limited=bass;
            for(const auto& p:panel("osc.skein").parameters)
                if(p.id!="color" && p.id!="timbre" && p.id!="bits")limited.rollLocks.insert("bass."+p.id);
            limited.diceRanges["bass"]={100,100,2,2};
            bool deeper=false;
            for(int seed=1;seed<=64 && !deeper;++seed){
                PatchVariation dice(seed);auto d=limited;
                dice.apply(d,Roll::module,"bass",s,registry,{"color","timbre"});
                deeper=value(d,"bass",spec("osc.skein","bits"))!=value(limited,"bass",spec("osc.skein","bits"));
            }
            require(deeper,"Section dice can draw the only deeper control");
            auto patch=starterDocument(0,.25f);
            NodeSpec filter{"f","analog.filter",{}};
            auto canVaryDepth=[&]{
                const auto targets=PatchVariation::controls(patch,filter);
                return std::any_of(targets.begin(),targets.end(),[](const Parameter* p){return p->id=="env_octaves";});
            };
            require(!canVaryDepth(),"Filter sweep depth idle without modulation");
            patch.graph.connections.push_back({{"envelope","out"},{"f","mod"}});
            require(canVaryDepth(),"Patched filter sweep depth eligible");
            patch.rollLocks.insert("f.env_octaves");
            require(!canVaryDepth(),"Filter sweep depth respects lock");
        }
        {
            const auto folder=directory.getChildFile("favourite-range-fixture");folder.createDirectory();
            const auto settingsFile=folder.getChildFile("fixture.settings");
            const auto library=folder.getChildFile("Presets");
            const auto user=library.getChildFile("User/Focus.optisynth");
            const auto factory=library.getChildFile("Factory/0.optisynth");
            RackDocument sound;sound.graph.nodes={{"voice","osc.variable",{}}};sound.graph.outputs={{"voice","out"}};
            const auto& shape=spec("osc.variable","shape");
            for(const auto& p:panel("osc.variable").parameters)if(p.id!="shape")sound.rollLocks.insert("voice."+p.id);
            auto write=[&](const File& file,float v){
                auto d=sound;d.graph.nodes[0].parameters={{"shape",v}};
                file.getParentDirectory().createDirectory();
                require(file.replaceWithText(JSON::toString(rackJSON(d))),"Write favourite fixture");
            };
            write(user,.2f);write(factory,.3f);
            Preferences prefs(settingsFile);PresetRatings ratings(prefs);
            const auto key="user:"+user.getFullPathName().toStdString();
            ratings.set(key,1);ratings.set("factory:0",3);
            FavouriteRangeCache cache;auto ranges=cache.get(settingsFile,library);
            const auto band=ranges->at({"osc.variable","shape"});
            require(std::abs(band.first-.2f)<.001f && std::abs(band.second-.3f)<.001f,"Starred user and overwritten factory contribute their actual values");
            require(cache.get(settingsFile,library)==ranges,"Reuse the favourite ranges on subsequent rolls");
            RollSettings prefsOn;prefsOn.amount=100;prefsOn.share=true;prefsOn.shareMin=prefsOn.shareMax=100;
            auto prefsOff=prefsOn;prefsOn.preferFavourites=true;
            auto inside=[&](float v){return v>=band.first && v<=band.second;};
            int guided=0,ordinary=0;
            for(uint32_t seed=1;seed<=200;++seed){
                PatchVariation on(seed),off(seed),plain(seed);on.favouriteRanges=off.favouriteRanges=ranges;
                auto a=sound,b=sound,c=sound;
                on.apply(a,Roll::module,"voice",prefsOn,registry);off.apply(b,Roll::module,"voice",prefsOff,registry);plain.apply(c,Roll::module,"voice",prefsOff,registry);
                guided+=inside(value(a,"voice",shape));ordinary+=inside(value(b,"voice",shape));
                require(value(b,"voice",shape)==value(c,"voice",shape),"Checkbox off retains the ordinary seeded draw");
            }
            require(guided>=125 && guided<195 && ordinary<45,"Favourite ranges bias values and allow exploration");
            write(user,.812345f);
            require(cache.get(settingsFile,library)->at({"osc.variable","shape"}).second>.8f,"Overwriting a favourite refreshes its range");
            ratings.set(key,0);ratings.set("factory:0",0);
            require(cache.get(settingsFile,library)->empty(),"Removing the last star restores ordinary ranges");
            directory.getChildFile("favourite-ranges.txt").replaceWithText("200 draws: preferred "+String(guided)+", ordinary "+String(ordinary)+" in favourite band");
        }
        {
            RackDocument d;
            d.graph.nodes={{"seq","seq.pattern",{}},{"movement_1","mod.lfo",{}},{"voice","osc.variable",{}}};
            d.graph.connections={{{"seq","notes"},{"voice","notes"}}};
            d.graph.modulations={{{"seq","cv1"},{"movement_1","rate"},.1f},{{"movement_1","out"},{"voice","shape"},.2f}};
            d.graph.outputs={{"voice","out"}};
            compileGraph(d.graph,registry);
            auto retained=[](const GraphSpec& g,const Modulation& route){
                return std::any_of(g.modulations.begin(),g.modulations.end(),[&](const Modulation& m){
                    return m.source.node==route.source.node && m.source.port==route.source.port &&
                        m.destination.node==route.destination.node && m.destination.port==route.destination.port && m.amount==route.amount;
                });
            };
            RollSettings s;s.varyRoutes=true;s.routesMin=s.routesMax=1;s.families[kSequencers].chance=100;
            PatchVariation dice(309);
            auto replaced=d;
            dice.apply(replaced,Roll::rerollRoutes,"",s,registry);
            compileGraph(replaced.graph,registry);
            require(retained(replaced.graph,d.graph.modulations.front()),"Reroll preserves a sequencer routing into a generated LFO");
            for(auto& family:s.families)family.included=false;
            s.families[kSequencers].included=true;
            auto score=d;dice.apply(score,Roll::patch,"",s,registry);
            compileGraph(score.graph,registry);
            require(retained(score.graph,d.graph.modulations.back()),"A declined optional reroute preserves the existing movement while Vary edits the score");
        }
        // 1. Amount: 0 changes nothing; 20 stays within 20% of the range; 100 reaches most of it.
        {
            RollSettings zero;zero.amount=0;auto d=aether;PatchVariation g(7);
            require(!attempt(g,d,Roll::module,"modal_synth",zero)&&JSON::toString(rackJSON(d))==JSON::toString(rackJSON(aether)),"Amount 0 changes nothing");
            RollSettings small;small.amount=20;small.controlsMin=small.controlsMax=16;
            for(int i=0;i<40;++i){auto t=aether;float most=0;require(attempt(g,t,Roll::module,"modal_synth",small),"Amount 20 rolls");moved(aether,t,"modal_synth",&most);
                require(most<=.2f+1e-3f,"Amount 20 keeps every change within 20% of the range");}
            RollSettings full;full.amount=100;full.controlsMin=full.controlsMax=16;
            std::set<int> bins;const auto& damping=spec("resonator.modal_synth","damping");
            for(int i=0;i<400;++i){auto t=aether;if(attempt(g,t,Roll::module,"modal_synth",full))bins.insert(std::min(9,int(PatchVariation::normalise(damping,value(t,"modal_synth",damping))*10)));}
            require(bins.size()>=8,"Amount 100 reaches most of a control's range");
        }
        // 2. Controls min-max bounds the number of changed controls.
        {
            PatchVariation g(11);
            for(int k:{1,3}){RollSettings s;s.controlsMin=s.controlsMax=k;s.amount=50;
                for(int i=0;i<20;++i){auto t=aether;require(attempt(g,t,Roll::module,"modal_synth",s),"Counted roll");const int n=moved(aether,t,"modal_synth");
                    require(n>=1&&n<=k,"Controls min-max bounds a module roll");}}
        }
        {
            RollSettings global;global.amount=100;global.controlsMin=global.controlsMax=16;global.modelChance=100;
            auto scoped=aether;scoped.diceRanges["modal_synth"]={4,12,1,1};
            PatchVariation rng(198);
            for(int i=0;i<40;++i){
                auto t=scoped;float maximum=0;
                require(attempt(rng,t,Roll::module,"modal_synth",global) && moved(scoped,t,"modal_synth",&maximum)==1 && maximum<=.121f,
                        "A custom die bounds count and depth even with global model switching enabled");
            }
            PatchVariation a(198),b(198);auto old=aether;auto custom=scoped;
            attempt(a,old,Roll::patch,"",global);attempt(b,custom,Roll::patch,"",global);
            custom.diceRanges.clear();
            require(JSON::toString(rackJSON(old))==JSON::toString(rackJSON(custom)),"Whole-patch rolls ignore local dice settings");
            for(const std::string type:{"seq.pattern","seq.performance"}){
                auto d=aether;d.graph.nodes.push_back({"local_score",type,{}});
                d.diceRanges["local_score"]={50,50,4,4};
                require(attempt(rng,d,Roll::module,"local_score",global),"Custom score roll");
                const auto& score=node(d,"local_score");
                if(type=="seq.pattern")require(score.parameters.size()==2,"Half of four selected score edits applied");
                else{
                    auto original=defaultPerformance();int changes=0;
                    for(int t=0;t<performanceTracks;++t)for(int p=0;p<performancePatterns;++p)for(int i=0;i<performanceSteps;++i)
                        if(!(original.tracks[t].patterns[p].steps[i]==score.performance->tracks[t].patterns[p].steps[i]))++changes;
                    require(changes==2,"Performance dice limit changes to two steps");
                }
            }
        }
        // 3. Family Chance 0 excludes a family; per-family Warp sets each family's depth.
        {
            PatchVariation g(13);RollSettings s;s.families[kResonators].chance=0;s.controlsMin=s.controlsMax=6;
            for(int i=0;i<20;++i){auto t=pairing;attempt(g,t,Roll::patch,"",s);require(moved(pairing,t,"physical")==0,"Chance 0 keeps a family out of patch rolls");}
            RollSettings w;w.perFamily=true;w.families[kResonators].warp=10;w.families[kEffects].warp=60;w.controlsMin=w.controlsMax=8;
            for(int i=0;i<20;++i){auto t=pairing;require(attempt(g,t,Roll::patch,"",w),"Warp roll");float h=0,c=0;moved(pairing,t,"physical",&h);moved(pairing,t,"texture",&c);
                require(h<=.1f+1e-3f&&c<=.6f+1e-3f,"Each family stays within its own Warp");}
        }
        // 4. Model change switches models and modes; momentary switches never change.
        {
            PatchVariation g(17);auto weft=starterDocument(47,.25f);std::string id;
            for(const auto& n:weft.graph.nodes)if(n.type=="osc.macro")id=n.id;
            require(!id.empty(),"Weft example has a Weft module");
            const auto& model=spec("osc.macro","model");
            RollSettings on;on.modelChance=100;RollSettings off;off.modelChance=0;
            bool switched=false;
            for(int i=0;i<30;++i){auto t=weft;attempt(g,t,Roll::module,id,on);switched|=value(t,id,model)!=value(weft,id,model);}
            require(switched,"Model change at 100% switches Weft's model");
            for(int i=0;i<30;++i){auto t=weft;attempt(g,t,Roll::module,id,off);require(value(t,id,model)==value(weft,id,model),"Model change at 0% keeps the model");}
            bool resonator=false;const auto& play=spec("resonator.modal_synth","play");const auto& kind=spec("resonator.modal_synth","model");
            for(int i=0;i<40;++i){auto t=aether;attempt(g,t,Roll::module,"modal_synth",on);resonator|=value(t,"modal_synth",kind)!=value(aether,"modal_synth",kind);
                require(value(t,"modal_synth",play)==0,"PLAY never rolls");}
            require(resonator,"Model change reaches Aether's resonator");
        }
        // A saved knob movement on Dual Looping Delay can already be above the current rate maximum.
        {
            RackDocument base;
            const std::string source="move_delay_b_feedback";
            base.graph.nodes={{"tone","osc.sine",{}},{"delay","fx.dual_loop",{}},{source,"mod.lfo",{{"rate",1.295589f}}}};
            base.graph.connections={{{"tone","out"},{"delay","a"}}};
            base.graph.outputs={{"delay","out"}};
            base.graph.modulations={{{source,"out"},{"delay","b_feedback"},.2f}};
            RollSettings s;s.rateMin=.03f;s.rateMax=.5f;s.amount=100;s.controlsMin=s.controlsMax=16;
            s.modulesMax=RollSettings::kAllModules;s.routesMin=s.routesMax=8;s.soundShare=0;
            const auto& rate=spec("mod.lfo","rate");
            PatchVariation g(252);
            for(int run=0;run<48;++run){
                for(auto mode:{Roll::module,Roll::patch}){
                    auto t=base;
                    g.apply(t,mode,source,s,registry);
                    const auto hz=value(t,source,rate);
                    require(hz>=s.rateMin && hz<=s.rateMax,"Vary keeps the delay feedback LFO rate in range");
                }
                auto t=base;
                g.apply(t,Roll::modulation,"",s,registry);
                require(value(t,source,rate)==1.295589f,"Adding routes preserves the existing feedback speed");
                for(size_t i=1;i<t.graph.modulations.size();++i){
                    const auto hz=value(t,t.graph.modulations[i].source.node,rate);
                    require(hz>=s.rateMin && hz<=s.rateMax,"Reused and fresh sources obey movement limits");
                }
            }
            s.rateMin=s.rateMax=.031f;s.modulesMin=s.modulesMax=1;
            for(int i=0;i<12;++i){
                std::string summary;auto pad=g.generatePad(s,registry,summary);
                for(const auto& n:pad.graph.nodes)if(n.type=="mod.lfo")
                    require(value(pad,n.id,rate)==s.rateMax,"Generated pad movements respect a fixed LFO rate");
            }
        }
        // 5. Routes: count, side split, rate and depth ranges, Reroll movements and Reroll routes.
        {
            PatchVariation g(19);bool rerollMoved=false;
            for(int share:{0,100}){
                RollSettings s;s.routesMin=3;s.routesMax=5;s.soundShare=share;s.rateMin=.05f;s.rateMax=.2f;s.depthMin=10;s.depthMax=20;
                for(int i=0;i<10;++i){
                    auto t=pairing;require(attempt(g,t,Roll::modulation,"",s),"Routing roll");
                    const size_t added=t.graph.modulations.size()-pairing.graph.modulations.size();
                    require(added>=3&&added<=5,"Routes min-max bounds a routing roll");
                    for(size_t k=pairing.graph.modulations.size();k<t.graph.modulations.size();++k){
                        const auto& m=t.graph.modulations[k];
                        require((rollFamily(node(t,m.destination.node).type)==kEffects)==(share==0),"Sound share puts routes on the chosen side");
                        require(std::abs(m.amount)>=.1f-1e-5f&&std::abs(m.amount)<=.2f+1e-5f,"Route depth inside its range");
                        if(PatchVariation::rollMovement(m.source.node)){const auto rate=value(t,m.source.node,spec("mod.lfo","rate"));require(rate>=.05f-1e-5f&&rate<=.2f+1e-4f,"New movement rate inside its range");}
                    }
                    RollSettings r=s;r.rateMin=.3f;r.rateMax=.4f;r.depthMin=40;r.depthMax=50;
                    auto again=t;if(!attempt(g,again,Roll::reroll,"",r))continue;
                    require(again.graph.modulations.size()==t.graph.modulations.size(),"Reroll keeps the routes");
                    for(const auto& m:again.graph.modulations)if(PatchVariation::rollMovement(m.source.node)){
                        require(std::abs(m.amount)>=.4f-1e-5f&&std::abs(m.amount)<=.5f+1e-5f,"Reroll redraws depth inside the new range");
                        const auto rate=value(again,m.source.node,spec("mod.lfo","rate"));require(rate>=.3f-1e-5f&&rate<=.4f+1e-4f,"Reroll redraws rate inside the new range");}
                    // Request 212: Reroll routes replaces generated routes with as many new ones; a locked target keeps its route.
                    {
                        std::vector<Modulation> generated;for(const auto& m:t.graph.modulations)if(PatchVariation::rollMovement(m.source.node))generated.push_back(m);
                        auto fresh=t;const auto kept=generated.front();fresh.rollLocks.insert(kept.destination.node+"."+kept.destination.port);
                        if(!attempt(g,fresh,Roll::rerollRoutes,"",s))continue;
                        std::vector<Modulation> after;for(const auto& m:fresh.graph.modulations)if(PatchVariation::rollMovement(m.source.node))after.push_back(m);
                        require(after.size()==generated.size(),"Reroll routes keeps the number of generated routes");
                        require(std::any_of(after.begin(),after.end(),[&](const Modulation& m){return m.source.node==kept.source.node&&m.destination.node==kept.destination.node&&m.destination.port==kept.destination.port&&m.amount==kept.amount;}),
                                "Reroll routes keeps a route onto a locked control");
                        for(const auto& m:fresh.graph.modulations)if(!PatchVariation::rollMovement(m.source.node))
                            require(std::any_of(t.graph.modulations.begin(),t.graph.modulations.end(),[&](const Modulation& o){return o.source.node==m.source.node&&o.destination.node==m.destination.node&&o.destination.port==m.destination.port;}),
                                    "Reroll routes leaves the patch's own movements");
                        for(const auto& node:fresh.graph.nodes)if(PatchVariation::rollMovement(node.id))
                            require(std::any_of(fresh.graph.modulations.begin(),fresh.graph.modulations.end(),[&](const Modulation& m){return m.source.node==node.id;})
                                    ||std::any_of(fresh.graph.connections.begin(),fresh.graph.connections.end(),[&](const Connection& c){return c.source.node==node.id;}),"Reroll routes removes LFOs left unused");
                        bool moved=false;
                        for(const auto& m:after)moved|=std::none_of(generated.begin(),generated.end(),[&](const Modulation& o){return o.destination.node==m.destination.node&&o.destination.port==m.destination.port;});
                        rerollMoved|=moved;
                    }
                }
            }
            require(rerollMoved,"Reroll routes reaches new targets");
        }
        // 6. Chains reach the whole module catalogue and respect family Chance.
        {
            PatchVariation g(23);const std::set<std::string> old{"fx.chorus","fx.delay","fx.reverb","fx.granular_texture","mutable.lowpass","spectral.notch","modal.resonator"};
            std::set<std::string> seen;RollSettings s;s.modulesMin=1;s.modulesMax=2;
            for(int preset:{0,45})for(int i=0;i<25;++i){auto t=starterDocument(preset,.25f);const auto before=t.graph.nodes.size();
                if(!attempt(g,t,Roll::chain,"",s))continue;validateRack(t.graph);for(size_t k=before;k<t.graph.nodes.size();++k)seen.insert(t.graph.nodes[k].type);}
            require(std::any_of(seen.begin(),seen.end(),[&](const std::string& x){return !old.count(x);}),"Chains insert modules beyond the seven generic processors");
            RollSettings only=s;only.families[kEffects].chance=0;only.families[kFilters].chance=0;
            for(int i=0;i<15;++i){auto t=starterDocument(0,.25f);const auto before=t.graph.nodes.size();if(!attempt(g,t,Roll::chain,"",only))continue;
                for(size_t k=before;k<t.graph.nodes.size();++k)require(rollFamily(t.graph.nodes[k].type)==kResonators,"Chains respect family Chance");}
        }
        // 7. Locks: a locked module or control never changes, and locks survive save and recall.
        {
            PatchVariation g(29);auto whole=aether;whole.rollLocks.insert("modal_synth");
            require(!attempt(g,whole,Roll::module,"modal_synth",RollSettings{}),"A locked module refuses a roll");
            auto part=aether;part.rollLocks.insert("modal_synth.damping");RollSettings s;s.amount=100;s.controlsMin=s.controlsMax=16;
            const auto& damping=spec("resonator.modal_synth","damping");
            for(int i=0;i<20;++i){auto t=part;require(attempt(g,t,Roll::module,"modal_synth",s),"Partly locked roll");require(value(t,"modal_synth",damping)==value(part,"modal_synth",damping),"A locked control never changes");}
            require(readRack(rackJSON(part)).rollLocks==part.rollLocks,"Locks survive save and recall");
        }
        // 8. Feedback and resonance stop at 85% of their range.
        {
            PatchVariation g(31);RollSettings s;s.amount=100;s.controlsMin=s.controlsMax=16;const auto& feedback=spec("fx.granular_texture","feedback");
            for(int i=0;i<60;++i){auto t=pairing;attempt(g,t,Roll::module,"texture",s);require(PatchVariation::normalise(feedback,value(t,"texture",feedback))<=.85f+1e-4f,"Feedback capped at 85%");}
        }
        // 9. Level check: rolls on real patches never leave them silent or clipping, and report the change.
        {
            require(!rollVerdict({.026225,.128724f,true},{.026225*std::pow(10.,-19.4/20.),.019f,true}).accepted,
                    "Borderline Halo roll leaves room for the next grain performance");
            // Yan's settings when he heard silence (request 185).
            RollSettings bold;bold.amount=83;bold.controlsMin=12;bold.controlsMax=16;bold.modulesMin=3;bold.modulesMax=8;bold.modelChance=46;
            for(int preset:{45,46,42}){
                require(loadFactory(preset),"Level-check fixture loads");drain();
                const auto baseline=probe(document);
                for(int i=0;i<5;++i){
                    const auto result=rollForCheck(Roll::patch,"",bold);drain();
                    if(!rollUndo)continue;   // a refused roll changes nothing
                    require(result.contains("level"),"A roll reports its level change");
                    const auto after=probe(document);
                    if(!(after.rms>=baseline.rms*.1 && after.rms>=std::pow(10.0,-54/20.0) && after.peak<.99f))
                        throw std::runtime_error("Roll level regression on preset "+std::to_string(preset)+": baseline RMS "+std::to_string(baseline.rms)+", peak "+std::to_string(baseline.peak)+", rolled RMS "+std::to_string(after.rms)+", peak "+std::to_string(after.peak)+", "+result.toStdString());
                    undoRoll();drain();
                }
            }
        }
        // 10. The panel: every control present, wheel never edits, settings persist.
        {
            require(loadFactory(46),"Panel fixture");drain();
            showVariations("modal_synth");
            require(variations&&variations->find("Amount")&&variations->find("Model change")&&variations->find("Rate min")&&variations->find("Amount max")
                    &&variations->familySlider(kEffects,true),"Roll range controls present");
            for(const auto* name:{"Rate min","Rate max","Amount min","Amount max"})
                require(variations->find(name)->isVisible(),"LFO ranges available on main Randomise page");
            variations->find("Rate max")->setValue(.43,sendNotificationSync);
            variations->find("Amount max")->setValue(23,sendNotificationSync);
            require(std::abs(rollSettings().rateMax-.43f)<.001f && rollSettings().depthMax==23,"Main LFO ranges edit saved roll settings");
            for(auto* sl:variations->sliders())require(!sl->isScrollWheelEnabled(),"Scroll wheel never edits a roll range");
            variations->find("Amount")->setValue(64,sendNotificationSync);
            require(rollSettings().amount==64,"Roll ranges persist in the preferences");
            {FileOutputStream stream(directory.getChildFile("roll-ranges-panel.png"));stream.setPosition(0);stream.truncate();
             require(PNGImageFormat().writeImageToStream(variations->createComponentSnapshot(variations->getLocalBounds()),stream),"Roll ranges capture");}
            ToggleButton* prefer=nullptr;
            for(auto* c:variations->getChildren())if(auto* toggle=dynamic_cast<ToggleButton*>(c);toggle && toggle->getButtonText()=="Prefer ranges from favourites")prefer=toggle;
            require(prefer && prefer->isVisible() && !prefer->getToggleState(),"Favourite ranges available and initially off");
            prefer->setToggleState(true,sendNotificationSync);
            require(rollSettings().preferFavourites,"Favourite range checkbox persists");
            prefer->setToggleState(false,sendNotificationSync);
            ToggleButton* even=nullptr;
            for(auto* c:variations->getChildren())if(auto* toggle=dynamic_cast<ToggleButton*>(c);toggle && toggle->getButtonText()=="Even device odds")even=toggle;
            require(even && even->isVisible(),"Even device odds visible on Randomise");
            even->setToggleState(true,sendNotificationSync);
            require(rollSettings().evenDevices,"even weighting persists");
            {
                auto settings=rollSettings();settings.families[kSources]={1,35,true};settings.families[kResonators]={100,35,true};
                PatchVariation generator(264);
                std::map<std::string,int> tally;
                for(int i=0;i<7000;++i)++tally[generator.drawStarter(settings)];
                require(tally.size()==PatchVariation::sourceDevices().size()+3,"one entry per starter including the analog pad");
                String report="starter,draws\n";
                for(const auto& [id,n]:tally){
                    require(std::abs(n-7000.0/tally.size())<.22*7000/tally.size(),"equal starter odds with unequal family weights");
                    report<<String(id)<<","<<n<<"\n";
                }
                require(directory.getChildFile("even-device-draws.csv").replaceWithText(report),"distribution receipt");
                settings.families[kSources].included=false;
                for(int i=0;i<64;++i)require(rollFamily(generator.drawStarter(settings))==kResonators,"disabled family excluded");
                settings.families[kSources].included=true;settings.families[kResonators].chance=0;
                for(int i=0;i<64;++i)require(generator.drawStarter(settings).find("resonator.")!=0,"zero chance excluded");
            }
            even->setToggleState(false,sendNotificationSync);
            require(!rollSettings().evenDevices,"family weighting restored");
            auto button=[&](const String& name)->TextButton&{
                for(auto* child:variations->getChildren())if(auto* b=dynamic_cast<TextButton*>(child);b&&b->getButtonText()==name)return *b;
                throw std::runtime_error("Missing roll button: "+name.toStdString());
            };
            const auto original=JSON::toString(rackJSON(document)),key=String(presetKey);
            require(!variations->moduleRow("modal_synth")->isShowing() && button("Add routes").isVisible(),"Main actions have distinct scopes");
            button("Module & wiring").setToggleState(true,sendNotificationSync);
            require(variations->moduleRow("modal_synth")->isShowing() && button("Connect a free input").isVisible() && !button("Add routes").isVisible(),"Tools show module and wiring scopes");
            auto* aetherRow=variations->moduleRow("modal_synth");
            require(aetherRow && !aetherRow->lock.getToggleState(),"Aether starts unlocked");
            clickVisibleDie(aetherRow->die,ModifierKeys::rightButtonModifier);
            require(diceEditor && diceEditor->isShowing() && variations->isShowing() &&
                    !diceEditor->custom.getToggleState(),"Module list opens dice settings over Randomise");
            auto* diceBox=diceEditor->findParentComponentOfClass<CallOutBox>();
            diceBox->exitModalState(0);diceBox->setVisible(false);
            aetherRow->lock.onClick();
            auto* aetherCard=hardware.find("modal_synth");
            require(document.rollLocks.count("modal_synth") && !aetherRow->die.isEnabled() && aetherCard->rollLockButton.getToggleState(),"List lock also locks rack dice");
            aetherRow->bypass.onClick();
            const auto recalled=readRack(rackJSON(document));
            require(node(recalled,"modal_synth").bypassed && handles.at("modal_synth")->bypassed && !aetherCard->bypassButton.getToggleState() &&
                    aetherRow->lock.getToggleState(),"Bypass syncs with the module, saves and leaves the lock intact");
            {FileOutputStream stream(directory.getChildFile("roll-module-wiring.png"));stream.setPosition(0);stream.truncate();
             require(PNGImageFormat().writeImageToStream(variations->createComponentSnapshot(variations->getLocalBounds()),stream),"Module tools capture");}
            {   // Request 220: the power switch is grey while bypassed and peach while on.
                auto image=aetherCard->createComponentSnapshot(aetherCard->getLocalBounds());FileOutputStream stream(directory.getChildFile("power-bypassed.png"));stream.setPosition(0);stream.truncate();
                require(PNGImageFormat().writeImageToStream(image,stream)&&aetherCard->bypassButton.findColour(TextButton::buttonColourId)==Colour(0xff6c7377),"Bypassed power switch capture");}
            aetherCard->bypassButton.onClick();
            require(aetherRow->bypass.getToggleState() && !handles.at("modal_synth")->bypassed && aetherCard->bypassButton.getToggleState(),
                    "Module re-enable reaches the list and live runtime, and the power switch lights");
            {auto image=aetherCard->createComponentSnapshot(aetherCard->getLocalBounds());FileOutputStream stream(directory.getChildFile("power-on.png"));stream.setPosition(0);stream.truncate();
             require(PNGImageFormat().writeImageToStream(image,stream),"Power switch on capture");}
            aetherCard->rollLockButton.onClick();
            require(!aetherRow->lock.getToggleState() && aetherRow->die.isEnabled(),"Rack unlock updates the list");
            button("Patch").setToggleState(true,sendNotificationSync);
            button("Effects").setToggleState(false,sendNotificationSync);
            require(!rollSettings().families[kEffects].included && rollSettings().families[kEffects].chance==100,"Family toggle preserves its chance");
            button("Family weights").setToggleState(true,sendNotificationSync);
            require(variations->find("Rate min")->isVisible()&&!variations->familySlider(kEffects,false)->isEnabled(),"Advanced tab shows ranges and excluded families");
            {FileOutputStream stream(directory.getChildFile("roll-family-ranges.png"));stream.setPosition(0);stream.truncate();
             require(PNGImageFormat().writeImageToStream(variations->createComponentSnapshot(variations->getLocalBounds()),stream),"Family ranges capture");}
            button("Sources").setToggleState(false,sendNotificationSync);
            button("Resonators").setToggleState(false,sendNotificationSync);
            button("Generate new patch").onClick();waitForRollCheck();
            require(!rollUndo && JSON::toString(rackJSON(document))==original,"Incompatible family selection leaves the sounding patch intact");
            button("Resonators").setToggleState(true,sendNotificationSync);
            ScopedValueSetter<bool> simulatedOutput(running,true);
            prepareToPlay(480,48000);
            button("Generate new patch").onClick();waitForRollCheck();drain();
            require(rollUndo && presetKey.empty() && document.info.tags==std::vector<std::string>{"generated"},"Generate installs an unsaved patch");
            require(std::none_of(document.graph.nodes.begin(),document.graph.nodes.end(),[](const NodeSpec& n){return rollFamily(n.type)==kEffects;}),"Generation respects excluded family");
            AudioBuffer<float> outputBlock(2,480);
            double sum=0;
            for(int i=0;i<300;++i){
                player.collect();getNextAudioBlock({&outputBlock,0,480});
                if(i>=2)for(int ch=0;ch<2;++ch){const double rms=outputBlock.getRMSLevel(ch,0,480);sum+=rms*rms;}
            }
            require(std::sqrt(sum/596)>.005,"Generate button produces stereo output without a supplied note or running transport");
            button("Undo last roll").onClick();drain();
            require(presetKey==key.toStdString()&&JSON::toString(rackJSON(document))==original,"Undo restores preset identity and contents");
            if(auto* box=variations->findParentComponentOfClass<CallOutBox>()){box->setVisible(false);box->dismiss();}
            storeRollSettings(RollSettings{});
        }
        {
            setView("modular",false);
            add.onClick();
            require(moduleBrowser && moduleBrowser->shown().size()==panels().size(),"Add module opens the full catalogue");
            FileOutputStream capture(directory.getChildFile("module-browser.png"));capture.setPosition(0);capture.truncate();
            require(PNGImageFormat().writeImageToStream(moduleBrowser->createComponentSnapshot(moduleBrowser->getLocalBounds()),capture),"Module catalogue capture");
            moduleBrowser->setSortByName(true);
            auto entries=moduleBrowser->shown();
            require(std::is_sorted(entries.begin(),entries.end(),[](const auto& a,const auto& b){
                return String(panel(a).name).compareNatural(String(panel(b).name))<0;}),"Alphabetical module list");
            moduleBrowser->setFamily(optiui::kFamilyEffects);moduleBrowser->setSearch("no matching module");
            require(moduleBrowser->shown().empty(),"Search and family filters intersect");
            moduleBrowser->setSearch("Texture synthesizer");
            require(moduleBrowser->shown()==std::vector<std::string>{"fx.granular_texture"},"Search resolves the model by name");
            // Request 306: the design a port follows is searchable.
            moduleBrowser->setFamily(-1);moduleBrowser->setSearch("braids");
            require(moduleBrowser->shown()==std::vector<std::string>{"osc.skein"},"Search finds a port by the design it follows");
            moduleBrowser->setFamily(optiui::kFamilyEffects);moduleBrowser->setSearch("Texture synthesizer");
            const auto count=document.graph.nodes.size();moduleBrowser->addSelected();drain();
            require(document.graph.nodes.size()==count+1&&modelOf(selected)=="fx.granular_texture","Add installs the selected module");
        }
        {
            require(loadFactory(46),"Module dice fixture");drain();
            addModule("resonator.modal_synth");drain(); // Same model, different selected instance.
            toggleRollLock("modal_synth.damping");
            const auto before=document;
            const auto previous=JSON::toString(rackJSON(before));
            auto* card=hardware.find("modal_synth");
            require(card && card->rollButton.isVisible() && card->rollButton.isEnabled(),"Aether has a roll button");
            require(!card->rollButton.getBounds().intersects(card->menuButton.getBounds()) &&
                    !card->rollButton.getBounds().intersects(card->choice.getBounds()),"Dice clears the model selector and row menu");
            while(auto* modal=Component::getCurrentlyModalComponent()){modal->exitModalState(0);modal->setVisible(false);}
            setView("modular",false);focusMode.setToggleState(false,dontSendNotification);resized();
            // A visible button on a partially scrolled, unselected card.
            const auto position=hardware.getLocalPoint(&card->rollButton,card->rollButton.getLocalBounds().getCentre());
            rackView.setViewPosition(std::max(0,position.x-100),card->getY());
            const auto visibleArea=rackView.getViewPosition();const auto selectedBefore=selected;
            clickVisibleDie(card->rollButton);waitForRollCheck();
            require(rackView.getViewPosition()==visibleArea && selected==selectedBefore,"Module die keeps the rack and current selection in place");
            if(!rollUndo || moved(before,document,"modal_synth")==0)throw std::runtime_error("Module click failed: "+status.getText().toStdString());
            const auto& params=panel("resonator.modal_synth").parameters;
            int liveChanges=0;
            for(size_t i=0;i<params.size();++i){
                const auto& p=params[i];const auto v=value(document,"modal_synth",p);
                if(value(before,"modal_synth",p)==v)continue;
                require(handles.at("modal_synth")->values[i].load()==v,"Clicked die publishes every edit to DSP");
                require(std::abs(card->control(p.id)->slider.getValue()-v)<.001,"Clicked die updates its displayed knob");
                ++liveChanges;
            }
            require(liveChanges>0,"A module roll updates live and displayed controls");
            auto other=document;
            for(auto& n:other.graph.nodes)if(n.id=="modal_synth")n=node(before,"modal_synth");
            require(JSON::toString(rackJSON(other))==previous,"Everything outside the target survives the roll");
            require(value(before,"modal_synth",spec("resonator.modal_synth","damping"))==
                    value(document,"modal_synth",spec("resonator.modal_synth","damping")),"Module dice preserves a locked knob");
            undoRoll();require(JSON::toString(rackJSON(document))==previous,"Module dice undo restores exact patch");
            selectNode("modal_synth");
            require(editor.rollButton.isVisible() && editor.rollButton.getTitle()=="Roll modal_synth","Focus dice follows selection");
            toggleRollLock("modal_synth");
            require(card->rollLockButton.getToggleState() && editor.rollLockButton.getToggleState() && !card->rollButton.isEnabled() && !editor.rollButton.isEnabled(),"Rack and focus dice reflect module lock");
            toggleRollLock("modal_synth");
            FileOutputStream stream(directory.getChildFile("module-dice.png"));stream.setPosition(0);stream.truncate();
            require(PNGImageFormat().writeImageToStream(card->createComponentSnapshot(card->getLocalBounds()),stream),"Capture the module dice");
        }
        {
            RackDocument sound;
            sound.graph.nodes={{"voice","osc.variable",{{"shape",.4f},{"sync",1.f}}}};
            sound.graph.outputs={{"voice","out"}};
            sound.panel.sections={{"Timbre",{{"voice","shape","Shape"}}}};
            require(commit(sound,"voice"),"Audible section die fixture");drain();setView("panel",false);
            std::function<TextButton*(Component&)> findDie=[&](Component& c)->TextButton*{
                if(c.getTitle()=="Roll voice")return dynamic_cast<TextButton*>(&c);
                for(auto* child:c.getChildren())if(auto* die=findDie(*child))return die;
                return nullptr;
            };
            auto* die=findDie(synthPanel);
            require(die && die->isShowing(),"Synth section exposes its die");
            const auto saved=rollSettings();auto one=saved;one.controlsMin=one.controlsMax=1;one.amount=75;one.perFamily=false;
            storeRollSettings(one);
            auto played=[&]{
                std::array<float,2400> samples{};
                Runtime voice(document.graph);voice.render(samples.data(),int(samples.size()),{57,.8f,true,true});
                return samples;
            };
            const auto before=played();
            const bool transport=player.playing.load();
            clickVisibleDie(*die,ModifierKeys::rightButtonModifier);
            require(diceEditor && diceEditor->isShowing() && !diceEditor->custom.getToggleState() &&
                    diceEditor->values().amountMax==75,"Right-click opens dice settings with inherited values");
            require(document.diceRanges.empty() && played()==before && player.playing.load()==transport,"Opening dice settings preserves playback and the patch");
            diceEditor->routing.setToggleState(true,sendNotificationSync);
            require(readRack(rackJSON(document)).routingDice.count("voice") && !diceEditor->custom.isEnabled(),"Routing die selection survives recall");
            diceEditor->routing.setToggleState(false,sendNotificationSync);
            diceEditor->custom.setToggleState(true,sendNotificationSync);
            for(const auto& field:diceEditor->fields)require(!field.isScrollWheelEnabled(),"Scrolling never edits local dice settings");
            diceEditor->fields[0].setValue(10,sendNotificationSync);
            diceEditor->fields[1].setValue(20,sendNotificationSync);
            const auto recalled=readRack(JSON::parse(JSON::toString(rackJSON(document))));
            const auto& local=recalled.diceRanges.at("voice");
            require(local.amountMin==10 && local.amountMax==20 && local.countMin==1 && local.countMax==1,"Module dice range survives saving the patch");
            {
                FileOutputStream image(directory.getChildFile("module-dice-editor.png"));
                image.setPosition(0);image.truncate();
                require(PNGImageFormat().writeImageToStream(diceEditor->createComponentSnapshot(diceEditor->getLocalBounds()),image),"Module dice editor capture");
            }
            auto closeEditor=[&]{auto* box=diceEditor->findParentComponentOfClass<CallOutBox>();box->exitModalState(0);box->setVisible(false);};
            closeEditor();
            clickVisibleDie(*die);waitForRollCheck();
            const auto shape=nodeParameter(document.graph,"voice","shape",.4f);
            require(shape!=.4f && std::abs(synthPanel.control("voice","shape")->slider.getValue()-shape)<.001,
                    "One-control roll changes the knob on the clicked section");
            require(played()!=before,"Playing the same note after the module roll yields different audio");
            require(status.getText().contains("Shape"),"Targeted roll reports the changed knob");
            require(std::abs(shape-.4f)<=.201f,"Button roll obeys the module amount range");
            undoRoll();require(played()==before,"Undo restores the original waveform");
            clickVisibleDie(*die,ModifierKeys::ctrlModifier|ModifierKeys::leftButtonModifier);
            require(diceEditor->custom.getToggleState() && diceEditor->values().amountMax==20,"Control-click reopens this module's range");
            diceEditor->custom.setToggleState(false,sendNotificationSync);
            require(document.diceRanges.empty() && diceEditor->values().amountMax==75,"Switching to inherited settings restores global limits");
            closeEditor();storeRollSettings(saved);
        }
        require(directory.getChildFile("roll-ranges-check.txt").replaceWithText(
            "PASS: module dice context clicks, per-instance amount and count, score edit limits, save/recall and inheritance; Amount 0/20/100, controls count, family Chance and Warp, model change, routes count/side/rate/depth and reroll, "
            "chains beyond the old catalogue with family Chance, locks with recall, feedback cap, level check on three factory patches, panel and persistence.\n"),
            "Write roll ranges receipt");
    }
    // Native smoke checks and screenshots; no audio device is opened.
    void snapshots(const File& directory) {
        offlineChecks=true;   // request 218: notes in checks must not open the audio device
        stopTimer();directory.createDirectory();
        auto require=[](bool ok,const char* why){if(!ok)throw std::runtime_error(why);};
        {
            require(loadFactory(46),"Open Aether variation fixture");
            const auto original=JSON::toString(rackJSON(document),true);
            const auto sequenceHandle=handles.at("sequence");
            showVariations("modal_synth");
            TextButton *vary=nullptr,*back=nullptr;
            for(auto* child:variations->getChildren())if(auto* b=dynamic_cast<TextButton*>(child)){
                if(b->getButtonText()=="Module & wiring")b->setToggleState(true,sendNotificationSync);
                if(b->getButtonText()=="Undo last roll")back=b;
            }
            if(auto* row=variations->moduleRow("modal_synth"))vary=&row->die;
            require(vary && vary->isShowing() && back && !back->isEnabled(),"Variation controls and initial undo state");
            clickVisibleDie(*vary);waitForRollCheck();require(rollUndo && back->isEnabled(),"Panel rolls the chosen module");
            {
                FileOutputStream stream(directory.getChildFile("variation-panel.png"));
                stream.setPosition(0);stream.truncate();
                require(PNGImageFormat().writeImageToStream(variations->createComponentSnapshot(variations->getLocalBounds()),stream),"Variation panel capture");
            }
            back->onClick();require(!rollUndo && JSON::toString(rackJSON(document),true)==original,"Panel restores the sound");
            if(auto* box=variations->findParentComponentOfClass<CallOutBox>()){box->setVisible(false);box->dismiss();}

            RollSettings fixed;fixed.modulesMin=fixed.modulesMax=2;fixed.routesMin=fixed.routesMax=1;
            for(auto mode:{Roll::module,Roll::patch,Roll::subset,Roll::modulation,Roll::chain}){
                const auto count=document.graph.nodes.size();
                variation=PatchVariation(uint32_t(216+int(mode)));
                const auto result=rollForCheck(mode,"modal_synth",fixed);
                if(!rollUndo)throw std::runtime_error("Aether variation mode "+std::to_string(int(mode))+": "+result.toStdString());
                require(handles.at("sequence")==sequenceHandle,"Variation retained the playing sequencer");
                require(JSON::toString(rackJSON(document),true)!=original,"Roll changed saved sound");
                require(readRack(rackJSON(document)).graph.nodes.size()==document.graph.nodes.size(),"Variation recalls as a patch");
                if(mode==Roll::chain)require(document.graph.nodes.size()==count+2,"Fixed chain count");
                if(mode==Roll::module){
                    const auto& n=*std::find_if(document.graph.nodes.begin(),document.graph.nodes.end(),[](const auto& v){return v.id=="modal_synth";});
                    const auto& specs=panel(n.type).parameters;
                    for(const auto& p:n.parameters){
                        const auto idx=std::find_if(specs.begin(),specs.end(),[&](const auto& v){return v.id==p.first;})-specs.begin();
                        require(handles.at(n.id)->values[size_t(idx)].load()==p.second,"Module roll reached live DSP");
                    }
                }
                undoRoll();require(!rollUndo && JSON::toString(rackJSON(document),true)==original,"Restore exact patch after roll");
            }
            auto cableFixture=starterDocument(45,.25f);
            cableFixture.graph.nodes.push_back({"sum","utility.stereo_mix",{}});
            cableFixture.graph.connections.push_back({{"modal_synth","out"},{"sum","a"}});
            cableFixture.graph.outputs={{"sum","out"}};
            require(commit(std::move(cableFixture),"sum"),"Open audio cable fixture");
            rollForCheck(Roll::cable,"",fixed);
            require(rollUndo && document.graph.connections.size()==rollUndo->before.graph.connections.size()+1,"Compatible audio cable added");
            undoRoll();
            // Exercise both mono and stereo inserts and the entire offered count range.
            for(int length=1;length<=8;++length)for(int preset:{0,45}){
                auto trial=starterDocument(preset,.25f);const auto count=trial.graph.nodes.size();
                PatchVariation generator(uint32_t(length*31+preset));
                RollSettings span;span.modulesMin=span.modulesMax=length;
                generator.apply(trial,Roll::chain,"",span,registry);
                validateRack(trial.graph);require(trial.graph.nodes.size()==count+size_t(length),"Chain obeys count");
                Runtime playback(trial.graph);float l[256],r[256];playback.render(l,r,256,{57,.8f,true,true});
                for(int i=0;i<256;++i)require(std::isfinite(l[i]) && std::isfinite(r[i]),"Finite chain render");
            }
            require(directory.getChildFile("variation-check.txt").replaceWithText("PASS: module, patch, range, modulation, audio cable, mono/stereo chains 1 through 8, live controls, sequencer continuity, recall and undo.\n"),"Write variation receipt");
            rollRangeChecks(directory);
            rollResponsivenessCheck(directory);
            knobScrollCheck(directory);
            cvCableChecks(directory);
            patchMatrixChecks(directory);
            rollClarityChecks(directory);
            headerChecks(directory);
            optidrummerChecks(directory);
            layerChecks(directory);
            categoryTagChecks(directory);
            presetBackupChecks(directory);
            multiChecks(directory);
            grainSamplerChecks(directory);
            carillonChecks(directory);
            murmurChecks(directory);
            warpsChecks(directory);
            skeinChecks(directory);
            examplePatchChecks(directory);
            classicPatchChecks(directory);
            for(int id:{74,75}){
                const auto patch=factoryDocument(id,RackDocument{}.gain);
                const auto saved=JSON::toString(rackJSON(patch));
                auto recalled=readRack(JSON::parse(saved));
                require(recalled.info.name==patch.info.name && recalled.tempo==patch.tempo &&
                        *recalled.graph.nodes.front().performance==*patch.graph.nodes.front().performance &&
                        std::is_permutation(recalled.graph.nodes[1].parameters.begin(),recalled.graph.nodes[1].parameters.end(),
                                            patch.graph.nodes[1].parameters.begin(),patch.graph.nodes[1].parameters.end()) &&
                        recalled.graph.connections.size()==patch.graph.connections.size(),"Spans sequence, controls and wiring round-trip");
                const auto heard=rollListen(recalled);
                if(!heard.finite || heard.rms<.006 || heard.peak>=.99)
                    throw std::runtime_error("Spans factory "+std::to_string(id)+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak));
                require(directory.getChildFile("spans-"+String(id)+".optisynth").replaceWithText(saved),"Spans saved patch for render comparison");
            }
            require(loadFactory(74),"Load Held and released from Browse");
            const auto heldDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(20);
            while(loading && std::chrono::steady_clock::now()<heldDeadline){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
            require(!loading,"Load Held and released");
            focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
            auto* bow=hardware.find("bow");
            require(bow && bow->isShowing(),"Held and released rack panel");
            bow->tickMovement();
            require(bow->control("slider3")->label.getText()=="ATTACK" && bow->control("slider6")->label.getText()=="RELEASE" &&
                    !bow->control("slider2")->isVisible() && !bow->control("pot5")->isVisible(),"Envelope and unused controls match this patch");
            require(bow->getHeight()==bow->naturalSize().getHeight(),"Spans stays compact beside taller modules");
            auto& fader=bow->control("slider3")->slider;
            require(std::abs(fader.getPositionOfValue(1)-fader.getPositionOfValue(0))>=60,"Usable vertical fader travel");
            {
                FileOutputStream stream(directory.getChildFile("spans-held-card.png"));
                stream.setPosition(0);stream.truncate();
                require(PNGImageFormat().writeImageToStream(bow->createComponentSnapshot(bow->getLocalBounds()),stream),"Held and released faceplate");
            }
            // Exercise the actual type menu and loop switch on a disposable card.
            ModulePanel edit("all");Values edited;
            edit.show("mod.segments",edited,{});
            auto* type=edit.control("type2")->segmentChoice.get();
            type->setSelectedId(2,sendNotificationSync);edit.tickMovement();
            require(edited["mod.segments"]["type2"]==1 && edit.control("pot2")->isVisible(),"Selecting Step enables Glide and writes the segment type");
            type->setSelectedId(1,sendNotificationSync);edit.tickMovement();
            require(!edit.control("slider2")->isVisible(),"Isolated ramp waits for a gate");
            edit.control("loop2")->toggle.setToggleState(true,sendNotificationSync);edit.tickMovement();
            require(edit.control("slider2")->isVisible() && edit.control("slider2")->label.getText()=="RATE","Loop starts a free ramp LFO");
            require(loadFactory(75),"Load Three-step lantern from Browse");
            const auto spansDeadline=std::chrono::steady_clock::now()+std::chrono::seconds(20);
            while(loading && std::chrono::steady_clock::now()<spansDeadline){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
            require(!loading,"Load Three-step lantern");
            focusMode.setToggleState(false,dontSendNotification);setView("modular",false);resized();
            auto* spansCard=hardware.find("steps");
            require(spansCard && spansCard->isShowing(),"Spans in the rack");
            spansCard->tickMovement();
            require(spansCard->spansGateMask()==17 && spansCard->control("pot1")->label.getText()=="DIRECTION","Pitch group and separate pluck group");
            require(spansCard->control("slider2")->movementAvailable,"Spans slider supports movement");
            {
                FileOutputStream stream(directory.getChildFile("spans-lantern-card.png"));
                stream.setPosition(0);stream.truncate();
                require(PNGImageFormat().writeImageToStream(spansCard->createComponentSnapshot(spansCard->getLocalBounds()),stream),"Spans wired faceplate");
            }
            for(int id:{72,73}){
                auto patch=factoryDocument(id,RackDocument{}.gain);
                const auto heard=rollListen(patch);
                if(!heard.finite || heard.rms<.008 || heard.peak>=.99)
                    throw std::runtime_error("Estuary factory "+std::to_string(id)+" rms "+std::to_string(heard.rms)+" peak "+std::to_string(heard.peak));
                std::printf("Estuary factory %d: rms %.4f peak %.4f\n",id,heard.rms,heard.peak);
            }
            marblesChecks(directory);
        }
        TextEditor typingField;
        for(char c:std::string(TypingKeyboard::keys)+"ZX")
            require(optiui::handlesPlayingKey(KeyPress(c),true,this),"Performance note or octave key fell through to macOS");
        require(!optiui::handlesPlayingKey(KeyPress('A'),false,this)
                && !optiui::handlesPlayingKey(KeyPress('A'),true,&typingField)
                && !optiui::handlesPlayingKey(KeyPress('S',ModifierKeys::commandModifier,0),true,this)
                && !optiui::handlesPlayingKey(KeyPress('B'),true,this),"Typing gate consumed text, shortcut or unmapped key");
        require(commit({rackPreset(3),.25f},"source"),"Load two-oscillator starter");
        const auto second=handles.at("second")->values[0].load();
        editor.knobs[0]->slider.setValue(2,sendNotificationSync);
        require(handles.at("source")->values[0].load()==2&&handles.at("second")->values[0].load()==second,"Independent instance controls");
        auto* visibleSource=hardware.find("source");
        if(!visibleSource||std::abs(visibleSource->knobs[0]->slider.getValue()-2)>1e-5)
            throw std::runtime_error("Rack/focus synchronization: rack="+std::to_string(visibleSource?visibleSource->knobs[0]->slider.getValue():-999)+", focus="+std::to_string(editor.knobs[0]->slider.getValue()));
        visibleSource->knobs[0]->slider.setValue(3,sendNotificationSync);
        require(handles.at("source")->values[0].load()==3&&handles.at("second")->values[0].load()==second,"Visible rack controls independent");
        auto serial=JSON::toString(rackJSON(document));auto recalled=readRack(JSON::parse(serial));
        auto render=[](const GraphSpec& graph){Runtime r(graph);std::vector<float> out(48000);r.render(out.data(),24000,{48,.8f,true,true});r.render(out.data()+24000,24000,{48,.8f,false,false});return out;};
        require(render(document.graph)==render(recalled.graph),"Rack recall audio differs");
        auto bad=document;setRackConnection(bad.graph,{"filter","in"},{"vca","out"});
        require(!commit(bad,selected)&&JSON::toString(rackJSON(document))==serial,"Invalid edit changed document");
        const auto originalCount=document.graph.nodes.size();addModule("osc.sine");
        require(document.graph.nodes.size()==originalCount+1&&!handles.at(selected),"Added module should be dormant");
        removeSelected();require(document.graph.nodes.size()==originalCount,"Remove dormant module");
        selectNode("filter");
        // The rows persist and only grow with the largest module selected so far; check this module's own ports.
        require(editor.instance=="filter"&&type(editor.current).inputs.size()==2&&inputs.size()>=2,"Filter routing inputs");
        inputs[1]->choice.setSelectedId(1,sendNotificationSync); // optional control disconnect
        require(std::none_of(document.graph.connections.begin(),document.graph.connections.end(),[](const Connection& c){return c.destination.node=="filter"&&c.destination.port=="mod";}),"Disconnect control");
        selectNode("filter");int envelopeId=0;
        for(size_t i=0;i<inputs[1]->ports.size();++i)if(inputs[1]->ports[i].node=="envelope")envelopeId=int(i)+1;
        require(envelopeId>0,"Compatible control output available");inputs[1]->choice.setSelectedId(envelopeId,sendNotificationSync);
        require(std::any_of(document.graph.connections.begin(),document.graph.connections.end(),[](const Connection& c){return c.destination.node=="filter"&&c.destination.port=="mod";}),"Reconnect control");
        applySocketChoice("filter",{"mod",SignalType::Control,false},false,1,{});
        require(!hardware.find("filter")->jacks[1]->connected,"Socket disconnect indicator");
        applySocketChoice("filter",{"mod",SignalType::Control,false},false,10,{{"envelope","out"}});
        require(hardware.find("filter")->jacks[1]->connected,"Socket reconnect indicator");
        require(hardware.find("filter")->jacks[1]->getTooltip().contains("envelope.out"),"Socket source tooltip");
        applySocketChoice("filter",{"out",SignalType::Audio,false},true,10,{{"filter","in"}});
        require(hardware.find("filter")->jacks[0]->getTooltip().contains("mixer.out"),"Socket cycle retains prior source");
        require(replaceModule("source","osc.sine"),"Replace module");
        require(hardware.find("source")->current=="osc.sine"&&hardware.find("source")->knobs.size()==2,"Contextual replacement panel");
        // Request 72: every module card at three densities. Controls sit inside the card's grid area,
        // never overlap, and are at least as wide as their label and every value they can show.
        for(const auto& spec:panels())for(int density:{32,38,44,52,60}){
            ModulePanel test("all");Values values;test.instance="layout";test.knob=density;test.show(spec.type,values,{});test.setSize(test.naturalSize().getWidth(),test.naturalSize().getHeight());
            for(size_t i=0;i<test.knobs.size();++i){if(!test.knobs[i]->isVisible())continue;const auto bounds=test.knobs[i]->getBounds();
                require(bounds.getY()>=test.content.getY()&&bounds.getBottom()<=test.content.getBottom()&&bounds.getX()>=ModulePanel::pad-1&&bounds.getRight()<=test.getWidth()-ModulePanel::pad+1,"Module control bounds");
                if(bounds.getWidth()<test.knobs[i]->textWidth())throw std::runtime_error("Module control text fits: "+spec.type+" / "+test.knobs[i]->label.getText().toStdString()+" width "+std::to_string(bounds.getWidth())+" < "+std::to_string(test.knobs[i]->textWidth())+" at knob "+std::to_string(density));
                for(size_t j=i+1;j<test.knobs.size();++j)if(test.knobs[j]->isVisible())require(!bounds.intersects(test.knobs[j]->getBounds()),"Module controls overlap");
            }
            for(const auto& jack:test.jacks){
                require(test.getLocalBounds().contains(jack->getBounds()),"Socket inside module");
                require(jack->getY()>=test.content.getBottom(),"Socket bank clears controls");
            }
            if(test.plate){
                std::set<std::string> placed;
                for(const auto& row:*test.plate)for(const auto& id:row.parameters)require(placed.insert(id).second,"Unique panel control");
                require(placed.size()==test.knobs.size(),"Every parameter visible on faceplate");
                if(density==44){
                    auto image=test.createComponentSnapshot(test.getLocalBounds());
                    FileOutputStream stream(directory.getChildFile(String(spec.type)+"-faceplate.png"));
                    stream.setPosition(0);stream.truncate();
                    require(stream.openedOk()&&PNGImageFormat().writeImageToStream(image,stream),"Faceplate preview");
                }
            }
            if(test.hasCustomFace()){
                // Requests 137, 151 and 165: every Mala, Halo, Cumulus and Aether parameter has a knob, switch or lit button, inside the face, none overlapping.
                std::vector<juce::Component*> parts;
                if(test.isTape())parts={&test.freezeButton,&test.seedButton,&test.qualityButton,&test.assignButton};
                else if(test.isHalo())parts={&test.polyButton,&test.modelButton};
                else if(test.isWeft())parts={&test.weftLeft,&test.weftRight,&test.weftLadder};   // request 167: two buttons and the ladder set Model
                else if(test.isAether())parts={&test.playButton};
                else if(test.isCarillon()){for(auto* b:test.carillonButtons())parts.push_back(b);parts.push_back(&test.carRing);}
                else parts={&test.cloudFreeze,&test.blendButton};
                for(auto& k:test.knobs)if(k->isVisible())parts.push_back(k.get());
                // Weft: two buttons and the ladder set one Model control. Carillon (request 245): two Rotate buttons set Rotation (+1),
                // two Scale buttons set Scale (+1), six Forbid buttons and Clear set the mask (+6), six Q buttons set twelve Q-lock
                // controls (-6), and the ring shows the result (+1).
                require(parts.size()==test.knobs.size()+(test.isWeft()?2:test.isCarillon()?3:0),"Every custom-face parameter has a control or button");
                for(size_t i=0;i<parts.size();++i){
                    const auto r=parts[i]->getBounds();
                    require(r.getY()>=test.content.getY()&&r.getBottom()<=test.content.getBottom()&&r.getX()>=ModulePanel::pad-1&&r.getRight()<=test.getWidth()-ModulePanel::pad+1,"Custom-face control inside the face");
                    for(size_t j=i+1;j<parts.size();++j)require(!r.intersects(parts[j]->getBounds()),"Custom-face controls do not overlap");
                }
                if(density==44){
                    auto image=test.createComponentSnapshot(test.getLocalBounds());
                    FileOutputStream stream(directory.getChildFile(String(spec.type)+"-faceplate.png"));
                    stream.setPosition(0);stream.truncate();
                    require(stream.openedOk()&&PNGImageFormat().writeImageToStream(image,stream),"Custom faceplate preview");
                }
            }
        }
        {
            const auto doc=starterDocument(51,.25f);
            require(commit(doc,"memory"),"Memory loom preset loads");
            auto* card=hardware.find("memory");
            require(card && card->memoryStrip && card->memoryStrip->isVisible(),"Memory face exposes both capture lanes");
            require(card->control("seed")&&!card->control("seed")->isSwitch,"Memory seed exposes its full numeric range");
            player.restart();player.playing=true;
            std::array<float,480> block{};
            float peak=0;
            for(int chunk=0;chunk<900;++chunk){player.render(block.data(),int(block.size()));for(float v:block)peak=std::max(peak,std::abs(v));}
            auto h=handles.at("memory");const int heard=h->laneHeads[1].load();
            require(heard>0 && peak>.01f && peak<1,"Passing thread plays and evolves with headroom");
            card->memoryStrip->capture(1,false);
            require(int(h->values[MemPitchTake].load())==heard && h->values[MemPitchDrift].load()==0,"Catch copies heard pitch memory and locks it");
            card->memoryStrip->capture(0,true);
            auto recalled=readRack(rackJSON(document));Runtime engine(recalled.graph);
            require(engine.controls("memory")->values[MemPitchTake].load()==heard && engine.controls("memory")->values[MemRhythmTake].load()==1,"Both lane takes persist across JSON recall");
            auto image=card->createComponentSnapshot(card->getLocalBounds());
            FileOutputStream stream(directory.getChildFile("memory-loom-playing.png"));stream.setPosition(0);stream.truncate();
            require(stream.openedOk()&&PNGImageFormat().writeImageToStream(image,stream),"Playing memory strip capture");
            player.playing=false;player.restart();
        }
        // Exercise explicit old-format import using the actual 0.0.2 keys.
        const auto legacy=JSON::parse(R"({"format":"optisynth.instrument","version":1,"source":"modal.voice","envelope":"spectral.ahdsfr","filter":"spectral.lowpass","amplitudeEnvelope":true,"filterEnvelope":true,"gain":0.25,"parameters":{"modal.voice":{"decay":0.7},"spectral.lowpass":{"cutoff_hz":1800}}})");
        auto imported=readRack(legacy);auto expected=instrumentPatch("modal.voice","spectral.ahdsfr","spectral.lowpass",true,true);
        for(auto& n:expected.nodes){if(n.id=="source")n.parameters={{"decay",.7f}};if(n.id=="filter")n.parameters={{"cutoff_hz",1800}};}
        require(render(imported.graph)==render(expected),"Legacy patch sound changed");
        auto capture=[&](const String& name){auto image=createComponentSnapshot(getLocalBounds());FileOutputStream stream(directory.getChildFile(name));require(stream.openedOk(),"Snapshot file");stream.setPosition(0);stream.truncate();require(PNGImageFormat().writeImageToStream(image,stream),"PNG export");};
        commit({rackPreset(0),.25f},"source");setView("modular",false);
        require(cablesButton.isVisible() && hardware.showCables &&
                hardware.cables.size()==document.graph.connections.size(),"Rack displays all socket routes by default");
        capture("hardware-rack.png");
        setSize(1120,800);capture("patch-cables-minimum.png");setSize(1440,940);
        auto jack=[&](std::string node,std::string port,bool output)->Jack&{
            for(auto& j:hardware.find(node)->jacks)if(j->port.id==port && j->output==output)return *j;
            throw std::runtime_error("Missing test socket "+node+"."+port);
        };
        auto dropPlug=[&](Jack& start,juce::Point<int> screen,Jack* expected){
            const auto origin=start.socket().toFloat();
            const auto dest=start.getLocalPoint(nullptr,screen).toFloat();
            const auto now=Time::getCurrentTime();
            auto event=[&](juce::Point<float> pos,bool dragged){
                return MouseEvent(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys::leftButtonModifier,
                                  1,0,0,0,0,&start,&start,now,origin,now,1,dragged);
            };
            MouseListener& mouse=start;
            mouse.mouseDown(event(origin,false));mouse.mouseDrag(event(dest,true));
            require(hardware.held==&start && hardware.target==expected,"Cable drag target");
            mouse.mouseUp(event(dest,true));hardware.flushCableEdit();
        };
        auto drag=[&](Jack& start,Jack& end,bool valid){
            dropPlug(start,end.localPointToGlobal(end.socket()),valid?&end:nullptr);
        };
        auto checkedPatch=JSON::toString(rackJSON(document));
        drag(jack("source","out",true),jack("filter","mod",false),false);
        require(JSON::toString(rackJSON(document))==checkedPatch,"Mismatched cable changed patch");
        applySocketChoice("filter",{"mod",SignalType::Control,false},false,1,{});
        const auto disconnected=hardware.cables.size();
        for(bool reverse:{true,false}){
            auto& input=jack("filter","mod",false);auto& out=jack("envelope","out",true);
            if(reverse)drag(input,out,true);else drag(out,input,true);
            require(hardware.cables.size()==disconnected+1 && jack("filter","mod",false).getTooltip().contains("envelope.out"),
                    "Dragging in either direction reconnects the envelope");
            if(reverse)applySocketChoice("filter",{"mod",SignalType::Control,false},false,1,{});
        }
        // Move one branch of a fanned-out envelope. Dropping on a control cancels.
        auto& modInput=jack("filter","mod",false);
        auto* rackCutoff=hardware.find("filter")->control("cutoff_hz");
        const auto beforeMove=JSON::toString(rackJSON(document));
        dropPlug(modInput,rackCutoff->localPointToGlobal(rackCutoff->getLocalBounds().getCentre()),nullptr);
        require(JSON::toString(rackJSON(document))==beforeMove,"Drop on a knob preserved existing cable");
        drag(modInput,jack("source","bend",false),true);
        require(!jack("filter","mod",false).connected && jack("source","bend",false).connected &&
                jack("vca","gain",false).connected,"Moving one cable retained the other branch");
        drag(jack("source","bend",false),jack("filter","mod",false),true);
        // A new source replaces just this input. An invalid feedback move keeps the graph.
        drag(jack("vca","in",false),jack("source","out",true),true);
        require(jack("vca","in",false).getTooltip().contains("source.out"),"Moved the source end");
        drag(jack("vca","in",false),jack("filter","out",true),true);
        const auto beforeCycle=JSON::toString(rackJSON(document));
        drag(jack("filter","in",false),jack("vca","out",true),true);
        require(JSON::toString(rackJSON(document))==beforeCycle,"Rejected reroute preserved both ends");
        const auto empty=rackView.localPointToGlobal(juce::Point<int>{rackView.getMaximumVisibleWidth()-30,rackView.getMaximumVisibleHeight()-20});
        dropPlug(jack("vca","gain",false),empty,nullptr);
        const auto silent=render(readRack(rackJSON(document)).graph);
        require(!jack("vca","gain",false).connected && std::all_of(silent.begin(),silent.end(),[](float v){return v==0;}),"Unplug from active VCA and recall silence");
        drag(jack("envelope","out",true),jack("vca","gain",false),true);
        {
            auto demo=readRack(rackJSON(factoryDocument(81,.5f)));
            const auto wet=rollRender(demo);
            require(wet.loudness.finite && wet.loudness.rms>.005,"Recalled Reed current plays");
            setRackConnection(demo.graph,{"depth","gain"},{});
            const auto dry=rollRender(demo);
            require(dry.loudness.rms>.005 && rollDifference(wet.samples,dry.samples)>-42,
                    "The envelope controlling LFO depth changes Reed current audibly");
        }
        auto checkCableLayout=[&]{
            for(const auto& c:hardware.cables){
                PathFlatteningIterator path(c.path);
                require(!c.path.isEmpty(),"Cable has a laid-out path");
                while(path.next())for(const auto& m:hardware.modules){
                    const auto body=m->content.translated(m->getX(),m->getY()).toFloat().expanded(1.f);
                    require(!body.intersects(Line<float>(path.x1,path.y1,path.x2,path.y2)),"Cable crossing a module control area");
                }
            }
        };
        checkCableLayout();
        {
            const auto saved=document;
            RackDocument fixture;
            fixture.graph.nodes={{"lfo1","mod.lfo",{}},{"lfo2","mod.lfo",{}},
                {"amp1","utility.vca",{}},{"amp2","utility.vca",{}},{"amp3","utility.vca",{}},{"tone","analog.vco",{}}};
            fixture.graph.connections={{{"lfo1","out"},{"amp1","gain"}},{{"lfo2","out"},{"amp2","gain"}},
                {{"tone","out"},{"amp1","in"}},{{"amp1","out"},{"amp2","in"}}};
            fixture.graph.outputs={{"amp2","out"}};
            require(commit(fixture,"tone"),"Load stacked rack fixture");
            for(int density:densityKnobs){
                hardware.knob=density;
                for(const auto& m:hardware.modules)m->knob=density;
                auto* lfo=hardware.find("lfo1");auto* amp=hardware.find("amp1");
                const int width=lfo->naturalSize().getWidth()+amp->naturalSize().getWidth()+2*HardwareRack::margin+2*HardwareRack::gap;
                hardware.arrange(width);
                require(hardware.find("lfo2")->getHeight()==lfo->getHeight()
                    && 2*(lfo->getHeight()+HardwareRack::gap)==3*(amp->getHeight()+HardwareRack::gap),"Standard half and third pitches");
                std::set<int> tops;
                for(const auto& m:hardware.modules){
                    require(m->getBounds().getHeight()>=m->naturalSize().getHeight(),"Natural control and socket clearance");
                    for(const auto& n:hardware.modules)if(m!=n)require(!m->getBounds().intersects(n->getBounds()),"Stacked panels overlap");
                    require(!m->getBounds().intersects(hardware.addTile.getBounds()),"Add module tile overlaps a panel");
                    tops.insert(m->getY());
                }
                require(tops.size()>2 && std::any_of(hardware.modules.begin(),hardware.modules.end(),[&](const auto& m){
                    return m->getY()>hardware.shelfTops.at(m.get());}),"Compact modules fill a column");
                checkCableLayout();
            }
            setDensity(44);
            for(int w:{1120,1440}){
                setSize(w,840);arrangeRack();rackView.setViewPosition(0,0);
                checkCableLayout();capture("rack-masonry-"+String(w)+".png");
            }
            require(commit(saved,"filter"),"Restore cable gesture fixture");
        }
        cablesButton.setToggleState(false,sendNotificationSync);
        require(!hardware.showCables && hardware.cables.size()==disconnected+1,"Hiding cables preserves the patch");
        cablesButton.setToggleState(true,sendNotificationSync);
        require(directory.getChildFile("patch-cables-checks.txt").replaceWithText(
            "PASS: native jack gestures in both directions, detach, both reroute directions, fan-out preserved, invalid drops, recall and silent VCA, control clearance.\n"),"Cable check receipt");
        selectNode("filter");focusMode.setToggleState(true,dontSendNotification);resized();capture("hardware-filter-focus.png");
        focusMode.setToggleState(false,dontSendNotification);commit({rackPreset(2),.25f},"resonator");capture("hardware-resonator.png");
        setSize(1120,800);commit({rackPreset(1),.25f},"envelope");capture("hardware-minimum.png");
        auto* decay=hardware.find("source")->control("decay");
        require(decay->movementAvailable && !decay->movement.assigned && decay->links.empty(),"Decay offers movement");
        const auto dryModal=render(document.graph);
        showMovement(MovementView::rack,{"source","decay"});closeMovement();   // the first click assigns
        const auto lfoId=document.graph.modulations.back().source.node;
        decay=hardware.find("source")->control("decay");
        require(privateMovementSource(lfoId) && decay->movement.assigned && decay->links.size()==1 && decay->links[0].route>=0
                && selected=="envelope","Decay movement adds a private LFO and route without leaving the module");
        const auto wetModal=render(readRack(rackJSON(document)).graph);
        double delta=0;for(size_t i=0;i<wetModal.size();++i)delta+=std::abs(wetModal[i]-dryModal[i]);
        require(delta>1,"Movement changes rendered modal decay");
        setMovementDepth(decay->links[0],0);require(render(document.graph)==dryModal,"Zero movement depth restores original modal audio");
        setMovementDepth(hardware.find("source")->control("decay")->links[0],.2f);
        const auto nodeCount=document.graph.nodes.size();
        auto* reopened=showMovement(MovementView::rack,{"source","decay"});
        require(reopened && reopened->rowCount()==1 && document.graph.nodes.size()==nodeCount,"The wave button reopens the existing movement");
        capture("modal-decay-movement-editor.png");closeMovement();
        checkCableLayout();capture("modal-decay-movement.png");
        commit({rackPreset(0),.25f},"filter");replaceModule("filter","spectral.lowpass");capture("hardware-spectral-minimum.png");
        setSize(1440,940);commit({rackPreset(3),.25f},"second");capture("hardware-two-oscillators.png");
        auto drain=[&]{const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(10);while(loading&&std::chrono::steady_clock::now()<end){collectSamples();std::this_thread::sleep_for(std::chrono::milliseconds(1));}require(!loading,"Sample worker timed out");};
        auto sampleAudio=[](const RackDocument& d){Runtime r(d.graph,sampleBank(d));std::vector<float> x(48000);r.render(x.data(),24000,{48,.8f,true,true});r.render(x.data()+24000,24000,{48,.8f,false,false});return x;};
        require(commit(starterDocument(4,.25f),"source"),"Sample starter queued");drain();
        require(document.samples.at("source").data&&hardware.find("source")->sample,"Loaded waveform asset");capture("sample-resonator.png");
        require(commit(starterDocument(5,.25f),"source"),"Parallel starter queued");drain();capture("sample-parallel.png");
        const File fixture=directory.getChildFile("sample-native-fixture.wav");
        auto writeFixture=[&](float scale){std::ofstream stream(fixture.getFullPathName().toStdString(),std::ios::binary);require(bool(stream),"Native fixture write");
            auto u16=[&](uint16_t v){stream.put(char(v&255));stream.put(char(v>>8));};auto u32=[&](uint32_t v){u16(v&65535);u16(v>>16);};
            auto sample=demoSample();stream.write("RIFF",4);u32(36+uint32_t(sample->mono.size())*2);stream.write("WAVEfmt ",8);u32(16);u16(1);u16(1);u32(48000);u32(96000);u16(2);u16(16);stream.write("data",4);u32(uint32_t(sample->mono.size())*2);for(float f:sample->mono)u16(uint16_t(int16_t(f*scale*32767)));
        };
        writeFixture(.7f);auto* samplePanel=hardware.find("source");
        require(samplePanel->isInterestedInFileDrag({fixture.getFullPathName()})&&!samplePanel->isInterestedInFileDrag({"not-a-wave.txt"}),"WAV drag interest");
        auto drop=samplePanel->sampleDropped;drop(fixture);drain();
        require(document.samples.at("source").path==fixture.getFullPathName().toStdString(),"WAV drop callback loading");
        editor.knobs[5]->toggle.setToggleState(true,dontSendNotification);editor.knobs[5]->toggle.onClick();
        require(handles.at("source")->values[5].load()==1&&hardware.find("source")->knobs[5]->toggle.getToggleState(),"Loop toggle synchronization");
        setParameter("source","start",.05f); // saved parameter change; UI callbacks tested above
        auto sampleSerial=JSON::toString(rackJSON(document));auto before=sampleAudio(document);
        require(commit(readRack(JSON::parse(sampleSerial)),"source"),"Sample recall queued");drain();
        require(before==sampleAudio(document)&&JSON::toString(rackJSON(document))==sampleSerial,"External sample recall audio/metadata");
        setSize(1120,800);capture("sample-minimum.png");
        writeFixture(.5f);commit(readRack(JSON::parse(sampleSerial)),"source");drain();
        require(status.getText().contains("changed")&&JSON::toString(rackJSON(document))==sampleSerial,"Changed sample preserves playing patch");
        auto mixed=document;mixed.graph.nodes.push_back({"another","sample.player",{}});mixed.graph.outputs.push_back({"another","out"});mixed.samples["another"]=document.samples.at("source");
        mixed.samples["source"]={fixture.getFullPathName().toStdString(),{}, {}};prepareSamples(mixed);
        require(mixed.samples["source"].fingerprint!=mixed.samples["another"].fingerprint,"Explicit reload cannot reuse another instance's cached audio");
        auto missing=document;missing.samples["source"]={directory.getChildFile("does-not-exist.wav").getFullPathName().toStdString(),{}, {}};
        commit(missing,"source");drain();require(status.getText().contains("Cannot open")&&JSON::toString(rackJSON(document))==sampleSerial,"Missing sample preserves playing patch");
        auto dormant=document;dormant.graph.nodes.push_back({"dormant","sample.player",{}});dormant.samples["dormant"]=missing.samples["source"];
        require(commit(dormant,"source")&&!loading&&!document.samples["dormant"].data,"Dormant missing file does not load");
        auto activated=document;activated.graph.outputs={{"dormant","out"}};commit(activated,"dormant");drain();require(document.graph.outputs[0].node!="dormant","Failed activation keeps previous output");
        commit(missing,"source");setParameter("source","level",.6f);require(!loading,"Editing cancels pending load");
        std::this_thread::sleep_for(std::chrono::milliseconds(10));collectSamples();require(document.samples.at("source").data!=nullptr,"Cancelled load cannot replace patch");
        SampleLoader newest;newest.submit(missing,"obsolete");newest.submit(starterDocument(4,.25f),"newest");
        std::optional<SampleLoader::Result> latest;for(int i=0;i<10000&&!latest;++i){latest=newest.take();std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        require(latest&&latest->preferred=="newest"&&latest->runtime&&latest->error.empty(),"Only newest worker result published");
        auto oldRack=rackJSON({rackPreset(0),.25f,{}});oldRack.getDynamicObject()->setProperty("version",1);oldRack.getDynamicObject()->removeProperty("samples");require(render(readRack(oldRack).graph)==render(rackPreset(0)),"Version one rack import unchanged");
        auto v2=oldRack;v2.getDynamicObject()->setProperty("version",2);v2.getDynamicObject()->setProperty("samples",juce::var(new juce::DynamicObject));require(render(readRack(v2).graph)==render(rackPreset(0)),"Version two rack import unchanged");
        setSize(1440,940);require(commit(starterDocument(6,.25f),"spectral")&&loading,"Spectral prepares in worker");drain();
        {
            const Endpoint rate{"lfo","rate"};
            auto oscillator=handles.at("lfo");
            showMovement(MovementView::rack,rate);
            require(loading && bool(pendingMovementEditor),"First click waits for the Spectral graph worker");
            drain();closeMovement();
            const auto links=movementLinks(document.graph,"mod.lfo",rate.node,rate.port);
            require(links.size()==1 && handles.at("lfo")==oscillator,"Worker completes just one movement edit on the existing patch");
            removeMovement(MovementView::rack,rate,links.front());drain();closeMovement();
        }
        {
            const auto exact=JSON::toString(rackJSON(document),true);
            RollSettings one;one.routesMin=one.routesMax=1;
            rollForCheck(Roll::modulation,"",one);require(loading,"Spectral routing roll uses its worker");
            drain();require(rollUndo && document.graph.modulations.size()==2,"Background roll installed with undo");
            undoRoll();require(loading,"Spectral roll undo uses its worker");drain();
            require(!rollUndo && JSON::toString(rackJSON(document),true)==exact,"Background undo restores the exact embedded patch");
        }
        require(document.spectral.at("spectral")->tables[0]&&activeCount==2,"Whole Spectral and external LFO active");
        auto* spectralPanel=hardware.find("spectral");require(spectralPanel&&spectralPanel->jacks.size()==19&&spectralPanel->presetName.getText().contains("Spectral"),"Contextual full-engine panel");
        spectralPanel->section.setSelectedId(2,sendNotificationSync);capture("spectral-stereo.png");
        showMatrix();matrixWindow->editor->editDepth(0,.23f);require(document.graph.modulations[0].amount==.23f&&routeHandles->amounts[0].load()==.23f,"Live depth updates stored route");
        matrixWindow->tabs->show(false);
        {auto image=matrixWindow->editor->createComponentSnapshot(matrixWindow->editor->getLocalBounds());FileOutputStream stream(directory.getChildFile("spectral-matrix.png"));require(stream.openedOk(),"Matrix snapshot file");stream.setPosition(0);stream.truncate();require(PNGImageFormat().writeImageToStream(image,stream),"Matrix screenshot");}
        matrixWindow->setVisible(false);
        spectralPanel->knobs[3]->slider.setValue(2500,sendNotificationSync);
        require(handles.at("spectral")->values[3].load()==2500&&editor.knobs[3]->slider.getValue()==2500,"Spectral live controls synchronize");
        auto spectralSerial=JSON::toString(rackJSON(document));auto spectralRecall=readRack(JSON::parse(spectralSerial));
        require(partials::patchText(spectralRecall.spectral.at("spectral")->patch)==partials::patchText(document.spectral.at("spectral")->patch)&&spectralRecall.graph.modulations.size()==1,"Full embedded patch and routes recalled");
        auto stereoAudio=[](const RackDocument& d){Runtime r(d.graph,sampleBank(d),d.spectral);std::vector<float> x(4800),y(4800);r.render(x.data(),y.data(),4800,{48,.8f,true,true});x.insert(x.end(),y.begin(),y.end());return x;};
        require(stereoAudio(document)==stereoAudio(spectralRecall),"Full-engine rack stereo audio recall");
        auto cycle=document;cycle.graph.modulations.push_back({{"spectral","lfo1"},{"lfo","depth"},.2f});require(!commit(cycle,"spectral")&&JSON::toString(rackJSON(document))==spectralSerial,"Matrix cycle keeps current state");
        auto broken=JSON::parse(spectralSerial);broken.getDynamicObject()->getProperty("spectral").getDynamicObject()->setProperty("spectral","not a patch");bool failed=false;
        try{readRack(broken);}catch(const std::exception&){failed=true;}require(failed,"Malformed embedded engine rejected");
        const auto presetFile=directory.getChildFile("spectral-native-fixture.ptch");auto patch=spectralDemoPatch();patch.name="Native imported preset";std::string error;
        require(partials::savePatch(presetFile.getFullPathName().toStdString(),patch,error),"Write first-party preset fixture");loadSpectral("spectral",presetFile);drain();
        require(document.spectral.at("spectral")->patch.name==patch.name,"Worker preset import installed whole state");
        auto preserved=JSON::toString(rackJSON(document));loadSpectral("spectral",directory.getChildFile("missing.ptch"));drain();require(JSON::toString(rackJSON(document))==preserved&&status.getText().contains("missing"),"Failed preset keeps playing graph");
        auto pending=starterDocument(6,.25f);commit(pending,"spectral");setParameter("spectral","main_volume",-9);require(!loading,"Spectral load cancelled by scalar edit");
        commit(starterDocument(7,.25f),"spectral");drain();
        require(hardware.find("spectral")->knobs[48]->getAlpha()==1.f&&hardware.find("spectral")->jacks[1]->connected,"Exported LFO rate and socket show active routing");
        capture("spectral-resonator.png");
        setSize(1120,800);selectNode("spectral");hardware.find("spectral")->section.setSelectedId(2,sendNotificationSync);capture("spectral-minimum.png");
        require(directory.getChildFile("spectral-check.txt").replaceWithText("PASS: background full-engine load; stereo; active LFO routing; matrix live depth; preset control synchronisation; complete embedded state and stereo audio recall; cycle/malformed-state rejection; imported preset worker; missing-file preservation; cancellation; explicit mono adapter; four native captures. No audio device opened.\n"),"Write Spectral UI receipt");
        for(int model=0;model<3;++model){
            require(commit(starterDocument(8+model,.25f),"sequence"),"Sequencer starter");
            require(hardware.find("sequence")->sequence&&editor.sequence,"Contextual sequencer editors");
            auto* sequence=hardware.find("sequence")->sequence.get();
            sequence->selectStep(model==1?0:2);sequence->pitchControl().setValue(72,sendNotificationSync);
            const auto key=model==1?"pitch":"step3_pitch";const auto& ps=panel(document.graph.nodes.front().type).parameters;
            const auto index=std::find_if(ps.begin(),ps.end(),[&](const Parameter& p){return p.id==key;})-ps.begin();
            require(handles.at("sequence")->values[size_t(index)].load()==72,"Visible sequencer edit reaches DSP");
            editor.sequence->selectStep(model==1?0:2);require(editor.sequence->pitchControl().getValue()==72,"Rack/focus selected-step synchronization");
            if(model==0){
                auto* full=sequence->openPerformanceEditor(false);require(full!=nullptr,"Large Pattern editor");full->selectStep(2);full->pitchControl().setValue(79,sendNotificationSync);
                require(handles.at("sequence")->values[patternIndex(2,Pitch)]==79,"Large editor pitch reaches DSP");full->undo();require(handles.at("sequence")->values[patternIndex(2,Pitch)]==72,"Undo restores pitch");full->redo();require(handles.at("sequence")->values[patternIndex(2,Pitch)]==79,"Redo restores pitch");full->undo();
                full->copy();full->selectStep(18);full->paste();require(handles.at("sequence")->values[patternIndex(18,Pitch)]==72,"Clipboard reaches later pages");full->undo();
                setParameter("sequence","step1_lock",1);const float protectedPitch=handles.at("sequence")->values[patternIndex(0,Pitch)].load();full->generate(0);require(handles.at("sequence")->values[patternIndex(0,Pitch)]==protectedPitch,"Generator protects locked steps");full->undo();
                full->duplicate();require(handles.at("sequence")->values[PatLength]==32,"Pattern duplication extends loop");full->undo();require(handles.at("sequence")->values[PatLength]==16,"Undo restores loop length");
                require((handles.at("sequence")->editRevision.load()&1)==0,"Editor transactions complete");
            }
            tempo.setValue(137.5,sendNotificationSync);const auto saved=rackJSON(document);const auto recalled=readRack(saved);
            require(recalled.tempo==137.5f,"Transport tempo recall");
            auto renderSequence=[](const RackDocument& d){Runtime r(d.graph);r.clock.tempo(d.tempo);r.clock.play(true);std::vector<float> out(48000);r.render(out.data(),int(out.size()),{});return out;};
            require(renderSequence(document)==renderSequence(recalled),"Sequencer native state/audio recall");
            auto old=JSON::parse(JSON::toString(saved));old.getDynamicObject()->setProperty("version",3);old.getDynamicObject()->removeProperty("tempo");
            require(readRack(old).tempo==120,"Version 3 rack defaults transport tempo");
            auto badTempo=JSON::parse(JSON::toString(saved));badTempo.getDynamicObject()->setProperty("tempo",0);bool rejected=false;try{readRack(badTempo);}catch(const std::exception&){rejected=true;}require(rejected,"Invalid tempo rejected");
            require(directory.getChildFile("sequencer-"+String(model)+".optisynth").replaceWithText(JSON::toString(saved)),"Saved sequencer starter fixture");
            player.playing=true;player.restart();std::array<float,480> clockAudio;
            for(int i=0;i<8;++i){player.collect();player.render(clockAudio.data(),int(clockAudio.size()));}
            require(handles.at("sequence")->playhead.load()>=0,"Player publishes routed playhead");
            sequence->pollPlayhead();editor.sequence->pollPlayhead();updateTransport();
            focusMode.setToggleState(true,dontSendNotification);resized();capture("sequencer-"+String(model)+"-focus.png");
            focusMode.setToggleState(false,dontSendNotification);resized();capture("sequencer-"+String(model)+"-rack.png");
            player.playing=false;updateTransport();require(sequence->displayedStep()==-1&&editor.sequence->displayedStep()==-1,"Stop clears stale UI playhead before another audio callback");
            player.render(clockAudio.data(),int(clockAudio.size()));require(handles.at("sequence")->playhead.load()==-1,"Native transport stop");
        }
        setSize(1120,800);resized();capture("sequencer-minimum.png");setSize(1440,940);resized();
        for(int preset=11;preset<=12;++preset){
            require(commit(starterDocument(preset,.25f),"sequence"),"Motion starter queued");drain();require(document.graph.modulations.size()==2,"Both CV lanes assigned");
            auto* full=hardware.find("sequence")->sequence->openPerformanceEditor(false);require(full!=nullptr,"Motion editor ready");
            auto renderMotion=[](const RackDocument& d){Runtime r(d.graph,{},d.spectral);r.clock.tempo(d.tempo);r.clock.play(true);std::vector<float> x(96000),y(96000);r.render(x.data(),y.data(),96000,{});x.insert(x.end(),y.begin(),y.end());return x;};
            auto saved=rackJSON(document);auto restored=readRack(saved);prepareSamples(restored);const auto sound=renderMotion(document);require(sound==renderMotion(restored),"Motion state and stereo audio recall");require(std::any_of(sound.begin(),sound.end(),[](float x){return std::abs(x)>.001f;}),"Motion starter audible offline");
            require(directory.getChildFile("motion-"+String(preset)+".optisynth").replaceWithText(JSON::toString(saved)),"Save Motion preset");
            player.playing=true;player.restart();std::array<float,480> audioBlock;for(int i=0;i<90;++i){player.collect();player.render(audioBlock.data(),480);}updateTransport();
            auto captureFull=[&](const String& name){auto image=full->createComponentSnapshot(full->getLocalBounds());FileOutputStream stream(directory.getChildFile(name));require(stream.openedOk(),"Motion screenshot file");stream.setPosition(0);stream.truncate();require(PNGImageFormat().writeImageToStream(image,stream),"Motion screenshot");};
            captureFull("motion-"+String(preset)+".png");full->selectStep(31);captureFull("motion-page-2-"+String(preset)+".png");full->setSize(1120,800);captureFull("motion-minimum-"+String(preset)+".png");
            player.playing=false;updateTransport();player.render(audioBlock.data(),480);
        }
        require(directory.getChildFile("motion-check.txt").replaceWithText("PASS: large editor edits; undo/redo; page clipboard; generator locks; loop duplication; completed atomic transactions; both CV routes; two stereo FX starters with identical state/audio recall; six native captures. No audio device opened.\n"),"Write Motion receipt");
        require(directory.getChildFile("sequencer-check.txt").replaceWithText("PASS: three contextual native editors; selected-step rack/focus edits reach DSP; full sequence and tempo recall with identical audio; v3 compatibility; invalid tempo rejection; Player clock and stop; seven sequencer captures. No audio device opened.\n"),"Write sequencer receipt");
        // Pad starters (requests 57-58): voice group, analog modules and FX; offline chord renders.
        for(int pad=0;pad<4;++pad){
            require(commit(starterDocument(pad<2?15+pad:17+pad,.25f),"filter"),"Pad starter loads");drain();
            require(hardware.find("voices")&&hardware.find("filter")&&hardware.find("reverb"),"Pad modules shown in the rack");
            const String name=String(std::array<const char*,4>{"pad-ob-swell","pad-prophet","pad-xpander","pad-harmonic-drone"}[size_t(pad)]);
            capture(name+".png");
            auto renderPad=[](const RackDocument& d){
                Runtime r(d.graph);
                const int frames=48000*12,release=48000*8;
                std::vector<float> l(static_cast<size_t>(frames)),rr(static_cast<size_t>(frames));
                NoteEventBlock on,off;on.begin(quantum);off.begin(quantum);
                for(int k:{48,55,60,64,67}){on.push({0,1,uint64_t(k)+1,NoteEventKind::On,k,.7f});off.push({0,1,uint64_t(k)+1,NoteEventKind::Off,k,0});}
                for(int i=0;i<frames;i+=quantum)r.render(l.data()+i,rr.data()+i,quantum,Note{},nullptr,i==0?&on:i==release?&off:nullptr);
                l.insert(l.end(),rr.begin(),rr.end());return l;};
            const auto sound=renderPad(document);
            require(sound==renderPad(readRack(rackJSON(document))),"Pad state and stereo audio recall");
            float peak=0;for(float x:sound)peak=std::max(peak,std::abs(x));
            std::fprintf(stderr,"Pad %d raw peak %.3f, at app gain 0.25: %.3f\n",pad,peak,peak*.25f);
            require(peak>.01f&&peak*document.gain<.95f,"Pad chord audible without clipping at the app output gain");
            const int frames=int(sound.size()/2);
            AudioBuffer<float> buffer(2,frames);
            for(int i=0;i<frames;++i){buffer.setSample(0,i,sound[size_t(i)]);buffer.setSample(1,i,sound[size_t(frames+i)]);}
            const auto wav=directory.getChildFile(name+".wav");wav.deleteFile();
            auto* stream=wav.createOutputStream().release();WavAudioFormat format;
            std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream,48000,2,24,{},0));
            if(!writer)delete stream;
            require(writer&&writer->writeFromAudioSampleBuffer(buffer,0,frames),"Write pad WAV");
        }
        require(directory.getChildFile("pad-check.txt").replaceWithText("PASS: all four pad starters (OB, Prophet poly-mod, Xpander unison/glide, harmonic drone) load and display; five-note chord held 8 s then released; identical stereo audio after JSON recall; audible without clipping; WAVs written. No audio device opened.\n"),"Write pad receipt");
        // Request 71: preset catalogue and browser, synth-panel view, rack zoom.
        setSize(1440,940);resized();
        require(prefs.file().isAChildOf(directory)&&browser.libraryFolder().isAChildOf(directory),"Snapshot settings and library stay inside the snapshot folder");
        browser.setKeepSequence(false);prefs.set("viewPolicy",String("patch"));
        {std::set<int> starters;
            for(const auto& f:factoryPresets()){starters.insert(f.starter);
                require(std::find(presetCategories().begin(),presetCategories().end(),f.info.category)!=presetCategories().end()&&!f.info.tags.empty()&&!f.info.description.empty(),("Factory metadata complete for "+f.info.name+" ("+f.info.category+")").c_str());
                for(const auto& t:f.info.tags)if(normaliseTag(t)!=t)throw std::runtime_error("Factory tag normalised: "+f.info.name+" / "+t);}
            require(starters.size()==factoryPresets().size()&&*starters.begin()==0&&starters.count(27)&&starters.count(28)&&starters.count(29)&&starters.count(40)&&starters.count(41)&&starters.count(42)&&starters.count(45)&&starters.count(46)&&starters.count(47)&&starters.count(48),"Factory catalogue lists every starter once");}
        {
            const auto newest=std::max_element(factoryPresets().begin(),factoryPresets().end(),[](const FactoryPreset& a,const FactoryPreset& b){return a.updatedSeconds<b.updatedSeconds;});
            require(browser.visibleEntry(0).factory()&&browser.visibleEntry(0).updated==juce::Time(newest->updatedSeconds*1000),"Newest factory revision comes first");
            require(browser.step("factory:26",1)->updated<=browser.entry("factory:26")->updated,"Audition arrows follow date order");
            for(int preset:{28,29}){
                require(loadFactory(preset),"Load measured drum preset");drain();
                const bool barrel=preset==29;
                auto doc=readRack(rackJSON(document));prepareSamples(doc);
                const auto model=barrel?"drum.pakhawaj":"drum.frame";
                const auto samples=sampleBank(doc);
                const auto prefix=barrel?String("Pakhawaj"):String("Frame drum");
                require(synthPanel.control("head","couple")&&synthPanel.control("head","area")&&synthPanel.layoutSound(),
                        "Hand and coupled body controls on playable panel");
                capture(barrel?"pakhawaj-panel.png":"frame-drum-panel.png");
                auto writeAudio=[&](File file,const AudioBuffer<float>& buffer){
                    file.deleteFile();auto stream=file.createOutputStream();WavAudioFormat fmt;
                    std::unique_ptr<AudioFormatWriter> writer(fmt.createWriterFor(stream.get(),48000,buffer.getNumChannels(),24,{},0));
                    if(writer)stream.release();
                    require(writer&&writer->writeFromAudioSampleBuffer(buffer,0,buffer.getNumSamples()),"Write dry hand drum render");
                };
                auto phrase=[&](const SampleBank& bank){
                    Runtime r(doc.graph,bank);r.clock.tempo(doc.tempo);r.clock.play(true);
                    const int beats=barrel?24:16;
                    const int frames=int(48000.*60*beats/doc.tempo);
                    AudioBuffer<float> sound(2,frames);
                    r.render(sound.getWritePointer(0),sound.getWritePointer(1),frames,{});
                    sound.applyGain(doc.gain);
                    require(sound.getMagnitude(0,frames)>.025f&&sound.getMagnitude(0,frames)<.95f,"Audible dry phrase with headroom");
                    return sound;
                };
                writeAudio(directory.getChildFile(prefix+" - dry phrase.wav"),phrase(samples));
                if(!barrel&&!samples.empty()){
                    require(samples.size()==doc.samples.size(),"Mapped contact files resolved");
                    writeAudio(directory.getChildFile(prefix+" - synthesis only.wav"),phrase({}));
                }
                auto* launcher=synthPanel.strokeMapLauncher();
                require(launcher!=nullptr,"Playable panel exposes the stroke map");
                launcher->onClick();
                auto* map=drumMapBox?dynamic_cast<DrumStrokeMap*>(drumMapBox->getChildComponent(0)):nullptr;
                require(map && map->getNumChildComponents()==30,"Thirty editable type / position / force cells");
                if(!barrel)capture("frame-drum-stroke-map.png");
                if(barrel){
                    auto seq=handles.at("sequence");
                    auto* cell=dynamic_cast<FileDragAndDropTarget*>(map->getChildComponent(0));
                    require(cell&&cell->isInterestedInFileDrag({fixture.getFullPathName()}),"Pakhawaj stroke map accepts local hand recordings");
                    cell->filesDropped({fixture.getFullPathName()},0,0);drain();
                    require(document.samples.at("head__skin_0").data&&handles.at("sequence")==seq,"Assigning a pakhawaj layer preserves the sequencer");
                    auto recalled=readRack(rackJSON(document));prepareSamples(recalled);
                    require(recalled.samples.at("head__skin_0").data->fingerprint==document.samples.at("head__skin_0").fingerprint,"Mapped WAV survives save and recall");
                }
                drumMapBox->setVisible(false);drumMapBox->dismiss();
                auto singles=directory.getChildFile("stroke-check");singles.createDirectory();
                for(int key:{0,2,4,5,7})for(int dynamic=0;dynamic<3;++dynamic){
                    GraphSpec g;g.nodes={{"head",model,{{"position",0}}}};g.outputs={{"head","out"}};
                    Runtime r(g);AudioBuffer<float> sound(1,60000);
                    const float velocity=.22f+dynamic*.345f;
                    r.render(sound.getWritePointer(0),12000,{48+key,velocity,true,true});
                    r.render(sound.getWritePointer(0)+12000,48000,{48+key,velocity,false,false});
                    require(sound.getMagnitude(0,60000)>.005f && sound.getMagnitude(0,60000)<1,"Synthesized stroke finite and audible");
                    writeAudio(singles.getChildFile(prefix+"-"+String(key)+"-"+String(dynamic)+".wav"),sound);
                }
            }
            require(loadFactory(27),"Load hand percussion morph");drain();
            auto* body=synthPanel.control("hand","body");
            require(body && synthPanel.layoutSound(),"Morph control is on the playable panel");
            body->slider.setValue(.66,sendNotificationSync);
            require(std::abs(handles.at("hand")->values[0].load()-.66f)<.001f,"Panel morph reaches the active voice");
            capture("skin-and-vessel.png");
            const auto saved=readRack(JSON::parse(JSON::toString(rackJSON(document))));
            const int phraseFrames=int(std::lround(48000.*60*8/saved.tempo));
            AudioBuffer<float> comparison(2,3*phraseFrames);
            for(int pass=0;pass<3;++pass){
                Runtime voice(saved.graph);
                require(std::abs(voice.controls("hand")->values[0].load()-.66f)<.001f,"Saved morph recalls");
                voice.controls("hand")->values[0]=.5f*pass;
                voice.clock.tempo(saved.tempo);voice.clock.play(true);
                voice.render(comparison.getWritePointer(0,pass*phraseFrames),comparison.getWritePointer(1,pass*phraseFrames),phraseFrames,{});
                const auto peak=comparison.getMagnitude(pass*phraseFrames,phraseFrames)*saved.gain;
                require(peak>.01f && peak<.95f,"Each body shape plays the saved phrase with headroom");
            }
            comparison.applyGain(saved.gain);
            auto file=directory.getChildFile("Frame - hybrid - udu.wav");file.deleteFile();auto stream=file.createOutputStream();WavAudioFormat format;
            std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
            if(writer)stream.release();
            require(writer && writer->writeFromAudioSampleBuffer(comparison,0,comparison.getNumSamples()),"Write same-gesture morph audition");
            require(loadFactory(26),"Open Clay and water");drain();
            require(synthPanel.layoutSound() && synthPanel.control("water","size") && handles.at("sequence")->performance,
                    "Drum kit exposes its model and editable sequencer");
            auto* contact=hardware.find("contact");
            require(contact && contact->strokeRole.getText().startsWith("Suggested: ") && contact->strokeRole.getTooltip().isNotEmpty(),
                    "Sample card exposes the local strike analysis");
            capture("clay-and-water.png");
            showBrowser(true);capture("browser-newest.png");showBrowser(false);
            auto kit=readRack(JSON::parse(JSON::toString(rackJSON(document))));
            prepareSamples(kit);
            require(kit.samples.size()==1 && kit.samples.at("contact").path=="builtin:click","Portable kit recalls its generated contact");
            for(int solo=-1;solo<4;++solo){
                Runtime engine(kit.graph,sampleBank(kit));
                engine.clock.tempo(kit.tempo);engine.clock.play(true);
                if(solo>=0)engine.controls("sequence")->values[performanceIndex(solo,PerfSolo)]=1;
                AudioBuffer<float> sound(2,48000*(solo<0?12:3));
                engine.render(sound.getWritePointer(0),sound.getWritePointer(1),sound.getNumSamples(),{});
                sound.applyGain(kit.gain);
                require(sound.getMagnitude(0,sound.getNumSamples())>.001f && sound.getMagnitude(0,sound.getNumSamples())<1,
                        "Drum mix and each sequenced voice are audible with headroom");
                if(solo<0){
                    auto file=directory.getChildFile("Clay and water.wav");file.deleteFile();
                    auto stream=file.createOutputStream();WavAudioFormat format;
                    std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
                    if(writer)stream.release();
                    require(writer && writer->writeFromAudioSampleBuffer(sound,0,sound.getNumSamples()),"Write sequenced drum audition");
                }
            }
            browser.setSortOrder(6,true);
            require(browser.visibleEntry(0).starter==0,"Oldest-first reverses the chronology");
            browser.setSortOrder(0,true); // Exercise the original catalogue traversal below.
        }
        {   // Request 249: three bypassed Halo FM assignments must survive a graph rebuild.
            require(loadFactory(42),"open Halo for movement bypass regression");drain();
            const Endpoint fm{"physical","fm_amt"}, colour{"physical","brightness"}, tail{"physical","damping"};
            auto add=[&](const Endpoint& dest){addMovement(MovementView::rack,dest);drain();closeMovement();};
            auto links=[&](const Endpoint& dest){return movementLinks(document.graph,"resonator.physical",dest.node,dest.port);};
            add(colour);
            for(int i=0;i<3;++i)add(fm);
            const auto original=links(fm);
            require(original.size()==3,"three independent FM movements");
            for(const auto& link:original)bypassMovement(link,true);
            add(tail);
            removeMovement(MovementView::rack,colour,links(colour).front());drain();closeMovement();
            const auto shifted=links(fm);
            require(shifted.front().route!=original.front().route,"removing a preceding route shifts the indices");
            setRouteDepth(shifted[1].route,-.31f);
            auto recalled=readRack(rackJSON(document));
            Runtime offline(recalled.graph);
            for(const auto& link:shifted){
                const auto index=size_t(link.route);
                require(link.bypassed && recalled.graph.modulations[index].bypassed &&
                        routeHandles->amounts[index]==0 && offline.routeControls()->amounts[index]==0,
                        "FM stays bypassed in the editor, rebuilt player and recalled audio graph");
            }
            const auto active=links(tail).front();
            require(!active.bypassed && routeHandles->amounts[size_t(active.route)]!=0,"new damping movement stays active");
            bypassMovement(shifted[1],false);
            require(routeHandles->amounts[size_t(shifted[1].route)]==-.31f &&
                    routeHandles->amounts[size_t(shifted[0].route)]==0 &&
                    routeHandles->amounts[size_t(shifted[2].route)]==0,"resume exactly one FM route at its edited depth");
            require(directory.getChildFile("halo-movement-bypass-check.txt").replaceWithText(
                "PASS: three Halo FM routes kept bypass and depth through add, remove, reindex, depth edit and patch recall.\n"),"Halo bypass receipt");
        }
        {
            require(loadFactory(24),"Prism afterimage loads");drain();
            require(synthPanel.layoutSound() && document.graph.outputs.front().node=="shimmer" && synthPanel.control("shimmer","mix"),"Ostinato echo controls");
            require(handles.at("shimmer")->values[14].load()==0 && !synthPanel.control("shimmer","freeze"),"Ostinato isolates the clocked echo");
            {
                auto* strike=synthPanel.control("blend","gain_b");auto* bright=synthPanel.control("strike","brightness");
                require(strike && bright && strike->links.size()==1 && bright->links.size()==1
                        && strike->links[0].source=="timbre" && bright->links[0].source=="timbre"
                        && strike->movement.fill==bright->movement.fill && strike->links[0].destinations.size()==2
                        && strike->movement.getTooltip().contains("shared"),
                        "Strike and Brightness show one shared LFO in one colour");
                require(synthPanel.control("strike","structure")->movementAvailable && !synthPanel.control("strike","structure")->movement.assigned,
                        "Material offers movement");
            }
            auto* tankCard=hardware.find("shimmer");
            auto tankImage=tankCard->createComponentSnapshot(tankCard->getLocalBounds());
            FileOutputStream tankStream(directory.getChildFile("prism-connected.png"));
            require(tankStream.openedOk()&&PNGImageFormat().writeImageToStream(tankImage,tankStream),"Connected Prism module capture");
            capture("prism-afterimage.png");
            setSize(1120,800);resized();capture("prism-minimum.png");setSize(1440,940);resized();
            {
                auto* editorView=showMovement(MovementView::panel,{"strike","brightness"});
                require(editorView && editorView->rowCount()==1 && currentView=="panel","Brightness movement opens in place on the panel");
                capture("movement-editor.png");closeMovement();
                const auto strikeLink=synthPanel.control("blend","gain_b")->links.front();
                makeIndependent(MovementView::panel,{"blend","gain_b"},strikeLink);closeMovement();
                const auto strikeSource=synthPanel.control("blend","gain_b")->links.front().source;
                require(privateMovementSource(strikeSource) && synthPanel.control("strike","brightness")->links.front().source=="timbre"
                        && synthPanel.control("blend","gain_b")->movement.fill!=synthPanel.control("strike","brightness")->movement.fill,
                        "Make independent gives Strike its own LFO and colour");
                for(int layer=0;layer<3;++layer){addMovement(MovementView::panel,{"strike","brightness"});closeMovement();}
                const auto layered=readRack(rackJSON(document));
                require(layered.graph.modulations.size()==5 && synthPanel.control("strike","brightness")->links.size()==4,
                        "Five sources survive recall and Brightness lists its four");
                auto last=synthPanel.control("strike","brightness")->links.back();
                bypassMovement(last,true);
                require(routeHandles->amounts[size_t(last.route)].load()==0 && document.graph.modulations[size_t(last.route)].amount!=0,
                        "Bypass silences only the live route and keeps its depth");
                bypassMovement(last,false);
                require(routeHandles->amounts[size_t(last.route)].load()==document.graph.modulations[size_t(last.route)].amount,"Bypass off restores the depth");
                const auto nodes=document.graph.nodes.size();removeMovement(MovementView::panel,{"strike","brightness"},last);closeMovement();
                require(document.graph.nodes.size()==nodes-1 && std::none_of(document.graph.nodes.begin(),document.graph.nodes.end(),
                        [&](const NodeSpec& n){return n.id==last.source;}) && synthPanel.control("strike","brightness")->links.size()==3,
                        "Removing a private LFO's last use disposes of it");
                const auto first=synthPanel.control("strike","brightness")->links.front();
                setMovementDepth(first,.4f);
                require(synthPanel.control("strike","brightness")->links.front().amount==.4f && routeHandles->amounts[size_t(first.route)].load()==.4f,
                        "Depth reaches the engine and the knob's arc");
                auto* bright=synthPanel.control("strike","brightness");
                bright->liveOffset=[](const MovementLink&){return std::optional<MovementSample>({.12f,.5f,1.f});};bright->tickMovement();
                require(bright->live && std::abs(*bright->live-.36f)<.001f,"The effective-value tick sums every route");
                capture("movement-panel.png");setSize(1120,800);resized();capture("movement-minimum.png");setSize(1440,940);resized();
                bright->liveOffset=synthPanel.movementOffset;bright->tickMovement();
            }
            // Run the edited panel alongside an untouched copy. Muting the new
            // route isolates playback continuity, including gates, voices and FX tails.
            {
                player.playing=false;player.releaseAll();player.note(48,false);
                std::array<float,480> left{},right{},refLeft{},refRight{};
                for(int i=0;i<4;++i){player.collect();player.render(left.data(),right.data(),480);}
                require(loadFactory(24),"Load Prism for playing movement test");drain();
                Player reference;
                auto referenceRack=std::make_unique<Runtime>(document.graph);
                auto baseline=referenceRack->controls("sequence")->performance;
                reference.publish(std::move(referenceRack));reference.tempo=document.tempo;reference.gain=document.gain;
                player.restart();reference.restart();
                auto block=[&]{
                    player.collect();reference.collect();
                    player.render(left.data(),right.data(),480);reference.render(refLeft.data(),refRight.data(),480);
                };
                for(int i=0;i<60;++i)block();
                player.playing=true;reference.playing=true;
                auto initial=handles.at("sequence")->performance;
                int compared=0;float peak=0;
                auto compare=[&](int blocks){
                    for(int i=0;i<blocks;++i){
                        block();
                        require(player.beat.load()==reference.beat.load(),"Movement altered the transport");
                        auto seq=handles.at("sequence")->performance;
                        for(int t=0;t<performanceTracks;++t)
                            require(seq->steps[t].load()==baseline->steps[t].load() && seq->playing[t].load()==baseline->playing[t].load()
                                    && seq->queued[t].load()==baseline->queued[t].load(),"Movement altered a playhead or queued pattern");
                        for(size_t n=0;n<left.size();++n){
                            peak=std::max(peak,std::abs(left[n]));
                            require(std::abs(left[n]-refLeft[n])<.00001f && std::abs(right[n]-refRight[n])<.00001f,
                                    "Movement interrupted the running phrase or tail");
                        }
                        compared+=480;
                    }
                };
                compare(157);require(initial->steps[0].load()>0,"Exercise movement after step one");
                initial->launch(0,1);baseline->launch(0,1);
                synthPanel.control("blend","gain_b")->movement.onClick();closeMovement();compare(7);
                synthPanel.control("body","fm_depth")->movement.onClick();closeMovement();drain();
                auto added=synthPanel.control("body","fm_depth")->links.front();
                require(nodeParameter(document.graph,added.source,"rate",-1)==defaultLfoHz(),"New movement uses the personal rate");
                auto& setting=editDefaultLfoRate();
                setting.setValue(setting.getValueFromText("32 s"),sendNotificationSync);
                require(setting.getValue()==.03125 && !setting.isScrollWheelEnabled(),"Settings accepts a cycle duration");
                if(auto* content=setting.getParentComponent()){
                    FileOutputStream stream(directory.getChildFile("default-lfo-rate.png"));stream.setPosition(0);stream.truncate();
                    require(stream.openedOk()&&PNGImageFormat().writeImageToStream(content->createComponentSnapshot(content->getLocalBounds()),stream),"Default rate panel snapshot");
                }
                if(auto* popup=setting.findParentComponentOfClass<CallOutBox>())popup->dismiss();
                require(Preferences(prefs.file()).number("defaultLfoHz",0)==.03125 &&
                    nodeParameter(document.graph,added.source,"rate",-1)==.0625f,"Changing the saved preference leaves existing movement alone");
                setMovementDepth(added,0);compare(29);
                removeMovement(MovementView::panel,{"body","fm_depth"},added);closeMovement();compare(37);
                // Rapid consecutive edits may coalesce before the audio thread sees either plan.
                for(auto dest:{Endpoint{"body","fm_depth"},Endpoint{"strike","structure"}}){
                    synthPanel.control(dest.node,dest.port)->movement.onClick();closeMovement();
                    auto link=synthPanel.control(dest.node,dest.port)->links.front();
                    require(nodeParameter(document.graph,link.source,"rate",-1)==.03125f,"Subsequent movements use the edited rate");
                    setMovementDepth(link,0);
                }
                compare(275);
                require(handles.at("sequence")->performance==initial && peak>.001f,"Sequencer retained its playing instance");
                require(directory.getChildFile("movement-playback.txt").replaceWithText("PASS: "+String(compared)
                    +" stereo frames against uninterrupted Prism afterimage; assigned click, first assignment, removal, queued pattern and rapid edits.\n"),"Write movement playback receipt");
                player.playing=false;
            }
            // Recreate five independent movement assignments through the editor and drive the real player.
            require(loadFactory(24),"Independent movement fixture");drain();
            {
                const std::array<Endpoint,5> targets{{{"body","fm_depth"},{"blend","gain_b"},{"strike","structure"},
                                                      {"strike","brightness"},{"timbre","rate"}}};
                const std::array<float,5> rates{{.25f,.75f,1.f,.50f,1.25f}};
                makeIndependent(MovementView::panel,targets[1],synthPanel.control("blend","gain_b")->links.front());closeMovement();
                for(int index:{0,2,4}){
                    auto* c=synthPanel.control(targets[index].node,targets[index].port);
                    c->movement.onClick();closeMovement();
                }
                std::array<Control*,5> knobs{};
                std::set<std::string> ids;
                for(size_t i=0;i<knobs.size();++i){
                    knobs[i]=synthPanel.control(targets[i].node,targets[i].port);
                    require(knobs[i]->links.size()==1 && ids.insert(knobs[i]->links[0].source).second,"Unique LFO for each Mallet control");
                    require(knobs[i]->movement.caption()==String(knobs[i]->links[0].number) &&
                            knobs[i]->movement.getY()>=Control::labelHeight,"Clickable source number sits beside the curve");
                    auto* box=showMovement(MovementView::panel,targets[i]);
                    require(box&&box->rateControl(0)&&box->depthControl(0),"Independent movement editor controls exist");
                    auto& rate=box->rateControl(0)->slider;
                    rate.setValue(rates[i],sendNotificationSync);
                    require(std::abs(rate.getValueFromText("4 s")-.25)<.001 && std::abs(rate.getValueFromText("500 ms")-2)<.001,"Cycle duration input");
                    auto& depth=box->depthControl(0)->slider;
                    require(std::abs(depth.getValueFromText("-15 %")+.15)<.0001,"Signed percentage entry");
                    depth.setValue(i==0?.5:i==4?.02:.12,sendNotificationSync);
                    closeMovement();
                }
                require(movementColour(3)!=movementColour(11),"LFO 3 and 11 have different colours");
                require(!running,"Offline check must own the player");
                ScopedValueSetter<bool> offlineAudio(running,true);
                std::array<float,1600> audioBlock{};
                std::array<double,5> cycles{};
                std::array<float,5> prev{},lowest{},highest{};
                lowest.fill(1);int clippedHardness=0;
                for(int frame=0;frame<=240;++frame){
                    player.collect();player.render(audioBlock.data(),int(audioBlock.size()));
                    tickMovement();
                    for(size_t i=0;i<knobs.size();++i){
                        auto* c=knobs[i];const auto source=movementOffset(c->links.front());
                        const float phase=source?source->phase:-1;
                        require(c->live.has_value() && phase>=0,"Engine must reach each Mallet marker");
                        if(frame){
                            const float delta=phase-prev[i];cycles[i]+=delta<0?delta+1:delta;
                            if(i==0 && c->modulatedValue(float(c->slider.getValue()),*c->live)==0 && delta!=0)++clippedHardness;
                        }
                        prev[i]=phase;
                        const float prop=c->knobProportion(c->modulatedValue(float(c->slider.getValue()),*c->live));
                        lowest[i]=std::min(lowest[i],prop);highest[i]=std::max(highest[i],prop);
                    }
                }
                auto phrase=[](const GraphSpec& graph){
                    Player p;p.publish(std::make_unique<Runtime>(graph));p.playing=true;
                    std::vector<float> out(96000);
                    for(int beat=0;beat<4;++beat){
                        p.noteEvent(55,.8f,true);p.render(out.data()+beat*24000,12000);
                        p.noteEvent(55,0,false);p.render(out.data()+beat*24000+12000,12000);
                    }
                    return out;
                };
                const auto reference=phrase(document.graph);
                String report;
                for(size_t i=0;i<knobs.size();++i){
                    auto bypassed=document.graph;
                    bypassed.modulations[size_t(knobs[i]->links.front().route)].amount=0;
                    const auto dry=phrase(bypassed);
                    double energy=0;for(size_t n=0;n<dry.size();++n){const double diff=reference[n]-dry[n];energy+=diff*diff;}
                    require(energy>1e-12,"Each independent Mallet movement must reach rendered audio");
                    const auto bounds=movementRange(knobs[i]->param,float(knobs[i]->slider.getValue()),knobs[i]->links);
                    require(lowest[i]>=knobs[i]->knobProportion(bounds.first)-.001 && highest[i]<=knobs[i]->knobProportion(bounds.second)+.001,
                            "Measured target stays on its drawn arc");
                    report+=movementLabel(targets[i])+" cycles in 8 seconds: "+String(cycles[i],3)+"; knob range "
                            +String(lowest[i],4)+".."+String(highest[i],4)+"; audio A/B RMS "+String(std::sqrt(energy/dry.size()),8)+"\n";
                    require(highest[i]-lowest[i]>.01f,"Every destination visibly moves");
                    // Colour Rate modulates Brightness's source rate, so its period varies.
                    if(i!=3)require(std::abs(cycles[i]-8*rates[i])<.03,"Running LFO cycle count matches its own rate");
                }
                require(clippedHardness>10,"Hardness hits its lower bound while its independent LFO continues");
                report+="Hardness at its lower bound with source advancing: "+String(clippedHardness)+" / 240 frames\n";
                require(directory.getChildFile("movement-cycles.txt").replaceWithText(report),"Write real movement measurements");
                capture("movement-independent.png");
            }
            require(readRack(rackJSON(document)).graph.outputs.front().node=="shimmer","Prism recall");
        }
        {
            // Programme item 1, requests 136-140: Seed rain plays the reeds through Mala.
            require(loadFactory(40),"Seed rain loads");drain();
            require(document.graph.outputs.front().node=="granular" && synthPanel.control("granular","density") && synthPanel.layoutSound(),"Seed rain shows Mala on the synth panel");
            capture("mala-panel.png");
            {
                // One pass of the saved phrase and its tail, from the recalled patch, for listening.
                const auto saved=readRack(rackJSON(document));
                Runtime instrument(saved.graph);instrument.clock.tempo(saved.tempo);
                const int playFrames=int(std::lround(16*60*48000/saved.tempo))/quantum*quantum,frames=playFrames+48000*6;
                AudioBuffer<float> sound(2,frames);
                for(int i=0;i+quantum<=frames;i+=quantum){
                    if(i==0)instrument.clock.play(true);
                    if(i==playFrames)instrument.clock.play(false);
                    instrument.render(sound.getWritePointer(0,i),sound.getWritePointer(1,i),quantum,{},nullptr,nullptr);
                }
                sound.applyGain(saved.gain);
                const float peak=sound.getMagnitude(0,frames);
                require(std::isfinite(peak)&&peak>.001f&&peak<1.f,"Seed rain renders at the intended gain");
                auto wav=directory.getChildFile("Seed rain.wav");wav.deleteFile();auto stream=wav.createOutputStream();WavAudioFormat format;
                std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
                if(writer)stream.release();
                require(writer&&writer->writeFromAudioSampleBuffer(sound,0,frames),"Write Seed rain audition");
            }
            setView("modular",false);resized();
            auto* card=hardware.find("granular");
            require(card && card->isTape() && card->freezeButton.isShowing() && card->seedButton.isShowing() && !card->control("freeze")->isVisible(),
                    "The Mala card shows its own lit buttons");
            auto saved=[&](const char* key){return nodeParameter(document.graph,"granular",key,-1);};
            auto live=[&](int index){return handles.at("granular")->values[size_t(index)].load();};
            card->freezeButton.onClick();
            require(saved("freeze")==1 && live(17)==1 && synthPanel.control("granular","freeze")->toggle.getToggleState(),"Freeze button freezes, as the panel switch shows");
            card->freezeButton.onClick();require(saved("freeze")==0 && live(17)==0,"Freeze button releases");
            card->qualityButton.onClick();require(saved("quality")==3 && card->qualityButton.legend=="SCORCHED CASSETTE","Quality button steps to the next recording medium");
            card->qualityButton.onClick();require(saved("quality")==0 && card->qualityButton.legend=="BRIGHT DIGITAL","Quality wraps to Bright digital");
            card->assignButton.onClick();require(saved("assign")==1,"Assign steps to Dry/wet");
            card->control("assign_rv")->slider.setValue(.7,sendNotificationSync);
            require(saved("assign")==3 && saved("assign_rv")>.69f,"Turning a custom amount selects the custom destination");
            card->seedButton.setState(Button::buttonDown);
            require(saved("seed")==1 && saved("seed_latch")==0 && live(19)==1,"Pressing Seed plays grains and unlatches");
            card->freezeButton.onClick();
            require(saved("seed_latch")==1 && saved("seed")==0 && saved("freeze")==0,"Freeze while holding Seed relatches seeds");
            card->seedButton.setState(Button::buttonNormal);require(saved("seed")==0,"Releasing Seed stops the held grains");
            require(synthPanel.control("granular","pitch")->slider.getTextFromValue(.5)=="+4 st" && card->control("input_gain")->slider.getTextFromValue(0)=="Auto",
                    "Pitch reads in notched semitones and input gain reads Auto at zero");
            auto image=card->createComponentSnapshot(card->getLocalBounds());
            FileOutputStream stream(directory.getChildFile("mala-card.png"));
            require(stream.openedOk()&&PNGImageFormat().writeImageToStream(image,stream),"Mala card capture");
            capture("mala-rack.png");
            const auto recalled=readRack(rackJSON(document));
            require(nodeParameter(recalled.graph,"granular","assign_rv",-1)>.69f && recalled.graph.outputs.front().node=="granular","Mala settings survive save and recall");
            setView("panel",false);resized();
        }
        {
            // Play and recall both keyboard examples through the same factory loading path as the browser.
            for (int id : {43, 44}) {
                require(loadFactory(id), "Load keyboard demonstration"); drain();
                const bool strings = id == 43;
                require(synthPanel.control(strings ? "physical" : "texture", strings ? "structure" : "position")
                    && synthPanel.layoutSound(), "Example controls are visible");
                if (!strings) {
                    auto* curve = synthPanel.control("texture", "gentle_feedback");
                    require(curve && curve->isSwitch && !curve->toggle.getToggleState(),
                            "Gentler feedback is an opt-in switch on Drifting repeats");
                    curve->toggle.setToggleState(true, sendNotificationSync);
                    const auto saved = readRack(rackJSON(document));
                    require(nodeParameter(saved.graph,"texture","gentle_feedback",-1)==1,
                            "Enabled feedback curve survives save and recall");
                    curve->toggle.setToggleState(false, sendNotificationSync);
                }
                capture(strings ? "halo-open-strings.png" : "cumulus-drifting-repeats.png");
                const auto recalled = readRack(rackJSON(document));
                Runtime instrument(recalled.graph);
                std::array<float, 240> left{}, right{};
                double energy = 0, tail = 0;
                float peak = 0;
                for (int block = 0; block < 400; ++block) {
                    instrument.render(left.data(), right.data(), 240, {block < 80 ? 57 : 64, .8f,
                        block < 40 || (block >= 80 && block < 120), block == 0 || block == 80});
                    for (float sample : left) {
                        sample *= recalled.gain;
                        peak = std::max(peak, std::abs(sample));
                        energy += sample * sample;
                        if (block >= 120) tail += sample * sample;
                    }
                }
                std::printf("Keyboard factory %d: peak %.4f, tail energy %.5f\n", id, peak, tail);
                require(energy > .1 && tail > .01 && peak < 1.f, "Recalled keyboard example plays and rings out");
            }
            // Request 165: Aether. The keyboard example loads, recalls and plays; the card has its lit PLAY
            // button; the sequenced example renders an audition.
            {
                require(loadFactory(45),"Modal synthesizer / Bow and mallet loads");drain();
                require(synthPanel.control("modal_synth","geometry") && synthPanel.control("modal_synth","model") && synthPanel.layoutSound(),
                        "Aether example controls are visible");
                capture("aether-bow-and-mallet.png");
                const auto recalled=readRack(rackJSON(document));
                require(nodeParameter(recalled.graph,"modal_synth","bow",-1)>.49f && nodeParameter(recalled.graph,"modal_synth","geometry",-1)>.27f,
                        "Aether settings survive save and recall");
                Runtime instrument(recalled.graph);
                std::array<float,240> left{},right{};
                double energy=0,tail=0;float peak=0;
                for(int block=0;block<400;++block){
                    instrument.render(left.data(),right.data(),240,{block<80?57:64,.8f,block<40||(block>=80&&block<120),block==0||block==80});
                    for(size_t k=0;k<left.size();++k){
                        const float l=left[k]*recalled.gain,r=right[k]*recalled.gain;
                        peak=std::max({peak,std::abs(l),std::abs(r)});energy+=l*l+r*r;if(block>=120)tail+=l*l+r*r;
                    }
                }
                std::printf("Modal synthesizer / Bow and mallet: peak %.4f, energy %.4f, tail energy %.5f\n",peak,energy,tail);
                require(energy>.1&&tail>.01&&peak<.9f,"Recalled Aether example plays and rings out");
                setView("modular",false);resized();
                auto* card=hardware.find("modal_synth");
                require(card&&card->isAether()&&card->playButton.isShowing()&&card->control("play")&&!card->control("play")->isVisible()
                        &&card->control("bow_timbre_amt")->label.getText()=="BOW TIM","The Aether card shows its lit PLAY button and labelled attenuverters");
                card->playButton.setState(Button::buttonDown);
                require(handles.at("modal_synth")->values[27].load()==1,"Holding PLAY opens the gate");
                card->playButton.setState(Button::buttonNormal);
                require(handles.at("modal_synth")->values[27].load()==0,"Releasing PLAY closes the gate");
                require(card->control("coarse")->slider.getTextFromValue(.5)=="C#3" && card->control("fine")->slider.getTextFromValue(1)=="+2.00 st",
                        "COARSE reads as a note and FINE in semitones");
                require(card->control("ominous")->isSwitch,"The FM drone voice is a one-click switch");
                auto image=card->createComponentSnapshot(card->getLocalBounds());
                FileOutputStream cardStream(directory.getChildFile("aether-card.png"));
                require(cardStream.openedOk()&&PNGImageFormat().writeImageToStream(image,cardStream),"Aether card capture");
                capture("aether-rack.png");
                setView("panel",false);resized();

                require(loadFactory(46),"Modal synthesizer / Bowed resonance loads");drain();
                const float trimmed=document.gain;
                require(loadFactory(46)&&document.gain==trimmed&&loadFactory(42)&&std::abs(document.gain-factoryDocument(42,RackDocument{}.gain).gain)<1e-6f,
                        "Factory level trims do not compound while browsing");
                require(loadFactory(46),"Modal synthesizer / Bowed resonance reloads");drain();
                require(document.graph.outputs.front().node=="modal_synth" && synthPanel.layoutSound(),"Bowed resonance shows its panel");
                capture("aether-bowed-resonance.png");
                auto saved=readRack(rackJSON(document));
                Runtime sequence(saved.graph);sequence.clock.tempo(saved.tempo);
                const int playFrames=int(std::lround(32*60*48000/saved.tempo))/quantum*quantum,frames=playFrames+48000*8;
                AudioBuffer<float> sound(2,frames);
                for(int i=0;i+quantum<=frames;i+=quantum){
                    if(i==0)sequence.clock.play(true);
                    if(i==playFrames)sequence.clock.play(false);
                    sequence.render(sound.getWritePointer(0,i),sound.getWritePointer(1,i),quantum,{},nullptr,nullptr);
                }
                sound.applyGain(saved.gain);
                const float soundPeak=std::max(sound.getMagnitude(0,0,frames),sound.getMagnitude(1,0,frames));
                const float rms=std::sqrt(.5f*(sound.getRMSLevel(0,0,playFrames)*sound.getRMSLevel(0,0,playFrames)+sound.getRMSLevel(1,0,playFrames)*sound.getRMSLevel(1,0,playFrames)));
                std::printf("Modal synthesizer / Bowed resonance: rms %.4f peak %.4f\n",rms,soundPeak);
                require(std::isfinite(soundPeak)&&soundPeak<.8f&&rms>.015f&&rms<.08f,"Bowed resonance renders with headroom at the factory loudness");
                auto wav=directory.getChildFile("Modal synthesizer - Bowed resonance.wav");wav.deleteFile();auto stream=wav.createOutputStream();WavAudioFormat format;
                std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
                if(writer)stream.release();
                require(writer&&writer->writeFromAudioSampleBuffer(sound,0,frames),"Write Bowed resonance audition");
            }
            // Request 156: Halo into Cumulus, the Rings and Clouds pairing.
            require(loadFactory(42),"Halo into Cumulus loads");drain();
            require(document.graph.outputs.front().node=="texture" && synthPanel.control("physical","structure") && synthPanel.control("texture","freeze")
                    && synthPanel.layoutSound(),"Halo and Cumulus share one panel");
            require(synthPanel.control("texture","gentle_feedback") && synthPanel.control("texture","feedback"),
                    "The paired preset exposes feedback and its curve");
            capture("halo-into-cumulus-panel.png");
            auto pairing=readRack(rackJSON(document));
            require(nodeParameter(pairing.graph,"physical","model",-1)==1 && nodeParameter(pairing.graph,"texture","spread",-1)>.69f,"Halo and Cumulus settings survive save and recall");
            {
                Runtime instrument(pairing.graph);instrument.clock.tempo(pairing.tempo);
                const int playFrames=int(std::lround(32*60*48000/pairing.tempo))/quantum*quantum,frames=playFrames+48000*8;
                AudioBuffer<float> sound(2,frames);
                for(int i=0;i+quantum<=frames;i+=quantum){
                    if(i==0)instrument.clock.play(true);
                    if(i==playFrames)instrument.clock.play(false);
                    instrument.render(sound.getWritePointer(0,i),sound.getWritePointer(1,i),quantum,{},nullptr,nullptr);
                }
                sound.applyGain(pairing.gain);
                const float peak=std::max(sound.getMagnitude(0,0,frames),sound.getMagnitude(1,0,frames));
                const float rms=std::sqrt(.5f*(sound.getRMSLevel(0,0,playFrames)*sound.getRMSLevel(0,0,playFrames)+sound.getRMSLevel(1,0,playFrames)*sound.getRMSLevel(1,0,playFrames)));
                std::printf("Halo into Cumulus: rms %.4f peak %.4f\n",rms,peak);
                require(std::isfinite(peak)&&peak<.8f&&rms>.015f&&rms<.08f,"Halo into Cumulus renders with headroom at the factory loudness");
                auto wav=directory.getChildFile("Resonator into texture.wav");wav.deleteFile();auto stream=wav.createOutputStream();WavAudioFormat format;
                std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
                if(writer)stream.release();
                require(writer&&writer->writeFromAudioSampleBuffer(sound,0,frames),"Write Halo into Cumulus audition");
            }
            // Request 167: Weft's two factory patches load, keep their settings, and play with headroom.
            for(const auto& [id,name,node]:std::initializer_list<std::tuple<int,const char*,const char*>>{{47,"Macro oscillator 2 - Struck FM","macro"},{48,"Macro oscillator 2 - Model walk","macro"}}){
                require(loadFactory(id),"Weft factory patch loads");drain();
                require(document.graph.outputs.front().node=="texture" && synthPanel.control(node,"timbre") && synthPanel.control("texture","reverb") && synthPanel.layoutSound(),"Weft and Cumulus share one panel");
                capture(String(name).toLowerCase().replace(" - ","-").replaceCharacter(' ','-')+"-panel.png");
                auto saved=readRack(rackJSON(document));
                require(nodeParameter(saved.graph,"macro","model",-1)==(id==47?10:8) && nodeParameter(saved.graph,"macro","timbre_amt",-1)>.35f,"Weft settings survive save and recall");
                Runtime instrument(saved.graph);instrument.clock.tempo(saved.tempo);
                const int playFrames=int(std::lround(32*60*48000/saved.tempo))/quantum*quantum,frames=playFrames+48000*6;
                AudioBuffer<float> sound(2,frames);
                for(int i=0;i+quantum<=frames;i+=quantum){
                    if(i==0)instrument.clock.play(true);
                    if(i==playFrames)instrument.clock.play(false);
                    instrument.render(sound.getWritePointer(0,i),sound.getWritePointer(1,i),quantum,{},nullptr,nullptr);
                }
                sound.applyGain(saved.gain);
                const float peak=std::max(sound.getMagnitude(0,0,frames),sound.getMagnitude(1,0,frames));
                const float rms=std::sqrt(.5f*(sound.getRMSLevel(0,0,playFrames)*sound.getRMSLevel(0,0,playFrames)+sound.getRMSLevel(1,0,playFrames)*sound.getRMSLevel(1,0,playFrames)));
                std::printf("%s: rms %.4f peak %.4f\n",name,rms,peak);
                require(std::isfinite(peak)&&peak<.8f&&rms>.015f&&rms<.08f,"Weft factory patch renders with headroom at the factory loudness");
                auto wav=directory.getChildFile(String(name)+".wav");wav.deleteFile();auto stream=wav.createOutputStream();WavAudioFormat format;
                std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
                if(writer)stream.release();
                require(writer&&writer->writeFromAudioSampleBuffer(sound,0,frames),"Write Weft audition");
            }
            // Requests 145-149: Handpan drift, an improvised steel melody in Mala's smooth clouds.
            require(loadFactory(41),"Handpan drift loads");drain();
            require(document.graph.outputs.front().node=="granular" && synthPanel.control("pan","structure") && synthPanel.control("granular","size")
                    && synthPanel.control("granular","freeze") && synthPanel.layoutSound(),"Handpan drift shows the voice and Mala on one panel");
            const auto moving=std::count_if(document.graph.modulations.begin(),document.graph.modulations.end(),
                [](const Modulation& m){return privateMovementSource(m.source.node);});
            require(moving==3,"Handpan drift carries its three slow movements");
            capture("handpan-drift-panel.png");
            auto saved=readRack(rackJSON(document));
            require(nodeParameter(saved.graph,"granular","shape",0)>.6f && nodeParameter(saved.graph,"granular","size",0)>.8f
                    && nodeParameter(saved.graph,"granular","pitch_amt",1)==0,"Smooth, long grains without random pitch survive save and recall");
            // One 16-bar arc and a tail.
            Runtime instrument(saved.graph,sampleBank(saved));instrument.clock.tempo(saved.tempo);
            const int playFrames=int(std::lround(64*60*48000/saved.tempo))/quantum*quantum,frames=playFrames+48000*8;
            AudioBuffer<float> sound(2,frames);
            for(int i=0;i+quantum<=frames;i+=quantum){
                if(i==0)instrument.clock.play(true);
                if(i==playFrames)instrument.clock.play(false);
                instrument.render(sound.getWritePointer(0,i),sound.getWritePointer(1,i),quantum,{},nullptr,nullptr);
            }
            sound.applyGain(saved.gain);
            const float peak=std::max(sound.getMagnitude(0,0,frames),sound.getMagnitude(1,0,frames));
            const float rms=std::sqrt(.5f*(sound.getRMSLevel(0,0,playFrames)*sound.getRMSLevel(0,0,playFrames)+sound.getRMSLevel(1,0,playFrames)*sound.getRMSLevel(1,0,playFrames)));
            require(std::isfinite(peak)&&peak<.8f&&rms>.015f&&rms<.08f,"Handpan drift renders with headroom at the factory loudness");
            auto wav=directory.getChildFile("Handpan drift.wav");wav.deleteFile();auto stream=wav.createOutputStream();WavAudioFormat format;
            std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
            if(writer)stream.release();
            require(writer&&writer->writeFromAudioSampleBuffer(sound,0,frames),"Write Handpan drift audition");
        }
        {
            require(loadFactory(25),"Optical vapour loads");drain();
            require(synthPanel.control("gate","a_damp") && synthPanel.control("shimmer","freeze"),"Optical gate and reverb share the playable panel");
            require(loadFactory(23),"String afterglow for VCO activity");selectNode("vco1");
            auto cue=[&](const char* key){return hardware.find("vco1")->control(key)->activity;};
            const auto on=Control::Activity::ready,off=Control::Activity::waiting;
            require(cue("pulse")==on && cue("pulse_width")==off && cue("fm_depth")==off && cue("pwm_depth")==off,
                    "Unpatched depth controls and zero-pulse width wait");
            editor.control("pulse")->slider.setValue(.901,sendNotificationSync);
            require(cue("pulse_width")==on && editor.control("pulse_width")->activity==on && editor.control("fm_depth")->slider.isEnabled(),
                    "Pulse edit updates rack and focus while waiting controls remain editable");
            setView("modular",true);capture("string-afterglow-vco-activity.png");
            auto next=document;setRackConnection(next.graph,{"vco1","fm"},{"vco2","out"});
            setRackConnection(next.graph,{"vco1","pwm"},{"breath","out"});
            require(commit(next,"vco1") && cue("fm_depth")==on && cue("pwm_depth")==on,"Cabling enables both depth indicators");
            setParameter("vco1","pulse",0);
            require(cue("pwm_depth")==off,"Patched PWM still needs a pulse waveform");
            next=document;next.graph.modulations.push_back({{"breath","out"},{"vco1","pulse"},.2f});
            require(commit(next,"vco1") && cue("pulse_width")==on,"Matrix modulation can raise a zero pulse");
            require(loadFactory(16) && synthPanel.control("vco1","fm_depth")->activity==on,"Curated Prophet panel follows its poly-mod wiring");
        }
        for(int starter : {21,22,23,24,25}){
            require(loadFactory(starter),"Load new device preset");drain();
            require(synthPanel.layoutSound()&&currentView=="panel","Playable device panel fits");
            for(const auto& section:document.panel.sections)for(const auto& c:section.controls)
                require(panelControlValid(document,c),"Device panel parameter resolves");
            if(starter==22){
                auto* hold=synthPanel.control("delay","a_hold");
                require(hold&&hold->isSwitch,"Hold is a one-click switch");
                hold->toggle.setToggleState(true,sendNotificationSync);
                require(handles.at("delay")->values[4].load()==1,"One click holds channel A");
                hold->toggle.setToggleState(false,sendNotificationSync);
                require(handles.at("delay")->values[4].load()==0,"Second click releases channel A");
            }
            flowButton.setToggleState(true,sendNotificationSync);
            const auto flowLinks=document.graph.connections.size()+document.graph.modulations.size()+document.graph.outputs.size();
            require(flow.isShowing()&&!synthPanel.isVisible()&&flow.connectionCount()==int(flowLinks),"Signal flow shows every patch connection");
            if(starter==21){
                setSize(1120,800);resized();capture("signal-flow-reed-minimum.png");setSize(1440,940);resized();
            }
            if(starter==23)capture("signal-flow-strings.png");
            flowButton.setToggleState(false,sendNotificationSync);
            require(synthPanel.isVisible(),"Closing signal flow restores the panel");
            if(starter==21){
                auto* depth=synthPanel.control("filter","fm_depth");
                require(depth&&depth->slider.isEnabled()&&depth->slider.getTooltip().contains("sub.out"),"Reed filter FM shows its modulator");
                // An older user graph can legitimately have an unpatched FM socket.
                const auto saved=document;
                auto old=saved;
                old.graph.connections.erase(std::remove_if(old.graph.connections.begin(),old.graph.connections.end(),
                    [](const Connection& c){return c.destination.node=="filter"&&c.destination.port=="fm";}),old.graph.connections.end());
                flowButton.setToggleState(true,sendNotificationSync);
                require(commit(std::move(old),"filter"),"Disconnect FM");
                require(flow.connectionCount()==int(flowLinks)-1,"Open signal flow follows repatching");
                flowButton.setToggleState(false,sendNotificationSync);
                require(!synthPanel.control("filter","fm_depth")->slider.isEnabled()
                    && !hardware.find("filter")->control("fm_depth")->slider.isEnabled(),"Panel and rack identify an empty FM input");
                require(commit(saved,"filter"),"Reconnect FM");
                require(synthPanel.control("filter","fm_depth")->slider.isEnabled(),"Reconnected FM depth is editable");
            }
            const auto restored=readRack(rackJSON(document));
            // Render the actual voice mix before the effects. Compare the same
            // performance with one changed envelope stage in its audible window.
            auto voiceEnergy=[&](float attack,float decay,float sustain,float release,int from,int to){
                auto graph=restored.graph;
                graph.outputs={{"voices","out"}};
                Runtime voice(graph);
                auto env=voice.controls("amp_env");
                require(env!=nullptr,"Amp ADSR must be active in the voice graph");
                env->values[0]=attack;env->values[1]=decay;env->values[2]=sustain;env->values[3]=release;
                std::array<float,quantum> l{},r{};double energy=0;
                for(int i=0;i<to;i+=quantum){
                    NoteEventBlock events;events.begin(quantum);
                    if(i==0||i==9600)events.push({0,1,1,i==0?NoteEventKind::On:NoteEventKind::Off,60,.8f});
                    voice.render(l.data(),r.data(),quantum,{},nullptr,&events);
                    if(i>=from)for(float x:l)energy+=double(x)*x;
                }
                return energy;
            };
            for(auto stage:{"attack","decay","sustain","release"})
                require(synthPanel.control("amp_env",stage)!=nullptr,"Amp ADSR exposes all four stages");
            require(voiceEnergy(.001f,.2f,1,.2f,0,1440)>2*voiceEnergy(.5f,.2f,1,.2f,0,1440),"Amp attack shapes onset");
            require(voiceEnergy(.001f,.5f,.1f,.2f,2400,4800)>2*voiceEnergy(.001f,.02f,.1f,.2f,2400,4800),"Amp decay shapes held notes");
            require(voiceEnergy(.001f,.02f,1,.2f,4800,9600)>2*voiceEnergy(.001f,.02f,.1f,.2f,4800,9600),"Amp sustain sets held level");
            require(voiceEnergy(.001f,.02f,1,.5f,10560,14400)>2*voiceEnergy(.001f,.02f,1,.01f,10560,14400),"Amp release shapes note-off");
            capture(String("device-")+String(starter)+"-normal.png");
            setSize(1120,800);resized();require(synthPanel.layoutSound(),"Device panel fits minimum size");
            capture(String("device-")+String(starter)+"-minimum.png");setSize(1440,940);resized();
            if(starter>=24) {
                require(handles.at("sequence")->performance && hardware.find("sequence")->performance,
                        "Factory phrase is connected to its editable Performance sequencer");
                const auto recalled=std::find_if(restored.graph.nodes.begin(),restored.graph.nodes.end(),
                    [](const NodeSpec& n){return n.type=="seq.performance";});
                require(recalled!=restored.graph.nodes.end() && recalled->performance &&
                        *recalled->performance==*prismPerformance(starter==24),"Recall preserves all four phrase tracks");
            }
            for (int pass=0; pass<(starter>=24?2:1); ++pass) {
                const bool musical=pass==1;
                Runtime instrument(restored.graph);
                instrument.clock.tempo(restored.tempo);
                const int frames=48000*(musical?12:starter==23?8:5);
                AudioBuffer<float> sound(2,frames);
                float peak=0;
                const std::array<int,8> phrase{48,55,51,60,58,51,67,55};
                constexpr int step=14400;
                for(int i=0;i<frames;i+=quantum){
                    NoteEventBlock keysDown;keysDown.begin(quantum);
                    auto key=[&](int pitch,bool on,float velocity){
                        keysDown.push({0,1,uint64_t(pitch)+1,on?NoteEventKind::On:NoteEventKind::Off,pitch,velocity});
                    };
                    if(musical) {
                        // Play one four-bar pass from the recalled patch, then render its tail.
                        if(i==0)instrument.clock.play(true);
                        if(i==int(std::lround(16*60*48000/restored.tempo)))instrument.clock.play(false);
                    }else if(starter==23){
                        for(int pitch : {48,55,62,65}){
                            if(i==0)key(pitch,true,.8f);
                            if(i==48000*4)key(pitch,false,0);
                        }
                    }else if(i<8*step && (i%step==0 || i%step==step/2)){
                        const int index=i/step;
                        key(phrase[index]+(starter==22?12:0),i%step==0,index%3==0?.95f:.58f);
                    }
                    instrument.render(sound.getWritePointer(0,i),sound.getWritePointer(1,i),quantum,
                                      {},nullptr,keysDown.size()?&keysDown:nullptr);
                }
                sound.applyGain(document.gain);
                peak=sound.getMagnitude(0,frames);
                require(std::isfinite(peak)&&peak>.001f&&peak<1.f,"Device preset produces audio at intended gain");
                auto wav=directory.getChildFile(musical?(starter==24?"Prism afterimage.wav":"Optical vapour.wav"):(String("device-")+String(starter)+".wav"));
                wav.deleteFile();auto stream=wav.createOutputStream();WavAudioFormat format;
                std::unique_ptr<AudioFormatWriter> writer(format.createWriterFor(stream.get(),48000,2,24,{},0));
                if(writer)stream.release();
                require(writer&&writer->writeFromAudioSampleBuffer(sound,0,frames),"Write device audition");
            }
            if(starter>=24) {
                ScopedValueSetter<bool> simulatedOutput(running,true);
                auto live=handles.at("sequence")->performance;
                require(!player.playing.load() && player.tempo.load()==restored.tempo,"Preset recalls its transport tempo");
                restart.onClick();
                play.onClick();
                std::array<float,480> block{};
                const int barFrames=int(std::lround(4*60*48000/restored.tempo));
                float peak=0;
                for(int offset=0;offset<=8*barFrames;offset+=int(block.size())) {
                    player.collect();
                    player.render(block.data(),int(block.size()));
                    for(float sample:block)peak=std::max(peak,std::abs(sample));
                }
                require(peak>.001f && live->passes[0]==2 && live->steps[0]==0,
                        "Play seq loops the saved phrase twice without keyboard input");
                play.onClick();
                player.render(block.data(),int(block.size()));
                auto* sequenceEditor=hardware.find("sequence")->performance->openEditor(false);
                sequenceEditor->selectPattern(0,0);
                sequenceEditor->selectStep(0);
                sequenceEditor->pitchControl().setValue(73,sendNotificationSync);
                auto edited=readRack(JSON::parse(JSON::toString(rackJSON(document))));
                auto seq=std::find_if(edited.graph.nodes.begin(),edited.graph.nodes.end(),
                    [](const NodeSpec& n){return n.type=="seq.performance";});
                require(presetDirty && seq!=edited.graph.nodes.end() && seq->performance->tracks[0].patterns[0].steps[0].pitch==73,
                        "Edited factory phrase is marked modified and survives preset serialization");
            }
        }
        for(int pad:{15,16,19,20}){const auto d=factoryDocument(pad,.25f);require(!d.panel.sections.empty()&&d.view=="panel","Pad has a curated panel and opens in it");
            for(const auto& section:d.panel.sections)for(const auto& c:section.controls)require(panelControlValid(d,c),"Curated pad control resolves to a real parameter");}
        require(render(factoryDocument(3,.25f).graph)==render(starterDocument(3,.25f).graph),"Catalogue load keeps starter audio");
        require(parseTags(" Warm, Berlin School ,poly_mod,warm,, ")==std::vector<std::string>{"warm","berlin-school","poly-mod"},"Tag normalisation and de-duplication");
        auto filterCount=[&](PresetFilter f){browser.filter=std::move(f);browser.applyFilter();return browser.visibleCount();};
        for(const auto& category:{"Pad","Drums","Ostinato"}){
            PresetFilter f;f.category=category;f.collection="factory";
            const int count=filterCount(f);
            std::set<int> visible,expected;
            for(int row=0;row<count;++row)visible.insert(browser.visibleEntry(row).starter);
            for(const auto& entry:factoryPresets())if(entry.info.category==category)expected.insert(entry.starter);
            require(visible==expected && count==int(expected.size()),"Category filter returns exactly the matching factory presets");
            if(f.category=="Pad")require(visible.count(74),"Spans strings in Pad");
            if(f.category=="Ostinato")require(visible.count(75),"Spans pitch sequence in Ostinato");
            if(f.category=="Drums")require(visible.count(66)&&visible.count(67),"Both drum arrangements are in Browse");
        }
        {PresetFilter f;f.tags={"granular","sample"};require(filterCount(f)==3,"The granular and sample tags find the grain sampler patches");}
        {PresetFilter f;f.tags={"berlin-school"};require(filterCount(f)==3,"Tag filter");}
        {PresetFilter f;f.tags={"analog","ambient"};require(filterCount(f)==2,"Tags combine with AND");}
        {PresetFilter f;f.search="prophet poly-mod pad";require(filterCount(f)==1&&browser.visibleEntry(0).starter==16,"Search by name");}   // request 324 added six Prophet patches
        {PresetFilter f;f.search="EUCLIDEAN sequence";const int n=filterCount(f);   // request 305 added 808 machine and Band-pass steps
         require(n==4,("Search words across tags and category ("+std::to_string(n)+" found)").c_str());}
        browser.cycleRating("factory:16");browser.cycleRating("factory:20");
        {PresetFilter f;f.collection="favourites";require(filterCount(f)==2,"Favourites collection");}
        {Preferences reread(prefs.file());require(reread.list("favourites").size()==2,"Favourites persist in the settings file");}
        {
            browser.setRating("factory:20",3);browser.setRating("factory:18",2);
            require(browser.visibleEntry(0).starter==20&&browser.visibleEntry(1).starter==18&&browser.visibleEntry(2).starter==16,
                    "Favourites default to three, two, then one star");
            TableListBox* table=nullptr;
            for(auto* child:browser.getChildren())if(auto* t=dynamic_cast<TableListBox*>(child))table=t;
            require(table&&table->getHeader().isColumnVisible(1),"The rating column is visible");
            showBrowser(true);
            {FileOutputStream stream(directory.getChildFile("favourite-ratings.png"));stream.setPosition(0);stream.truncate();
             require(PNGImageFormat().writeImageToStream(browser.createComponentSnapshot(browser.getLocalBounds()),stream),"Rating capture");}
            showBrowser(false);
            PresetBrowser reopened(prefs,browser.libraryFolder());
            require(reopened.rating("factory:20")==3&&reopened.rating("factory:18")==2,"Exact star counts survive reopening");
            Preferences legacy(directory.getChildFile("settings/legacy-stars.settings"));
            legacy.setList("favourites",StringArray{"factory:16"});
            PresetBrowser migrated(legacy,browser.libraryFolder());
            require(migrated.rating("factory:16")==1,"Existing favourites start as one star");
            migrated.cycleRating("factory:16");migrated.cycleRating("factory:16");
            require(migrated.rating("factory:16")==3,"Header action reaches three stars");
            migrated.cycleRating("factory:16");
            require(!migrated.isFavourite("factory:16"),"Cycling past three removes the favourite");
            browser.setRating("factory:20",1);browser.setRating("factory:18",0);
        }
        {const auto* e=browser.step("factory:16",1);require(e&&e->key=="factory:20","Next follows the filtered list");
         e=browser.step("factory:20",1);require(e&&e->key=="factory:16","Next wraps");e=browser.step("factory:16",-1);require(e&&e->key=="factory:20","Previous wraps");}
        presetKey.clear();stepPreset(1);
        require(presetKey=="factory:16"&&currentView=="panel"&&synthPanel.isVisible()&&!rackView.isVisible(),"Header next loads the first favourite in its saved panel view");
        require(synthPanel.isCurated()&&synthPanel.layoutSound(),"Prophet panel layout");
        zoomLabel.onClick();const int normalPanelHeight=synthPanel.control("filter","cutoff_hz")->getHeight();
        zoomOut.onClick();
        require(zoomOut.isShowing() && !zoomOut.getBounds().intersects(status.getBounds()) && synthPanel.knobSize()==38
                && synthPanel.control("filter","cutoff_hz")->getHeight()<normalPanelHeight && synthPanel.layoutSound(),"Panel minus shrinks real controls");
        zoomIn.onClick();require(synthPanel.knobSize()==44,"Panel plus restores density");
        zoomFit.onClick();require(synthPanel.automaticDensity()&&synthPanel.layoutSound(),"Panel Fit restores responsive layout");
        auto* cutoff=synthPanel.control("filter","cutoff_hz");require(cutoff!=nullptr,"Panel shows the filter cutoff");
        const auto& filterParameters=panel("analog.filter").parameters;
        const size_t cutoffIndex=size_t(std::find_if(filterParameters.begin(),filterParameters.end(),[](const Parameter& x){return x.id=="cutoff_hz";})-filterParameters.begin());
        cutoff->slider.setValue(1500,sendNotificationSync);
        require(handles.at("filter")->values[cutoffIndex].load()==1500&&std::abs(hardware.find("filter")->knobs[cutoffIndex]->slider.getValue()-1500)<1e-3,"Panel edit reaches the DSP handle and the rack card");
        hardware.find("filter")->knobs[cutoffIndex]->slider.setValue(900,sendNotificationSync);
        require(std::abs(cutoff->slider.getValue()-900)<1e-3,"Rack card edit moves the panel knob");
        auto valueOf=[&](const std::string& node,const std::string& key){for(const auto& n:document.graph.nodes)if(n.id==node)for(const auto& v:n.parameters)if(v.first==key)return v.second;return -1.f;};
        require(valueOf("filter","cutoff_hz")==900&&presetDirty,"Panel edits are saved in the patch and mark it modified");
        for(int pad:{15,16,19,20}){
            require(loadFactory(pad),"Pad preset loads");drain();
            require(currentView=="panel"&&synthPanel.isCurated()&&synthPanel.layoutSound()&&!presetDirty,"Pad opens in a sound panel layout");
            capture(String(pad==15?"panel-ob-swell":pad==16?"panel-prophet":pad==19?"panel-xpander":"panel-drone")+".png");
        }
        setSize(1120,800);resized();require(synthPanel.layoutSound(),"Panel layout at minimum window size");capture("panel-minimum.png");setSize(1440,940);resized();
        require(commit(RackDocument{rackPreset(3),.25f,{}},"source"),"Two-oscillator rack");setView("panel",true);
        require(!synthPanel.isCurated()&&synthPanel.sectionCount()==5&&synthPanel.layoutSound()&&synthPanel.control("mixer","gain_b")!=nullptr,"Automatic panel: one section per module with parameters");
        capture("panel-automatic.png");
        require(document.view=="panel"&&readRack(rackJSON(document)).view=="panel","Manual view switch is saved with the patch");
        require(commit(starterDocument(8,.25f),"sequence"),"Pattern rack");require(synthPanel.launcherCount()==1,"Sequencer appears as an editor launcher");
        prefs.set("viewPolicy",String("modular"));require(loadFactory(15),"OB swell");require(currentView=="modular","Always-modular preference overrides the patch view");
        prefs.set("viewPolicy",String("panel"));require(loadFactory(0),"VA starter");require(currentView=="panel","Always-panel preference overrides the patch view");
        prefs.set("viewPolicy",String("patch"));
        // Library: save, overwrite guard, in-place metadata edit, older files, unreadable files.
        auto padAudio=[](const RackDocument& d){Runtime r(d.graph);std::vector<float> l(48000),rr(48000);NoteEventBlock on;on.begin(quantum);on.push({0,1,61,NoteEventKind::On,60,.7f});
            for(int i=0;i<48000;i+=quantum)r.render(l.data()+i,rr.data()+i,quantum,Note{},nullptr,i==0?&on:nullptr);l.insert(l.end(),rr.begin(),rr.end());return l;};
        require(loadFactory(16),"Prophet for saving");showSaveForm();
        browser.setFormFields("My Prophet sweep","Pad"," Warm, Berlin School, poly_mod","Saved by the native check");capture("browser-save.png");
        require(browser.saveFromForm(false).empty()&&!browser.isSaving(),"Save to library");
        const auto savedFile=browser.userFolder().getChildFile("My Prophet sweep.optisynth");
        require(savedFile.existsAsFile()&&presetKey=="user:"+savedFile.getFullPathName().toStdString()&&!presetDirty,"Library file written and becomes the current preset");
        const auto savedDocument=readRack(JSON::parse(savedFile));
        require(savedDocument.info.tags==std::vector<std::string>{"warm","berlin-school","poly-mod"}&&savedDocument.view=="panel"&&!savedDocument.panel.sections.empty()&&savedDocument.info.category=="Pad","Saved metadata, view and curated panel");
        require(padAudio(savedDocument)==padAudio(document),"Saved preset sounds the same");
        require(saveToLibrary(document.info,true,false)=="exists","An existing name needs confirmation before replacing");
        browser.filter=PresetFilter{};browser.applyFilter();browser.selectKey(presetKey);
        browser.setFormFields("My Prophet sweep","Texture","dark, slow","Edited by the native check");
        require(browser.saveFromForm(false).empty(),"Edit user preset metadata");
        const auto edited=readRack(JSON::parse(savedFile));
        require(edited.info.category=="Texture"&&edited.info.tags==std::vector<std::string>{"dark","slow"}&&padAudio(edited)==padAudio(savedDocument)&&edited.panel.sections.size()==savedDocument.panel.sections.size(),"Edited metadata only; same sound and panel");
        require(document.info.category=="Texture"&&presetDisplay.detail.startsWith("Texture"),"Editing the loaded preset updates the header");
        auto older=rackJSON({rackPreset(0),.25f,{}});for(const char* k:{"info","view","panel"})older.getDynamicObject()->removeProperty(k);older.getDynamicObject()->setProperty("version",5);
        require(browser.libraryFolder().getChildFile("Old rack.optisynth").replaceWithText(JSON::toString(older))&&browser.libraryFolder().getChildFile("Broken.optisynth").replaceWithText("{not json"),"Library fixtures");
        browser.rescan();{PresetFilter f;f.collection="user";require(filterCount(f)==2,"User collection lists readable files only");}
        {
            const auto oldFile=browser.libraryFolder().getChildFile("Old rack.optisynth");
            require(oldFile.setLastModificationTime(juce::Time(1000000000000LL)),"Set a known older file date");
            browser.rescan();browser.setSortOrder(6,false);
            require(browser.visibleEntry(0).file==savedFile && browser.visibleEntry(1).file==oldFile,"User files sort by modification time");
            PresetBrowser reopened(prefs,browser.libraryFolder());
            reopened.filter.collection="user";reopened.applyFilter();
            require(reopened.visibleEntry(0).file==savedFile&&reopened.visibleEntry(1).file==oldFile,"Date sort survives browser reopen");
            browser.setSortOrder(0,true);
        }
        {const auto* old=browser.entry("user:"+browser.libraryFolder().getChildFile("Old rack.optisynth").getFullPathName().toStdString());
         require(old&&old->info.name=="Old rack"&&old->category()=="Uncategorised","Version 5 file listed by file name");
         updatePresetInfo(old->file,{"Old rack","Template","",{"legacy"}});const auto upgraded=readRack(JSON::parse(browser.libraryFolder().getChildFile("Old rack.optisynth")));
         require(upgraded.info.tags==std::vector<std::string>{"legacy"}&&render(upgraded.graph)==render(rackPreset(0)),"Older file upgraded with its sound unchanged");}
        browser.rescan();browser.filter=PresetFilter{};browser.applyFilter();browser.selectKey(presetKey);capture("browser.png");
        setSize(1120,800);resized();capture("browser-minimum.png");setSize(1440,940);resized();showBrowser(false);
        {   // Request 184: Browse, click-away close, the settings gear and header icons.
            showBrowser(false);browseButton.onClick();
            require(browser.isVisible()&&browseButton.getToggleState(),"Browse opens the preset browser");
            browserClickAway(&browser);require(browser.isVisible(),"A click inside the browser keeps it open");
            browserClickAway(&play);require(!browser.isVisible()&&!browseButton.getToggleState()&&!presetDisplay.getToggleState(),"A click elsewhere closes the browser");
            showSaveForm();browserClickAway(&play);require(browser.isVisible(),"A save form in progress stays open");
            showBrowser(false);
            require(viewMenu.getButtonText().isEmpty()&&int(viewMenu.getProperties()["icon"])==int(optiui::Icon::gear)&&!viewMenu.getTooltip().isEmpty(),"Settings sits behind a gear");
            for(auto* b:{&prevPreset,&nextPreset,&browseButton,&savePreset,&variationButton,&play,&restart,&audio,&silence})
                require(int(b->getProperties()["icon"])!=0&&&b->getLookAndFeel()==&optiui::HeaderLook::instance(),"Header buttons carry icons");
            const auto policy=prefs.text("viewPolicy","patch");
            applySetting(3);require(prefs.text("viewPolicy","")=="panel","Settings sets the view on load");
            applySetting(policy=="panel"?3:policy=="modular"?2:1);
            const bool cables=hardware.showCables;applySetting(10);require(hardware.showCables!=cables&&cablesButton.getToggleState()==hardware.showCables,"Settings toggles cables");applySetting(10);
            require(player.masterDynamicsEnabled.load(),"Master dynamics defaults on");
            applySetting(41);require(!player.masterDynamicsEnabled.load() && prefs.number("masterDynamics",1)==0,"Master dynamics bypass persists");
            applySetting(41);require(player.masterDynamicsEnabled.load() && prefs.number("masterDynamics",0)==1,"Master dynamics re-enables");
            capture("header-icons.png");
        }
        // Format: version 6 round trip, version 5 compatibility, strict panel references, pruning.
        {const auto again=readRack(rackJSON(document));
         require(again.info.name==document.info.name&&again.info.tags==document.info.tags&&again.view==document.view&&again.panel.sections.size()==document.panel.sections.size()&&again.panel.style==document.panel.style,"Version 6 round trip");
         auto v5=rackJSON(document);v5.getDynamicObject()->setProperty("version",5);const auto five=readRack(v5);require(five.info.name.empty()&&five.panel.sections.empty(),"Version 5 ignores version 6 fields");
         auto bad=rackJSON(document);auto* sections=bad.getDynamicObject()->getProperty("panel").getDynamicObject()->getProperty("sections").getArray();
         (*(*sections)[0].getDynamicObject()->getProperty("controls").getArray())[0].getDynamicObject()->setProperty("parameter","no_such_parameter");
         bool rejected=false;try{readRack(bad);}catch(const std::exception&){rejected=true;}require(rejected,"Panel control with a missing parameter rejected on read");}
        require(replaceModule("vco2","osc.sine"),"Replace oscillator B");
        {bool stale=false,sound=true;for(const auto& section:document.panel.sections)for(const auto& c:section.controls){stale|=c.node=="vco2"&&c.parameter=="saw";sound&=panelControlValid(document,c);}
         require(!stale&&sound&&synthPanel.control("vco2","transpose")!=nullptr,"Replacing a module prunes stale panel controls and keeps shared ones");}
        // Request 72: density (not scaling), rows, arrows, keyboard with a kept sequencer, user presets.
        require(loadFactory(15),"OB swell for density");setView("modular",true);setDensity(44);
        auto fontsFixed=[&]{for(const auto& m:hardware.modules)for(const auto& k:m->knobs)if(k->isVisible()&&(std::abs(k->label.getFont().getHeight()-text::label)>.01f))return false;return true;};
        require(hardware.getTransform().isIdentity()&&fontsFixed(),"Normal density preserves control text");
        const auto normalHeight=hardware.getHeight();const int normalVco=hardware.find("vco1")->getWidth();
        capture("rack-normal.png");
        const int normalVcoHeight=hardware.find("vco1")->getHeight();
        // Text sets the column widths, so compact cards get shorter (smaller knobs, tighter rows), not narrower.
        setDensity(32);require(hardware.find("vco1")->getWidth()<=normalVco&&hardware.find("vco1")->getHeight()<normalVcoHeight&&hardware.getHeight()<normalHeight&&fontsFixed(),"Compact: smaller knobs and spacing, same text size");
        capture("rack-compact.png");
        // Fit: the largest density that shows everything; when nothing does (12 modules, readable text), the most compact.
        fitDensity();require(hardware.knob==32,"Fit falls back to Compact when the whole rack cannot be shown");
        {const auto saved=document;require(commit(RackDocument{rackPreset(3),.25f,{}},"source"),"Six-module rack for Fit");fitDensity();
         std::fprintf(stderr,"Rack fit: width %d/%d, height %d/%d, knob %d\n",hardware.getWidth(),rackView.getWidth(),hardware.getHeight(),rackView.getHeight()-rackView.getScrollBarThickness(),hardware.knob);
         require(hardware.getWidth()<=rackView.getWidth()&&hardware.getHeight()<=rackView.getHeight()-rackView.getScrollBarThickness()&&hardware.knob>32,"Fit shows a six-module rack whole at a roomier density");
         capture("rack-fit.png");require(commit(saved,"filter"),"Back to the OB rack");}
        setDensity(60);capture("rack-large.png");
        selectNode("reverb");require(rackView.getViewArea().intersects(hardware.find("reverb")->getBounds()),"Selected module scrolled into view");
        {Preferences reread(prefs.file());require(int(reread.number("rackKnob",0))==60,"Density saved as a preference");}
        for(int i=0;i<10;++i)hardware.magnified(.99f);
        require(hardware.knob==52,"Incremental trackpad pinch reduces rack density");
        for(int i=0;i<10;++i)hardware.magnified(1.01f);
        require(hardware.knob==60,"Incremental outward pinch restores density");
        hardware.magnified(1.3f);require(hardware.knob==60,"Pinch past the largest size stays there");hardware.magnified(.7f);require(hardware.knob==52,"Pinch in steps density down");
        setSize(1120,800);resized();fitDensity();capture("rack-fit-minimum.png");setSize(1440,940);resized();setDensity(44);
        // Rows chosen by hand, saved with the patch.
        editRows("filter",1);
        require(document.rows.size()>=2&&document.rows[1].front()=="filter"&&hardware.find("filter")->getX()<=HardwareRack::margin+HardwareRack::gap,"Start a new row with the filter");
        editRows("vca",1);editRows("vco1",4);
        require(readRack(rackJSON(document)).rows==document.rows,"Rows saved in the patch");
        require(hardware.find("vco1")->getX()>hardware.find("vco2")->getX(),"Move right reorders within a row");
        capture("rack-rows.png");
        {auto removed=document;removed.graph.modulations.erase(std::remove_if(removed.graph.modulations.begin(),removed.graph.modulations.end(),[](const Modulation& m){return m.source.node=="breath";}),removed.graph.modulations.end());
         removed.graph.nodes.erase(std::remove_if(removed.graph.nodes.begin(),removed.graph.nodes.end(),[](const NodeSpec& n){return n.id=="breath";}),removed.graph.nodes.end());
         require(commit(removed,"vco1"),"Remove a module from hand-made rows");
         bool gone=true;for(const auto& row:document.rows)for(const auto& id:row)gone&=id!="breath";require(gone,"Removed modules leave the rows");}
        editRows("vco1",5);require(document.rows.empty(),"Automatic rows again");
        // Header arrows, arrow keys, browser keys.
        loadFactory(17);drain();
        nextPreset.onClick();drain();require(presetKey=="factory:18","Header next arrow loads the next preset");
        prevPreset.onClick();drain();require(presetKey=="factory:17","Header previous arrow");
        keyPressed(KeyPress(KeyPress::rightKey));drain();require(presetKey=="factory:18","Right arrow key: next preset");
        keyPressed(KeyPress(KeyPress::leftKey));drain();require(presetKey=="factory:17","Left arrow key: previous preset");
        {PresetFilter f;f.collection="favourites";browser.filter=f;browser.applyFilter();}
        nextPreset.onClick();drain();require(presetKey!="factory:17","Arrows still step when the current preset is outside the browser's filter");
        browser.filter=PresetFilter{};browser.applyFilter();
        showBrowser(true);browser.selectKey("factory:0");browser.keyPressed(KeyPress(KeyPress::downKey));
        require(browser.visibleEntry(1).key=="factory:1"&&browser.keyPressed(KeyPress(KeyPress::returnKey))&&presetKey=="factory:1","Browser: down arrow then Return loads the next row");
        showBrowser(false);
        // User presets in Presets/User are found (request 73).
        require(browser.userFolder().getChildFile("Lush test.optisynth").replaceWithText(JSON::toString(rackJSON(factoryDocument(15,.25f)))),"User preset fixture");
        browser.rescan();require(browser.entry("user:"+browser.userFolder().getChildFile("Lush test.optisynth").getFullPathName().toStdString())!=nullptr,"Presets/User is listed");
        // Keyboard plays a pad that a kept sequencer drives (the reported silence).
        browser.setKeepSequence(true);loadFactory(17);drain();require(loadFactory(15),"OB swell keeps the sequencer");drain();
        {bool driven=false;for(const auto& c:document.graph.connections)driven|=c.destination.node=="voices"&&c.destination.port=="notes";require(driven,"Sequencer drives the pad's voices");
         player.playing=false;std::array<float,480> block{};for(int i=0;i<4;++i){player.collect();player.render(block.data(),480);}
         keys.noteOn(1,60,.8f);float peak=0;for(int i=0;i<300;++i){player.collect();player.render(block.data(),480);for(float x:block)peak=std::max(peak,std::abs(x));}
         keys.noteOff(1,60,0);require(peak>.001f,"Keyboard plays the pad while a kept sequencer is stopped");}
        require(synthPanel.launcherCount()==1,"The kept sequencer appears on the curated panel");
        browser.setKeepSequence(false);
        require(directory.getChildFile("panel-browser-check.txt").replaceWithText("PASS: "+String(int(factoryPresets().size()))+"-entry factory catalogue with categories/tags; curated pad panels resolve; category, tag (AND), word search and favourites filters; favourites persist; previous/next wrap through the filtered list; pad presets open in their saved panel view; panel <-> rack card <-> DSP handle synchronisation; automatic panel and sequencer launcher; view preference overrides; save to library, overwrite guard, in-place metadata edit with identical audio, version 5 listing/upgrade, unreadable files skipped; version 6 round trip, version 5 compatibility, strict panel references, pruning on module replacement; density (fixed text, compact masonry tiers, compact/fit/large), hand-made rows saved and pruned, scroll-into-view, pinch steps, saved density; header arrows, arrow keys, browser down/Return, arrows outside the filter; Presets/User listed; keyboard plays a sequencer-driven pad; native captures. Settings and library inside the snapshot folder. No audio device opened.\n"),"Write panel/browser receipt");
        {
            require(loadFactory(49),"Held wire keyboard arp loads");
            setView("modular",true);focusMode.setToggleState(false,dontSendNotification);
            auto* card=hardware.find("arp");require(card && card->saveArp.isVisible(),"Arp capture control on playing card");
            setSize(1120,800);resized();capture("chord-arp-minimum.png");
            setSize(1440,940);resized();capture("chord-arp.png");
            player.restart();player.tempo=120;player.playing=true;
            for(int pitch:{57,60,64})player.noteEvent(pitch,.75f,true);
            float peak=0;
            for(int at=0;at<108000;at+=120){
                float l[120],r[120];player.render(l,r,120);
                for(float x:l)peak=std::max(peak,std::abs(x));
            }
            require(peak>.005f,"Live keyboard chord sounds through standalone arp");
            const auto file=saveArpTake("arp");require(file.existsAsFile(),"Captured performance written to user library");
            require(document.graph.nodes.front().type=="seq.chord_arp" && player.playing,"Capture leaves original playing");
            player.releaseAll();player.playing=false;
            require(loadUserFile(file),"Captured arp preset reopens");
            auto saved=document.graph.nodes.front().performance;
            require(saved && saved->tracks[0].patterns[0].last==15,"Recalled Performance pattern holds sixteen steps");
            std::set<int> pitches;int rests=0;
            for(int i=0;i<16;++i){const auto& s=saved->tracks[0].patterns[0].steps[size_t(i)];if(s.on)pitches.insert(s.pitch);else ++rests;}
            require(pitches.size()>2 && rests>0,"Export uses polyphonic keyboard input and preserves rests");
            require(directory.getChildFile("chord-arp-check.txt").replaceWithText("PASS: playable keyboard chord, capture, stored rests and pitches, recall in Performance, normal and minimum layouts.\n"),"Arp receipt");
        }
        {
            Random fixed(2007);
            for(auto model:{"seq.pattern","seq.euclidean","seq.stage","seq.performance","seq.orbit","seq.probability","seq.chord_arp","seq.memory"}){
                NodeSpec initial{"seq",model,{}};
                auto kept=rollSequence(initial,false,fixed),total=rollSequence(initial,true,fixed);
                require(kept.type==initial.type && total.type==initial.type,"Roll keeps typed output ports");
                require(kept.performance||!kept.parameters.empty(),"Keep mode generates sequence");
                require(total.performance||!total.parameters.empty(),"Total generates sequence");
            }
            auto d=starterDocument(13,.35f);require(commit(d,"sequence"),"Performance roll preset");drain();
            auto h=handles.at("sequence");auto dataBefore=document.graph.nodes.front().performance;
            auto base=dataBefore?*dataBefore:defaultPerformance();
            player.playing=true;rollCurrentSequence("sequence",false);
            const auto rolled=document.graph.nodes.front().performance;
            require(rolled && !(*rolled==base) && rolled->tracks[0].patterns[0].traversal==base.tracks[0].patterns[0].traversal,"Playing Performance keep mode edits its score");
            require(h==handles.at("sequence")&&player.playing,"Sequencer roll retains the playing instance");
            undoRoll();require(document.graph.nodes.front().performance==dataBefore,"Undo restores stored score");player.playing=false;
            d=starterDocument(49,.35f);d.graph.nodes.emplace_back("meter","utility.stereo_mix",std::vector<std::pair<std::string,float>>{});
            d.graph.connections.push_back({d.graph.outputs.front(),{"meter","a"}});d.graph.outputs={{"meter","out"}};
            require(commit(d,"meter"),"Metered output");drain();auto* card=hardware.find("meter");
            auto& m=handles.at("meter")->meters;m[0]=1.25f;m[1]=.4f;m[2]=1;
            tickMixerMeters();require(card->mixMeter.clear.isEnabled()&&editor.mixMeter.clear.isEnabled(),"Clip visible in rack and focus");
            auto png=directory.getChildFile("mixer-clip.png").createOutputStream();
            require(png && PNGImageFormat().writeImageToStream(card->mixMeter.createComponentSnapshot(card->mixMeter.getLocalBounds()),*png),"Mixer meter snapshot");
            card->mixMeter.clear.onClick();tickMixerMeters();require(!editor.mixMeter.clear.isEnabled(),"Clip reset synchronized");
            require(directory.getChildFile("roll-meter-check.txt").replaceWithText("PASS: eight sequencer models, live Performance score and undo, rack and focus meters and clear.\n"),"Roll/meter receipt");
        }
        {
            browser.setKeepSequence(false);browser.filter=PresetFilter{};browser.applyFilter();
            require(loadFactory(16),"Open factory pad for replacement");drain();
            const auto key=presetKey;
            const auto seed=document;
            const auto originalAudio=padAudio(seed);
            // Older versions could already have a user copy with the same display name.
            const auto userCopy=presetFileFor(browser.userFolder(),seed.info.name);
            writePresetFile(userCopy,rackJSON(seed));const auto originalCopy=userCopy.loadFileAsString();
            browser.rescan();
            if(!browser.isFavourite(key))browser.cycleRating(key);
            setParameter("filter","cutoff_hz",160.f);
            const auto expectedAudio=padAudio(document);
            require(expectedAudio!=originalAudio,"Factory overwrite fixture changes the sound");
            const auto factoryFile=browser.entry(key)->file;
            showSaveForm();
            require(saveToLibrary(document.info,true,false)=="exists" && !factoryFile.exists(),"First factory overwrite uses the replace prompt");
            require(browser.saveFromForm(true).empty() && presetKey==key && !presetDirty,"Save replaces the current factory entry");
            require(userCopy.loadFileAsString()==originalCopy,"A same-named user copy survives factory replacement");
            PresetBrowser reopened(prefs,browser.libraryFolder());
            const auto* stored=reopened.entry(key);
            require(stored && stored->factory() && reopened.isFavourite(key) && stored->updated==factoryFile.getLastModificationTime() &&
                    !reopened.entry("user:"+factoryFile.getFullPathName().toStdString()),"Reopened library retains one factory entry, its favourite and save time");
            require(loadFactory(15),"Switch away before recalling replacement");drain();
            loadPreset(*stored);drain();
            require(presetKey==key && padAudio(document)==expectedAudio,"Browser recall plays the overwritten sound");
            showSaveForm();browser.setFormFields("Separate variation","Pad","separate","Independent copy");
            require(browser.saveFromForm(false).empty() && presetKey!=key && padAudio(readLibraryPatch(*stored))==expectedAudio,"A different name saves a separate preset");
            // Edit details of an untouched factory entry while another sound is loaded.
            browser.selectKey("factory:15");const auto playing=presetKey;
            browser.setFormFields("Edited swell","Pad","slow","Updated details");
            require(browser.saveFromForm(false).empty() && presetKey==playing,"Edit factory details without loading the selected preset");
            const auto* renamed=browser.entry("factory:15");
            require(renamed && renamed->info.name=="Edited swell" && padAudio(readLibraryPatch(*renamed))==padAudio(factoryDocument(15,.25f)),
                    "First metadata write preserves the selected factory sound");
            require(loadUserFile(factoryFile) && presetKey==key,"Importing the saved factory file preserves its identity");
            require(directory.getChildFile("factory-overwrite-check.txt").replaceWithText(
                "PASS: replace, rename, favourite, updated time, separate copy, same-name collision, fresh catalogue, import and rendered recall."),"Factory save receipt");
        }
        require(directory.getChildFile("ui-check.txt").replaceWithText("PASS: independent controls; rack/focus synchronization; JSON/audio recall; invalid-edit preservation; dormant add/remove; typed routing and cycle rejection; contextual replacement; 26 panel layouts; legacy rack import; background sample and Spectral loading/recall/cancellation; contextual sequencer editing and transport. No audio device opened.\n"),"Write UI receipt");
    }
private:
    struct InputRow { Label label;ComboBox choice;std::vector<Endpoint> ports; };
    HostedRack* hosted;
    uint64_t hostRevision=0;
    bool hostAudioFlowing=false;
    bool bindingHost=false;
    void recordHostEdit(){
        if(hosted && !bindingHost && !switchingLayer)hosted->edit(hostRevision,document,presetKey,presetDirty);
    }
    void syncHostedRack(){
        if(hostRevision==hosted->revision())return;
        const ScopedValueSetter<bool> binding(bindingHost,true);
        cancelLoading();
        closeOutputMixer();
        auto state=hosted->snapshot();
        layer=state.layer;
        layers=std::move(state.layers);
        multiMode=state.multi;
        multiInfo=std::move(state.multiInfo);
        multiKey=std::move(state.multiKey);
        multiButton.setToggleState(multiMode,dontSendNotification);
        document=std::move(state.document);
        handles=std::move(state.handles);
        routeHandles=std::move(state.routes);
        activeCount=state.active;
        presetKey=state.preset;
        presetDirty=state.edited;
        hostRevision=state.revision;
        updateTransport();
        gain.setValue(document.gain,dontSendNotification);
        refresh({});
        applyViewPolicy();
        updateLayerButtons();
        if(matrixWindow)matrixWindow->refresh(document);
        if(flowButton.getToggleState())flow.rebuild(document.graph,registry,selected);
        updatePresetDisplay();
        message(state.error.isEmpty()?String("Ready - play from the track or the keyboard"):state.error,state.error.isNotEmpty());
    }
    Preferences prefs;PresetBrowser browser;
    std::unique_ptr<Player> ownPlayer;Player& player;OutputConverter converter;RackDocument document{rackPreset(0),.25f};
    double* timedPublication=nullptr;
    SampleLoader sampleLoader;bool loading=false;
    std::shared_ptr<RouteControls> routeHandles;
    std::unique_ptr<MatrixWindow> matrixWindow;
    TextButton matrixButton{"Matrix"};
    Registry registry=moduleRegistry();
    MidiKeyboardState keys;MidiKeyboardComponent keyboard;TypingKeyboard typing;
    ListBox rack;ModulePanel editor{"all"};Values panelValues;
    HardwareRack hardware;Viewport rackView;SynthPanelView synthPanel;TextButton focusMode{"Focus module"};TooltipWindow tips{this,700};
    std::map<std::string,std::shared_ptr<Controls>> handles;
    std::vector<std::unique_ptr<InputRow>> inputs;
    Component::SafePointer<ModuleBrowser> moduleBrowser;std::vector<Endpoint> outputPorts;
    std::vector<int> held;std::set<int> sustained;bool sustain=false;std::string selected;int activeCount=0;
    ComboBox output;
    TextButton add{"Add module"},remove{"Remove"},audio{"Audio off"},silence{"Silence"};
    LoadMeter dspMeter;Label outputLabel,viewHint;bool offlineChecks=false,audioStarting=false;
    std::atomic<uint64_t> callbacks{0};uint64_t lastCallbacks=0;double lastCallbackAt=0;
    PresetDisplay presetDisplay;
    TextButton prevPreset{String::fromUTF8("\xe2\x80\xb9")},nextPreset{String::fromUTF8("\xe2\x80\xba")},favouriteButton{starOff},savePreset{"Save"};
    TextButton panelViewButton{"Panel"},modularViewButton{"Modular"},viewMenu{"Settings"};
    TextButton zoomOut{String::fromUTF8("\xe2\x88\x92")},zoomLabel{"Normal"},zoomIn{"+"},zoomFit{"Fit"};
    String pendingReplacementMessage;
    std::string currentView="modular",presetKey,pendingPreset;bool pendingMovement=false;bool presetDirty=false;
    Slider gain;TextEditor routes;Label status,keyboardHelp;
    TextButton play{"Play seq"},restart{"Restart"},tempoSource{"Use patch tempo"};Slider tempo;Label position;
    std::unique_ptr<FileChooser> chooser;
    int movementFrame=0;
    bool refreshing=false,running=false,openPatternWhenReady=false,openPerformanceWhenReady=false,openReferenceWhenReady=false;
    int bodyBottom() const {return getHeight()-185;}
    SignalFlow flow;TextButton flowButton{"Signal flow"},cablesButton{"Cables"};
    // Request 210: header rows, the same in every view.
    static constexpr int rowOne=12,rowTwo=58,rowThree=104,rowHeight=32;
    int bodyTop() const {return rowThree+rowHeight+10;}
    // Request 71: presets, views and zoom.
    void showBrowser(bool show){
        // Request 242: the browser always opens on Patches; with Multi on, a patch loads into the edited layer.
        if(show){browser.endSaving();browser.showKind(false);browser.rescan();updatePatchTarget();browser.setCurrent(presetKey);}
        browser.setVisible(show);presetDisplay.setToggleState(show,dontSendNotification);browseButton.setToggleState(show,dontSendNotification);
        if(show){browser.toFront(false);browser.focusList();}else grabKeyboardFocus();
    }
    // Request 241: patches save as patches; with Multi on, Save saves a multi in its own dialog.
    void showSaveForm(){if(multiMode)showMultiSaveDialog();else showPatchSaveForm();}
    void showPatchSaveForm(){
        hostedSaveDialog.reset();
        if(multiDialog){multiDialog->setVisible(false);delete multiDialog.getComponent();}
        if(layerEmpty()){message("This layer is empty: load a preset or add a module before saving.",true);return;}
        showBrowser(true);browser.showSaveForm(document.info,currentView=="panel");
    }
    PresetInfo multiFormInfo() const {
        if(!multiInfo.name.empty())return multiInfo;
        PresetInfo fresh;fresh.name="Untitled multi";fresh.category=document.info.category.empty()?"Drums":document.info.category;
        return fresh;
    }
    String layerSummary() const {
        String s;for(int i=0;i<Player::layerCount;++i)if(layerUsed(i))s+=(s.isEmpty()?"":",   ")+String::charToString(juce_wchar('A'+i))+"  "+layerName(i);
        return s.isEmpty()?String("No layer holds a sound yet"):s;
    }
    void showMultiSaveDialog(){
        if(!otherLayersInUse()&&layerEmpty()){message("Every layer is empty: load patches into the layers before saving a multi.",true);return;}
        showBrowser(false);
        if(hostedSaveDialog && hostedSaveDialog->isVisible()){hostedSaveDialog->toFront(true);return;}
        if(multiDialog){multiDialog->toFront(true);return;}
        auto dialog=std::make_unique<optiui::MultiSaveDialog>(multiFormInfo(),browser.categoryChoices(),browser.knownTags(),layerSummary(),
                                                              String::charToString(juce_wchar('A'+layer)));
        auto* d=dialog.get();
        d->save=[this](const PresetInfo& info,bool overwrite){return saveMultiToLibrary(info,overwrite);};
        d->closed=[this]{MessageManager::callAsync([safe=SafePointer<RackSynth>(this)]{if(safe&&safe->multiDialog){safe->multiDialog->setVisible(false);delete safe->multiDialog.getComponent();}});};
        d->saveLayerAsPatch=[this]{MessageManager::callAsync([safe=SafePointer<RackSynth>(this)]{if(safe)safe->showPatchSaveForm();});};
        if(hosted){
            d->closed=[safe=SafePointer<RackSynth>(this)]{MessageManager::callAsync([safe]{if(safe)safe->hostedSaveDialog.reset();});};
            hostedSaveDialog=std::make_unique<optiui::RackToolWindow>(*this,"Save multi",Colour(0xff1f2427));
            hostedSaveDialog->setContentOwned(dialog.release(),true);
            hostedSaveDialog->positionTool(d->getWidth()+8,d->getHeight()+34);
            hostedSaveDialog->setVisible(true);hostedSaveDialog->toFront(true);
            return;
        }
        DialogWindow::LaunchOptions o;o.content.setOwned(dialog.release());o.dialogTitle="Save multi";o.dialogBackgroundColour=Colour(0xff1f2427);
        o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;
        multiDialog=o.launchAsync();
    }
    optiui::MultiSaveDialog* multiSaveDialog(){return multiDialog?dynamic_cast<optiui::MultiSaveDialog*>(multiDialog->getContentComponent()):nullptr;}
    void setMultiMode(bool on){
        if(on==multiMode&&multiButton.getToggleState()==on)return;
        multiMode=on;multiButton.setToggleState(on,dontSendNotification);
        player.selectedOnly.store(!on);
        if(!hosted)prefs.set("multiMode",int(on));
        if(!on&&mixerBox){mixerBox->setVisible(false);mixerBox->dismiss();}
        if(!on&&otherLayersInUse())message("Multi off: only layer "+String::charToString(juce_wchar('A'+layer))+" plays. The other layers are kept for when Multi is on again.");
        else if(on)message("Multi on: layers A to D play together. Save now saves a multi.");
        updateLayerButtons();updatePresetDisplay();resized();
    }
    // A press anywhere else in this window closes the browser. Menus, dialogs and file choosers are
    // separate windows and leave it open, as does a save form with typing in progress.
    struct ClickAway final : MouseListener { std::function<void(Component*)> pressed; void mouseDown(const MouseEvent& e) override {if(pressed)pressed(e.eventComponent);} } clickAway;
    TextButton browseButton{"Browse"};
    void browserClickAway(Component* c){
        if(!browser.isVisible()||!c||browser.isSaving())return;
        if(c->getTopLevelComponent()!=getTopLevelComponent())return;
        for(Component* keep:{static_cast<Component*>(&browser),static_cast<Component*>(&presetDisplay),static_cast<Component*>(&browseButton)})
            if(c==keep||keep->isParentOf(c))return;
        showBrowser(false);
    }
    void showSettingsMenu(){
        PopupMenu menu,size;const auto policy=prefs.text("viewPolicy","patch");
        menu.addSectionHeader("When a patch loads, open");
        menu.addItem(1,"The view saved with the patch",true,policy=="patch");menu.addItem(2,"Always the modular view",true,policy=="modular");menu.addItem(3,"Always the synth panel",true,policy=="panel");
        menu.addSectionHeader("New modulation sources");
        menu.addItem(4,"Default LFO rate   "+lfoRateText(defaultLfoHz()));
        menu.addSectionHeader("Rack");
        menu.addItem(10,"Show patch cables",true,hardware.showCables);
        const int knob=currentView=="panel"?synthPanel.knobSize():hardware.knob;
        for(size_t i=0;i<densityKnobs.size();++i)size.addItem(20+int(i),densityName(densityKnobs[i]),true,knob==densityKnobs[i]);
        size.addSeparator();size.addItem(29,"Fit to the window");
        menu.addSubMenu("Control size",size);
        menu.addSectionHeader("Presets");
        menu.addItem(30,"Keep the current sequence when loading",true,browser.keepCurrentSequence());
        menu.addItem(31,"Show the preset library folder");
        menu.addSectionHeader("Layers A to D");
        menu.addItem(50,"Save multi to a file (every layer and the mixer)...");
        menu.addItem(51,"Open a multi file...");
        menu.addSectionHeader("Backups");
        menu.addItem(52,"Back up presets now");
        menu.addItem(53,"Show preset backups");
        menu.addSectionHeader("Audio");
        menu.addItem(41,"Master compressor / limiter",!hosted,player.masterDynamicsEnabled.load());
        menu.addItem(40,"Audio and MIDI devices...",!hosted);
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&viewMenu),[safe=SafePointer<RackSynth>(this)](int result){if(safe)safe->applySetting(result);});
    }
    void applySetting(int result){
        if(result>=1&&result<=3){prefs.set("viewPolicy",String(result==1?"patch":result==2?"modular":"panel"));applyViewPolicy();}
        else if(result==4)editDefaultLfoRate();
        else if(result==10){hardware.showCables=!hardware.showCables;cablesButton.setToggleState(hardware.showCables,dontSendNotification);prefs.set("showRackCables",int(hardware.showCables));hardware.repaint();}
        else if(result>=20&&result<20+int(densityKnobs.size()))setDensity(densityKnobs[size_t(result-20)]);
        else if(result==29)fitDensity();
        else if(result==30)browser.setKeepSequence(!browser.keepCurrentSequence());
        else if(result==31)browser.libraryFolder().revealToUser();
        else if(result==52){const auto f=backupPresetLibrary(true);message(f==File()?String("No preset library to back up"):"Presets backed up to "+f.getFullPathName());}
        else if(result==53){const auto root=presetBackupRoot();root.createDirectory();root.revealToUser();}
        else if(result==50||result==51){
            const auto folder=browser.libraryFolder().getChildFile("Sets");folder.createDirectory();
            setChooser=std::make_unique<FileChooser>(result==50?"Save set":"Open set",folder,"*.optisynthset");
            const int flags=result==50?FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode;
            setChooser->launchAsync(flags|FileBrowserComponent::canSelectFiles,[safe=SafePointer<RackSynth>(this),save=result==50](const FileChooser& c){
                if(!safe)return;const auto file=c.getResult();if(file==File())return;
                if(save){const auto target=file.withFileExtension("optisynthset");if(safe->saveSet(target))safe->message("Saved set "+target.getFileName());}
                else if(safe->openSet(file))safe->message("Opened set "+file.getFileName());
            });
        }
        else if(result==41){
            const bool enabled=!player.masterDynamicsEnabled.load();
            player.masterDynamicsEnabled.store(enabled);prefs.set("masterDynamics",int(enabled));
        }
        else if(result==40){
            DialogWindow::LaunchOptions o;
            auto* selector=new AudioDeviceSelectorComponent(deviceManager,0,0,1,2,true,false,true,false);selector->setSize(560,440);
            o.content.setOwned(selector);o.dialogTitle="Audio and MIDI devices";o.dialogBackgroundColour=Colour(0xff1f2427);
            o.escapeKeyTriggersCloseButton=true;o.useNativeTitleBar=true;o.resizable=false;o.launchAsync();
        }
    }
    bool loadFactory(int index){
        try{
            const auto* entry=browser.entry("factory:"+std::to_string(index));
            if(!entry)throw std::runtime_error("Unknown factory preset");
            auto next=withCurrentSequence(document,readLibraryPatch(*entry),browser.keepCurrentSequence(),hosted!=nullptr);
            return commit(std::move(next),index==25?"gate":index==24?"shimmer":index==21?"gate":index==22||index==23?"delay":index==15||index==16||index==19||index==20?"filter":index>=8?"sequence":"source","factory:"+std::to_string(index));
        }catch(const std::exception& e){message(e.what(),true);return false;}
    }
    bool loadUserFile(const File& file){
        if(file.hasFileExtension("optisynthset"))return openSet(file);   // request 240: a multi
        try{
            PresetEntry imported{"user:"+file.getFullPathName().toStdString(),{},{},-1,file,{}};
            const auto* listed=browser.entryForFile(file);
            const auto& entry=listed?*listed:imported;
            if(!commit(readLibraryPatch(entry),"",entry.key))return false;
            if(!loading)message("Opened "+file.getFileName());return true;
        }catch(const std::exception& e){message(String(file.getFileName())+": "+e.what(),true);return false;}
    }
    void loadPreset(const PresetEntry& e){
        if(e.multi){if(openSet(e.file))message("Opened multi "+String(e.info.name));return;}   // request 240
        if(e.factory())loadFactory(e.starter);else loadUserFile(e.file);}
    void stepPreset(int delta){browser.ensureScanned();if(const auto* e=browser.step(multiMode?multiKey:presetKey,delta,multiMode)){const auto copy=*e;loadPreset(copy);}}
    void updatePatchTarget(){browser.setPatchTarget(multiMode?String::charToString(juce_wchar('A'+layer)):String());}
    // Request 240: every layer as a multi in the library's Multis folder.
    std::string saveMultiToLibrary(const PresetInfo& info,bool overwrite){
        if(loading)return "Wait for the patch to finish loading";
        const auto file=presetFileFor(browser.libraryFolder().getChildFile("Multis"),info.name).withFileExtension("optisynthset");
        const bool same=!multiKey.empty()&&multiKey=="user:"+file.getFullPathName().toStdString();
        if(file.exists()&&!overwrite&&!same)return "exists";
        file.getParentDirectory().createDirectory();
        if(!saveSet(file,&info))return "Could not save the multi";
        multiInfo=info;multiKey="user:"+file.getFullPathName().toStdString();
        browser.rescan();updateLayerButtons();updatePresetDisplay();
        message("Saved multi "+String(info.name)+" (every layer and the mixer) to the preset library");return {};
    }
    std::string saveToLibrary(const PresetInfo& info,bool panelView,bool overwrite){
        if(loading)return "Wait for the patch to finish loading";
        if(layerEmpty())return "This layer is empty: save every layer as a multi instead";
        const auto* loaded=browser.entry(presetKey);
        const bool samePreset=loaded && String(info.name).equalsIgnoreCase(String(loaded->info.name));
        const auto file=samePreset?loaded->file:presetFileFor(browser.userFolder(),info.name);
        const auto key=samePreset?loaded->key:"user:"+file.getFullPathName().toStdString();
        if((samePreset || file.exists()) && !overwrite)return "exists";
        try{auto saved=document;saved.info=info;saved.view=panelView?"panel":"modular";writePresetFile(file,rackJSON(saved));
            rollUndo.reset();
            document.info=info;document.view=saved.view;presetKey=key;presetDirty=false;
            browser.rescan();synthPanel.build(document);refreshVcoActivity();updatePresetDisplay();
            message("Saved "+String(info.name)+" to the preset library"+(document.samples.empty()?"":" - WAV files remain external"));return {};
        }catch(const std::exception& e){return e.what();}
    }
    // byHand: the user chose the view, so the patch remembers it for the next save.
    void setView(const std::string& view,bool byHand){
        pinchDistance=0;
        if(byHand)flowButton.setToggleState(false,dontSendNotification);
        currentView=view=="panel"?"panel":"modular";if(byHand){document.view=currentView;recordHostEdit();}
        panelViewButton.setToggleState(currentView=="panel",dontSendNotification);modularViewButton.setToggleState(currentView!="panel",dontSendNotification);
        if(status.getText().startsWith("Ready"))message(currentView=="panel"?"Ready - play the keyboard and shape the sound on the panel":"Ready - select a module to edit");
        resized();repaint();
    }
    void applyViewPolicy(){
        const auto policy=prefs.text("viewPolicy","patch");
        setView(policy=="panel"||policy=="modular"?policy.toStdString():document.view,false);
    }
    TextButton seqRollButton{"Roll seq"};
    TextButton seqWindowButton{"Sequencer"},drumWindowButton{"Drums"};   // request 232
    // Request 234: layers A–D. The selected layer lives in document, handles and routeHandles
    // as before; the others are kept here while their runtimes play in the Player.
    using StoredLayer=HostedRack::StoredLayer;
    std::array<StoredLayer,Player::layerCount> layers;int layer=0;bool switchingLayer=false;
    std::array<TextButton,Player::layerCount> layerButtons;TextButton mixButton{"Mix"},outputMixButton{"Output mix"};
    Component::SafePointer<CallOutBox> outputMixBox;
    PresetInfo multiInfo;std::string multiKey;   // request 240: the multi last opened or saved
    std::unique_ptr<optiui::RackToolWindow> hostedSaveDialog;
    bool multiMode=false;TextButton multiButton{"Multi"};Component::SafePointer<DialogWindow> multiDialog;   // request 241
    Component::SafePointer<CallOutBox> mixerBox;std::unique_ptr<FileChooser> setChooser;
    void showSequenceRoll(){
        if(layerEmpty()){message("This layer is empty: load a preset with a sequencer first.",true);return;}
        PopupMenu menu;
        std::vector<std::string> ids;
        for(const auto& n:document.graph.nodes)if(n.type.rfind("seq.",0)==0)ids.push_back(n.id);
        if(ids.empty())menu.addItem(1,"This patch has no sequencer",false);
        for(int i=0;i<int(ids.size());++i){
            PopupMenu sub;
            auto& m=ids.size()==1?menu:sub;
            m.addItem(2*i+1,"Keep mode");m.addItem(2*i+2,"Total random");
            if(ids.size()>1)menu.addSubMenu(String(ids[i])+" / "+panel(modelOf(ids[i])).name,sub);
        }
        menu.addSeparator();menu.addItem(2*int(ids.size())+3,"Undo last roll",bool(rollUndo));
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&seqRollButton),[safe=SafePointer<RackSynth>(this),ids](int action){
            if(!safe||!action)return;
            if(action==2*int(ids.size())+3){safe->undoRoll();return;}
            if(size_t((action-1)/2)<ids.size())safe->rollCurrentSequence(ids[(action-1)/2],action%2==0);
        });
    }
    void rollCurrentSequence(const std::string& id,bool total){
        if(loading){message("Wait for the preset to finish loading");return;}
        auto next=document;
        try{
            for(auto& n:next.graph.nodes)if(n.id==id){
                n=rollSequence(n,total,Random::getSystemRandom());
                auto before=document;const auto previousKey=presetKey;const bool dirty=presetDirty;
                applyRollValues(next);
                rollUndo=RollUndo{std::move(before),document,false,dirty,presetKey,false};
                if(variations)variations->setUndoEnabled(true);
                message(String(id)+(total?" / Total random":" / Keep mode"));return;
            }
        }catch(const std::exception& e){message(e.what(),true);}
    }
    TextButton variationButton{"Randomise"};
    Component::SafePointer<VariationPanel> variations;
    Component::SafePointer<ModuleDiceEditor> diceEditor;
    struct RollUndo {RackDocument before,after; bool structural,dirty;std::string previousKey;bool generated;};
    std::optional<RollUndo> rollUndo;
    uint64_t rollRevision=0;
    std::unique_ptr<ThreadPool> rollWorker;
    std::future<RollOutcome> pendingRoll;
    std::function<String(RollOutcome)> acceptRoll;
    std::function<void()> pendingRollComplete;
    std::shared_ptr<FavouriteRangeCache> favouriteCache=std::make_shared<FavouriteRangeCache>();
    PatchVariation variation{uint32_t(Random::getSystemRandom().nextInt())};

    // A settings roll uses the same live controls as a knob drag. Restore sparse
    // parameter lists as well, so undo recovers the exact saved document.
    void applyRollValues(const RackDocument& target){
        for(size_t i=0;i<target.graph.nodes.size();++i){
            const auto& desired=target.graph.nodes[i];
            auto& current=document.graph.nodes[i];
            if(current.drum!=desired.drum){
                current.drum=desired.drum;
                const int kit=int(std::lround(nodeParameter(target.graph,current.id,"kit",0)));
                const auto data=current.drum?current.drum:drumFactoryArrangement(kit);
                publishDrumPattern(current.id,*data);
                presetDirty=true;updatePresetDisplay();
            }
            if(current.performance!=desired.performance){
                current.performance=desired.performance;
                const auto& data=current.performance?*current.performance:defaultPerformance();
                auto h=handles.find(current.id);
                if(h!=handles.end()&&h->second&&h->second->performance)h->second->performance->publish(data);
                if(auto* card=hardware.find(current.id);card&&card->performance)card->performance->setData(data);
                if(editor.instance==current.id&&editor.performance)editor.performance->setData(data);
                presetDirty=true;updatePresetDisplay();
            }
            if(current.parameters==desired.parameters)continue;
            auto h=handles.find(current.id);
            const auto batch=current.type.rfind("seq.",0)==0 && h!=handles.end()?h->second:nullptr;
            struct Batch {
                std::shared_ptr<Controls> h;
                explicit Batch(std::shared_ptr<Controls> c):h(std::move(c)){if(h)h->editRevision.fetch_add(1);}
                ~Batch(){if(h)h->editRevision.fetch_add(1);}
            } edit(batch);
            for(const auto& p:panel(desired.type).parameters){
                auto value=[&](const NodeSpec& n){for(const auto& item:n.parameters)if(item.first==p.id)return item.second;return p.initial;};
                const auto next=value(desired);
                if(value(current)!=next)setParameter(desired.id,p.id,next);
            }
            current.parameters=desired.parameters;
        }
        if(matrixWindow&&matrixWindow->isVisible())matrixWindow->refresh(document);
    }
    // Requests 172, 179, 180: the roll ranges persist in the app preferences; locks travel with the patch.
    RollSettings rollSettings() const {
        const auto stored=prefs.text("rollSettings","");
        if(stored.isNotEmpty())return RollSettings::fromVar(JSON::parse(stored));
        RollSettings s;   // carry the 0.0.44 module range forward
        s.modulesMin=std::clamp(int(prefs.number("rollMin",1)),1,8);s.modulesMax=std::clamp(int(prefs.number("rollMax",3)),s.modulesMin,8);
        return s;
    }
    void storeRollSettings(const RollSettings& s){prefs.set("rollSettings",JSON::toString(s.toVar(),true));}
    // The roll's level check lives with the roll (PatchVariation.h) so the audit uses the same rule.
    struct Loudness { double rms=0; float peak=0; };
    static Loudness probe(const RackDocument& d){const auto l=rollListen(d);return {l.rms,l.finite?l.peak:99.f};}
    // Used by the isolated native checks while their message loop is occupied by snapshots.
    String waitForRollCheck(){
        if(!pendingRoll.valid())return {};
        if(pendingRoll.wait_for(std::chrono::seconds(30))!=std::future_status::ready)
            throw std::runtime_error("Randomise worker timed out");
        return collectRoll();
    }
    String rollForCheck(Roll mode,const std::string& id){return rollForCheck(mode,id,rollSettings());}
    String rollForCheck(Roll mode,const std::string& id,const RollSettings& settings){
        auto result=rollPatch(mode,id,settings);
        return pendingRoll.valid()?waitForRollCheck():result;
    }
    String rollPatch(Roll mode,const std::string& id){return rollPatch(mode,id,rollSettings());}
    String rollPatch(Roll mode,const std::string& id,const RollSettings& settings,const std::vector<std::string>& displayed={}){
        if(layerEmpty()){message("This layer is empty: load a preset before rolling.",true);return "This layer is empty";}
        if(loading)return "Wait for the patch to finish loading";
        if(pendingRoll.valid())return "Checking the current roll...";
        auto original=std::make_shared<const RackDocument>(document);
        auto generator=std::make_shared<PatchVariation>(variation);
        auto work=std::make_shared<std::packaged_task<RollOutcome()>>(
            [original,generator,mode,id,settings,displayed,cache=favouriteCache,file=prefs.file(),library=browser.libraryFolder()]{
                const auto registry=moduleRegistry();
                const bool learn=settings.preferFavourites && (mode==Roll::module || mode==Roll::patch || mode==Roll::subset
                    || mode==Roll::newPatch || mode==Roll::chain);
                generator->favouriteRanges=learn?cache->get(file,library):nullptr;
                RollOutcome out;
                if(mode==Roll::newPatch){
                    auto fresh=generateChecked(*generator,settings,registry);
                    out.doc=std::move(fresh.doc);
                    out.lastReason=std::move(fresh.lastReason);
                    out.result=fresh.summary+" ("+String(fresh.level,1).toStdString()+" dBFS RMS)";
                }else out=rollChecked(*generator,*original,mode,id,settings,registry,displayed);
                if(learn && generator->favouriteRanges->empty() && out.doc)
                    out.result+=" (no usable favourites; using ordinary ranges)";
                return out;
            });
        if(!rollWorker)rollWorker=std::make_unique<ThreadPool>(ThreadPool::Options()
            .withThreadName("Optisynth patch audition").withNumberOfThreads(1).withThreadStackSizeBytes(8*1024*1024)
            .withDesiredThreadPriority(Thread::Priority::low));
        pendingRoll=work->get_future();
        acceptRoll=[this,original,generator,mode,id,settings,revision=rollRevision,target=layer,key=presetKey](RollOutcome outcome){
            variation=*generator;
            if(loading||revision!=rollRevision||target!=layer||key!=presetKey||
               JSON::toString(rackJSON(document),true)!=JSON::toString(rackJSON(*original),true))
                return String("Roll discarded because the patch changed.");
            return publishRoll(mode,id,settings,std::move(outcome));
        };
        rollWorker->addJob([work]{(*work)();});
        const String progress="Checking the new sound...";
        message(progress);
        return progress;
    }
    String collectRoll(){
        if(!pendingRoll.valid()||pendingRoll.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return {};
        auto publish=std::exchange(acceptRoll,{});
        String result;
        try{result=publish(pendingRoll.get());}
        catch(const std::exception& e){result=e.what();message(result,true);}
        if(variations)variations->setFeedback(result);
        if(status.getText()=="Checking the new sound...")message(result);
        return result;
    }
    String publishRoll(Roll mode,const std::string& id,const RollSettings& settings,RollOutcome outcome){
        try{
            const bool generating=mode==Roll::newPatch;
            const bool sequenced=generating&&outcome.doc&&hasClockedPattern(*outcome.doc);
            if(generating){
                if(!outcome.doc)return "Could not generate a playable patch: "+String(outcome.lastReason);
                if(!running)toggleAudio();
                if(!hosted&&!running)return "Could not open audio output. Choose an output in Settings > Audio and MIDI devices.";
                outcome.result=std::string(sequenced?(player.playing.load()?"Sequence playing: ":"Sequence preview / Play seq to loop: "):"Keyboard patch / play keys: ")+outcome.result;
            }
            if(!outcome.doc){
                const String refusal=outcome.lastReason=="variation within the original patch's take-to-take range"
                    ?String("Kept current patch. Try a wider Amount or include another sound module.")
                    :String("Kept current patch: ")+outcome.lastReason+".";
                message(refusal,true);return refusal;
            }
            std::string result=outcome.result;
            if(mode==Roll::module){
                const auto& nodes=outcome.doc->graph.nodes;
                const auto target=std::find_if(nodes.begin(),nodes.end(),[&](const auto& n){return n.id==id;});
                if(target!=nodes.end()){
                    if(isSequencerModule(target->type))result=id+" / sequence rolled";
                    else{
                        StringArray names;
                        if(target->type=="drum.machine"){
                            for(const auto& old:document.graph.nodes)if(old.id==id && old.drum!=target->drum)names.add("Drum pattern");
                        }
                        for(const auto& p:panel(target->type).parameters)
                            if(nodeParameter(document.graph,id,p.id,p.initial)!=nodeParameter(outcome.doc->graph,id,p.id,p.initial))names.add(p.label);
                        if(!names.isEmpty())result=id+" / "+names.joinIntoString(", ",0,3).toStdString()+
                            (names.size()>3?" +"+std::to_string(names.size()-3):"");
                    }
                }
            }
            if(outcome.judged)result+=(String(", level ")+(outcome.verdict.change>=0?"+":"")+String(outcome.verdict.change,1)+" dB").toStdString();
            if(outcome.uncertainPatch)result+=", within normal take-to-take variation";
            else if(outcome.subtlePatch)result+=", strongest measured within your ranges";
            if(outcome.eased>=0)result+=", Amount eased to "+std::to_string(outcome.eased)+"% to keep it sounding";
            auto accepted=std::move(outcome.doc);
            auto next=std::move(*accepted);
            const bool structural=generating || mode==Roll::deviceRouting || mode==Roll::chain || mode==Roll::modulation || mode==Roll::cable || mode==Roll::reroll || mode==Roll::cv || mode==Roll::repair || mode==Roll::rerollRoutes || (mode==Roll::patch&&settings.varyRoutes);
            auto before=document;const auto previousKey=presetKey;const bool dirty=presetDirty;
            if(structural){
                if(!commit(std::move(next),generating?"voice":selected,{},!generating))return status.getText();
            }else applyRollValues(next);
            auto finish=[this,before=std::move(before),structural,dirty,result,generating,sequenced,previousKey]() mutable {
                if(generating){player.auditionGenerated(sequenced);presetKey.clear();updatePresetDisplay();}
                if(variations){variations->showChanges(before,document);variations->setFeedback(result);}   // request 205: what this roll changed
                rollUndo=RollUndo{std::move(before),document,structural,dirty,previousKey,generating};
                if(variations){variations->setUndoEnabled(true);if(structural)variations->showModules(document,selected);}
                message(result);
            };
            if(loading){pendingRollComplete=std::move(finish);return "Preparing the new routing…";}
            finish();return result;
        }catch(const std::exception& e){message(e.what(),true);return e.what();}
    }
    bool moduleBypassed(const std::string& id) const {
        for(const auto& n:document.graph.nodes)if(n.id==id)return n.bypassed;
        return false;
    }
    void sectionSwitch(const std::vector<std::string>& ids,TextButton& anchor,bool bypass){
        auto apply=[safe=SafePointer<RackSynth>(this),bypass](const std::string& id){
            if(!safe||safe->modelOf(id).empty())return;
            if(bypass)safe->toggleModuleBypass(id);else safe->toggleRollLock(id);
        };
        if(ids.size()==1){apply(ids.front());return;}
        PopupMenu menu;menu.addSectionHeader(bypass?"Bypass modules":"Lock modules for rolls");
        for(size_t i=0;i<ids.size();++i)menu.addItem(int(i)+1,String(ids[i])+" / "+panel(modelOf(ids[i])).name,true,
            bypass?moduleBypassed(ids[i]):PatchVariation::locked(document,ids[i]));
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&anchor),[apply,ids](int result){
            if(result>0 && size_t(result)<=ids.size())apply(ids[size_t(result-1)]);
        });
    }
    void toggleModuleBypass(const std::string& id){
        cancelLoading();
        for(auto& n:document.graph.nodes)if(n.id==id){
            n.bypassed=!n.bypassed;
            auto h=handles.find(id);if(h!=handles.end() && h->second)h->second->bypassed.store(n.bypassed);
            refreshModuleSwitches();return;
        }
    }
    // A lock is "node" or "node.parameter". Locks are part of the patch.
    void toggleRollLock(const std::string& key){
        if(document.rollLocks.count(key))document.rollLocks.erase(key);else document.rollLocks.insert(key);
        refreshModuleSwitches();
    }
    void refreshModuleSwitches(){
        presetDirty=true;updatePresetDisplay();
        for(auto& card:hardware.modules)bindModuleDice(*card);
        bindModuleDice(editor);synthPanel.updateRollButtons();
        if(variations)variations->showModules(document,selected);
    }
    void showRollLocks(const std::string& node,Component* target){
        auto found=std::find_if(document.graph.nodes.begin(),document.graph.nodes.end(),[&](const NodeSpec& x){return x.id==node;});
        if(found==document.graph.nodes.end())return;
        const NodeSpec* n=&*found;
        PopupMenu menu;menu.addSectionHeader(String(node)+"  /  Randomise never changes");
        menu.addItem(1,"The whole module",true,document.rollLocks.count(node)>0);menu.addSeparator();
        std::vector<std::string> keys;
        auto add=[&](const Parameter& p){keys.push_back(p.id);menu.addItem(int(keys.size())+1,String(p.label),!document.rollLocks.count(node),document.rollLocks.count(node+"."+p.id)>0);};
        for(const auto* p:PatchVariation::controls(document,*n))add(*p);
        for(const auto* p:PatchVariation::choices(document,*n))add(*p);
        for(const auto& lock:document.rollLocks)if(lock.rfind(node+".",0)==0&&std::find(keys.begin(),keys.end(),lock.substr(node.size()+1))==keys.end()){
            keys.push_back(lock.substr(node.size()+1));menu.addItem(int(keys.size())+1,String(keys.back())+" (locked)",true,true);}
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(target),[safe=SafePointer<RackSynth>(this),node,keys](int result){
            if(!safe||result<=0)return;
            safe->toggleRollLock(result==1?node:node+"."+keys[size_t(result-2)]);
        });
    }
    String undoRoll(){
        if(!rollUndo || loading)return "No roll to undo";
        if(JSON::toString(rackJSON(document),true)!=JSON::toString(rackJSON(rollUndo->after),true)){
            return "The patch has other edits. Undo is unavailable for this roll.";
        }
        auto saved=*rollUndo;
        if(saved.structural){
            if(!commit(std::move(saved.before),selected,{},!saved.generated))return status.getText();
        }else applyRollValues(saved.before);
        auto finish=[this,dirty=saved.dirty,key=saved.previousKey]{
            presetKey=key;
            presetDirty=dirty;updatePresetDisplay();rollUndo.reset();
            if(variations){variations->setUndoEnabled(false);variations->showModules(document,selected);}
            message("Restored the patch before the last roll");
            if(variations)variations->clearChanges("Undo restored the patch before the last roll.");
        };
        if(loading){pendingRollComplete=std::move(finish);return "Restoring the previous routing…";}
        finish();return status.getText();
    }
    void showDiceSettings(const std::string& id,Component* anchor){
        if(!anchor)return;
        const auto type=modelOf(id);
        if(type.empty())return;
        const auto settings=rollSettings();
        const int family=rollFamily(type);
        const int amount=settings.perFamily && family>=0?settings.families[size_t(family)].warp:settings.amount;
        // Request 205: a custom range starts from the control share applied to this module.
        int countMin=settings.controlsMin,countMax=settings.controlsMax;
        if(settings.share)for(const auto& n:document.graph.nodes)if(n.id==id){
            const double eligible=double(std::max<size_t>(1,PatchVariation::controls(document,n).size()));
            countMin=std::clamp(int(std::lround(eligible*settings.shareMin/100.0)),1,16);countMax=std::clamp(int(std::lround(eligible*settings.shareMax/100.0)),countMin,16);}
        const ModuleDiceRange defaults{amount,amount,countMin,countMax};
        const auto existing=document.diceRanges.find(id);
        std::optional<ModuleDiceRange> local;
        if(existing!=document.diceRanges.end())local=existing->second;
        auto popup=std::make_unique<ModuleDiceEditor>(String(panel(type).name)+" / "+id,defaults,local,isSequencerModule(type),
            [safe=SafePointer<RackSynth>(this),id,type](std::optional<ModuleDiceRange> range){
                if(!safe || safe->modelOf(id)!=type)return;
                safe->cancelLoading();
                if(range)safe->document.diceRanges[id]=*range;
                else safe->document.diceRanges.erase(id);
                safe->presetDirty=true;
                safe->updatePresetDisplay();
            },document.routingDice.count(id)!=0,[safe=SafePointer<RackSynth>(this),id,type](bool wire){
                if(!safe || safe->modelOf(id)!=type)return;
                if(wire)safe->document.routingDice.insert(id);else safe->document.routingDice.erase(id);
                safe->presetDirty=true;safe->updatePresetDisplay();
                for(auto& card:safe->hardware.modules)if(card->instance==id)safe->bindModuleDice(*card);
                if(safe->editor.instance==id)safe->bindModuleDice(safe->editor);
                if(safe->variations)safe->variations->showModules(safe->document,id);
            });
        diceEditor=popup.get();
        CallOutBox::launchAsynchronously(std::move(popup),getLocalArea(anchor,anchor->getLocalBounds()),this);
    }
    void showVariations(const std::string& id){
        if(layerEmpty()){message("This layer is empty: load a preset before randomising.",true);return;}
        auto popup=std::make_unique<VariationPanel>(document,id,rollSettings(),
            [safe=SafePointer<RackSynth>(this)](Roll mode,const std::string& node)->String{if(!safe)return {};return mode==Roll::module?safe->rollModule(node):safe->rollPatch(mode,node);},
            [safe=SafePointer<RackSynth>(this)]()->String{return safe?safe->undoRoll():String();},bool(rollUndo),
            [safe=SafePointer<RackSynth>(this)](const RollSettings& s){if(safe)safe->storeRollSettings(s);},
            [safe=SafePointer<RackSynth>(this)](const std::string& node,Component* target){if(safe)safe->showRollLocks(node,target);},
            [safe=SafePointer<RackSynth>(this)](const std::string& node,Component* target){if(safe)safe->showDiceSettings(node,target);},
            [safe=SafePointer<RackSynth>(this)](const std::string& node){if(safe)safe->toggleRollLock(node);},
            [safe=SafePointer<RackSynth>(this)](const std::string& node){if(safe)safe->toggleModuleBypass(node);});
        variations=popup.get();
        CallOutBox::launchAsynchronously(std::move(popup),variationButton.getBounds(),this);
    }
    float defaultLfoHz() const {
        const auto value=prefs.number("defaultLfoHz",.0625);
        return std::isfinite(value)?float(std::clamp(value,.01,30.)):.0625f;
    }
    struct LfoRateSetting : Component {
        Label title;
        Slider rate;
        LfoRateSetting(){
            setSize(340,74);
            addAndMakeVisible(title);title.setText("Default LFO rate",dontSendNotification);
            title.setBounds(6,2,320,24);
            addAndMakeVisible(rate);rate.setBounds(4,28,330,40);
            rate.setName("Default LFO rate");
            rate.setTooltip("Enter Hz or seconds per cycle for new LFOs");
            rate.setSliderStyle(Slider::LinearHorizontal);rate.setScrollWheelEnabled(false);
            rate.setTextBoxStyle(Slider::TextBoxRight,false,160,26);
            rate.setRange(.01,30.);rate.setSkewFactorFromMidPoint(.25);
            rate.setDoubleClickReturnValue(true,.0625);
            configureLfoRateText(rate);
        }
    };
    Slider& editDefaultLfoRate(){
        auto content=std::make_unique<LfoRateSetting>();
        auto* slider=&content->rate;
        slider->setValue(defaultLfoHz(),dontSendNotification);
        slider->onValueChange=[safe=SafePointer<RackSynth>(this),slider]{
            if(safe)safe->prefs.set("defaultLfoHz",slider->getValue());
        };
        CallOutBox::launchAsynchronously(std::move(content),viewMenu.getBounds(),this);
        return *slider;
    }
    void updatePresetDisplay(){
        recordHostEdit();
        presetDisplay.title=document.info.name.empty()?"Untitled patch":String(document.info.name);presetDisplay.modified=presetDirty;
        String detail=document.info.category.empty()?String("No category"):String(document.info.category);
        for(size_t i=0;i<document.info.tags.size()&&i<4;++i)detail+="  /  "+String(document.info.tags[i]);
        // Request 241: with Multi on, the header names the multi and the layer being edited.
        if(multiMode){
            presetDisplay.title=multiInfo.name.empty()?"Untitled multi":String(multiInfo.name);presetDisplay.modified=false;
            detail="Multi  /  editing layer "+String::charToString(juce_wchar('A'+layer))+": "+(layerEmpty()?String("empty"):document.info.name.empty()?String("Untitled patch"):String(document.info.name));
        }
        presetDisplay.detail=detail;presetDisplay.repaint();
        updatePatchTarget();   // request 242: the browser names the layer a patch loads into
        const auto& shownKey=multiMode?multiKey:presetKey;   // request 241: the star follows the multi in Multi mode
        const bool favourite=browser.isFavourite(shownKey);favouriteButton.setButtonText(favourite?starOn+String(browser.rating(shownKey)):starOff);
        favouriteButton.setColour(TextButton::textColourOffId,favourite?orange:paper);favouriteButton.setEnabled(!shownKey.empty());
        browser.setCurrent(browser.showingMultis()?multiKey:presetKey);
    }
    // Request 72: rack density. Knob size and spacing change; text sizes never do.
    static constexpr std::array<int,5> densityKnobs{32,38,44,52,60};
    static String densityName(int knob){return knob<=32?"Compact":knob<=38?"Snug":knob<=44?"Normal":knob<=52?"Roomy":"Large";}
    int stepDensity(int direction) const {
        const bool panel=currentView=="panel";
        const int current=panel?synthPanel.knobSize():hardware.knob;
        if(panel && direction>0 && current>=60)return 72;
        if(panel && direction<0 && current>60)return 60;
        if(direction>0){for(int k:densityKnobs)if(k>current)return k;return densityKnobs.back();}
        for(auto it=densityKnobs.rbegin();it!=densityKnobs.rend();++it)if(*it<current)return *it;return densityKnobs.front();
    }
    float pinchDistance=0;
    double lastPinchMs=0;
    void pinch(float scale){
        if(browser.isVisible() || flow.isVisible() || !(scale>0))return;
        const auto now=Time::getMillisecondCounterHiRes();
        const float delta=std::log(scale);
        if(now-lastPinchMs>350 || delta*pinchDistance<0)pinchDistance=0;
        lastPinchMs=now;pinchDistance+=delta;
        if(std::abs(pinchDistance)<0.08f)return;
        setDensity(stepDensity(pinchDistance>0?1:-1));pinchDistance=0;
    }
    void setDensity(int knob){
        if(currentView=="panel"){
            synthPanel.preferKnob(knob);prefs.set("panelKnob",knob);
            zoomLabel.setButtonText(knob?String(knob)+" px":"Auto");
        }else{
            hardware.knob=std::clamp(knob,densityKnobs.front(),densityKnobs.back());prefs.set("rackKnob",hardware.knob);
            editor.knob=hardware.knob;editor.resized();arrangeRack();
        }
    }
    // Largest density at which the whole rack is visible without scrolling (else the most compact).
    void fitDensity(){
        if(currentView=="panel"){setDensity(0);return;}
        if(focusMode.getToggleState()){
            for(auto it=densityKnobs.rbegin();it!=densityKnobs.rend();++it){
                editor.knob=*it;const auto size=editor.naturalSize();
                if(editor.getLocalBounds().contains(size)){setDensity(*it);return;}
            }
            setDensity(densityKnobs.front());return;
        }
        const int w=rackView.getWidth()-rackView.getScrollBarThickness(),h=rackView.getHeight()-rackView.getScrollBarThickness();int chosen=densityKnobs.front();
        for(auto it=densityKnobs.rbegin();it!=densityKnobs.rend();++it){hardware.knob=*it;const auto size=hardware.arrange(w,h);if(size.getWidth()<=w&&size.getHeight()<=h){chosen=*it;break;}}
        setDensity(chosen);
    }
    void arrangeRack(){
        hardware.rows=document.rows;hardware.arrange(rackView.getWidth()-rackView.getScrollBarThickness(),rackView.getHeight()-rackView.getScrollBarThickness());
        zoomLabel.setButtonText(currentView=="panel"?(synthPanel.automaticDensity()?"Auto":String(synthPanel.knobSize())+" px"):densityName(hardware.knob));
    }
    // Rows: start a new row here, join the row above, move left / right, or wrap automatically.
    void showRowMenu(const std::string& id){
        auto rows=document.rows.empty()?hardware.shownRows():document.rows;
        size_t r=0,c=0;bool found=false;for(size_t i=0;i<rows.size()&&!found;++i)for(size_t j=0;j<rows[i].size();++j)if(rows[i][j]==id){r=i;c=j;found=true;break;}
        if(!found)return;
        PopupMenu menu;menu.addSectionHeader(String(id)+"  /  rack rows");
        if(handdrum::isHandDrum(modelOf(id))){menu.addItem(6,"Stroke map...");menu.addSeparator();}
        menu.addItem(9,"Dice settings...",!PatchVariation::locked(document,id) && !moduleBypassed(id));menu.addItem(7,"Randomise this module...");menu.addItem(10,"Roll this module's routing",!PatchVariation::locked(document,id) && !moduleBypassed(id));menu.addItem(8,"Lock from Randomise",true,document.rollLocks.count(id)>0);menu.addSeparator();
        menu.addItem(1,"Start a new row with this module",c>0);
        menu.addItem(2,"Join the row above",c==0&&r>0);
        menu.addItem(3,"Move left",c>0);menu.addItem(4,"Move right",c+1<rows[r].size());
        menu.addSeparator();menu.addItem(5,"Automatic rows (wrap to the window)",true,document.rows.empty());
        menu.showMenuAsync(PopupMenu::Options(),[safe=SafePointer<RackSynth>(this),id](int result){if(!safe)return;if(result==10){safe->rollPatch(Roll::deviceRouting,id);}else if(result==9){if(auto* card=safe->hardware.find(id))safe->showDiceSettings(id,&card->rollButton);}else if(result==7)safe->showVariations(id);else if(result==8)safe->toggleRollLock(id);else if(result>0)safe->editRows(id,result);});
    }
    void editRows(const std::string& id,int action){
        auto rows=document.rows.empty()?hardware.shownRows():document.rows;
        for(size_t r=0;r<rows.size();++r)for(size_t c=0;c<rows[r].size();++c)if(rows[r][c]==id){
            auto& row=rows[r];
            if(action==6){showDrumMap(id);return;}
            if(action==1&&c>0){std::vector<std::string> tail(row.begin()+long(c),row.end());row.erase(row.begin()+long(c),row.end());rows.insert(rows.begin()+long(r)+1,tail);}
            else if(action==2&&c==0&&r>0){rows[r-1].insert(rows[r-1].end(),row.begin(),row.end());rows.erase(rows.begin()+long(r));}
            else if(action==3&&c>0)std::swap(row[c],row[c-1]);
            else if(action==4&&c+1<row.size())std::swap(row[c],row[c+1]);
            else if(action==5)rows.clear();
            document.rows=rows;if(!presetDirty){presetDirty=true;updatePresetDisplay();}else recordHostEdit();
            arrangeRack();if(auto* p=hardware.find(id))rackView.setViewPosition(rackView.getViewPositionX(),std::max(0,p->getY()-8));
            return;
        }
    }
    const ModuleType& type(const std::string& id) const {for(const auto& t:registry)if(t.id==id)return t;throw std::invalid_argument("Unknown type");}
    void message(const String& text,bool error=false){status.setColour(Label::textColourId,error?Colour(0xffffb180):paper);status.setText(text,dontSendNotification);status.setTooltip(text);}
    void updateVcoActivity(ModulePanel& card){
        if(card.current!="analog.vco")return;
        const auto& id=card.instance;
        auto canRise=[&](const std::string& key){
            if(card.control(key)->slider.getValue()>0)return true;
            for(const auto& m:document.graph.modulations)
                if(m.destination.node==id && m.destination.port==key && m.amount!=0)return true;
            return false;
        };
        auto patched=[&](const std::string& port){
            for(const auto& c:document.graph.connections)if(c.destination.node==id && c.destination.port==port)return true;
            return false;
        };
        const bool pulse=canRise("pulse"),wave=pulse || canRise("saw") || canRise("triangle");
        const bool level=canRise("level"),fm=patched("fm"),pwm=patched("pwm");
        for(const auto& p:panel(card.current).parameters){
            const auto& key=p.id;String reason;
            if(!card.routed)reason="Route this oscillator to the instrument output.";
            else if(key=="fm_depth" && !fm)reason="Patch an audio source to FM.";
            else if(key=="pwm_depth" && !pwm)reason="Patch a control source to PWM.";
            else if((key=="pulse_width" || key=="pwm_depth") && !pulse)reason="Raise Pulse or modulate its level.";
            else if(key!="level" && !level)reason="Raise oscillator Level.";
            else if(!wave && key!="pulse" && key!="saw" && key!="triangle")reason="Raise a waveform level.";
            card.control(key)->showActivity(reason);
            if(editor.instance==id && editor.current==card.current)editor.control(key)->showActivity(reason);
            synthPanel.showActivity(id,key,reason);
        }
    }
    void refreshVcoActivity(){for(auto& card:hardware.modules)updateVcoActivity(*card);}
    void setParameter(const std::string& id,const std::string& key,float value) {
        cancelLoading();
        for(auto& n:document.graph.nodes)if(n.id==id){auto it=std::find_if(n.parameters.begin(),n.parameters.end(),[&](const auto& p){return p.first==key;});if(it==n.parameters.end())n.parameters.push_back({key,value});else it->second=value;}
        if(auto* p=hardware.find(id)){hardware.values[id][p->current][key]=value;p->setValue(key,value);}
        if(editor.instance==id){panelValues[editor.current][key]=value;editor.setValue(key,value);}
        synthPanel.setValue(id,key,value);
        if(key=="pulse" || key=="saw" || key=="triangle" || key=="level")
            if(auto* card=hardware.find(id))updateVcoActivity(*card);
        if(!presetDirty){presetDirty=true;updatePresetDisplay();}else recordHostEdit();
        auto handle=handles.find(id);if(handle!=handles.end()&&handle->second){
            auto node=std::find_if(document.graph.nodes.begin(),document.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id;});
            if(node!=document.graph.nodes.end()){const auto& ps=panel(node->type).parameters;for(size_t i=0;i<ps.size();++i)if(ps[i].id==key)handle->second->values[i]=value;}
        }
    }
    // Request 120: movement on a parameter (docs/ui/PARAMETER_MOVEMENT.md).
    enum class MovementView{panel,rack,focus};
    Component::SafePointer<CallOutBox> movementBox;
    std::string modelOf(const std::string& node) const {
        for(const auto& n:document.graph.nodes)if(n.id==node)return n.type;
        return {};
    }
    Control* movementControl(MovementView view,const Endpoint& e){
        if(view==MovementView::panel)return synthPanel.control(e.node,e.port);
        if(view==MovementView::focus)return editor.instance==e.node?editor.control(e.port):nullptr;
        auto* card=hardware.find(e.node);return card?card->control(e.port):nullptr;
    }
    String movementLabel(const Endpoint& e) const {
        PanelLayout scratch;const auto& layout=effectivePanel(document,scratch);
        for(const auto& sec:layout.sections)for(const auto& c:sec.controls)
            if(c.node==e.node&&c.parameter==e.port&&!c.label.empty())return String(c.label);
        if(const auto* spec=findParameter(modelOf(e.node),e.port))return String(spec->label);
        return String(e.port);
    }
    std::string newMovementId(const Endpoint& target) const {
        const auto base="move_"+target.node+"_"+target.port;auto id=base;
        for(int n=2;std::any_of(document.graph.nodes.begin(),document.graph.nodes.end(),
            [&](const NodeSpec& node){return node.id==id;});++n)id=base+"_"+std::to_string(n);
        return id;
    }
    static float defaultMovementAmount(const std::string& key){
        // Small for pitch and time, where a little deviation is already a lot (design study).
        for(const char* fine:{"time","transpose","pitch","fine","tune","predelay","shift","division"})
            if(key.find(fine)!=std::string::npos)return .04f;
        return .15f;
    }
    std::optional<MovementSample> movementOffset(const MovementLink& link){
        if(!link.lfo || !(hosted ? hostAudioFlowing : running))return {};
        const auto it=handles.find(link.source);if(it==handles.end()||!it->second)return {};
        const auto& source=*it->second;
        if(source.bypassed.load(std::memory_order_relaxed))return {};
        const float phase=source.lfoPhase.load(std::memory_order_relaxed);
        if(phase<0)return {};
        if(link.route>=0&&(!routeHandles||size_t(link.route)>=document.graph.modulations.size()))return {};
        const float depth=link.route<0?1.f:routeHandles->amounts[size_t(link.route)].load(std::memory_order_relaxed);
        return MovementSample{source.lfoOutput.load(std::memory_order_relaxed)*depth,phase,source.lfoRate.load(std::memory_order_relaxed)};
    }
    void rebindMovement(){
        synthPanel.bindMovement(document.graph);for(auto& card:hardware.modules)card->bindMovement(document.graph);
        if(!editor.current.empty())editor.bindMovement(document.graph);
    }
    void tickMovement(){
        synthPanel.tickMovement();
        if(rackView.isShowing())for(auto& card:hardware.modules)card->tickMovement();
        if(editor.isShowing())editor.tickMovement();
    }
    std::optional<std::pair<MovementView,Endpoint>> pendingMovementEditor;
    int movementGeneration=0;
    // Hide at once so no later capture or click meets a box that is only queued for deletion.
    void closeMovement(){pendingMovementEditor.reset();++movementGeneration;if(movementBox){movementBox->setVisible(false);movementBox->dismiss();}movementBox=nullptr;}
    // Structural edits rebuild the panel; reopen the editor on the rebuilt control unless closed meanwhile.
    void reopenMovement(MovementView view,const Endpoint& dest){
        closeMovement();
        if(loading&&pendingMovement){pendingMovementEditor.emplace(view,dest);return;}
        MessageManager::callAsync([safe=SafePointer<RackSynth>(this),view,dest,generation=movementGeneration]{
            if(safe&&safe->movementGeneration==generation &&
               !movementLinks(safe->document.graph,safe->modelOf(dest.node),dest.node,dest.port).empty())safe->showMovement(view,dest);});
    }
    MovementEditor* showMovement(MovementView view,const Endpoint& dest){
        closeMovement();
        auto* control=movementControl(view,dest);
        if(!control||!control->movementAvailable)return nullptr;
        const auto model=modelOf(dest.node);
        const auto links=movementLinks(document.graph,model,dest.node,dest.port);
        if(links.empty()){addMovement(view,dest);return nullptr;}   // first click: assign, then open
        std::vector<std::pair<std::string,int>> others;int ordinal=0;
        for(const auto& n:document.graph.nodes)if(n.type=="mod.lfo"){
            ++ordinal;
            if(std::none_of(links.begin(),links.end(),[&](const MovementLink& l){return l.source==n.id;}))others.push_back({n.id,ordinal});
        }
        MovementActions a;
        a.add=[this,view,dest]{addMovement(view,dest);};
        a.useExisting=[this,view,dest](const std::string& source){addMovement(view,dest,source);};
        a.setDepth=[this](const MovementLink& link,float v){setMovementDepth(link,v);};
        a.bypass=[this](const MovementLink& link,bool on){bypassMovement(link,on);};
        a.remove=[this,view,dest](const MovementLink& link){removeMovement(view,dest,link);};
        a.makeIndependent=[this,view,dest](const MovementLink& link){makeIndependent(view,dest,link);};
        a.setParameter=[this](const std::string& node,const std::string& key,float v){setParameter(node,key,v);rebindMovement();};
        a.sample=[this](const MovementLink& link){return movementOffset(link);};
        a.liveValue=[safe=SafePointer<Control>(control)]()->std::optional<float>{
            if(!safe||!safe->live)return {};
            return std::clamp(safe->modulatedValue(float(safe->slider.getValue()),*safe->live)+safe->cableOffset,
                              safe->param.minimum,safe->param.maximum);
        };
        a.routed=handles.count(dest.node)&&bool(handles.at(dest.node));
        a.labelOf=[this](const Endpoint& e){return movementLabel(e);};
        a.format=[safe=SafePointer<Control>(control)](float v){return safe?safe->slider.getTextFromValue(v):String(v,3);};
        auto content=std::make_unique<MovementEditor>(dest,control->param,float(control->slider.getValue()),document.graph,links,others,std::move(a));
        auto* raw=content.get();
        // Point at the whole control so the box opens beside the knob and its arcs stay visible.
        movementBox=&CallOutBox::launchAsynchronously(std::move(content),getLocalArea(control,control->getLocalBounds()),this);
        raw->focusFirstDepth();
        return raw;
    }
    void addMovement(MovementView view,const Endpoint& dest,const std::string& existing={}){
        auto next=document;auto source=existing;
        if(source.empty()){
            source=newMovementId(dest);
            // A free-running sine at unit amplitude: the route's Depth is the only depth (design study).
            next.graph.nodes.push_back({source,"mod.lfo",{{"rate",defaultLfoHz()},{"depth",1.f},{"wave",0.f},{"retrigger",0.f}}});
        }
        float amount=defaultMovementAmount(dest.port);
        if(const auto* p=findParameter(modelOf(dest.node),dest.port)){
            const float base=nodeParameter(next.graph,dest.node,dest.port,p->initial);
            const float position=p->logarithmic && p->minimum>0?std::log(base/p->minimum)/std::log(p->maximum/p->minimum)
                                                                :(base-p->minimum)/(p->maximum-p->minimum);
            // Keep a new sweep within the available travel. At an endpoint a one-sided sweep is intentional.
            if(position>0&&position<1)amount=std::min(amount,std::min(position,1-position));
        }
        next.graph.modulations.push_back({{source,"out"},dest,amount});
        if(!commit(std::move(next),selected,{},true))return;   // commit names the reason, e.g. a feedback loop
        if(!loading)message(movementLabel(dest)+" moves with LFO "+String(movementLinks(document.graph,modelOf(dest.node),dest.node,dest.port).back().number));
        reopenMovement(view,dest);
    }
    void setMovementDepth(const MovementLink& link,float v){
        if(link.route<0){setParameter(link.source,"depth",v);rebindMovement();return;}   // a cable has no route attenuator
        setRouteDepth(link.route,v);
        if(matrixWindow&&matrixWindow->isVisible())matrixWindow->refresh(document);
    }
    void setRouteDepth(int index,float depth){
        if(index<0 || size_t(index)>=document.graph.modulations.size())return;
        cancelLoading();
        auto& route=document.graph.modulations[size_t(index)];
        route.amount=depth;
        if(routeHandles)routeHandles->amounts[size_t(index)]=route.effectiveAmount();
        if(flow.isVisible())flow.updateDepth(index,depth);
        if(auto* card=hardware.find(route.destination.node))updateVcoActivity(*card);
        if(!presetDirty){presetDirty=true;updatePresetDisplay();}else recordHostEdit();
        rebindMovement();
    }
    void bypassMovement(const MovementLink& link,bool on){
        if(link.route<0 || size_t(link.route)>=document.graph.modulations.size())return;
        cancelLoading();
        auto& route=document.graph.modulations[size_t(link.route)];
        route.bypassed=on;
        if(matrixWindow&&matrixWindow->isVisible())matrixWindow->refresh(document);
        if(routeHandles)routeHandles->amounts[size_t(link.route)]=route.effectiveAmount();
        if(!presetDirty){presetDirty=true;updatePresetDisplay();}else recordHostEdit();
        rebindMovement();
    }
    void removeMovement(MovementView view,const Endpoint& dest,const MovementLink& link){
        auto next=document;auto& g=next.graph;
        if(link.route>=0){
            if(size_t(link.route)>=g.modulations.size())return;
            const auto& m=g.modulations[size_t(link.route)];
            if(m.source.node!=link.source||m.destination.node!=dest.node||m.destination.port!=dest.port)return;
            g.modulations.erase(g.modulations.begin()+link.route);
        }else{
            const auto port=modalCvPort(modelOf(dest.node),dest.port);
            g.connections.erase(std::remove_if(g.connections.begin(),g.connections.end(),[&](const Connection& c){
                return c.source.node==link.source&&c.destination.node==dest.node&&c.destination.port==port;}),g.connections.end());
        }
        // A private source goes with its last use; a rack LFO the player added stays.
        const bool used=std::any_of(g.modulations.begin(),g.modulations.end(),[&](const Modulation& m){return m.source.node==link.source;})
                      ||std::any_of(g.connections.begin(),g.connections.end(),[&](const Connection& c){return c.source.node==link.source;});
        if(privateMovementSource(link.source)&&!used){
            g.nodes.erase(std::remove_if(g.nodes.begin(),g.nodes.end(),[&](const NodeSpec& n){return n.id==link.source;}),g.nodes.end());
            g.modulations.erase(std::remove_if(g.modulations.begin(),g.modulations.end(),[&](const Modulation& m){return m.destination.node==link.source;}),g.modulations.end());
            g.connections.erase(std::remove_if(g.connections.begin(),g.connections.end(),[&](const Connection& c){return c.destination.node==link.source;}),g.connections.end());
        }
        if(!commit(std::move(next),selected,{},true))return;
        message(link.name()+" no longer moves "+movementLabel(dest));
        if(!movementLinks(document.graph,modelOf(dest.node),dest.node,dest.port).empty())reopenMovement(view,dest);else closeMovement();
    }
    // Copy a shared source so only this destination follows the copy (its incoming routes come too).
    void makeIndependent(MovementView view,const Endpoint& dest,const MovementLink& link){
        const auto& graph=document.graph;
        const auto osc=std::find_if(graph.nodes.begin(),graph.nodes.end(),[&](const NodeSpec& n){return n.id==link.source && n.type=="mod.lfo";});
        if(osc==graph.nodes.end())return;
        auto next=document;const auto id=newMovementId(dest);
        auto copy=*osc;copy.id=id;next.graph.nodes.push_back(copy);
        if(link.route>=0){
            if(size_t(link.route)>=next.graph.modulations.size())return;
            auto& m=next.graph.modulations[size_t(link.route)];
            if(m.source.node!=link.source || m.destination.node!=dest.node || m.destination.port!=dest.port)return;
            m.source.node=id;
        }else{
            const auto port=modalCvPort(modelOf(dest.node),dest.port);
            auto cable=std::find_if(next.graph.connections.begin(),next.graph.connections.end(),[&](const Connection& c){
                return c.source.node==link.source && c.destination.node==dest.node && c.destination.port==port;});
            if(cable==next.graph.connections.end())return;
            cable->source.node=id;
        }
        for(auto c:graph.connections)if(c.destination.node==link.source){c.destination.node=id;next.graph.connections.push_back(c);}
        for(auto m:graph.modulations)if(m.destination.node==link.source){m.destination.node=id;next.graph.modulations.push_back(m);}
        if(!commit(std::move(next),selected,{},true))return;
        message(movementLabel(dest)+" now has its own LFO");
        reopenMovement(view,dest);
    }
    void showMatrix(){
        if(!matrixWindow){matrixWindow=std::make_unique<MatrixWindow>(*this);auto* m=matrixWindow->editor;
            matrixWindow->cables->connect=[this](const Endpoint& destination,const Endpoint& source){
                auto next=document;setRackConnection(next.graph,destination,source);return commit(std::move(next),destination.node);};
            matrixWindow->cables->setOutput=[this](const Endpoint& source){auto next=document;next.graph.outputs={source};return commit(std::move(next),source.node);};
            m->addRoute=[this](const Endpoint& source,const Endpoint& destination,float amount){auto next=document;next.graph.modulations.push_back({source,destination,amount});return commit(std::move(next),selected);};
            m->setDepth=[this](int i,float amount){setRouteDepth(i,amount);};
            m->removeRoute=[this](int i){MessageManager::callAsync([safe=SafePointer<RackSynth>(this),i]{if(!safe)return;auto next=safe->document;if(i>=0&&i<int(next.graph.modulations.size())){next.graph.modulations.erase(next.graph.modulations.begin()+i);safe->commit(std::move(next),safe->selected);}});};
        }
        matrixWindow->refresh(document);matrixWindow->setVisible(true);matrixWindow->toFront(true);
    }
    void loadSpectral(const std::string& id,const File& file){
        if(std::none_of(document.graph.nodes.begin(),document.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id&&n.type=="spectral.engine";}))return;
        cancelLoading();sampleLoader.submit(document,id,file.getFullPathName().toStdString());loading=true;message("Loading Spectral preset... current sound stays ready");
    }
    void bindSpectralPanel(ModulePanel& p,const std::string& id){
        if(auto state=effectiveSpectral(document,id))p.setSpectral(state,document.graph);
        p.choosePreset=[safe=SafePointer<RackSynth>(this),id]{if(!safe)return;
            safe->chooser=std::make_unique<FileChooser>("Load imported Spectral preset (.ptch)",File::getSpecialLocation(File::userDocumentsDirectory),"*.ptch");
            safe->chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe,id](const FileChooser& c){if(safe&&c.getResult()!=File())safe->loadSpectral(id,c.getResult());});
        };
    }
    File saveArpTake(const std::string& id){
        try{
            const auto it=handles.find(id);ArpTake take;
            if(it==handles.end()||!it->second||!it->second->arp||!it->second->arp->read(take)){
                message("Play seq and hold a chord for at least one full step");return {};
            }
            auto next=document;
            auto banks=std::make_shared<PerformanceData>();
            for(auto& track:banks->tracks)for(auto& pattern:track.patterns)for(auto& step:pattern.steps)step.on=false;
            banks->tracks[0].name="Captured arp";
            auto& pattern=banks->tracks[0].patterns[0];
            pattern.last=take.length-1;pattern.division=take.division;pattern.scale=0;
            for(int i=0;i<take.length;++i){auto& step=pattern.steps[size_t(i)];const auto& note=take.steps[size_t(i)];
                step.on=note.velocity>0;step.pitch=note.pitch;step.velocity=std::max(.01f,note.velocity);step.gate=note.gate;}
            for(auto& n:next.graph.nodes)if(n.id==id)n=NodeSpec{id,"seq.performance",{},banks};
            auto& wires=next.graph.connections;
            wires.erase(std::remove_if(wires.begin(),wires.end(),[&](const auto& c){return c.destination.node==id;}),wires.end());
            for(auto& c:wires)if(c.source.node==id)c.source.port="t1_notes";
            auto& mods=next.graph.modulations;
            mods.erase(std::remove_if(mods.begin(),mods.end(),[&](const auto& m){return m.destination.node==id;}),mods.end());
            // Controls of the old arp and similarly named controls of Performance have different meanings.
            for(auto& section:next.panel.sections){auto& controls=section.controls;
                controls.erase(std::remove_if(controls.begin(),controls.end(),[&](const auto& c){return c.node==id;}),controls.end());}
            prunePanel(next);
            next.info.name=(document.info.name.empty()?std::string("Chord arp"):document.info.name)+" - take";
            next.info.description="Captured chord arpeggio. Press Play seq and edit track one in the Performance sequencer.";
            next.view="modular";
            const auto file=presetFileFor(browser.userFolder(),next.info.name).getNonexistentSibling();
            next.info.name=file.getFileNameWithoutExtension().toStdString();
            const auto json=rackJSON(next);
            if(JSON::toString(json).getNumBytesAsUTF8()>2*1024*1024)throw std::runtime_error("Captured patch exceeds the preset browser size limit");
            writePresetFile(file,json);browser.rescan();message("Saved "+file.getFileNameWithoutExtension()+" in User library");return file;
        }catch(const std::exception& e){message(e.what(),true);return {};}
    }
    double displayTempo() const {return hosted && !document.usePatchTempo?hosted->hostBpm():document.tempo;}
    void bindSequencePanel(ModulePanel& panel){
        if(panel.current=="seq.chord_arp")panel.saveArp.onClick=[this,id=panel.instance]{saveArpTake(id);};
        const auto playAction=[this]{if(!running)toggleAudio();if(running){player.cancelAudition();player.playing.store(!player.playing.load());updateTransport();}};
        if(panel.referenceSequence){auto* view=panel.referenceSequence.get();view->getTempo=[this]{return displayTempo();};view->changeTempo=[this](double value){if(!hosted || document.usePatchTempo)tempo.setValue(value,sendNotificationSync);};view->onPlay=playAction;}
        if(panel.sequence){panel.sequence->getTempo=[this]{return displayTempo();};panel.sequence->changeTempo=[this](double value){if(!hosted || document.usePatchTempo)tempo.setValue(value,sendNotificationSync);};panel.sequence->onPlay=playAction;panel.sequence->onRestart=[this]{if(!hosted)player.restart();};}
        if(panel.performance){const auto id=panel.instance;auto* view=panel.performance.get();
            for(const auto& n:document.graph.nodes)if(n.id==id)view->setData(n.performance?*n.performance:defaultPerformance());
            view->getTempo=[this]{return displayTempo();};view->changeTempo=[this](double value){if(!hosted || document.usePatchTempo)tempo.setValue(value,sendNotificationSync);};view->onPlay=playAction;view->onRestart=[this]{if(!hosted)player.restart();};
            view->dataChanged=[this,id](const PerformanceData& data){cancelLoading();validatePerformance(data);auto saved=std::make_shared<const PerformanceData>(data);
                for(auto& n:document.graph.nodes)if(n.id==id)n.performance=saved;
                if(!presetDirty){presetDirty=true;updatePresetDisplay();}else recordHostEdit();
                if(auto handle=handles[id])if(handle->performance)handle->performance->publish(data);
                if(auto* p=hardware.find(id))if(p->performance)p->performance->setData(data);
                if(editor.instance==id&&editor.performance)editor.performance->setData(data);
            };
        }
        if(panel.drum){const auto id=panel.instance;auto* view=panel.drum.get();   // request 231: Optidrummer
            for(const auto& n:document.graph.nodes)if(n.id==id){
                int kit=0;for(const auto& p:n.parameters)if(p.first=="kit")kit=int(std::lround(p.second));
                view->setData(n.drum?*n.drum:*drumFactoryArrangement(kit));
            }
            view->getTempo=[this]{return displayTempo();};view->changeTempo=[this](double value){if(!hosted || document.usePatchTempo)tempo.setValue(value,sendNotificationSync);};view->onPlay=playAction;
            view->dataChanged=[this,id](const drum::Arrangement& data){cancelLoading();drum::validate(data);auto saved=std::make_shared<const drum::Arrangement>(data);
                for(auto& n:document.graph.nodes)if(n.id==id)n.drum=saved;
                if(!presetDirty){presetDirty=true;updatePresetDisplay();}else recordHostEdit();
                publishDrumPattern(id,data);
            };
            view->strokePath=[this,id](int lane,int stroke,int strength)->String{
                auto it=document.samples.find(drumStrokeKey(id,lane,stroke,strength));
                return it==document.samples.end()?String{}:String(it->second.path);
            };
            view->assignStroke=[this,id](int lane,int stroke,int strength,String choice){
                const auto key=drumStrokeKey(id,lane,stroke,strength);
                const auto previous=handles.find(id);
                const auto handle=previous==handles.end()?std::shared_ptr<Controls>{}:previous->second;
                const auto preset=presetKey;
                const int sourceLayer=layer;
                auto safe=SafePointer<RackSynth>(this);
                auto apply=[safe,id,key,handle,preset,sourceLayer](String path){
                    if(!safe||safe->loading||safe->layer!=sourceLayer||safe->presetKey!=preset||safe->modelOf(id)!="drum.machine")return;
                    const auto at=safe->handles.find(id);
                    if((at==safe->handles.end()?nullptr:at->second)!=handle)return;
                    auto next=safe->document;
                    if(path.isEmpty())next.samples.erase(key);else next.samples[key]={path.toStdString(),{},{}};
                    safe->commit(std::move(next),id,{},true);
                };
                if(choice!="@personal"&&choice!="@bundled"){
                    MessageManager::callAsync([apply,choice]{apply(choice);});return;
                }
                const File bundled(drumSampleFolder());
                const auto personal=lastDrumFolder.isDirectory()?lastDrumFolder:File::getSpecialLocation(File::userMusicDirectory);
                chooser=std::make_unique<FileChooser>("Choose a stroke recording",choice=="@bundled"?bundled:personal,"*.wav");
                chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
                    [safe,apply,bundled](const FileChooser& c){
                        auto file=c.getResult();if(!safe||file==File())return;
                        if(file.getParentDirectory()==bundled)apply("builtin:drum/"+file.getFileName());
                        else {safe->lastDrumFolder=file.getParentDirectory();apply(file.getFullPathName());}
                    });
            };
            // A kit brings its own sounds and patterns: rebuild the node off the audio thread.
            view->kitChanged=[this,id](int kit){MessageManager::callAsync([safe=SafePointer<RackSynth>(this),id,kit]{if(safe)safe->changeDrumKit(id,kit);});};
        }
    }
    void publishDrumPattern(const std::string& id,const drum::Arrangement& data){
        const auto handle=handles.find(id);
        if(handle!=handles.end() && handle->second && handle->second->drum)handle->second->drum->publish(data);
        if(auto* card=hardware.find(id);card&&card->drum)card->drum->setData(data);
        if(editor.instance==id&&editor.drum)editor.drum->setData(data);
    }
    File lastDrumFolder;
    bool changeDrumKit(const std::string& id,int kit){
        auto next=document;
        for(auto& n:next.graph.nodes)if(n.id==id&&n.type=="drum.machine"){
            // Lane offsets belong to the old kit's lanes; what plays, fill, level and run carry over.
            n.parameters.erase(std::remove_if(n.parameters.begin(),n.parameters.end(),[](const auto& p){return p.first=="kit"||p.first.rfind("lane",0)==0;}),n.parameters.end());
            n.parameters.push_back({"kit",float(kit)});
            for(auto it=next.samples.begin();it!=next.samples.end();){
                if(sampleOwner(next.graph,it->first)==&n)it=next.samples.erase(it);else ++it;
            }
            n.drum=drumFactoryArrangement(kit);
        }
        return commit(std::move(next),id);
    }
    // Request 232: the first sequencer or Optidrummer in the patch opens its window.
    void openFirstWindow(bool drums){
        for(const auto& n:document.graph.nodes)
            if(auto* card=hardware.find(n.id)){
                if(drums&&card->drum){card->drum->openEditor();return;}
                if(!drums && hosted && n.type.rfind("seq.",0)==0 &&
                   !card->referenceSequence && !card->performance && n.type!="seq.pattern"){
                    // Memory loom, Euclidean and Stage have their editor on the module itself.
                    setView("modular",true);
                    focusMode.setToggleState(true,dontSendNotification);
                    selectNode(n.id);
                    resized();
                    return;
                }
                if(!drums&&card->isStepSequencer()){card->openSequencerWindow();return;}
            }
    }
    // ----- Request 234: layers A–D -----
    // Request 239: a layer is in use only while it holds a patch; empty layers stay empty.
    bool layerUsed(int i) const {return i==layer?!document.graph.nodes.empty():layers[size_t(i)].used;}
    bool layerEmpty() const {return document.graph.nodes.empty();}
    void showEmptyLayer(){
        closeOutputMixer();
        document=RackDocument{};document.tempo=float(tempo.getValue());
        handles.clear();routeHandles=nullptr;activeCount=0;presetKey.clear();presetDirty=false;selected.clear();
        player.gain.store(document.gain);gain.setValue(document.gain,dontSendNotification);
        refresh("");updatePresetDisplay();
        message("Layer "+String::charToString(juce_wchar('A'+layer))+" is empty: choose a preset in Browse to load it here, or add a module.");
    }
    bool otherLayersInUse() const {
        for(int i=0;i<Player::layerCount;++i)if(i!=layer&&layers[size_t(i)].used)return true;
        return false;
    }
    String layerName(int i) const {
        if(!layerUsed(i))return {};
        const auto& d=i==layer?document:layers[size_t(i)].document;
        return d.info.name.empty()?String("Untitled patch"):String(d.info.name);
    }
    // Switch the layer being edited. Every layer keeps playing; only the editor changes.
    void selectLayer(int next){
        closeOutputMixer();
        next=std::clamp(next,0,Player::layerCount-1);
        if(next==layer){updateLayerButtons();return;}
        cancelLoading();closeMovement();
        const bool patchTempo=document.usePatchTempo;
        auto& out=layers[size_t(layer)];
        out.used=!layerEmpty();out.document=document;out.handles=handles;out.routes=routeHandles;
        out.presetKey=presetKey;out.presetDirty=presetDirty;out.activeCount=activeCount;out.selected=selected;
        player.setLayerGain(layer,document.gain);
        layer=next;player.selectLayer(next);player.releaseAll();
        rollUndo.reset();if(variations)variations->setUndoEnabled(false);
        auto& in=layers[size_t(next)];
        switchingLayer=true;
        if(in.used){
            document=in.document;handles=in.handles;routeHandles=in.routes;activeCount=in.activeCount;
            presetKey=in.presetKey;presetDirty=in.presetDirty;
            document.tempo=float(tempo.getValue());
            player.gain.store(document.gain);gain.setValue(document.gain,dontSendNotification);
            refresh(in.selected.empty()&&!document.graph.nodes.empty()?document.graph.nodes.front().id:in.selected);
            if(flowButton.getToggleState())flow.rebuild(document.graph,registry,selected);
            if(matrixWindow)matrixWindow->refresh(document);
            updatePresetDisplay();
            message("Editing layer "+String::charToString(juce_wchar('A'+next))+": "+layerName(next)+". Every layer keeps playing.");
        }else showEmptyLayer();   // request 239: an empty layer stays empty until a preset is loaded
        if(hosted && multiMode)document.usePatchTempo=patchTempo;
        switchingLayer=false;
        updateLayerButtons();
    }
    // Stop a layer that is not being edited and free it.
    void clearLayer(int i){
        if(i<0||i>=Player::layerCount)return;
        player.clearLayer(i);layers[size_t(i)]=StoredLayer{};
        if(i==layer){cancelLoading();closeMovement();rollUndo.reset();switchingLayer=true;showEmptyLayer();switchingLayer=false;}
        if(!otherLayersInUse()){multiInfo={};multiKey.clear();updatePresetDisplay();}   // no longer a multi
        auto& m=player.mix(i);m.level=1;m.pan=0;m.mute=false;m.solo=false;m.keys=false;
        m.lowCut=false;m.cutoffHz=LayerInserts::defaultCutHz;m.compress=false;m.thresholdDb=LayerInserts::defaultThresholdDb;
        updateLayerButtons();
    }
    void updateLayerButtons(){
        if(hosted && !bindingHost && !switchingLayer){
            StoredLayer active{!layerEmpty(),document,handles,routeHandles,presetKey,selected,presetDirty,activeCount};
            hosted->layout(hostRevision,layer,multiMode,layers,active,multiInfo,multiKey);
        }
        for(int i=0;i<Player::layerCount;++i){
            auto& b=layerButtons[size_t(i)];
            const bool used=layerUsed(i);
            b.setToggleState(i==layer,dontSendNotification);
            b.setColour(TextButton::textColourOffId,used?paper:Colour(0xff7d878c));
            const auto letter=String::charToString(juce_wchar('A'+i));
            b.setTooltip(used?"Layer "+letter+": "+layerName(i)+(i==layer?" (editing)":". Click to edit; it keeps playing."):"Layer "+letter+": empty. Select it, then load a preset to play it here.");
        }
        if(mixerBox)if(auto* m=dynamic_cast<optiui::LayerMixer*>(mixerBox->getChildComponent(0)))m->refresh();
    }
    void closeOutputMixer(){
        if(auto* box=outputMixBox.getComponent()){
            if(auto* panel=dynamic_cast<optiui::OutputMixer*>(box->getChildComponent(0)))panel->stopListening();
            box->setVisible(false);box->dismiss();outputMixBox=nullptr;
        }
    }
    void showOutputMixer(){
        if(outputMixBox){closeOutputMixer();return;}
        auto safe=SafePointer<RackSynth>(this);
        auto popup=std::make_unique<optiui::OutputMixer>([safe]{return safe?safe->player.peak.load():0.f;});
        if(!hosted){popup->heading("MASTER OUTPUT");
        popup->channel("All layers (after master dynamics)","master",player.masterOutput.load(),1,false,
            [safe](float level,bool save){if(safe){safe->player.masterOutput=level;if(save)safe->prefs.set("masterOutput",level);}});}
        const auto binding=routeHandles;
        const auto& graph=document.graph;
        if(binding && !binding->listenPoints.empty())popup->listenAfter(binding);
        if(binding && !graph.outputs.empty())popup->heading("PATCH OUTPUTS  /  "+String::charToString(juce_wchar('A'+layer)));
        for(size_t i=0;binding && i<graph.outputs.size();++i){
            const auto& e=graph.outputs[i];
            popup->channel(e.node+" / "+e.port,"outputs",e.trim,2,graph.outputs.size()>1,
                [safe,binding,i](float level,bool save){
                    binding->outputTrims[i]=level;
                    if(save && safe && safe->routeHandles==binding){
                        safe->document.graph.outputs[i].trim=level;safe->presetDirty=true;safe->updatePresetDisplay();
                    }
                });
        }
        const auto audioPath=optiui::outputAudioNodes(graph,registry);
        for(const auto& n:graph.nodes){
            if(!isAudioMixer(n.type) || !audioPath.count(n.id))continue;
            auto it=handles.find(n.id);if(it==handles.end() || !it->second)continue;
            const auto h=it->second;
            std::array<const Connection*,2> feeds{};
            for(const auto& c:graph.connections)if(c.destination.node==n.id)
                for(int k=0;k<2;++k)if(c.destination.port==(k==0?"a":"b"))feeds[size_t(k)]=&c;
            if(!feeds[0]&&!feeds[1])continue;
            popup->heading("RACK MIXER INPUTS  /  "+String(n.id));
            for(size_t k=0;k<2;++k)if(feeds[k]){
                const auto& e=feeds[k]->source;
                String label=String(k==0?"A":"B")+"  ←  "+String(e.node)+" / "+String(e.port);
                if(k && feeds[0] && feeds[0]->source.node==e.node && feeds[0]->source.port==e.port)label+="  (same feed as A)";
                const auto key=k==0?"gain_a":"gain_b";
                const float rackGain=nodeParameter(graph,n.id,key,1.f);
                label+="  /  rack "+(rackGain<=0?String("muted"):String(Decibels::gainToDecibels(rackGain),1)+" dB");
                if(std::any_of(graph.modulations.begin(),graph.modulations.end(),[&](const Modulation& m){
                    return m.destination.node==n.id && m.destination.port==key && m.effectiveAmount()!=0;
                }))label+=" (modulated)";
                popup->channel(label,"input/"+String(n.id),n.inputTrims[k],2,feeds[0]&&feeds[1],
                    [safe,binding,h,id=n.id,k](float level,bool save){
                        h->inputTrims[k]=level;
                        if(save && safe && safe->routeHandles==binding){
                            for(auto& node:safe->document.graph.nodes)if(node.id==id)node.inputTrims[k]=level;
                            safe->presetDirty=true;safe->updatePresetDisplay();
                        }
                    });
            }
        }
        popup->finish();
        outputMixBox=&CallOutBox::launchAsynchronously(std::move(popup),outputMixButton.getScreenBounds(),nullptr);
    }
    void showMixer(){
        auto mixer=std::make_unique<optiui::LayerMixer>(player);
        mixer->layerName=[this](int i){return layerName(i);};
        mixer->selectedLayer=[this]{return layer;};
        if(hosted)mixer->changed=[this]{recordHostEdit();};
        mixer->editLayer=[this](int i){MessageManager::callAsync([safe=SafePointer<RackSynth>(this),i]{if(safe)safe->selectLayer(i);});};
        mixer->clearLayer=[this](int i){clearLayer(i);};
        mixer->refresh();
        mixerBox=&CallOutBox::launchAsynchronously(std::move(mixer),hosted?getLocalArea(&mixButton,mixButton.getLocalBounds()):mixButton.getScreenBounds(),hosted?this:nullptr);
    }
    // A set is every layer's patch, the mixer and the shared tempo.
    bool saveSet(const File& file,const PresetInfo* info=nullptr){
        try{
            juce::Array<var> list;
            for(int i=0;i<Player::layerCount;++i){
                auto* o=new DynamicObject;const bool used=layerUsed(i);
                o->setProperty("used",used);
                if(used){
                    o->setProperty("patch",rackJSON(i==layer?document:layers[size_t(i)].document));
                    o->setProperty("preset",String(i==layer?presetKey:layers[size_t(i)].presetKey));
                }
                o->setProperty("mix",layerMixJSON(player.mix(i)));list.add(var(o));
            }
            auto* root=new DynamicObject;
            root->setProperty("format","optisynth-set");root->setProperty("version",1);
            root->setProperty("tempo",tempo.getValue());root->setProperty("selected",layer);root->setProperty("layers",list);
            if(info)root->setProperty("info",multiInfoJSON(*info));
            backupPresetLibrary();keepPreviousVersion(file);   // request 236
            if(!file.replaceWithText(JSON::toString(var(root),false)))throw std::runtime_error("Could not write the set");
            mirrorIntoBackup(file);
            return true;
        }catch(const std::exception& e){message(String("Set not saved: ")+e.what(),true);return false;}
    }
    bool openSet(const File& file){
        try{
            const auto root=JSON::parse(file.loadFileAsString());
            if(hosted){
                hosted->loadMulti(root,file);
                syncHostedRack();
                return true;
            }
            if(root["format"].toString()!="optisynth-set"||int(root["version"])!=1)throw std::runtime_error("Not an Optisynth multi");
            const auto* list=root["layers"].getArray();
            if(!list||list->size()!=Player::layerCount)throw std::runtime_error("A set has four layers");
            const int chosen=std::clamp(int(root["selected"]),0,Player::layerCount-1);
            const float setTempo=std::clamp(float(double(root["tempo"])),20.f,300.f);
            // Prepare every layer first, so a bad file leaves the current set playing.
            std::array<std::optional<RackDocument>,Player::layerCount> docs;
            for(int i=0;i<Player::layerCount;++i){
                const auto& v=(*list)[i];
                if(!bool(v["used"]))continue;
                auto d=readRack(v["patch"]);d.tempo=setTempo;prepareSamples(d);docs[size_t(i)]=std::move(d);
            }
            cancelLoading();closeMovement();
            for(int i=0;i<Player::layerCount;++i){
                const auto& v=(*list)[i];
                restoreLayerMix(player.mix(i),v["mix"]);
                if(i==chosen)continue;
                if(!docs[size_t(i)]){player.clearLayer(i);layers[size_t(i)]=StoredLayer{};continue;}
                auto& d=*docs[size_t(i)];
                auto runtime=std::make_unique<Runtime>(d.graph,sampleBank(d),d.spectral);
                StoredLayer s;s.used=true;s.document=d;s.routes=runtime->routeControls();s.activeCount=int(runtime->activeModules());
                for(const auto& n:d.graph.nodes)s.handles[n.id]=runtime->controls(n.id);
                s.presetKey=v["preset"].toString().toStdString();s.presetDirty=false;
                player.setLayerGain(i,d.gain);player.publish(i,std::move(runtime));
                layers[size_t(i)]=std::move(s);
            }
            layer=chosen;player.selectLayer(chosen);layers[size_t(chosen)]=StoredLayer{};
            tempo.setValue(setTempo,dontSendNotification);player.tempo.store(setTempo);
            switchingLayer=true;
            bool ok=true;
            if(docs[size_t(chosen)])ok=commit(std::move(*docs[size_t(chosen)]),"",(*list)[chosen]["preset"].toString().toStdString());
            else{player.clearLayer(chosen);showEmptyLayer();}
            switchingLayer=false;
            multiInfo=readMultiInfo(root,file);multiKey="user:"+file.getFullPathName().toStdString();   // request 240
            setMultiMode(true);   // request 241: a multi plays with Multi on
            updateLayerButtons();updatePresetDisplay();
            return ok;
        }catch(const std::exception& e){switchingLayer=false;message(String(file.getFileName())+": "+e.what(),true);return false;}
    }
    void updateWindowShortcuts(){
        bool steps=false,drums=false;
        for(const auto& card:hardware.modules){steps|=card->isStepSequencer() || (hosted && card->current.rfind("seq.",0)==0);drums|=bool(card->drum);}
        seqWindowButton.setEnabled(steps);drumWindowButton.setEnabled(drums);
        seqWindowButton.setTooltip(steps?"Open the sequencer window (the first sequencer in this patch)":"No sequencer in this patch");
        drumWindowButton.setTooltip(drums?"Open the Optidrummer window":"No Optidrummer in this patch: add one in the Modular view, or load an Optidrummer preset");
    }
    bool moduleCanRoll(const std::string& id) const {
        const auto node=std::find_if(document.graph.nodes.begin(),document.graph.nodes.end(),[&](const auto& n){return n.id==id;});
        return node!=document.graph.nodes.end() && !node->bypassed && !PatchVariation::locked(document,id) && (document.routingDice.count(id)||PatchVariation::canRoll(document,*node));
    }
    String rollModule(const std::string& id,std::vector<std::string> displayed={}){
        const auto type=modelOf(id);
        if(type.empty()||!moduleCanRoll(id))return "This module has no unlocked controls to roll.";
        if(document.routingDice.count(id))return rollPatch(Roll::deviceRouting,id);
        if(displayed.empty() && currentView=="panel"){
            PanelLayout scratch;
            for(const auto& section:effectivePanel(document,scratch).sections)
                for(const auto& c:section.controls)if(c.node==id && !c.parameter.empty())displayed.push_back(c.parameter);
        }
        const auto result=rollPatch(Roll::module,id,rollSettings(),displayed);
        if(loading)message(result);
        return result;
    }
    void bindModuleDice(ModulePanel& card){
        auto& button=card.rollButton;
        const auto id=card.instance;
        button.editSettings=[this,id,&card]{showDiceSettings(id,&card.rollButton);};
        button.onClick=[this,id,&card]{
            std::vector<std::string> displayed;
            for(const auto& knob:card.knobs)if(knob->isVisible() && knob->slider.isEnabled())displayed.push_back(knob->param.id);
            rollModule(id,displayed);
        };
        optiui::HeaderLook::moduleLock(card.rollLockButton,PatchVariation::locked(document,id),String(id));
        optiui::HeaderLook::moduleBypass(card.bypassButton,moduleBypassed(id),String(id));
        card.bypassButton.onClick=[this,id]{toggleModuleBypass(id);};
        card.rollLockButton.onClick=[this,id]{toggleRollLock(id);};
        button.setTitle("Roll "+String(id));
        const bool enabled=moduleCanRoll(id);
        button.setEnabled(enabled);
        button.setTooltip(enabled?(document.routingDice.count(id)?"Roll routing for ":"Roll only ")+String(id)+". Right-click or Control-click for dice settings.":PatchVariation::locked(document,id)?"Module locked":"No unlocked rollable controls");
    }
    void rebuildHardware() {
        hardware.clear();
        for(const auto& node:document.graph.nodes){
            auto card=std::make_unique<ModulePanel>("all");auto* p=card.get();p->instance=node.id;p->knob=hardware.knob;p->openMovement=[this](const std::string& node,const std::string& key){showMovement(MovementView::rack,{node,key});};p->movementOffset=synthPanel.movementOffset;
            bindModuleDice(*p);
            p->rowMenu=[this,id=node.id]{MessageManager::callAsync([safe=SafePointer<RackSynth>(this),id]{if(safe)safe->showRowMenu(id);});};
            auto& values=hardware.values[node.id];for(const auto& v:node.parameters)values[node.type][v.first]=v.second;
            p->show(node.type,values,handles[node.id],[this,id=node.id](const std::string& key,float value){setParameter(id,key,value);});bindSamplePanel(*p,node.id);bindSpectralPanel(*p,node.id);
            bindSequencePanel(*p);
            p->activated=[this,id=node.id]{if(selected!=id)selectNode(id,false);};
            p->selectionChanged=[this,id=node.id,p]{
                const auto nextType=p->selected();
                MessageManager::callAsync([safe=SafePointer<RackSynth>(this),id,nextType]{if(safe)safe->replaceModule(id,nextType);});
            };
            p->portClicked=[this,id=node.id](const Port& port,bool output,juce::Component* target){socketMenu(id,port,output,target);};
            hardware.addAndMakeVisible(*p);hardware.modules.push_back(std::move(card));
        }
        hardware.wireJacks(document.graph);
    }
    bool replaceModule(const std::string& id,const std::string& nextType) {
        auto next=document;
        auto node=std::find_if(next.graph.nodes.begin(),next.graph.nodes.end(),[&](const auto& n){return n.id==id;});
        if(node==next.graph.nodes.end())return false;
        if(node->type==nextType)return true;
        const auto& old=type(node->type);
        const auto& replacement=type(nextType);
        auto missingControl=[&](const Endpoint& e,bool output){
            if(e.node!=id)return false;
            const auto& previous=output?old.outputs:old.inputs;
            const auto& ports=output?replacement.outputs:replacement.inputs;
            const auto port=std::find_if(previous.begin(),previous.end(),[&](const Port& p){return p.id==e.port;});
            if(port==previous.end() || port->type==SignalType::Audio)return false;
            return std::none_of(ports.begin(),ports.end(),[&](const Port& p){return p.id==e.port && p.type==port->type;});
        };
        auto& cables=next.graph.connections;
        auto& moves=next.graph.modulations;
        const auto before=cables.size()+moves.size();
        cables.erase(std::remove_if(cables.begin(),cables.end(),[&](const Connection& c){
            return missingControl(c.source,true)||missingControl(c.destination,false);
        }),cables.end());
        moves.erase(std::remove_if(moves.begin(),moves.end(),[&](const Modulation& m){
            return missingControl(m.source,true) || (m.destination.node==id &&
                std::find(replacement.parameters.begin(),replacement.parameters.end(),m.destination.port)==replacement.parameters.end());
        }),moves.end());
        const int removed=int(before-cables.size()-moves.size());
        const auto result=String(panel(node->type).name)+" → "+String(panel(nextType).name)
            +(removed?"; removed "+String(removed)+" incompatible control route"+(removed==1?"":"s"):String());
        node->type=nextType;
        node->parameters.clear();
        if(nextType=="mod.lfo")node->parameters.emplace_back("rate",defaultLfoHz());
        if(nextType!="seq.performance")node->performance.reset();
        if(nextType!="drum.machine")node->drum.reset();
        if(!commit(std::move(next),id))return false;
        if(loading)pendingReplacementMessage=result;
        else message(result);
        return true;
    }
    void applySocketChoice(const std::string& node,const Port& port,bool isOutput,int result,const std::vector<Endpoint>& endpoints) {
        if(result==0)return;auto next=document;
        if(isOutput && port.type==SignalType::Audio && (result==2 || result==3)){
            auto& feeds=next.graph.outputs;
            auto found=std::find_if(feeds.begin(),feeds.end(),[&](const auto& e){return e.node==node && e.port==port.id;});
            if(result==2 && found==feeds.end())feeds.emplace_back(node,port.id,0.f);
            else if(result==3 && found!=feeds.end() && feeds.size()>1)feeds.erase(found);
            else return;
            if(commit(std::move(next),node,{},true))
                message(result==2?"Output added at mute. Set its level in Output mix.":"Output removed from the mix.");
            return;
        }
        if(result==1){if(isOutput)next.graph.outputs={{node,port.id}};else setRackConnection(next.graph,{node,port.id},{});}
        else {const int i=result-10;if(i<0||i>=int(endpoints.size()))return;
            if(isOutput)setRackConnection(next.graph,endpoints[size_t(i)],{node,port.id});else setRackConnection(next.graph,{node,port.id},endpoints[size_t(i)]);}
        commit(std::move(next),node);
    }
    void socketMenu(const std::string& node,const Port& port,bool isOutput,juce::Component* target) {
        PopupMenu menu;std::vector<Endpoint> endpoints;
        menu.addSectionHeader(String(node)+" / "+String(port.id)+(isOutput?" output":" input"));
        if(!isOutput)menu.addItem(1,"Disconnect input");
        else if(port.type==SignalType::Audio){
            menu.addItem(1,"Use as instrument output");
            const auto& feeds=document.graph.outputs;
            const bool present=std::any_of(feeds.begin(),feeds.end(),[&](const auto& e){return e.node==node && e.port==port.id;});
            if(!present)menu.addItem(2,"Add to output mix (start muted)",feeds.size()<kMaximumPorts);
            else if(feeds.size()>1)menu.addItem(3,"Remove from output mix");
        }
        menu.addSeparator();
        for(const auto& n:document.graph.nodes)if(n.id!=node){const auto& ports=isOutput?type(n.type).inputs:type(n.type).outputs;
            for(const auto& p:ports)if(p.type==port.type&&p.channels==port.channels){endpoints.push_back({n.id,p.id});menu.addItem(int(endpoints.size())+9,String(n.id)+" / "+String(p.id)+"  ("+String(panel(n.type).name)+")");}}
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(target),[safe=SafePointer<RackSynth>(this),node,port,isOutput,endpoints](int result){
            if(safe)safe->applySocketChoice(node,port,isOutput,result,endpoints);
        });
    }
    // presetLoad: the preset key when this commit loads a preset (applies its view; clears the modified mark).
    bool commit(RackDocument next,const std::string& preferred,const std::string& presetLoad={},bool movementEdit=false) {
        cancelLoading();const auto target=preferred;
        try {
            validateRack(next.graph);pruneSampleReferences(next);prunePanel(next);pruneRows(next);
            if(needsSamples(next)){sampleLoader.submit(std::move(next),target);loading=true;pendingPreset=presetLoad;pendingMovement=movementEdit;message("Preparing patch... current sound stays ready");return true;}
            prepareSamples(next);auto runtime=std::make_unique<Runtime>(next.graph,sampleBank(next),next.spectral);install(std::move(next),std::move(runtime),target,presetLoad,movementEdit);return true;
        } catch(const std::exception& e){refresh(selected);message(String("Route unchanged: ")+e.what(),true);return false;}
    }
    void install(RackDocument next,std::unique_ptr<Runtime> runtime,const std::string& target,const std::string& presetLoad={},bool movementEdit=false) {
        closeOutputMixer();
        // Request 234: one tempo for all layers; a preset brings its tempo only when it plays alone.
        if(otherLayersInUse())next.tempo=float(tempo.getValue());
        rollUndo.reset();
        if(variations)variations->setUndoEnabled(false);
        if(movementEdit){
            auto continuing=handles;
            // A stroke-bank edit preserves the transport and other processors.
            // The edited head must adopt its newly prepared immutable sample bank.
            auto excludeChanges=[&](const RackDocument& from,const RackDocument& to){
                for(const auto& [slot,ref]:from.samples){
                    const auto other=to.samples.find(slot);
                    if(other!=to.samples.end()&&other->second.path==ref.path&&other->second.fingerprint==ref.fingerprint)continue;
                    if(const auto* owner=sampleOwner(from.graph,slot))continuing.erase(owner->id);
                }
            };
            excludeChanges(document,next);excludeChanges(next,document);
            runtime->prepareMovementEdit(continuing,document.graph);
        }
        std::map<std::string,std::shared_ptr<Controls>> controls;for(const auto& n:next.graph.nodes)controls[n.id]=runtime->controls(n.id);
        routeHandles=runtime->routeControls();document=std::move(next);handles=std::move(controls);activeCount=int(runtime->activeModules());
        if(hosted){
            if(!hosted->publish(hostRevision,document,handles,routeHandles,std::move(runtime),movementEdit)){
                syncHostedRack();
                return;
            }
        }else{
            player.gain.store(document.gain);
            player.publish(std::move(runtime),movementEdit);
        }
        gain.setValue(document.gain,dontSendNotification);
        if(timedPublication)*timedPublication=Time::getMillisecondCounterHiRes();
        player.tempo.store(document.tempo);tempo.setValue(document.tempo,dontSendNotification);
        if(!presetLoad.empty()){presetKey=presetLoad;presetDirty=false;}else presetDirty=true;
        refresh(target);if(!presetLoad.empty())applyViewPolicy();
        if(matrixWindow&&matrixWindow->isVisible())matrixWindow->refresh(document);   // request 215: the open matrix follows every change
        if(flowButton.getToggleState())flow.rebuild(document.graph,registry,selected);
        if(matrixWindow)matrixWindow->refresh(document);
        message(currentView=="panel"?"Ready - play the keyboard and shape the sound on the panel":"Ready - select a module to edit");updatePresetDisplay();
        updateLayerButtons();
    }
    void cancelLoading(){++rollRevision;pendingReplacementMessage.clear();if(loading){pendingRollComplete={};pendingMovementEditor.reset();pendingMovement=false;sampleLoader.cancel();loading=false;pendingPreset.clear();message("Pending patch load cancelled by edit");}}
    void collectSamples(){if(auto r=sampleLoader.take()){
        auto completedRoll=std::exchange(pendingRollComplete,{});
        loading=false;if(!r->error.empty())message(String("Patch unchanged: ")+r->error,true);
        else{
            auto reopen=std::exchange(pendingMovementEditor,{});
            install(std::move(r->document),std::move(r->runtime),r->preferred,pendingPreset,pendingMovement);
            if(pendingReplacementMessage.isNotEmpty())message(pendingReplacementMessage);
            if(completedRoll)completedRoll();
            if(reopen)reopenMovement(reopen->first,reopen->second);
        }
        pendingReplacementMessage.clear();pendingMovementEditor.reset();pendingMovement=false;pendingPreset.clear();
    }}
    Component::SafePointer<CallOutBox> drumMapBox;
    DrumStrokeMap* showDrumMap(const std::string& id){
        const auto model=modelOf(id);if(!handdrum::isHandDrum(model))return nullptr;
        if(drumMapBox){drumMapBox->setVisible(false);drumMapBox->dismiss();}
        const auto key=presetKey;
        auto safe=Component::SafePointer<RackSynth>(this);
        auto assign=[safe,id,key,model](int slot,const File& file){
            if(!safe||safe->presetKey!=key||safe->modelOf(id)!=model||safe->loading)return;
            auto next=safe->document;const auto asset=handdrum::sampleKey(id,slot);
            if(file==File())next.samples.erase(asset);
            else next.samples[asset]={file.getFullPathName().toStdString(),{},{}};
            safe->commit(std::move(next),id,{},true);
        };
        auto choose=[safe,assign](int slot){
            if(!safe)return;
            safe->chooser=std::make_unique<FileChooser>("Choose a WAV for this stroke layer",File{},"*.wav");
            safe->chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
                [assign,slot](const FileChooser& c){if(c.getResult()!=File())assign(slot,c.getResult());});
        };
        auto path=[safe,id,key,model](int slot)->String{
            if(!safe||safe->presetKey!=key||safe->modelOf(id)!=model)return {};
            const auto found=safe->document.samples.find(handdrum::sampleKey(id,slot));
            return found==safe->document.samples.end()?String{}:String(found->second.path);
        };
        auto map=std::make_unique<DrumStrokeMap>(String(panel(model).name),path,choose,assign);
        auto* content=map.get();
        drumMapBox=&CallOutBox::launchAsynchronously(std::move(map),getLocalBounds().withSizeKeepingCentre(8,8),this);
        return content;
    }
    void loadSample(const std::string& id,const File& file){
        auto next=document;
        if(std::none_of(next.graph.nodes.begin(),next.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id&&(n.type=="sample.player"||n.type=="sample.grain");}))return;
        next.samples[id]={file.getFullPathName().toStdString(),{},{}};commit(std::move(next),id);
    }
    void bindSamplePanel(ModulePanel& p,const std::string& id){
        auto it=document.samples.find(id);p.setSample(it==document.samples.end()?"":it->second.path,it==document.samples.end()?SamplePtr{}:it->second.data);
        p.sampleDropped=[safe=SafePointer<RackSynth>(this),id](const File& f){if(safe)safe->loadSample(id,f);};
        p.chooseSample=[safe=SafePointer<RackSynth>(this),id]{if(!safe)return;
            safe->chooser=std::make_unique<FileChooser>("Load WAV (32 MiB maximum)",File::getSpecialLocation(File::userMusicDirectory),"*.wav");
            safe->chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe,id](const FileChooser& c){if(safe&&c.getResult()!=File())safe->loadSample(id,c.getResult());});
        };
    }
    void openModuleBrowser(Component* anchor) {
        auto browserPanel=std::make_unique<ModuleBrowser>([safe=SafePointer<RackSynth>(this)](const std::string& type){
            if(!safe)return;
            safe->addModule(type);
            if(safe->moduleBrowser)if(auto* box=safe->moduleBrowser->findParentComponentOfClass<CallOutBox>())box->dismiss();
        });
        moduleBrowser=browserPanel.get();
        CallOutBox::launchAsynchronously(std::move(browserPanel),getLocalArea(anchor,anchor->getLocalBounds()),this);
        moduleBrowser->focus();
    }
    void addModule(const std::string& moduleType) {
        auto next=document;int count=1;std::string id;
        do{id="module"+std::to_string(count++);}while(std::any_of(next.graph.nodes.begin(),next.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id;}));
        NodeSpec added{id,moduleType,{}};
        if(moduleType=="mod.lfo")added.parameters.emplace_back("rate",defaultLfoHz());
        // Request 207: a curated synth panel shows only the modules it names, so a new module adds its own section.
        if(!next.panel.sections.empty()){RackDocument one;one.graph.nodes={added};for(auto& section:autoPanel(one).sections)next.panel.sections.push_back(std::move(section));}
        next.graph.nodes.push_back(std::move(added));
        // Request 239: the first module in an empty layer is routed to the output.
        if(next.graph.outputs.empty())
            for(const auto& p:type(moduleType).outputs)if(p.type==SignalType::Audio){next.graph.outputs={{id,p.id}};break;}
        commit(std::move(next),id);
    }
    void removeSelected() {
        if(selected.empty())return;auto next=document;const auto id=selected;
        next.graph.nodes.erase(std::remove_if(next.graph.nodes.begin(),next.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id;}),next.graph.nodes.end());
        next.graph.connections.erase(std::remove_if(next.graph.connections.begin(),next.graph.connections.end(),[&](const Connection& c){return c.source.node==id||c.destination.node==id;}),next.graph.connections.end());
        next.graph.modulations.erase(std::remove_if(next.graph.modulations.begin(),next.graph.modulations.end(),[&](const Modulation& m){return m.source.node==id||m.destination.node==id;}),next.graph.modulations.end());
        if(!commit(std::move(next),""))message("Reroute its destinations/output before removing this module.",true);
    }
    void refresh(const std::string& preferred) {
        refreshing=true;output.clear(dontSendNotification);outputPorts.clear();
        for(const auto& n:document.graph.nodes)for(const auto& p:type(n.type).outputs)if(p.type==SignalType::Audio){
            outputPorts.push_back({n.id,p.id});output.addItem(String(n.id)+" / "+String(p.id),int(outputPorts.size()));
        }
        if(document.graph.outputs.size()==1)for(size_t i=0;i<outputPorts.size();++i)if(outputPorts[i].node==document.graph.outputs[0].node&&outputPorts[i].port==document.graph.outputs[0].port)output.setSelectedId(int(i)+1,dontSendNotification);
        output.setTextWhenNothingSelected(document.graph.outputs.empty()?"No output":"Multiple outputs (saved rack)");
        String text;for(const auto& c:document.graph.connections)text+=String(c.source.node)+"."+String(c.source.port)+"  >  "+String(c.destination.node)+"."+String(c.destination.port)+"\n";
        routes.setText(text,false);rack.updateContent();refreshing=false;
        std::map<std::string,std::string> openEditors;
        std::map<std::string,std::pair<int,int>> drumSelection;
        auto remember=[&](const ModulePanel& p){
            if(!switchingLayer&&p.drum&&p.drum->isEditorOpen())drumSelection[p.instance]=p.drum->selection();
            if(!switchingLayer&&p.sequencerWindowOpen())openEditors[p.instance]=p.current;   // a layer switch closes the old layer's windows
        };
        remember(editor);
        for(const auto& card:hardware.modules)remember(*card);
        rebuildHardware();synthPanel.build(document);
        selectNode(preferred);
        for(const auto& [id,model]:openEditors)
            if(auto* card=hardware.find(id);card && card->current==model){
                if(card->drum && drumSelection.count(id)){
                    auto* view=card->drum->openEditor();view->selectPart(drumSelection[id].first);view->selectLane(drumSelection[id].second);
                }else card->openSequencerWindow();
            }
        updateWindowShortcuts();
        repaint();
    }
    void selectNode(const std::string& id,bool revealInRack=true) {
        int row=0;for(size_t i=0;i<document.graph.nodes.size();++i)if(document.graph.nodes[i].id==id)row=int(i);
        refreshing=true;rack.selectRow(row);refreshing=false;
        if(!document.graph.nodes.empty()){selected=document.graph.nodes[size_t(row)].id;showSelected();
            if(!revealInRack)return;   // Pointer selection already has the intended control in view.
            if(auto* p=hardware.find(selected)){const auto r=p->getBounds();const auto view=rackView.getViewArea();int x=view.getX(),y=view.getY();
                if(r.getX()<x||r.getWidth()>view.getWidth())x=r.getX();else if(r.getRight()>view.getRight())x=r.getRight()-view.getWidth()+8;
                if(r.getY()<y||r.getHeight()>view.getHeight())y=r.getY();else if(r.getBottom()>view.getBottom())y=r.getBottom()-view.getHeight()+8;
                rackView.setViewPosition(x,y);}}
    }
    void showSelected() {
        auto it=std::find_if(document.graph.nodes.begin(),document.graph.nodes.end(),[&](const NodeSpec& n){return n.id==selected;});
        if(it==document.graph.nodes.end())return;
        const auto node=*it;panelValues.clear();for(const auto& p:node.parameters)panelValues[node.type][p.first]=p.second;
        if(editor.sequencerWindowOpen())
            if(auto* card=hardware.find(editor.instance);card && card->current==editor.current && !card->sequencerWindowOpen())
                card->openSequencerWindow();
        editor.instance=node.id;editor.knob=hardware.knob;bindModuleDice(editor);
        editor.show(node.type,panelValues,handles[node.id],[this,id=node.id](const std::string& key,float value){setParameter(id,key,value);});bindSequencePanel(editor);
        bindSamplePanel(editor,node.id);
        bindSpectralPanel(editor,node.id);
        editor.setConnections(document.graph);editor.portClicked=[this,id=node.id](const Port& port,bool output,juce::Component* target){socketMenu(id,port,output,target);};
        refreshVcoActivity();
        hardware.highlight(selected);
        // Persistent rows avoid destroying the ComboBox inside its own onChange.
        const auto& ports=type(node.type).inputs;
        while(inputs.size()<ports.size()){auto row=std::make_unique<InputRow>();addAndMakeVisible(row->label);addAndMakeVisible(row->choice);inputs.push_back(std::move(row));}
        for(size_t i=0;i<inputs.size();++i){
            auto& row=*inputs[i];row.label.setVisible(i<ports.size());row.choice.setVisible(i<ports.size());if(i>=ports.size())continue;
            const auto p=ports[i];row.label.setText(String(p.id).toUpperCase()+"  /  "+(p.type==SignalType::Audio?"audio":p.type==SignalType::Event?"notes":"control")+(p.required?" *":""),dontSendNotification);
            row.label.setFont(font(12));row.label.setColour(Label::textColourId,p.type==SignalType::Audio?paper:Colour(0xffe7a775));
            row.choice.clear(dontSendNotification);row.ports={{"",""}};row.choice.addItem(p.type==SignalType::Event?"Keyboard (unpatched)":"Not connected",1);
            for(const auto& n:document.graph.nodes)if(n.id!=node.id)for(const auto& out:type(n.type).outputs)if(out.type==p.type&&out.channels==p.channels){row.ports.push_back({n.id,out.id});row.choice.addItem(String(n.id)+" / "+String(out.id),int(row.ports.size()));}
            int selection=1;for(const auto& c:document.graph.connections)if(c.destination.node==node.id&&c.destination.port==p.id)for(size_t j=1;j<row.ports.size();++j)if(row.ports[j].node==c.source.node&&row.ports[j].port==c.source.port)selection=int(j)+1;
            row.choice.setSelectedId(selection,dontSendNotification);
            row.choice.onChange=[this,i,id=node.id,port=p.id]{
                if(refreshing)return;const int index=inputs[i]->choice.getSelectedId()-1;if(index<0)return;
                auto next=document;setRackConnection(next.graph,{id,port},inputs[i]->ports[size_t(index)]);commit(std::move(next),id);
            };
        }
        resized();repaint();
    }
    int getNumRows() override {return int(document.graph.nodes.size());}
    void paintListBoxItem(int row,Graphics& g,int width,int height,bool isSelected) override {
        if(row<0||row>=getNumRows())return;const auto& n=document.graph.nodes[size_t(row)];
        g.setColour(isSelected?teal:Colour(0xff25343a));g.fillRoundedRectangle(0,2,float(width),float(height-4),5);
        g.setColour(optiui::familyColour(optiui::moduleFamily(n.type)));g.fillRect(2,7,4,height-14);
        g.setColour(paper);g.setFont(font(14));g.drawText(panel(n.type).name,12,8,width-24,23,Justification::centredLeft);
        g.setFont(font(11));g.setColour(paper.withAlpha(.65f));g.drawText(String(n.id)+(handles[n.id]?"  /  active":"  /  unrouted"),12,33,width-24,19,Justification::centredLeft);
    }
    void selectedRowsChanged(int row) override {if(!refreshing&&row>=0&&row<getNumRows()){selected=document.graph.nodes[size_t(row)].id;showSelected();}}
    void chooseFile(bool writing) {
        chooser=std::make_unique<FileChooser>(writing?"Export Optisynth patch":"Import Optisynth patch",File::getSpecialLocation(File::userDocumentsDirectory),"*.optisynth");
        const int flags=writing?FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting:FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles;
        chooser->launchAsync(flags,[safe=SafePointer<RackSynth>(this),writing](const FileChooser& c){
            if(!safe)return;auto f=c.getResult();if(f==File())return;
            try{if(writing){f=f.withFileExtension("optisynth");if(!f.replaceWithText(JSON::toString(rackJSON(safe->document))))throw std::runtime_error("Could not save file");safe->message("Saved "+f.getFileName()+(safe->document.samples.empty()?"":" - WAV files remain external"));}
                else safe->loadUserFile(f);}
            catch(const std::exception& e){safe->message(e.what(),true);}
        });
    }
    void toggleAudio() {
        if(hosted)return;
        if(running){stopAudio();return;}
        setAudioChannels(0,2);const auto* outputDevice=deviceManager.getCurrentAudioDevice();
        running=outputDevice && !outputDevice->getActiveOutputChannels().isZero();
        if(!running){shutdownAudio();message("No audio output available. Check Audio and MIDI devices in Settings.",true);return;}
        // Hardware MIDI opens only with audio: every available input, notes merged to channel 1.
        for(const auto& device:MidiInput::getAvailableDevices())deviceManager.setMidiInputDeviceEnabled(device.identifier,true);
        deviceManager.removeMidiInputDeviceCallback({},this);deviceManager.addMidiInputDeviceCallback({},this);
        lastCallbackAt=Time::getMillisecondCounterHiRes();updateTransport();
        message(running?"Audio on - play the keyboard":"Could not open audio output",!running);grabKeyboardFocus();
    }
    void stopAudio() {player.playing.store(false);updateTransport();deviceManager.removeMidiInputDeviceCallback({},this);sustained.clear();sustain=false;typing.release([this](int n){keys.noteOff(1,n,0);});keys.allNotesOff(1);held.clear();player.note(48,false);player.releaseAll();shutdownAudio();running=false;updateTransport();message("Audio stopped");}
    // Request 210: Silence is a panic. Sequencers stop and every note is released; the device stays open.
    void silenceNotes(){
        if(hosted){keys.allNotesOff(1);hosted->keyboardNote(-1,0);return;}
        player.playing.store(false);player.cancelAudition();sustained.clear();sustain=false;
        typing.release([this](int n){keys.noteOff(1,n,0);});keys.allNotesOff(1);held.clear();player.note(48,false);player.releaseAll();
        updateTransport();message(running?"Silenced: sequencers stopped and every note released. Audio stays on.":"Silenced: sequencers stopped and every note released.");
    }
    void updateTransport(){
        const bool active=player.playing.load();play.setButtonText(active?"Stop seq":"Play seq");
        if(editor.sequence)editor.sequence->setTransportActive(active);
        if(editor.performance)editor.performance->setActive(active);
        if(editor.referenceSequence)editor.referenceSequence->setActive(active);
        for(auto& panel:hardware.modules)if(panel->sequence)panel->sequence->setTransportActive(active);
        for(auto& panel:hardware.modules)if(panel->performance)panel->performance->setActive(active);
        for(auto& panel:hardware.modules)if(panel->referenceSequence)panel->referenceSequence->setActive(active);
        if(editor.drum)editor.drum->setActive(active);
        for(auto& panel:hardware.modules)if(panel->drum)panel->drum->setActive(active);
        const double beat=std::max(0.0,player.beat.load());
        position.setText(String(int(beat/4)+1)+"."+String(int(std::fmod(beat,4.0))+1)+"."+String(int(std::fmod(beat,1.0)*4)+1),dontSendNotification);
        // Request 211: on only while the device delivers callbacks; stalled if they stop for half a second.
        const double now=Time::getMillisecondCounterHiRes();const auto count=hosted?hosted->audioBlocks():callbacks.load(std::memory_order_relaxed);
        if(count!=lastCallbacks){lastCallbacks=count;lastCallbackAt=now;}
        const bool flowing=(hosted||running)&&count>0&&now-lastCallbackAt<500;
        if(hosted){
            hostAudioFlowing=flowing;
            tempoSource.setToggleState(document.usePatchTempo,dontSendNotification);
            tempo.setEnabled(document.usePatchTempo);
            tempo.setValue(displayTempo(),dontSendNotification);
        }
        audio.setToggleState(running,dontSendNotification);
        audio.setButtonText(hosted?"Host audio":!running?"Audio off":flowing?"Audio on":"Audio stalled");
        audio.setColour(TextButton::textColourOnId,flowing?paper:Colour(0xffffb180));
        dspMeter.set(flowing,player.load.load());
    }
    void handleNoteOn(MidiKeyboardState*,int,int note,float velocity) override {
        if(hosted){hosted->keyboardNote(note,velocity);return;}
        // Request 218: the first note played starts audio, as Play seq does (not in offline checks).
        if(!running&&!offlineChecks&&!audioStarting){audioStarting=true;toggleAudio();audioStarting=false;}held.erase(std::remove(held.begin(),held.end(),note),held.end());held.push_back(note);player.note(note,true);player.noteEvent(note,velocity,true);}
    void handleNoteOff(MidiKeyboardState*,int,int note,float) override {if(hosted){hosted->keyboardNote(note,0);return;}held.erase(std::remove(held.begin(),held.end(),note),held.end());player.note(held.empty()?note:held.back(),!held.empty());player.noteEvent(note,0,false);}
    // MIDI thread: continuous controls go straight to atomics; notes are forwarded to the
    // message thread so the on-screen keyboard, mono and voice paths stay consistent.
    void handleIncomingMidiMessage(MidiInput*,const MidiMessage& m) override {
        if(m.isPitchWheel()){player.bend.store(float(m.getPitchWheelValue()-8192)/8192.f*2.f);return;}
        if(m.isController()&&m.getControllerNumber()==1){player.wheel.store(float(m.getControllerValue())/127.f);return;}
        if(m.isNoteOnOrOff()||m.isSustainPedalOn()||m.isSustainPedalOff()||m.isAllNotesOff()||m.isAllSoundOff())
            MessageManager::callAsync([safe=SafePointer<RackSynth>(this),m]{if(safe)safe->midiNote(m);});
    }
    void midiNote(const MidiMessage& m) {
        const int n=m.getNoteNumber();
        if(m.isNoteOn()){sustained.erase(n);keys.noteOn(1,n,m.getFloatVelocity());}
        else if(m.isNoteOff()){if(sustain)sustained.insert(n);else keys.noteOff(1,n,0);}
        else if(m.isSustainPedalOn())sustain=true;
        else if(m.isSustainPedalOff()){sustain=false;for(int k:sustained)keys.noteOff(1,k,0);sustained.clear();}
        else {sustained.clear();keys.allNotesOff(1);}
    }
    double lastMeterMs=0;
    void tickMixerMeters(){
        const double now=Time::getMillisecondCounterHiRes();
        const float fall=float(std::exp(-.002303*(now-lastMeterMs))); // 20 dB/s
        lastMeterMs=now;
        for(auto& card:hardware.modules){
            if(!card->isMeteredMix())continue;
            auto it=handles.find(card->instance);if(it==handles.end()||!it->second)continue;
            auto& m=it->second->meters;
            const float l=m[0].exchange(0,std::memory_order_relaxed),r=m[1].exchange(0,std::memory_order_relaxed);
            const bool clipL=m[2].load()>0,clipR=m[3].load()>0;
            card->mixMeter.display(l,r,clipL,clipR,fall);
            if(editor.instance==card->instance)editor.mixMeter.display(l,r,clipL,clipR,fall);
        }
    }
    void timerCallback() override {
        if(hosted)syncHostedRack();
        player.collect();collectSamples();collectRoll();
        if((++movementFrame&1)==0){tickMovement();tickMixerMeters();}
        if(openReferenceWhenReady&&!loading){if(auto* card=hardware.find("sequence"))if(card->referenceSequence){card->referenceSequence->openEditor();openReferenceWhenReady=false;}}
        if(openPatternWhenReady&&!loading){if(auto* card=hardware.find("sequence"))if(card->sequence){card->sequence->openPerformanceEditor();openPatternWhenReady=false;}}
        if(openPerformanceWhenReady&&!loading){if(auto* card=hardware.find("sequence"))if(card->performance){card->performance->openEditor();openPerformanceWhenReady=false;}}
        updateTransport();
        if(hosted){
            keyboardHelp.setText("Play from the track or click the keyboard",dontSendNotification);
            MidiBuffer discard;keys.processNextMidiBuffer(discard,0,1,false);
            return;
        }
        auto* focus=juce::Component::getCurrentlyFocusedComponent();
        bool noteFocus=hasKeyboardFocus(true)||(editor.sequence&&editor.sequence->performanceHasFocus());
        for(const auto& card:hardware.modules)noteFocus|=card->sequence&&card->sequence->performanceHasFocus();
        noteFocus|=editor.performance&&editor.performance->hasEditorFocus();
        noteFocus|=editor.referenceSequence&&editor.referenceSequence->hasEditorFocus();
        for(const auto& card:hardware.modules)noteFocus|=card->referenceSequence&&card->referenceSequence->hasEditorFocus();
        for(const auto& card:hardware.modules)noteFocus|=card->performance&&card->performance->hasEditorFocus();
        for(const auto& card:hardware.modules)noteFocus|=card->drum&&card->drum->hasEditorFocus();
        const bool enabled=noteFocus && Process::isForegroundProcess() && !browser.isVisible()
            && optiui::canPlayTypingKeys(optiui::capsLockOn(), ModifierKeys::getCurrentModifiersRealtime(), focus);
        std::array<bool,18> down{};for(size_t i=0;i<down.size();++i)down[i]=KeyPress::isKeyCurrentlyDown(TypingKeyboard::keys[i]);
        typing.update(enabled,down,KeyPress::isKeyCurrentlyDown('Z'),KeyPress::isKeyCurrentlyDown('X'),[this](int n){keys.noteOn(1,n,.8f);},[this](int n){keys.noteOff(1,n,0);});
        MidiBuffer discard;keys.processNextMidiBuffer(discard,0,1,false);
        // Request 218: say why typing is silent while the preset browser is open, and that a key starts audio.
        keyboardHelp.setText(String(browser.isVisible()?"Browser open: click outside it to play from the keyboard":enabled?"CAPS LOCK ON":"Caps Lock to play")+(running?"":"  |  a key starts audio")+"  |  A W S E D F ...   Z/X octave  |  base "+MidiMessage::getMidiNoteName(typing.base,true,true,4),dontSendNotification);
        repaint(335,getHeight()-155,170,20);
    }
};
}
