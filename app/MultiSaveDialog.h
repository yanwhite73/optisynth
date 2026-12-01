#pragma once
// Request 241: saving a multi has its own dialog, separate from the patch save form.
#include <JuceHeader.h>
#include "PresetLibrary.h"

namespace optiui {
class MultiSaveDialog final : public juce::Component {
public:
    // Returns "" when saved, "exists" when a multi of that name exists, or an error.
    std::function<std::string(const PresetInfo&,bool overwrite)> save;
    std::function<void()> saveLayerAsPatch,closed;

    MultiSaveDialog(const PresetInfo& info,std::vector<std::string> categories,std::vector<std::string> knownTags,
                    const juce::String& layers,const juce::String& layerLetter)
        :known_(std::move(knownTags)){
        auto label=[this](juce::Label& l,const juce::String& t){l.setText(t,juce::dontSendNotification);l.setFont(juce::Font(juce::FontOptions(10)));
            l.setColour(juce::Label::textColourId,juce::Colour(0xff9aa3a8));addAndMakeVisible(l);};
        label(nameLabel_,"NAME");label(categoryLabel_,"CATEGORY  (choose, or type a new one)");
        label(tagsLabel_,"TAGS  (comma separated; Tab completes)");label(notesLabel_,"DESCRIPTION");label(layersLabel_,"LAYERS");
        title_.setText("Save multi",juce::dontSendNotification);title_.setFont(juce::Font(juce::FontOptions(20)));
        title_.setColour(juce::Label::textColourId,juce::Colour(0xffe8e5d8));addAndMakeVisible(title_);
        layers_.setText(layers,juce::dontSendNotification);layers_.setFont(juce::Font(juce::FontOptions(12)));
        layers_.setColour(juce::Label::textColourId,juce::Colour(0xffe8e5d8));addAndMakeVisible(layers_);
        for(auto* e:{&name_,&tags_,&notes_}){style(*e);addAndMakeVisible(*e);}
        notes_.setMultiLine(true,true);notes_.setReturnKeyStartsNewLine(true);
        category_.setEditableText(true);
        for(size_t i=0;i<categories.size();++i)category_.addItem(categories[i],int(i)+1);
        category_.addSeparator();category_.addItem("New category...",kNew);
        category_.onChange=[this]{if(category_.getSelectedId()==kNew){category_.setText({},juce::dontSendNotification);category_.showEditor();}};
        addAndMakeVisible(category_);
        tags_.onTextChange=[this]{updateSuggestions();};
        tags_.addKeyListener(&tab_);tab_.complete=[this]{return accept(0);};
        button(saveButton_,"Save multi",[this]{attempt(false);});
        button(cancel_,"Cancel",[this]{if(closed)closed();});
        button(asPatch_,"Save layer "+layerLetter+" as a patch instead",[this]{if(saveLayerAsPatch)saveLayerAsPatch();});
        note_.setColour(juce::Label::textColourId,juce::Colour(0xffdd947c));note_.setFont(juce::Font(juce::FontOptions(11)));addAndMakeVisible(note_);
        setFields(info.name.empty()?"Untitled multi":info.name,info.category,joinTags(info.tags),info.description);
        setSize(540,500);
    }
    void setFields(const std::string& name,const std::string& category,const std::string& tags,const std::string& notes){
        name_.setText(name,false);category_.setText(category.empty()?"Drums":juce::String(category),juce::dontSendNotification);
        tags_.setText(tags,false);notes_.setText(notes,false);updateSuggestions();
    }
    std::vector<std::string> suggestions() const {return suggested_;}
    void typeTags(const juce::String& t){tags_.setText(t,false);tags_.moveCaretToEnd();updateSuggestions();}
    bool accept(int index){
        if(index<0||index>=int(suggested_.size()))return false;
        auto text=tags_.getText();const int comma=text.lastIndexOfChar(',');
        text=(comma>=0?text.substring(0,comma+1)+" ":juce::String())+juce::String(suggested_[size_t(index)])+", ";
        tags_.setText(text,false);tags_.moveCaretToEnd();updateSuggestions();return true;
    }
    // Saves; on a name clash asks before replacing. Returns the result for checks.
    std::string attempt(bool overwrite){
        PresetInfo info{name_.getText().trim().substring(0,80).toStdString(),category_.getText().trim().substring(0,32).toStdString(),
                        notes_.getText().substring(0,2000).toStdString(),parseTags(tags_.getText().toStdString())};
        if(info.name.empty()){note_.setText("A multi needs a name.",juce::dontSendNotification);return "A multi needs a name.";}
        if(info.category.empty()||info.category=="New category..."){note_.setText("Choose a category, or type a new one.",juce::dontSendNotification);return "A multi needs a category.";}
        if(!save)return "No save handler";
        const auto result=save(info,overwrite);
        if(result=="exists"){
            juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon,"Replace multi?","\""+juce::String(info.name)+"\" already exists. Replace it?","Replace","Cancel",nullptr,
                juce::ModalCallbackFunction::create([safe=juce::Component::SafePointer<MultiSaveDialog>(this)](int ok){if(safe&&ok)safe->attempt(true);}));
            return result;
        }
        if(!result.empty()){note_.setText(result,juce::dontSendNotification);return result;}
        if(closed)closed();
        return {};
    }
    void paint(juce::Graphics& g) override {g.fillAll(juce::Colour(0xff1f2427));}
    void resized() override {
        const int x=20,w=getWidth()-40;int y=14;
        title_.setBounds(x,y,w,28);y+=38;
        layersLabel_.setBounds(x,y,w,16);layers_.setBounds(x,y+16,w,36);y+=58;
        nameLabel_.setBounds(x,y,w,16);name_.setBounds(x,y+16,w,28);y+=50;
        categoryLabel_.setBounds(x,y,w,16);category_.setBounds(x,y+16,w,28);y+=50;
        tagsLabel_.setBounds(x,y,w,16);tags_.setBounds(x,y+16,w,28);y+=48;
        int cx=x;for(auto& chip:chips_){const int cw=std::min(w,chip->getBestWidthForHeight(22)+14);
            if(cx+cw>x+w){chip->setVisible(false);continue;}chip->setBounds(cx,y,cw,22);chip->setVisible(true);cx+=cw+6;}
        if(!chips_.empty())y+=28;
        notesLabel_.setBounds(x,y,w,16);notes_.setBounds(x,y+16,w,std::max(40,getHeight()-y-16-96));
        const int by=getHeight()-74;
        note_.setBounds(x,by-22,w,20);
        saveButton_.setBounds(x,by,120,30);cancel_.setBounds(x+128,by,90,30);
        asPatch_.setBounds(x,by+38,w,26);
    }
private:
    static constexpr int kNew=1000;
    juce::Label title_,nameLabel_,categoryLabel_,tagsLabel_,notesLabel_,layersLabel_,layers_,note_;
    juce::TextEditor name_,tags_,notes_;juce::ComboBox category_;
    juce::TextButton saveButton_,cancel_,asPatch_;
    std::vector<std::string> known_,suggested_;std::vector<std::unique_ptr<juce::TextButton>> chips_;
    struct Tab final : juce::KeyListener {
        std::function<bool()> complete;
        bool keyPressed(const juce::KeyPress& k,juce::Component*) override {return k==juce::KeyPress::tabKey&&complete&&complete();}
    } tab_;
    void style(juce::TextEditor& e){e.setColour(juce::TextEditor::backgroundColourId,juce::Colour(0xff262b2f));
        e.setColour(juce::TextEditor::textColourId,juce::Colour(0xffe8e5d8));e.setColour(juce::TextEditor::outlineColourId,juce::Colour(0xff3c4449));}
    void button(juce::TextButton& b,const juce::String& t,std::function<void()> f){b.setButtonText(t);b.onClick=std::move(f);addAndMakeVisible(b);}
    void updateSuggestions(){
        const auto text=tags_.getText();const int comma=text.lastIndexOfChar(',');
        const auto word=normaliseTag((comma>=0?text.substring(comma+1):text).trim().toStdString());
        const auto have=parseTags(text.toStdString());
        suggested_.clear();
        if(!word.empty())
            for(int pass=0;pass<2&&suggested_.size()<6;++pass)
                for(const auto& t:known_){
                    if(suggested_.size()>=6)break;
                    const bool match=pass==0?t.rfind(word,0)==0:t.find(word)!=std::string::npos&&t.rfind(word,0)!=0;
                    if(match&&t!=word&&std::find(have.begin(),have.end(),t)==have.end()&&std::find(suggested_.begin(),suggested_.end(),t)==suggested_.end())suggested_.push_back(t);
                }
        chips_.clear();
        for(size_t i=0;i<suggested_.size();++i){
            auto chip=std::make_unique<juce::TextButton>(juce::String(suggested_[i]));
            chip->setColour(juce::TextButton::buttonColourId,juce::Colour(0xff2f3a3f));
            chip->onClick=[this,i]{juce::MessageManager::callAsync([safe=juce::Component::SafePointer<MultiSaveDialog>(this),i]{if(safe)safe->accept(int(i));});};
            addAndMakeVisible(*chip);chips_.push_back(std::move(chip));
        }
        resized();
    }
};
} // namespace optiui
