#pragma once
#include "PatchIO.h"
#include <random>

namespace optisynth {
enum class Roll { module, patch, subset, modulation, cable, chain };

class PatchVariation {
public:
    explicit PatchVariation(uint32_t seed) : rng(seed) {}

    std::string apply(RackDocument& d, Roll mode, const std::string& focus, int minimum, int maximum,
                      const Registry& registry) {
        if(minimum<1 || maximum<minimum || maximum>8) throw std::invalid_argument("Choose a range between 1 and 8");
        const auto active=compileGraph(d.graph,registry).nodes;
        if(mode==Roll::chain) return chain(d.graph,active,registry,integer(minimum,maximum));
        if(mode==Roll::cable) return cable(d.graph,active,registry);
        std::vector<int> modules;
        for(int i=0;i<int(d.graph.nodes.size());++i){
            const auto& n=d.graph.nodes[size_t(i)];
            if(mode==Roll::module){
                if(n.id!=focus) continue;
            }else if(std::find(active.begin(),active.end(),i)==active.end() || n.type.rfind("seq.",0)==0) continue;
            if(!parameters(d,n).empty()) modules.push_back(i);
        }
        if(modules.empty()) throw std::invalid_argument("No variable controls in this selection");
        if(mode==Roll::modulation) return modulation(d,modules,active);
        if(mode==Roll::subset){
            if(int(modules.size())<minimum) throw std::invalid_argument("Fewer eligible modules than the minimum");
            std::shuffle(modules.begin(),modules.end(),rng);
            modules.resize(size_t(integer(minimum,std::min(maximum,int(modules.size())))));
        }
        int edits=0;
        for(int i:modules){
            auto& n=d.graph.nodes[size_t(i)];
            auto targets=parameters(d,n);
            std::shuffle(targets.begin(),targets.end(),rng);
            targets.resize(std::min(targets.size(),size_t(integer(2,5))));
            for(const auto* p:targets){
                auto it=std::find_if(n.parameters.begin(),n.parameters.end(),[&](const auto& e){return e.first==p->id;});
                const float old=it==n.parameters.end()?p->initial:it->second;
                float amount=real(.045f,.19f)*(integer(0,1)?1.f:-1.f);
                // Seconds-based envelopes often include zero in a logarithmic range.
                auto vary=[&](float offset){
                    if(p->logarithmic && p->minimum==0)
                        return std::clamp((old+.003f)*std::exp(offset*std::log1p(p->maximum/.003f))-.003f,0.f,p->maximum);
                    return movementValue(*p,old,offset);
                };
                auto snapped=[&](float x){const double step=p->step;return step>0
                    ? std::clamp(float(p->minimum+std::round((x-p->minimum)/step)*step),p->minimum,p->maximum):x;};
                float v=snapped(vary(amount));
                if(v==old) v=snapped(vary(-amount));
                if(v==old) continue;
                if(it==n.parameters.end()) n.parameters.emplace_back(p->id,v); else it->second=v;
                ++edits;
            }
        }
        if(!edits) throw std::invalid_argument("No controls changed");
        return "Varied "+std::to_string(edits)+" controls across "+std::to_string(modules.size())+" module(s)";
    }

private:
    std::mt19937 rng;
    int integer(int lo,int hi){return std::uniform_int_distribution<int>(lo,hi)(rng);}
    float real(float lo,float hi){return std::uniform_real_distribution<float>(lo,hi)(rng);}
    template<class T> const T& pick(const std::vector<T>& list){return list[size_t(integer(0,int(list.size())-1))];}

    static std::vector<const Parameter*> parameters(const RackDocument& d,const NodeSpec& n){
        std::vector<const Parameter*> visible,other;
        const auto& specs=panel(n.type).parameters;
        auto spectral=n.type=="spectral.engine"?effectiveSpectral(d,n.id):SpectralPtr{};
        for(const auto& p:specs){
            const auto& k=p.id;
            if(spectral){
                const int index=int(&p-specs.data());
                if(index>=partials::kLiveControls || !spectralParameterActive(spectral->patch,index))continue;
            }
            if((p.step>=1 && p.maximum-p.minimum<=128) || !p.choices.empty() || k=="transpose" || k=="coarse" || k=="fine" ||
               k=="pitch" || k=="main_volume" || k=="feedback" || k=="input_gain" || k.find("feedback")!=std::string::npos) continue;
            if(n.type=="sample.player" && (k=="start" || k=="end" || k.find("loop")!=std::string::npos)) continue;
            if(n.type.rfind("seq.",0)==0 && k!="swing" && k!="gate" && k.find("velocity")==std::string::npos) continue;
            if(k.rfind("step",0)==0) continue;
            bool shown=false;
            for(const auto& section:d.panel.sections)for(const auto& c:section.controls)
                if(c.node==n.id && c.parameter==k) shown=true;
            // Loaded Spectral presets can carry controls absent from the sparse node overrides.
            // Only vary an explicitly stored control so its saved starting value is known.
            if(n.type=="spectral.engine" && std::none_of(n.parameters.begin(),n.parameters.end(),[&](const auto& e){return e.first==k;})) continue;
            (shown?visible:other).push_back(&p);
        }
        return visible.empty()?other:visible;
    }
    static std::string newId(const GraphSpec& g,const std::string& stem){
        for(int i=1;;++i){
            auto id=stem+"_"+std::to_string(i);
            if(std::none_of(g.nodes.begin(),g.nodes.end(),[&](const auto& n){return n.id==id;}))return id;
        }
    }
    static bool same(const Endpoint& a,const Endpoint& b){return a.node==b.node && a.port==b.port;}
    static const ModuleType& definition(const Registry& registry,const NodeSpec& n){
        return *std::find_if(registry.begin(),registry.end(),[&](const auto& t){return t.id==n.type;});
    }
    std::string modulation(RackDocument& d,const std::vector<int>& modules,const std::vector<int>& order){
        auto& g=d.graph;
        std::vector<Endpoint> targets;
        for(int i:modules){
            const auto& n=g.nodes[size_t(i)];
            if(n.type=="mod.lfo")continue;
            for(const auto* p:parameters(d,n))targets.push_back({n.id,p->id});
        }
        if(targets.empty())throw std::invalid_argument("No modulation destination in this patch");
        const auto dest=pick(targets);
        // Upstream sources can fan out without creating a cycle. Avoid doubling an existing assignment.
        std::vector<Endpoint> existing;
        for(int i:order){
            const auto& n=g.nodes[size_t(i)];
            if(n.id==dest.node)break;
            if(n.type!="mod.lfo" && panel(n.type).family!="envelope")continue;
            Endpoint source{n.id,"out"};
            if(std::none_of(g.modulations.begin(),g.modulations.end(),[&](const auto& m){return same(m.source,source) && same(m.destination,dest);}))
                existing.push_back(source);
        }
        Endpoint source;
        if(!existing.empty() && integer(0,2)!=0) source=pick(existing);
        else{
            source={newId(g,"movement"),"out"};
            g.nodes.push_back({source.node,"mod.lfo",{{"rate",real(.035f,.42f)},{"wave",float(integer(0,1))},{"depth",1},{"retrigger",0}}});
        }
        g.modulations.push_back({source,dest,real(.045f,.16f)});
        return source.node+" moves "+dest.node+" / "+dest.port;
    }
    std::string cable(GraphSpec& g,const std::vector<int>& active,const Registry& registry){
        std::vector<Connection> options;
        for(size_t to=1;to<active.size();++to){
            const auto& dest=g.nodes[size_t(active[to])];
            for(const auto& in:definition(registry,dest).inputs){
                Endpoint e{dest.id,in.id};
                if(in.type!=SignalType::Audio || std::any_of(g.connections.begin(),g.connections.end(),[&](const auto& c){return same(c.destination,e);}))continue;
                for(size_t from=0;from<to;++from){
                    const auto& src=g.nodes[size_t(active[from])];
                    for(const auto& out:definition(registry,src).outputs)
                        if(out.type==SignalType::Audio && out.channels==in.channels)options.push_back({{src.id,out.id},e});
                }
            }
        }
        if(options.empty())throw std::invalid_argument("No free compatible audio input downstream. Try a modulation route or chain.");
        const auto c=pick(options);g.connections.push_back(c);
        return c.source.node+" / "+c.source.port+" to "+c.destination.node+" / "+c.destination.port;
    }
    std::string chain(GraphSpec& g,const std::vector<int>& active,const Registry& registry,int length){
        struct Link { Endpoint source; int channels,index; bool output; };
        std::vector<Link> links;
        for(int i:active){
            const auto& n=g.nodes[size_t(i)];
            for(const auto& p:definition(registry,n).outputs){
                if(p.type!=SignalType::Audio)continue;
                Endpoint e{n.id,p.id};
                for(size_t j=0;j<g.outputs.size();++j)if(same(g.outputs[j],e))links.push_back({e,p.channels,int(j),true});
                for(size_t j=0;j<g.connections.size();++j)if(same(g.connections[j].source,e)){
                    const auto& target=g.connections[j].destination.node;
                    if(std::any_of(active.begin(),active.end(),[&](int a){return g.nodes[size_t(a)].id==target;}))
                        links.push_back({e,p.channels,int(j),false});
                }
            }
        }
        const auto link=pick(links);
        auto previous=link.source;
        std::string label="Added "+std::to_string(length)+" after "+previous.node+": ";
        for(int i=0;i<length;++i){
            std::vector<NodeSpec> choices;
            if(link.channels==2){
                choices={{"chorus","fx.chorus",{{"mix",real(.10f,.31f)},{"rate_hz",real(.12f,.8f)}}},
                         {"echo","fx.delay",{{"mix",real(.12f,.29f)},{"feedback",real(.17f,.4f)},{"time_l_ms",real(145,365)},{"time_r_ms",real(260,525)}}},
                         {"room","fx.reverb",{{"mix",real(.08f,.23f)},{"time_s",real(1.5f,5.5f)}}},
                         {"grains","fx.granular_texture",{{"dry_wet",real(.14f,.3f)},{"feedback",real(.08f,.25f)},{"reverb",.18f}}}};
            }else{
                choices={{"lowpass","mutable.lowpass",{{"cutoff_hz",real(1400,7200)},{"resonance",real(.65f,1.15f)}}},
                         {"notch","spectral.notch",{{"cutoff_hz",real(450,2700)},{"resonance",.32f}}},
                         {"body","modal.resonator",{{"structure",real(.16f,.68f)},{"brightness",real(.35f,.7f)},{"decay",real(.24f,.50f)},{"input_gain",.42f}}}};
            }
            auto n=pick(choices);n.id=newId(g,n.id);g.nodes.push_back(n);
            g.connections.push_back({previous,{n.id,"in"}});previous={n.id,"out"};
            label+=(i?", ":"")+n.id;
        }
        if(link.output)g.outputs[size_t(link.index)]=previous;else g.connections[size_t(link.index)].source=previous;
        return label;
    }
};
}
