#pragma once
#include "Theme.h"
#include "../src/modular/design_origin.h"

// Request 188: Add module opens a list of every module, filterable by text and family and sorted
// by family or by name. Enter or a double-click adds the highlighted module; clicking away closes it.
class ModuleBrowser final : public juce::Component, private juce::ListBoxModel, private juce::KeyListener {
public:
    explicit ModuleBrowser(std::function<void(const std::string&)> chosen):add(std::move(chosen)){
        for(const auto& p:optisynth::panels())all.push_back({p.type,p.name,p.description,optiui::moduleFamily(p.type)});
        search.setTextToShowWhenEmpty("Search modules: name, family or what it does",optiui::theme::dim);
        search.setColour(juce::TextEditor::backgroundColourId,optiui::theme::raised);search.setColour(juce::TextEditor::textColourId,optiui::theme::text);
        search.setColour(juce::TextEditor::outlineColourId,optiui::theme::line);
        search.onTextChange=[this]{refilter();};
        search.onReturnKey=[this]{addSelected();};
        search.onEscapeKey=[this]{if(auto* box=findParentComponentOfClass<juce::CallOutBox>())box->dismiss();};
        search.addKeyListener(this);
        addAndMakeVisible(search);
        chips.push_back(std::make_unique<juce::TextButton>("All"));
        for(int f=0;f<optiui::kFamilyCount;++f)chips.push_back(std::make_unique<juce::TextButton>(optiui::familyName(f)));
        for(size_t i=0;i<chips.size();++i){
            auto& c=*chips[i];c.setClickingTogglesState(true);c.setRadioGroupId(881);
            const auto colour=i==0?optiui::theme::accent:optiui::familyColour(int(i)-1);
            c.setColour(juce::TextButton::buttonColourId,optiui::theme::raised);c.setColour(juce::TextButton::buttonOnColourId,colour);
            c.setColour(juce::TextButton::textColourOffId,colour);c.setColour(juce::TextButton::textColourOnId,juce::Colour(0xff111416));
            c.onClick=[this,i]{family=int(i)-1;refilter();};
            addAndMakeVisible(c);
        }
        chips.front()->setToggleState(true,juce::dontSendNotification);
        sort.addItem("Sort by family",1);sort.addItem("Sort A to Z",2);sort.setSelectedId(1,juce::dontSendNotification);
        sort.onChange=[this]{refilter();};addAndMakeVisible(sort);
        list.setModel(this);list.setRowHeight(40);list.setColour(juce::ListBox::backgroundColourId,optiui::theme::surface);
        addAndMakeVisible(list);
        addButton.setColour(juce::TextButton::buttonColourId,optiui::theme::primary);addButton.setColour(juce::TextButton::textColourOffId,juce::Colour(0xff111416));
        addButton.onClick=[this]{addSelected();};addAndMakeVisible(addButton);
        count.setColour(juce::Label::textColourId,optiui::theme::dim);addAndMakeVisible(count);
        refilter();
        setSize(560,520);
    }
    ~ModuleBrowser() override {search.removeKeyListener(this);list.setModel(nullptr);}
    void paint(juce::Graphics& g) override {g.fillAll(optiui::theme::surface);}
    void resized() override {
        auto r=getLocalBounds().reduced(10);
        search.setBounds(r.removeFromTop(30));r.removeFromTop(8);
        for(size_t start=0;start<chips.size();start+=5){
            auto row=r.removeFromTop(26);const int w=(row.getWidth()-16)/5;
            for(size_t i=start;i<std::min(start+5,chips.size());++i){chips[i]->setBounds(row.removeFromLeft(w));row.removeFromLeft(4);}
            r.removeFromTop(3);
        }
        r.removeFromTop(8);
        auto bottom=r.removeFromBottom(32);addButton.setBounds(bottom.removeFromRight(120));sort.setBounds(bottom.removeFromLeft(150));count.setBounds(bottom.reduced(8,0));
        r.removeFromBottom(8);list.setBounds(r);
    }
    void focus(){search.grabKeyboardFocus();}
    // For checks: the types shown, in order.
    std::vector<std::string> shown() const {std::vector<std::string> out;for(const auto* e:rows)out.push_back(e->type);return out;}
    void setSearch(const juce::String& text){search.setText(text,false);refilter();}
    void setFamily(int f){chips[size_t(f+1)]->setToggleState(true,juce::sendNotificationSync);family=f;refilter();}
    void setSortByName(bool byName){sort.setSelectedId(byName?2:1,juce::sendNotificationSync);}
    void addSelected(){const int i=list.getSelectedRow();if(i>=0&&i<int(rows.size())&&add)add(rows[size_t(i)]->type);}
private:
    struct Entry { std::string type,name,description; int family; };
    std::function<void(const std::string&)> add;
    std::vector<Entry> all;std::vector<const Entry*> rows;int family=-1;
    juce::TextEditor search;std::vector<std::unique_ptr<juce::TextButton>> chips;juce::ComboBox sort;juce::ListBox list;
    juce::TextButton addButton{"Add module"};juce::Label count;

    void refilter(){
        juce::StringArray words;words.addTokens(search.getText().toLowerCase(),true);words.removeEmptyStrings();
        rows.clear();
        for(const auto& e:all){
            if(family>=0&&e.family!=family)continue;
            // Request 306: the origin ("after Braids") is searchable as well as shown.
            const char* origin=optisynth::designOrigin(e.type);
            const auto hay=(juce::String(e.name)+" "+e.type+" "+e.description+" "+optiui::familyName(e.family)+(origin?juce::String(" after ")+origin:juce::String())).toLowerCase();
            if(std::all_of(words.begin(),words.end(),[&](const juce::String& w){return hay.contains(w);}))rows.push_back(&e);
        }
        const bool byName=sort.getSelectedId()==2;
        std::stable_sort(rows.begin(),rows.end(),[byName](const Entry* a,const Entry* b){
            if(!byName&&a->family!=b->family)return a->family<b->family;
            return juce::String(a->name).compareNatural(juce::String(b->name))<0;});
        list.updateContent();list.repaint();
        addButton.setEnabled(!rows.empty());
        if(!rows.empty())list.selectRow(0);else list.deselectAllRows();
        count.setText(juce::String(int(rows.size()))+" of "+juce::String(int(all.size()))+" modules",juce::dontSendNotification);
    }
    bool keyPressed(const juce::KeyPress& key,juce::Component*) override {
        if(key!=juce::KeyPress::downKey && key!=juce::KeyPress::upKey)return false;
        if(!rows.empty())list.selectRow(std::clamp(list.getSelectedRow()+(key==juce::KeyPress::downKey?1:-1),0,int(rows.size())-1));
        return true;
    }
    int getNumRows() override {return int(rows.size());}
    void paintListBoxItem(int row,juce::Graphics& g,int width,int height,bool selected) override {
        if(row<0||row>=int(rows.size()))return;
        const auto& e=*rows[size_t(row)];const auto colour=optiui::familyColour(e.family);
        g.setColour(selected?optiui::theme::raised.brighter(.15f):row%2?optiui::theme::surface:optiui::theme::surface.brighter(.03f));g.fillRect(0,0,width,height);
        g.setColour(colour);g.fillRoundedRectangle(6.f,6.f,5.f,float(height-12),2.f);
        g.setColour(optiui::theme::text);g.setFont(juce::Font(juce::FontOptions(14.f)).boldened());g.drawText(e.name,20,3,width-150,18,juce::Justification::centredLeft,true);
        if(const char* origin=optisynth::designOrigin(e.type)){
            const int nameWidth=int(std::ceil(juce::GlyphArrangement::getStringWidth(juce::Font(juce::FontOptions(14.f)).boldened(),e.name)));
            g.setColour(optiui::theme::dim);g.setFont(juce::Font(juce::FontOptions(12.f)));
            g.drawText(juce::String("after ")+origin,20+nameWidth+8,3,std::max(0,width-150-nameWidth-8),18,juce::Justification::centredLeft,true);
        }
        g.setColour(colour);g.setFont(juce::Font(juce::FontOptions(11.f)));g.drawText(juce::String(optiui::familyName(e.family)).toUpperCase(),width-124,3,116,18,juce::Justification::centredRight,true);
        g.setColour(optiui::theme::dim);g.setFont(juce::Font(juce::FontOptions(11.5f)));g.drawText(e.description,20,21,width-28,16,juce::Justification::centredLeft,true);
    }
    void listBoxItemDoubleClicked(int row,const juce::MouseEvent&) override {list.selectRow(row);addSelected();}
    void returnKeyPressed(int) override {addSelected();}
};
