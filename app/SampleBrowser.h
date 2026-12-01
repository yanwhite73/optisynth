#pragma once
#include "PresetLibrary.h"

namespace optisynth {
class SampleBrowser final : public juce::Component, private juce::FileBrowserListener {
public:
    SampleBrowser(Preferences& settings,std::function<void(juce::File,bool)> load)
        : prefs(settings),onLoad(std::move(load)),
          files(juce::FileBrowserComponent::openMode|juce::FileBrowserComponent::canSelectFiles,
                startingFolder(settings),&wav,nullptr){
        auto saved=juce::JSON::parse(prefs.text("sampleBookmarks"));
        if(auto entries=saved.getArray())for(const auto& item:*entries){
            auto path=item["path"].toString();
            if(juce::File::isAbsolutePath(path))bookmarks[path]=item["tags"].toString();
        }
        for(auto* c:std::initializer_list<juce::Component*>{&files,&savedPaths,&search,&tags,&save,&forget,&normalize,&open})
            addAndMakeVisible(c);
        setOpaque(true);
        files.setComponentID("files");savedPaths.setComponentID("paths");tags.setComponentID("tags");
        search.setComponentID("search");save.setComponentID("save");forget.setComponentID("forget");
        normalize.setComponentID("normalize");open.setComponentID("load");
        savedPaths.setTextWhenNothingSelected("Saved paths");
        search.setTextToShowWhenEmpty("Find saved paths or tags",juce::Colours::grey);
        search.onTextChange=[this]{refreshPaths();};
        tags.setTextToShowWhenEmpty("Tags, separated by commas",juce::Colours::grey);
        tags.onReturnKey=[this]{saveCurrent();};
        save.onClick=[this]{saveCurrent();};
        forget.setTooltip("Remove this saved path and its tags");
        forget.onClick=[this]{
            bookmarks.erase(bookmarkTarget);persist();refreshPaths();showTarget();
        };
        savedPaths.onChange=[this]{
            const int i=savedPaths.getSelectedId()-1;
            if(!juce::isPositiveAndBelow(i,matches.size()))return;
            const juce::File f(matches[i]);
            if(f.exists()){
                files.setRoot(f.isDirectory()?f:f.getParentDirectory());
                files.setFileName(f.isDirectory()?juce::String{}:f.getFileName());
                updateSelection();
            }else{
                bookmarkTarget=f.getFullPathName();showTarget();
                open.setEnabled(false);save.setEnabled(false);
                savedPaths.setTooltip("Saved location is unavailable: "+bookmarkTarget);
            }
        };
        normalize.setTooltip("Peak-normalize this sample to -1 dBFS on load. Both stereo channels use the same gain.");
        normalize.setToggleState(prefs.flag("normalizeSampleImports",false),juce::dontSendNotification);
        normalize.onClick=[this]{prefs.set("normalizeSampleImports",normalize.getToggleState());};
        open.onClick=[this]{accept(files.getSelectedFile(0));};
        files.addListener(this);
        refreshPaths();updateSelection();setSize(600,420);
    }
    ~SampleBrowser() override{files.removeListener(this);}
    static juce::File startingFolder(const Preferences& prefs){
        auto path=prefs.text("lastSampleFolder");
        if(juce::File::isAbsolutePath(path)&&juce::File(path).isDirectory())return juce::File(path);
        return juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    }
    void paint(juce::Graphics& g) override{g.fillAll(juce::Colour(0xff242b30));}
    void resized() override{
        auto r=getLocalBounds().reduced(10);
        auto row=r.removeFromTop(28);
        search.setBounds(row.removeFromRight(row.getWidth()/2).reduced(2,0));savedPaths.setBounds(row.reduced(2,0));
        auto actions=r.removeFromBottom(32);open.setBounds(actions.removeFromRight(102).reduced(2));normalize.setBounds(actions.reduced(2));
        auto mark=r.removeFromBottom(32);forget.setBounds(mark.removeFromRight(66).reduced(2));save.setBounds(mark.removeFromRight(108).reduced(2));tags.setBounds(mark.reduced(2));
        files.setBounds(r.reduced(0,4));
    }
private:
    Preferences& prefs;
    std::function<void(juce::File,bool)> onLoad;
    juce::WildcardFileFilter wav{"*.wav","*","WAV audio"};
    juce::FileBrowserComponent files;
    juce::ComboBox savedPaths;
    juce::TextEditor search,tags;
    juce::TextButton save,forget{"Forget"},open{"Load WAV"};
    juce::ToggleButton normalize{"Normalize to -1 dBFS"};
    std::map<juce::String,juce::String> bookmarks;
    juce::StringArray matches;
    juce::String bookmarkTarget;
    static bool isWav(const juce::File& f){return f.hasFileExtension("wav")&&f.existsAsFile();}
    void persist(){
        juce::Array<juce::var> list;
        for(const auto& [path,labels]:bookmarks){
            auto* e=new juce::DynamicObject;e->setProperty("path",path);e->setProperty("tags",labels);list.add(juce::var(e));
        }
        prefs.set("sampleBookmarks",juce::JSON::toString(juce::var(list),true));
    }
    void refreshPaths(){
        savedPaths.clear(juce::dontSendNotification);matches.clear();
        const auto query=search.getText().trim();
        for(const auto& [path,labels]:bookmarks){
            if(query.isNotEmpty()&&!(path+" "+labels).containsIgnoreCase(query))continue;
            matches.add(path);
            const juce::File file(path);
            const auto name=file.getFileName().isEmpty()?path:file.getFileName();
            savedPaths.addItem(name+(labels.isEmpty()?juce::String{}:"  ["+labels+"]")+"   "+file.getParentDirectory().getFullPathName(),matches.size());
        }
    }
    void showTarget(){
        auto i=bookmarks.find(bookmarkTarget);
        tags.setText(i==bookmarks.end()?juce::String{}:i->second,false);
        forget.setEnabled(i!=bookmarks.end());
        save.setEnabled(true);save.setButtonText(juce::File(bookmarkTarget).isDirectory()?"Save folder":"Save WAV path");
        save.setTooltip(bookmarkTarget);
        savedPaths.setTooltip(bookmarkTarget);
        savedPaths.setSelectedId(matches.indexOf(bookmarkTarget)+1,juce::dontSendNotification);
    }
    void saveCurrent(){
        if(!save.isEnabled())return;
        juce::StringArray labels;
        for(auto& t:parseTags(tags.getText().toStdString()))labels.add(juce::String(t));
        bookmarks[bookmarkTarget]=labels.joinIntoString(", ");persist();refreshPaths();showTarget();
    }
    void updateSelection(){
        const auto file=files.getSelectedFile(0);
        open.setEnabled(isWav(file));
        const auto target=(isWav(file)?file:files.getRoot()).getFullPathName();
        if(target!=bookmarkTarget){bookmarkTarget=target;showTarget();}
    }
    void accept(const juce::File& f){
        if(!isWav(f))return;
        const bool enabled=normalize.getToggleState();
        auto callback=onLoad;
        if(auto* box=findParentComponentOfClass<juce::CallOutBox>())box->dismiss();
        callback(f,enabled);
    }
    void selectionChanged() override{updateSelection();}
    void fileClicked(const juce::File&,const juce::MouseEvent&) override{updateSelection();}
    void fileDoubleClicked(const juce::File& f) override{accept(f);}
    void browserRootChanged(const juce::File& folder) override{
        if(folder.isDirectory())prefs.set("lastSampleFolder",folder.getFullPathName());
        updateSelection();
    }
};
}
