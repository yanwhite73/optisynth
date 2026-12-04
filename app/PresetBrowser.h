#pragma once
#include "Panel.h"
#include "PresetLibrary.h"

// Request 71: preset browser overlay. Collections and categories on the left, search
// and tag chips above a sortable table, details / metadata editing on the right.
namespace {
const juce::String starOn=juce::String::fromUTF8("\xe2\x98\x85"),starOff=juce::String::fromUTF8("\xe2\x98\x86");
class PresetBrowser final : public juce::Component, private TableListBoxModel {
    // A small selectable list with counts (collections / categories).
    struct SideList final : ListBoxModel {
        struct Row { juce::String label;std::string value;int count=0; };
        std::vector<Row> rows;std::function<void(const std::string&)> chosen;bool refreshing=false;
        int getNumRows() override {return int(rows.size());}
        void paintListBoxItem(int row,Graphics& g,int width,int height,bool selected) override {
            if(row<0||row>=int(rows.size()))return;
            if(selected){g.setColour(teal.withAlpha(.28f));g.fillRoundedRectangle(2,1,float(width-4),float(height-2),4);}
            g.setColour(paper.withAlpha(selected?1.f:.82f));g.setFont(font(13));
            g.drawText(rows[size_t(row)].label,10,0,width-56,height,Justification::centredLeft);
            g.setColour(paper.withAlpha(.45f));g.setFont(font(11));g.drawText(String(rows[size_t(row)].count),width-48,0,38,height,Justification::centredRight);
        }
        void selectedRowsChanged(int row) override {if(!refreshing&&row>=0&&row<int(rows.size())&&chosen)chosen(rows[size_t(row)].value);}
    };
public:
    std::function<void(const PresetEntry&)> load;
    std::function<void()> close,importFile,exportFile;
    // Returns "" on success, "exists" when overwrite is needed, otherwise an error.
    std::function<std::string(const PresetInfo&,bool panelView,bool overwrite)> saveCurrent;
    std::function<void(bool multis)> kindChanged;   // request 241: the Patches or Multis tab was chosen
    std::function<void(const std::string& key,const PresetInfo&)> infoEdited;
    std::function<void()> favouritesChanged;
    PresetFilter filter;

    PresetBrowser(Preferences& preferences,juce::File libraryFolder,bool scanOnOpen=true):prefs(preferences),library(std::move(libraryFolder)){
        setWantsKeyboardFocus(true);
        for(auto* c:std::initializer_list<juce::Component*>{&collections,&categories,&search,&clearFilters,&table,&title,&meta,&description,&loadButton,&favouriteButton,
            &nameLabel,&nameEdit,&categoryLabel,&categoryBox,&tagsLabel,&tagsEdit,&notesLabel,&notesEdit,&panelToggle,&patchesTab,&multisTab,&apply,&cancel,&note,&saveNew,
            &folderLabel,&addFolder,&reveal,&importButton,&exportButton,&keepSequence,&closeButton})addAndMakeVisible(c);
        for(auto* list:{&collections,&categories}){list->setRowHeight(28);list->setColour(ListBox::backgroundColourId,Colours::transparentBlack);list->setColour(ListBox::outlineColourId,Colours::transparentBlack);}
        collections.setModel(&collectionRows);categories.setModel(&categoryRows);
        collectionRows.chosen=[this](const std::string& v){filter.collection=v;applyFilter();};
        categoryRows.chosen=[this](const std::string& v){filter.category=v;applyFilter();};
        style(search);search.setTextToShowWhenEmpty("Search name, category, tag or description",paper.withAlpha(.4f));
        search.onTextChange=[this]{filter.search=search.getText().toStdString();applyFilter();};
        search.onEscapeKey=[this]{if(close)close();};
        clearFilters.onClick=[this]{filter=PresetFilter{};search.clear();applyFilter();};
        table.setModel(this);table.setRowHeight(26);table.setColour(ListBox::backgroundColourId,Colour(0xff1b1f22));
        table.setColour(ListBox::outlineColourId,Colours::transparentBlack);table.setOutlineThickness(0);table.getViewport()->setScrollBarsShown(true,false);
        auto& h=table.getHeader();
        h.addColumn("Rating",1,68,68,68,TableHeaderComponent::visible|TableHeaderComponent::sortable);
        h.addColumn("Name",2,230,120,400,TableHeaderComponent::defaultFlags);
        h.addColumn("Updated",6,105,85,160,TableHeaderComponent::defaultFlags);
        h.addColumn("Category",3,100,70,160,TableHeaderComponent::defaultFlags);
        h.addColumn("Tags",4,190,80,600,TableHeaderComponent::defaultFlags);
        h.addColumn("Source",5,70,50,140,TableHeaderComponent::defaultFlags);
        h.setStretchToFitActive(true);h.setColour(TableHeaderComponent::backgroundColourId,Colour(0xff2a3034));h.setColour(TableHeaderComponent::textColourId,paper);
        h.setColour(TableHeaderComponent::outlineColourId,Colour(0xff1b1f22));
        title.setFont(font(21));title.setColour(Label::textColourId,paper);
        meta.setFont(font(12));meta.setColour(Label::textColourId,teal);
        description.setFont(font(12));description.setColour(Label::textColourId,paper.withAlpha(.8f));description.setJustificationType(Justification::topLeft);
        note.setFont(font(11));note.setColour(Label::textColourId,paper.withAlpha(.6f));note.setJustificationType(Justification::topLeft);
        for(auto* l:{&nameLabel,&categoryLabel,&tagsLabel,&notesLabel}){l->setFont(font(10));l->setColour(Label::textColourId,paper.withAlpha(.6f));}
        nameLabel.setText("NAME",dontSendNotification);categoryLabel.setText("CATEGORY  (choose, or type a new one)",dontSendNotification);
        tagsLabel.setText("TAGS  (comma separated; Tab completes)",dontSendNotification);notesLabel.setText("DESCRIPTION",dontSendNotification);
        style(nameEdit);style(tagsEdit);style(notesEdit);notesEdit.setMultiLine(true,true);notesEdit.setReturnKeyStartsNewLine(true);
        categoryBox.setEditableText(true);refreshCategoryChoices();
        // Request 235: the last item starts a new category in the box.
        categoryBox.onChange=[this]{if(categoryBox.getSelectedId()==kNewCategory){categoryBox.setText({},dontSendNotification);categoryBox.showEditor();}};
        // Request 235: tag suggestions under the field; Tab or a click completes the word being typed.
        tagsEdit.onTextChange=[this]{updateTagSuggestions();};
        tagsEdit.addKeyListener(&tabCompleter);
        tabCompleter.complete=[this]{return acceptTagSuggestion(0);};
        categoryBox.setColour(ComboBox::backgroundColourId,Colour(0xff262b2f));categoryBox.setColour(ComboBox::textColourId,paper);categoryBox.setColour(ComboBox::outlineColourId,Colour(0xff3c4449));
        // Request 241: patches and multis are separate lists.
        for(auto* t:{&patchesTab,&multisTab}){t->setClickingTogglesState(false);t->setColour(TextButton::buttonOnColourId,Colour(0xff86b9c7));t->setColour(TextButton::textColourOnId,Colour(0xff1c2125));}
        patchesTab.setConnectedEdges(Button::ConnectedOnRight);multisTab.setConnectedEdges(Button::ConnectedOnLeft);
        patchesTab.setTooltip("Patches: one sound, loaded into the layer you are editing");multisTab.setTooltip("Multis: every layer, the mixer and the tempo");
        patchesTab.onClick=[this]{showKind(false);if(kindChanged)kindChanged(false);};multisTab.onClick=[this]{showKind(true);if(kindChanged)kindChanged(true);};
        patchesTab.setToggleState(true,dontSendNotification);
        panelToggle.setButtonText("Open in synth panel view");panelToggle.setColour(ToggleButton::textColourId,paper);panelToggle.setColour(ToggleButton::tickColourId,paper);
        loadButton.onClick=[this]{if(const auto* e=selectedEntry())if(load)load(*e);};
        favouriteButton.setTooltip("Click to cycle through one, two, three and no stars");
        favouriteButton.onClick=[this]{if(const auto* e=selectedEntry())cycleRating(e->key);};
        apply.onClick=[this]{applyEdits(false);};cancel.onClick=[this]{saving=false;showDetails();};
        saveNew.onClick=[this]{if(requestSaveForm)requestSaveForm();};
        folderLabel.setFont(font(11));folderLabel.setColour(Label::textColourId,paper.withAlpha(.55f));
        addFolder.onClick=[this]{chooseFolder();};
        reveal.onClick=[this]{const auto* e=selectedEntry();(e&&e->file.existsAsFile()?e->file:library).revealToUser();};
        importButton.onClick=[this]{if(importFile)importFile();};exportButton.onClick=[this]{if(exportFile)exportFile();};
        keepSequence.setButtonText("Keep current sequence");keepSequence.setColour(ToggleButton::textColourId,paper);keepSequence.setColour(ToggleButton::tickColourId,paper);
        keepSequence.setToggleState(prefs.flag("keepSequence",true),dontSendNotification);
        keepSequence.setTooltip("Presets with a sequencer load their own pattern and tempo. Other instruments can keep the current sequence.");
        keepSequence.onClick=[this]{prefs.set("keepSequence",keepSequence.getToggleState());};
        closeButton.onClick=[this]{if(close)close();};
        const auto stored=JSON::parse(prefs.text("presetRatings"));
        if(const auto* rows=stored.getArray()){
            for(const auto& row:*rows){
                if(!row.isArray()||row.size()!=2||!row[0].isString())continue;
                const auto key=row[0].toString().toStdString();
                const int stars=int(row[1]);
                if(!key.empty()&&stars>=1&&stars<=3)favourites[key]=stars;
            }
        }else for(const auto& key:prefs.list("favourites"))favourites[key.toStdString()]=1;
        setSortOrder(std::clamp(int(prefs.number("presetSortColumn",6)),0,6),prefs.flag("presetSortAscending",false));
        multisTab.setEnabled(scanOnOpen);
        if(scanOnOpen)rescan();
    }
    ~PresetBrowser() override {table.setModel(nullptr);collections.setModel(nullptr);categories.setModel(nullptr);}
    std::function<void()> requestSaveForm;
    std::vector<juce::File> folders() const {std::vector<juce::File> f{library};for(const auto& extra:prefs.list("libraryFolders"))f.emplace_back(extra);return f;}
    const juce::File& libraryFolder() const {return library;}
    juce::File userFolder() const {return library.getChildFile("User");}   // request 73: user presets live in Presets/User
    void focusList(){
        table.grabKeyboardFocus();
        if((sortColumn==1 || sortColumn==6) && !visibleRows.empty())table.scrollToEnsureRowIsOnscreen(0);
    }
    bool keepCurrentSequence() const {return keepSequence.getToggleState();}
    void setKeepSequence(bool keep){keepSequence.setToggleState(keep,dontSendNotification);prefs.set("keepSequence",keep);}
    void setSortOrder(int column,bool ascending){
        table.getHeader().setSortColumnId(column,ascending);
        sortOrderChanged(column,ascending);
    }
    void ensureScanned(){if(!scanned)rescan();}
    void rescan(){
        scanned=true;
        problems.clear();entries=scanPresets(folders(),&problems);
        folderLabel.setText("Presets: "+library.getFullPathName()+(folders().size()>1?"  +"+String(int(folders().size())-1)+" folder(s)":"")+(problems.empty()?"":"  |  "+String(int(problems.size()))+" unreadable file(s)"),dontSendNotification);
        folderLabel.setTooltip(problems.empty()?String():String(joinLines(problems)));
        applyFilter();
    }
    void addFolderPath(const juce::File& folder){auto list=prefs.list("libraryFolders");list.addIfNotAlreadyThere(folder.getFullPathName());prefs.setList("libraryFolders",list);rescan();}
    void applyFilter(){
        const bool favouritesView=filter.collection=="favourites";
        if(favouritesView!=sortingFavourites){
            sortingFavourites=favouritesView;
            setSortOrder(std::clamp(int(prefs.number(favouritesView?"favouriteSortColumn":"presetSortColumn",favouritesView?1:6)),0,6),
                         prefs.flag(favouritesView?"favouriteSortAscending":"presetSortAscending",false));
            return;
        }
        // Sidebar counts: collections over everything, categories within the collection.
        auto count=[&](const PresetFilter& f){int n=0;for(const auto& e:entries)n+=presetMatches(e,f,favourites)?1:0;return n;};
        collectionRows.refreshing=categoryRows.refreshing=true;
        collectionRows.rows.clear();
        for(const auto& [label,value]:std::vector<std::pair<juce::String,std::string>>{{filter.multis?String("All multis"):String("All patches"),"all"},{starOn+"  Favourites","favourites"},{"Factory","factory"},{"User library","user"}}){
            PresetFilter f;f.collection=value;f.multis=filter.multis;collectionRows.rows.push_back({label,value,count(f)});}   // counts within the tab (request 241)
        categoryRows.rows.clear();PresetFilter within;within.collection=filter.collection;within.multis=filter.multis;
        categoryRows.rows.push_back({"Any category","",count(within)});
        std::vector<std::string> names=presetCategories();
        for(const auto& e:entries)if(std::find(names.begin(),names.end(),e.category())==names.end())names.push_back(e.category());
        for(const auto& c:names){PresetFilter f=within;f.category=c;const int n=count(f);if(n>0||c==filter.category)categoryRows.rows.push_back({c,c,n});}
        collections.updateContent();categories.updateContent();
        for(size_t i=0;i<collectionRows.rows.size();++i)if(collectionRows.rows[i].value==filter.collection)collections.selectRow(int(i));
        for(size_t i=0;i<categoryRows.rows.size();++i)if(categoryRows.rows[i].value==filter.category)categories.selectRow(int(i));
        collectionRows.refreshing=categoryRows.refreshing=false;
        const auto keep=selectedKey.empty()?current:selectedKey;
        visibleRows.clear();for(size_t i=0;i<entries.size();++i)if(presetMatches(entries[i],filter,favourites))visibleRows.push_back(i);
        sortRows(visibleRows);rebuildChips();table.updateContent();table.repaint();
        selectKey(keep);showDetails();
    }
    size_t visibleCount() const {return visibleRows.size();}
    const PresetEntry& visibleEntry(size_t i) const {return entries[visibleRows[i]];}
    const PresetEntry* entry(const std::string& key) const {for(const auto& e:entries)if(e.key==key)return &e;return nullptr;}
    const PresetEntry* entryForFile(const juce::File& file) const {
        for(const auto& e:entries)if(e.file==file)return &e;
        return nullptr;
    }
    // Previous / next through the filtered, sorted list; wraps. When the current preset is
    // not in that list (or the list is empty) it steps through every preset instead.
    // Steps through patches, or with multis=true through multis (request 242: without changing the tab shown).
    const PresetEntry* step(const std::string& from,int delta,bool multis=false){
        std::vector<size_t> all;for(size_t i=0;i<entries.size();++i)if(entries[i].multi==multis)all.push_back(i);
        auto contains=[&](const std::vector<size_t>& rows){return std::any_of(rows.begin(),rows.end(),[&](size_t i){return entries[i].key==from;});};
        sortRows(all);
        const bool sameKind=filter.multis==multis;
        const auto& rows=sameKind&&!visibleRows.empty()&&(contains(visibleRows)||!contains(all))?visibleRows:all;
        if(rows.empty())return nullptr;int at=-1;
        for(size_t i=0;i<rows.size();++i)if(entries[rows[i]].key==from)at=int(i);
        const int n=int(rows.size());const int next=at<0?(delta>0?0:n-1):((at+delta)%n+n)%n;
        const auto index=rows[size_t(next)];if(sameKind)selectKey(entries[index].key);return &entries[index];
    }
    void setCurrent(const std::string& key){current=key;if(!saving)selectKey(key);table.repaint();}
    int rating(const std::string& key) const {
        const auto it=favourites.find(key);return it==favourites.end()?0:it->second;
    }
    bool isFavourite(const std::string& key) const {return rating(key)>0;}
    void cycleRating(const std::string& key){setRating(key,(rating(key)+1)%4);}
    void setRating(const std::string& key,int stars){
        if(key.empty()||stars<0||stars>3||stars==rating(key))return;
        if(stars==0)favourites.erase(key);else favourites[key]=stars;
        Array<var> rows;StringArray list;
        for(const auto& item:favourites){
            const String id(item.first);list.add(id);
            rows.add(var(Array<var>{id,item.second}));
        }
        prefs.set("presetRatings",JSON::toString(var(rows),true));
        prefs.setList("favourites",list);
        applyFilter();if(favouritesChanged)favouritesChanged();
    }
    // layered: more than one layer is in use, so the form offers to save a multi (request 240).
    void showSaveForm(const PresetInfo& info,bool panelView){
        showKind(false);   // patches save beside patches
        saving=true;title.setText("Save current sound",dontSendNotification);refreshCategoryChoices();
        nameEdit.setText(info.name.empty()?"Untitled":info.name,false);setCategory(info.category.empty()?"Pad":info.category);
        tagsEdit.setText(joinTags(info.tags),false);notesEdit.setText(info.description,false);panelToggle.setToggleState(panelView,dontSendNotification);
        layoutDetails();nameEdit.grabKeyboardFocus();nameEdit.selectAll();
    }
    bool isSaving() const {return saving;}
    bool collectionsShowAll() const {return collections.getHeight()>=int(collectionRows.rows.size())*collections.getRowHeight();}
    // Request 241: which list the browser shows.
    void showKind(bool multis){
        patchesTab.setToggleState(!multis,dontSendNotification);multisTab.setToggleState(multis,dontSendNotification);
        saveNew.setButtonText(multis?"Save multi...":"Save current sound...");
        loadButton.setButtonText(!multis&&patchTarget.isNotEmpty()?"Load into "+patchTarget:String("Load"));
        if(filter.multis==multis)return;
        filter.multis=multis;filter.category.clear();filter.tags.clear();applyFilter();
    }
    bool showingMultis() const {return filter.multis;}
    // Request 242: with Multi on, a patch loads into the layer being edited; say which. Empty when Multi is off.
    void setPatchTarget(const String& layerLetter){
        patchTarget=layerLetter;
        loadButton.setButtonText(!filter.multis&&layerLetter.isNotEmpty()?"Load into "+layerLetter:String("Load"));
        patchesTab.setButtonText(layerLetter.isNotEmpty()?"Patches > "+layerLetter:String("Patches"));
        patchesTab.setTooltip(layerLetter.isNotEmpty()?"Patches: load one into layer "+layerLetter+", the layer you are editing":String("Patches: one sound"));
        showDetails();repaint();
    }
    String loadText() const {return loadButton.getButtonText();}
    bool suggestionsHidden() const {return std::none_of(suggestionChips.begin(),suggestionChips.end(),[](const auto& c){return c->isVisible();});}
    // Leaves an unfinished save form, so opening the browser shows the list and details.
    void endSaving(){if(saving){saving=false;showDetails();}}
    void selectKey(const std::string& key){
        int row=-1;for(size_t i=0;i<visibleRows.size();++i)if(entries[visibleRows[i]].key==key)row=int(i);
        selectedKey=row>=0?key:std::string{};
        if(row>=0){table.selectRow(row,false,true);table.scrollToEnsureRowIsOnscreen(row);}else table.deselectAllRows();
        if(!saving)showDetails();
    }
    // Request 235: every category in use, built-in ones first, then the library's own.
    std::vector<std::string> categoryChoices() const {
        std::vector<std::string> names=presetCategories();
        for(const auto& e:entries)if(!e.category().empty()&&std::find(names.begin(),names.end(),e.category())==names.end())names.push_back(e.category());
        return names;
    }
    // Tags in use across the factory and the library, most used first.
    std::vector<std::string> knownTags() const {
        std::map<std::string,int> frequency;for(const auto& e:entries)for(const auto& t:e.info.tags)++frequency[t];
        std::vector<std::pair<std::string,int>> list(frequency.begin(),frequency.end());
        std::stable_sort(list.begin(),list.end(),[](const auto& a,const auto& b){return a.second>b.second;});
        std::vector<std::string> out;for(const auto& t:list)out.push_back(t.first);return out;
    }
    std::vector<std::string> tagSuggestions() const {return suggested;}
    const std::vector<PresetEntry>& allEntries() const {return entries;}
    // Replaces the word being typed with a suggestion and starts the next tag.
    bool acceptTagSuggestion(int index){
        if(index<0||index>=int(suggested.size()))return false;
        auto text=tagsEdit.getText();const int comma=text.lastIndexOfChar(',');
        text=(comma>=0?text.substring(0,comma+1)+" ":String())+String(suggested[size_t(index)])+", ";
        tagsEdit.setText(text,false);tagsEdit.moveCaretToEnd();updateTagSuggestions();return true;
    }
    void typeTags(const String& text){tagsEdit.setText(text,false);tagsEdit.moveCaretToEnd();updateTagSuggestions();}
    // Tests: fill the save form and confirm overwrite without a dialog.
    std::string saveFromForm(bool overwrite){return applyEdits(overwrite);}
    void setFormFields(const std::string& name,const std::string& category,const std::string& tags,const std::string& notes){
        nameEdit.setText(name,false);setCategory(category);tagsEdit.setText(tags,false);notesEdit.setText(notes,false);
    }
    void toggleTag(const std::string& tag){if(!filter.tags.erase(tag))filter.tags.insert(tag);applyFilter();}
    // Arrow keys and Return always reach the list, wherever focus is in the browser (not while typing).
    bool keyPressed(const KeyPress& key) override {
        if(key==KeyPress::escapeKey){if(close)close();return true;}
        const bool listKey=key==KeyPress::upKey||key==KeyPress::downKey||key==KeyPress::pageUpKey||key==KeyPress::pageDownKey||key==KeyPress::returnKey;
        const bool typing=dynamic_cast<TextEditor*>(juce::Component::getCurrentlyFocusedComponent())!=nullptr;
        if(listKey&&!typing){
            if(!table.hasKeyboardFocus(true))table.grabKeyboardFocus();
            if(table.getSelectedRow()<0&&!visibleRows.empty()&&key!=KeyPress::returnKey){table.selectRow(0);return true;}
            return table.keyPressed(key);
        }
        return false;
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff1f2427));
        g.setColour(Colour(0xff2b3236));g.drawVerticalLine(sideWidth,10,float(getHeight()-footer-6));g.drawVerticalLine(getWidth()-detailWidth-6,10,float(getHeight()-footer-6));
        g.drawHorizontalLine(getHeight()-footer-2,12,float(getWidth()-12));
        g.setColour(paper.withAlpha(.55f));g.setFont(font(10));
        g.drawText("COLLECTIONS",22,collections.getY()-20,160,18,Justification::centredLeft);
        g.drawText("CATEGORIES",22,categories.getY()-22,160,18,Justification::centredLeft);
        int total=0;for(const auto& e:entries)total+=e.multi==filter.multis?1:0;
        String count=String(int(visibleRows.size()))+" of "+String(total)+(filter.multis?" multis":" patches");
        if(!filter.multis&&patchTarget.isNotEmpty())count+="  /  a patch loads into layer "+patchTarget;   // request 242
        g.drawText(count,table.getX(),getHeight()-footer-24,420,18,Justification::centredLeft);
        if(tagChips.empty())g.drawText("No tags in these results",table.getX(),chipTop,300,26,Justification::centredLeft);
    }
    void resized() override {
        const int w=getWidth(),h=getHeight();detailWidth=std::clamp(w/4,300,360);
        constexpr int collectionRowsShown=4,top=70;   // request 241: Patches | Multis tabs sit above the collections
        patchesTab.setBounds(12,10,(sideWidth-24)/2,30);multisTab.setBounds(12+(sideWidth-24)/2,10,(sideWidth-24)-(sideWidth-24)/2,30);
        collections.setBounds(12,top,sideWidth-24,collectionRowsShown*28+4);
        categories.setBounds(12,top+collectionRowsShown*28+40,sideWidth-24,h-footer-(top+collectionRowsShown*28+40)-12);
        const int left=sideWidth+12,right=w-detailWidth-18;
        search.setBounds(left,10,right-left-110,30);clearFilters.setBounds(right-102,10,102,30);
        chipTop=48;layoutChips(left,right);
        table.setBounds(left,82,right-left,h-footer-82-28);
        const int y=h-footer+6;
        folderLabel.setBounds(16,y,std::max(120,w-16-(130+80+110+110+190+80)-12),28);
        int x=w-12;auto place=[&](juce::Component& c,int width){x-=width;c.setBounds(x,y,width,28);x-=8;};
        place(closeButton,80);place(keepSequence,182);place(exportButton,104);place(importButton,104);place(reveal,74);place(addFolder,110);
        layoutDetails();
    }
private:
    static constexpr int sideWidth=210,footer=46;
    int detailWidth=320,chipTop=48;
    Preferences& prefs;juce::File library;
    std::vector<PresetEntry> entries;std::vector<size_t> visibleRows;std::vector<std::string> problems;
    std::map<std::string,int> favourites;bool sortingFavourites=false;std::string selectedKey,current;bool saving=false;int sortColumn=0;bool sortForwards=true;
    SideList collectionRows,categoryRows;ListBox collections{"Collections"},categories{"Categories"};
    TextEditor search;TextButton clearFilters{"Clear filters"};TableListBox table{"Presets"};
    std::vector<std::unique_ptr<TextButton>> tagChips;
    Label title,meta,description,note,nameLabel,categoryLabel,tagsLabel,notesLabel,folderLabel;
    TextButton loadButton{"Load"},favouriteButton{starOff+" Favourite"},apply{"Save details"},cancel{"Cancel"},saveNew{"Save current sound..."};
    bool scanned=false;
    TextEditor nameEdit,tagsEdit,notesEdit;ComboBox categoryBox;ToggleButton panelToggle;TextButton patchesTab{"Patches"},multisTab{"Multis"};
    String patchTarget;   // request 242: the layer a patch loads into, when Multi is on
    static constexpr int kNewCategory=1000;
    std::vector<std::string> suggested;std::vector<std::unique_ptr<TextButton>> suggestionChips;
    struct TabCompleter final : KeyListener {
        std::function<bool()> complete;
        bool keyPressed(const KeyPress& k,Component*) override {return k==KeyPress::tabKey&&complete&&complete();}
    } tabCompleter;
    void refreshCategoryChoices(){
        const auto text=categoryBox.getText();categoryBox.clear(dontSendNotification);
        const auto names=categoryChoices();
        for(size_t i=0;i<names.size();++i)categoryBox.addItem(String(names[i]),int(i)+1);
        categoryBox.addSeparator();categoryBox.addItem("New category...",kNewCategory);
        categoryBox.setText(text,dontSendNotification);
    }
    void updateTagSuggestions(){
        const auto text=tagsEdit.getText();const int comma=text.lastIndexOfChar(',');
        const auto word=normaliseTag((comma>=0?text.substring(comma+1):text).trim().toStdString());
        const auto have=parseTags(text.toStdString());
        suggested.clear();
        if(!word.empty()){
            const auto known=knownTags();
            for(int pass=0;pass<2&&suggested.size()<6;++pass)   // words that start with it, then words that contain it
                for(const auto& t:known){
                    if(suggested.size()>=6)break;
                    const bool match=pass==0?t.rfind(word,0)==0:t.find(word)!=std::string::npos&&t.rfind(word,0)!=0;
                    if(match&&t!=word&&std::find(have.begin(),have.end(),t)==have.end()&&std::find(suggested.begin(),suggested.end(),t)==suggested.end())suggested.push_back(t);
                }
        }
        suggestionChips.clear();
        for(size_t i=0;i<suggested.size();++i){
            auto chip=std::make_unique<TextButton>(String(suggested[i]));
            chip->setColour(TextButton::buttonColourId,Colour(0xff2f3a3f));chip->setColour(TextButton::textColourOffId,paper);
            chip->onClick=[this,i]{MessageManager::callAsync([safe=Component::SafePointer<PresetBrowser>(this),i]{if(safe)safe->acceptTagSuggestion(int(i));});};
            chip->setTooltip(i==0?"Tab completes this tag":"Click to complete");
            addAndMakeVisible(*chip);suggestionChips.push_back(std::move(chip));
        }
        layoutDetails();
    }
    TextButton addFolder{"Add folder..."},reveal{"Reveal"},importButton{"Import file..."},exportButton{"Export file..."},closeButton{"Close"};ToggleButton keepSequence;
    std::unique_ptr<FileChooser> chooser;
    static String joinLines(const std::vector<std::string>& lines){String s;for(const auto& l:lines)s+=String(l)+"\n";return s.trimEnd();}
    static void style(TextEditor& e){e.setFont(font(13));e.setColour(TextEditor::backgroundColourId,Colour(0xff262b2f));e.setColour(TextEditor::textColourId,paper);
        e.setColour(TextEditor::outlineColourId,Colour(0xff3c4449));e.setColour(TextEditor::focusedOutlineColourId,teal);e.setIndents(8,6);}
    const PresetEntry* selectedEntry() const {return entry(selectedKey);}
    void setCategory(const std::string& c){categoryBox.setText(String(c),dontSendNotification);}
    void sortRows(std::vector<size_t>& rows) const {
        if(sortColumn==1){
            std::stable_sort(rows.begin(),rows.end(),[&](size_t a,size_t b){
                const int x=rating(entries[a].key),y=rating(entries[b].key);
                return sortForwards?x<y:x>y;
            });
            return;
        }
        if(sortColumn==0)return;   // catalogue order: factory list, then user presets by name
        if(sortColumn==6){
            std::stable_sort(rows.begin(),rows.end(),[&](size_t a,size_t b){
                return sortForwards?entries[a].updated<entries[b].updated:entries[b].updated<entries[a].updated;
            });
            return;
        }
        auto key=[this](size_t i)->std::string{const auto& e=entries[i];
            if(sortColumn==3){const auto& c=presetCategories();const auto at=std::find(c.begin(),c.end(),e.category())-c.begin();return char('a'+at)+lowerCase(e.info.name);}
            if(sortColumn==4)return lowerCase(joinTags(e.info.tags));
            if(sortColumn==5)return std::string(e.factory()?"0":"1")+lowerCase(e.info.name);
            return lowerCase(e.info.name);};
        std::stable_sort(rows.begin(),rows.end(),[&](size_t a,size_t b){return sortForwards?key(a)<key(b):key(b)<key(a);});
    }
    void rebuildChips(){
        // Tags present in the results (ignoring the tag filter), most frequent first; selected tags always shown.
        PresetFilter loose=filter;loose.tags.clear();std::map<std::string,int> frequency;
        for(const auto& e:entries)if(presetMatches(e,loose,favourites))for(const auto& t:e.info.tags)++frequency[t];
        std::vector<std::pair<std::string,int>> ordered(frequency.begin(),frequency.end());
        std::stable_sort(ordered.begin(),ordered.end(),[&](const auto& a,const auto& b){
            const bool sa=filter.tags.count(a.first),sb=filter.tags.count(b.first);if(sa!=sb)return sa;return a.second>b.second;});
        tagChips.clear();
        for(const auto& [tag,n]:ordered){
            auto chip=std::make_unique<TextButton>(String(tag)+"  "+String(n));const bool on=filter.tags.count(tag)>0;
            chip->setColour(TextButton::buttonColourId,on?teal.withAlpha(.8f):Colour(0xff2a3135));chip->setColour(TextButton::textColourOffId,on?ink:paper.withAlpha(.85f));
            chip->setTooltip(on?"Remove this tag from the filter":"Show only presets with this tag");
            chip->onClick=[this,t=tag]{MessageManager::callAsync([safe=SafePointer<PresetBrowser>(this),t]{if(safe)safe->toggleTag(t);});};
            addAndMakeVisible(*chip);tagChips.push_back(std::move(chip));
        }
        for(const auto& t:filter.tags)if(!frequency.count(t)){
            auto chip=std::make_unique<TextButton>(String(t)+"  0");chip->setColour(TextButton::buttonColourId,teal.withAlpha(.8f));chip->setColour(TextButton::textColourOffId,ink);
            chip->onClick=[this,t]{MessageManager::callAsync([safe=SafePointer<PresetBrowser>(this),t]{if(safe)safe->toggleTag(t);});};addAndMakeVisible(*chip);tagChips.push_back(std::move(chip));}
        const int left=sideWidth+12,right=getWidth()-detailWidth-18;layoutChips(left,right);repaint();
    }
    void layoutChips(int left,int right){
        int x=left;Font f=font(12);
        for(auto& chip:tagChips){const int w=int(GlyphArrangement::getStringWidth(f,chip->getButtonText()))+22;
            if(x+w>right){chip->setVisible(false);continue;}chip->setVisible(true);chip->setBounds(x,chipTop,w,26);x+=w+6;}
    }
    void showDetails(){
        if(saving){layoutDetails();return;}
        const auto* e=selectedEntry();
        title.setText(e?String(e->info.name):filter.multis?"No multi selected":"No patch selected",dontSendNotification);
        meta.setText(e?String(e->multi?"Multi":e->factory()?"Factory":"User")+"  /  "+String(e->category())+(e->view=="panel"?"  /  opens in panel view":""):String(),dontSendNotification);
        description.setText(e?String(e->info.description)+(e->layers.empty()?String():"\n\nLayers: "+String(e->layers))+(e->modules.empty()?String():"\n\nModules: "+String(e->modules))+(e->factory()?"":"\n\n"+e->file.getFileName()):(filter.multis?String("Choose a multi from the list. Double-click or press Return to load it with all its layers.")
           :patchTarget.isNotEmpty()?"Choose a patch from the list to load into layer "+patchTarget+". Double-click or press Return to load it."
           :String("Choose a patch from the list. Double-click or press Return to load it.")),dontSendNotification);
        favouriteButton.setButtonText(e?String::repeatedString(starOn,rating(e->key))+String::repeatedString(starOff,3-rating(e->key)):String());
        if(e){nameEdit.setText(e->info.name,false);setCategory(e->info.category);tagsEdit.setText(joinTags(e->info.tags),false);notesEdit.setText(e->info.description,false);}
        note.setText({},dontSendNotification);
        layoutDetails();
    }
    void layoutDetails(){
        const int x=getWidth()-detailWidth,w=detailWidth-14,bottom=getHeight()-footer-8;const auto* e=selectedEntry();
        const bool editable=saving||e!=nullptr;
        title.setBounds(x,8,w,30);
        meta.setVisible(!saving);description.setVisible(!saving);loadButton.setVisible(!saving&&e);favouriteButton.setVisible(!saving&&e);
        int y=40;
        if(!saving){meta.setBounds(x,y,w,18);y+=20;description.setBounds(x,y,w,64);y+=68;
            const int lw=loadButton.getButtonText().length()>4?120:90;
            loadButton.setBounds(x,y,lw,30);favouriteButton.setBounds(x+lw+8,y,118,30);y+=42;}
        for(auto* c:std::initializer_list<juce::Component*>{&nameLabel,&nameEdit,&categoryLabel,&categoryBox,&tagsLabel,&tagsEdit,&notesLabel,&notesEdit})c->setVisible(editable);
        panelToggle.setVisible(saving);cancel.setVisible(saving);apply.setVisible(editable);note.setVisible(!editable);
        apply.setButtonText(saving?"Save to library":"Save details");
        if(!editable)for(auto& chip:suggestionChips)chip->setVisible(false);   // no form, so no tag suggestions
        if(editable){
            nameLabel.setBounds(x,y,w,16);nameEdit.setBounds(x,y+16,w,28);y+=50;
            categoryLabel.setBounds(x,y,w,16);categoryBox.setBounds(x,y+16,w,28);y+=50;
            tagsLabel.setBounds(x,y,w,16);tagsEdit.setBounds(x,y+16,w,28);y+=48;
            {int cx=x;for(auto& chip:suggestionChips){const int cw=std::min(w,chip->getBestWidthForHeight(22)+14);
                 if(cx+cw>x+w){chip->setVisible(false);continue;}chip->setBounds(cx,y,cw,22);chip->setVisible(true);cx+=cw+6;}
             if(!suggestionChips.empty())y+=28;}
            const int notesHeight=std::max(34,bottom-y-16-(saving?30:0)-44-38);
            notesLabel.setBounds(x,y,w,16);notesEdit.setBounds(x,y+16,w,notesHeight);y+=16+notesHeight+6;
            if(saving){panelToggle.setBounds(x,y,w,26);y+=30;}
            apply.setBounds(x,y,saving?140:130,30);if(saving)cancel.setBounds(x+148,y,90,30);
        } else note.setBounds(x,y,w,48);
        saveNew.setVisible(!saving);saveNew.setBounds(x,bottom-30,w,30);
    }
    std::string applyEdits(bool overwrite){
        PresetInfo info{nameEdit.getText().trim().toStdString(),categoryBox.getText().trim().substring(0,32).toStdString(),notesEdit.getText().substring(0,2000).toStdString(),parseTags(tagsEdit.getText().toStdString())};
        if(info.category.empty()||info.category=="New category..."){note.setText("Choose a category, or type a new one.",dontSendNotification);note.setVisible(true);return "A preset needs a category.";}
        if(info.name.empty()){note.setText("A preset needs a name.",dontSendNotification);note.setVisible(true);return "A preset needs a name.";}
        info.name=info.name.substr(0,80);
        try{
            if(saving){
                if(!saveCurrent)return "No save handler";
                const auto result=saveCurrent(info,panelToggle.getToggleState(),overwrite);
                if(result=="exists"){
                    AlertWindow::showOkCancelBox(MessageBoxIconType::QuestionIcon,"Replace preset?","\""+String(info.name)+"\" already exists in the library. Replace it?","Replace","Cancel",nullptr,
                        ModalCallbackFunction::create([safe=SafePointer<PresetBrowser>(this)](int ok){if(safe&&ok)safe->applyEdits(true);}));
                    return result;
                }
                if(!result.empty())throw std::runtime_error(result);
                saving=false;rescan();selectKey(current);return {};
            }
            const auto* e=selectedEntry();if(!e)return "Choose a preset to edit";
            const auto key=e->key;
            if(e->multi)updateMultiInfo(e->file,info);
            else if(e->factory() && !e->file.exists()){
                auto patch=readLibraryPatch(*e);patch.info=info;writePresetFile(e->file,rackJSON(patch));
            }else updatePresetInfo(e->file,info);
            rescan();selectKey(key);if(infoEdited)infoEdited(key,info);return {};
        }catch(const std::exception& error){note.setText(error.what(),dontSendNotification);note.setVisible(true);return error.what();}
    }
    void chooseFolder(){
        chooser=std::make_unique<FileChooser>("Add a folder of .optisynth presets",File::getSpecialLocation(File::userDocumentsDirectory));
        chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories,[safe=SafePointer<PresetBrowser>(this)](const FileChooser& c){
            if(safe&&c.getResult().isDirectory())safe->addFolderPath(c.getResult());});
    }
    // TableListBoxModel
    int getNumRows() override {return int(visibleRows.size());}
    void paintRowBackground(Graphics& g,int row,int width,int height,bool selected) override {
        if(row<0||row>=int(visibleRows.size()))return;
        g.fillAll(selected?teal.withAlpha(.3f):row%2?Colour(0xff1e2326):Colour(0xff1b1f22));
        if(entries[visibleRows[size_t(row)]].key==current){g.setColour(orange);g.fillRect(0,2,3,height-4);}
        juce::ignoreUnused(width);
    }
    void paintCell(Graphics& g,int row,int column,int width,int height,bool) override {
        if(row<0||row>=int(visibleRows.size()))return;const auto& e=entries[visibleRows[size_t(row)]];
        g.setFont(font(13));
        if(column==1){
            const int stars=rating(e.key);
            for(int i=0;i<3;++i){
                g.setColour(i<stars?orange:paper.withAlpha(.5f));
                g.drawText(i<stars?starOn:starOff,i*width/3,0,(i+1)*width/3-i*width/3,height,Justification::centred);
            }
            return;
        }
        g.setColour(column==2?paper:paper.withAlpha(.65f));if(column!=2)g.setFont(font(12));
        const String text=column==6?e.updated.formatted("%Y-%m-%d"):column==2?String(e.info.name):column==3?String(e.category()):column==4?String(joinTags(e.info.tags)):(e.factory()?String("Factory"):e.file.getParentDirectory().getFileName());
        g.drawText(text,6,0,width-10,height,Justification::centredLeft,true);
    }
    void cellClicked(int row,int column,const MouseEvent& event) override {
        if(column!=1||row<0||row>=int(visibleRows.size())||event.getNumberOfClicks()>1)return;
        const auto key=entries[visibleRows[size_t(row)]].key;
        const auto& header=table.getHeader();
        const auto bounds=header.getColumnPosition(header.getIndexOfColumnId(1,true));
        const int chosen=std::clamp(1+(event.x-bounds.getX())*3/std::max(1,bounds.getWidth()),1,3);
        const int value=chosen==rating(key)?0:chosen;
        MessageManager::callAsync([safe=SafePointer<PresetBrowser>(this),key,value]{if(safe)safe->setRating(key,value);});
    }
    void cellDoubleClicked(int row,int column,const MouseEvent&) override {if(column!=1)returnKeyPressed(row);}
    void returnKeyPressed(int row) override {if(row>=0&&row<int(visibleRows.size())&&load){const auto e=entries[visibleRows[size_t(row)]];load(e);}}
    void selectedRowsChanged(int row) override {
        if(row>=0&&row<int(visibleRows.size())){selectedKey=entries[visibleRows[size_t(row)]].key;if(saving)return;showDetails();}
    }
    void sortOrderChanged(int column,bool forwards) override {
        sortColumn=column;sortForwards=forwards;
        prefs.set(sortingFavourites?"favouriteSortColumn":"presetSortColumn",column);prefs.set(sortingFavourites?"favouriteSortAscending":"presetSortAscending",forwards);
        applyFilter();
        if((sortColumn==1 || sortColumn==6) && !visibleRows.empty())table.scrollToEnsureRowIsOnscreen(0);
    }
};
}
