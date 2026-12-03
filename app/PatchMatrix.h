#pragma once
#include "Panel.h"
#include "PatchIO.h"
#include "Theme.h"

// Request 204: the patch's cables as a pin matrix. Outputs run down the side and inputs across the
// top, grouped by module with the family colours. A filled pin is a cable (audio, control or notes);
// a small ring marks a connection that would be valid. Click a ring to patch it, a pin to unplug.
// The last column is the rack output.
namespace {
class PatchMatrix final : public juce::Component, public juce::SettableTooltipClient {
public:
    std::function<bool(const Endpoint& destination,const Endpoint& source)> connect;   // empty source unplugs
    std::function<bool(const Endpoint& source)> setOutput;
    static constexpr int cell=20,left=210;
    int top=120;

    void refresh(const RackDocument& d){
        rows.clear();cols.clear();cables.clear();outputs=d.graph.outputs;
        const auto registry=moduleRegistry();
        for(const auto& n:d.graph.nodes){
            const auto it=std::find_if(registry.begin(),registry.end(),[&](const ModuleType& t){return t.id==n.type;});
            if(it==registry.end())continue;
            const int family=optiui::moduleFamily(n.type);
            for(const auto& p:it->outputs)rows.push_back({n.id,p.id,p.type,p.channels,family});
            for(const auto& p:it->inputs)cols.push_back({n.id,p.id,p.type,p.channels,family});
        }
        cols.push_back({"","rack output",SignalType::Audio,2,optiui::kFamilyUtilities});
        for(const auto& c:d.graph.connections)cables.insert(key(c.source,c.destination));
        int longest=0;for(const auto& c:cols)longest=std::max(longest,int((c.node+" / "+c.port).size()));
        top=std::clamp(longest*7+20,90,190);
        setSize(left+int(cols.size())*cell+24,top+int(rows.size())*cell+24);
        repaint();
    }
    int cableCount() const {return int(cables.size());}
    // For checks: the cell of a source / destination pair, and a click on it.
    juce::Point<int> cellCentre(const Endpoint& source,const Endpoint& destination) const {
        for(size_t r=0;r<rows.size();++r)for(size_t c=0;c<cols.size();++c)
            if(rows[r].node==source.node&&rows[r].port==source.port&&cols[c].node==destination.node&&cols[c].port==destination.port)
                return {left+int(c)*cell+cell/2,top+int(r)*cell+cell/2};
        return {-1,-1};
    }
    bool click(juce::Point<int> p){
        const auto [r,c]=hit(p);if(r<0)return false;
        const auto& row=rows[size_t(r)];const auto& col=cols[size_t(c)];
        const Endpoint source{row.node,row.port};
        if(col.node.empty()){   // rack output
            if(row.type!=SignalType::Audio||!setOutput)return false;
            return setOutput(source);
        }
        const Endpoint destination{col.node,col.port};
        if(!connect)return false;
        if(cables.count(key(source,destination)))return connect(destination,{});
        if(!compatible(row,col))return false;
        return connect(destination,source);
    }
    void paint(juce::Graphics& g) override {
        using namespace optiui;
        g.fillAll(theme::surface);
        // Column headers, rotated, with a family bar per module.
        for(size_t c=0;c<cols.size();++c){
            const int x=left+int(c)*cell;const auto& col=cols[c];
            g.setColour(familyColour(col.family).withAlpha(col.node.empty()?.4f:.9f));g.fillRect(x+1,top-6,cell-2,4);
            g.saveState();g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi,float(x+cell/2),float(top-10)));
            g.setColour(col.node.empty()?theme::accent:theme::text);g.setFont(juce::Font(juce::FontOptions(11.f)));
            g.drawText(col.node.empty()?juce::String("RACK OUTPUT"):juce::String(col.node+" / "+col.port),x+cell/2,top-10-cell/2,top-16,cell,juce::Justification::centredLeft,true);
            g.restoreState();
        }
        // Row headers.
        for(size_t r=0;r<rows.size();++r){
            const int y=top+int(r)*cell;const auto& row=rows[r];
            g.setColour(familyColour(row.family));g.fillRect(left-8,y+1,4,cell-2);
            g.setColour(theme::text);g.setFont(juce::Font(juce::FontOptions(11.f)));
            g.drawText(row.node+" / "+row.port,8,y,left-20,cell,juce::Justification::centredRight,true);
        }
        // Module boundaries and the grid.
        g.setColour(theme::line.withAlpha(.5f));
        for(size_t c=0;c<=cols.size();++c){const bool edge=c==0||c==cols.size()||cols[c].node!=cols[c-1].node;
            g.setColour(theme::line.withAlpha(edge?.9f:.25f));g.drawVerticalLine(left+int(c)*cell,float(top),float(top+int(rows.size())*cell));}
        for(size_t r=0;r<=rows.size();++r){const bool edge=r==0||r==rows.size()||rows[r].node!=rows[r-1].node;
            g.setColour(theme::line.withAlpha(edge?.9f:.25f));g.drawHorizontalLine(top+int(r)*cell,float(left),float(left+int(cols.size())*cell));}
        for(size_t r=0;r<rows.size();++r)for(size_t c=0;c<cols.size();++c){
            const auto& row=rows[r];const auto& col=cols[c];
            const auto centre=juce::Rectangle<float>(float(left+int(c)*cell),float(top+int(r)*cell),float(cell),float(cell)).getCentre();
            const bool output=col.node.empty();
            const bool on=output?std::any_of(outputs.begin(),outputs.end(),[&](const Endpoint& e){return e.node==row.node&&e.port==row.port;})
                                :cables.count(key({row.node,row.port},{col.node,col.port}))>0;
            if(on){
                g.setColour(signalColour(row.type));g.fillEllipse(juce::Rectangle<float>(13,13).withCentre(centre));
                g.setColour(juce::Colours::black.withAlpha(.35f));g.drawEllipse(juce::Rectangle<float>(13,13).withCentre(centre),1.f);
            }else if(output?row.type==SignalType::Audio:compatible(row,col)){
                g.setColour(signalColour(row.type).withAlpha(int(r)==hover.first||int(c)==hover.second?.7f:.28f));
                g.drawEllipse(juce::Rectangle<float>(7,7).withCentre(centre),1.2f);
            }
        }
        if(hover.first>=0){
            g.setColour(theme::accent.withAlpha(.12f));
            g.fillRect(left,top+hover.first*cell,int(cols.size())*cell,cell);g.fillRect(left+hover.second*cell,top,cell,int(rows.size())*cell);
        }
        // Legend.
        int x=8;g.setFont(juce::Font(juce::FontOptions(11.f)));
        for(auto [type,name]:std::initializer_list<std::pair<SignalType,const char*>>{{SignalType::Audio,"audio"},{SignalType::Control,"control"},{SignalType::Event,"notes"}}){
            g.setColour(signalColour(type));g.fillEllipse(float(x),8.f,10.f,10.f);g.setColour(theme::dim);g.drawText(name,x+14,4,60,18,juce::Justification::centredLeft);x+=78;
        }
        g.setColour(theme::dim);g.drawText("Click a ring to patch, a pin to unplug. Each input takes one cable.",8,24,left+200,18,juce::Justification::centredLeft);
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const auto h=hit(e.getPosition());
        if(h!=hover){hover=h;repaint();}
        if(h.first<0){setTooltip({});return;}
        const auto& row=rows[size_t(h.first)];const auto& col=cols[size_t(h.second)];
        const juce::String from=row.node+" / "+row.port,to=col.node.empty()?juce::String("rack output"):juce::String(col.node+" / "+col.port);
        const bool on=col.node.empty()?std::any_of(outputs.begin(),outputs.end(),[&](const Endpoint& o){return o.node==row.node&&o.port==row.port;})
                                      :cables.count(key({row.node,row.port},{col.node,col.port}))>0;
        setTooltip(from+"  >  "+to+(on?"   (click to unplug)":compatible(row,col)||col.node.empty()?"   (click to patch)":"   (signal types differ)"));
    }
    void mouseExit(const juce::MouseEvent&) override {hover={-1,-1};repaint();}
    void mouseUp(const juce::MouseEvent& e) override {click(e.getPosition());}
private:
    struct Socket { std::string node,port; SignalType type; int channels,family; };
    std::vector<Socket> rows,cols;std::set<std::string> cables;std::vector<OutputEndpoint> outputs;std::pair<int,int> hover{-1,-1};
    static std::string key(const Endpoint& s,const Endpoint& d){return s.node+"\t"+s.port+"\t"+d.node+"\t"+d.port;}
    static juce::Colour signalColour(SignalType t){return t==SignalType::Audio?juce::Colour(0xff86b9c7):t==SignalType::Control?juce::Colour(0xffe6b450):juce::Colour(0xffe86fa5);}
    static bool compatible(const Socket& out,const Socket& in){
        if(in.node.empty())return out.type==SignalType::Audio;
        return out.node!=in.node&&out.type==in.type&&(out.type!=SignalType::Audio||out.channels==in.channels);
    }
    std::pair<int,int> hit(juce::Point<int> p) const {
        const int c=(p.x-left)/cell,r=(p.y-top)/cell;
        if(p.x<left||p.y<top||c>=int(cols.size())||r>=int(rows.size()))return {-1,-1};
        return {r,c};
    }
};
}
