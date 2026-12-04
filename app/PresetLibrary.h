#pragma once
#include <JuceHeader.h>
#include "PatchIO.h"
#include <set>
#include <sstream>

// Request 71: preset catalogue (factory starters + user library folders), favourites
// and filtering. Category, tags and description live in each patch file; favourites,
// zoom, view preference and extra folders are per-user settings.
namespace optisynth {
class Preferences {
public:
    explicit Preferences(const juce::File& file):properties(file,options()){}
    juce::String text(const juce::String& key,const juce::String& fallback={}) const {return properties.getValue(key,fallback);}
    double number(const juce::String& key,double fallback) const {return properties.getDoubleValue(key,fallback);}
    bool flag(const juce::String& key,bool fallback) const {return properties.getBoolValue(key,fallback);}
    juce::StringArray list(const juce::String& key) const {juce::StringArray a;a.addLines(properties.getValue(key));a.removeEmptyStrings();return a;}
    template<typename T> void set(const juce::String& key,const T& value){properties.setValue(key,juce::var(value));}
    void setList(const juce::String& key,const juce::StringArray& values){properties.setValue(key,values.joinIntoString("\n"));}
    juce::File file() const {return properties.getFile();}
private:
    static juce::PropertiesFile::Options options(){juce::PropertiesFile::Options o;o.millisecondsBeforeSaving=0;o.storageFormat=juce::PropertiesFile::storeAsXML;return o;}
    mutable juce::PropertiesFile properties;
};
struct PresetEntry {
    std::string key;PresetInfo info;std::string view;int starter=-1;juce::File file;juce::Time updated;
    std::string modules;   // request 237: the patch's modules, shown after the description and searched
    bool multi=false;      // request 240: every layer and the mixer (*.optisynthset)
    std::string layers;    // request 240: "A Organic drift, B Analog heaven pad" for a multi
    bool factory() const {return starter>=0;}
    std::string category() const {return info.category.empty()?"Uncategorised":info.category;}
};
inline std::string lowerCase(std::string s){for(auto& c:s)c=char(std::tolower(static_cast<unsigned char>(c)));return s;}
inline std::string joinTags(const std::vector<std::string>& tags){std::string s;for(const auto& t:tags)s+=(s.empty()?"":", ")+t;return s;}
// Request 237: module names (as the module browser shows them), once each, in rack order.
inline std::string moduleNames(const std::vector<std::string>& types){
    std::vector<std::string> names;
    for(const auto& t:types){
        std::string n;try{n=panel(t).name;}catch(const std::exception&){continue;}
        if(std::find(names.begin(),names.end(),n)==names.end())names.push_back(n);
    }
    std::string s;for(const auto& n:names)s+=(s.empty()?"":", ")+n;return s;
}
inline std::string moduleNames(const juce::var& patch){
    std::vector<std::string> types;
    if(const auto* nodes=patch["nodes"].getArray())for(const auto& n:*nodes)types.push_back(n["type"].toString().toStdString());
    return moduleNames(types);
}
inline std::string factoryModuleNames(int starter){
    static std::map<int,std::string> cache;   // message thread only
    if(auto it=cache.find(starter);it!=cache.end())return it->second;
    std::string names;
    try{std::vector<std::string> types;for(const auto& n:factoryDocument(starter,RackDocument{}.gain).graph.nodes)types.push_back(n.type);names=moduleNames(types);}catch(const std::exception&){}
    return cache[starter]=names;
}
// Reads only the browser fields of a patch file; full validation happens on load.
inline PresetEntry readPresetEntry(const juce::File& file) {
    if(file.getSize()>2*1024*1024)throw std::runtime_error("Patch file too large");
    const auto value=juce::JSON::parse(file);
    if(!value.isObject()||(value["format"].toString()!="optisynth.rack"&&value["format"].toString()!="optisynth.instrument"))throw std::runtime_error("Not an Optisynth patch");
    PresetEntry e{"user:"+file.getFullPathName().toStdString(),{},{},-1,file,file.getLastModificationTime()};
    if(value["version"].isInt()&&int(value["version"])>=6){RackDocument d;readPresetFields(value,d);e.info=d.info;e.view=d.view;}
    if(e.info.name.empty())e.info.name=file.getFileNameWithoutExtension().toStdString();
    e.modules=moduleNames(value);
    return e;
}
// Request 240: multis. A multi file holds four layers, the mixer and the tempo, and its own details.
inline PresetInfo readMultiInfo(const juce::var& root,const juce::File& file){
    PresetInfo info;const auto& v=root["info"];
    if(v.isObject()){
        info.name=v["name"].toString().substring(0,80).toStdString();info.category=v["category"].toString().substring(0,32).toStdString();
        info.description=v["description"].toString().substring(0,2000).toStdString();
        if(const auto* tags=v["tags"].getArray())for(const auto& t:*tags)if(info.tags.size()<16){const auto n=normaliseTag(t.toString().toStdString());if(!n.empty())info.tags.push_back(n);}
    }
    if(info.name.empty())info.name=file.getFileNameWithoutExtension().toStdString();
    return info;
}
inline juce::var multiInfoJSON(const PresetInfo& info){
    auto* o=new juce::DynamicObject;o->setProperty("name",juce::String(info.name));o->setProperty("category",juce::String(info.category));
    o->setProperty("description",juce::String(info.description));
    juce::Array<juce::var> tags;for(const auto& t:info.tags)tags.add(juce::String(t));o->setProperty("tags",tags);
    return juce::var(o);
}
inline PresetEntry readMultiEntry(const juce::File& file){
    if(file.getSize()>16*1024*1024)throw std::runtime_error("Multi file too large");
    const auto root=juce::JSON::parse(file);
    if(root["format"].toString()!="optisynth-set")throw std::runtime_error("Not an Optisynth multi");
    PresetEntry e{"user:"+file.getFullPathName().toStdString(),readMultiInfo(root,file),{},-1,file,file.getLastModificationTime()};
    e.multi=true;
    std::vector<std::string> types;
    if(const auto* list=root["layers"].getArray())
        for(int i=0;i<list->size()&&i<4;++i){
            const auto& layer=(*list)[i];
            if(!bool(layer["used"]))continue;
            const auto& patch=layer["patch"];
            auto name=patch["info"]["name"].toString();if(name.isEmpty())name="Untitled patch";
            e.layers+=(e.layers.empty()?"":", ")+std::string(1,char('A'+i))+" "+name.toStdString();
            if(const auto* nodes=patch["nodes"].getArray())for(const auto& n:*nodes)types.push_back(n["type"].toString().toStdString());
        }
    e.modules=moduleNames(types);
    return e;
}
inline RackDocument readLibraryPatch(const PresetEntry& entry){
    if(entry.factory() && !entry.file.exists())return factoryDocument(entry.starter,RackDocument{}.gain);
    if(entry.file.getSize()>2*1024*1024)throw std::runtime_error("Patch file too large");
    auto patch=readRack(juce::JSON::parse(entry.file));
    if(patch.info.name.empty())patch.info.name=entry.file.getFileNameWithoutExtension().toStdString();
    return patch;
}
inline std::vector<PresetEntry> scanPresets(const std::vector<juce::File>& folders,std::vector<std::string>* problems=nullptr) {
    std::vector<PresetEntry> list;
    std::set<std::string> seen;
    for(const auto& f:factoryPresets()){
        PresetEntry e{"factory:"+std::to_string(f.starter),f.info,f.view,f.starter,{},juce::Time(f.updatedSeconds*1000)};
        e.modules=factoryModuleNames(f.starter);
        if(!folders.empty()){
            e.file=folders.front().getChildFile("Factory").getChildFile(juce::String(f.starter)+".optisynth");
            seen.insert(e.file.getFullPathName().toStdString());
            if(e.file.existsAsFile()){
                try{
                    const auto stored=readPresetEntry(e.file);
                    e.info=stored.info;e.view=stored.view;e.updated=stored.updated;
                }catch(const std::exception& error){if(problems)problems->push_back(e.file.getFileName().toStdString()+": "+error.what());}
            }
        }
        list.push_back(std::move(e));
    }
    std::vector<PresetEntry> user;
    for(const auto& folder:folders){
        if(!folder.isDirectory())continue;
        auto files=folder.findChildFiles(juce::File::findFiles,true,"*.optisynth");files.sort();
        for(const auto& file:files){
            if(user.size()>=2000)break;
            if(!seen.insert(file.getFullPathName().toStdString()).second)continue;
            try{user.push_back(readPresetEntry(file));}
            catch(const std::exception& e){if(problems)problems->push_back(file.getFileName().toStdString()+": "+e.what());}
        }
        // Request 240: multis anywhere in the library.
        auto multis=folder.findChildFiles(juce::File::findFiles,true,"*.optisynthset");multis.sort();
        for(const auto& file:multis){
            if(user.size()>=2000)break;
            if(!seen.insert(file.getFullPathName().toStdString()).second)continue;
            try{user.push_back(readMultiEntry(file));}
            catch(const std::exception& e){if(problems)problems->push_back(file.getFileName().toStdString()+": "+e.what());}
        }
    }
    std::stable_sort(user.begin(),user.end(),[](const PresetEntry& a,const PresetEntry& b){return lowerCase(a.info.name)<lowerCase(b.info.name);});
    list.insert(list.end(),user.begin(),user.end());
    return list;
}
struct PresetFilter {
    std::string collection="all";   // all, favourites, factory, user
    bool multis=false;              // request 241: the Multis list; patches and multis never mix
    std::string category;           // empty: every category
    std::set<std::string> tags;     // all must match
    std::string search;             // every word must appear
};
inline bool presetMatches(const PresetEntry& e,const PresetFilter& f,const std::map<std::string,int>& favourites) {
    if(f.collection=="favourites"&&!favourites.count(e.key))return false;
    if(f.collection=="factory"&&!e.factory())return false;
    if(f.collection=="user"&&e.factory())return false;
    if(e.multi!=f.multis)return false;
    if(!f.category.empty()&&e.category()!=f.category)return false;
    for(const auto& t:f.tags)if(std::find(e.info.tags.begin(),e.info.tags.end(),t)==e.info.tags.end())return false;
    if(!f.search.empty()){
        const auto haystack=lowerCase(e.info.name+" "+e.category()+" "+joinTags(e.info.tags)+" "+e.info.description+" "+e.modules+" "+e.layers+(e.multi?" multi":""));
        std::istringstream words(lowerCase(f.search));std::string word;
        while(words>>word)if(haystack.find(word)==std::string::npos)return false;
    }
    return true;
}
inline juce::File presetFileFor(const juce::File& folder,const std::string& name) {
    auto base=juce::File::createLegalFileName(juce::String(name).trim());if(base.isEmpty())base="Untitled";
    return folder.getChildFile(base+".optisynth");
}
// ----- Request 236: preset backups -----
// The app points this at its library; with no library set, nothing is backed up (tests, tools).
inline juce::File& presetBackupLibrary(){static juce::File library;return library;}
inline juce::File presetBackupRoot(){const auto& l=presetBackupLibrary();return l==juce::File()?juce::File():l.getParentDirectory().getChildFile("Preset backups");}
inline bool isPresetFile(const juce::File& f){return f.hasFileExtension("optisynth;optisynthset");}
// Keeps the version a save is about to replace: Preset backups/Replaced/<name> <time>.<ext>.
inline void keepPreviousVersion(const juce::File& file){
    const auto root=presetBackupRoot();
    if(root==juce::File()||!file.existsAsFile()||!isPresetFile(file))return;
    const auto folder=root.getChildFile("Replaced");folder.createDirectory();
    const auto stamp=juce::Time::getCurrentTime().formatted("%Y-%m-%d %H%M%S");
    file.copyFileTo(folder.getNonexistentChildFile(file.getFileNameWithoutExtension()+" "+stamp,file.getFileExtension(),false));
    // Replaced versions older than 90 days go; the library itself is never touched.
    const auto cutoff=juce::Time::getCurrentTime()-juce::RelativeTime::days(90);
    for(const auto& old:folder.findChildFiles(juce::File::findFiles,false))
        if(isPresetFile(old)&&old.getLastModificationTime()<cutoff)old.deleteFile();
}
inline juce::File presetBackupDay(){return presetBackupRoot().getChildFile(juce::Time::getCurrentTime().formatted("%Y-%m-%d"));}
// Copies one library file into today's backup at the same place.
inline void mirrorIntoBackup(const juce::File& file){
    const auto& library=presetBackupLibrary();
    if(library==juce::File()||!file.existsAsFile()||!file.isAChildOf(library)||!isPresetFile(file))return;
    const auto target=presetBackupDay().getChildFile(file.getRelativePathFrom(library));
    target.getParentDirectory().createDirectory();file.copyFileTo(target);
}
// A dated copy of every preset and set in the library. Once a day unless fresh, which makes a
// new folder stamped with the time. Keeps the 30 newest dated folders. Returns the folder.
inline juce::File backupPresetLibrary(bool fresh=false){
    const auto& library=presetBackupLibrary();const auto root=presetBackupRoot();
    if(library==juce::File()||!library.isDirectory())return {};
    auto folder=presetBackupDay();
    if(folder.isDirectory()&&!fresh)return folder;
    if(fresh)folder=root.getChildFile(juce::Time::getCurrentTime().formatted("%Y-%m-%d %H%M%S"));
    folder.createDirectory();
    for(const auto& f:library.findChildFiles(juce::File::findFiles,true))
        if(isPresetFile(f)){const auto target=folder.getChildFile(f.getRelativePathFrom(library));target.getParentDirectory().createDirectory();f.copyFileTo(target);}
    // Only folders named by date (YYYY-MM-DD…) are pruned, newest 30 kept.
    juce::Array<juce::File> dated;
    for(const auto& d:root.findChildFiles(juce::File::findDirectories,false)){
        const auto n=d.getFileName();
        if(n.length()>=10&&n.substring(0,4).containsOnly("0123456789")&&n[4]=='-'&&n.substring(5,7).containsOnly("0123456789")&&n[7]=='-'&&n.substring(8,10).containsOnly("0123456789"))dated.add(d);
    }
    std::sort(dated.begin(),dated.end(),[](const juce::File& a,const juce::File& b){return a.getFileName()>b.getFileName();});
    for(int i=30;i<dated.size();++i)dated[i].deleteRecursively();
    return folder;
}
// Writes through a temporary sibling so a failed write leaves the old file intact.
// Request 236: the version being replaced is kept, and the new one joins today's backup.
inline void writePresetFile(const juce::File& file,const juce::var& json) {
    readRack(json);   // never write a file this app cannot open again
    const auto text=juce::JSON::toString(json);
    if(text.getNumBytesAsUTF8()>2*1024*1024)throw std::runtime_error("Patch file too large");
    file.getParentDirectory().createDirectory();
    juce::TemporaryFile temporary(file);
    backupPresetLibrary();keepPreviousVersion(file);
    if(!temporary.getFile().replaceWithText(text)||!temporary.overwriteTargetFileWithTemporary())
        throw std::runtime_error("Could not write "+file.getFullPathName().toStdString());
    mirrorIntoBackup(file);
}
// Changes only a multi's details, keeping its layers; the replaced version is backed up.
inline void updateMultiInfo(const juce::File& file,const PresetInfo& info){
    auto root=juce::JSON::parse(file);
    if(root["format"].toString()!="optisynth-set"||!root.getDynamicObject())throw std::runtime_error("Not an Optisynth multi");
    root.getDynamicObject()->setProperty("info",multiInfoJSON(info));
    backupPresetLibrary();keepPreviousVersion(file);
    juce::TemporaryFile temporary(file);
    if(!temporary.getFile().replaceWithText(juce::JSON::toString(root,false))||!temporary.overwriteTargetFileWithTemporary())
        throw std::runtime_error("Could not write "+file.getFullPathName().toStdString());
    mirrorIntoBackup(file);
}
// Changes only the browser fields of a user preset; everything else is kept as written.
inline void updatePresetInfo(const juce::File& file,const PresetInfo& info) {
    if(file.getSize()>2*1024*1024)throw std::runtime_error("Patch file too large");
    auto value=juce::JSON::parse(file);
    if(!value.isObject()||value["format"].toString()!="optisynth.rack"||!value["version"].isInt()||int(value["version"])<6){
        auto d=readRack(value);d.info=info;writePresetFile(file,rackJSON(d));return;   // older formats are upgraded whole
    }
    auto* object=value.getDynamicObject();auto* fields=new juce::DynamicObject;
    fields->setProperty("name",juce::String(info.name));fields->setProperty("category",juce::String(info.category));
    fields->setProperty("description",juce::String(info.description));
    juce::Array<juce::var> tags;for(const auto& t:info.tags)tags.add(juce::String(t));fields->setProperty("tags",tags);
    object->setProperty("info",juce::var(fields));
    writePresetFile(file,value);
}
}
