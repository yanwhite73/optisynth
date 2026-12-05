#include "Panel.h"
#include "RackEditor.h"
#include "MovementAudit.h"
#include "RollAudit.h"
namespace {
// Device qualification runs in a separate process with private settings. Use the
// real output device and callback, meter the result, then silence the test buffer.
class GenerationOutputCheck final : public RackSynth {
public:
    using RackSynth::RackSynth;
    ~GenerationOutputCheck() override {shutdownAudio();}

    void getNextAudioBlock(const AudioSourceChannelInfo& block) override {
        RackSynth::getNextAudioBlock(block);
        if(metering.load(std::memory_order_relaxed)){
            const float peak=block.buffer->getMagnitude(block.startSample,block.numSamples);
            highest.store(std::max(highest.load(),peak));
            callbacks.fetch_add(1);
        }
        block.clearActiveBufferRegion();
    }
    std::atomic<bool> metering{false};
    std::atomic<float> highest{0};
    std::atomic<int> callbacks{0};

    static TextButton* button(Component& root,const String& caption){
        if(auto* b=dynamic_cast<TextButton*>(&root);b && b->getButtonText()==caption)return b;
        for(auto* child:root.getChildren())if(auto* found=button(*child,caption))return found;
        return nullptr;
    }
};

class App final : public JUCEApplication {
public:
    const String getApplicationName() override {return "Optisynth";}
    const String getApplicationVersion() override {return "0.0.100";}
    void awaitGeneratedOutput(GenerationOutputCheck* check,double deadline){
        if(!check->generatedPatchReady()){
            if(Time::getMillisecondCounterHiRes()>=deadline){
                std::fprintf(stderr,"Generated patch was not ready within 30 seconds\n");
                setApplicationReturnValue(1);quit();return;
            }
            Timer::callAfterDelay(50,[this,check,deadline]{awaitGeneratedOutput(check,deadline);});
            return;
        }
        // Exclude device startup, the previous rack and its 5 ms crossfade.
        Timer::callAfterDelay(200,[check]{check->metering.store(true);});
        Timer::callAfterDelay(3100,[this,check]{
            auto* device=check->deviceManager.getCurrentAudioDevice();
            std::printf("Generate from audio off: device %s, %d callbacks, peak %.5f (muted after measurement)\n",
                device?device->getName().toRawUTF8():"unavailable",check->callbacks.load(),check->highest.load());
            if(!device || !check->callbacks.load() || check->highest.load()<.005f)setApplicationReturnValue(1);
            quit();
        });
    }
    void initialise(const String& args) override {
        // Native checks keep their settings and preset library inside the snapshot folder,
        // starting empty each run; the user's own files are never touched.
        if(args.startsWith("--roll-audit ")){   // request 185: offline roll outcomes, no window or audio device
            juce::StringArray words;words.addTokens(args.fromFirstOccurrenceOf("--roll-audit ",false,false),true);
            words.removeEmptyStrings();for(auto& w:words)w=w.unquoted();
            try{
                if(words.isEmpty())throw std::runtime_error("Usage: --roll-audit \"<folder>\" [amount=83] [controls=12-16] [modules=3-8] [model=46] [rolls=8] [patches=<folder>] [diceAmount=10-35]");
                juce::StringArray options;for(int i=1;i<words.size();++i)options.add(words[i]);
                std::printf("%s",optisynth::rollAudit(File(words[0]),options).toRawUTF8());
            }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());setApplicationReturnValue(1);}
            MessageManager::callAsync([]{JUCEApplicationBase::quit();});return;
        }
        if(args.startsWith("--movement-audit ")){   // request 146: offline renders only, no window or audio device
            juce::StringArray words;words.addTokens(args.fromFirstOccurrenceOf("--movement-audit ",false,false),true);
            words.removeEmptyStrings();for(auto& w:words)w=w.unquoted();
            try{
                if(words.size()<2)throw std::runtime_error("Usage: --movement-audit \"<preset>\" \"<folder>\" [node.parameter=value ...]");
                juce::StringArray overrides;for(int i=2;i<words.size();++i)overrides.add(words[i]);
                optisynth::movementAudit(words[0],File(words[1]),overrides);
            }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());setApplicationReturnValue(1);}
            MessageManager::callAsync([]{JUCEApplicationBase::quit();});return;
        }
        if(args.startsWith("--check-generation-output ")){
            const File folder(args.fromFirstOccurrenceOf("--check-generation-output ",false,false).unquoted());
            window=std::make_unique<Window>("Optisynth output check",folder.getChildFile("check.settings"),folder.getChildFile("library"),true);
            auto* check=static_cast<GenerationOutputCheck*>(window->synth);
            MessageManager::callAsync([this,check]{
                if(auto* roll=check->button(*check,"Randomise"))roll->onClick();
                if(auto* generate=check->button(*check,"Generate new patch"))generate->onClick();
                else {std::fprintf(stderr,"Generate button unavailable\n");setApplicationReturnValue(1);quit();return;}
                awaitGeneratedOutput(check,Time::getMillisecondCounterHiRes()+30000.);
            });
            return;
        }
        const bool timing=args.startsWith("--roll-presentation ");
        const bool snapshot=timing||args.startsWith("--snapshot ");
        const File snapshotFolder=snapshot?File(args.fromFirstOccurrenceOf(" ",false,false).unquoted()):File();
        const File privateState=timing?snapshotFolder.getChildFile("roll-presentation-state"):snapshotFolder;
        if(snapshot&&!timing){privateState.getChildFile("settings").deleteRecursively();privateState.getChildFile("library").deleteRecursively();}
        const File settings=snapshot?privateState.getChildFile("settings/Optisynth.settings")
            :File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Application Support/Optisynth/Optisynth.settings");
        // Presets root, scanned recursively; user presets are saved into Presets/User (request 73).
        const File library=snapshot?privateState.getChildFile("library"):File::getSpecialLocation(File::userMusicDirectory).getChildFile("Optisynth/Presets");
        window=std::make_unique<Window>(getApplicationName()+" "+getApplicationVersion(),settings,library);
        if(timing){
            MessageManager::callAsync([this,snapshotFolder]{
                try{window->synth->rollPresentationCheck(snapshotFolder);}
                catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());setApplicationReturnValue(1);}
                quit();
            });
        }
        if(args=="--spectral-demo")window->synth->showSpectralDemo();
        if(args=="--sample-demo")window->synth->showSampleDemo();
        if(args.isEmpty()||args=="--sequencer-demo")window->synth->showReferenceDemo();
        if(args.startsWith("--snapshot ")) {
            const File path(args.fromFirstOccurrenceOf("--snapshot ",false,false).unquoted());
            MessageManager::callAsync([this,path]{try{window->synth->snapshots(path);}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());setApplicationReturnValue(1);}quit();});
        }
    }
    void shutdown() override {window.reset();}
    void systemRequestedQuit() override {quit();}
private:
    struct Window : DocumentWindow {
        RackSynth* synth;
        Window(String name,const File& settings,const File& library,bool checkOutput=false):DocumentWindow(name,Colour(0xff1c282d),DocumentWindow::allButtons) {
            setUsingNativeTitleBar(true);synth=checkOutput?new GenerationOutputCheck(settings,library):new RackSynth(settings,library);setContentOwned(synth,true);setResizable(true,false);setResizeLimits(1120,800,2560,1600);centreWithSize(getWidth(),getHeight());setVisible(true);synth->grabKeyboardFocus();
        }
        void closeButtonPressed() override {JUCEApplication::getInstance()->systemRequestedQuit();}
    };
    std::unique_ptr<Window> window;
};
}
START_JUCE_APPLICATION(App)
