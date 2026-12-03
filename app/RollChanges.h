#pragma once
#include "PatchIO.h"
#include "Theme.h"

// Request 205: what the last roll changed. A mini matrix of the patch's active connections (cables into
// sockets and movements onto knobs). Every active connection is a full-colour dot; a white ring marks a
// new one, an amber ring a depth change, a red cross a removed one. Request 215: unchanged connections
// were drawn dim, so after a Vary patch (no routing change) the whole matrix looked disconnected.
class RollChanges final : public juce::Component, public juce::SettableTooltipClient {
public:
    void clear(const juce::String& note={}){links.clear();sources.clear();destinations.clear();controls.clear();summary=note;repaint();}
    void show(const optisynth::RackDocument& before,const optisynth::RackDocument& after){
        using namespace optisynth;
        links.clear();sources.clear();destinations.clear();controls.clear();
        const auto registry=moduleRegistry();
        auto typeOf=[&](const RackDocument& d,const Endpoint& e)->SignalType{
            for(const auto& n:d.graph.nodes)if(n.id==e.node)for(const auto& t:registry)if(t.id==n.type)
                for(const auto& p:t.outputs)if(p.id==e.port)return p.type;
            return SignalType::Control;
        };
        auto label=[&](const RackDocument& d,const Endpoint& e,bool knob){
            if(!knob)return juce::String(e.node+" / "+e.port);
            for(const auto& n:d.graph.nodes)if(n.id==e.node)for(const auto& p:panel(n.type).parameters)if(p.id==e.port)return juce::String(e.node+" / "+p.label);
            return juce::String(e.node+" / "+e.port);
        };
        auto add=[&](const Endpoint& from,const Endpoint& to,bool knob,SignalType type,State state,float depth,const RackDocument& d){
            Link l{label(d,from,false),label(d,to,knob)+(knob?" (knob)":""),knob,type,state,depth};
            if(std::find(sources.begin(),sources.end(),l.from)==sources.end())sources.push_back(l.from);
            if(std::find(destinations.begin(),destinations.end(),l.to)==destinations.end())destinations.push_back(l.to);
            links.push_back(std::move(l));
        };
        int added=0,removed=0,changed=0;
        for(const auto& c:after.graph.connections){
            const bool old=std::any_of(before.graph.connections.begin(),before.graph.connections.end(),[&](const Connection& b){return same(b,c);});
            add(c.source,c.destination,false,typeOf(after,c.source),old?State::kept:State::added,0,after);added+=!old;
        }
        for(const auto& c:before.graph.connections)
            if(std::none_of(after.graph.connections.begin(),after.graph.connections.end(),[&](const Connection& a){return same(a,c);})){
                add(c.source,c.destination,false,typeOf(before,c.source),State::removed,0,before);++removed;}
        for(const auto& m:after.graph.modulations){
            const auto old=std::find_if(before.graph.modulations.begin(),before.graph.modulations.end(),[&](const Modulation& b){return sameRoute(b,m);});
            const auto state=old==before.graph.modulations.end()?State::added:std::abs(old->amount-m.amount)>1e-4f?State::changed:State::kept;
            add(m.source,m.destination,true,SignalType::Control,state,m.amount,after);added+=state==State::added;changed+=state==State::changed;
        }
        for(const auto& m:before.graph.modulations)
            if(std::none_of(after.graph.modulations.begin(),after.graph.modulations.end(),[&](const Modulation& a){return sameRoute(a,m);})){
                add(m.source,m.destination,true,SignalType::Control,State::removed,m.amount,before);++removed;}
        int controlCount=0,changedModules=0,newModules=0;
        for(const auto& n:after.graph.nodes){
            const auto old=std::find_if(before.graph.nodes.begin(),before.graph.nodes.end(),[&](const NodeSpec& b){return b.id==n.id;});
            juce::StringArray names;
            if(old!=before.graph.nodes.end() && n.type=="drum.machine" && n.drum!=old->drum)names.add("Drum pattern");
            for(const auto& p:panel(n.type).parameters){
                auto value=[&](const NodeSpec& x){for(const auto& e:x.parameters)if(e.first==p.id)return e.second;return p.initial;};
                if(old==before.graph.nodes.end()||value(*old)!=value(n))names.add(p.label);
            }
            if(old==before.graph.nodes.end()){++newModules;controls.add(juce::String(n.id)+": new "+juce::String(panel(n.type).name));continue;}
            if(!names.isEmpty()){controlCount+=names.size();++changedModules;controls.add(juce::String(n.id)+": "+names.joinIntoString(", "));}
        }
        routingChanged=added+changed+removed>0;
        summary=juce::String(controlCount)+" control"+(controlCount==1?"":"s")+" on "+juce::String(changedModules)+" module"+(changedModules==1?"":"s")
               +(newModules?", "+juce::String(newModules)+" new module"+(newModules==1?"":"s"):juce::String())+"   |   "
               +(routingChanged?juce::String(added)+" new, "+juce::String(changed)+" deeper or shallower, "+juce::String(removed)+" removed"
                               :"routing unchanged: "+juce::String(int(links.size()))+" active connections");
        setSize(getWidth(),preferredHeight());repaint();
    }
    int preferredHeight() const {return 40+(links.empty()?0:top()+int(sources.size())*cell+26)+int(controls.size())*16;}
    int keptCount() const {return int(std::count_if(links.begin(),links.end(),[](const Link& l){return l.state==State::kept;}));}
    bool changedRouting() const {return routingChanged;}
    int linkCount() const {return int(links.size());}
    int addedCount() const {return int(std::count_if(links.begin(),links.end(),[](const Link& l){return l.state==State::added;}));}
    void paint(juce::Graphics& g) override {
        using namespace optiui;
        g.fillAll(theme::surface);
        g.setColour(theme::text.withAlpha(.85f));g.setFont(juce::Font(juce::FontOptions(12.f)).boldened());
        g.drawText("LAST ROLL",0,0,90,18,juce::Justification::centredLeft);
        g.setFont(juce::Font(juce::FontOptions(12.f)));g.setColour(theme::dim);
        g.drawText(summary.isEmpty()?juce::String("Each roll lists what it changed here."):summary,90,0,getWidth()-90,18,juce::Justification::centredLeft,true);
        int y=24;
        if(!links.empty()){
            const int t=y+top(),left=labelWidth;
            for(size_t c=0;c<destinations.size();++c){
                const int x=left+int(c)*cell;
                g.saveState();g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi,float(x+cell/2),float(t-4)));
                g.setColour(theme::text);g.setFont(juce::Font(juce::FontOptions(10.5f)));
                g.drawText(destinations[c],x+cell/2,t-4-cell/2,top()-6,cell,juce::Justification::centredLeft,true);g.restoreState();
            }
            for(size_t r=0;r<sources.size();++r){
                g.setColour(theme::text);g.setFont(juce::Font(juce::FontOptions(10.5f)));
                g.drawText(sources[r],0,t+int(r)*cell,left-8,cell,juce::Justification::centredRight,true);
                g.setColour(theme::line.withAlpha(.35f));g.drawHorizontalLine(t+int(r)*cell,float(left),float(left+int(destinations.size())*cell));
            }
            for(const auto& l:links){
                const int r=int(std::find(sources.begin(),sources.end(),l.from)-sources.begin()),c=int(std::find(destinations.begin(),destinations.end(),l.to)-destinations.begin());
                const auto centre=juce::Rectangle<float>(float(left+c*cell),float(t+r*cell),float(cell),float(cell)).getCentre();
                const auto colour=l.knob?juce::Colour(0xffa78bfa):l.type==optisynth::SignalType::Audio?juce::Colour(0xff86b9c7):l.type==optisynth::SignalType::Event?juce::Colour(0xffe86fa5):juce::Colour(0xffe6b450);
                const auto dot=juce::Rectangle<float>(10,10).withCentre(centre);
                if(l.state==State::removed){g.setColour(juce::Colour(0xffe8503c));g.drawLine(dot.getX(),dot.getY(),dot.getRight(),dot.getBottom(),1.6f);g.drawLine(dot.getRight(),dot.getY(),dot.getX(),dot.getBottom(),1.6f);continue;}
                g.setColour(colour);g.fillEllipse(dot);
                if(l.state==State::added){g.setColour(theme::text);g.drawEllipse(dot.expanded(3),1.4f);}
                if(l.state==State::changed){g.setColour(juce::Colour(0xffe6b450));g.drawEllipse(dot.expanded(3),1.4f);}
            }
            y=t+int(sources.size())*cell+6;
            // Legend: what the marks mean.
            float x=float(labelWidth);g.setFont(juce::Font(juce::FontOptions(10.5f)));
            auto item=[&](int kind,const char* text){
                const auto d=juce::Rectangle<float>(x,float(y)+4,8,8);
                g.setColour(juce::Colour(0xffa78bfa));g.fillEllipse(d);
                if(kind==1){g.setColour(theme::text);g.drawEllipse(d.expanded(2.5f),1.2f);}
                if(kind==2){g.setColour(juce::Colour(0xffe6b450));g.drawEllipse(d.expanded(2.5f),1.2f);}
                if(kind==3){g.setColour(theme::surface);g.fillEllipse(d.expanded(1));g.setColour(juce::Colour(0xffe8503c));g.drawLine(d.getX(),d.getY(),d.getRight(),d.getBottom(),1.4f);g.drawLine(d.getRight(),d.getY(),d.getX(),d.getBottom(),1.4f);}
                g.setColour(theme::dim);g.drawText(text,int(x)+14,y,90,16,juce::Justification::centredLeft);x+=float(juce::GlyphArrangement::getStringWidth(g.getCurrentFont(),text))+34;};
            item(0,"active");item(1,"new");item(2,"depth changed");item(3,"removed");
            y+=20;
        }
        g.setFont(juce::Font(juce::FontOptions(11.5f)));g.setColour(theme::text.withAlpha(.8f));
        for(const auto& line:controls){g.drawText(line,0,y,getWidth(),16,juce::Justification::centredLeft,true);y+=16;}
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const int t=24+top(),c=(e.x-labelWidth)/cell,r=(e.y-t)/cell;
        for(const auto& l:links){
            const int lr=int(std::find(sources.begin(),sources.end(),l.from)-sources.begin()),lc=int(std::find(destinations.begin(),destinations.end(),l.to)-destinations.begin());
            if(e.x>=labelWidth&&e.y>=t&&lr==r&&lc==c){
                static const char* words[]={"new","unchanged","depth changed","removed"};
                setTooltip(l.from+"  >  "+l.to+"   ("+words[int(l.state)]+(l.knob?", depth "+juce::String(l.depth,2):juce::String())+")");return;
            }
        }
        setTooltip({});
    }
private:
    enum class State { added, kept, changed, removed };
    struct Link { juce::String from,to; bool knob; optisynth::SignalType type; State state; float depth; };
    static constexpr int cell=16,labelWidth=170;
    std::vector<Link> links;std::vector<juce::String> sources,destinations;juce::StringArray controls;juce::String summary;bool routingChanged=false;
    int top() const {int longest=0;for(const auto& d:destinations)longest=std::max(longest,d.length());return std::clamp(longest*6+10,40,130);}
    static bool same(const optisynth::Connection& a,const optisynth::Connection& b){return a.source.node==b.source.node&&a.source.port==b.source.port&&a.destination.node==b.destination.node&&a.destination.port==b.destination.port;}
    static bool sameRoute(const optisynth::Modulation& a,const optisynth::Modulation& b){return a.source.node==b.source.node&&a.source.port==b.source.port&&a.destination.node==b.destination.node&&a.destination.port==b.destination.port;}
};
