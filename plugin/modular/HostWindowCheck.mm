#include <JuceHeader.h>
#import <Cocoa/Cocoa.h>
#include <iostream>

namespace {
using namespace juce;
void require(bool yes,const char* why){if(!yes)throw std::runtime_error(why);}
void dispatchFor(double seconds){
    NSDate* until=[NSDate dateWithTimeIntervalSinceNow:seconds];
    while([until timeIntervalSinceNow]>0){
        if(NSEvent* event=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until
                            inMode:NSDefaultRunLoopMode dequeue:YES])[NSApp sendEvent:event];
    }
}
class Window {
public:
    explicit Window(AudioPluginInstance& plugin) : editor(plugin.createEditorIfNeeded()) {
        require(editor!=nullptr,"VST3 did not create a native editor");
        surface.addAndMakeVisible(*editor);
        surface.setBounds(30,50,1320,840);
        surface.addToDesktop(ComponentPeer::windowIsTemporary);
        surface.setVisible(true);
        dispatchFor(.15);
        resize(1320,840);
    }
    ~Window(){surface.removeChildComponent(editor.get());editor.reset();surface.removeFromDesktop();}
    void resize(int w,int h){
        surface.setSize(w,h);
        editor->setSize(w,h);
        dispatchFor(.12);
        require(editor->getWidth()==w && editor->getHeight()==h,"Host resize failed");
    }
    id findControl(NSString* name,NSString* role=nil){
        NSView* root=(NSView*)surface.getPeer()->getNativeHandle();
        NSMutableArray* pending=[NSMutableArray arrayWithObject:root];
        NSHashTable* seen=[NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
        while(pending.count){
            id item=pending.lastObject;
            [pending removeLastObject];
            if([seen containsObject:item])continue;
            [seen addObject:item];
            if([item respondsToSelector:@selector(accessibilityRole)]){
                NSString* label=[item accessibilityLabel];
                NSString* help=[item accessibilityHelp];
                NSString* title=[item accessibilityTitle];
                NSString* kind=[item accessibilityRole];
                if((!role || [kind isEqual:role]) &&
                   ([label isEqual:name] || [help isEqual:name] || [title isEqual:name]))return item;
                if(NSArray* children=[item accessibilityChildren])[pending addObjectsFromArray:children];
            }
            if([item isKindOfClass:[NSView class]])[pending addObjectsFromArray:[item subviews]];
        }
        std::cerr<<"Control missing: "<<name.UTF8String<<" among "<<seen.count<<" native elements\n";
        for(id item in seen){
            if([item respondsToSelector:@selector(accessibilityRole)])
                std::cerr<<[[NSString stringWithFormat:@"%@ %@ %@ %@",[item accessibilityRole],
                    [item accessibilityLabel],[item accessibilityTitle],[item accessibilityHelp]] UTF8String]<<"\n";
        }
        throw std::runtime_error("Accessible rack control missing");
    }
    void setGain(double gain){
        id slider=findControl(@"Selected patch volume",NSAccessibilitySliderRole);
        require([[slider accessibilityRole] isEqualToString:NSAccessibilitySliderRole],"Gain control is missing");
        [slider setAccessibilityValue:[@(gain) stringValue]];
        dispatchFor(.05);
    }
    void bypassFilter(){
        id button=findControl(@"Bypass filter");
        require([button accessibilityPerformPress],"Filter bypass button did not accept a press");
        dispatchFor(.08);
    }
    void capture(const File& output){
        auto image=createSnapshotOfNativeWindow(surface.getPeer()->getNativeHandle());
        require(image.isValid(),"Native editor capture failed");
        FileOutputStream stream(output);
        stream.setPosition(0);stream.truncate();
        require(PNGImageFormat().writeImageToStream(image,stream),"Cannot write editor PNG");
    }
private:
    juce::Component surface;
    std::unique_ptr<AudioProcessorEditor> editor;
};
}

void checkHostWindow(juce::AudioPluginInstance& plugin,const juce::File& folder,
                     std::function<juce::var()> state,std::function<void()> restore,int expectedFavourites){
    using namespace juce;
    require(folder.createDirectory().wasOk(),"Cannot create editor review directory");
    const auto original=state();
    double initialGain=double(original["gain"]),editedGain=0;
    {
        auto start=Time::getMillisecondCounterHiRes();
        Window window(plugin);
        std::cout<<"Editor open including event settling: "<<Time::getMillisecondCounterHiRes()-start<<" ms\n";
        window.capture(folder.getChildFile("rack-normal.png"));
        if(expectedFavourites>=0){
            id browse=window.findControl(@"Browse presets: collections, categories, tags, favourites and search");
            require([browse accessibilityPerformPress],"Browser did not open");
            dispatchFor(.35);
            NSString* name=[NSString stringWithFormat:@"★  Favourites (%d)",expectedFavourites];
            require(window.findControl(name)!=nil,"Favourite patch count mismatch");
            std::cout<<"PASS installed browser lists "<<expectedFavourites<<" favourite patches\n";
            require([browse accessibilityPerformPress],"Browser did not close");
            dispatchFor(.1);
        }
        id source=window.findControl(@"Use patch tempo");
        require([source accessibilityPerformPress],"Tempo source button did not accept a press");
        dispatchFor(.08);
        require(bool(state()["usePatchTempo"]),"Tempo choice missing from saved rack");
        id bpm=window.findControl(@"Tempo: drag sideways to change, click to type",NSAccessibilitySliderRole);
        [bpm setAccessibilityValue:@"87.5"];
        dispatchFor(.05);
        require(std::abs(double(state()["tempo"])-87.5)<.01,"Patch BPM edit did not reach the saved rack");
        window.bypassFilter();
        bool bypassed=false;
        const auto editedState=state();
        for(const auto& node:*editedState["nodes"].getArray())if(node["id"].toString()=="filter")bypassed=bool(node["bypassed"]);
        require(bypassed,"Native module edit did not reach host state");
        window.setGain(.78);
        editedGain=double(state()["gain"]);
        require(std::abs(editedGain-initialGain)>.02,"Native gain edit did not reach the processor");
        window.resize(760,540);
        window.capture(folder.getChildFile("rack-minimum.png"));
    }
    require(double(state()["gain"])==editedGain,"Closing editor lost rack edit");
    {
        Window window(plugin);
        require(double(state()["gain"])==editedGain,"Reopening editor reset rack");
        require(window.findControl(@"Enable filter")!=nil,"Filter bypass did not survive reopening the editor");
        id source=window.findControl(@"Use patch tempo");
        require([[source accessibilityValue] isEqual:@"On"] || [[source accessibilityValue] isEqual:@YES],"Tempo source was lost on editor reopen");
        restore();
        dispatchFor(.25);
        require([[source accessibilityValue] isEqual:@"Off"] || [[source accessibilityValue] isEqual:@NO],"Legacy patch failed to restore host tempo mode");
        window.capture(folder.getChildFile("rack-recalled.png"));
        window.setGain(.33);
        const auto recalled=state();
        require(recalled["nodes"][0]["type"].toString()=="seq.pattern" &&
                std::abs(double(recalled["gain"])-.33)<.002,"Open editor failed to rebind to restored sequencer");
    }
    std::cout<<"PASS native editor attachment, patch tempo selection and BPM recall, resize, filter bypass, gain edit "<<initialGain<<" -> "<<editedGain
             <<", close/reopen and live rack state restore\n";
}
