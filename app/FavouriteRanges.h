#pragma once
#include "PatchVariation.h"
#include "PresetLibrary.h"
#include "PresetRatings.h"

namespace optisynth {
// Used by the serial roll worker. Looking up a starred patch needs its document
// and control values only; sample buffers and DSP instances are never prepared.
class FavouriteRangeCache {
public:
    using Ranges=PatchVariation::FavouriteRanges;
    std::shared_ptr<const Ranges> get(const juce::File& settings,const juce::File& library){
        Preferences prefs(settings);
        const auto ratings=PresetRatings(prefs).read();
        std::vector<PresetEntry> entries;
        decltype(stamps) current;
        for(const auto& [key,stars]:ratings){
            PresetEntry e;e.key=key;
            if(key.rfind("factory:",0)==0){
                const auto id=juce::String(key.substr(8)).getIntValue();
                if(!factoryPreset(id) || key!="factory:"+std::to_string(id))continue;
                e.starter=id;e.file=library.getChildFile("Factory").getChildFile(juce::String(id)+".optisynth");
            }else if(key.rfind("user:",0)==0 && juce::File::isAbsolutePath(juce::String(key.substr(5)))){
                e.file=juce::File(juce::String(key.substr(5)));if(!e.file.existsAsFile())continue;
                e.multi=e.file.hasFileExtension("optisynthset");
            }else continue;
            current[key]={e.file.getLastModificationTime().toMilliseconds(),e.file.getSize()};
            entries.push_back(std::move(e));
        }
        if(cached && current==stamps)return cached;
        using Key=Ranges::key_type;
        std::map<Key,std::vector<float>> samples;
        const auto registry=moduleRegistry();
        auto collect=[&](RackDocument d){
            d.rollLocks.clear(); // locks on a reference preserve the owner's saved sound
            for(int i:compileGraph(d.graph,registry).nodes){
                const auto& n=d.graph.nodes[size_t(i)];
                if(n.type=="mod.lfo")continue;
                for(const auto* p:PatchVariation::controls(d,n,true)){
                    float value=nodeParameter(d.graph,n.id,p->id,p->initial);
                    if(std::isfinite(value))samples[{n.type,p->id}].push_back(PatchVariation::normalise(*p,std::clamp(value,p->minimum,p->maximum)));
                }
            }
        };
        for(const auto& e:entries){
            try{
                if(!e.multi){collect(readLibraryPatch(e));continue;}
                if(e.file.getSize()>16*1024*1024)continue;
                const auto root=juce::JSON::parse(e.file);
                const auto* layers=root["layers"].getArray();
                if(root["format"].toString()!="optisynth-set" || !layers)continue;
                const bool solo=std::any_of(layers->begin(),layers->end(),[](const juce::var& v){return bool(v["used"]) && bool(v["mix"]["solo"]);});
                for(const auto& layer:*layers){
                    const auto& mix=layer["mix"];
                    if(bool(layer["used"]) && !bool(mix["mute"]) && (!solo || bool(mix["solo"])) && double(mix.getProperty("level",1.0))>0)
                        collect(readRack(layer["patch"]));
                }
            }catch(const std::exception&){continue;} // deleted or unreadable favourites do not prevent a roll
        }
        auto result=std::make_shared<Ranges>();
        for(auto& [key,values]:samples){
            std::sort(values.begin(),values.end());
            const size_t trim=values.size()/10;
            const float low=values[trim],high=values[values.size()-1-trim];
            // One saved setting is a neighbourhood, so a favourite can still vary.
            const float pad=std::max(0.f,(.10f-(high-low))*.5f);
            (*result)[key]={std::max(0.f,low-pad),std::min(1.f,high+pad)};
        }
        stamps=std::move(current);cached=result;return cached;
    }
private:
    std::map<std::string,std::pair<int64_t,int64_t>> stamps;
    std::shared_ptr<const Ranges> cached;
};
}
