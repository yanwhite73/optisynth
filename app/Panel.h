#pragma once
#include "../src/modular/carillon.h"
#include "../src/modular/design_origin.h"
#include <JuceHeader.h>
#include "../src/modular/chord_arp.h"
#include "MixerReadout.h"
#include "Theme.h"
#include "Icons.h"
#include "../src/modular/player.h"
#include "../src/modular/granular_tape.h"
#include "../src/modular/grain_sampler.h"
#include "../src/modular/physical_resonator.h"
#include "../src/modular/texture_clouds.h"
#include "../src/modular/macro_oscillator.h"
#include "../src/modular/modal_synth.h"
#include "../plugin/Source/TypingKeyboard.h"
#include <ApplicationServices/ApplicationServices.h>
#include <map>
#include <set>
#include "SequencerEditor.h"
#include "PerformanceEditor.h"
#include "OptidrummerEditor.h"
#include "ReferenceSequencerEditor.h"
#include "MemoryStrip.h"

using namespace juce;
using namespace optisynth;
namespace {
const Colour ink(0xff202224), paper(0xffe8e5d8), teal(0xff86b9c7), orange(0xffd7a96b);
Font font(float size) { return Font(FontOptions(size)); }
using Values=std::map<std::string,std::map<std::string,float>>;
Colour panelColour(const std::string& id) {
    if(id=="seq.memory")return Colour(0xffb9cdbd);
    if(isSequencer(id))return Colour(0xffc9bf91);
    if(id=="sample.player")return Colour(0xffd7ca96);
    if(id=="sample.grain")return Colour(0xffc6b4dc);
    if(id=="spectral.engine")return Colour(0xff8ebecb);
    if(id=="analog.dual_lpg")return Colour(0xff30383b);
    if(id=="fx.prism_tank")return Colour(0xffabb8d7);
    if(id=="fx.granular_tape")return Colour(0xffdcdbd5);
    if(id=="resonator.physical")return Colour(0xffd3d7dc);   // Halo: brushed light grey
    if(id=="fx.granular_texture")return Colour(0xffcfd2cc);   // Cumulus: warm light grey
    if(id=="osc.macro")return Colour(0xffdfe0dc);   // Weft: pale satin grey
    if(id=="resonator.modal_synth")return Colour(0xffe3e0d8);   // Aether: off-white
    if(id=="resonator.carillon")return Colour(0xff2c2f33);       // Carillon: dark slate, so the ring lights read
    if(id=="osc.murmur")return Colour(0xffd8d3e2);               // Murmur: pale lilac (requests 253-254)
    if(id=="mod.segments")return Colour(0xffdfdfcd);
    if(id=="mod.poly_slope")return Colour(0xffadc9c4);
    if(id=="mod.random_sampler")return Colour(0xffe3dccd);       // Agate: pale stone (request 268)
    if(id=="osc.skein")return Colour(0xffd6d2c8);                // Skein: brushed aluminium (request 299)
    if(id=="fx.meta_modulator")return Colour(0xffcfd6dc);                 // Twill: pale blue-grey (request 268)
    if(id=="fx.twin_loops")return Colour(0xffbfccca);
    if(id=="fx.dual_loop")return Colour(0xffb5c1be);
    if(id=="mod.lfo"||id=="mod.polarizer")return Colour(0xffd7b282);
    if(id=="modal.voice")return Colour(0xffdac9bd);
    if(id=="modal.resonator")return Colour(0xffbecdc2);
    if(id=="drum.analog")return Colour(0xffd7b282);
    if(id=="drum.machine")return Colour(0xff4b3a30);   // Optidrummer: dark clay
    if(id.rfind("osc.",0)==0||id=="analog.vco")return Colour(0xff8ebecb);
    if(id=="voice.mix")return Colour(0xffc9a96a);
    if(id.rfind("fx.",0)==0)return Colour(0xff6f8f8b);
    if(id=="mod.wheel"||id=="analog.polymod")return Colour(0xffd7b282);
    if(panel(id).family=="filter"&&id!="filter.bypass")return Colour(0xffa2c67f);
    return Colour(0xff36383a);
}
Colour panelInk(const std::string& id) {return panelColour(id).getBrightness()>.6f?ink:paper;}
int panelWidth(const std::string& id) {
    if(id=="seq.performance"||id=="seq.orbit")return 800;
    if(id=="drum.machine")return 540;
    if(id=="resonator.carillon")return 520;
    if(id=="osc.murmur")return 520;
    if(id=="seq.probability")return 650;
    if(isSequencer(id))return 560;
    if(id=="spectral.engine")return 580;
    if(id=="sample.player")return 340;
    if(id=="sample.grain")return 470;
    if(id=="spectral.ahdsfr")return 330;
    if(id.rfind("spectral.",0)==0&&panel(id).family=="filter")return 290;
    if(id=="analog.vco"||id=="analog.filter")return 290;
    if(id=="analog.env")return 230;
    if(id=="analog.vca"||id=="mod.wheel"||id=="analog.polymod")return 170;
    if(id=="voice.mix")return 280;
    if(id=="utility.vca"||id=="filter.bypass")return 155;
    if(id=="utility.mix"||id=="osc.sine")return 200;
    return id=="modal.resonator"?270:250;
}
// Request 72: layout uses JUCE Grid and FlexBox. Text sizes are fixed so they stay
// readable at every density; density changes knob size and spacing only.
namespace text { constexpr float label=11.f,value=12.5f,jack=10.f,header=10.5f,footer=10.f; }
struct KnobLook : LookAndFeel_V4 {
    Colour markings=ink;
    // Value text: fixed size, no inner padding (the layout reserves its full width), never squashed.
    Label* createSliderTextBox(Slider& slider) override {auto* l=LookAndFeel_V4::createSliderTextBox(slider);l->setFont(font(text::value));l->setBorderSize({0,0,0,0});l->setMinimumHorizontalScale(1.f);return l;}
    void drawLinearSlider(Graphics& g,int x,int y,int width,int height,float pos,float,float,Slider::SliderStyle style,Slider& slider) override {
        if(style==Slider::LinearVertical && slider.getProperties().contains("segmentFader")){
            const float cx=x+width*.5f;
            g.setColour(markings.withAlpha(.28f));
            for(int i=0;i<=8;++i){
                const float yy=y+height*i/8.f;
                g.drawHorizontalLine(roundToInt(yy),cx-(i%4==0?12:8),cx-5);
            }
            g.setColour(ink);g.fillRoundedRectangle(cx-2,float(y),4,float(height),2);
            auto thumb=Rectangle<float>(cx-11,pos-4,22,8);
            g.fillRoundedRectangle(thumb,2);g.setColour(paper);g.drawLine(cx-8,pos,cx+8,pos,1.5f);
            return;
        }
        const bool vertical=style==Slider::LinearVertical;const float centre=vertical?x+width*.5f:y+height*.5f;
        g.setColour(Colour(0xff151718));
        if(vertical)g.fillRoundedRectangle(centre-3,float(y),6,float(height),2);
        else g.fillRoundedRectangle(float(x),centre-2,float(width),4,2);
        if(vertical){g.setColour(markings.withAlpha(.55f));for(int i=0;i<=10;++i){const float yy=y+height*i/10.f;g.drawLine(centre-19,yy,centre-8,yy,.7f);g.drawLine(centre+8,yy,centre+19,yy,.7f);}}
        auto handle=vertical?Rectangle<float>(centre-22,pos-7,44,14):Rectangle<float>(pos-7,centre-6,14,12);
        g.setColour(Colours::black.withAlpha(.3f));g.fillRoundedRectangle(handle.translated(1,2),2);
        g.setColour(Colour(0xff181a1c));g.fillRoundedRectangle(handle,2);g.setColour(Colour(0xff737572));g.drawRoundedRectangle(handle,2,1);
        g.setColour(paper);if(vertical)g.drawLine(centre-18,pos,centre+18,pos,2);else g.drawLine(pos,centre-4,pos,centre+4,2);
    }
    void drawRotarySlider(Graphics& g,int x,int y,int width,int height,float position,float start,float end,Slider&) override {
        auto r=Rectangle<float>(float(x),float(y),float(width),float(height)).reduced(2);
        const float diameter=std::min(r.getWidth(),r.getHeight());r=r.withSizeKeepingCentre(diameter,diameter);
        const auto c=r.getCentre();const float radius=diameter*.5f;
        for(int i=0;i<=10;++i){const float a=start+(end-start)*i/10.f;g.setColour(markings.withAlpha(.7f));
            g.drawLine(c.x+std::sin(a)*(radius-3),c.y-std::cos(a)*(radius-3),c.x+std::sin(a)*radius,c.y-std::cos(a)*radius,i==5?1.6f:.8f);}
        auto face=r.reduced(std::max(4.f,diameter*.1f));
        g.setColour(Colours::black.withAlpha(.25f));g.fillEllipse(face.translated(1.5f,2.5f));
        g.setColour(Colour(0xff141618));g.fillEllipse(face);g.setColour(Colour(0xff4b4c4d));g.drawEllipse(face.reduced(.8f),1.3f);
        auto cap=face.reduced(face.getWidth()*.22f);g.setColour(Colour(0xffc5c5bd));g.fillEllipse(cap);
        g.setColour(Colour(0xffecebe3));g.drawEllipse(cap.reduced(.8f),1);
        const float a=start+position*(end-start),outer=face.getWidth()*.46f;
        g.setColour(paper);g.drawLine(c.x+std::sin(a)*outer*.68f,c.y-std::cos(a)*outer*.68f,c.x+std::sin(a)*outer,c.y-std::cos(a)*outer,2.3f);
    }
};
// Request 120: movement on a parameter (docs/ui/PARAMETER_MOVEMENT.md, Placement A).
// A source keeps one colour wherever it moves a control, so shared motion is visible.
inline Colour movementColour(int number){
    static const uint32 colours[]={0xff5fd0b5,0xfff2a65a,0xffb28cf2,0xfff27d9b,0xffa3d65c,0xff6cb4f5,0xffe9d25e,0xffef8a5b};
    if(number<=8)return Colour(colours[std::max(0,number-1)]);
    return Colour::fromHSV(float(std::fmod((number-9)*0.61803398875+.58,1.0)),.74f,.94f,1.f);
}
// Movement created from a parameter owns its LFO; the id prefix marks that ownership in saved patches.
inline bool privateMovementSource(const std::string& id){return id.rfind("move_",0)==0;}
struct MovementSample {float offset, phase, rate;};
struct MovementLink {
    std::string source;          // node id of the moving source
    int number=0;                // LFO n, counted in patch order
    int route=-1;                // matrix route index; -1 when a CV cable carries it
    float amount=0;              // the route's signed amount (a fraction of the normalised range)
    float sourceDepth=1;         // the LFO's own Depth
    bool lfo=false,bypassed=false;
    std::vector<Endpoint> destinations;   // every parameter or input this source moves
    Colour colour() const {return lfo?movementColour(number):Colour(0xffc2c3bd);}
    String name() const {return lfo?"LFO "+String(number):String(source);}
};
// The matrix acts on the base value; modal cable CV is added after that clamp.
inline std::pair<float,float> movementRange(const Parameter& p,float base,const std::vector<MovementLink>& links){
    float matrix=0,cable=0;
    for(const auto& link:links)if(!link.bypassed){
        const float extent=std::abs(link.amount*link.sourceDepth);
        if(link.route<0)cable+=extent;else matrix+=extent;
    }
    return {std::clamp(movementValue(p,base,-matrix)-cable,p.minimum,p.maximum),
            std::clamp(movementValue(p,base,matrix)+cable,p.minimum,p.maximum)};
}
// Modal modules also take movement through their CV inputs (the 0.0.22 cables).
inline std::string modalCvPort(const std::string& model,const std::string& param){
    if(model!="modal.voice"&&model!="modal.resonator")return {};
    return param=="structure"?"mat":param=="brightness"?"bright":param=="decay"?"decay":"";
}
inline float nodeParameter(const GraphSpec& graph,const std::string& node,const std::string& key,float fallback){
    for(const auto& n:graph.nodes)if(n.id==node)for(const auto& [k,v]:n.parameters)if(k==key)return v;
    return fallback;
}
inline std::vector<MovementLink> movementLinks(const GraphSpec& graph,const std::string& model,const std::string& node,const std::string& param){
    std::vector<MovementLink> links;
    auto describe=[&](const std::string& source,int route,float amount){
        MovementLink link;link.source=source;link.route=route;link.amount=amount;int ordinal=0;
        if(route>=0)link.bypassed=graph.modulations[size_t(route)].bypassed;
        for(const auto& n:graph.nodes){
            if(n.type=="mod.lfo")++ordinal;
            if(n.id==source){link.lfo=n.type=="mod.lfo";link.number=ordinal;break;}
        }
        if(link.lfo)link.sourceDepth=nodeParameter(graph,source,"depth",1);
        for(const auto& m:graph.modulations)if(m.source.node==source)link.destinations.push_back(m.destination);
        for(const auto& c:graph.connections)if(c.source.node==source)link.destinations.push_back(c.destination);
        links.push_back(std::move(link));
    };
    for(size_t i=0;i<graph.modulations.size();++i){
        const auto& m=graph.modulations[i];
        if(m.destination.node==node&&m.destination.port==param)describe(m.source.node,int(i),m.amount);
    }
    if(const auto port=modalCvPort(model,param);!port.empty())
        for(const auto& c:graph.connections)if(c.destination.node==node&&c.destination.port==port)describe(c.source.node,-1,1);
    return links;
}
// Continuous parameters can move. Stepped choices, switches and structural settings cannot.
inline bool movableParameter(const std::string& model,const Parameter& p){
    return p.choices.empty() && p.step<1 && model!="spectral.engine" && !isSequencer(model)
        && model!="seq.performance" && p.maximum>p.minimum;
}
// An empty wave adds movement. An assigned control has a static source number beside its arc.
struct MovementButton final : Button {
    Colour legend=paper,fill=teal;bool assigned=false;int sources=0,number=0;
    MovementButton():Button("Movement"){setWantsKeyboardFocus(true);}
    String caption() const {return (number>0?String(number):String("CV"))+(sources>1?"+":"");}
    void paintButton(Graphics& g,bool over,bool down) override {
        auto r=getLocalBounds().toFloat().reduced(1,1);
        if(assigned){
            g.setColour(fill.withMultipliedBrightness(down?.85f:1.f));g.fillRoundedRectangle(r,4);
            g.setColour(fill.getPerceivedBrightness()>.55f?ink:paper);g.setFont(font(text::label).boldened());
            g.drawText(caption(),r.toNearestInt(),Justification::centred);
        }else{
            g.setColour(legend.withAlpha(over||down?.95f:.55f));g.drawRoundedRectangle(r,r.getHeight()*.5f,1);
            Path wave;wave.startNewSubPath(r.getX()+3,r.getCentreY());
            for(int i=1;i<=20;++i){const float t=i/20.f;
                wave.lineTo(r.getX()+3+t*(r.getWidth()-6),r.getCentreY()-std::sin(t*MathConstants<float>::twoPi)*r.getHeight()*.22f);}
            g.strokePath(wave,PathStrokeType(1.3f));
        }
        if(hasKeyboardFocus(false)){g.setColour(orange);g.drawRoundedRectangle(r,4,1);}
    }
};
// One parameter: label, knob (or trim slider / switch) and value, stacked tightly.
struct Control : juce::Component {
    static constexpr int labelHeight=15,valueHeight=18;
    Label label;Slider slider;ToggleButton toggle;bool isSwitch=false;
    std::unique_ptr<ComboBox> segmentChoice;
    void makeSegmentChoice(){
        segmentChoice=std::make_unique<ComboBox>();
        for(const auto& name:param.choices)segmentChoice->addItem(name,segmentChoice->getNumItems()+1);
        segmentChoice->setTitle(param.label);segmentChoice->setScrollWheelEnabled(false);
        segmentChoice->setSelectedId(1+roundToInt(slider.getValue()),dontSendNotification);
        segmentChoice->onChange=[this]{slider.setValue(segmentChoice->getSelectedId()-1,sendNotificationSync);};
        slider.setVisible(false);label.setVisible(false);addAndMakeVisible(*segmentChoice);
    }
    Parameter param;
    Control(const Parameter& p,float value,std::function<void(float)> changed,KnobLook& look,Colour text,bool fader=false,bool compactTrim=false):param(p) {
        label.setText(String(p.label).toUpperCase(),dontSendNotification);label.setFont(font(text::label));label.setColour(Label::textColourId,text);label.setJustificationType(Justification::centred);
        label.setBorderSize({0,0,0,0});label.setMinimumHorizontalScale(.85f);
        const bool trim=compactTrim||p.id.find("_curve")!=std::string::npos||p.id=="fade"||p.id=="mod_rate_hz"||p.id=="mod_depth"||p.id=="start"||p.id=="end";
        slider.setScrollWheelEnabled(false);
        slider.setSliderStyle(fader?Slider::LinearVertical:trim?Slider::LinearHorizontal:Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(Slider::TextBoxBelow,false,80,valueHeight);
        slider.setColour(Slider::textBoxTextColourId,text);slider.setColour(Slider::textBoxBackgroundColourId,Colours::transparentBlack);
        slider.setColour(Slider::textBoxOutlineColourId,Colours::transparentBlack);slider.setColour(Slider::trackColourId,teal);
        slider.setColour(Slider::thumbColourId,paper);slider.setColour(Slider::backgroundColourId,Colour(0xff151718));
        slider.setRange(p.minimum,p.maximum,p.step);
        if(p.logarithmic)slider.setSkewFactorFromMidPoint(p.minimum>0?std::sqrt(p.minimum*p.maximum):.3);
        slider.setTextValueSuffix(p.unit.empty()?"":" "+String(p.unit));slider.setNumDecimalPlacesToDisplay(p.step>=1?0:p.unit=="Hz"?1:p.unit=="st"?2:3);
        if(p.id=="root_note")slider.setTextValueSuffix(" MIDI");
        if(p.unit=="Hz")slider.textFromValueFunction=[](double v){return String(v,v<1?3:v<10?2:1);};   // slow LFOs read 0.030 Hz (suffix added by Slider)
        if(!p.choices.empty()){
            slider.setTextValueSuffix("");
            slider.textFromValueFunction=[choices=p.choices](double v){return String(choices[size_t(std::clamp(int(std::lround(v)),0,int(choices.size())-1))]);};
            slider.valueFromTextFunction=[choices=p.choices](const String& t){for(size_t i=0;i<choices.size();++i)if(t.equalsIgnoreCase(String(choices[i])))return double(i);return t.getDoubleValue();};
        }
        if(p.id=="wave"){
            slider.textFromValueFunction=[](double v){const char* names[]={"Sine","Triangle","Ramp","Pulse"};return String(names[std::clamp(int(std::round(v)),0,3)]);};
            slider.valueFromTextFunction=[](const String& t){return t.equalsIgnoreCase("Triangle")?1.:t.equalsIgnoreCase("Ramp")?2.:t.equalsIgnoreCase("Pulse")?3.:0.;};
        }
        slider.setLookAndFeel(&look);
        slider.setValue(value,dontSendNotification);slider.updateText();slider.setDoubleClickReturnValue(true,p.initial);
        slider.setTooltip(p.label+" / double-click to reset");
        slider.onValueChange=[this,changed]{toggle.setToggleState(slider.getValue()>=.5,dontSendNotification);changed(float(slider.getValue()));};addAndMakeVisible(label);addAndMakeVisible(slider);
        const bool loopSwitch=(p.id.size()==5 && p.id.compare(0,4,"loop")==0 && p.id.back()>='1' && p.id.back()<='6')||p.id=="gentle_feedback"||p.id=="freeze"||(p.id=="seed" && p.minimum==0 && p.maximum==1)||p.id=="seed_latch"||p.id=="r_gate"||p.id=="string_synth"||p.id=="ominous"||p.id=="a_hold"||p.id=="b_hold"||p.id=="a_reverse"||p.id=="b_reverse";
        if(loopSwitch||p.id=="loop"||p.id=="retrigger"){
            isSwitch=true;label.setVisible(false);slider.setVisible(false);addAndMakeVisible(toggle);toggle.setButtonText(loopSwitch?String(p.label):p.id=="loop"?"Loop while held":"Reset on note");
            toggle.setColour(ToggleButton::textColourId,text);toggle.setColour(ToggleButton::tickColourId,text);toggle.setColour(ToggleButton::tickDisabledColourId,text.withAlpha(.5f));
            toggle.setToggleState(value>=.5f,dontSendNotification);toggle.onClick=[this]{slider.setValue(toggle.getToggleState()?1:0,sendNotificationSync);};
            // Request 208: say what the switch does instead of the source firmware's name for it.
            if(p.id=="ominous")toggle.setTooltip("FM drone voice: swaps the exciter and resonator for two feedback FM oscillators through resonant filters. "
                "Blow, Flow and Blow timbre set oscillator 1's level, ratio and FM depth; Strike, Mallet and Strike timbre do the same for oscillator 2. "
                "Bow detunes oscillator 2 and Bow timbre sets the feedback. Brightness is the cutoff, Geometry the resonance and filter shape, "
                "Damping the filter envelope, Position the stereo rotation, Space the reverb.");
        }
    }
    // Movement: the button, the sources reaching this parameter, and their extent arcs.
    MovementButton movement;bool movementAvailable=false;int badgeWidth=0;
    std::vector<MovementLink> links;
    std::function<void(Control&)> movementClicked;
    std::function<std::optional<MovementSample>(const MovementLink&)> liveOffset;   // a route's current normalised contribution
    std::optional<float> live;float cableOffset=0;
    void bindMovement(const std::string& model,const std::string& node,const GraphSpec& graph){
        const bool fader=model=="mod.segments" && slider.getSliderStyle()==Slider::LinearVertical;
        const bool available=!isSwitch && (fader || slider.getSliderStyle()==Slider::RotaryHorizontalVerticalDrag) && movableParameter(model,param);
        links=available?movementLinks(graph,model,node,param.id):std::vector<MovementLink>{};
        const String name=String(param.label);
        movement.legend=label.findColour(Label::textColourId);movement.assigned=!links.empty();movement.sources=int(links.size());
        movement.number=links.empty()||!links.front().lfo?0:links.front().number;
        if(!links.empty())movement.fill=links.front().colour();
        String tip;
        if(links.empty())tip="Add movement to "+name+": a free-running LFO, edited here";
        else{
            tip=name+" movement";
            for(const auto& link:links){
                tip+="\n"+link.name()+(link.route<0?String(" (CV cable)"):" "+String(link.amount>=0?"+":"")+String(link.amount,2));
                if(link.bypassed)tip+=" (bypassed)";
                if(link.destinations.size()>1)tip+=" / shared by "+String(int(link.destinations.size()))+" controls";
            }
            tip+="\nClick to edit";
        }
        movement.setTooltip(tip);movement.setTitle(links.empty()?"Add movement to "+name:"Edit "+name+" movement");
        movement.onClick=[this]{if(movementClicked)movementClicked(*this);};
        if(available!=movementAvailable){
            movementAvailable=available;badgeWidth=available?24:0;
            if(available)addAndMakeVisible(movement);else movement.setVisible(false);
        }
        resized();
        if(links.empty())live.reset();
        movement.repaint();repaint();
    }
    void tickMovement(){
        std::optional<float> next;
        if(!links.empty()&&liveOffset){
            float sum=0,cable=0;bool any=false;
            for(const auto& link:links)if(auto v=liveOffset(link)){
                if(link.route<0)cable+=v->offset;else sum+=v->offset;
                any=true;
            }
            if(any)next=sum;
            if(cableOffset!=cable){cableOffset=cable;repaint();}
        }
        if(next!=live){live=next;repaint();}
    }
    // The value the engine reaches for a normalised offset (Runtime::computeParameters).
    float modulatedValue(float base,float offset) const {
        return movementValue(param,base,offset);
    }
    float knobProportion(float v) const {return float(const_cast<Slider&>(slider).valueToProportionOfLength(v));}
    struct KnobGeometry{juce::Point<float> centre;float radius,start,end;};
    std::optional<KnobGeometry> knobGeometry() const {
        if(!slider.isVisible()||slider.getSliderStyle()!=Slider::RotaryHorizontalVerticalDrag)return {};
        auto& s=const_cast<Slider&>(slider);
        auto r=s.getLookAndFeel().getSliderLayout(s).sliderBounds.toFloat().translated(float(s.getX()),float(s.getY())).reduced(2);
        const float d=std::min(r.getWidth(),r.getHeight());r=r.withSizeKeepingCentre(d,d);
        const auto rotary=s.getRotaryParameters();
        return KnobGeometry{r.getCentre(),d*.5f,rotary.startAngleRadians,rotary.endAngleRadians};
    }
    void paintMovement(Graphics& g){
        if(links.empty())return;
        if(slider.getSliderStyle()==Slider::LinearVertical){
            auto bounds=slider.getLookAndFeel().getSliderLayout(slider).sliderBounds.translated(slider.getX(),slider.getY());
            const float x=float(bounds.getCentreX()+8), base=float(slider.getValue());
            auto y=[&](float v){return float(slider.getY())+slider.getPositionOfValue(v);};
            const auto range=movementRange(param,base,links);
            g.setColour(links.size()==1?links.front().colour():Colours::white);
            g.drawLine(x,y(range.first),x,y(range.second),2.f);
            if(live){g.setColour(ink);g.fillEllipse(x-3,y(modulatedValue(base,*live))-3,6,6);g.setColour(Colours::white);g.fillEllipse(x-2,y(modulatedValue(base,*live))-2,4,4);}
            return;
        }
        const auto k=knobGeometry();if(!k)return;
        const float base=float(slider.getValue());int ring=0;
        auto angle=[&](float proportion){return k->start+std::clamp(proportion,0.f,1.f)*(k->end-k->start);};
        auto arcFor=[&](float low,float high,Colour colour){
            const float lo=knobProportion(low),hi=knobProportion(high);
            if(hi<=lo)return;
            const float radius=k->radius-1.5f-ring*3.2f;
            Path arc;arc.addCentredArc(k->centre.x,k->centre.y,radius,radius,0,angle(lo),angle(hi),true);
            g.setColour(Colours::black.withAlpha(.35f));g.strokePath(arc,PathStrokeType(4.f,PathStrokeType::curved,PathStrokeType::rounded));
            g.setColour(colour);g.strokePath(arc,PathStrokeType(2.6f,PathStrokeType::curved,PathStrokeType::rounded));
            ++ring;
        };
        if(links.size()>1){
            const auto range=movementRange(param,base,links);
            arcFor(range.first,range.second,Colours::white);
        }
        for(const auto& link:links){
            if(link.bypassed||ring>=4)continue;
            const float extent=std::abs(link.amount*link.sourceDepth);
            arcFor(modulatedValue(base,-extent),modulatedValue(base,extent),link.colour());
        }
        if(live){
            const float a=angle(knobProportion(std::clamp(modulatedValue(base,*live)+cableOffset,param.minimum,param.maximum))),radius=k->radius-1.5f;
            const juce::Point<float> p{k->centre.x+std::sin(a)*radius,k->centre.y-std::cos(a)*radius};
            g.setColour(ink);g.fillEllipse(p.x-3.4f,p.y-3.4f,6.8f,6.8f);
            g.setColour(Colours::white);g.fillEllipse(p.x-2.3f,p.y-2.3f,4.6f,4.6f);
        }
    }
    enum class Activity { unspecified, ready, waiting };
    Activity activity=Activity::unspecified;
    static void drawActivityLamp(Graphics& g,Rectangle<float> bounds,bool ready,Colour legend){
        if(ready){
            g.setColour(Colour(0xff244a3e));g.fillEllipse(bounds);
            g.setColour(Colour(0xffb9f29a));g.fillEllipse(bounds.reduced(1.4f));
        }else{
            g.setColour(legend.withAlpha(.85f));g.drawEllipse(bounds.reduced(.8f),1.4f);
        }
    }
    void showActivity(const String& reason){
        activity=reason.isEmpty()?Activity::ready:Activity::waiting;
        slider.setAlpha(activity==Activity::ready?1.f:.55f);
        const auto tip=label.getText()+" — "+(reason.isEmpty()?String("Ready"):reason);
        label.setTooltip(tip);slider.setTooltip(tip+" / double-click to reset");
        repaint();
    }
    void paintOverChildren(Graphics& g) override {
        paintMovement(g);
        if(activity!=Activity::unspecified)
            drawActivityLamp(g,{3.f,float(labelHeight+2),8.f,8.f},activity==Activity::ready,label.findColour(Label::textColourId));
    }
    String patchedFmLabel;
    void showFilterFmSource(const GraphSpec& graph,const std::string& node){
        const auto link=std::find_if(graph.connections.begin(),graph.connections.end(),[&](const auto& c){
            return c.destination.node==node && c.destination.port=="fm";
        });
        const bool patched=link!=graph.connections.end();
        const String tip=patched?"Filter FM source: "+String(link->source.node)+"."+String(link->source.port)
                                :"Patch an audio output to the OB filter FM input in Modular.";
        if(patchedFmLabel.isEmpty())patchedFmLabel=label.getText();
        label.setText(patched?patchedFmLabel:"FM / NO INPUT",dontSendNotification);
        label.setTooltip(tip);slider.setTooltip(tip);slider.setEnabled(patched);setAlpha(patched?1.f:.6f);
    }
    void setValue(float v){slider.setValue(v,dontSendNotification);if(segmentChoice)segmentChoice->setSelectedId(1+roundToInt(v),dontSendNotification);toggle.setToggleState(v>=.5f,dontSendNotification);}
    ~Control() override {slider.setLookAndFeel(nullptr);}
    // Widest text this control must show: its label and its current value.
    // Covers the range ends, every stepped value (choices) and the current value, so text never clips.
    // Rack and synth panels use two fixed text styles at every knob density.
    // Key by the displayed text so renamed controls and changing units are measured immediately.
    struct TextWidths {
        Font style;
        std::map<String,float> measured;
        explicit TextWidths(float size):style(font(size)){}
        float width(const String& text){
            if(auto it=measured.find(text);it!=measured.end())return it->second;
            if(measured.size()>=2048)measured.clear();
            const float w=GlyphArrangement::getStringWidth(style,text);
            measured.emplace(text,w);
            return w;
        }
    };
    int textWidth() const {
        static thread_local TextWidths labels(text::label),values(text::value);
        if(isSwitch)return int(std::ceil(labels.width(toggle.getButtonText())))+28;
        float w=labels.width(label.getText())+float(badgeWidth);
        auto& s=const_cast<Slider&>(slider);   // getTextFromValue is not const in JUCE; it does not modify the slider
        auto measure=[&](double v){w=std::max(w,values.width(s.getTextFromValue(v)));};
        const auto range=slider.getRange();measure(range.getStart());measure(range.getEnd());measure(slider.getValue());
        if(slider.getInterval()>=1&&range.getLength()<=16)for(double v=range.getStart();v<=range.getEnd();v+=slider.getInterval())measure(v);
        return int(std::ceil(w))+4;   // a little air either side so text never touches the next column
    }
    void resized() override {
        if(segmentChoice){segmentChoice->setBounds(getLocalBounds().withTrimmedLeft(19));return;}
        if(isSwitch){
            toggle.setBounds(getLocalBounds());
            return;
        }
        if(slider.getTextBoxWidth()!=getWidth())slider.setTextBoxStyle(Slider::TextBoxBelow,false,getWidth(),valueHeight);
        const int addWidth=movement.assigned?0:badgeWidth;
        label.setBounds(0,0,getWidth()-addWidth,labelHeight);
        slider.setBounds(0,labelHeight-1,getWidth(),getHeight()-labelHeight+1);
        if(!movementAvailable)return;
        if(!movement.assigned){movement.setBounds(getWidth()-addWidth,0,addWidth,labelHeight);return;}
        if(slider.getSliderStyle()==Slider::LinearVertical){movement.setBounds(getWidth()-badgeWidth,0,badgeWidth,labelHeight);return;}
        if(const auto k=knobGeometry()){
            const int width=8+int(std::ceil(GlyphArrangement::getStringWidth(font(text::label).boldened(),movement.caption())));
            // The top-right corner is outside the circular track and inside this control.
            const int x=std::clamp(int(k->centre.x+.75f*k->radius),0,std::max(0,getWidth()-width));
            movement.setBounds(x,labelHeight,width,labelHeight);
        }
    }
};
struct Jack : Button {
    static constexpr int size=38;
    Port port;bool output=false,connected=false;Colour text=paper;
    Jack(Port p,bool out):Button(String(p.id)+(out?" output":" input")),port(std::move(p)),output(out){}
    juce::Point<int> socket() const {return {getWidth()/2,12};}
    std::function<void(Jack&, juce::Point<int>, bool)> cableDrag;
    std::function<void(Jack*)> cableHover;
    bool pulling=false;
    void mouseDrag(const MouseEvent& e) override {
        Button::mouseDrag(e);
        if(cableDrag && e.mods.isLeftButtonDown() && !e.mods.isPopupMenu() &&
           (pulling || e.getDistanceFromDragStart()>=5)){
            pulling=true;
            beginDragAutoRepeat(55);
            cableDrag(*this,e.getScreenPosition(),false);
        }
    }
    void mouseUp(const MouseEvent& e) override {
        Button::mouseUp(e); // onClick checks pulling while the button releases its state.
        if(pulling){
            pulling=false;
            cableDrag(*this,e.getScreenPosition(),true);
        }
    }
    void mouseEnter(const MouseEvent& e) override {Button::mouseEnter(e);if(cableHover)cableHover(this);}
    void mouseExit(const MouseEvent& e) override {Button::mouseExit(e);if(cableHover)cableHover(nullptr);}
    void paintButton(Graphics& g,bool over,bool down) override {
        const auto centre=socket();const float cx=float(centre.x),cy=float(centre.y);
        if(output){g.setColour(text);g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1),4);}
        g.setColour(Colour(0xff16181a));g.fillEllipse(cx-10,cy-10,20,20);
        g.setColour(over||down?Colour(0xfff0c76c):Colour(0xffc2c3bd));g.drawEllipse(cx-8.5f,cy-8.5f,17,17,2.4f);
        g.setColour(connected?(port.type==SignalType::Control?Colour(0xfff0c76c):teal):Colour(0xff080a0c));g.fillEllipse(cx-4,cy-4,8,8);
        auto legend=String(port.id).replaceCharacter('_',' ').toUpperCase();
        if(port.id=="clk_audio")legend="CLK ~";
        if(port.id=="fm_audio")legend="FM ~";
        if(port.id=="t_clock"||port.id=="x_clock")legend=legend.substring(0,1)+" CLK";
        g.setColour(output?(text==ink?paper:ink):text);g.setFont(font(text::jack));g.drawFittedText(legend,0,23,getWidth(),13,Justification::centred,1,.8f);
        if(output){Path arrow;arrow.addTriangle(cx+10,9,cx+10,15,cx+14,12);g.fillPath(arrow);}
    }
};
// Rows follow the playing gesture. Diameter is expressed as a percentage of rack density.
// Request 137: Mala's readouts follow the hardware laws (pitch notches, attenurandomizer dead band).
// face: the module card, where the attenurandomizers sit in their own row with short labels.
inline void customiseControl(const std::string& type,Control& c,bool face){
    if(type=="seq.memory"){
        if(c.param.id=="pitch_drift"||c.param.id=="rhythm_drift"){
            c.slider.setTextValueSuffix({});
            c.slider.textFromValueFunction=[](double v){const int laps=int(std::round(v));return laps?String(laps)+(laps==1?" lap":" laps"):String("Locked");};
        }
        if(c.param.id=="root"){
            c.slider.setTextValueSuffix({});
            c.slider.textFromValueFunction=[](double v){static const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
                int note=int(std::round(v));return String(names[note%12])+String(note/12-1);};
        }
        c.slider.updateText();return;
    }
    if(type=="fx.granular_texture"){   // Cumulus (request 151): Clouds' quantised pitch law
        if(c.param.id=="pitch")c.slider.textFromValueFunction=[](double v){const float st=textureCloudsPitch(float(v));
            return (st>0?"+":"")+String(st,std::abs(st-std::round(st))<.05f?0:1)+" st";};
        if(face&&c.param.id=="spread")c.label.setText("SPREAD",dontSendNotification);
        c.slider.updateText();
        return;
    }
    if(type=="osc.macro"){   // Weft (request 167): Plaits' attenuverter law and short face labels
        const auto& id=c.param.id;
        if(id.size()>4&&id.compare(id.size()-4,4,"_amt")==0){
            c.slider.textFromValueFunction=[](double v){const float a=macroOscillatorAmount(float(v));
                return std::abs(a)<.005f?String("0"):(a>0?"+":"")+String(a,2);};
            if(face)c.label.setText(id=="fm_amt"?"FM":String(id.substr(0,id.size()-4)).toUpperCase(),dontSendNotification);
        }
        if(face&&id=="lpg_colour")c.label.setText("LPG RESPONSE",dontSendNotification);
        if(id=="lpg_colour")c.slider.textFromValueFunction=[](double v){return v<.02?String("VCFA"):v>.98?String("VCA"):String(int(std::lround(v*100)))+"% VCA";};
        if(id=="root")c.slider.textFromValueFunction=[](double v){static const char* names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
            const int n=int(std::lround(53+14*v));return String(names[n%12])+String(n/12-1);};
        c.slider.updateText();
        return;
    }
    if(type=="resonator.modal_synth"){   // Aether (request 165): Elements' knob laws (cv_scaler.cc)
        const auto& id=c.param.id;
        if(id=="coarse")c.slider.textFromValueFunction=[](double v){static const char* names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
            const int note=modalSynthCoarse(float(v))+19;return String(names[note%12])+String(note/12-1);};
        if(id=="fine")c.slider.textFromValueFunction=[](double v){const float st=modalSynthFine(float(v));return std::abs(st)<.005f?String("0 st"):(st>0?"+":"")+String(st,2)+" st";};
        if(id.size()>4&&id.compare(id.size()-4,4,"_amt")==0){
            const bool fm=id=="fm_amt";
            c.slider.textFromValueFunction=[fm](double v){const float a=modalSynthAmount(float(v),fm);
                return std::abs(a)<.005f?String("0"):(a>0?"+":"")+String(a,2);};
            // Attenuverters carry their socket's name, so each one reads as the jack below it.
            static const std::map<std::string,const char*> jack{{"fm_amt","FM"},{"bow_timbre_amt","BOW TIM"},{"flow_amt","FLOW"},
                {"blow_timbre_amt","BLOW TIM"},{"mallet_amt","MALLET"},{"strike_timbre_amt","STRK TIM"},{"geometry_amt","GEOM"},
                {"brightness_amt","BRIGHT"},{"damping_amt","DAMP"},{"position_amt","POS"},{"space_amt","SPACE"}};
            if(face)if(auto it=jack.find(id);it!=jack.end())c.label.setText(it->second,dontSendNotification);
        }
        c.slider.updateText();
        return;
    }
    if(type=="resonator.physical"){   // Halo (request 151): Rings' knob laws
        const auto& id=c.param.id;
        if(id=="frequency")c.slider.textFromValueFunction=[](double v){const int st=int(std::lround(physicalResonatorTranspose(float(v))));return (st>0?"+":"")+String(st)+" st";};
        if(id.size()>4&&id.compare(id.size()-4,4,"_amt")==0){
            const bool fm=id=="fm_amt";
            c.slider.textFromValueFunction=[fm](double v){const float a=physicalResonatorAmount(float(v),fm);
                return std::abs(a)<.005f?String("0"):(a>0?"+":"")+String(a,2);};
            if(face)c.label.setText(fm?"FM":String(id.substr(0,id.size()-4)).toUpperCase(),dontSendNotification);
        }
        c.slider.updateText();
        return;
    }
    if(type!="fx.granular_tape")return;
    const auto& id=c.param.id;
    if(id=="pitch")c.slider.textFromValueFunction=[](double v){const float st=granularTapePitch(float(v));
        return (st>0?"+":"")+String(st,std::abs(st-std::round(st))<.05f?0:1)+" st";};
    if(id=="input_gain")c.slider.textFromValueFunction=[](double v){return v<=0?String("Auto"):String::fromUTF8("\xc3\x97")+String(1+39*std::pow(v,4.0),1);};
    if(id.size()>4&&id.compare(id.size()-4,4,"_amt")==0){
        c.slider.textFromValueFunction=[](double v){const float a=granularTapeAmount(float(v));return a==0?String("0"):(a>0?"+":"")+String(int(std::lround(a*100)))+"%";};
        if(face)c.label.setText(String(id.substr(0,id.size()-4)).toUpperCase()+" AMT",dontSendNotification);
    }
    if(face&&id=="assign_fb")c.label.setText("TO FEEDBACK",dontSendNotification);
    if(face&&id=="assign_dw")c.label.setText("TO DRY/WET",dontSendNotification);
    if(face&&id=="assign_rv")c.label.setText("TO REVERB",dontSendNotification);
    c.slider.updateText();
}
// A panel push button with its own light, as on the original hardware.
struct LitButton final : Button {
    String legend;Colour legendColour=ink,lit=Colour(0xffd8f27a),led;int diameter=30;float glow=0,ledLevel=0;
    LitButton():Button("button"){setWantsKeyboardFocus(true);}
    void paintButton(Graphics& g,bool over,bool down) override {
        auto r=getLocalBounds().toFloat();
        auto cap=r.removeFromTop(float(diameter+4)).withSizeKeepingCentre(float(diameter),float(diameter));
        g.setColour(Colours::black.withAlpha(.25f));g.fillEllipse(cap.translated(1,2));
        g.setColour(Colour(0xff2a2c2e));g.fillEllipse(cap.expanded(2));
        g.setColour(Colour(0xff3a3c3d).interpolatedWith(lit,std::clamp(glow,0.f,1.f)));g.fillEllipse(cap);
        if(glow>0){g.setColour(lit.withAlpha(.35f*glow));g.drawEllipse(cap.expanded(3.5f),2.f);}
        if(over||down){g.setColour(Colours::white.withAlpha(down?.25f:.12f));g.fillEllipse(cap);}
        if(hasKeyboardFocus(false)){g.setColour(orange);g.drawEllipse(cap.expanded(1.5f),1.2f);}
        if(!led.isTransparent()){   // indicator light beside a small button
            const auto light=Rectangle<float>(cap.getRight()+6,cap.getCentreY()-4,8,8);
            g.setColour(Colour(0xff26282a));g.fillEllipse(light.expanded(1.5f));
            g.setColour(led.withMultipliedBrightness(.25f+.75f*std::clamp(ledLevel,0.f,1.f)));g.fillEllipse(light);
        }
        g.setColour(legendColour);g.setFont(font(text::label));g.drawFittedText(legend,r.toNearestInt(),Justification::centredTop,2,1.f);// "ASSIGN: CUSTOM" wraps instead of truncating
    }
};
// Request 167: Weft's column of eight model lights, as on the original panel. The active model
// (after the MODEL CV) is lit in its bank's colour; the one chosen with the buttons blinks when
// the CV moves away from it (ui.cc UpdateLEDs). The model's name sits below.
struct ModelLadder final : juce::Component, juce::SettableTooltipClient {
    int active=8,selected=8;Colour legendColour=ink;
    static Colour bankColour(int bank){const Colour c[3]={Colour(0xffe8c040),Colour(0xff58d46a),Colour(0xffe8503c)};return c[std::clamp(bank,0,2)];}
    void paint(Graphics& g) override {
        const float pitch=10.f,top=3.f,x=float(getWidth())*.5f;
        const bool blink=(Time::getMillisecondCounter()/256)%2==0;
        for(int row=0;row<8;++row){
            const auto light=Rectangle<float>(x-3.5f,top+pitch*float(row),7,7);
            Colour c=Colour(0xff3a3c3d);
            if(active%8==row)c=bankColour(macroOscillatorBank(active));
            else if(selected%8==row&&selected!=active&&blink)c=bankColour(macroOscillatorBank(selected)).withMultipliedBrightness(.7f);
            g.setColour(Colour(0xff26282a));g.fillEllipse(light.expanded(1.5f));
            g.setColour(c);g.fillEllipse(light);
        }
        g.setColour(legendColour);g.setFont(font(text::label));
        g.drawFittedText(String(macroOscillatorModelName(active)).toUpperCase(),0,int(top+pitch*8+4),getWidth(),getHeight()-int(top+pitch*8+4),Justification::centredTop,3,1.f);
    }
};
// Request 245: Carillon's ring of 20 notes. Each channel's colour sits on its note (default colours from the
// manual: blue, cyan, green, pearl, orange, rose); a morph shows both ends; forbidden notes are dimmed.
struct CarillonRing final : juce::Component, juce::SettableTooltipClient {
    std::array<int,6> state{};int forbidden=0;Colour legendColour=paper;
    static Colour channelColour(int c){const Colour k[6]={Colour(0xff3c6ef0),Colour(0xff3cd2e6),Colour(0xff46c85a),Colour(0xffe6e1d2),Colour(0xffeb9632),Colour(0xffe66e96)};return k[std::clamp(c,0,5)];}
    void paint(Graphics& g) override {
        const auto area=getLocalBounds().toFloat().reduced(4);const float label=float(2*Control::labelHeight);
        const float radius=std::min(area.getWidth(),area.getHeight()-label)*.5f-6.f;
        const juce::Point<float> centre(area.getCentreX(),area.getY()+radius+6.f);
        auto spot=[&](int n){const float a=float(n)/20.f*6.2831853f;return centre+juce::Point<float>(std::sin(a),-std::cos(a))*radius;};
        g.setColour(Colour(0xff1b1d20));g.fillEllipse(Rectangle<float>(radius*2+14,radius*2+14).withCentre(centre));
        g.setColour(legendColour.withAlpha(.6f));g.drawLine(centre.x,centre.y-radius-7,centre.x,centre.y-radius-2,1.4f);   // 12:00 mark: the first note
        std::array<Colour,20> colour;std::array<float,20> level{};colour.fill(Colour(0xff3a3c3d));
        for(int c=0;c<6;++c){
            const int s=state[size_t(c)],note=s&31,target=(s>>22)&31;const float morph=float((s>>16)&63)/63.f;
            if(note<20){colour[size_t(note)]=channelColour(c);level[size_t(note)]=std::max(level[size_t(note)],1.f-morph);}
            if(morph>0&&target<20&&target!=note){colour[size_t(target)]=channelColour(c);level[size_t(target)]=std::max(level[size_t(target)],morph);}
        }
        for(int n=0;n<20;++n){
            const auto r=Rectangle<float>(9,9).withCentre(spot(n));
            g.setColour(Colour(0xff26282a));g.fillEllipse(r.expanded(1.5f));
            Colour c=colour[size_t(n)];
            if(level[size_t(n)]>0)c=c.withMultipliedBrightness(.35f+.65f*level[size_t(n)]);
            else if(forbidden&(1<<n))c=Colour(0xff6b6d70);
            g.setColour(c);g.fillEllipse(r);
            if(forbidden&(1<<n)){g.setColour(Colour(0xff121314));g.drawLine(r.getX()+1,r.getBottom()-1,r.getRight()-1,r.getY()+1,1.2f);}
        }
        const int s0=state[0];const int bank=(s0>>9)&31,scale=(s0>>5)&15;
        g.setColour(legendColour);g.setFont(font(text::label));
        const auto& names=optisynth::carillon::bankNames();
        g.drawFittedText(String(bank<int(names.size())?names[size_t(bank)]:"").toUpperCase()+"\nSCALE "+String(scale+1),
                         getLocalBounds().removeFromBottom(int(label)),Justification::centred,2,1.f);
    }
};
struct FaceRow { const char* legend; int diameterPercent; std::vector<std::string> parameters; };
using Faceplate=std::vector<FaceRow>;
inline const Faceplate* faceplate(const std::string& type) {
    static const std::map<std::string,Faceplate> plates{
        {"seq.memory",{{"Loop",90,{"length","division","seed"}},
                         {"Rhythm memory",95,{"density","gate","rhythm_drift","rhythm_take"}},
                         {"Pitch memory",95,{"root","scale","spread","pitch_drift","pitch_take"}}}},
        {"analog.dual_lpg",{{"Gate opening",145,{"a_control","b_control"}},{"Damping",95,{"a_damp","b_damp"}},
                             {"Key strike",70,{"a_keys","b_keys"}}}},
        // Request 268: Agate, laid out as the hardware: t on the left, deja vu in the middle, X on the right,
        // then the button states and the settings the hardware reaches by holding a button.
        {"mod.segments",{{"Time / level",125,{"slider1","slider2","slider3","slider4","slider5","slider6"}},
                         {"Shape / glide / time",65,{"pot1","pot2","pot3","pot4","pot5","pot6"}},
                         {"Segment type",55,{"type1","type2","type3","type4","type5","type6"}},
                         {"Loop markers",10,{"loop1","loop2","loop3","loop4","loop5","loop6"}}}},
        {"mod.poly_slope",{{"Frequency",135,{"frequency"}},{"Wave",95,{"shape","slope","smoothness","shift"}},
                           {"CV attenuverters",65,{"shape_amt","slope_amt","fm_amt","smooth_amt","shift_amt"}},
                           {"Modes",75,{"range","output","mode"}}}},
        {"mod.random_sampler",{{"t",95,{"rate","t_bias","jitter"}},{"Deja vu",95,{"deja_vu","length"}},{"X",95,{"spread","x_bias","steps"}},
                               {"t modes",65,{"t_model","t_range","t_deja_vu","reset_mode"}},{"X modes",65,{"x_deja_vu","x_mode","x_range","x_external","scale"}},
                               {"Gates and Y (hold a button on the hardware)",70,{"gate_length","gate_random","y_rate","y_spread","y_bias","y_steps"}}}},
        // Request 268: Twill, laid out as the hardware: Algorithm large, Timbre, the two levels, then the button's states.
        // Request 299: Skein, the panel's six knobs first, then the settings the hardware keeps in its menu.
        {"osc.skein",{{"Pitch",100,{"coarse","fine","fm_amount"}},{"Timbre and color",100,{"timbre","modulation","color"}},
                      {"Model",70,{"model","meta"}},{"Envelope (AD)",60,{"env_attack","env_decay","env_fm","env_timbre","env_color","env_vca"}},
                      {"Trigger and pitch",60,{"trig_source","trig_delay","pitch_range","octave","keys"}},{"Quantizer",60,{"quantizer","root"}},
                      {"Character",60,{"bits","rate","flatten","drift","signature"}}}},
        {"fx.meta_modulator",{{"Algorithm",140,{"algorithm","timbre"}},{"Levels",95,{"level1","level2"}},{"Oscillator and mode",70,{"oscillator","mode"}}}},
        // Requests 253-254: Murmur. The hardware's controls first, then Optisynth's voice section.
        {"osc.murmur",{{"Ensemble",120,{"root","pitch","spread","detune"}},{"Timbre",110,{"balance","cross_fm","twist","warp"}},
                       {"Modes",70,{"scale_group","scale","fm_mode","twist_mode","warp_mode"}},
                       {"Oscillators",70,{"oscillators","stereo_mode","freeze_mode","crossfade","freeze"}},
                       {"Voice",80,{"keys","ratio","glide","legato","sub","level"}},{"Envelope",80,{"attack","decay","sustain","release"}},
                       {"Knock",75,{"knock_decay","knock_fm","knock_twist","knock_warp","knock_pitch","velocity"}},
                       {"Movement",70,{"lfo1_rate","lfo1_fm","lfo1_warp","lfo2_rate","lfo2_twist","lfo2_spread","lfo_retrigger"}}}},
        {"fx.twin_loops",{{"Loop clocks",140,{"a_time","b_time"}},{"Range",80,{"a_range","b_range"}},
                          {"Record",95,{"a_feed","a_feedback","b_feedback","b_feed"}},
                          {"Output",100,{"a_mix","b_mix"}},{"Transport A",70,{"a_hold","a_reverse","a_lock"}},
                          {"Transport B",70,{"b_hold","b_reverse","b_lock"}},{"Window",80,{"a_window","b_window"}}}},
        {"fx.dual_loop",{{"Channel clocks",145,{"a_time","b_time"}},
                         {"Loop A",85,{"a_feed","a_feedback","a_mix"}},{"Loop B",85,{"b_feed","b_feedback","b_mix"}},
                         {"Playback",70,{"a_hold","a_reverse","b_hold","b_reverse"}}}},
        {"modal.voice",{{"Struck body",145,{"structure","decay"}},{"Strike colour",90,{"transpose","brightness"}}}},
        {"modal.resonator",{{"Resonant body",145,{"transpose","structure"}},{"Response",95,{"brightness","decay"}},{"Input trim",65,{"input_gain"}}}},
        {"drum.analog",{{"Drum head",145,{"transpose","decay"}},{"Attack",80,{"tone","attack_fm","self_fm"}}}},
        {"osc.variable",{{"Waveform",145,{"transpose","shape"}},{"Pulse and sync",85,{"pulse_width","sync","level"}}}},
        {"osc.sine",{{"Frequency",145,{"transpose"}},{"Output level",80,{"level"}}}},
        {"fx.prism_tank",{{"Space",135,{"size","decay","diffusion","freeze"}},
                          {"Echo",90,{"sync","predelay","feedback","echo"}},
                          {"Pitch and motion",80,{"pitch","shift","rate","motion"}},
                          {"Return",80,{"tone","tank","mix"}}}}
    };
    const auto it=plates.find(type);
    return it==plates.end()?nullptr:&it->second;
}
// Parameter rows per module, read left to right. Modules without an entry flow into rows of three.
inline std::vector<std::vector<std::string>> controlRows(const std::string& type) {
    static const std::map<std::string,std::vector<std::vector<std::string>>> rows{
        {"analog.vco",{{"transpose","fine","drift"},{"saw","pulse","triangle"},{"pulse_width","pwm_depth","fm_depth","level"}}},
        {"analog.filter",{{"cutoff_hz","resonance","env_octaves","key_track"},{"mode","drive","fm_depth","quality"},{"band","poles","pole_mix"}}},
        {"analog.env",{{"attack","decay","sustain"},{"release","velocity"}}},
        {"voice.mix",{{"voices","unison","detune"},{"glide","spread","level"},{"tuning","root","steal","keyboard"}}},
        {"seq.chord_arp",{{"order","octaves","latch"},{"division","gate","advance"},{"length","hits","rotation"}}},
        {"spectral.adsr",{{"attack","decay"},{"sustain","release"}}},
        {"spectral.ahdsfr",{{"attack","hold","decay"},{"sustain","release","fade"},{"attack_curve","decay_curve","release_curve"}}},
        {"mod.polarizer",{{"gain_a","gain_b","offset"},{"bias","depth"}}},
        {"mod.lfo",{{"rate","depth"},{"wave","retrigger"}}},
    };
    const auto& ps=panel(type).parameters;std::vector<std::vector<std::string>> out;std::set<std::string> used;
    if(auto it=rows.find(type);it!=rows.end())
        for(const auto& row:it->second){std::vector<std::string> kept;for(const auto& id:row)if(std::any_of(ps.begin(),ps.end(),[&](const Parameter& x){return x.id==id;})){kept.push_back(id);used.insert(id);}if(!kept.empty())out.push_back(kept);}
    std::vector<std::string> rest;for(const auto& x:ps)if(!used.count(x.id))rest.push_back(x.id);
    const size_t width=rest.size()==4?2:3;
    for(size_t i=0;i<rest.size();i+=width)out.emplace_back(rest.begin()+long(i),rest.begin()+long(std::min(rest.size(),i+width)));
    return out;
}
struct ModulePanel : juce::Component, FileDragAndDropTarget {
    static constexpr int pad=8,gap=4,headerHeight=50,footerHeight=16;
    std::unique_ptr<optiui::SequencerEditor> sequence;
    std::unique_ptr<optiui::PerformanceLauncher> performance;
    std::unique_ptr<optiui::DrumLauncher> drum;   // request 231: Optidrummer
    std::unique_ptr<optiui::ReferenceSequenceLauncher> referenceSequence;
    MixerReadout mixMeter;
    bool isMeteredMix() const {return current=="utility.mix"||current=="utility.stereo_mix";}
    TextButton saveArp{"Save played steps as preset"};
    ComboBox choice;KnobLook look;std::vector<std::unique_ptr<Control>> knobs;
    ComboBox section;TextButton presetButton{"Load Spectral patch..."},more{"More"};Label presetName;int subpage=0;
    std::function<void()> choosePreset;std::vector<std::vector<int>> pages;
    std::vector<std::unique_ptr<Jack>> jacks;std::vector<std::string> types;
    std::string current,family,instance;bool routed=true,highlighted=false;
    std::function<void()> selectionChanged,activated,rowMenu;
    std::function<void(const Port&,bool,juce::Component*)> portClicked;
    optiui::ModuleDiceButton rollButton;TextButton rollLockButton,bypassButton,sampleButton{"Load WAV..."},menuButton{String::fromUTF8("\xe2\x8b\xaf")};Label sampleName,strokeRole;SamplePtr sample;std::string samplePath;
    std::function<void()> chooseSample;std::function<void(const File&)> sampleDropped;
    int knob=44;   // density: knob diameter in pixels
    // Request 137: Mala's face, laid out after the original panel and drawn by us.
    LitButton freezeButton,seedButton,qualityButton,assignButton;std::shared_ptr<Controls> tapeControls;bool seedHeld=false;
    float inputLight=0,lampState=-1;bool synthLight=false;
    // Request 151: Halo's polyphony and resonator buttons, each with its two-colour light.
    LitButton polyButton,modelButton;std::shared_ptr<Controls> haloControls;uint32_t modelDownAt=0;bool modelDown=false;
    // Cumulus: lit Freeze, and the Blend button (press: CV target; hold 1 s: quality; hold 4 s: mode), as ui.cc.
    LitButton cloudFreeze,blendButton;std::shared_ptr<Controls> cloudControls;uint32_t blendDownAt=0;bool blendDown=false;float cloudLevel=-1;
    // Request 167: Weft's two model buttons and its ladder of model lights.
    LitButton weftLeft,weftRight;ModelLadder weftLadder;std::shared_ptr<Controls> weftControls;float weftRange=-1;
    // Request 165: Aether's PLAY button (lit by the gate) and its exciter and resonator lights.
    LitButton playButton;std::shared_ptr<Controls> aetherControls;bool playDown=false;float exciterLight=-1,resonatorLight=-1;
    Rectangle<int> content,waveArea;int dividerY=0,jackTop=headerHeight;
    std::unique_ptr<optiui::MemoryStrip> memoryStrip;
    const Faceplate* plate=nullptr;
    std::shared_ptr<Controls> spansControls;
    int spansLights=0,spansConfig=-1;
    int spansGateMask() const {
        int gates=spansLights>>6;
        for(size_t i=0;i<6 && i<jacks.size();++i)if(jacks[i]->connected)gates|=1<<i;
        return gates;
    }
    void tickSpans(){
        if(current!="mod.segments" || knobs.size()!=24)return;
        const int lights=spansControls?spansControls->display[0].load(std::memory_order_relaxed):0;
        if(lights!=spansLights){spansLights=lights;repaint(content.withHeight(spansBand+4+spansMode));}
        const int gates=spansGateMask();
        std::array<int,6> type{},loop{};
        int config=gates;
        for(size_t i=0;i<6;++i){
            type[i]=int(std::lround(knobs[i*4+2]->slider.getValue()));
            loop[i]=knobs[i*4+3]->toggle.getToggleState()?1:0;
            config=(config<<3)|(loop[i]<<2)|type[i];
        }
        if(config==spansConfig)return;
        spansConfig=config;
        for(size_t start=0;start<6;){
            const bool gated=gates&(1<<start);
            size_t end=start+1;
            if(gated)while(end<6 && !(gates&(1<<end)))++end;
            const bool single=end==start+1;
            const bool sequence=end-start>=3 && type[start]!=1 && !loop[start] &&
                std::all_of(type.begin()+int(start+1),type.begin()+int(end),[](int t){return t==1;});
            const bool adsr=gated && end-start==4 && type[start]==0 && type[start+1]==0 &&
                type[start+2]==2 && type[start+3]==0 && loop[start+2] &&
                std::count(loop.begin()+start,loop.begin()+end,1)==1;
            for(size_t i=start;i<end;++i){
                String a=type[i]==0?"Time":"Level",b=type[i]==0?"Shape":type[i]==1?"Glide":"Time";
                if(sequence && i==start){a="Reset / addr";b="Direction";}
                else if(single && type[i]==0 && loop[i])a=gated?"Clk ratio":"Rate";
                else if(single && type[i]==0 && !gated){a="Idle";b="Idle";}
                else if(single && type[i]==2 && gated && loop[i])b="Chance";
                else if(!single && type[i]==0 && i>start && i+1<end && type[i+1]==0 &&
                        std::find(type.begin()+int(start),type.begin()+int(i),0)!=type.begin()+int(i))b="Target";
                if(adsr){
                    static const char* roles[]={"Attack","Decay","Sustain","Release"};
                    a=roles[i-start];
                }
                const bool idle=a=="Idle";
                const bool gateHeld=adsr && i==start+2;
                knobs[i*4]->setVisible(!idle);
                knobs[i*4+1]->setVisible(!idle && !gateHeld);
                knobs[i*4+2]->segmentChoice->setSelectedId(type[i]+1,dontSendNotification);
                knobs[i*4]->label.setText(a.toUpperCase(),dontSendNotification);
                knobs[i*4+1]->label.setText(b.toUpperCase(),dontSendNotification);
            }
            start=end;
        }
        repaint();
    }
    static constexpr int spansBand=23, spansMode=24, spansLoop=24;
    int spansFaderHeight() const {return 110+knob/2;}
    int spansKnobHeight() const {return 48+knob/2+Control::valueHeight;}
    int spansStrip() const {return current=="mod.segments"?spansBand:0;}
    Rectangle<int> spansLane(int i) const {
        const int inner=getWidth()-2*pad;
        return {pad+i*inner/6,content.getY(),(i+1)*inner/6-i*inner/6,content.getHeight()};
    }
    void layoutSpans(){
        for(int i=0;i<6;++i){
            auto lane=spansLane(i).reduced(4,0).withTrimmedTop(spansBand+4);
            knobs[i*4+2]->setBounds(lane.removeFromTop(spansMode));
            lane.removeFromTop(7);
            knobs[i*4]->setBounds(lane.removeFromTop(spansFaderHeight()));
            lane.removeFromTop(5);
            knobs[i*4+1]->setBounds(lane.removeFromTop(spansKnobHeight()));
            lane.removeFromTop(3);
            auto loop=lane.removeFromTop(spansLoop);
            knobs[i*4+3]->setBounds(loop.withSizeKeepingCentre(54,spansLoop));
        }
    }
    void paintSpansGroups(Graphics& g,Colour legend){
        const int gates=spansGateMask();
        for(int start=0;start<6;){
            int end=start+1;
            const bool gated=(gates&(1<<start))!=0;
            if(gated)while(end<6 && !(gates&(1<<end)))++end;
            auto band=spansLane(start).getUnion(spansLane(end-1)).withHeight(spansBand-2).reduced(2,0);
            const bool idle=!knobs[start*4]->isVisible();
            String title=gated?"Gate "+String(start+1):idle?"Idle":knobs[start*4]->label.getText()=="RATE"?"Free LFO":"Free";
            if(end-start>1)title+="   /   Segments "+String(start+1)+"-"+String(end);
            g.setColour(gated?Colour(0xff385f56):idle?Colour(0xffd3d3c5):Colour(0xffbfd2c6));
            g.fillRoundedRectangle(band.toFloat(),3);g.setColour(gated?Colours::white:legend);
            g.setFont(font(text::label).boldened());g.drawText(title,band,Justification::centred);
            start=end;
        }
        for(int i=0;i<6;++i){
            auto lane=spansLane(i);const auto& fader=*knobs[i*4];const auto& pot=*knobs[i*4+1];
            const auto selector=knobs[i*4+2]->getBounds();
            g.setColour(legend.withAlpha(.2f));
            if(i)g.drawVerticalLine(lane.getX(),float(selector.getY()),float(dividerY));
            const auto number=selector.withWidth(17);
            g.setColour((spansLights&(1<<i))?Colour(0xff297151):Colour(0xffd0d0bf));
            g.fillEllipse(number.toFloat().withSizeKeepingCentre(16,16));
            g.setColour((spansLights&(1<<i))?Colours::white:legend);
            g.setFont(font(text::label).boldened());g.drawText(String(i+1),number,Justification::centred);
            if(!fader.isVisible() || !pot.isVisible()){
                g.setColour(legend.withAlpha(.78f));g.setFont(font(text::label));
                const auto area=fader.isVisible()?pot.getBounds():fader.getBounds().getUnion(pot.getBounds());
                g.drawFittedText(fader.isVisible()?"Held by gate":"Patch Gate "+String(i+1)+"\nor turn on Loop",area,Justification::centred,2);
            }
        }
    }
    static constexpr int legendHeight=16;
    int rowDiameter(const FaceRow& row) const {return knob*row.diameterPercent/100;}
    int faceRowHeight(const FaceRow& row) const {return legendHeight+Control::labelHeight+Control::valueHeight+rowDiameter(row);}
    int faceCellWidth(const std::string& id,const FaceRow& row) const {
        return std::max(control(id)->textWidth()+8,rowDiameter(row)+12);
    }
    ModulePanel(std::string group):family(std::move(group)) {
        choice.setColour(ComboBox::backgroundColourId,Colour(0xff232527));choice.setColour(ComboBox::textColourId,paper);
        choice.setColour(ComboBox::outlineColourId,Colours::transparentBlack);
        for(const auto& p:panels())if(family=="all"||p.family==family){types.push_back(p.type);choice.addItem(optisynth::nameWithOrigin(p.name,p.type),int(types.size()));}
        addAndMakeVisible(choice);choice.onChange=[this]{if(selectionChanged)selectionChanged();};addMouseListener(this,true);
        addChildComponent(mixMeter);
        addChildComponent(saveArp);saveArp.setTooltip("Save the last 16 completed steps in a separate preset with an editable Performance pattern");
        addChildComponent(bypassButton);addChildComponent(rollLockButton);addChildComponent(rollButton);optiui::HeaderLook::set(rollButton,optiui::Icon::dice);
        addChildComponent(menuButton);menuButton.setTooltip("Rows: start a new row here, move this module left or right");menuButton.onClick=[this]{if(rowMenu)rowMenu();};
        addChildComponent(sampleButton);addChildComponent(sampleName);addChildComponent(strokeRole);strokeRole.setFont(font(text::label));strokeRole.setColour(Label::textColourId,ink);sampleButton.onClick=[this]{if(chooseSample)chooseSample();};
        sampleName.setFont(font(text::label));sampleName.setColour(Label::textColourId,ink);
        addChildComponent(section);addChildComponent(presetButton);addChildComponent(presetName);addChildComponent(more);
        more.onClick=[this]{++subpage;resized();repaint();};
        presetButton.onClick=[this]{if(choosePreset)choosePreset();};section.onChange=[this]{subpage=0;resized();repaint();};
        presetName.setFont(font(12));presetName.setColour(Label::textColourId,ink);
        setupTape();setupHalo();setupClouds();setupWeft();setupAether();setupCarillon();
    }
    ~ModulePanel() override {removeMouseListener(this);}
    bool isTape() const {return current=="fx.granular_tape";}
    bool isHalo() const {return current=="resonator.physical";}
    bool isClouds() const {return current=="fx.granular_texture";}
    bool isWeft() const {return current=="osc.macro";}
    bool isAether() const {return current=="resonator.modal_synth";}
    bool isCarillon() const {return current=="resonator.carillon";}
    bool hasCustomFace() const {return isTape()||isHalo()||isClouds()||isWeft()||isAether()||isCarillon();}
    float tapeValue(const char* id) const {auto* c=control(id);return c?float(c->slider.getValue()):0.f;}
    void setTapeValue(const char* id,float v){if(auto* c=control(id))c->slider.setValue(v,sendNotificationSync);tickTape();tickHalo();tickClouds();tickWeft();tickAether();tickCarillon();}
    void setupTape(){
        freezeButton.legend="FREEZE";seedButton.legend="SEED";qualityButton.legend="QUALITY";assignButton.legend="ASSIGN";
        qualityButton.diameter=assignButton.diameter=16;qualityButton.led=movementColour(1);
        freezeButton.setTooltip("Freeze: stop recording into the buffer. Press while holding Seed to latch seeds.");
        seedButton.setTooltip("Seed: hold to play grains (unlatches). Freeze while holding Seed, or Latched seeds, relatches.");
        qualityButton.setTooltip("Recording quality: Bright digital, Cold digital, Sunny tape, Scorched cassette");
        assignButton.setTooltip("Assign CV to Feedback, Dry/wet or Reverb. Custom amounts are below.");
        for(auto* b:{&freezeButton,&seedButton,&qualityButton,&assignButton})addChildComponent(*b);
        freezeButton.onClick=[this]{
            if(seedHeld){setTapeValue("seed_latch",1);setTapeValue("seed",0);return;}   // Seed + Freeze latches seeds
            setTapeValue("freeze",tapeValue("freeze")>=.5f?0.f:1.f);
        };
        seedButton.onStateChange=[this]{
            const bool down=seedButton.isDown();if(down==seedHeld)return;seedHeld=down;
            if(down&&tapeValue("seed_latch")>=.5f)setTapeValue("seed_latch",0);   // a press unlatches
            setTapeValue("seed",down?1.f:0.f);
        };
        qualityButton.onClick=[this]{setTapeValue("quality",float((int(std::lround(tapeValue("quality")))+1)%4));tickTape();};
        assignButton.onClick=[this]{const int a=int(std::lround(tapeValue("assign")));setTapeValue("assign",float(a>=2?0:a+1));tickTape();};
    }
    struct TapeItem{juce::Component* c;int w,h;};
    std::vector<std::pair<String,std::vector<TapeItem>>> tapeRows() const {
        const int L=knob*3/2,M=knob*23/20,S=std::max(28,knob*7/10);
        auto cell=[&](const char* id,int d)->TapeItem{auto* c=control(id);return {c,std::max(c->textWidth()+8,d+12),d+Control::labelHeight+Control::valueHeight};};
        auto lit=[&](const LitButton& b,int w)->TapeItem{return {const_cast<LitButton*>(&b),w,b.diameter+6+Control::labelHeight};};
        auto toggle=[&](const char* id)->TapeItem{auto* c=control(id);return {c,c->textWidth()+8,Control::labelHeight+8};};
        return {
            {"",{lit(freezeButton,64),cell("density",L),lit(seedButton,64)}},
            {"",{cell("time",L),lit(qualityButton,112),cell("pitch",L)}},
            {"",{cell("feedback",S),cell("size",M),cell("shape",M),cell("dry_wet",S)}},
            {"",{TapeItem{const_cast<LitButton*>(&assignButton),60,assignButton.diameter+6+2*Control::labelHeight},cell("time_amt",S),cell("size_amt",S),cell("shape_amt",S),cell("pitch_amt",S),cell("reverb",S)}},
            {"Seeds and input",{toggle("seed_latch"),toggle("r_gate"),cell("input_gain",S)}},
            {"Custom assign amounts",{cell("assign_fb",S),cell("assign_dw",S),cell("assign_rv",S)}}};
    }
    void setupHalo(){
        polyButton.legend="POLYPHONY";modelButton.legend="RESONATOR";polyButton.diameter=modelButton.diameter=16;
        polyButton.setTooltip("Polyphony: 1, 2 or 4 voices (3 is the string synth's default)");
        modelButton.setTooltip("Resonator: click for Modal, Sympathetic strings, Inharmonic string. Hold for the hidden FM, quantised strings and string + reverb models.");
        for(auto* b:{&polyButton,&modelButton})addChildComponent(*b);
        // ui.cc: the polyphony button cycles 1, 2, 4 (3 goes to 4).
        polyButton.onClick=[this]{const int voices=1+int(std::lround(tapeValue("polyphony")));const int next=voices>=4?1:voices==1?2:4;setTapeValue("polyphony",float(next-1));};
        // ui.cc: a short press steps within the group of three, a long press swaps groups.
        modelButton.onStateChange=[this]{
            const bool down=modelButton.isDown();if(down==modelDown)return;modelDown=down;
            if(down){modelDownAt=Time::getMillisecondCounter();return;}
            const int model=int(std::lround(tapeValue("model")));
            const bool longPress=Time::getMillisecondCounter()-modelDownAt>=600;
            setTapeValue("model",float(longPress?(model>=3?model-3:model+3):model>=3?model:(model+1)%3));
        };
    }
    std::vector<std::pair<String,std::vector<TapeItem>>> haloRows() const {
        const int L=knob*3/2,M=knob*23/20,S=std::max(28,knob*7/10);
        auto cell=[&](const char* id,int d)->TapeItem{auto* c=control(id);return {c,std::max(c->textWidth()+8,d+12),d+Control::labelHeight+Control::valueHeight};};
        auto lit=[&](const LitButton& b,int w)->TapeItem{return {const_cast<LitButton*>(&b),w,b.diameter+6+2*Control::labelHeight};};
        auto toggle=[&](const char* id)->TapeItem{auto* c=control(id);return {c,c->textWidth()+8,Control::labelHeight+8};};
        return {
            {"",{lit(polyButton,110),lit(modelButton,150)}},
            {"",{cell("frequency",L),cell("structure",L)}},
            {"",{cell("brightness",M),cell("damping",M),cell("position",M)}},
            {"CV amounts",{cell("fm_amt",S),cell("structure_amt",S),cell("brightness_amt",S),cell("damping_amt",S),cell("position_amt",S)}},
            {"Voice mode",{toggle("string_synth")}}};
    }
    void setupClouds(){
        cloudFreeze.legend="FREEZE";blendButton.legend="BLEND";blendButton.diameter=16;
        cloudFreeze.setTooltip("Freeze: stop recording into the buffer. A gate on the Freeze socket does the same.");
        blendButton.setTooltip("Press: choose which Blend value the Blend CV moves. Hold 1 s: next quality. Hold 4 s: next playback mode.");
        for(auto* b:{&cloudFreeze,&blendButton})addChildComponent(*b);
        cloudFreeze.onClick=[this]{setTapeValue("freeze",tapeValue("freeze")>=.5f?0.f:1.f);};
        blendButton.onStateChange=[this]{
            const bool down=blendButton.isDown();if(down==blendDown)return;blendDown=down;
            if(down){blendDownAt=Time::getMillisecondCounter();return;}
            const auto held=Time::getMillisecondCounter()-blendDownAt;
            if(held>=4000)setTapeValue("mode",float((int(std::lround(tapeValue("mode")))+1)%4));
            else if(held>=1000)setTapeValue("quality",float((int(std::lround(tapeValue("quality")))+1)%4));
            else setTapeValue("blend_target",float((int(std::lround(tapeValue("blend_target")))+1)%4));
        };
    }
    std::vector<std::pair<String,std::vector<TapeItem>>> cloudsRows() const {
        const int L=knob*3/2,M=knob*23/20,S=std::max(28,knob*7/10);
        auto cell=[&](const char* id,int d)->TapeItem{auto* c=control(id);return {c,std::max(c->textWidth()+8,d+12),d+Control::labelHeight+Control::valueHeight};};
        auto lit=[&](const LitButton& b,int w,int lines)->TapeItem{return {const_cast<LitButton*>(&b),w,b.diameter+6+lines*Control::labelHeight};};
        return {
            {"",{lit(cloudFreeze,70,1),lit(blendButton,150,2)}},
            {"",{cell("position",L),cell("size",L),cell("pitch",L)}},
            {"",{cell("input_gain",S),cell("density",M),cell("texture",M)}},
            {"Blend",{cell("dry_wet",S),cell("spread",S),cell("feedback",S),cell("reverb",S)}},
            {"",{cell("gentle_feedback",S)}},
            {"Recording and mode",{cell("quality",S),cell("mode",S)}}};
    }
    // ui.cc: the four LEDs follow the input level (the output when frozen); the last lights on clipping.
    void tickClouds(){
        if(!isClouds())return;
        const auto meter=[&](int i){return cloudControls?cloudControls->meters[size_t(i)].load(std::memory_order_relaxed):0.f;};
        static const char* targets[4]={"DRY/WET","SPREAD","FEEDBACK","REVERB"};
        const String legend=String("BLEND CV: ")+targets[std::clamp(int(std::lround(tapeValue("blend_target"))),0,3)];
        const float glow=meter(kCumulusFrozen);
        const float level=meter(kCumulusLevel)+(meter(kCumulusClipping)>.5f?10.f:0.f);
        if(blendButton.legend!=legend||std::abs(cloudFreeze.glow-glow)>.01f){blendButton.legend=legend;cloudFreeze.glow=glow;blendButton.repaint();cloudFreeze.repaint();}
        if(std::abs(level-cloudLevel)>.01f){cloudLevel=level;repaint();}
    }
    void paintCloudLights(Graphics& g){
        const auto a=cloudFreeze.getBounds(),b=blendButton.getBounds();
        const float level=std::max(0.f,cloudLevel),y=float(a.getY()+10);
        const bool clipping=cloudLevel>=10;
        const float span=float(b.getX()-a.getRight());
        for(int i=0;i<4;++i){
            const float x=float(a.getRight())+span*(.2f+.2f*float(i));
            const float threshold=std::pow(10.f,(-36.f+12.f*float(i))/20.f);   // -36, -24, -12, 0 dBFS
            const bool on=i==3?clipping:std::fmod(level,10.f)>=threshold;
            const auto light=Rectangle<float>(x-4,y-4,8,8);
            g.setColour(Colour(0xff26282a));g.fillEllipse(light.expanded(1.5f));
            g.setColour((i==3?Colour(0xffe8503c):Colour(0xff58d46a)).withMultipliedBrightness(on?1.f:.2f));g.fillEllipse(light);
        }
    }
    // ui.cc Navigate: with two banks, each button cycles its own bank of eight (left: pitched,
    // green; right: noise and percussion, red) and a press on the other button keeps the row.
    // With previous / next, the buttons step through all 24 models, including the eight 1.2
    // models (yellow). The hardware toggles between the two with a short press on both buttons.
    void setupWeft(){
        weftLeft.diameter=weftRight.diameter=16;
        weftLeft.setTooltip("Model button: cycles the pitched models (green), or steps back with Previous / next selected below");
        weftRight.setTooltip("Model button: cycles the noise and percussion models (red), or steps on with Previous / next selected below");
        for(auto* b:{&weftLeft,&weftRight})addChildComponent(*b);
        addChildComponent(weftLadder);
        weftLadder.setTooltip("Model lights: the lit row is the active model; a blinking row is the one the buttons chose, when the MODEL CV moves away from it");
        auto navigate=[this](int button){
            const int engine=std::clamp(int(std::lround(tapeValue("model"))),0,23);
            int next;
            if(tapeValue("navigation")>=.5f)next=(engine+(button==0?23:1))%24;
            else{const int bank=button+1;next=bank*8+(engine%8+(engine/8==bank?1:0))%8;}
            setTapeValue("model",float(next));
        };
        weftLeft.onClick=[navigate]{navigate(0);};
        weftRight.onClick=[navigate]{navigate(1);};
    }
    std::vector<std::pair<String,std::vector<TapeItem>>> weftRows() const {
        const int L=knob*3/2,M=knob*23/20,S=std::max(28,knob*7/10);
        auto cell=[&](const char* id,int d)->TapeItem{auto* c=control(id);return {c,std::max(c->textWidth()+8,d+12),d+Control::labelHeight+Control::valueHeight};};
        auto lit=[&](const LitButton& b,int w)->TapeItem{return {const_cast<LitButton*>(&b),w,b.diameter+6+Control::labelHeight};};
        const TapeItem ladder{const_cast<ModelLadder*>(&weftLadder),116,3+80+4+3*Control::labelHeight};
        return {
            {"",{lit(weftLeft,104),lit(weftRight,104)}},
            {"",{cell("frequency",L),ladder,cell("harmonics",L)}},
            {"",{cell("timbre",M),cell("morph",M)}},
            {"CV amounts",{cell("timbre_amt",S),cell("fm_amt",S),cell("morph_amt",S)}},
            {"Low-pass gate and tuning",{cell("lpg_colour",S),cell("decay",S),cell("range",S),cell("root",S)}},
            {"",{cell("navigation",S),cell("keys",S)}}};
    }
    // Frequency reads as the note it sets in the chosen range (ui.cc Poll), or in Hz for the LFO range.
    static String noteText(float note){
        static const char* names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        const int n=int(std::lround(note));const float cents=(note-float(n))*100.f;
        return String(names[((n%12)+12)%12])+String(int(std::floor(float(n)/12.f))-1)+(std::abs(cents)>=5?String(cents>0?" +":" ")+String(int(std::lround(cents)))+String::fromUTF8("\xc2\xa2"):String());
    }
    void tickWeft(){
        if(!isWeft())return;
        const int engine=std::clamp(int(std::lround(tapeValue("model"))),0,23);
        const int meter=weftControls?int(weftControls->meters[kWeftActiveEngine].load(std::memory_order_relaxed)):0;
        const int active=meter>0?meter-1:engine;   // the meter holds the engine plus one once audio runs
        const bool alt=tapeValue("navigation")>=.5f;
        const String left=alt?"PREVIOUS":"PITCHED",right=alt?"NEXT":"NOISE + DRUMS";
        const Colour leftLed=alt?ModelLadder::bankColour(0):ModelLadder::bankColour(1),rightLed=alt?ModelLadder::bankColour(0):ModelLadder::bankColour(2);
        if(weftLeft.legend!=left||weftRight.legend!=right||weftLeft.led!=leftLed||weftRight.led!=rightLed){
            weftLeft.legend=left;weftRight.legend=right;weftLeft.led=leftLed;weftRight.led=rightLed;weftLeft.ledLevel=weftRight.ledLevel=1;
            weftLeft.repaint();weftRight.repaint();}
        const int shown=active>=0&&active<24?active:engine;
        weftLadder.legendColour=panelInk(current);
        if(weftLadder.active!=shown||weftLadder.selected!=engine||shown!=engine){weftLadder.active=shown;weftLadder.selected=engine;weftLadder.repaint();}
        const float range=tapeValue("range")+10*tapeValue("root");
        if(range!=weftRange){weftRange=range;if(auto* c=control("frequency"))c->slider.updateText();}
    }
    void setupAether(){
        playButton.legend="PLAY";playButton.diameter=30;
        playButton.setTooltip("Play: hold to open the exciter, as a gate on the GATE socket does. It lights while the gate is high.");
        addChildComponent(playButton);
        playButton.onStateChange=[this]{
            const bool down=playButton.isDown();if(down==playDown)return;playDown=down;
            setTapeValue("play",down?1.f:0.f);
        };
    }
    // The original's rows, left (exciter) to right (resonator): mixer and tuning; the two large
    // knobs per section with their lights between; the timbres and damping, position, space; then
    // the ten attenuverters above their sockets.
    std::vector<std::pair<String,std::vector<TapeItem>>> aetherRows() const {
        const int L=knob*3/2,M=knob*23/20,S=std::max(28,knob*7/10);
        auto cell=[&](const char* id,int d)->TapeItem{auto* c=control(id);return {c,std::max(c->textWidth()+8,d+12),d+Control::labelHeight+Control::valueHeight};};
        auto lit=[&](const LitButton& b,int w)->TapeItem{return {const_cast<LitButton*>(&b),w,b.diameter+6+Control::labelHeight};};
        auto toggle=[&](const char* id)->TapeItem{auto* c=control(id);return {c,c->textWidth()+8,Control::labelHeight+8};};
        return {
            {"",{cell("contour",M),cell("bow",M),cell("blow",M),cell("strike",M),cell("coarse",M),cell("fine",M),cell("fm_amt",S)}},
            {"",{lit(playButton,64),cell("flow",L),cell("mallet",L),cell("geometry",L),cell("brightness",L)}},
            {"",{cell("bow_timbre",M),cell("blow_timbre",M),cell("strike_timbre",M),cell("damping",M),cell("position",M),cell("space",M)}},
            {"CV amounts",{cell("bow_timbre_amt",S),cell("flow_amt",S),cell("blow_timbre_amt",S),cell("mallet_amt",S),cell("strike_timbre_amt",S),
                           cell("geometry_amt",S),cell("brightness_amt",S),cell("damping_amt",S),cell("position_amt",S),cell("space_amt",S)}},
            {"Voice mode",{cell("model",S),toggle("ominous")}}};
    }
    // ui.cc: PLAY lights with the gate; the exciter and resonator lights follow their levels.
    void tickAether(){
        if(!isAether())return;
        const auto meter=[&](int i){return aetherControls?aetherControls->meters[size_t(i)].load(std::memory_order_relaxed):0.f;};
        const float gate=meter(kAetherGate),exciter=meter(kAetherExciter),resonator=meter(kAetherResonator);
        if(std::abs(playButton.glow-gate)>.01f){playButton.glow=gate;playButton.repaint();}
        if(std::abs(exciter-exciterLight)>.02f||std::abs(resonator-resonatorLight)>.02f){exciterLight=exciter;resonatorLight=resonator;repaint();}
    }
    void paintAetherLights(Graphics& g){
        auto between=[&](const char* a,const char* b,Colour colour,float level){
            auto* left=control(a);auto* right=control(b);if(!left||!right||!left->isVisible())return;
            const float x=.5f*float(left->getRight()+right->getX()),y=float(left->getY()+Control::labelHeight+left->slider.getHeight()/2);
            const auto light=Rectangle<float>(x-5,y-5,10,10);
            g.setColour(Colour(0xff26282a));g.fillEllipse(light.expanded(1.5f));
            g.setColour(colour.withMultipliedBrightness(.2f+.8f*std::clamp(level,0.f,1.f)));g.fillEllipse(light);
        };
        between("flow","mallet",Colour(0xffe8503c),exciterLight);
        between("geometry","brightness",Colour(0xff58d46a),resonatorLight);
    }
    // Request 245: Carillon. Hardware gestures become buttons; their parameters stay hidden.
    LitButton carRotCCW,carRotCW,carScaleDown,carScaleUp,carLock[6],carQ[6],carForbid[6],carClear;CarillonRing carRing;
    std::shared_ptr<Controls> carControls;
    static constexpr const char* kCarillonHidden[]={"position","scale","forbidden","lock1","lock2","lock3","lock4","lock5","lock6",
        "qlock1","qlock2","qlock3","qlock4","qlock5","qlock6","qhold1","qhold2","qhold3","qhold4","qhold5","qhold6"};
    void setupCarillon(){
        carRotCCW.legend="ROTATE <";carRotCW.legend="ROTATE >";carScaleDown.legend="SCALE -";carScaleUp.legend="SCALE +";carClear.legend="CLEAR";
        for(auto* b:{&carRotCCW,&carRotCW,&carScaleDown,&carScaleUp,&carClear})b->diameter=20;
        carRotCCW.setTooltip("Rotate every unlocked channel one note anticlockwise, at the Morph speed (queued)");
        carRotCW.setTooltip("Rotate every unlocked channel one note clockwise, at the Morph speed (queued)");
        carScaleDown.setTooltip("Move unlocked channels to the previous scale in the bank");
        carScaleUp.setTooltip("Move unlocked channels to the next scale in the bank");
        carClear.setTooltip("Clear every forbidden note");
        carRotCW.onClick=[this]{setTapeValue("position",float((int(std::lround(tapeValue("position")))+1)%20));};
        carRotCCW.onClick=[this]{setTapeValue("position",float((int(std::lround(tapeValue("position")))+19)%20));};
        carScaleUp.onClick=[this]{setTapeValue("scale",float(std::min(10,int(std::lround(tapeValue("scale")))+1)));};
        carScaleDown.onClick=[this]{setTapeValue("scale",float(std::max(0,int(std::lround(tapeValue("scale")))-1)));};
        carClear.onClick=[this]{setTapeValue("forbidden",0);};
        for(int c=0;c<6;++c){
            const String n(c+1);
            carLock[c].legend="LOCK "+n;carQ[c].legend="Q "+n;carForbid[c].legend="FORBID "+n;
            carLock[c].diameter=carQ[c].diameter=carForbid[c].diameter=16;
            carLock[c].setTooltip("Lock channel "+n+": rotation, spread, scale, bank and nudge leave it alone");
            carQ[c].setTooltip("Q-lock channel "+n+": it keeps the current Res (Q) setting");
            carForbid[c].setTooltip("Forbid (or allow again) the note channel "+n+" is on: no channel will move onto it. At most 14.");
            carLock[c].onClick=[this,c]{const std::string id="lock"+std::to_string(c+1);setTapeValue(id.c_str(),tapeValue(id.c_str())>=.5f?0.f:1.f);};
            carQ[c].onClick=[this,c]{
                const std::string q="qlock"+std::to_string(c+1),hold="qhold"+std::to_string(c+1);
                if(tapeValue(q.c_str())<.5f)setTapeValue(hold.c_str(),tapeValue("res"));   // capture Res, as holding Lock while turning it does
                setTapeValue(q.c_str(),tapeValue(q.c_str())>=.5f?0.f:1.f);};
            carForbid[c].onClick=[this,c]{
                if(!carControls)return;
                const int note=carControls->display[size_t(c)].load()&31;if(note>=20)return;
                int mask=int(std::lround(tapeValue("forbidden")))^(1<<note);
                if(__builtin_popcount(unsigned(mask))>14)return;
                setTapeValue("forbidden",float(mask));};
        }
        for(auto* b:carillonButtons())addChildComponent(*b);
        addChildComponent(carRing);carRing.setTooltip("The ring of 20 notes: each channel's colour sits on its note; dimmed notes are forbidden");
    }
    std::vector<LitButton*> carillonButtons(){
        std::vector<LitButton*> v{&carRotCCW,&carRotCW,&carScaleDown,&carScaleUp,&carClear};
        for(int c=0;c<6;++c){v.push_back(&carLock[c]);v.push_back(&carQ[c]);v.push_back(&carForbid[c]);}
        return v;
    }
    std::vector<std::pair<String,std::vector<TapeItem>>> carillonRows() const {
        const int L=knob*3/2,M=knob*23/20,S=std::max(28,knob*7/10);
        auto cell=[&](const char* id,int d)->TapeItem{auto* c=control(id);return {c,std::max(c->textWidth()+8,d+12),d+Control::labelHeight+Control::valueHeight};};
        auto lit=[&](const LitButton& b,int w)->TapeItem{return {const_cast<LitButton*>(&b),w,b.diameter+6+Control::labelHeight};};
        const int ring=std::max(150,L*2);
        const TapeItem ringItem{const_cast<CarillonRing*>(&carRing),ring,ring+2*Control::labelHeight};
        std::vector<TapeItem> levels,locks,qs,forbids,transposes;
        for(int c=0;c<6;++c){
            const std::string n=std::to_string(c+1);
            levels.push_back(cell(("level"+n).c_str(),S));transposes.push_back(cell(("transpose"+n).c_str(),S));
            locks.push_back(lit(carLock[c],54));qs.push_back(lit(carQ[c],54));forbids.push_back(lit(carForbid[c],62));
        }
        forbids.push_back(lit(carClear,52));
        return {
            {"",{cell("nudge_odds",M),lit(carRotCCW,72),ringItem,lit(carRotCW,72),cell("nudge_evens",M)}},
            {"",{cell("spread",L),cell("morph",L),cell("res",L)}},
            {"Levels",levels},{"Locks",locks},{"Q-locks",qs},{"Forbidden notes",forbids},
            {"Scale and bank",{lit(carScaleDown,64),lit(carScaleUp,64),cell("bank",S),cell("filter",S)}},
            {"Env out and switches",{cell("env",S),cell("pre_post",S),cell("odds_mode",S),cell("evens_mode",S),cell("scale_rotation",S),cell("cv_slew",S)}},
            {"Transpose (semitones)",transposes}};
    }
    void tickCarillon(){
        if(!isCarillon())return;
        std::array<int,6> st{};int forbidden=int(std::lround(tapeValue("forbidden")));
        if(carControls)for(int c=0;c<6;++c)st[size_t(c)]=carControls->display[size_t(c)].load(std::memory_order_relaxed);   // the mask is the control's value
        else{const int pos=int(std::lround(tapeValue("position"))),scale=int(std::lround(tapeValue("scale"))),bank=int(std::lround(tapeValue("bank")));
             for(int c=0;c<6;++c)st[size_t(c)]=((c+5+pos)%20)|(scale<<5)|(bank<<9)|(tapeValue(("lock"+std::to_string(c+1)).c_str())>=.5f?1<<14:0);}
        bool dirty=st!=carRing.state||forbidden!=carRing.forbidden;
        carRing.state=st;carRing.forbidden=forbidden;carRing.legendColour=panelInk(current);
        for(int c=0;c<6;++c){
            const int s=st[size_t(c)],note=s&31;
            const float lock=(s>>14)&1?1.f:0.f,q=tapeValue(("qlock"+std::to_string(c+1)).c_str())>=.5f?1.f:0.f,fb=note<20&&(forbidden&(1<<note))?1.f:0.f;
            const float env=float((s>>27)&15)/15.f;const Colour colour=CarillonRing::channelColour(c);
            if(carLock[c].glow!=lock||carLock[c].ledLevel!=env){carLock[c].glow=lock;carLock[c].led=colour;carLock[c].ledLevel=env;carLock[c].repaint();}
            if(carQ[c].glow!=q){carQ[c].glow=q;carQ[c].repaint();}
            if(carForbid[c].glow!=fb){carForbid[c].glow=fb;carForbid[c].repaint();}
        }
        if(dirty)carRing.repaint();
    }
    std::vector<std::pair<String,std::vector<TapeItem>>> customRows() const {return isCarillon()?carillonRows():isWeft()?weftRows():isAether()?aetherRows():isClouds()?cloudsRows():isHalo()?haloRows():tapeRows();}
    // ui.cc: green, yellow (both) and red lights; the hidden models pulse.
    static Colour haloColour(int step){const Colour c[3]={Colour(0xff58d46a),Colour(0xffe8c040),Colour(0xffe8503c)};return c[std::clamp(step,0,2)];}
    void tickHalo(){
        if(!isHalo())return;
        const int voices=1+int(std::lround(tapeValue("polyphony")));
        const int model=int(std::lround(tapeValue("model")));
        const bool strings=tapeValue("string_synth")>=.5f;
        static const char* models[6]={"MODAL","SYMPATHETIC","INHARMONIC","FM VOICE","QUANTISED","STRING + REVERB"};
        static const char* effects[6]={"FORMANT","CHORUS","REVERB","FORMANT 2","ENSEMBLE","REVERB 2"};
        const String polyLegend="POLYPHONY: "+String(voices);
        const String modelLegend=String(strings?"STRINGS: ":"")+(strings?effects:models)[std::clamp(model,0,5)];
        const float pulse=model>=3?.55f+.45f*std::sin(float(Time::getMillisecondCounter())*.006f):1.f;
        const float strum=haloControls?haloControls->meters[kHaloStrum].load(std::memory_order_relaxed):0.f;
        const Colour polyLed=haloColour(voices==1?0:voices<4?1:2),modelLed=haloColour(model%3);
        const bool changed=polyButton.legend!=polyLegend||modelButton.legend!=modelLegend||polyButton.led!=polyLed||modelButton.led!=modelLed
            ||std::abs(modelButton.ledLevel-pulse)>.02f||std::abs(modelButton.glow-strum)>.02f;
        polyButton.legend=polyLegend;modelButton.legend=modelLegend;polyButton.led=polyLed;modelButton.led=modelLed;
        polyButton.ledLevel=1;modelButton.ledLevel=pulse;modelButton.glow=strum;
        if(changed){polyButton.repaint();modelButton.repaint();}
    }
    Rectangle<int> tapeContentSize() const {
        int width=0,height=0;
        for(const auto& [legend,items]:customRows()){
            int w=0,h=0;for(const auto& item:items){w+=item.w+gap;h=std::max(h,item.h);}
            width=std::max(width,w-gap);height+=(legend.isEmpty()?0:legendHeight)+h+gap;
        }
        return {0,0,width,height-gap};
    }
    void layoutTape(int inner){
        int y=content.getY();
        for(const auto& [legend,items]:customRows()){
            if(legend.isNotEmpty())y+=legendHeight;
            int h=0;for(const auto& item:items)h=std::max(h,item.h);
            FlexBox row;row.justifyContent=FlexBox::JustifyContent::spaceAround;row.alignItems=FlexBox::AlignItems::center;
            for(const auto& item:items){item.c->setVisible(true);row.items.add(FlexItem(*item.c).withWidth(float(item.w)).withHeight(float(item.h)));}
            row.performLayout(Rectangle<int>(pad,y,inner,h).toFloat());
            y+=h+gap;
        }
    }
    // Request 216: the recording, the scan point with its spray range, the grain window and the latest grain.
    void paintGrainWave(Graphics& g){
        const auto wave=waveArea.toFloat();g.setColour(Colour(0xff15181a));g.fillRoundedRectangle(wave,3);
        if(!sample){g.setColour(paper.withAlpha(.6f));g.setFont(font(text::label));g.drawText(samplePath.empty()?"LOAD OR DROP A WAV":"CONNECT TO LOAD THE RECORDING",waveArea,Justification::centred);return;}
        const auto accent=Colour(0xffc6b4dc);const float mid=wave.getCentreY(),half=wave.getHeight()*.42f;
        const double seconds=double(sample->mono.size())/sample->rate;
        auto value=[&](const char* id,float fallback){auto* c=control(id);return c?float(c->slider.getValue()):fallback;};
        const bool playing=grainControls&&grainShown[2]>0;
        const float scan=playing?grainShown[0]:value("position",.3f);
        const float spray=float(grainSpraySeconds(value("spray",.15f))/seconds),size=float(value("size",.12f)/seconds);
        auto x=[&](float at){return wave.getX()+(at-std::floor(at))*wave.getWidth();};
        g.setColour(accent.withAlpha(.14f));
        for(float s0:{scan-spray,scan-spray+1.f,scan-spray-1.f}){const float a=std::max(wave.getX(),wave.getX()+s0*wave.getWidth()),b=std::min(wave.getRight(),wave.getX()+(s0+2*spray+size)*wave.getWidth());if(b>a)g.fillRect(a,wave.getY(),b-a,wave.getHeight());}
        g.setColour(accent.withAlpha(.85f));
        for(size_t i=0;i<sample->peaks.size();++i){const float px=wave.getX()+(float(i)+.5f)*wave.getWidth()/128.f,amplitude=std::min(1.f,sample->peaks[i]/std::max(.001f,sample->strikePeak))*half;g.drawLine(px,mid-amplitude,px,mid+amplitude,1.2f);}
        // The grain window from the scan point, drawn at the recording's own speed.
        Path window;const float wx=x(scan),ww=std::max(2.f,size*wave.getWidth());
        for(int i=0;i<=24;++i){const float t=float(i)/24.f,y=wave.getBottom()-2-(wave.getHeight()-6)*(.5f-.5f*std::cos(6.2831853f*t));if(i==0)window.startNewSubPath(wx,y);else window.lineTo(std::min(wave.getRight(),wx+t*ww),y);}
        g.setColour(Colour(0xffe6b450).withAlpha(.8f));g.strokePath(window,PathStrokeType(1.3f));
        g.setColour(teal);g.drawLine(wx,wave.getY(),wx,wave.getBottom(),1.6f);
        if(playing){g.setColour(Colours::white.withAlpha(std::clamp(grainShown[2],.25f,1.f)));g.fillEllipse(Rectangle<float>(6,6).withCentre({x(grainShown[1]),mid}));}
        g.setColour(paper.withAlpha(.6f));g.setFont(font(10.5f));
        g.drawText(String(seconds,1)+" s  "+(sample->left.empty()?"mono":"stereo"),wave.reduced(5,2).toNearestInt(),Justification::bottomRight);
    }
    void paintTapeLegends(Graphics& g,Colour ink2){
        int y=content.getY();
        for(const auto& [legend,items]:customRows()){
            int h=0;for(const auto& item:items)h=std::max(h,item.h);
            if(legend.isNotEmpty()){
                const String title=legend.toUpperCase();
                g.setFont(font(text::header));g.setColour(ink2);g.drawText(title,pad+2,y,getWidth()-2*pad,legendHeight,Justification::centredLeft);
                const int x=pad+10+int(std::ceil(GlyphArrangement::getStringWidth(font(text::header),title)));
                g.setColour(ink2.withAlpha(.36f));g.drawHorizontalLine(y+legendHeight/2,float(x),float(getWidth()-pad));
                y+=legendHeight;
            }
            y+=h+gap;
        }
    }
    // Lights: the original's quality colours (ui.cc media_palette_), assignment lamps, input level.
    static Colour qualityColour(int q){const Colour c[4]={Colour(0xffc0c0d0),Colour(0xff00d8a8),Colour(0xffff9000),Colour(0xffe0407a)};return c[std::clamp(q,0,3)];}
    void tickTape(){
        if(!isTape())return;
        const auto meter=[&](int i){return tapeControls?tapeControls->meters[size_t(i)].load(std::memory_order_relaxed):0.f;};
        const float freezeGlow=tapeValue("freeze")>=.5f?1.f:0.f;
        const bool latched=tapeValue("seed_latch")>=.5f;
        const float seedGlow=seedHeld||meter(kTapeSeedActivity)>0?1.f:latched?.45f+.3f*std::sin(float(Time::getMillisecondCounter())*.004f):0.f;
        const int q=int(std::lround(tapeValue("quality")));
        const float reserve=tapeControls?std::max(.25f,meter(kTapeReserve)):1.f;
        static const char* modes[4]={"BRIGHT DIGITAL","COLD DIGITAL","SUNNY TAPE","SCORCHED CASSETTE"};
        const String mode=modes[std::clamp(q,0,3)];
        bool changed=std::abs(freezeButton.glow-freezeGlow)>.01f||std::abs(seedButton.glow-seedGlow)>.01f||qualityButton.led!=qualityColour(q)
            ||std::abs(qualityButton.ledLevel-reserve)>.01f||qualityButton.legend!=mode;
        freezeButton.glow=freezeGlow;seedButton.glow=seedGlow;qualityButton.led=qualityColour(q);qualityButton.ledLevel=reserve;qualityButton.legend=mode;
        const int a=int(std::lround(tapeValue("assign")));
        const String assignLegend=String("ASSIGN: ")+(a==0?"FB":a==1?"MIX":a==2?"REV":"CUSTOM");
        changed|=assignButton.legend!=assignLegend;assignButton.legend=assignLegend;
        if(changed){freezeButton.repaint();seedButton.repaint();qualityButton.repaint();assignButton.repaint();}
        const float input=meter(kTapeInputLevel);const bool synth=meter(kTapeSynthMode)>.5f;
        const float lamps=float(a)*10+tapeValue("assign_fb")+2*tapeValue("assign_dw")+4*tapeValue("assign_rv");
        if(std::abs(input-inputLight)>.02f||synth!=synthLight||lamps!=lampState){inputLight=input;synthLight=synth;lampState=lamps;repaint();}
    }
    void paintTapeLights(Graphics& g){
        const int a=int(std::lround(tapeValue("assign")));
        const char* mix[3]={"feedback","dry_wet","reverb"};const char* amount[3]={"assign_fb","assign_dw","assign_rv"};
        const Colour colour[3]={Colour(0xff2fb6e8),Colour(0xfff2c230),Colour(0xffe8455c)};
        for(int i=0;i<3;++i)if(auto* c=control(mix[i])){
            const float level=a==3?tapeValue(amount[i]):a==i?1.f:0.f;
            const auto light=Rectangle<float>(float(c->getX()+2),float(c->getY()+Control::labelHeight+2),8,8);
            g.setColour(Colour(0xff26282a));g.fillEllipse(light.expanded(1.5f));
            g.setColour(colour[i].withMultipliedBrightness(.2f+.8f*level));g.fillEllipse(light);
        }
        Jack* left=nullptr;Jack* right=nullptr;
        for(auto& j:jacks){if(j->port.id=="in_l")left=j.get();if(j->port.id=="in_r")right=j.get();}
        if(left&&right){
            const float x=.5f*(left->getBounds().getRight()+right->getX()),y=float(left->getY()+left->socket().y);
            const auto light=Rectangle<float>(x-4,y-4,8,8);
            g.setColour(Colour(0xff26282a));g.fillEllipse(light.expanded(1.5f));
            g.setColour(Colour(0xff7be08a).withMultipliedBrightness(.2f+.8f*inputLight));g.fillEllipse(light);
        }
    }
    void mouseDown(const MouseEvent& e) override {
        // These controls already target their own instance. Selecting a card here can
        // scroll it under the pointer between a button's down and up events.
        if(e.eventComponent==&rollButton || e.eventComponent==&rollLockButton || e.eventComponent==&bypassButton)return;
        if(activated && !dynamic_cast<Jack*>(e.eventComponent))activated();
        if(e.mods.isPopupMenu()&&e.eventComponent==this&&rowMenu)rowMenu();   // right-click on the card body or header
    }
    bool isInterestedInFileDrag(const StringArray& files) override {return (current=="sample.player"||current=="sample.grain")&&files.size()==1&&files[0].endsWithIgnoreCase(".wav");}
    void filesDropped(const StringArray& files,int,int) override {
        if(!isInterestedInFileDrag(files))return;
        // Loading can replace this panel. Dispatch after the drag callback returns.
        auto callback=sampleDropped;auto file=File(files[0]);MessageManager::callAsync([safe=SafePointer<ModulePanel>(this),callback,file]{if(safe&&callback)callback(file);});
    }
    void setSample(const std::string& path,SamplePtr data){samplePath=path;sample=std::move(data);
        const String name=path.empty()?"Drop a WAV here":path=="builtin:click"?"Built-in percussive click":path=="builtin:vowels"?"Built-in vowels":File(String(path)).getFileName();
        strokeRole.setText(sample?"Suggested: "+String(sample->strike.role):String(),dontSendNotification);
        if(sample){
            const auto& profile=sample->strike;
            String details=String(profile.character);
            if(profile.durationMs>0)details+="\nAttack to peak "+String(profile.attackMs,0)+" ms / active span "+String(profile.durationMs,0)+" ms";
            if(profile.bodyHz>0)details+="\nEstimated ringing body "+String(profile.bodyHz,0)+" Hz";
            strokeRole.setTooltip(details);
        }else strokeRole.setTooltip({});
        sampleName.setText(name,dontSendNotification);sampleName.setTooltip(String(path)+(sample?"\n"+String(sample->mono.size()/sample->rate,2)+" s / "+String(sample->sourceChannels)+(sample->left.empty()?String(" channel(s) to mono"):String(" channels kept in stereo"))+"\nWAV files stay external to the saved patch.":"\nSample loads when this module is connected."));repaint();
    }
    std::string selected() const {int i=choice.getSelectedId()-1;return i>=0&&i<int(types.size())?types[size_t(i)]:types.front();}
    void select(const std::string& type) {auto it=std::find(types.begin(),types.end(),type);if(it==types.end())throw std::invalid_argument("Wrong module family: "+type);choice.setSelectedId(int(it-types.begin())+1,dontSendNotification);}
    void show(const std::string& type,Values& state,std::shared_ptr<Controls> controls,std::function<void(const std::string&,float)> changed={}) {
        spansControls=type=="mod.segments"?controls:nullptr;spansLights=0;spansConfig=-1;
        memoryStrip.reset();
        if(type=="seq.memory"){memoryStrip=std::make_unique<optiui::MemoryStrip>(controls,changed);addAndMakeVisible(*memoryStrip);}
        current=type;plate=faceplate(type);family=panel(type).family;routed=bool(controls);select(type);sequence.reset();performance.reset();drum.reset();referenceSequence.reset();knobs.clear();jacks.clear();look.markings=panelInk(type);
        sampleButton.setVisible(type=="sample.player"||type=="sample.grain");sampleName.setVisible(type=="sample.player"||type=="sample.grain");strokeRole.setVisible(type=="sample.player");
        grainControls=type=="sample.grain"?controls:nullptr;grainShown={-1,-1,-1};
        for(auto* b:{&freezeButton,&seedButton,&qualityButton,&assignButton}){b->setVisible(type=="fx.granular_tape");b->legendColour=panelInk(type);}
        tapeControls=type=="fx.granular_tape"?controls:nullptr;seedHeld=false;
        for(auto* b:{&polyButton,&modelButton}){b->setVisible(type=="resonator.physical");b->legendColour=panelInk(type);}
        haloControls=type=="resonator.physical"?controls:nullptr;modelDown=false;
        for(auto* b:{&cloudFreeze,&blendButton}){b->setVisible(type=="fx.granular_texture");b->legendColour=panelInk(type);}
        cloudControls=type=="fx.granular_texture"?controls:nullptr;blendDown=false;cloudLevel=-1;
        for(auto* b:{&weftLeft,&weftRight}){b->setVisible(type=="osc.macro");b->legendColour=panelInk(type);}
        weftLadder.setVisible(type=="osc.macro");weftControls=type=="osc.macro"?controls:nullptr;weftRange=-1;
        playButton.setVisible(type=="resonator.modal_synth");playButton.legendColour=panelInk(type);
        aetherControls=type=="resonator.modal_synth"?controls:nullptr;playDown=false;exciterLight=resonatorLight=-1;
        for(auto* b:carillonButtons()){b->setVisible(type=="resonator.carillon");b->legendColour=panelInk(type);}
        carRing.setVisible(type=="resonator.carillon");carControls=type=="resonator.carillon"?controls:nullptr;
        mixMeter.setVisible(isMeteredMix());mixMeter.bind(isMeteredMix()?controls:nullptr,type=="utility.stereo_mix");
        saveArp.setVisible(type=="seq.chord_arp");
        const bool spectral=type=="spectral.engine";section.setVisible(spectral);presetButton.setVisible(spectral);presetName.setVisible(spectral);more.setVisible(spectral);subpage=0;
        const auto& d=panel(type);
        for(size_t i=0;i<d.parameters.size();++i){auto p=d.parameters[i];auto& saved=state[type];if(!saved.count(p.id))saved[p.id]=p.initial;
            if(isSequencer(type)||type=="seq.performance"||type=="drum.machine"||isReferenceSequencer(type))continue;
            auto knobControl=std::make_unique<Control>(p,saved[p.id],[&,controls,i,type,id=p.id,changed](float v){state[type][id]=v;if(controls)controls->values[i].store(v,std::memory_order_relaxed);if(changed)changed(id,v);},look,panelInk(type),type=="mod.segments" && p.id.rfind("slider",0)==0,family=="filter"&&type.rfind("spectral.",0)==0&&p.id=="env_octaves");
            customiseControl(type,*knobControl,true);
            if(type=="mod.segments"){
                if(p.id.rfind("type",0)==0)knobControl->makeSegmentChoice();
                if(p.id.rfind("slider",0)==0)knobControl->slider.getProperties().set("segmentFader",true);
                if(knobControl->isSwitch){
                    knobControl->toggle.setButtonText("Loop");
                    knobControl->toggle.setTitle(p.label);
                }
            }
            addAndMakeVisible(*knobControl);knobs.push_back(std::move(knobControl));}
        if(isTape()){
            for(const char* hidden:{"freeze","seed","quality","assign"})if(auto* c=control(hidden))c->setVisible(false);
            // Turning a custom amount selects the custom destination, as holding Assign does on the hardware.
            for(const char* custom:{"assign_fb","assign_dw","assign_rv"})if(auto* c=control(custom)){
                auto previous=c->slider.onValueChange;
                c->slider.onValueChange=[this,previous]{if(previous)previous();if(int(std::lround(tapeValue("assign")))!=3)setTapeValue("assign",3);};
            }
            tickTape();
        }
        if(isHalo()){
            for(const char* hidden:{"polyphony","model"})if(auto* c=control(hidden))c->setVisible(false);
            tickHalo();
        }
        if(isClouds()){
            for(const char* hidden:{"freeze","blend_target"})if(auto* c=control(hidden))c->setVisible(false);
            tickClouds();
        }
        if(isWeft()){
            if(auto* c=control("model"))c->setVisible(false);
            if(auto* c=control("frequency"))c->slider.textFromValueFunction=[this](double v){
                const int range=std::clamp(int(std::lround(tapeValue("range"))),0,10);
                const float note=macroOscillatorNote(float(v),range,tapeValue("root"));
                if(range==0){const float hz=440.f*std::exp2((note-69.f)/12.f);return String(hz,hz<1?3:2)+" Hz";}
                return noteText(note);};
            tickWeft();
        }
        if(isAether()){
            if(auto* c=control("play"))c->setVisible(false);
            tickAether();
        }
        if(isCarillon()){
            for(const char* hidden:kCarillonHidden)if(auto* c=control(hidden))c->setVisible(false);
            tickCarillon();
        }
        if(isReferenceSequencer(type)){referenceSequence=std::make_unique<optiui::ReferenceSequenceLauncher>(type,state[type],controls);referenceSequence->parameterChanged=changed;addAndMakeVisible(*referenceSequence);}
        if(type=="seq.performance"){performance=std::make_unique<optiui::PerformanceLauncher>(controls,state[type]);performance->parameterChanged=changed;addAndMakeVisible(*performance);}
        if(type=="drum.machine"){drum=std::make_unique<optiui::DrumLauncher>(controls,state[type]);drum->parameterChanged=changed;addAndMakeVisible(*drum);}
        if(isSequencer(type)){
            sequence=std::make_unique<optiui::SequencerEditor>(type,state[type],controls,[&,type,controls,changed](const std::string& id,float v){
                state[type][id]=v;const auto& ps=panel(type).parameters;
                for(size_t i=0;i<ps.size();++i)if(ps[i].id==id&&controls)controls->values[i].store(v);
                if(changed)changed(id,v);
            });addAndMakeVisible(*sequence);
        }
        if(spectral){
            pages.clear();section.clear(dontSendNotification);
            auto page=[&](const String& name,int first,int count){std::vector<int> indices;for(int i=0;i<count;++i)indices.push_back(first+i);pages.push_back(std::move(indices));section.addItem(name,int(pages.size()));};
            pages.push_back({partials::kLiveMain,partials::kLiveControls,48,49,50,51,52});section.addItem("Main / clock / LFO rates",1);
            for(int o=0;o<4;++o)page("Oscillator "+String(o+1)+" / filter",o*12,12);
            for(int e=0;e<12;++e)page(e<4?"Amp envelope "+String(e+1):e<8?"Cutoff envelope "+String(e-3):e<11?"Mod envelope "+String(e-7):"Main envelope",60+e*9,9);
            for(int i=0;i<3;++i)page("Internal matrix depths "+String(i*8+1)+"-"+String(i*8+8),168+i*8,8);
            for(int slot=0;slot<6;++slot)page("FX "+String(slot+1),54+slot,1);
            section.setSelectedId(1,dontSendNotification);
        }
        for(const auto& t:moduleRegistry())if(t.id==type){
            auto add=[&](Port p,bool output){auto jack=std::make_unique<Jack>(p,output);jack->text=panelInk(type);auto* ptr=jack.get();
                jack->setTooltip(String(instance)+"."+String(p.id)+(output?" / output":" / choose input source"));
                jack->onClick=[this,p,output,ptr]{if(!ptr->pulling&&portClicked)portClicked(p,output,ptr);};addAndMakeVisible(*jack);jacks.push_back(std::move(jack));};
            for(const auto& p:t.inputs)add(p,false);for(const auto& p:t.outputs)add(p,true);}
        menuButton.setVisible(bool(rowMenu));rollButton.setVisible(bool(rollButton.onClick));rollLockButton.setVisible(bool(rollLockButton.onClick));bypassButton.setVisible(bool(bypassButton.onClick));
        spectralTextWidth=0;if(spectral)for(const auto& k:knobs)spectralTextWidth=std::max(spectralTextWidth,k->textWidth());
        tickSpans();resized();repaint();
    }
    void setSpectral(SpectralPtr state,const GraphSpec& graph){
        if(current!="spectral.engine"||!state)return;
        presetName.setText(state->patch.name,dontSendNotification);
        presetName.setTooltip("Whole preset embedded in rack. Modulation sockets follow the newest active Spectral voice, including release.");
        for(int slot=0;slot<6;++slot){auto& page=pages[size_t(20+slot)];page={54+slot};
            for(int f=0;f<partials::kEffectControls;++f)if(partials::effectControlSpecs[f].type==state->patch.fx[slot].type)page.push_back(192+slot*partials::kEffectControls+f);
        }
        for(size_t i=0;i<knobs.size();++i)if(i<partials::kLiveControls){
            bool active=spectralParameterActive(state->patch,int(i));
            if(i>=48&&i<53&&state->patch.lfo[i-48].syncBeats==0){
                const auto port="lfo"+std::to_string(i-47);
                for(const auto& route:graph.modulations)if(route.source.node==instance&&route.source.port==port)active=true;
                for(const auto& route:graph.connections)if(route.source.node==instance&&route.source.port==port)active=true;
            }
            knobs[i]->setAlpha(active?1.f:.45f);
        }
        resized();
    }
    // Movement on a parameter opens its anchored editor; liveOffset feeds the knob's effective-value tick.
    std::function<void(const std::string&,const std::string&)> openMovement;
    std::function<std::optional<MovementSample>(const MovementLink&)> movementOffset;
    void bindMovement(const GraphSpec& graph){
        for(auto& k:knobs){
            k->movementClicked=[this](Control& c){if(openMovement)openMovement(instance,c.param.id);};
            k->liveOffset=movementOffset;k->bindMovement(current,instance,graph);
        }
    }
    void tickMovement(){tickSpans();
        if(memoryStrip)memoryStrip->repaint();for(auto& k:knobs)k->tickMovement();tickTape();tickHalo();tickClouds();tickWeft();tickAether();tickCarillon();tickGrains();}
    // Request 216: the grain sampler's waveform follows the scan point, the latest grain and the voice level.
    void tickGrains(){
        if(current!="sample.grain"||!grainControls)return;
        const std::array<float,3> now{grainControls->meters[kGrainScan].load(std::memory_order_relaxed),grainControls->meters[kGrainLastStart].load(std::memory_order_relaxed),
                                      grainControls->meters[kGrainEnvelope].load(std::memory_order_relaxed)};
        if(std::abs(now[0]-grainShown[0])>.001f||std::abs(now[1]-grainShown[1])>.001f||std::abs(now[2]-grainShown[2])>.01f){grainShown=now;repaint(waveArea.expanded(2));}
    }
    std::shared_ptr<Controls> grainControls;std::array<float,3> grainShown{-1,-1,-1};
    void paintOverChildren(Graphics& g) override {if(isTape())paintTapeLights(g);if(isClouds())paintCloudLights(g);if(isAether())paintAetherLights(g);}
    void setConnections(const GraphSpec& graph) {
        bindMovement(graph);
        if(current=="analog.filter")if(auto* fm=control("fm_depth"))fm->showFilterFmSource(graph,instance);
        for(auto& j:jacks){j->connected=false;String links;
            for(const auto& c:graph.connections){const auto& e=j->output?c.source:c.destination;if(e.node==instance&&e.port==j->port.id){j->connected=true;const auto& other=j->output?c.destination:c.source;links+="\n"+String(other.node)+"."+String(other.port);}}
            if(j->output)for(const auto& c:graph.modulations)if(c.source.node==instance&&c.source.port==j->port.id){j->connected=true;links+="\nModulates "+String(c.destination.node)+"."+String(c.destination.port);}
            if(j->output)for(const auto& e:graph.outputs)if(e.node==instance&&e.port==j->port.id){j->connected=true;links+="\nInstrument output";}
            j->setTooltip(String(instance)+"."+String(j->port.id)+(j->output?" / output":" / input")+(links.isEmpty()?"\nNot connected":links)+(j->cableDrag?"\nDrag a patched input to move its cable; drop on empty rack space to unplug. Click for routing.":"\nClick to patch"));j->repaint();}
    }
    bool sequencerWindowOpen() const {
        return (referenceSequence && referenceSequence->isEditorOpen())
            || (performance && performance->isEditorOpen()) || (sequence && sequence->isEditorOpen())
            || (drum && drum->isEditorOpen());
    }
    void openSequencerWindow() {
        if (referenceSequence) referenceSequence->openEditor();
        else if (performance) performance->openEditor();
        else if (sequence) sequence->openPerformanceEditor();
        else if (drum) drum->openEditor();
    }
    bool isStepSequencer() const {return referenceSequence||performance||sequence;}   // request 232: the header's sequencer shortcut
    void setValue(const std::string& id,float value){if(drum){drum->setValue(id,value);return;}if(referenceSequence){referenceSequence->setValue(id,value);return;}if(performance){performance->setValue(id,value);return;}if(sequence){sequence->setValue(id,value);return;}const auto& ps=panel(current).parameters;for(size_t i=0;i<ps.size();++i)if(ps[i].id==id)knobs[i]->setValue(value);if(current=="sample.player")repaint();}
    // Cell size follows density, but never below what the label and value text need.
    int spectralTextWidth=0;   // widest label/value over all paged Spectral controls, measured once in show()
    int cellWidth() const {return current=="spectral.engine"?std::max(knob+12,spectralTextWidth+6):std::max(knob+12,64);}   // Spectral: one width for every page
    // Each grid column is as wide as the widest text in it (labels, values, choices), so text never clips
    // and narrow columns stay narrow.
    std::vector<int> columnWidths(const std::vector<std::vector<Control*>>& rows) const {
        std::vector<int> widths;
        for(const auto& r:rows){if(widths.size()<r.size())widths.resize(r.size(),cellWidth());
            for(size_t c=0;c<r.size();++c)if(r[c]&&current!="spectral.engine")widths[c]=std::max(widths[c],r[c]->textWidth()+6);}
        return widths;
    }
    std::vector<std::vector<Control*>> gridRows() const {
        if(current=="sample.player")return {{control("transpose"),control("root_note"),control("level")},{control("start"),control("end")}};
        if(current=="sample.grain")return {{control("position"),control("scan"),control("size"),control("density"),control("shape")},
                                           {control("spray"),control("pitch"),control("pitch_spray"),control("reverse"),control("spread")},
                                           {control("mode"),control("root_note"),control("attack"),control("release"),control("level")}};
        std::vector<std::vector<Control*>> rows;for(const auto& r:controlRows(current)){rows.emplace_back();for(const auto& id:r)rows.back().push_back(control(id));}
        return rows;
    }
    static int total(const std::vector<int>& widths){int w=0;for(int x:widths)w+=x;return w+std::max(0,int(widths.size())-1)*gap;}
    int cellHeight() const {return knob+Control::labelHeight+Control::valueHeight;}
    bool editorContent() const {return sequence||performance||referenceSequence||drum;}
    Control* control(const std::string& id) const {const auto& ps=panel(current).parameters;for(size_t i=0;i<ps.size()&&i<knobs.size();++i)if(ps[i].id==id)return knobs[i].get();return nullptr;}
    Rectangle<int> contentSize() const {
        if(current=="mod.segments")
            return {0,0,6*102,spansBand+4+spansMode+7+spansFaderHeight()+5+spansKnobHeight()+3+spansLoop};
        if(hasCustomFace())return tapeContentSize();
        const int cw=cellWidth(),ch=cellHeight();
        if(plate){
            int width=0,height=0;
            for(const auto& row:*plate){
                int rowWidth=0;
                for(const auto& id:row.parameters)rowWidth+=faceCellWidth(id,row)+gap;
                width=std::max(width,rowWidth-gap);height+=faceRowHeight(row)+gap;
            }
            return {0,0,std::max(width,memoryStrip?350:0),height-gap+(memoryStrip?85:0)};
        }
        if(editorContent())return {0,0,panelWidth(current)-2*pad,300};   // sequencer editors keep their own layouts
        if(current=="spectral.engine")return {0,0,3*cw+2*gap,28+gap+28+gap+2*ch+gap};
        if(current=="sample.player")return {0,0,std::max(total(columnWidths(gridRows())),3*cw+2*gap),26+gap+36+gap+44+gap+2*ch+gap};
        if(current=="sample.grain")return {0,0,std::max(total(columnWidths(gridRows())),5*cw+4*gap),26+gap+18+gap+72+gap+3*ch+2*gap};
        if(knobs.empty())return {0,0,150,48};
        const auto rows=gridRows();
        if(isMeteredMix())return {0,0,total(columnWidths(rows))+gap+176,std::max(80,int(rows.size())*ch+int(rows.size()-1)*gap)};
        return {0,0,total(columnWidths(rows)),int(rows.size())*ch+int(rows.size()-1)*gap+(current=="seq.chord_arp"?32:0)};
    }
    int innerWidth() const {return std::max({contentSize().getWidth(),156,std::min(int(jacks.size()),current=="spectral.engine"?10:8)*Jack::size});}
    struct JackBank { int inputs, inputColumns, outputColumns, rows; };
    JackBank jackBank(int inner) const {
        if(current=="mod.segments")return {12,6,6,3};
        const int count=int(jacks.size());
        const int ins=int(std::count_if(jacks.begin(),jacks.end(),[](const auto& j){return !j->output;}));
        const int outs=count-ins,slots=std::max(2,inner/Jack::size);
        const int left=outs==0?slots:ins==0?0:std::clamp((slots*ins+count/2)/count,1,slots-1);
        const int right=slots-left;
        return {ins,left,right,std::max(ins?(ins+left-1)/left:0,outs?(outs+right-1)/right:0)};
    }
    int jackRows(int inner) const {return jackBank(inner).rows;}
    static constexpr int cableLane=12, jackPitch=Jack::size+cableLane;
    Rectangle<int> naturalSize() const {
        const int inner=innerWidth();
        return {0,0,inner+2*pad,headerHeight+cableLane+jackRows(inner)*jackPitch+gap+4+contentSize().getHeight()+gap+footerHeight+4};
    }
    void paint(Graphics& g) override {
        if(current.empty())return;auto r=getLocalBounds().toFloat();const auto ink2=panelInk(current);
        g.setColour(panelColour(current));g.fillRoundedRectangle(r,3);g.setColour(highlighted?Colour(0xfff0c76c):ink2.withAlpha(.6f));g.drawRoundedRectangle(r.reduced(1),3,highlighted?2:1);
        g.setColour(optiui::familyColour(optiui::moduleFamily(current)));g.fillRect(3,5,4,15);
        g.setFont(font(text::header));g.setColour(ink2);g.drawText(String(instance).toUpperCase()+"  /  "+String(family).toUpperCase(),pad,4,getWidth()-2*pad-(bypassButton.isVisible()?64:14),15,Justification::centredLeft,true);
        g.setColour(routed?Colour(0xffcbe0a8):Colour(0xff7b7b70));g.fillEllipse(float(getWidth()-pad-6),8,6,6);
        g.setColour(ink2.withAlpha(.35f));g.drawHorizontalLine(dividerY,float(pad),float(getWidth()-pad));
        if(plate && !spansStrip()){
            int y=content.getY();
            for(const auto& row:*plate){
                const String title=String(row.legend).toUpperCase();
                g.setFont(font(text::header));g.setColour(ink2);g.drawText(title,pad+2,y,getWidth()-2*pad,legendHeight,Justification::centredLeft);
                const int x=pad+10+int(std::ceil(GlyphArrangement::getStringWidth(font(text::header),title)));
                g.setColour(ink2.withAlpha(.36f));g.drawHorizontalLine(y+legendHeight/2,float(x),float(getWidth()-pad));
                y+=faceRowHeight(row)+gap;
            }
        }
        if(spansStrip())paintSpansGroups(g,ink2);
        if(hasCustomFace())paintTapeLegends(g,ink2);
        if(current=="sample.grain")paintGrainWave(g);
        if(current=="sample.player"){
            const auto wave=waveArea.toFloat();g.setColour(ink);g.fillRoundedRectangle(wave,2);
            if(sample&&knobs.size()>3){const float start=float(knobs[2]->slider.getValue()),end=float(knobs[3]->slider.getValue());const float mid=wave.getCentreY(),half=wave.getHeight()*.45f;
                g.setColour(Colour(0xffd7ca96).withAlpha(.18f));g.fillRect(wave.withX(wave.getX()+start*wave.getWidth()).withWidth(std::max(0.f,end-start)*wave.getWidth()));
                g.setColour(Colour(0xffd7ca96));for(size_t i=0;i<sample->peaks.size();++i){float x=wave.getX()+(i+.5f)*wave.getWidth()/128,amplitude=std::min(1.f,sample->peaks[i])*half;g.drawLine(x,mid-amplitude,x,mid+amplitude,1);}
                g.setColour(teal);g.drawVerticalLine(int(wave.getX()+start*wave.getWidth()),wave.getY(),wave.getBottom());g.drawVerticalLine(int(wave.getX()+end*wave.getWidth()),wave.getY(),wave.getBottom());
            }else{g.setColour(paper.withAlpha(.6f));g.setFont(font(text::label));g.drawText(samplePath.empty()?"LOAD OR DROP A WAV":"CONNECT TO LOAD SAMPLE",waveArea,Justification::centred);}
        }
        if(knobs.empty()&&!editorContent()){g.setColour(ink2);g.setFont(font(13));g.drawFittedText(current=="utility.vca"?"AUDIO x CONTROL":current=="utility.downmix"?"(L + R) / 2":current=="utility.stereo"?"LEFT / RIGHT":"SIGNAL THROUGH",content,Justification::centred,2);}
        g.setColour(ink2.withAlpha(.8f));g.setFont(font(text::footer));
        if(current=="analog.vco"){
            const float y=float(getHeight()-footerHeight-3);
            Control::drawActivityLamp(g,{float(pad),y+4,8,8},true,ink2);
            Control::drawActivityLamp(g,{float(pad+55),y+4,8,8},false,ink2);
            g.setColour(ink2);g.drawText("Ready",pad+12,int(y),42,footerHeight,Justification::centredLeft);
            g.drawText(routed?"Waiting":"Waiting / oscillator unrouted",pad+67,int(y),getWidth()-pad-70,footerHeight,Justification::centredLeft);
            return;
        }
        if(isTape()&&routed&&synthLight){g.drawText("No audio input: wavetable synth mode",pad,getHeight()-footerHeight-3,getWidth()-2*pad,footerHeight,Justification::centred,true);return;}
        g.drawText(routed?panel(current).description:"UNROUTED / connect to activate",pad,getHeight()-footerHeight-3,getWidth()-2*pad,footerHeight,Justification::centred,true);
    }
    void resized() override {
        const int inner=getWidth()-2*pad;
        auto heading=Rectangle<int>(pad,21,inner,24);
        if(menuButton.isVisible()){menuButton.setBounds(heading.removeFromRight(24));heading.removeFromRight(4);}
        if(rollLockButton.isVisible())rollLockButton.setBounds(getWidth()-pad-59,1,21,18);
        if(bypassButton.isVisible())bypassButton.setBounds(getWidth()-pad-36,1,21,18);
        if(rollButton.isVisible()){rollButton.setBounds(heading.removeFromRight(24));heading.removeFromRight(4);}
        choice.setBounds(heading);
        const auto bank=jackBank(inner);
        jackTop=getHeight()-footerHeight-4-gap-bank.rows*jackPitch;
        dividerY=jackTop;
        for(int i=0;i<int(jacks.size());++i){
            if(current=="mod.segments"){
                const int centre=pad+(2*(i%6)+1)*inner/12;
                jacks[size_t(i)]->setBounds(centre-Jack::size/2,jackTop+(i/6)*jackPitch+cableLane,Jack::size,Jack::size);
                continue;
            }
            const bool output=jacks[size_t(i)]->output;
            const int columns=output?bank.outputColumns:bank.inputColumns;
            const int index=output?i-bank.inputs:i;
            const int row=index/columns;
            const int rowCount=output?std::min(columns,int(jacks.size())-bank.inputs-row*columns):0;
            const int start=output?inner-rowCount*Jack::size:0;
            jacks[size_t(i)]->setBounds(pad+start+index%columns*Jack::size,jackTop+row*jackPitch+cableLane,Jack::size,Jack::size);
        }
        const auto size=contentSize();
        content={pad+std::max(0,(inner-size.getWidth())/2),headerHeight+cableLane+4,std::min(inner,size.getWidth()),size.getHeight()};
        if(current.empty())return;
        if(current=="mod.segments"){layoutSpans();return;}
        if(hasCustomFace()){layoutTape(inner);return;}
        if(plate){
            int y=content.getY();
            for(const auto& row:*plate){
                FlexBox controls;controls.justifyContent=FlexBox::JustifyContent::spaceAround;
                for(const auto& id:row.parameters)
                    controls.items.add(FlexItem(*control(id)).withWidth(float(faceCellWidth(id,row))));
                controls.performLayout(Rectangle<int>(pad,y+legendHeight,inner,faceRowHeight(row)-legendHeight).toFloat());
                y+=faceRowHeight(row)+gap;
            }
            if(memoryStrip)memoryStrip->setBounds(pad,y,inner,80);
            return;
        }
        if(referenceSequence){referenceSequence->setBounds(content);return;}
        if(performance){performance->setBounds(content);return;}
        if(drum){drum->setBounds(content);return;}
        if(sequence){sequence->setBounds(content);return;}
        const int ch=cellHeight();
        auto grid=[&](const std::vector<std::vector<Control*>>& rows,Rectangle<int> area){
            Grid g;g.columnGap=g.rowGap=Grid::Px(gap);
            for(int w:columnWidths(rows))g.templateColumns.add(Grid::TrackInfo(Grid::Px(w)));
            for(size_t r=0;r<rows.size();++r)g.templateRows.add(Grid::TrackInfo(Grid::Px(ch)));
            for(size_t r=0;r<rows.size();++r)for(size_t c=0;c<rows[r].size();++c)if(rows[r][c]){rows[r][c]->setVisible(true);g.items.add(GridItem(*rows[r][c]).withArea(int(r)+1,int(c)+1));}
            g.performLayout(area);
        };
        if(current=="spectral.engine"){
            auto area=content;presetButton.setBounds(area.removeFromTop(28).removeFromLeft(area.getWidth()*45/100));
            presetName.setBounds(presetButton.getRight()+gap,content.getY(),content.getRight()-presetButton.getRight()-gap,28);area.removeFromTop(gap);
            auto row=area.removeFromTop(28);more.setBounds(row.removeFromRight(70));row.removeFromRight(gap);section.setBounds(row);area.removeFromTop(gap);
            for(auto& k:knobs)k->setVisible(false);
            const int page=section.getSelectedId()-1;
            if(page>=0&&page<int(pages.size())){
                const auto& visible=pages[size_t(page)];const int parts=std::max(1,(int(visible.size())+5)/6);subpage%=parts;
                more.setEnabled(parts>1);more.setButtonText(String(subpage+1)+" / "+String(parts)+" >");
                std::vector<std::vector<Control*>> rows(2);
                for(int i=0;i<6&&subpage*6+i<int(visible.size());++i)rows[size_t(i/3)].push_back(knobs[size_t(visible[size_t(subpage*6+i)])].get());
                if(rows[1].empty())rows.pop_back();grid(rows,area);
            }
            return;
        }
        if(current=="sample.grain"){
            auto area=content;sampleButton.setBounds(area.removeFromTop(26));
            area.removeFromTop(gap);sampleName.setBounds(area.removeFromTop(18));area.removeFromTop(gap);waveArea=area.removeFromTop(72);area.removeFromTop(gap);
            grid(gridRows(),area);
            return;
        }
        if(current=="sample.player"){
            auto area=content;auto top=area.removeFromTop(26);
            if(auto* loop=control("loop")){const int w=std::min(top.getWidth()/2,loop->textWidth());loop->setBounds(top.removeFromRight(w));top.removeFromRight(gap);}
            sampleButton.setBounds(top);
            area.removeFromTop(gap);sampleName.setBounds(area.removeFromTop(18));strokeRole.setBounds(area.removeFromTop(18));area.removeFromTop(gap);waveArea=area.removeFromTop(44);area.removeFromTop(gap);
            grid(gridRows(),area);
            return;
        }
        auto area=content;
        if(isMeteredMix()){mixMeter.setBounds(area.removeFromRight(176).withSizeKeepingCentre(176,current=="utility.mix"?62:80));area.removeFromRight(gap);}
        if(current=="seq.chord_arp"){saveArp.setBounds(area.removeFromBottom(28));area.removeFromBottom(gap);}
        grid(gridRows(),area);
    }
};
// Request 72: the rack is a JUCE FlexBox. Cards keep their natural size (knob density plus
// fixed, readable text) and wrap into rows; a patch can instead fix its rows by hand.
struct HardwareRack : juce::Component, private AsyncUpdater {
    static constexpr int gap=6,margin=6;
    std::map<std::string,Values> values;
    std::vector<std::unique_ptr<ModulePanel>> modules;
    std::vector<std::vector<std::string>> rows;   // empty: wrap to the window width
    // The cable gutter at the top of each card's shelf. Stacked cards share it.
    std::map<const juce::Component*, int> shelfTops;
    int knob=44;std::function<void(float)> magnified;
    optiui::AddTile addTile;std::function<void(juce::Component*)> addModule;   // request 207
    struct Cable {Jack* source; Jack* destination; Path path;};
    std::vector<Cable> cables;
    Jack* held=nullptr;
    Jack* originalSource=nullptr; // Set when lifting an occupied input.
    Jack* target=nullptr;
    Jack* hovered=nullptr;
    juce::Point<int> looseEnd;
    bool showCables=true;
    struct CableEdit { Endpoint unplug; Connection plug; };
    std::function<void(const CableEdit&)> connect;
    CableEdit pending;
    void clear(){
        cancelPendingUpdate();
        held=originalSource=target=hovered=nullptr;
        cables.clear();shelfTops.clear();modules.clear();values.clear();
    }
    static Colour cableColour(SignalType type){
        if(type==SignalType::Event)return Colour(0xff92b5ed);
        if(type==SignalType::Control)return Colour(0xffe2b275);
        return Colour(0xff85c2be);
    }
    void wireJacks(const GraphSpec& graph){
        using Key=std::pair<std::string,std::string>;
        std::map<Key,Jack*> inputs,outputs;
        for(auto& card:modules)for(auto& j:card->jacks){
            (j->output?outputs:inputs)[{card->instance,j->port.id}]=j.get();
            j->setViewportIgnoreDragFlag(true);
            j->cableHover=[this](Jack* over){hovered=over;repaint();};
            j->cableDrag=[this](Jack& start,juce::Point<int> screen,bool finish){dragCable(start,screen,finish);};
        }
        for(auto& card:modules)card->setConnections(graph);
        for(const auto& c:graph.connections){
            const auto src=outputs.find({c.source.node,c.source.port});
            const auto dst=inputs.find({c.destination.node,c.destination.port});
            if(src!=outputs.end() && dst!=inputs.end())cables.push_back({src->second,dst->second});
        }
        repaint();
    }
    juce::Point<int> socketPosition(Jack& j) const {return getLocalPoint(&j,j.socket());}
    static bool matches(const Jack& a,const Jack& b){
        return a.getParentComponent()!=b.getParentComponent() && a.output!=b.output &&
               a.port.type==b.port.type && a.port.channels==b.port.channels;
    }
    static Endpoint endpoint(Jack& jack){
        return {static_cast<ModulePanel*>(jack.getParentComponent())->instance,jack.port.id};
    }
    void dragCable(Jack& start,juce::Point<int> screen,bool finish){
        auto* view=findParentComponentOfClass<Viewport>();
        const auto inView=view?view->getLocalPoint(nullptr,screen):juce::Point<int>();
        if(view && !finish && view->getLocalBounds().contains(inView))
            view->autoScroll(inView.x,inView.y,24,16);
        looseEnd=getLocalPoint(nullptr,screen);
        auto* component=getComponentAt(looseEnd);
        auto* over=dynamic_cast<Jack*>(component);
        if(!held){
            held=&start;
            for(const auto& c:cables)if(c.destination==held){originalSource=c.source;break;}
        }
        const bool inside=view?Rectangle<int>(0,0,view->getMaximumVisibleWidth(),view->getMaximumVisibleHeight()).contains(inView):getLocalBounds().contains(looseEnd);
        target=inside && over && canDrop(*over)?over:nullptr;
        if(finish){
            const bool unplug=inside && originalSource && (!component || component==this);
            if(target || unplug){
                CableEdit edit{};
                if(originalSource)edit.unplug=endpoint(start);
                if(target){
                    auto& anchor=anchorFor(*target);
                    edit.plug={endpoint(anchor.output?anchor:*target),endpoint(anchor.output?*target:anchor)};
                }
                pending=std::move(edit);
                triggerAsyncUpdate();
            }
            held=originalSource=target=nullptr;
        }
        repaint();
    }
    void handleAsyncUpdate() override {
        const auto route=pending;
        if(connect)connect(route);
    }
    void flushCableEdit(){handleUpdateNowIfNeeded();}
    Jack& anchorFor(const Jack& end) const {return originalSource && !end.output?*originalSource:*held;}
    bool canDrop(const Jack& j) const {
        return &j!=held && &j!=originalSource && matches(anchorFor(j),j);
    }
    // Use a horizontal strip above each jack row. Cross-row connections use the rack margin.
    // Wrapped socket banks first reach their own card edge, then join the common row strip.
    using WirePoint=juce::Point<float>;
    std::vector<WirePoint> approach(Jack& j,float lane) const {
        const auto socket=socketPosition(j).toFloat();
        const auto& card=*j.getParentComponent();
        const float localTrack=card.getY()+j.getY()-ModulePanel::cableLane+lane;
        const auto shelf=shelfTops.find(&card);
        const float shelfY=float(shelf==shelfTops.end()?card.getY():shelf->second)-gap*.5f;
        const float edge=card.getX()-gap*.5f;
        std::vector<WirePoint> path{socket,{socket.x,localTrack},{edge,localTrack},{edge,shelfY}};
        return path;
    }
    Path leadPath(Jack& start,Jack* end) const {
        const float lane=start.port.type==SignalType::Control?8.f:start.port.type==SignalType::Event?6.f:3.f;
        auto points=approach(start,lane);
        if(end){
            auto other=approach(*end,lane);
            if(points.back().y!=other.back().y){
                points.push_back({4.f,points.back().y});points.push_back({4.f,other.back().y});
            }
            points.insert(points.end(),other.rbegin(),other.rend());
        }else points.push_back(looseEnd.toFloat());
        Path path;path.startNewSubPath(points.front());
        for(size_t i=1;i<points.size();++i)if(points[i]!=points[i-1])path.lineTo(points[i]);
        return path.createPathWithRoundedCorners(4);
    }
    void drawLead(Graphics& g,const Path& path,Jack& start,Jack* end,float opacity) const {
        g.setColour(Colour(0xff182023).withAlpha(opacity));
        g.strokePath(path,PathStrokeType(4.f));
        g.setColour(cableColour(start.port.type).withAlpha(opacity));
        g.strokePath(path,PathStrokeType(2.2f));
        for(auto* j:{&start,end})if(j){
            const auto p=socketPosition(*j).toFloat();g.fillEllipse(p.x-3,p.y-3,6,6);
        }
    }
    void paintOverChildren(Graphics& g) override {
        auto* trace=held?held:hovered;
        if(showCables){
            for(bool highlight:{false,true})for(const auto& cable:cables){
                if(originalSource && cable.destination==held)continue;
                const bool related=trace && (trace==cable.source || trace==cable.destination);
                if(related==highlight)drawLead(g,cable.path,*cable.source,cable.destination,related?1.f:trace?.18f:.8f);
            }
        }
        if(!held)return;
        for(const auto& card:modules)for(const auto& j:card->jacks)if(canDrop(*j)){
            const auto centre=socketPosition(*j).toFloat();
            g.setColour(cableColour(j->port.type));
            g.drawEllipse(centre.x-11,centre.y-11,22,22,j.get()==target?3.f:1.6f);
        }
        if(!target){
            // While the plug follows the mouse, keep every control and jack legend readable.
            for(const auto& card:modules){
                auto bounds=card->getBounds();
                g.excludeClipRegion(bounds.removeFromTop(card->jackTop));
                for(int row=0;row<card->jackRows(card->getWidth()-2*ModulePanel::pad);++row){
                    bounds.removeFromTop(ModulePanel::cableLane+23);
                    g.excludeClipRegion(bounds.removeFromTop(Jack::size-23));
                }
                g.excludeClipRegion(bounds);
            }
        }
        auto& anchor=target?anchorFor(*target):(originalSource?*originalSource:*held);
        drawLead(g,leadPath(anchor,target),anchor,target,1.f);
    }
    ModulePanel* find(const std::string& id){for(auto& m:modules)if(m->instance==id)return m.get();return nullptr;}
    // Lays the cards out for a view of this width; returns the rack's size.
    Rectangle<int> arrange(int width,int visibleHeight=0){
        for(auto& m:modules){m->knob=knob;}
        if(addTile.getParentComponent()!=this){addAndMakeVisible(addTile);addTile.onClick=[this]{if(addModule)addModule(&addTile);};}
        shelfTops.clear();
        const int inset=margin+gap/2;
        int right=0,bottom=0;
        if(rows.empty()){
            // One compact pitch holds a header, one control row, one bank of jacks and the footer.
            // Round it to an even number so two halves and three thirds end at the same gutter.
            const int oneRow=ModulePanel::headerHeight+ModulePanel::cableLane+ModulePanel::jackPitch
                +2*ModulePanel::gap+8+knob+Control::labelHeight+Control::valueHeight+ModulePanel::footerHeight;
            const int thirdPitch=((oneRow+gap+1)/2)*2;
            const int fullPitch=3*thirdPitch,halfPitch=fullPitch/2;
            struct Column {int x,width,nextY;};
            std::vector<Column> columns;
            int top=inset,nextX=inset,shelfBottom=top;
            std::vector<Rectangle<int>> sizes;
            int remainingWidth=150;
            for(auto& m:modules){
                sizes.push_back(m->naturalSize());
                remainingWidth+=sizes.back().getWidth()+gap;
            }
            auto place=[&](juce::Component& card,int w,int naturalHeight,bool tile){
                const int pitch=naturalHeight+gap;
                const int h=tile?naturalHeight:pitch<=thirdPitch?thirdPitch-gap:pitch<=halfPitch?halfPitch-gap:naturalHeight;
                const bool fitsAcross=nextX+w<=width-inset;
                const bool needsWrap=nextX+remainingWidth>width-inset;
                remainingWidth-=w+gap;
                Column* best=nullptr;
                for(auto& col:columns){
                    if(w>col.width || col.nextY+h>top+fullPitch-gap)continue;
                    // Use space beside an existing taller panel first. Otherwise extend horizontally
                    // until the viewport is full. Prefer the shallowest stack, then the closest width.
                    const bool stackPeers=needsWrap && col.width==w && pitch<=halfPitch;
                    if(fitsAcross && col.nextY+h>shelfBottom && !stackPeers)continue;
                    if(!best || col.nextY<best->nextY || (col.nextY==best->nextY && col.width<best->width))best=&col;
                }
                if(best){
                    card.setBounds(best->x,best->nextY,w,h);
                    best->nextY=card.getBottom()+gap;
                }else{
                    if(!fitsAcross && !columns.empty()){
                        top=shelfBottom+gap;nextX=inset;columns.clear();
                    }
                    card.setBounds(nextX,top,w,h);
                    columns.push_back({nextX,w,card.getBottom()+gap});nextX+=w+gap;
                }
                shelfTops[&card]=top;
                shelfBottom=std::max(shelfBottom,card.getBottom());
            };
            for(size_t i=0;i<modules.size();++i)
                place(*modules[i],sizes[i].getWidth(),sizes[i].getHeight(),false);
            place(addTile,150,190,true);
            // Fit and ordinary resizing use the same rule. If fixed slots would force
            // vertical scrolling, try the intrinsic panels side by side at this density.
            if(visibleHeight>0 && shelfBottom+inset>visibleHeight){
                sizes.push_back({0,0,150,190});
                int x=inset,y=inset,rowBottom=y;
                for(auto& rect:sizes){
                    if(x>inset && x+rect.getWidth()>width-inset){x=inset;y=rowBottom+gap;}
                    rect.setPosition(x,y);
                    x=rect.getRight()+gap;rowBottom=std::max(rowBottom,rect.getBottom());
                }
                if(rowBottom+inset<=visibleHeight){
                    for(size_t i=0;i<modules.size();++i){
                        modules[i]->setBounds(sizes[i]);shelfTops[modules[i].get()]=sizes[i].getY();
                    }
                    addTile.setBounds(sizes.back());
                }
            }
        }else{
            int y=inset;
            for(const auto& row:rows){
                int x=inset,rowBottom=y;
                for(const auto& id:row)if(auto* m=find(id)){
                    const auto s=m->naturalSize();m->setBounds(s.withPosition(x,y));shelfTops[m]=y;
                    x=m->getRight()+gap;rowBottom=std::max(rowBottom,m->getBottom());
                }
                if(&row==&rows.back())addTile.setBounds(x,y,150,190);
                y=rowBottom+gap;
            }
        }
        for(const auto& m:modules){right=std::max(right,m->getRight());bottom=std::max(bottom,m->getBottom());}
        right=std::max(right,addTile.getRight());bottom=std::max(bottom,addTile.getBottom());
        setSize(std::max(width,right+margin+gap/2),bottom+margin+gap/2);
        for(auto& c:cables)c.path=leadPath(*c.source,c.destination);
        repaint();
        return getLocalBounds();
    }
    // The rows as currently shown (used to start editing rows from the automatic layout).
    std::vector<std::vector<std::string>> shownRows() const {
        std::vector<std::vector<std::string>> out;int top=-1;
        std::vector<const ModulePanel*> sorted;for(const auto& m:modules)sorted.push_back(m.get());
        std::stable_sort(sorted.begin(),sorted.end(),[](const ModulePanel* a,const ModulePanel* b){return a->getY()!=b->getY()?a->getY()<b->getY():a->getX()<b->getX();});
        for(const auto* m:sorted){if(m->getY()!=top){out.emplace_back();top=m->getY();}out.back().push_back(m->instance);}
        return out;
    }
    void highlight(const std::string& id){for(auto& m:modules){m->highlighted=m->instance==id;m->repaint();}}
    void mouseMagnify(const MouseEvent&,float scale) override {if(magnified)magnified(scale);}
    void paint(Graphics& g) override {g.fillAll(Colour(0xff17191b));}
};
}
