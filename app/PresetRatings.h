#pragma once
#include "Preferences.h"
#include <map>

namespace optisynth {
using Ratings = std::map<std::string,int>;

inline Ratings readPresetRatings(const Preferences& prefs){
    Ratings ratings;
    const auto stored=juce::JSON::parse(prefs.text("presetRatings"));
    if(const auto* rows=stored.getArray()){
        for(const auto& row:*rows){
            if(!row.isArray() || row.size()!=2 || !row[0].isString())continue;
            const auto key=row[0].toString().toStdString();
            const auto stars=int(row[1]);
            if(!key.empty() && stars>=1 && stars<=3)ratings[key]=stars;
        }
    }else for(const auto& key:prefs.list("favourites"))ratings[key.toStdString()]=1;
    return ratings;
}

// Older standalone builds own Optisynth.settings and can rewrite it from memory.
// Keep hosted edits in a separate, shared file. Each override remembers the
// standalone value it replaced, so later standalone edits take precedence.
class PresetRatings {
public:
    explicit PresetRatings(Preferences& settings)
        : local(settings),hosted(local.file().getFileName()=="VST3.settings"),
          base(hosted?local.file().getSiblingFile("Optisynth.settings"):local.file()),
          changes(base.withFileExtension("ratings.json")),
          lock("OptisynthRatings-"+juce::String::toHexString(base.getFullPathName().hashCode64())) {}

    Ratings read(){return update({},0);}
    Ratings cycle(const std::string& key){return update(key,-1);}
    Ratings set(const std::string& key,int stars){return update(key,stars);}
    juce::StringArray libraryFolders() const {
        auto folders=local.list("libraryFolders");
        if(hosted)for(const auto& path:Preferences(base).list("libraryFolders"))folders.addIfNotAlreadyThere(path);
        return folders;
    }
private:
    Preferences& local;
    bool hosted;
    juce::File base,changes;
    juce::InterProcessLock lock;

    Ratings update(const std::string& edit,int stars){
        juce::InterProcessLock::ScopedLockType guard(lock);
        auto ratings=readPresetRatings(Preferences(base));
        if(!guard.isLocked())return ratings;
        auto stored=juce::JSON::parse(changes);
        auto* rows=stored.getDynamicObject();
        if(!rows){stored=juce::var(new juce::DynamicObject);rows=stored.getDynamicObject();}
        // Preserve ratings made in the loader before it shared the library.
        bool save=false;
        if(hosted && !rows->hasProperty("importedVst3")){
            for(const auto& [id,value]:readPresetRatings(local)){
                const int prior=ratings.count(id)?ratings.at(id):0;
                if(value!=prior && !rows->hasProperty(juce::String(id)))
                    rows->setProperty(juce::String(id),juce::var(juce::Array<juce::var>{prior,value}));
            }
            rows->setProperty("importedVst3",true);save=true;
        }
        const int original=ratings.count(edit)?ratings.at(edit):0;
        juce::Array<juce::Identifier> stale;
        for(const auto& item:rows->getProperties()){
            if(item.name.toString()=="importedVst3")continue;
            const auto id=item.name.toString().toStdString();
            const auto& pair=item.value;
            if(!pair.isArray() || pair.size()!=2 || int(pair[0])!=(ratings.count(id)?ratings.at(id):0)){
                stale.add(item.name);continue;
            }
            const int value=int(pair[1]);
            if(value>0 && value<=3)ratings[id]=value;
            else if(value==0)ratings.erase(id);
        }
        for(const auto& key:stale){rows->removeProperty(key);save=true;}
        if(!edit.empty()){
            if(stars<0)stars=((ratings.count(edit)?ratings.at(edit):0)+1)%4;
            if(stars)ratings[edit]=stars;else ratings.erase(edit);
            if(hosted){
                if(stars==original)rows->removeProperty(juce::String(edit));
                else rows->setProperty(juce::String(edit),juce::var(juce::Array<juce::var>{original,stars}));
            }else{
                juce::Array<juce::var> list;juce::StringArray keys;
                for(const auto& [id,value]:ratings){
                    keys.add(juce::String(id));list.add(juce::var(juce::Array<juce::var>{juce::String(id),value}));
                }
                local.set("presetRatings",juce::JSON::toString(juce::var(list),true));
                local.setList("favourites",keys);
                // All effective overrides are now in the standalone's legacy lists.
                const bool imported=rows->hasProperty("importedVst3");
                rows->clear();
                if(imported)rows->setProperty("importedVst3",true);
            }
            save=true;
        }
        if(save)changes.replaceWithText(juce::JSON::toString(stored,true));
        return ratings;
    }
};
}
