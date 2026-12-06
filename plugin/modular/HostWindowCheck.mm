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
    void press(NSString* title){
        require([findControl(title) accessibilityPerformPress],"Control rejected a press");
        dispatchFor(.12);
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
    Image knobImage(){
        id slider=findControl(@"cluster.level / double-click to reset",NSAccessibilitySliderRole);
        const NSRect knob=[slider accessibilityFrame];
        NSView* view=(NSView*)surface.getPeer()->getNativeHandle();
        const NSRect frame=view.window.frame;
        const auto shot=createSnapshotOfNativeWindow(view);
        require(shot.isValid() && knob.size.width>0 && knob.size.height>0,"Cannot capture Sine ensemble knob");
        const double scale=shot.getWidth()/frame.size.width;
        const juce::Rectangle<int> area(juce::roundToInt((NSMinX(knob)-NSMinX(frame))*scale),
                                        juce::roundToInt((NSMaxY(frame)-NSMaxY(knob))*scale),
                                        juce::roundToInt(knob.size.width*scale),juce::roundToInt(knob.size.height*scale));
        require(shot.getBounds().contains(area),"Knob outside editor capture");
        return shot.getClippedImage(area);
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

void checkRackTools(juce::AudioPluginInstance& plugin,const juce::File& folder,std::function<juce::var()> state){
    Window window(plugin);
    window.press(@"Modular rack: every module, socket and route");
    window.press(@"Matrix");
    window.press(@"Movements");
    window.findControl(@"Cables");
    window.capture(folder.getChildFile("matrix.png"));
    window.press(@"Close Optisynth patch matrix");
    window.press(@"Open the sequencer window (the first sequencer in this patch)");
    window.findControl(@"New melody");
    window.resize(760,540);
    window.findControl(@"Protect steps");
    window.capture(folder.getChildFile("sequencer-minimum.png"));
    window.press(@"Close Optisynth / Pattern editor");
    window.resize(1320,840);
    window.press(@"Multi");
    window.press(@"Layer B: empty. Select it, then load a preset to play it here.");
    require(int(state()["selected"])==1 && bool(state()["layers"][0]["used"]),"Selecting empty B lost A");
    window.press(@"A");
    window.press(@"Browse presets: collections, categories, tags, favourites and search");
    window.press(@"Multis");
    window.findControl(@"Save multi...");
    std::cout<<"PASS hosted Matrix and Sequencer open, resize and close inside the instrument; Multi selects layers and the browser opens Multis\n";
}

void checkInlineSequencer(juce::AudioPluginInstance& plugin){
    Window window(plugin);
    window.press(@"Open the sequencer window (the first sequencer in this patch)");
    id focus=window.findControl(@"Focus module");
    require([[focus accessibilityValue] isEqual:@YES] || [[focus accessibilityValue] isEqual:@"On"],
            "Memory loom shortcut did not focus its module editor");
    std::cout<<"PASS Memory loom Sequencer shortcut opens its module controls\n";
}

void assignMovementInWindow(juce::AudioPluginInstance& plugin){
    Window window(plugin);
    id wave=window.findControl(@"Add movement to Level");
    require([wave accessibilityPerformPress],"Cannot assign movement to the Sine ensemble level");
    dispatchFor(.2);
}
void checkMovementWindow(juce::AudioPluginInstance& plugin,const juce::var& saved,const juce::File& folder,std::function<void(int)> render){
    Window window(plugin);
    window.findControl(@"Edit Level movement");
    const auto routes=saved["modulations"];
    require(routes.size()==1 && routes[0]["to"]["node"].toString()=="cluster" &&
            routes[0]["to"]["port"].toString()=="level","Assigned LFO missing from VST3 state");
    const auto source=routes[0]["from"]["node"].toString();
    float hz=0;
    for(const auto& node:*saved["nodes"].getArray())
        if(node["id"].toString()==source && node["type"].toString()=="mod.lfo")
            hz=float(node["parameters"]["rate"]);
    require(hz>0,"Assigned LFO has no rate");
    // Give both UI timers several turns while audio callbacks are arriving.
    auto playAndDispatch=[&](int frames){
        for(int i=0;i<8;++i){
            render(std::max(1,frames/8));
            dispatchFor(.04);
        }
    };
    playAndDispatch(6000);
    auto first=window.knobImage();
    auto changedPixels=[](const juce::Image& a,const juce::Image& b){
        require(a.getBounds()==b.getBounds(),"Knob changed size during comparison");
        int count=0;
        for(int y=0;y<a.getHeight();++y)for(int x=0;x<a.getWidth();++x)
            if(a.getPixelAt(x,y)!=b.getPixelAt(x,y))++count;
        return count;
    };
    // The panel stays open at a fixed base value. Only its white movement marker should travel.
    playAndDispatch(std::max(8,int(48000.0/(4*hz))));
    const auto second=window.knobImage();
    for(const auto& entry:{std::make_pair("level-start.png",first),std::make_pair("level-quarter-cycle.png",second)}){
        juce::FileOutputStream out(folder.getChildFile(entry.first));
        out.setPosition(0);out.truncate();
        require(juce::PNGImageFormat().writeImageToStream(entry.second,out),"Cannot save knob comparison");
    }
    const int changed=changedPixels(first,second);
    require(changed>=8,"Sine ensemble knob marker stayed fixed through a quarter LFO cycle");
    dispatchFor(.8);
    const auto idle=window.knobImage();
    require(changedPixels(idle,second)>=8,"Suspended host left a stale live marker");
    dispatchFor(.2);
    require(changedPixels(idle,window.knobImage())==0,"Knob moved while host audio was suspended");
    std::cout<<"PASS Sine ensemble Level marker moved ("<<changed<<" changed pixels) with transport stopped; suspended audio cleared it\n";
}
