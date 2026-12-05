#pragma once
#include "PatchIO.h"
#include "../src/modular/player.h"
#include "SequenceRoll.h"
#include <array>
#include <cctype>
#include <cmath>
#include <limits>
#include <random>

namespace optisynth {
enum class Roll { module, patch, subset, modulation, cable, chain, reroll, newPatch, cv, repair, rerollRoutes, deviceRouting };

// Requests 172, 179, 180: Optimystery-style range controls. See docs/architecture/ROLL_RANGES.md.
enum RollFamily { kSources, kResonators, kFilters, kEnvelopes, kModulation, kEffects, kSequencers, kRollFamilies };
inline const char* rollFamilyName(int f) {
    static const char* names[kRollFamilies]={"Sources","Resonators","Filters","Envelopes","Modulation","Effects","Sequencers"};
    return names[std::clamp(f,0,kRollFamilies-1)];
}
// Utilities (mixers, VCAs, the voice mixer) set levels and are never rolled: -1.
inline int rollFamily(const std::string& type) {
    if(type.rfind("seq.",0)==0)return kSequencers;
    const auto& family=panel(type).family;
    if(family=="source"||family=="engine")return kSources;
    if(family=="resonator")return kResonators;
    if(family=="filter")return kFilters;
    if(family=="envelope")return kEnvelopes;
    if(family=="modulator")return kModulation;
    if(family=="effect")return kEffects;
    if(family=="sequencer")return kSequencers;
    return -1;
}

struct RollSettings {
    struct Family { int chance=100, warp=35; bool included=true; };
    int amount=35;                       // % of each control's range around its saved value
    bool preferFavourites=false;
    bool evenDevices=false;              // Draw eligible devices evenly within a role.
    bool perFamily=false;                // use each family's Warp instead of Amount
    int controlsMin=2, controlsMax=6;    // controls changed per rolled module, 1..16, when share is off
    // Request 205: the panel sets a share of each module's rollable controls instead of a count, so a large
    // patch does not change dozens of knobs at once. At least one control always changes.
    bool share=false;int shareMin=10, shareMax=30;   // % of a module's rollable controls
    // Modules per roll: patch variation, chain length and generated patch size (LFOs excluded).
    // kAllModules on the maximum lets a patch variation reach every included module.
    static constexpr int kAllModules=9;
    int modulesMin=1, modulesMax=3;
    int modelChance=0;                   // % chance a rolled module also switches model, mode or shape
    std::array<Family,kRollFamilies> families{};
    int routesMin=1, routesMax=3;        // LFOs: routes per routing roll (at least one), and LFOs in a generated patch (0..16)
    int soundShare=60;                   // % of routes on sound modules rather than effects
    bool varyRoutes=false;               // request 214: Vary patch also rerolls the routes made by rolls
    float rateMin=.03f, rateMax=.5f;     // Hz, for rates written or assigned by a roll
    int depthMin=5, depthMax=20;         // % of the target's range
    RollSettings(){families[kSequencers].chance=0;}

    int weight(int f) const { return families.at(size_t(f)).included ? families[size_t(f)].chance : 0; }

    void validate() const {
        auto in=[](int v,int lo,int hi){return v>=lo&&v<=hi;};
        bool ok=in(amount,0,100)&&in(controlsMin,1,16)&&in(controlsMax,controlsMin,16)&&in(modulesMin,1,8)&&in(modulesMax,modulesMin,kAllModules)
            &&in(shareMin,1,100)&&in(shareMax,shareMin,100)
            &&in(modelChance,0,100)&&in(routesMin,0,16)&&in(routesMax,std::max(1,routesMin),16)&&in(soundShare,0,100)
            &&std::isfinite(rateMin)&&std::isfinite(rateMax)&&rateMin>=.01f&&rateMax<=10.f&&rateMin<=rateMax
            &&in(depthMin,1,100)&&in(depthMax,depthMin,100);
        for(const auto& f:families)ok=ok&&in(f.chance,0,100)&&in(f.warp,0,100);
        if(!ok)throw std::invalid_argument("Roll settings out of range");
    }
    juce::var toVar() const {
        auto* o=new juce::DynamicObject;
        o->setProperty("evenDevices",evenDevices);o->setProperty("preferFavourites",preferFavourites);
        o->setProperty("amount",amount);o->setProperty("perFamily",perFamily);
        o->setProperty("controlsMin",controlsMin);o->setProperty("controlsMax",controlsMax);
        o->setProperty("share",share);o->setProperty("shareMin",shareMin);o->setProperty("shareMax",shareMax);
        o->setProperty("modulesMin",modulesMin);o->setProperty("modulesMax",modulesMax);
        o->setProperty("modelChance",modelChance);o->setProperty("routesMin",routesMin);o->setProperty("routesMax",routesMax);
        o->setProperty("soundShare",soundShare);o->setProperty("varyRoutes",varyRoutes);o->setProperty("rateMin",rateMin);o->setProperty("rateMax",rateMax);
        o->setProperty("depthMin",depthMin);o->setProperty("depthMax",depthMax);
        juce::Array<juce::var> fam;
        for(const auto& f:families){auto* e=new juce::DynamicObject;e->setProperty("included",f.included);e->setProperty("chance",f.chance);e->setProperty("warp",f.warp);fam.add(juce::var(e));}
        o->setProperty("families",fam);
        return juce::var(o);
    }
    // Unknown or invalid stored settings fall back to the defaults rather than blocking the panel.
    static RollSettings fromVar(const juce::var& v) {
        RollSettings s;if(!v.isObject())return s;
        auto num=[&](const char* k,int fallback){return v.hasProperty(k)?int(v[k]):fallback;};
        try{
            RollSettings r;
            r.evenDevices=bool(v.getProperty("evenDevices",false));
            r.preferFavourites=bool(v.getProperty("preferFavourites",false));
            r.amount=num("amount",s.amount);r.perFamily=bool(v["perFamily"]);
            r.controlsMin=num("controlsMin",s.controlsMin);r.controlsMax=num("controlsMax",s.controlsMax);
            // Settings saved before the share existed take it as on (request 205).
            r.share=v.hasProperty("share")?bool(v["share"]):true;r.shareMin=num("shareMin",s.shareMin);r.shareMax=num("shareMax",s.shareMax);
            r.modulesMin=num("modulesMin",s.modulesMin);r.modulesMax=num("modulesMax",s.modulesMax);
            r.modelChance=num("modelChance",s.modelChance);r.routesMin=num("routesMin",s.routesMin);r.routesMax=num("routesMax",s.routesMax);
            r.soundShare=num("soundShare",s.soundShare);r.varyRoutes=v.hasProperty("varyRoutes")&&bool(v["varyRoutes"]);
            r.rateMin=v.hasProperty("rateMin")?float(double(v["rateMin"])):s.rateMin;r.rateMax=v.hasProperty("rateMax")?float(double(v["rateMax"])):s.rateMax;
            r.depthMin=num("depthMin",s.depthMin);r.depthMax=num("depthMax",s.depthMax);
            if(auto* fam=v["families"].getArray();fam&&fam->size()==kRollFamilies)
                for(int i=0;i<kRollFamilies;++i){r.families[size_t(i)].chance=int((*fam)[i]["chance"]);r.families[size_t(i)].warp=int((*fam)[i]["warp"]);r.families[size_t(i)].included=(*fam)[i].hasProperty("included")?bool((*fam)[i]["included"]):r.families[size_t(i)].chance>0;}
            r.validate();return r;
        }catch(...){return s;}
    }
};

// Request 185: what a player hears, and the check every roll must pass.
// The patch's own sequencer if it has one, otherwise A3, C4 and E4 held 0.8 s each, one second apart.
// Level after the patch's output gain. Three seconds also catches a roll that stretches an attack.
struct RollLoudness { double rms=0; float peak=0; bool finite=true; };
struct RollTake { RollLoudness loudness; std::vector<float> samples; };
inline RollTake rollRender(const RackDocument& d,double seconds=3.0){
    RollTake take;
    Runtime r(d.graph,sampleBank(d),d.spectral);
    const bool sequenced=hasClockedPattern(d);
    r.clock.tempo(d.tempo);if(sequenced)r.clock.play(true);
    std::array<float,480> left{},right{};double sum=0;float peak=0;
    const int blocks=int(seconds*100);
    for(int block=0;block<blocks;++block){
        const int second=block/100,within=block%100,pitch=second%3==0?57:second%3==1?60:64;
        const bool held=!sequenced&&within<80;
        // Polyphonic patches take keyboard events through the voice mixer; single-voice modules read the note.
        NoteEventBlock keys;keys.begin(480);
        if(!sequenced&&(within==0||within==80))
            keys.push({0,1,uint64_t(second+1),within==0?NoteEventKind::On:NoteEventKind::Off,pitch,within==0?.8f:0.f});
        r.render(left.data(),right.data(),480,{pitch,.8f,held,held&&within==0},nullptr,keys.size()?&keys:nullptr);
        for(size_t k=0;k<left.size();++k){
            const float l=left[k]*d.gain,rr=right[k]*d.gain;
            if(!std::isfinite(l)||!std::isfinite(rr)){take.loudness={0,0,false};return take;}
            sum+=double(l)*l+double(rr)*rr;peak=std::max({peak,std::abs(l),std::abs(rr)});
            take.samples.push_back(l);take.samples.push_back(rr);
        }
    }
    take.loudness={std::sqrt(sum/(2.0*blocks*480)),peak,true};
    return take;
}
inline RollLoudness rollListen(const RackDocument& d,double seconds=3.0){return rollRender(d,seconds).loudness;}
// Request 203: how far an edit moved the sound, in dB of difference energy relative to the take.
inline double rollDifference(const std::vector<float>& a,const std::vector<float>& b){
    double diff=0,ref=0;const size_t n=std::min(a.size(),b.size());
    for(size_t i=0;i<n;++i){const double x=a[i]-b[i];diff+=x*x;ref+=double(a[i])*a[i];}
    return 10*std::log10((diff+1e-20)/(ref+1e-20));
}
// Whole-patch comparison on the message thread. Keep stereo and onset/decay
// information, but normalise total energy so turning up a layer alone cannot win.
using RollProfile=std::vector<double>;
inline RollProfile rollProfile(const RollTake& take){
    constexpr int window=4800; // 100 ms at the rack's internal 48 kHz
    const std::array<double,4> frequencies{160.,640.,2560.,8000.};
    std::array<double,4> coefficients{};
    for(size_t b=0;b<frequencies.size();++b)
        coefficients[b]=1.-std::exp(-2.*juce::MathConstants<double>::pi*frequencies[b]/48000.);
    std::array<std::array<double,4>,2> state{};
    const size_t frames=take.samples.size()/2;
    RollProfile energy(((frames+window-1)/window)*10);
    double total=0;
    for(size_t i=0;i<frames;++i){
        for(size_t ch=0;ch<2;++ch){
            const double x=take.samples[i*2+ch];
            auto* bands=energy.data()+(i/window)*10+ch*5;
            double previous=0;
            for(size_t b=0;b<coefficients.size();++b){
                auto& low=state[ch][b];
                low+=coefficients[b]*(x-low);
                const double band=low-previous;
                bands[b]+=band*band;
                previous=low;
            }
            bands[4]+=(x-previous)*(x-previous);
        }
    }
    for(double e:energy)total+=e;
    if(total>0)for(auto& e:energy)e=std::sqrt(e/total);
    return energy;
}
inline double rollProfileDistance(const RollProfile& a,const RollProfile& b){
    if(a.size()!=b.size())throw std::invalid_argument("Mismatched roll takes");
    double sum=0;
    for(size_t i=0;i<a.size();++i){const double d=a[i]-b[i];sum+=d*d;}
    return std::sqrt(.5*sum);
}
// A different note pattern can move attacks without changing the underlying voice.
// Pool band energy across time as a second comparison for layered sounds.
inline RollProfile rollBandBalance(const RollProfile& profile){
    RollProfile bands(10,0.);
    for(size_t i=0;i<profile.size();++i)bands[i%bands.size()]+=profile[i]*profile[i];
    for(auto& band:bands)band=std::sqrt(band);
    return bands;
}
// Refuse a roll that leaves the patch more than 20 dB quieter or below -54 dBFS, clipping, or over 12 dB louder.
struct RollVerdict { bool accepted=false; double change=0; std::string reason; };
inline RollVerdict rollVerdict(const RollLoudness& before,const RollLoudness& after){
    if(!after.finite)return {false,0,"not finite"};
    const double change=20*std::log10((after.rms+1e-12)/std::max(before.rms,1e-12)),floor=std::pow(10.0,-54/20.0);
    // Granular and excited resonators give a different level on the next performance.
    // Leave 3 dB between accepting the candidate and the independent playback floor.
    if(change < -17)return {false,change,"much quieter"};
    const auto quietMargin=floor*std::pow(10.0,3/20.0);
    if(before.rms>=quietMargin && after.rms<quietMargin)return {false,change,"near the playback floor"};
    if(after.rms<floor&&before.rms>=floor)return {false,change,"nearly silent"};
    if(after.peak>=.99f&&before.peak<.99f)return {false,change,"clipping"};
    if(change>12)return {false,change,"more than 12 dB louder"};
    return {true,change,{}};
}

// Request 203: which control socket each amount knob scales. "normalled" sockets carry their own
// modulation when empty (Halo's FM voltage, Weft's internal envelope, Mala's attenurandomisers), so
// those knobs act without a cable. Every other amount knob does nothing until its socket is patched.
struct SocketLink { const char* type; const char* socket; const char* amount; bool normalled; };
inline const std::vector<SocketLink>& socketLinks(){
    static const std::vector<SocketLink> links{
        {"resonator.physical","fm","fm_amt",true},{"resonator.physical","struc","structure_amt",false},
        {"resonator.physical","bright","brightness_amt",false},{"resonator.physical","damp","damping_amt",false},
        {"resonator.physical","pos","position_amt",false},
        {"resonator.modal_synth","fm","fm_amt",false},{"resonator.modal_synth","bow_tim","bow_timbre_amt",false},
        {"resonator.modal_synth","flow","flow_amt",false},{"resonator.modal_synth","blow_tim","blow_timbre_amt",false},
        {"resonator.modal_synth","mallet","mallet_amt",false},{"resonator.modal_synth","strk_tim","strike_timbre_amt",false},
        {"resonator.modal_synth","geom","geometry_amt",false},{"resonator.modal_synth","bright","brightness_amt",false},
        {"resonator.modal_synth","damp","damping_amt",false},{"resonator.modal_synth","pos","position_amt",false},
        {"resonator.modal_synth","space","space_amt",false},
        {"osc.macro","fm","fm_amt",true},{"osc.macro","timbre","timbre_amt",true},{"osc.macro","morph","morph_amt",true},
        {"fx.granular_tape","time","time_amt",true},{"fx.granular_tape","size","size_amt",true},
        {"fx.granular_tape","shape","shape_amt",true},{"fx.granular_tape","pitch","pitch_amt",true},
        {"osc.skein","fm","fm_amount",false},{"osc.skein","timbre","modulation",false},
        {"mutable.lowpass","mod","env_octaves",false},{"mutable.highpass","mod","env_octaves",false},
        {"mutable.bandpass","mod","env_octaves",false},{"spectral.lowpass","mod","env_octaves",false},
        {"spectral.highpass","mod","env_octaves",false},{"spectral.bandpass","mod","env_octaves",false},
        {"spectral.notch","mod","env_octaves",false},
        {"mod.polarizer","a","gain_a",false},{"mod.polarizer","b","gain_b",false},
        {"mod.polarizer","gain","depth",false},{"filter.morph","mod","env_octaves",false},
        {"mod.poly_slope","fm","fm_amt",true},{"mod.poly_slope","shape","shape_amt",false},
        {"mod.poly_slope","slope","slope_amt",false},{"mod.poly_slope","smooth","smooth_amt",false},
        {"mod.poly_slope","shift","shift_amt",false},
        {"analog.vco","fm","fm_depth",false},{"analog.vco","pwm","pwm_depth",false},
        {"analog.filter","fm","fm_depth",false},{"analog.filter","mod","env_octaves",false},
        {"analog.polymod","osc","osc_amount",false},{"analog.polymod","env","env_amount",false}};
    return links;
}
inline const SocketLink* amountLink(const std::string& type,const std::string& parameter){
    for(const auto& l:socketLinks())if(type==l.type&&parameter==l.amount)return &l;
    return nullptr;
}
inline const SocketLink* socketLink(const std::string& type,const std::string& socket){
    for(const auto& l:socketLinks())if(type==l.type&&socket==l.socket)return &l;
    return nullptr;
}
inline bool socketPatched(const GraphSpec& g,const std::string& node,const std::string& socket){
    return std::any_of(g.connections.begin(),g.connections.end(),[&](const Connection& c){return c.destination.node==node&&c.destination.port==socket;});
}
// Some sockets only shape the sound under a condition the oscillator activity lights also show:
// pulse-width modulation needs some pulse wave.
inline bool socketHeard(const NodeSpec& n,const std::string& socket){
    if(n.type=="analog.vco"&&socket=="pwm"){
        for(const auto& e:n.parameters)if(e.first=="pulse")return e.second>0;
        const auto& ps=panel(n.type).parameters;
        const auto it=std::find_if(ps.begin(),ps.end(),[](const Parameter& p){return p.id=="pulse";});
        return it!=ps.end()&&it->initial>0;
    }
    return true;
}
// An amount knob with an empty, unnormalled socket cannot change the sound, nor can one whose socket is unheard.
inline bool idleAmount(const GraphSpec& g,const NodeSpec& n,const std::string& parameter){
    const auto* l=amountLink(n.type,parameter);
    return l&&((!l->normalled&&!socketPatched(g,n.id,l->socket))||!socketHeard(n,l->socket));
}
// The knob an idle amount knob's movement should move instead: "brightness_amt" -> "brightness".
inline std::string baseControl(const NodeSpec& n,const std::string& amount){
    if(amount=="structure_amt")return "structure";
    if(amount.size()>4&&amount.compare(amount.size()-4,4,"_amt")==0){
        const auto base=amount.substr(0,amount.size()-4);
        const auto& ps=panel(n.type).parameters;
        if(std::any_of(ps.begin(),ps.end(),[&](const Parameter& p){return p.id==base;}))return base;
    }
    return {};
}
// Sockets a CV cable may use: control sockets that shape the sound. Pitch, gates, triggers, notes and
// state switches stay with the player.
inline bool cvSocket(const Port& p){
    if(p.type!=SignalType::Control)return false;
    static const char* never[]={"v_oct","gate","trig","strum","notes","freeze","seed","assign","level","model","play","clock","reset","sync","hold","reverse","ping","chord"};
    return std::none_of(std::begin(never),std::end(never),[&](const char* w){return p.id==w;});
}

class PatchVariation {
public:
    using FavouriteRanges=std::map<std::pair<std::string,std::string>,std::pair<float,float>>;
    std::shared_ptr<const FavouriteRanges> favouriteRanges;
    explicit PatchVariation(uint32_t seed) : rng(seed) {}

    std::string apply(RackDocument& d, Roll mode, const std::string& focus, RollSettings s, const Registry& registry, const std::vector<std::string>& displayed={}) {
        const auto local=d.diceRanges.find(focus);
        const bool custom=mode==Roll::module && local!=d.diceRanges.end();
        if(custom){
            const auto& range=local->second;
            if(!range.valid())throw std::invalid_argument("Invalid module dice settings");
            if(range.amountMax==0)throw std::invalid_argument("Module dice amount is 0");
            s.amount=integer(std::max(1,range.amountMin),range.amountMax);   // a 0% minimum never fails a draw
            s.perFamily=false;s.share=false;
            s.controlsMin=range.countMin;
            s.controlsMax=range.countMax;
        }
        s.validate();
        const auto active=compileGraph(d.graph,registry).nodes;
        if(mode==Roll::deviceRouting)return deviceRouting(d,active,registry,s,focus);
        if(mode==Roll::chain) return chain(d,active,registry,s);
        if(mode==Roll::cable) return cable(d,active,registry);
        if(mode==Roll::reroll) return reroll(d,s);
        if(mode==Roll::rerollRoutes) return rerollRoutes(d,registry,s);
        if(mode==Roll::modulation) return modulation(d,active,registry,s);
        if(mode==Roll::cv) return cvCable(d,active,registry,s);
        if(mode==Roll::repair) return repairSilent(d);
        std::vector<int> modules;
        for(int i=0;i<int(d.graph.nodes.size());++i){
            const auto& n=d.graph.nodes[size_t(i)];
            if(locked(d,n.id)) continue;
            const int family=rollFamily(n.type);
            if(mode==Roll::module){
                if(n.id!=focus)continue; // An explicit die targets this instance regardless of group inclusion.
            }else{
                if(family<0 || std::find(active.begin(),active.end(),i)==active.end()) continue;
                // Request 213: roll-made LFOs belong to the routing. Vary patch leaves them alone unless
                // its routing option is on; their depth and rate otherwise change every route they feed.
                if(mode==Roll::patch && rollMovement(n.id))continue; // Routing rolls replace these LFOs separately.
                if(s.weight(family)==0) continue;
            }
            if(canRoll(d,n)) modules.push_back(i);
        }
        if(modules.empty()){
            const auto it=std::find_if(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==focus;});
            if(mode==Roll::module&&it!=d.graph.nodes.end()&&it->bypassed)throw std::invalid_argument("This module is bypassed");
            throw std::invalid_argument(mode==Roll::module&&locked(d,focus)?"This module is locked":"No variable controls in this selection");
        }
        // Keep the existing count and LFO draws. In even mode the remaining slots
        // can be occupied by any eligible non-LFO instance with the same probability.
        std::vector<int> evenPool;
        if(s.evenDevices && (mode==Roll::patch || mode==Roll::subset))
            for(int i:modules)if(d.graph.nodes[size_t(i)].type!="mod.lfo")evenPool.push_back(i);
        if(mode==Roll::patch&&s.modulesMax<RollSettings::kAllModules){
            // Request 205: Vary patch rolls Modules min-max of the eligible modules, chosen by family Chance.
            const int count=std::min(int(modules.size()),integer(s.modulesMin,s.modulesMax));
            std::vector<int> chosen;
            while(int(chosen.size())<count){const int i=weighted(d,modules,s);chosen.push_back(i);modules.erase(std::find(modules.begin(),modules.end(),i));}
            modules=std::move(chosen);
        }else if(mode==Roll::patch){
            // All: each module joins with its family's Chance; at least one always does.
            std::vector<int> joined;
            for(int i:modules)if(chance(s.families[size_t(rollFamily(d.graph.nodes[size_t(i)].type))].chance))joined.push_back(i);
            if(joined.empty())joined.push_back(weighted(d,modules,s));
            modules=std::move(joined);
        }else if(mode==Roll::subset){
            if(int(modules.size())<s.modulesMin) throw std::invalid_argument("Fewer eligible modules than the minimum");
            const int count=integer(s.modulesMin,std::min(s.modulesMax,int(modules.size())));
            std::vector<int> chosen;
            while(int(chosen.size())<count){const int i=weighted(d,modules,s);chosen.push_back(i);modules.erase(std::find(modules.begin(),modules.end(),i));}
            modules=std::move(chosen);
        }
        if(!evenPool.empty()){
            auto count=std::count_if(modules.begin(),modules.end(),[&](int i){return d.graph.nodes[size_t(i)].type!="mod.lfo";});
            if(count>0 && size_t(count)<evenPool.size()){
                std::shuffle(evenPool.begin(),evenPool.end(),rng);
                auto next=evenPool.begin();
                for(int& i:modules)if(d.graph.nodes[size_t(i)].type!="mod.lfo")i=*next++;
            }
        }
        int edits=0,models=0,sequences=0;
        for(int i:modules){
            auto& n=d.graph.nodes[size_t(i)];
            if(n.type.rfind("seq.",0)==0){
                // Roll seq's Keep mode: the phrase keeps its pitch set and rhythmic identity.
                juce::Random random(juce::int64(integer(0,std::numeric_limits<int>::max())));
                const auto before=n.parameters;const auto data=n.performance;
                try{
                    auto proposal=rollSequence(n,false,random);
                    if(custom)applyScoreEdits(d,n,proposal,s);
                    else n=std::move(proposal);
                }catch(const std::exception&){continue;}
                // The score roll can introduce sparse parameter overrides. Restore locked
                // keys to their exact prior representation, including an absent override.
                for(auto it=n.parameters.begin();it!=n.parameters.end();){
                    if(!locked(d,n.id,it->first)){++it;continue;}
                    const auto old=std::find_if(before.begin(),before.end(),[&](const auto& v){return v.first==it->first;});
                    if(old==before.end())it=n.parameters.erase(it);
                    else {it->second=old->second;++it;}
                }
                if(n.parameters!=before||n.performance!=data)++sequences;
                continue;
            }
            const int family=rollFamily(n.type);
            const bool shapeSound=mode==Roll::patch && (family==kSources || family==kResonators || family==kFilters || family==kEffects);
            edits+=vary(d,n,depth(s,family),s,displayed,shapeSound);
            if(n.type=="drum.machine" && varyDrumPart(d,n,s))++sequences;
            if(!custom && chance(s.modelChance))models+=switchModel(d,n);
        }
        // Request 214: with the option on, Vary patch also rerolls the routes made by rolls, or adds routes
        // from the LFO range when there are none. Without it, routing is never touched (request 213).
        std::string routing;
        if(mode==Roll::patch&&s.varyRoutes){
            std::string sequencer;
            for(int i:modules)if(isSequencerModule(d.graph.nodes[size_t(i)].type)){
                sequencer=d.graph.nodes[size_t(i)].id;break;
            }
            const bool generated=std::any_of(d.graph.modulations.begin(),d.graph.modulations.end(),[&](const Modulation& m){
                return rollMovement(m.source.node)&&!locked(d,m.source.node)&&!locked(d,m.destination.node,m.destination.port);});
            // Optional wiring is independent of the score and parameter edits. Only
            // publish a wiring proposal once both its additions and removals validate.
            auto tryWiring=[&](auto edit){
                auto trial=d;
                try{
                    auto description=edit(trial);
                    compileGraph(trial.graph,registry);
                    d.graph=std::move(trial.graph);
                    routing+=(routing.empty()?"":"; ")+description;
                }catch(const std::invalid_argument&){}
            };
            tryWiring([&](RackDocument& trial){return generated?rerollRoutes(trial,registry,s):
                modulation(trial,compileGraph(trial.graph,registry).nodes,registry,s,true);});
            if(!sequencer.empty())tryWiring([&](RackDocument& trial){
                return deviceRouting(trial,compileGraph(trial.graph,registry).nodes,registry,s,sequencer);
            });
        }
        if(!edits&&!models&&!sequences&&routing.empty()) throw std::invalid_argument(depth(s,-1)==0&&!s.perFamily?"Amount is 0: nothing to change":"No controls changed");
        std::string out="Varied "+std::to_string(edits)+" controls across "+std::to_string(modules.size())+" module(s)";
        if(!routing.empty())out+="; "+routing;
        if(models)out+=", switched "+std::to_string(models)+" model or mode setting(s)";
        if(sequences)out+=", re-rolled "+std::to_string(sequences)+" sequence(s)";
        return out;
    }

    static const std::vector<std::string>& sourceDevices(){
        static const auto ids=[]{
            std::vector<std::string> out;
            for(const auto& device:panels())if(rollFamily(device.type)==kSources)out.push_back(device.type);
            return out;
        }();
        return ids;
    }

    std::string drawStarter(const RollSettings& s){
        const auto& sources=sourceDevices();
        static const std::vector<std::string> resonators={"resonator.modal_synth","resonator.physical"};
        const int sw=s.weight(kSources),rw=s.weight(kResonators);
        if(sw+rw==0)throw std::invalid_argument("Include Sources or Resonators with a chance above zero");
        if(s.evenDevices){
            std::vector<std::string> pool;
            if(sw){pool=sources;pool.emplace_back("analog.pad");}
            if(rw)pool.insert(pool.end(),resonators.begin(),resonators.end());
            return pick(pool);
        }
        if(integer(1,sw+rw)>sw)return pick(resonators);
        if(chance(50))return "analog.pad";
        return pick(sources);
    }

    // Request 186: a complete new patch from the included families. A voice that plays from notes
    // alone, a sequencer if Sequencers are included, processors and effects as a chain, and movements
    // if Modulation is included; every module rolled inside the ranges. The caller listens to it.
    RackDocument generate(const RollSettings& s,const Registry& registry,std::string& summary,const std::string& starter={}){
        s.validate();
        const int budget=integer(s.modulesMin,std::min(s.modulesMax,8));
        const auto voiceType=starter.empty()?drawStarter(s):starter;
        if(voiceType=="analog.pad")return generatePad(s,registry,summary);
        RackDocument d;
        d.tempo=float(integer(64,116));d.view="modular";
        NodeSpec voice{"voice",voiceType,{}};
        const bool drums=voiceType=="drum.machine";
        if(voiceType=="sample.grain")d.samples[voice.id]={"builtin:vowels","builtin-vowels-v1",{}};
        if(voiceType=="sample.player")d.samples[voice.id]={"builtin:click","builtin-click-v1",{}};
        if(voiceType=="spectral.engine"){
            d.spectral[voice.id]=spectralPreset(spectralDemoPatch());
            const auto values=partials::liveValues(d.spectral[voice.id]->patch);
            const auto& parameters=panel(voiceType).parameters;
            for(size_t i=0;i<values.size();++i)
                voice.parameters.emplace_back(parameters[i].id,std::clamp(values[i],parameters[i].minimum,parameters[i].maximum));
        }
        if(drums){
            const int kit=integer(0,int(drum::factoryKitNames().size())-1);
            auto starter=optidrummerStarter(55+kit);
            voice=std::move(starter.graph.nodes.front());
            const auto kitId=voice.id;
            voice.id="voice";
            for(const auto& entry:starter.samples)
                if(entry.first.compare(0,kitId.size(),kitId)==0)d.samples[voice.id+entry.first.substr(kitId.size())]=entry.second;
            d.tempo=starter.tempo;
            d.gain=starter.gain;
        }
        vary(d,voice,depth(s,rollFamily(voiceType)),s);
        if(drums)varyDrumPart(d,voice,s);
        if(chance(s.modelChance))switchModel(d,voice);
        d.graph.nodes.push_back(voice);
        const auto& outputs=definition(registry,voiceType).outputs;
        d.graph.outputs={{voice.id,outputs.front().id}};
        int free=budget-1;
        Endpoint sequence;
        if(!drums && free && chance(s.weight(kSequencers)))
            sequence=addSequence(d,registry,voice.id,free);
        if(!drums && free && chance(s.weight(kEnvelopes)) && (chance(40)||(!s.weight(kFilters)&&!s.weight(kEffects)&&!s.weight(kModulation)))){
            const auto targets=controls(d,voice);
            if(!targets.empty() || (free>=2 && outputs.front().channels==1)){
                NodeSpec env{"envelope",pick(std::vector<std::string>{"analog.env","spectral.adsr","spectral.ahdsfr"}),{}};
                vary(d,env,depth(s,kEnvelopes),s);
                d.graph.nodes.push_back(env);
                if(!sequence.node.empty())d.graph.connections.push_back({sequence,{env.id,"notes"}});
                if(free>=2 && outputs.front().channels==1 && (targets.empty() || chance(50))){
                    d.graph.nodes.push_back({"amp","utility.vca",{}});
                    d.graph.connections.push_back({d.graph.outputs.front(),{"amp","in"}});
                    d.graph.connections.push_back({{env.id,"out"},{"amp","gain"}});
                    d.graph.outputs={{"amp","out"}};--free;
                }else d.graph.modulations.push_back({{env.id,"out"},{voice.id,pick(targets)->id},real(.10f,.32f)});
                --free;
            }
        }
        // LFOs have their own range and do not use the module budget (request 205).
        addControlDevice(d,registry,s,free);
        const bool movements=s.routesMax>0&&chance(s.weight(kModulation));
        const bool processorsAllowed=s.weight(kFilters)||s.weight(kResonators)||s.weight(kEffects);
        // Use a channel converter only with room for a processor on its far side.
        if(free>=2 && processorsAllowed && chance(25)){
            const auto output=d.graph.outputs.front();
            const bool stereo=outputs.front().channels==2;
            d.graph.nodes.push_back({"channels",stereo?"utility.downmix":"utility.stereo",{}});
            d.graph.connections.push_back({output,{"channels",stereo?"in":"left"}});
            if(!stereo)d.graph.connections.push_back({output,{"channels","right"}});
            d.graph.outputs={{"channels","out"}};--free;
        }
        // A dry/processed mix needs two different signal paths.
        const bool parallel=free>=2 && processorsAllowed && chance(25);
        auto dry=d.graph.outputs.front();
        if(parallel)--free;
        if(free && (s.weight(kFilters)||s.weight(kResonators)||s.weight(kEffects))){
            auto processors=s;processors.modulesMin=processors.modulesMax=free;
            chain(d,compileGraph(d.graph,registry).nodes,registry,processors);
        }
        if(parallel){
            const auto wet=d.graph.outputs.front();
            if(wet.node!=dry.node || wet.port!=dry.port){
                const auto& node=*std::find_if(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==dry.node;});
                const auto& ports=definition(registry,node.type).outputs;
                const auto port=std::find_if(ports.begin(),ports.end(),[&](const Port& x){return x.id==dry.port;});
                d.graph.nodes.push_back({"blend",port->channels==2?"utility.stereo_mix":"utility.mix",{{"gain_a",.4f},{"gain_b",.6f}}});
                d.graph.connections.push_back({dry,{"blend","a"}});d.graph.connections.push_back({wet,{"blend","b"}});
                d.graph.outputs={{"blend","out"}};
            }
        }
        if(movements){
            auto lfo=s;lfo.routesMin=integer(s.routesMin,s.routesMax);lfo.routesMax=lfo.routesMin;
            if(lfo.routesMin>0)try{modulation(d,compileGraph(d.graph,registry).nodes,registry,lfo);}catch(const std::invalid_argument&){}
        }
        const int lfoCount=int(std::count_if(d.graph.nodes.begin(),d.graph.nodes.end(),[](const NodeSpec& n){return rollMovement(n.id);}));
        if(int(d.graph.nodes.size())-lfoCount<s.modulesMin)
            throw std::invalid_argument("Include another processor family or lower the module minimum");
        compileGraph(d.graph,registry);
        d.info.name=panel(voiceType).name+" variation";
        d.info.category=drums?"Drums":"Template";d.info.tags={"generated"};
        summary=panel(voiceType).name;
        if(drums)summary+=" / "+drum::factoryKitNames().at(size_t(saved(voice,*findParameter(voiceType,"kit"))));
        for(const auto& node:d.graph.nodes)if(node.id!=voice.id)summary+=", "+panel(node.type).name;
        d.info.description=summary;
        return d;
    }

    // Modules a generated patch spends from its budget: LFO movements are separate (request 205) and the
    // analog pad voice counts as one module however many nodes it has (request 206).
    static int budgetCount(const RackDocument& d){
        int count=int(std::count_if(d.graph.nodes.begin(),d.graph.nodes.end(),[](const NodeSpec& n){return !rollMovement(n.id);}));
        if(std::none_of(d.graph.nodes.begin(),d.graph.nodes.end(),[](const NodeSpec& n){return n.type=="voice.mix";}))return count;
        for(int model=0;model<4;++model){
            const auto pad=padPatch(model);
            if(std::all_of(pad.nodes.begin(),pad.nodes.end(),[&](const NodeSpec& p){return std::any_of(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==p.id&&n.type==p.type;});}))
                return count-int(std::count_if(pad.nodes.begin(),pad.nodes.end(),[](const NodeSpec& n){return !rollMovement(n.id);}))+1;
        }
        return count;
    }
    // Request 206: the analog pad voice of the factory pads (two VCOs, filter, envelopes and VCA into the
    // voice mixer, with chorus or delay and reverb). Every module is rolled inside the ranges; the voice
    // structure is kept. The pad counts as one module of the budget.
    RackDocument generatePad(const RollSettings& s,const Registry& registry,std::string& summary){
        static const char* names[4]={"OB-style swell","Prophet-style poly-mod","Xpander-style unison","Just-intonation drone"};
        const int model=integer(0,3);
        RackDocument d;d.tempo=float(integer(64,116));d.view="panel";
        d.graph=padPatch(model);
        d.panel=padPanel(model);
        for(auto& n:d.graph.nodes){
            if(n.type=="voice.mix"||n.type=="mod.wheel")continue;
            if(!sourceRateAllowed(n,s))store(n,lfoRateParameter(),logRate(s));
            vary(d,n,depth(s,rollFamily(n.type)),s);
            if(chance(s.modelChance))switchModel(d,n);
        }
        summary=std::string("Analog pad (")+names[model]+")";
        int free=integer(s.modulesMin,std::min(s.modulesMax,8))-1;
        if(free>0&&chance(s.weight(kSequencers))){
            addSequence(d,registry,"voices",free);
            summary+=", "+panel(d.graph.nodes.back().type).name;
        }
        addControlDevice(d,registry,s,free);
        if(free>0&&(s.weight(kFilters)||s.weight(kResonators)||s.weight(kEffects))){
            auto processors=s;processors.modulesMin=processors.modulesMax=free;
            try{const auto added=chain(d,compileGraph(d.graph,registry).nodes,registry,processors);summary+=", "+added.substr(added.find(':')+2);}catch(const std::invalid_argument&){}
        }
        if(s.routesMax>0&&chance(s.weight(kModulation))){
            auto lfo=s;lfo.routesMin=integer(s.routesMin,s.routesMax);lfo.routesMax=lfo.routesMin;
            if(lfo.routesMin>0)try{modulation(d,compileGraph(d.graph,registry).nodes,registry,lfo);summary+=", with movement";}catch(const std::invalid_argument&){}
        }
        compileGraph(d.graph,registry);
        if(budgetCount(d)<s.modulesMin)throw std::invalid_argument("The pad could not reach the minimum module count");
        d.info.name="Analog pad variation";d.info.category="Pad";d.info.tags={"generated"};d.info.description=summary;
        return d;
    }

    // Normalised position of a value in a parameter's range (logarithmic controls in log space).
    static float normalise(const Parameter& p,float v){
        if(p.maximum<=p.minimum)return 0;
        if(p.logarithmic&&p.minimum>0)return std::clamp(float(std::log(v/p.minimum)/std::log(p.maximum/p.minimum)),0.f,1.f);
        if(p.logarithmic&&p.minimum==0)return std::clamp(float(std::log1p(std::max(0.f,v)/.003f)/std::log1p(p.maximum/.003f)),0.f,1.f);
        return std::clamp((v-p.minimum)/(p.maximum-p.minimum),0.f,1.f);
    }
    static float denormalise(const Parameter& p,float n){
        n=std::clamp(n,0.f,1.f);float v;
        if(p.logarithmic&&p.minimum>0)v=p.minimum*std::exp(n*std::log(p.maximum/p.minimum));
        else if(p.logarithmic&&p.minimum==0)v=.003f*std::expm1(n*std::log1p(p.maximum/.003f));
        else v=p.minimum+n*(p.maximum-p.minimum);
        if(p.step>=1)v=float(p.minimum+std::round((v-p.minimum)/p.step)*p.step);
        return std::clamp(v,p.minimum,p.maximum);
    }
    // Feedback and resonance stop at 85% of their range, as Optimystery's LFO targets do.
    static bool capped(const std::string& id){return id.find("feedback")!=std::string::npos||id.find("resonance")!=std::string::npos||id=="regen";}
    static constexpr float kCap=.85f;
    static bool locked(const RackDocument& d,const std::string& node,const std::string& parameter={}){
        return d.rollLocks.count(node)||(!parameter.empty()&&d.rollLocks.count(node+"."+parameter));
    }
    // Tuning, output level and gain stay with the player.
    static bool tuning(const std::string& k){
        return k=="transpose"||k=="coarse"||k=="fine"||k=="pitch"||k=="frequency"||k.find("tune")!=std::string::npos||k.find("octave")!=std::string::npos||k=="detune";
    }
    static bool level(const std::string& k){
        return k=="main_volume"||k=="level"||k=="volume"||k=="output"||k.find("gain")!=std::string::npos;
    }
    // The public panel reserves controls for twelve lanes. Kits use different subsets.
    static const std::vector<drum::Role>& drumRoles(int kit){
        static const auto roles=[]{
            std::vector<std::vector<drum::Role>> result;
            for(const auto& name:drum::factoryKitNames()){
                const auto factory=drum::factoryKit(name,[](const std::string&){return drum::SamplePtr{};});
                auto& row=result.emplace_back();
                for(const auto& lane:factory.lanes)row.push_back(lane.role);
            }
            return result;
        }();
        return roles.at(size_t(kit));
    }
    static std::array<bool,drumLanes> drumRollLanes(const GraphSpec& graph,const NodeSpec& n){
        const auto& ps=panel(n.type).parameters;
        const int kit=int(std::lround(saved(n,ps[DrumKit])));
        const auto arrangement=n.drum?n.drum:drumFactoryArrangement(kit);
        const int loop=int(std::lround(saved(n,ps[DrumPart])))-1;
        const bool external=saved(n,ps[DrumRun])<=.5f || std::any_of(graph.connections.begin(),graph.connections.end(),
            [&](const Connection& c){return c.destination.node==n.id && c.destination.port=="notes";});
        std::array<bool,drumLanes> active{};
        for(int i=0;i<std::min(drumLanes,int(drumRoles(kit).size()));++i){
            if(saved(n,ps[drumIndex(i,DrumMute)])>.5f || saved(n,ps[drumIndex(i,DrumLaneLevel)])<=0)continue;
            auto heard=[&](int part){
                if(arrangement->parts.empty())return false;
                const auto& lane=arrangement->parts[size_t(std::clamp(part,0,int(arrangement->parts.size())-1))].lanes[size_t(i)];
                return lane.hits()>0 || lane.evolve.euclidMax>0;
            };
            active[size_t(i)]=external || (loop>=0?heard(loop):std::any_of(arrangement->song.begin(),arrangement->song.end(),
                [&](const drum::SongEntry& entry){return heard(entry.part);}));
        }
        return active;
    }
    // Braids stores these graded sound settings as integer menu positions. Dice can
    // edit them at their native resolution. Continuous modulation uses its own pool.
    static bool gradedTimbre(const GraphSpec& g,const NodeSpec& n,const std::string& k){
        if(n.type!="osc.skein")return false;
        if(k=="bits" || k=="rate" || k=="signature")return true;
        if(k!="env_fm" && k!="env_timbre" && k!="env_color" && k!="env_attack" && k!="env_decay")return false;
        auto on=[&](const char* id){return saved(n,*findParameter(n.type,id))>0;};
        const bool trig=socketPatched(g,n.id,"trig"),pitch=socketPatched(g,n.id,"v_oct");
        const bool notes=socketPatched(g,n.id,"notes") || (!trig && !pitch);
        if(!(trig || (notes && !on("keys")) || (on("trig_source") && (pitch || notes))))return false;
        if(k=="env_attack" || k=="env_decay")return on("env_vca") || on("env_fm") || on("env_timbre") || on("env_color");
        return true;
    }
    // Continuous destinations, plus graded settings for direct value edits.
    static std::vector<const Parameter*> controls(const RackDocument& d,const NodeSpec& n,bool valueEdits=false){
        std::vector<const Parameter*> visible,other;
        if(n.type.rfind("seq.",0)==0||n.bypassed)return visible;   // a bypassed module is not heard
        const auto& specs=panel(n.type).parameters;
        auto spectral=n.type=="spectral.engine"?effectiveSpectral(d,n.id):SpectralPtr{};
        std::array<bool,drumLanes> lanes{};
        if(n.type=="drum.machine")lanes=drumRollLanes(d.graph,n);
        for(const auto& p:specs){
            if(n.type=="drum.machine"){
                const auto index=&p-specs.data();
                if(index>=DrumGlobalCount && !lanes[size_t(index-DrumGlobalCount)/DrumLaneControlCount])continue;
            }
            const auto& k=p.id;
            if(locked(d,n.id,k)||idleAmount(d.graph,n,k))continue;
            if(n.type=="mod.polarizer" && (k=="bias" || k=="depth")
                && !socketPatched(d.graph,n.id,"a") && !socketPatched(d.graph,n.id,"b"))continue;
            if(n.type=="filter.morph" && k=="morph"){
                auto mixOut=[&](const Endpoint& port){return port.node==n.id && port.port=="out";};
                const bool used=std::any_of(d.graph.outputs.begin(),d.graph.outputs.end(),mixOut)
                    || std::any_of(d.graph.connections.begin(),d.graph.connections.end(),[&](const Connection& c){return mixOut(c.source);});
                if(!used)continue;
            }
            if(n.type=="mod.segments" && !spansControl(d.graph,n,k))continue;
            if(spectral){
                const int index=int(&p-specs.data());
                if(index>=partials::kLiveControls || !spectralParameterActive(spectral->patch,index))continue;
            }
            const bool stepped=(p.step>=1 && p.maximum-p.minimum<=128) || !p.choices.empty();
            if(stepped && !(valueEdits && gradedTimbre(d.graph,n,k)))continue;
            // A socket attenuator scales the incoming signal, even if its ID says "gain" or "octaves".
            if((tuning(k) || level(k)) && !amountLink(n.type,k))continue;
            if(n.type=="sample.player" && (k=="start" || k=="end" || k.find("loop")!=std::string::npos)) continue;
            // Request 245: Carillon's forbidden-note mask and stored Q-lock values are state, not sound controls.
            if(n.type=="resonator.carillon" && (k=="forbidden" || k.rfind("qhold",0)==0)) continue;
            if(k.rfind("step",0)==0) continue;
            // Loaded Spectral presets can carry controls absent from the sparse node overrides.
            // Only vary an explicitly stored control so its saved starting value is known.
            if(n.type=="spectral.engine" && std::none_of(n.parameters.begin(),n.parameters.end(),[&](const auto& e){return e.first==k;})) continue;
            (shown(d,n.id,k)?visible:other).push_back(&p);
        }
        visible.insert(visible.end(),other.begin(),other.end());
        return visible;
    }
    // Model, mode, shape and quality selectors. Momentary and state switches never roll.
    static std::vector<const Parameter*> choices(const RackDocument& d,const NodeSpec& n){
        std::vector<const Parameter*> out;
        if(n.type.rfind("seq.",0)==0)return out;
        for(const auto& p:panel(n.type).parameters){
            const auto& k=p.id;
            const bool stepped=!p.choices.empty()||(p.step>=1&&p.maximum-p.minimum<=128);
            if(!stepped||p.maximum<=p.minimum||locked(d,n.id,k))continue;
            const bool filterChoice=(n.type=="resonator.carillon" && k=="filter")
                || (n.type=="analog.filter" && (k=="pole_mix" || (k=="band"
                    && saved(n,*findParameter(n.type,"pole_mix"))==0 && saved(n,*findParameter(n.type,"poles"))==0)));
            const bool model=filterChoice||k.find("model")!=std::string::npos||k=="mode"||k.find("_mode")!=std::string::npos||k=="wave"||k=="shape"
                ||k=="quality"||k=="poles"||k=="ominous"||k=="string_synth"||k=="polyphony"||k.find("type")!=std::string::npos;
            static const char* never[]={"run_mode","blend_target","assign","play","seed","freeze","hold","lock","notes","range","root",
                                        "octave","tuning","keyboard","division","scale","traversal","steal","voices","unison","retrigger","buttons"};
            if(!model||std::any_of(std::begin(never),std::end(never),[&](const char* w){return k.find(w)!=std::string::npos;}))continue;
            if(n.type=="resonator.carillon" && (k=="odds_mode"||k=="evens_mode"))continue;   // 135|1 and 246|6 switches, request 245
            // Request 268: Agate's reset mode changes what the Jitter and Steps inputs do; it is wiring, not sound.
            if(n.type=="mod.random_sampler" && k=="reset_mode")continue;
            if(n.type=="mod.poly_slope" && k=="mode" && !socketPatched(d.graph,n.id,"trig")
                && !socketPatched(d.graph,n.id,"clock") && !socketPatched(d.graph,n.id,"clk_audio"))continue;
            out.push_back(&p);
        }
        return out;
    }
    static bool shown(const RackDocument& d,const std::string& node,const std::string& k){
        for(const auto& section:d.panel.sections)for(const auto& c:section.controls)if(c.node==node&&c.parameter==k)return true;
        return false;
    }
    static int spansGroup(const GraphSpec& g,const NodeSpec& n,int column){
        for(int i=column;i>=1;--i)if(socketPatched(g,n.id,"gate"+std::to_string(i)))return i;
        return 0;
    }
    static bool spansOutput(const GraphSpec& g,const NodeSpec& n,int col){
        if(spansGroup(g,n,col))return true;
        const auto key=std::to_string(col);
        return saved(n,*findParameter(n.type,"type"+key))!=0 || saved(n,*findParameter(n.type,"loop"+key))!=0;
    }
    static bool spansControl(const GraphSpec& g,const NodeSpec& n,const std::string& key){
        const int col=key.back()-'0';
        if(col<1||col>6)return false;
        const int gate=spansGroup(g,n,col);
        if(!gate && !spansOutput(g,n,col))return false;
        int first=gate?gate:col,last=col;
        if(gate)while(last<6 && !socketPatched(g,n.id,"gate"+std::to_string(last+1)))++last;
        const auto groupUsed=[&](const Endpoint& src){
            return src.node==n.id && src.port.size()==4 && src.port.compare(0,3,"out")==0 &&
                src.port.back()-'0'>=first && src.port.back()-'0'<=last;
        };
        if(std::none_of(g.connections.begin(),g.connections.end(),[&](const auto& c){return groupUsed(c.source);}) &&
           std::none_of(g.modulations.begin(),g.modulations.end(),[&](const auto& m){return groupUsed(m.source);}))return false;
        if(!gate || key.rfind("pot",0)!=0 || saved(n,*findParameter(n.type,"type"+std::to_string(col)))!=2)return true;
        if(last==gate || !saved(n,*findParameter(n.type,"loop"+std::to_string(col))))return true;
        for(int i=gate;i<=last;++i)if(i!=col && saved(n,*findParameter(n.type,"loop"+std::to_string(i))))return true;
        return false;
    }
    static bool pulsePort(const std::string& id){
        return id=="t1"||id=="t2"||id=="t3"||id=="grain"||id.find("gate")!=std::string::npos;
    }
    static bool scoreOutput(const NodeSpec& n,const std::string& id){
        if(n.type!="seq.performance" || !n.performance || id.size()<4 || id[0]!='t' || id[1]<'1' || id[1]>'4')return true;
        const int lane=id[1]-'1';
        const auto& track=n.performance->tracks[size_t(lane)];
        auto carriesSignal=[&](int bank){
            const auto& pattern=track.patterns[size_t(bank)];
            return std::any_of(pattern.steps.begin()+pattern.first,pattern.steps.begin()+pattern.last+1,[&](const PerformanceStep& step){
                if(id.compare(3,std::string::npos,"cv")==0)return step.cv!=0;
                if(id.compare(3,std::string::npos,"bend")==0)return step.on && step.slide>0;
                return step.on && step.chance>0;
            });
        };
        if(saved(n,panel(n.type).parameters[PerfChain])<.5f)return carriesSignal(track.initial);
        for(int i=n.performance->chainFirst;i<=n.performance->chainLast;++i)
            if(carriesSignal(n.performance->chain[size_t(i)].patterns[size_t(lane)]))return true;
        return false;
    }
    static std::vector<std::string> controlOutputs(const GraphSpec& g,const NodeSpec& n,const ModuleType& t){
        std::vector<std::string> result;
        if(n.bypassed)return result;
        for(const auto& port:t.outputs){
            if(!scoreOutput(n,port.id) || port.type!=SignalType::Control || pulsePort(port.id) || port.id=="pitch")continue;
            if(n.type=="mod.segments" && !spansOutput(g,n,port.id.back()-'0'))continue;
            result.push_back(port.id);
        }
        return result;
    }
    static bool canRoll(const RackDocument& d,const NodeSpec& n){
        return !locked(d,n.id) && !n.bypassed && (isSequencerModule(n.type) || !controls(d,n,true).empty() || !choices(d,n).empty());
    }
    static bool rollMovement(const std::string& id){return id.rfind("movement_",0)==0;}
    // Modules that run once per voice: everything feeding the voice mixer, up to a once-per-rack module
    // (the runtime's own rule). Such a module cannot feed or modulate anything after the mixer.
    static std::set<std::string> voiceNodes(const GraphSpec& g,const Registry& registry){
        std::set<std::string> voice;std::string mixer;
        for(const auto& n:g.nodes)if(n.type=="voice.mix")mixer=n.id;
        if(mixer.empty())return voice;
        auto typeOf=[&](const std::string& id)->std::string{for(const auto& n:g.nodes)if(n.id==id)return n.type;return {};};
        auto event=[&](const Endpoint& e){
            for(const auto& t:registry)if(t.id==typeOf(e.node))for(const auto& p:t.inputs)if(p.id==e.port)return p.type==SignalType::Event;
            return false;};
        std::vector<std::string> stack;
        for(const auto& c:g.connections)if(c.destination.node==mixer&&!event(c.destination))stack.push_back(c.source.node);
        while(!stack.empty()){
            const auto id=stack.back();stack.pop_back();
            if(voice.count(id)||isGlobalOnly(typeOf(id)))continue;
            voice.insert(id);
            for(const auto& c:g.connections)if(c.destination.node==id&&!event(c.destination))stack.push_back(c.source.node);
        }
        return voice;
    }

private:
    std::mt19937 rng;
    int integer(int lo,int hi){return std::uniform_int_distribution<int>(lo,hi)(rng);}
    float real(float lo,float hi){return lo>=hi?lo:std::uniform_real_distribution<float>(lo,hi)(rng);}
    bool chance(int percent){return percent>=100||(percent>0&&integer(1,100)<=percent);}
    template<class T> const T& pick(const std::vector<T>& list){return list[size_t(integer(0,int(list.size())-1))];}

    Endpoint addSequence(RackDocument& d,const Registry& registry,const std::string& target,int& free){
        std::vector<std::string> types;
        for(const auto& t:registry)
            if(t.id.rfind("seq.",0)==0 && t.id!="seq.chord_arp")types.push_back(t.id);
        const auto type=pick(types);
        juce::Random random(integer(1,std::numeric_limits<int>::max()));
        d.graph.nodes.push_back(rollSequence({"sequence",type,{}},true,random));
        const auto& outputs=definition(registry,type).outputs;
        auto port=std::find_if(outputs.begin(),outputs.end(),[](const Port& p){return p.id=="all_notes";});
        if(port==outputs.end())port=std::find_if(outputs.begin(),outputs.end(),[](const Port& p){return p.type==SignalType::Event;});
        if(port==outputs.end())throw std::invalid_argument("Sequencer has no note output");
        Endpoint notes{"sequence",port->id};--free;
        if(free && chance(20)){
            d.graph.nodes.push_back(rollSequence({"arp","seq.chord_arp",{}},true,random));
            d.graph.connections.push_back({notes,{"arp","chord"}});
            notes={"arp","notes"};--free;
        }
        d.graph.connections.push_back({notes,{target,"notes"}});
        return notes;
    }

    // These generators can produce CV without player input. Count them as devices;
    // ordinary roll-created LFOs still follow the separate movement range.
    void addControlDevice(RackDocument& d,const Registry& registry,const RollSettings& s,int& free){
        if(!free || !chance(s.weight(kModulation)) || !chance(50))return;
        std::vector<Endpoint> targets;
        for(const auto& n:d.graph.nodes){
            const int family=rollFamily(n.type);
            if(family<0 || !s.weight(family) || family==kModulation || family==kSequencers)continue;
            for(auto* p:controls(d,n))targets.push_back({n.id,p->id});
        }
        if(targets.empty())return;
        const auto target=pick(targets);
        std::vector<std::string> types;
        for(const auto& t:registry)if(rollFamily(t.id)==kModulation && t.id!="mod.lfo" && t.id!="mod.wheel" && t.id!="mod.polarizer")types.push_back(t.id);
        if(types.empty())return;
        NodeSpec source{newId(d.graph,"control"),pick(types),{}};
        if(source.type=="mod.segments"){
            const auto col=std::to_string(integer(1,6));
            source.parameters={{"loop"+col,1},{"slider"+col,real(.12f,.6f)},{"pot"+col,real(.2f,.8f)}};
        }else if(source.type=="mod.poly_slope"){
            source.parameters={{"range",0},{"mode",1},{"output",2},{"shift",real(.25f,.8f)},{"frequency",real(-6,12)}};
        }
        std::vector<Endpoint> clocks;
        for(const auto& n:d.graph.nodes)if(rollFamily(n.type)==kSequencers)
            for(const auto& port:definition(registry,n.type).outputs)
                if(port.type==SignalType::Control && pulsePort(port.id) && scoreOutput(n,port.id))clocks.push_back({n.id,port.id});
        std::string port;
        if(!clocks.empty() && chance(50)){
            if(source.type=="mod.segments"){
                source.parameters={{"slider5",real(.1f,.45f)},{"slider6",real(.25f,.65f)}};
                port="gate5";
            }else port=source.type=="mod.poly_slope"?"clock":"t_clock";
            d.graph.connections.push_back({pick(clocks),{source.id,port}});
        }
        const auto outputs=controlOutputs(d.graph,source,definition(registry,source.type));
        if(outputs.empty())throw std::invalid_argument("Control generator has no active output");
        d.graph.nodes.push_back(source);
        Endpoint signal{source.id,port=="gate5"?"out5":pick(outputs)};
        if(free>=2 && chance(30)){
            NodeSpec polarizer{newId(d.graph,"control_polarizer"),"mod.polarizer",{{"gain_a",real(-.95f,-.45f)}}};
            auto env=std::find_if(d.graph.nodes.begin(),d.graph.nodes.end(),[](const NodeSpec& n){return rollFamily(n.type)==kEnvelopes;});
            if(env!=d.graph.nodes.end()){
                polarizer.parameters.emplace_back("bias",.15f);
                d.graph.connections.push_back({{env->id,"out"},{polarizer.id,"gain"}});
            }
            d.graph.nodes.push_back(polarizer);
            d.graph.connections.push_back({signal,{polarizer.id,"a"}});
            signal={polarizer.id,"out"};--free;
        }
        d.graph.modulations.push_back({signal,target,real(s.depthMin,s.depthMax)/100.f});
        --free;
    }

    static float saved(const NodeSpec& n,const Parameter& p){
        for(const auto& e:n.parameters)if(e.first==p.id)return e.second;
        return p.initial;
    }
    static void store(NodeSpec& n,const Parameter& p,float v){
        for(auto& e:n.parameters)if(e.first==p.id){e.second=v;return;}
        n.parameters.emplace_back(p.id,v);
    }
    static float depth(const RollSettings& s,int family){
        return float(s.perFamily&&family>=0?s.families[size_t(family)].warp:s.amount)/100.f;
    }
    int weighted(const RackDocument& d,const std::vector<int>& modules,const RollSettings& s){
        std::vector<int> weights;int total=0;
        for(int i:modules){const int f=rollFamily(d.graph.nodes[size_t(i)].type);const int w=f<0?0:s.weight(f);weights.push_back(w);total+=w;}
        if(total==0)return pick(modules);
        int r=integer(1,total);
        for(size_t k=0;k<modules.size();++k){r-=weights[k];if(r<=0)return modules[k];}
        return modules.back();
    }

    // Vary accents on the sounding part. Weak auxiliary hits can move into a neighbouring rest.
    // Keep bass strokes, the downbeat, and the positions and contents of programmed special hits.
    bool varyDrumPart(const RackDocument& d,NodeSpec& n,const RollSettings& s){
        const float spread=depth(s,kSources);
        if(spread<=0 || !chance(s.weight(kSequencers)) || locked(d,n.id,"part"))return false;
        const auto& ps=panel(n.type).parameters;
        if(saved(n,ps[DrumRun])<=.5f)return false;
        const int kit=int(std::lround(saved(n,ps[DrumKit])));
        const auto base=n.drum?n.drum:drumFactoryArrangement(kit);
        const int loop=int(std::lround(saved(n,ps[DrumPart])))-1;
        const int part=std::clamp(loop>=0?loop:base->song.front().part,0,int(base->parts.size())-1);
        const auto active=drumRollLanes(d.graph,n);
        struct Hit{int lane,step;};
        std::vector<Hit> hits;
        for(size_t l=0;l<drumRoles(kit).size() && l<drumLanes;++l){
            if(!active[l])continue;
            const auto role=drumRoles(kit)[l];
            if(role==drum::Role::Kick || role==drum::Role::Doum || role==drum::Role::Bayan)continue;
            const auto& lane=base->parts[size_t(part)].lanes[size_t(l)];
            for(int i=1;i<lane.length;++i){
                const auto& hit=lane.steps[size_t(i)];
                if(hit.on() && !hit.fill && !hit.of && hit.ratchet==1 && !hit.lockArtic && hit.send==0
                    && hit.macro==std::array<float,6>{})hits.push_back({int(l),i});
            }
        }
        if(hits.empty())return false;
        auto next=std::make_shared<drum::Arrangement>(*base);
        std::shuffle(hits.begin(),hits.end(),rng);
        const int count=std::min(int(hits.size()),std::max(1,int(std::lround(spread*hits.size()*.4))));
        for(int i=0;i<count;++i){
            const auto h=hits[size_t(i)];
            auto& lane=next->parts[size_t(part)].lanes[size_t(h.lane)];
            auto& hit=lane.steps[size_t(h.step)];
            const int neighbour=h.step+(chance(50)?1:-1);
            if(drumRoles(kit)[size_t(h.lane)]!=drum::Role::Dayan && hit.velocity<.8f && neighbour>0 && neighbour<lane.length &&
               lane.steps[size_t(neighbour)]==drum::Step{} && chance(int(spread*100))){
                std::swap(hit,lane.steps[size_t(neighbour)]);
            }else{
                const float delta=spread*real(.18f,.5f);
                hit.velocity=std::clamp(hit.velocity+(hit.velocity>.8f?-delta:hit.velocity<.25f?delta:chance(50)?delta:-delta),.02f,1.f);
            }
        }
        n.drum=std::move(next);
        return true;
    }

    // Each chosen control lands uniformly inside +-spread of its range around the saved value.
    int vary(const RackDocument& d,NodeSpec& n,float spread,const RollSettings& s,const std::vector<std::string>& displayed={},bool shapeSound=false){
        if(spread<=0)return 0;
        auto targets=controls(d,n,true);
        if(targets.empty())return 0;
        auto isVisible=[&](const Parameter* p){
            return displayed.empty()?shown(d,n.id,p->id):std::find(displayed.begin(),displayed.end(),p->id)!=displayed.end();
        };
        const auto split=std::stable_partition(targets.begin(),targets.end(),isVisible);
        const auto visible=size_t(split-targets.begin());
        std::shuffle(targets.begin(),targets.begin()+long(visible),rng);
        std::shuffle(targets.begin()+long(visible),targets.end(),rng);
        const int want=s.share?std::max(1,int(std::lround(double(targets.size())*integer(s.shareMin,s.shareMax)/100.0)))
                              :integer(s.controlsMin,s.controlsMax);
        // Mostly panel controls, sometimes a deeper one.
        if(int(visible)>=want){
            size_t deeper=visible;
            for(int k=displayed.empty()?0:1;k<want && deeper<targets.size();++k){
                if(chance(20))std::swap(targets[size_t(k)],targets[deeper++]);
            }
        }
        targets.resize(std::min(targets.size(),size_t(want)));
        int edits=0;
        for(const auto* p:targets){
            const float old=saved(n,*p);
            if(n.type=="mod.lfo" && p->id=="rate"){
                const float centre=std::log(std::clamp(old,s.rateMin,s.rateMax));
                const float low=std::log(s.rateMin),high=std::log(s.rateMax);
                const float reach=spread*(high-low);
                const float hz=std::clamp(std::exp(real(std::max(low,centre-reach),std::min(high,centre+reach))),s.rateMin,s.rateMax);
                if(hz!=old){store(n,*p,hz);++edits;}
                continue;
            }
            const float n0=normalise(*p,old);
            float hi=std::min(1.f,n0+spread);const float lo=std::max(0.f,n0-spread);
            if(capped(p->id))hi=std::max(lo,std::min(hi,std::max(kCap,n0)));
            float minValue=p->minimum, maxValue=p->maximum;
            if(!p->choices.empty()){
                // Graded settings use whole menu steps and must stay inside the knob Amount.
                const int steps=int(std::floor(spread*(p->maximum-p->minimum)/p->step+1e-5));
                if(steps==0)continue;
                const float reach=float(steps*p->step);
                minValue=std::max(minValue,old-reach);
                maxValue=std::min(maxValue,old+reach);
            }
            float preferredLo=lo,preferredHi=hi;
            bool preferred=false;
            if(s.preferFavourites && favouriteRanges && n.type!="mod.lfo"){
                const auto range=favouriteRanges->find({n.type,p->id});
                if(range!=favouriteRanges->end() && chance(75)){
                    const auto [low,high]=range->second;
                    preferredLo=std::max(lo,low);preferredHi=std::min(hi,high);
                    // Outside the learned band, move toward it within this roll's Amount.
                    if(preferredLo>hi){preferredLo=(n0+hi)*.5f;preferredHi=hi;}
                    else if(preferredHi<lo){preferredLo=lo;preferredHi=(n0+lo)*.5f;}
                    preferred=true;
                }
            }
            float v=old;
            for(int attempt=0;attempt<6&&v==old;++attempt){
                float lower=preferredLo,upper=preferredHi;
                if(!preferred && shapeSound && edits==0){
                    // Give the first timbre control a deliberate move inside its allowed interval.
                    const float gap=.5f*std::min(spread,std::max(n0-lo,hi-n0));
                    if(n0-lo>=gap && (hi-n0<gap || chance(50)))upper=n0-gap;
                    else lower=n0+gap;
                }
                v=std::clamp(denormalise(*p,real(lower,upper)),minValue,maxValue);
            }
            if(v==old)continue;
            store(n,*p,v);++edits;
        }
        return edits;
    }
    // Score edits are discrete musical choices. Take a bounded share of a Keep-mode roll.
    void applyScoreEdits(const RackDocument& d,NodeSpec& n,const NodeSpec& proposal,const RollSettings& s){
        const int limit=integer(s.controlsMin,s.controlsMax);
        auto select=[&](auto& edits){
            std::shuffle(edits.begin(),edits.end(),rng);
            const int count=std::min(limit,int(edits.size()));
            edits.resize(size_t((count*s.amount+99)/100));
        };
        if(proposal.performance && n.type=="seq.performance"){
            auto data=std::make_shared<PerformanceData>(n.performance?*n.performance:defaultPerformance());
            using Change=std::pair<PerformanceStep*,const PerformanceStep*>;
            std::vector<Change> changes;
            for(int t=0;t<performanceTracks;++t)for(int p=0;p<performancePatterns;++p){
                auto& pattern=data->tracks[t].patterns[p];
                for(int i=pattern.first;i<=pattern.last;++i){
                    auto& step=pattern.steps[i];
                    const auto& offered=proposal.performance->tracks[t].patterns[p].steps[i];
                    if(!step.protect && !(step==offered))changes.emplace_back(&step,&offered);
                }
            }
            select(changes);
            for(auto change:changes)*change.first=*change.second;
            if(!changes.empty())n.performance=std::move(data);
            return;
        }
        std::vector<std::pair<const Parameter*,float>> changes;
        for(const auto& p:panel(n.type).parameters){
            const float v=saved(proposal,p);
            if(!locked(d,n.id,p.id) && v!=saved(n,p))changes.emplace_back(&p,v);
        }
        select(changes);
        for(const auto& edit:changes)store(n,*edit.first,edit.second);
    }

    int switchModel(const RackDocument& d,NodeSpec& n){
        auto list=choices(d,n);
        if(list.empty())return 0;
        const auto* p=pick(list);
        const double step=std::max(1.0,p->step);
        const int count=int(std::lround((p->maximum-p->minimum)/step))+1;
        if(count<2)return 0;
        const int current=std::clamp(int(std::lround((saved(n,*p)-p->minimum)/step)),0,count-1);
        int index=integer(0,count-2);
        if(index>=current)++index;
        store(n,*p,float(p->minimum+index*step));
        return 1;
    }

    static std::string newId(const GraphSpec& g,const std::string& stem){
        for(int i=1;;++i){
            auto id=stem+"_"+std::to_string(i);
            if(std::none_of(g.nodes.begin(),g.nodes.end(),[&](const auto& n){return n.id==id;}))return id;
        }
    }
    static bool same(const Endpoint& a,const Endpoint& b){return a.node==b.node && a.port==b.port;}
    static const ModuleType& definition(const Registry& registry,const std::string& type){
        auto it=std::find_if(registry.begin(),registry.end(),[&](const auto& t){return t.id==type;});
        if(it==registry.end())throw std::invalid_argument("Unknown module "+type);
        return *it;
    }
    float logRate(const RollSettings& s){
        return std::clamp(std::exp(real(std::log(s.rateMin),std::log(s.rateMax))),s.rateMin,s.rateMax);
    }
    static const Parameter& lfoRateParameter(){
        for(const auto& p:panel("mod.lfo").parameters)if(p.id=="rate")return p;
        throw std::logic_error("Missing LFO rate parameter");
    }
    static bool sourceRateAllowed(const NodeSpec& n,const RollSettings& s){
        if(n.type!="mod.lfo")return true;
        const float hz=saved(n,lfoRateParameter());
        return hz>=s.rateMin && hz<=s.rateMax;
    }
    // Independent branches can be patched in either direction regardless of rack order.
    // Only the destination and its downstream nodes would close a feedback cycle.
    static std::set<std::string> downstream(const GraphSpec& graph,const std::string& destination){
        std::set<std::string> skip{destination};
        std::vector<std::string> pending{destination};
        while(!pending.empty()){
            const auto node=pending.back();pending.pop_back();
            auto follow=[&](const auto& edges){
                for(const auto& e:edges)if(e.source.node==node && skip.insert(e.destination.node).second)
                    pending.push_back(e.destination.node);
            };
            follow(graph.connections);follow(graph.modulations);
        }
        return skip;
    }
    static bool gateInput(const std::string& port){
        return port=="gate" || (port.size()==5 && port.compare(0,4,"gate")==0 && port.back()>='1' && port.back()<='6') ||
            port=="trig" || port=="strum" || port=="clock" || port=="t_clock" || port=="x_clock" ||
            port=="ping" || port=="a_strike" || port=="b_strike";
    }
    static std::vector<Endpoint> controlSources(const RackDocument& d,const Registry& registry,const RollSettings& s,
                                                const std::set<std::string>& voice,const Endpoint& target,bool specialInputs,bool movementsOnly){
        const auto skip=downstream(d.graph,target.node);
        std::vector<Endpoint> result;
        for(const auto& n:d.graph.nodes){
            if(skip.count(n.id)||n.bypassed||locked(d,n.id)||!sourceRateAllowed(n,s)||(movementsOnly&&!rollMovement(n.id)))continue;
            if(voice.count(n.id)&&!voice.count(target.node))continue;
            const auto& type=definition(registry,n.type);
            if(specialInputs && (gateInput(target.port)||target.port=="v_oct")){
                for(const auto& p:type.outputs){
                    if(p.type!=SignalType::Control || !scoreOutput(n,p.id))continue;
                    // The sequencer "pitch" lanes encode MIDI/127, whereas the rack pitch
                    // socket expects 1 V/octave. Notes travel on the event ports.
                    if(gateInput(target.port)?pulsePort(p.id):(n.type=="mod.random_sampler" && p.id[0]=='x'))
                        result.push_back({n.id,p.id});
                }
            }else{
                for(const auto& port:controlOutputs(d.graph,n,type)){
                    Endpoint e{n.id,port};
                    if(std::none_of(d.graph.modulations.begin(),d.graph.modulations.end(),[&](const auto& m){return same(m.source,e)&&same(m.destination,target);}))
                        result.push_back(e);
                }
            }
        }
        return result;
    }
    int shape(){const int r=integer(1,10);return r<=4?0:r<=7?1:r<=9?2:3;}   // mostly sine and triangle, some ramp, a little pulse

    // movementsOnly (request 212): sources are roll-made LFOs only, so the routes stay rerollable.
    std::string modulation(RackDocument& d,const std::vector<int>& order,const Registry& registry,const RollSettings& s,bool movementsOnly=false){
        auto& g=d.graph;
        struct Target { Endpoint destination; };
        std::vector<Target> sound,effects;
        for(size_t k=0;k<order.size();++k){
            const auto& n=g.nodes[size_t(order[k])];
            const int f=rollFamily(n.type);
            if(f<0||f==kSequencers||n.type=="mod.lfo"||locked(d,n.id)||s.weight(f)==0)continue;
            for(const auto* p:controls(d,n))(f==kEffects?effects:sound).push_back({{n.id,p->id}});
        }
        if(sound.empty()&&effects.empty())throw std::invalid_argument("No modulation destination in this patch");
        const int count=integer(std::max(1,s.routesMin),std::max(1,s.routesMax));
        int toSound=int(std::lround(count*s.soundShare/100.0));
        if(sound.empty())toSound=0;else if(effects.empty())toSound=count;
        const auto voice=voiceNodes(g,registry);
        std::vector<std::string> added;
        for(int r=0;r<count;++r){
            const auto& side=r<toSound?sound:effects;
            if(side.empty())break;
            const auto target=pick(side);
            // Upstream LFOs, envelopes and sequencer CV lanes can fan out without a cycle; otherwise a new movement.
            const auto sources=controlSources(d,registry,s,voice,target.destination,false,movementsOnly);
            Endpoint source;
            if(!sources.empty()&&chance(35))source=pick(sources);
            else{
                source={newId(g,"movement"),"out"};
                g.nodes.push_back({source.node,"mod.lfo",{{"rate",logRate(s)},{"wave",float(shape())},{"depth",1},{"retrigger",0}}});
            }
            const float amount=real(float(s.depthMin),float(s.depthMax))/100.f*(chance(50)?1.f:-1.f);
            g.modulations.push_back({source,target.destination,amount});
            added.push_back(source.node+" moves "+target.destination.node+" / "+target.destination.port);
        }
        if(added.empty())throw std::invalid_argument("No modulation destination on either side");
        return added.size()==1?added.front():"Added "+std::to_string(added.size())+" movements, first "+added.front();
    }
    // Request 203: patch an LFO, envelope or sequencer lane into a free control socket. A linked amount
    // knob is set in the same step, at 35-80% of its travel, so the cable is always heard. A socket
    // without an amount knob gets a new movement whose depth comes from the Depth range.
    std::string cvCable(RackDocument& d,const std::vector<int>& order,const Registry& registry,const RollSettings& s){
        auto& g=d.graph;
        const auto voice=voiceNodes(g,registry);
        struct Target { std::string node,socket; const SocketLink* link; };
        std::vector<Target> targets;
        for(size_t k=0;k<order.size();++k){
            const auto& n=g.nodes[size_t(order[k])];
            const int f=rollFamily(n.type);
            if(f==kSequencers||n.bypassed||locked(d,n.id)||(f>=0 && s.weight(f)==0))continue;
            for(const auto& in:definition(registry,n.type).inputs){
                if(in.type!=SignalType::Control || socketPatched(g,n.id,in.id) || !socketHeard(n,in.id))continue;
                if(n.type=="mod.segments" && in.id.rfind("cv",0)==0 && !spansControl(g,n,"slider"+in.id.substr(2)))continue;
                if(gateInput(in.id)||in.id=="v_oct"){
                    if(controlSources(d,registry,s,voice,{n.id,in.id},true,false).empty())continue;
                }else if(!cvSocket(in))continue;
                const auto* link=socketLink(n.type,in.id);
                if(link&&locked(d,n.id,link->amount))continue;
                targets.push_back({n.id,in.id,link});
            }
        }
        if(targets.empty())throw std::invalid_argument("No free control socket to patch");
        const auto target=pick(targets);
        const bool timing=gateInput(target.socket)||target.socket=="v_oct";
        const auto sources=controlSources(d,registry,s,voice,{target.node,target.socket},true,false);
        Endpoint source;
        const bool amplitude=target.socket=="gain" || target.socket=="cv";
        if(!sources.empty() && (timing || ((target.link || amplitude) && chance(40))))source=pick(sources);
        else{
            source={newId(g,"movement"),"out"};
            const float depthValue=target.link?1.f:real(float(s.depthMin),float(s.depthMax))/100.f;
            g.nodes.push_back({source.node,"mod.lfo",{{"rate",logRate(s)},{"wave",float(shape())},{"depth",depthValue},{"retrigger",0}}});
        }
        g.connections.push_back({source,{target.node,target.socket}});
        std::string out=source.node+" / "+source.port+" to "+target.node+" / "+target.socket;
        if(target.link){
            auto& n=*std::find_if(g.nodes.begin(),g.nodes.end(),[&](const NodeSpec& x){return x.id==target.node;});
            const auto& ps=panel(n.type).parameters;
            const auto it=std::find_if(ps.begin(),ps.end(),[&](const Parameter& p){return p.id==target.link->amount;});
            if(it!=ps.end()){
                const float magnitude=real(.35f,.8f);
                const float v=it->minimum<0?(chance(50)?1.f:-1.f)*magnitude*it->maximum:it->minimum+magnitude*(it->maximum-it->minimum);
                store(n,*it,v);
                out+=", "+it->label+" "+std::to_string(int(std::lround(normalise(*it,v)*100)))+"%";
            }
        }
        return out;
    }
    // Request 203: a movement on an amount knob whose socket is empty is silent. Move the knob itself
    // instead, by the same share of its range. A duplicate of an existing route is removed.
    std::string repairSilent(RackDocument& d){
        auto& g=d.graph;int moved=0,dropped=0,stuck=0;
        for(size_t i=0;i<g.modulations.size();){
            auto& m=g.modulations[i];
            const auto it=std::find_if(g.nodes.begin(),g.nodes.end(),[&](const NodeSpec& n){return n.id==m.destination.node;});
            if(it==g.nodes.end()||!idleAmount(g,*it,m.destination.port)||locked(d,it->id,m.destination.port)){++i;continue;}
            const auto base=baseControl(*it,m.destination.port);
            if(base.empty()||locked(d,it->id,base)){++stuck;++i;continue;}
            const bool duplicate=std::any_of(g.modulations.begin(),g.modulations.end(),[&](const Modulation& o){
                return o.source.node==m.source.node&&o.source.port==m.source.port&&o.destination.node==it->id&&o.destination.port==base;});
            if(duplicate){g.modulations.erase(g.modulations.begin()+long(i));++dropped;continue;}
            m.destination.port=base;++moved;++i;
        }
        const std::string left=stuck?std::to_string(stuck)+" silent movement(s) have no knob to move to (FM): patch a CV cable into that socket instead":"";
        if(!moved&&!dropped)throw std::invalid_argument(stuck?left:"No silent movements in this patch");
        return "Moved "+std::to_string(moved)+" silent movement(s) onto the knob itself"+(dropped?", removed "+std::to_string(dropped)+" duplicate(s)":"")+(stuck?"; "+left:"");
    }
    std::string reroll(RackDocument& d,const RollSettings& s){
        int lfos=0,routes=0;
        for(auto& n:d.graph.nodes)if(rollMovement(n.id)&&n.type=="mod.lfo"&&!locked(d,n.id)){
            bool rate=false,wave=false;
            for(auto& e:n.parameters){if(e.first=="rate"){e.second=logRate(s);rate=true;}if(e.first=="wave"){e.second=float(shape());wave=true;}}
            if(!rate)n.parameters.emplace_back("rate",logRate(s));
            if(!wave)n.parameters.emplace_back("wave",float(shape()));
            ++lfos;
        }
        for(auto& m:d.graph.modulations)if(rollMovement(m.source.node)&&!locked(d,m.destination.node,m.destination.port)){
            m.amount=real(float(s.depthMin),float(s.depthMax))/100.f*(m.amount<0?-1.f:1.f);++routes;
        }
        if(!lfos&&!routes)throw std::invalid_argument("No movements from earlier rolls to reroll");
        return "Rerolled "+std::to_string(lfos)+" movement(s) and "+std::to_string(routes)+" route depth(s)";
    }
    // Request 212: replace the routes earlier rolls added with the same number of new routes. Routes onto
    // locked controls, CV cables and the patch's own movements stay. LFOs left without a route or cable go.
    std::string rerollRoutes(RackDocument& d,const Registry& registry,const RollSettings& s){
        auto& mods=d.graph.modulations;
        const auto before=mods.size();
        std::set<std::string> replacedSources;
        mods.erase(std::remove_if(mods.begin(),mods.end(),[&](const Modulation& m){
            if(!rollMovement(m.source.node)||locked(d,m.source.node)||locked(d,m.destination.node,m.destination.port))return false;
            replacedSources.insert(m.source.node);
            return true;
        }),mods.end());
        const int count=int(before-mods.size());
        if(!count)throw std::invalid_argument("No routes from earlier rolls to reroll");
        for(const auto& m:mods){
            replacedSources.erase(m.source.node);
            replacedSources.erase(m.destination.node);
        }
        for(const auto& c:d.graph.connections){
            replacedSources.erase(c.source.node);
            replacedSources.erase(c.destination.node);
        }
        for(const auto& out:d.graph.outputs)replacedSources.erase(out.node);
        d.graph.nodes.erase(std::remove_if(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){
            return n.type=="mod.lfo" && replacedSources.count(n.id);
        }),d.graph.nodes.end());
        auto lfo=s;lfo.routesMin=lfo.routesMax=std::clamp(count,1,16);
        const auto added=modulation(d,compileGraph(d.graph,registry).nodes,registry,lfo,true);
        return "Rerolled "+std::to_string(count)+(count==1?" route: ":" routes: ")+added;
    }
    // A routing die edits one edge touching this instance. Existing manual cables,
    // note data and parameter values stay intact, except for the chosen socket's source.
    std::string deviceRouting(RackDocument& d,const std::vector<int>& active,const Registry& registry,
                              const RollSettings& s,const std::string& focus){
        auto& g=d.graph;
        const auto voice=voiceNodes(g,registry);
        std::vector<Connection> cables,movements;
        for(int i:active){
            const auto& dest=g.nodes[size_t(i)];
            if(locked(d,dest.id)||dest.bypassed)continue;
            const auto& type=definition(registry,dest.type);
            const auto skip=downstream(g,dest.id);
            for(const auto& input:type.inputs){
                const Endpoint target{dest.id,input.id};
                const auto old=std::find_if(g.connections.begin(),g.connections.end(),[&](const auto& c){return same(c.destination,target);});
                if(old!=g.connections.end() && (locked(d,old->source.node)||locked(d,old->source.node,old->source.port)))continue;
                if(locked(d,dest.id,input.id))continue;
                if(input.type==SignalType::Control){
                    const auto* link=socketLink(dest.type,input.id);
                    if(link && locked(d,dest.id,link->amount))continue;
                    if(!socketHeard(dest,input.id) || (!gateInput(input.id)&&input.id!="v_oct"&&!cvSocket(input)))continue;
                    for(const auto& src:controlSources(d,registry,s,voice,target,true,false))
                        if(!locked(d,src.node,src.port) && (src.node==focus||dest.id==focus) && (old==g.connections.end()||!same(src,old->source)))cables.push_back({src,target});
                }else{
                    for(const auto& src:g.nodes){
                        if(src.id!=focus && dest.id!=focus)continue;
                        if(src.bypassed || locked(d,src.id) || skip.count(src.id) || (voice.count(src.id)&&!voice.count(dest.id)))continue;
                        for(const auto& out:definition(registry,src.type).outputs){
                            const Endpoint from{src.id,out.id};
                            if(out.type==input.type && out.channels==input.channels && scoreOutput(src,out.id)
                                && !locked(d,src.id,out.id) && (old==g.connections.end() || !same(from,old->source)))
                                cables.push_back({from,target});
                        }
                    }
                }
            }
            if(isSequencerModule(dest.type))continue;
            auto sources=controlSources(d,registry,s,voice,{dest.id,""},false,false);
            if(dest.id!=focus)sources.erase(std::remove_if(sources.begin(),sources.end(),[&](const Endpoint& src){
                return src.node!=focus;
            }),sources.end());
            if(sources.empty())continue;
            for(const auto* param:controls(d,dest)){
                const Endpoint target{dest.id,param->id};
                for(const auto& from:sources){
                    const bool duplicate=std::any_of(g.modulations.begin(),g.modulations.end(),[&](const Modulation& m){
                        return same(m.source,from)&&same(m.destination,target);
                    });
                    if(!duplicate && !locked(d,from.node,from.port))movements.push_back({from,target});
                }
            }
        }
        if(cables.empty() && movements.empty())throw std::invalid_argument("No compatible new routing for "+focus);
        const bool wire=movements.empty() || (!cables.empty() && chance(50));
        const auto edit=pick(wire?cables:movements);
        if(wire)setRackConnection(g,edit.destination,edit.source);
        else g.modulations.push_back({edit.source,edit.destination,real(s.depthMin,s.depthMax)*.01f});
        return edit.source.node+" / "+edit.source.port+" to "+edit.destination.node+" / "+edit.destination.port;
    }
    std::string cable(RackDocument& d,const std::vector<int>& active,const Registry& registry){
        auto& g=d.graph;
        std::vector<Connection> options;
        const auto voice=voiceNodes(g,registry);
        for(int index:active){
            const auto& dest=g.nodes[size_t(index)];
            if(dest.bypassed || locked(d,dest.id))continue;
            const auto skip=downstream(g,dest.id);
            for(const auto& in:definition(registry,dest.type).inputs){
                Endpoint e{dest.id,in.id};
                if(in.type==SignalType::Control || std::any_of(g.connections.begin(),g.connections.end(),[&](const auto& c){return same(c.destination,e);}))continue;
                for(const auto& src:g.nodes){
                    if(src.bypassed || skip.count(src.id) || locked(d,src.id))continue;
                    if(voice.count(src.id)&&!voice.count(dest.id))continue;   // only the voice mixer reads individual voices
                    for(const auto& out:definition(registry,src.type).outputs)
                        if(out.type==in.type && out.channels==in.channels)options.push_back({{src.id,out.id},e});
                }
            }
        }
        if(options.empty())throw std::invalid_argument("No free compatible audio or note input. Try a control cable or insert a processor.");
        const auto c=pick(options);g.connections.push_back(c);
        return c.source.node+" / "+c.source.port+" to "+c.destination.node+" / "+c.destination.port;
    }
    // Any processor whose audio input and output match the link, weighted by family Chance.
    std::string chain(RackDocument& d,const std::vector<int>& active,const Registry& registry,const RollSettings& s){
        auto& g=d.graph;
        struct Link { Endpoint source; int channels,index; bool output; };
        std::vector<Link> links;
        for(int i:active){
            const auto& n=g.nodes[size_t(i)];
            for(const auto& p:definition(registry,n.type).outputs){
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
        if(links.empty())throw std::invalid_argument("No audio path to extend");
        const auto link=pick(links);
        const bool inVoice=voiceNodes(g,registry).count(link.source.node)>0;
        struct Candidate { std::string type,input,output; int weight; };
        std::vector<Candidate> candidates;
        for(const auto& t:registry){
            const int f=t.id=="analog.dual_lpg"?kFilters:rollFamily(t.id);
            if(f!=kEffects&&f!=kFilters&&f!=kResonators)continue;
            const int weight=s.weight(f);
            if(weight==0||t.id=="filter.bypass"||(inVoice&&isGlobalOnly(t.id)))continue;
            const Port* in=nullptr;const Port* out=nullptr;
            for(const auto& p:t.inputs)if(p.type==SignalType::Audio&&p.channels==link.channels){in=&p;break;}
            for(const auto& p:t.outputs)if(p.type==SignalType::Audio&&p.channels==link.channels){out=&p;break;}
            if(in&&out)candidates.push_back({t.id,in->id,out->id,s.evenDevices?1:weight});
        }
        if(candidates.empty())throw std::invalid_argument("No module family is enabled for chains");
        const int length=integer(s.modulesMin,std::min(s.modulesMax,8));
        for(int attempt=0;attempt<8;++attempt){
            auto trial=d;auto& tg=trial.graph;
            auto previous=link.source;
            std::string label="Added "+std::to_string(length)+" after "+previous.node+": ";
            for(int i=0;i<length;++i){
                int total=0;for(const auto& c:candidates)total+=c.weight;
                int r=integer(1,total);const Candidate* choice=&candidates.back();
                for(const auto& c:candidates){r-=c.weight;if(r<=0){choice=&c;break;}}
                std::string stem=panel(choice->type).name;
                std::transform(stem.begin(),stem.end(),stem.begin(),[](unsigned char c){return std::isalnum(c)?char(std::tolower(c)):'_';});
                NodeSpec n{newId(tg,stem),choice->type,{}};
                if(n.type=="analog.dual_lpg")n.parameters={{"a_control",real(.3f,.8f)}};
                else vary(trial,n,depth(s,rollFamily(choice->type)),s);
                tg.nodes.push_back(n);
                if(n.type=="fx.meta_modulator"){
                    store(tg.nodes.back(),*findParameter(n.type,"oscillator"),float(integer(1,3)));
                    tg.connections.push_back({previous,{n.id,"mod"}});
                }else tg.connections.push_back({previous,{n.id,choice->input}});
                previous={n.id,choice->output};
                label+=(i?", ":"")+n.id;
            }
            if(link.output){auto& output=tg.outputs[size_t(link.index)];output.node=previous.node;output.port=previous.port;}else tg.connections[size_t(link.index)].source=previous;
            try{compileGraph(tg,registry);}catch(const std::exception&){continue;}
            d=std::move(trial);
            return label;
        }
        throw std::invalid_argument("No valid chain found for this link");
    }
};

// Up to ten draws until one passes the level check. After five refusals each further draw eases
// Amount (and every Warp) by a quarter, so a bold setting still ends with a sounding patch.
struct RollOutcome { std::optional<RackDocument> doc; std::string result,lastReason; RollVerdict verdict; bool judged=false; int draws=0,eased=-1; double moved=0; bool audibilityJudged=false; bool subtlePatch=false,uncertainPatch=false; };
inline RollOutcome rollChecked(PatchVariation& generator,const RackDocument& d,Roll mode,const std::string& focus,RollSettings s,const Registry& registry,const std::vector<std::string>& displayed={}){
    RollOutcome out;
    // Request 203: targeted edits must also be heard. Movements and cables are judged over 6 s.
    const bool targeted=mode==Roll::deviceRouting||mode==Roll::chain||mode==Roll::cable||mode==Roll::module||mode==Roll::modulation||mode==Roll::cv||mode==Roll::rerollRoutes;
    const double seconds=mode==Roll::deviceRouting||mode==Roll::modulation||mode==Roll::cv||mode==Roll::rerollRoutes?6.0:3.0;
    const auto beforeTake=rollRender(d,seconds);
    const auto& before=beforeTake.loudness;
    std::optional<double> noise;
    bool layered=false;
    if(mode==Roll::patch){
        const auto active=compileGraph(d.graph,registry).nodes;
        int voicesAndProcessors=0;
        for(int i:active){
            const auto& n=d.graph.nodes[size_t(i)];
            const int f=rollFamily(n.type);
            if(!n.bypassed && (f==kSources || f==kResonators || f==kFilters || f==kEffects))++voicesAndProcessors;
        }
        layered=voicesAndProcessors>=4;
    }
    RollProfile reference,repeat,referenceBands,repeatBands;
    double naturalVariation=0,bestImpact=0;
    int safePatchDraws=0,unsafePatchDraws=0;
    RollOutcome best;

    out.judged=before.finite&&before.rms>1e-4;   // a patch silent before the roll cannot be judged
    std::optional<RollLoudness> repeatBefore;
    for(int draw=0;draw<10;++draw){
        if((mode==Roll::patch?unsafePatchDraws:draw)>=5 && !(mode==Roll::module && d.diceRanges.count(focus))){
            s.amount=std::max(1,s.amount*3/4);for(auto& f:s.families)f.warp=std::max(1,f.warp*3/4);
            out.eased=s.perFamily?-1:s.amount;
        }
        auto next=d;
        try{out.result=generator.apply(next,mode,focus,s,registry,displayed);}
        catch(const std::exception& e){if(draw==0)throw;out.lastReason=e.what();continue;}
        ++out.draws;
        if(!out.judged && !targeted){out.doc=std::move(next);return out;}
        RollTake afterTake;
        try{afterTake=rollRender(next,seconds);}catch(const std::exception& e){out.lastReason=e.what();continue;}
        const auto& after=afterTake.loudness;
        if(!out.judged){
            if(after.finite && after.rms>=.0056 && after.peak<.99f){out.doc=std::move(next);return out;}
            out.lastReason="no audible output";continue;
        }
        out.verdict=rollVerdict(before,after);
        // A single favourable strike or grain can hide a very quiet variation.
        // Only near the quiet boundary, compare fresh takes with the louder baseline.
        if(out.verdict.accepted && (out.verdict.change < -12 || (before.rms>.004 && after.rms<.004))){
            if(!repeatBefore)repeatBefore=rollListen(d,seconds);
            auto reference=before;
            reference.rms=std::max(reference.rms,repeatBefore->rms);
            out.verdict=rollVerdict(reference,after);
            for(int take=0;take<2 && out.verdict.accepted;++take){
                const auto replay=rollVerdict(reference,rollListen(next,seconds));
                if(!replay.accepted || replay.change<out.verdict.change)out.verdict=replay;
            }
        }
        // The edit must move the sound 6 dB more than two takes of the original differ, and by at least
        // -36 dB of difference energy. Patches whose takes already differ by more than -15 dB (grains,
        // random triggers) cannot be judged this way and pass on level alone.
        if(out.verdict.accepted&&targeted){
            if(!noise){try{noise=rollDifference(beforeTake.samples,rollRender(d,seconds).samples);}catch(const std::exception&){noise=0;}}
            out.moved=rollDifference(beforeTake.samples,afterTake.samples);
            out.audibilityJudged=*noise<-15;
            if(!out.audibilityJudged && (mode==Roll::deviceRouting || mode==Roll::cv || mode==Roll::cable || mode==Roll::chain || mode==Roll::modulation || mode==Roll::rerollRoutes)){
                if(reference.empty()){
                    reference=rollProfile(beforeTake);repeat=rollProfile(rollRender(d,seconds));
                    naturalVariation=rollProfileDistance(reference,repeat);
                }
                const auto profile=rollProfile(afterTake);
                if(std::min(rollProfileDistance(reference,profile),rollProfileDistance(repeat,profile))<=naturalVariation+.015){
                    out.verdict.accepted=false;out.verdict.reason="routing change within natural variation";
                }
            }else if(out.audibilityJudged && out.moved<std::max(*noise+6,-36.0)){
                out.verdict.accepted=false;out.verdict.reason="no audible change";
            }
        }
        if(mode==Roll::patch && out.verdict.accepted){
            if(reference.empty()){
                reference=rollProfile(beforeTake);
                repeat=rollProfile(rollRender(d,seconds));
                naturalVariation=rollProfileDistance(reference,repeat);
                if(layered){
                    referenceBands=rollBandBalance(reference);
                    repeatBands=rollBandBalance(repeat);
                    naturalVariation=.45*naturalVariation+.55*rollProfileDistance(referenceBands,repeatBands);
                }
            }
            const auto profile=rollProfile(afterTake);
            const double measured=std::min(rollProfileDistance(reference,profile),rollProfileDistance(repeat,profile));
            double impact=measured;
            if(layered){
                const auto bands=rollBandBalance(profile);
                impact=.45*measured+.55*std::min(rollProfileDistance(bands,referenceBands),rollProfileDistance(bands,repeatBands));
            }
            impact-=naturalVariation;
            // Use the depth of the families actually edited, including any safety easing.
            int amount=s.amount;
            if(s.perFamily){
                amount=0;
                for(const auto& edited:next.graph.nodes){
                    const int family=rollFamily(edited.type);
                    if(family<0)continue;
                    const auto original=std::find_if(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const auto& n){return n.id==edited.id;});
                    if(original==d.graph.nodes.end() || original->parameters!=edited.parameters || original->performance!=edited.performance || original->drum!=edited.drum)
                        amount=std::max(amount,s.families[size_t(family)].warp);
                }
            }
            const double target=layered?.53*std::sqrt(std::max(1,amount)/100.):.003*std::max(1,amount);
            if(impact>=target){out.doc=std::move(next);return out;}
            // Three level-safe candidates bound interactive cost. Preserve a smaller measurable
            // change when locks or narrow ranges restrict what the player asked us to vary.
            const double difference=impact+naturalVariation;
            if(difference>std::max(1e-6,bestImpact) && (impact>1e-6 || naturalVariation>=.04)){
                bestImpact=difference;best=out;best.doc=std::move(next);best.subtlePatch=true;
                best.uncertainPatch=impact<=0;
            }
            out.lastReason="variation within the original patch's take-to-take range";
            if(++safePatchDraws==3)break;
            continue;
        }
        if(mode==Roll::patch)++unsafePatchDraws;
        if(out.verdict.accepted){out.doc=std::move(next);return out;}
        out.lastReason=out.verdict.reason;
    }
    if(best.doc){best.draws=out.draws;return best;}
    return out;
}
// New patch: up to twelve candidates until one sounds (above -45 dBFS, finite, not clipping); then the
// output gain brings it to about -22 dBFS RMS so new patches arrive at a consistent level.
inline RollLoudness measurePlayerOutput(const RackDocument& doc,bool audition){
    Player playback;OutputConverter converter;
    converter.prepare(44100);playback.tempo.store(doc.tempo);playback.gain.store(doc.gain);
    playback.publish(std::make_unique<Runtime>(doc.graph,sampleBank(doc),doc.spectral));
    const bool sequenced=hasClockedPattern(doc);
    if(audition)playback.auditionGenerated(sequenced);else playback.playing.store(sequenced);
    std::array<float,441> left{},right{};RollLoudness l;double sum=0;
    for(int block=0;block<300;++block){
        if(!audition && !sequenced && (block%100==0 || block%100==80)){
            const int pitch=block<100?57:block<200?60:64;
            const bool on=block%100==0;
            playback.note(pitch,on);playback.noteEvent(pitch,.8f,on);
        }
        converter.render(playback,left.data(),right.data(),441);
        for(size_t i=0;i<left.size();++i){
            sum+=double(left[i])*left[i]+double(right[i])*right[i];
            l.peak=std::max({l.peak,std::abs(left[i]),std::abs(right[i])});
        }
    }
    l.rms=std::sqrt(sum/(2*441*300));l.finite=std::isfinite(l.rms);
    return l;
}
struct NewPatch { std::optional<RackDocument> doc; std::string summary,lastReason; int attempts=0; double level=0; };
inline NewPatch generateChecked(PatchVariation& generator,const RollSettings& s,const Registry& registry){
    NewPatch out;
    s.validate();
    if(!s.weight(kSources)&&!s.weight(kResonators))throw std::invalid_argument("Include Sources or Resonators with a chance above zero");
    std::string starter;
    for(int attempt=0;attempt<12;++attempt){
        // Give the chosen instrument several different arrangements before trying another.
        if(s.evenDevices && (attempt==0 || attempt>=3))starter=generator.drawStarter(s);
        ++out.attempts;std::string summary;
        RackDocument d;
        try{d=generator.generate(s,registry,summary,starter);}
        catch(const std::exception& e){out.lastReason=e.what();continue;}
        RollLoudness l;
        try{
            prepareSamples(d);
            // Judge an even draw using the note/clock gesture heard by the player.
            l=s.evenDevices?measurePlayerOutput(d,true):rollListen(d);
        }catch(const std::exception& e){out.lastReason=e.what();continue;}
        auto without=d;
        auto& routes=without.graph.modulations;
        routes.erase(std::remove_if(routes.begin(),routes.end(),[](const Modulation& m){return m.source.node.rfind("control_",0)==0;}),routes.end());
        if(routes.size()!=d.graph.modulations.size()){
            const auto audition=rollRender(d),baseline=rollRender(without),repeat=rollRender(without);
            const double noise=rollDifference(baseline.samples,repeat.samples);
            const auto a=rollProfile(audition),b=rollProfile(baseline),c=rollProfile(repeat);
            const bool heard=noise<-15?rollDifference(baseline.samples,audition.samples)>=std::max(-36.,noise+6):
                std::min(rollProfileDistance(a,b),rollProfileDistance(a,c))>rollProfileDistance(b,c)+.015;
            if(!heard){out.lastReason="control output made no measurable change";continue;}
        }
        const double floor=std::pow(10.0,-45/20.0);
        // Even mode measures the actual preview at the current patch gain. A quiet
        // draw can still pass at unity; the final output check below judges it.
        if(!l.finite || l.rms<floor*(s.evenDevices?d.gain:1.f)){out.lastReason="too quiet";continue;}
        float gain=float(std::clamp(d.gain*std::pow(10.0,-22/20.0)/l.rms,.03,1.0));
        if(l.peak*gain/d.gain>=.95f)gain=std::min(gain,.95f*d.gain/l.peak);
        out.level=20*std::log10(l.rms*gain/d.gain+1e-12);d.gain=gain;
        if(out.level<-45){out.lastReason="too quiet after peak protection";continue;}
        if(s.evenDevices && l.rms<floor){
            const auto preview=measurePlayerOutput(d,true);
            if(!preview.finite || preview.rms<floor || preview.peak>MasterDynamics::ceiling+1e-6f){
                out.lastReason="too quiet or over the ceiling at the final output";continue;
            }
        }
        out.summary=summary;out.doc=std::move(d);return out;
    }
    return out;
}
}
