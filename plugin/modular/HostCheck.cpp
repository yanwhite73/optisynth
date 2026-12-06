// Standalone JUCE host. Opens only the VST3 passed on the command line.
#include <JuceHeader.h>
#include <iostream>
#include "../../app/PresetRatings.h"
using namespace juce;
void checkHostWindow(AudioPluginInstance&,const File&,std::function<var()>,std::function<void()>,int);
void checkInlineSequencer(AudioPluginInstance&);
void checkRackTools(AudioPluginInstance&,const File&,std::function<var()>);
void assignMovementInWindow(AudioPluginInstance&);
void checkMovementWindow(AudioPluginInstance&,const var&,const File&,std::function<void(int)>);
namespace {
void check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void checkRatings(){
    TemporaryFile temp;
    const auto dir=temp.getFile();
    check(dir.createDirectory().wasOk(),"Cannot create isolated ratings library");
    optisynth::Preferences app(dir.getChildFile("Optisynth.settings")),vst(dir.getChildFile("VST3.settings"));
    app.setList("favourites",{"factory:2"});
    app.setList("libraryFolders",{"/example/extra"});
    vst.set("presetRatings",R"([["factory:9",3]])");
    optisynth::PresetRatings standalone(app),host(vst),second(vst);
    auto initial=host.read();
    check(initial["factory:2"]==1 && initial["factory:9"]==3,"Existing standalone or plug-in ratings missing");
    check(host.libraryFolders().contains("/example/extra"),"Standalone library folder missing");
    host.set("factory:2",0);
    host.cycle("factory:3");second.cycle("factory:3");
    check(!standalone.read().count("factory:2") && standalone.read().at("factory:3")==2,"Concurrent editors lost edits");
    standalone.set("factory:9",2);
    check(host.read().at("factory:9")==2 && !second.read().count("factory:2"),"Removed or updated stars reverted");
    optisynth::PresetRatings reopened(vst);
    check(reopened.read()==standalone.read(),"Reopened editor lost ratings");
    host.set("factory:9",1);
    app.set("presetRatings",R"([["factory:9",3],["factory:3",2]])");
    check(reopened.read().at("factory:9")==3,"Later legacy standalone edit hidden by a stale plug-in rating");
    dir.deleteRecursively();
    std::cout<<"PASS standalone and hosted favourite ratings, migration, removal and editor reopen\n";
}
class Transport final : public AudioPlayHead {
public:
    Optional<PositionInfo> getPosition() const override { return position; }
    PositionInfo position;
};
MemoryBlock patchState(const String& text) {
    XmlElement xml("VST3PluginState");
    MemoryBlock bytes(text.toRawUTF8(), text.getNumBytesAsUTF8());
    xml.createNewChildElement("IComponent")->addTextElement(bytes.toBase64Encoding());
    MemoryBlock out;
    AudioProcessor::copyXmlToBinary(xml, out);
    return out;
}
String rackState(AudioPluginInstance& p) {
    MemoryBlock bytes, inner;
    p.getStateInformation(bytes);
    auto xml=AudioProcessor::getXmlFromBinary(bytes.getData(), int(bytes.getSize()));
    check(xml && xml->getChildByName("IComponent"), "Missing component state");
    check(inner.fromBase64Encoding(xml->getChildByName("IComponent")->getAllSubText()), "Malformed component state");
    // JUCE appends its private binary block after the rack JSON and a NUL.
    auto state=String::fromUTF8(static_cast<const char*>(inner.getData()));
    const auto format=JSON::parse(state)["format"].toString();
    check(format=="optisynth.rack" || format=="optisynth-set","Missing instrument state");
    return state;
}
struct Session {
    Transport clock;
    std::unique_ptr<AudioPluginInstance> rack;
    double rate, bpm=120;
    int64 sample=0;
    Session(VST3PluginFormat& format, PluginDescription& type, double hz) : rate(hz) {
        String error;
        rack=format.createInstanceFromDescription(type,rate,257,error);
        if (!rack) throw std::runtime_error(error.toStdString());
        rack->setPlayConfigDetails(0,2,rate,257);
        rack->setPlayHead(&clock);
        rack->prepareToPlay(rate,257);
    }
    ~Session() { rack->releaseResources(); }
    void state(const MemoryBlock& data) { rack->setStateInformation(data.getData(),int(data.getSize())); }
    std::vector<float> play(int frames,bool playing,bool key=false) {
        std::vector<float> result;
        result.reserve(frames*2);
        AudioBuffer<float> buffer(2,257);
        MidiBuffer midi;
        for(int i=0;i<frames;) {
            const int n=std::min(257,frames-i);
            buffer.setSize(2,n,false,false,true);
            buffer.clear();
            midi.clear();
            if(key && i==0)midi.addEvent(MidiMessage::noteOn(1,60,.8f),73);
            if(key && i==257*15)midi.addEvent(MidiMessage::noteOff(1,60),91);
            clock.position.setIsPlaying(playing);
            clock.position.setBpm(bpm);
            clock.position.setTimeInSamples(sample);
            clock.position.setPpqPosition(sample*bpm/(60.0*rate));
            rack->processBlock(buffer,midi);
            for(int j=0;j<n;++j)for(int ch=0;ch<2;++ch){
                const float x=buffer.getSample(ch,j);
                check(std::isfinite(x) && std::abs(x)<=1,"Unbounded audio");
                result.push_back(x);
            }
            if(playing)sample+=n;
            i+=n;
        }
        return result;
    }
};
double rms(const std::vector<float>& x) {
    double sum=0;
    for(float y:x)sum+=y*y;
    return std::sqrt(sum/x.size());
}
void checkMovementRecall(VST3PluginFormat& format,PluginDescription& type,const var& routeState){
    Session moving(format,type,48000),fixed(format,type,48000);
    auto recall=routeState.clone();
    // Measure one repeatable cycle from the saved assignment at a 1 Hz test rate.
    const auto source=recall["modulations"][0]["from"]["node"].toString();
    for(auto& node:*recall["nodes"].getArray())if(node["id"].toString()==source)
        node["parameters"].getDynamicObject()->setProperty("rate",1.0);
    moving.state(patchState(JSON::toString(recall)));
    recall["modulations"][0].getDynamicObject()->setProperty("bypassed",true);
    fixed.state(patchState(JSON::toString(recall)));
    auto levelRatio=[](Session& session){
        session.play(48000+9600,false);
        const double crest=rms(session.play(4800,false));
        session.play(19200,false);
        const double trough=rms(session.play(4800,false));
        check(trough>.001,"Sine ensemble comparison is silent");
        return crest/trough;
    };
    const double active=levelRatio(moving),bypassed=levelRatio(fixed);
    std::cout<<"Recalled Sine ensemble level, crest/trough RMS ratio: "<<active<<" active, "<<bypassed<<" bypassed\n";
    check(active>bypassed*1.1 && std::abs(bypassed-1)<.1,"Sine ensemble level does not follow the assigned LFO");
}
void checkHostedMovement(VST3PluginFormat& format,PluginDescription& type,const File& folder){
    check(folder.createDirectory().wasOk(),"Cannot create movement capture folder");
    Session editor(format,type,48000);
    auto fixture=JSON::parse(rackState(*editor.rack));
    auto& doc=*fixture.getDynamicObject();
    doc.setProperty("nodes",JSON::parse(R"([{"id":"cluster","type":"osc.murmur","parameters":{"keys":0,"level":0.5,"oscillators":1}}])"));
    doc.setProperty("connections",Array<var>{});
    doc.setProperty("modulations",Array<var>{});
    doc.setProperty("outputs",JSON::parse(R"([{"node":"cluster","port":"out"}])"));
    doc.setProperty("view","panel");
    doc.setProperty("panel",JSON::parse(R"({"style":"graphite","sections":[{"title":"Ensemble","controls":[{"node":"cluster","parameter":"level","label":"Level"}]}]})"));
    editor.state(patchState(JSON::toString(fixture)));
    assignMovementInWindow(*editor.rack);
    const auto saved=JSON::parse(rackState(*editor.rack));
    check(saved["modulations"].size()==1,"Sine ensemble wave button did not create a route");
    checkMovementRecall(format,type,saved);
    checkMovementWindow(*editor.rack,saved,folder,[&](int frames){editor.play(frames,false);});
}
void checkHostedMulti(VST3PluginFormat& format,PluginDescription& type,const String& patch,const File& folder){
    Session editor(format,type,48000);
    editor.state(patchState(patch));
    checkRackTools(*editor.rack,folder,[&]{return JSON::parse(rackState(*editor.rack));});
    auto multi=JSON::parse(rackState(*editor.rack));
    auto* rows=multi["layers"].getArray();
    check(rows && rows->size()==4 && bool(multi["multiMode"]),"Multi mode missing from track state");
    rows->set(1,(*rows)[0].clone());
    (*rows)[1]["mix"].getDynamicObject()->setProperty("pan",1.0);
    (*rows)[0]["mix"].getDynamicObject()->setProperty("pan",-1.0);
    Session both(format,type,48000);
    both.state(patchState(JSON::toString(multi)));
    const auto rendered=both.play(96000,true);
    auto recalled=JSON::parse(rackState(*both.rack));
    check(bool(recalled["layers"][1]["used"]) && double(recalled["layers"][1]["mix"]["pan"])==1,
          "Second layer and pan were lost on recall");
    Session repeated(format,type,48000);
    repeated.state(patchState(JSON::toString(recalled)));
    check(rendered==repeated.play(96000,true),"Fresh multi recall changed stereo audio");
    (*rows)[1]["mix"].getDynamicObject()->setProperty("mute",true);
    Session muted(format,type,48000);
    muted.state(patchState(JSON::toString(multi)));
    const auto leftOnly=muted.play(96000,true);
    auto power=[](const std::vector<float>& sound,int channel){
        double sum=0;for(size_t i=24000+channel;i<sound.size();i+=2)sum+=sound[i]*sound[i];return sum;
    };
    check(power(rendered,0)>1 && power(rendered,1)>1 && power(leftOnly,1)<power(rendered,1)*.0001 &&
          power(leftOnly,0)>.9*power(rendered,0),"Multi did not render both layers with independent level control");
    both.state(patchState(patch));
    check(JSON::parse(rackState(*both.rack))["format"].toString()=="optisynth.rack","Single-rack recall retained old layers");
    auto memory=JSON::parse(patch);
    for(auto& node:*memory["nodes"].getArray())if(node["id"].toString()=="sequence"){
        node.getDynamicObject()->setProperty("type","seq.memory");
        node.getDynamicObject()->setProperty("parameters",var(new DynamicObject));
    }
    // The pattern fixture also exposes gate/pitch signals, which Memory loom provides.
    both.state(patchState(JSON::toString(memory)));
    check(JSON::parse(rackState(*both.rack))["nodes"][0]["type"].toString()=="seq.memory","Memory loom fixture failed to load");
    checkInlineSequencer(*both.rack);
    std::cout<<"PASS four-layer track state, independent A/B audio, pan, mute, fresh stereo recall and single-rack restore\n";
}
void checkDelayTempo(VST3PluginFormat& format,PluginDescription& type){
    Session host(format,type,48000),local(format,type,48000);
    auto rack=JSON::parse(rackState(*host.rack));
    rack.getDynamicObject()->setProperty("tempo",80);
    rack["nodes"].getArray()->add(JSON::parse(R"({"id":"echo","type":"fx.dual_loop","parameters":{"a_time":5,"a_feedback":0}})"));
    rack["connections"].getArray()->add(JSON::parse(R"({"from":{"node":"vca","port":"out"},"to":{"node":"echo","port":"a"}})"));
    rack.getDynamicObject()->setProperty("outputs",JSON::parse(R"([{"node":"echo","port":"wet_a"}])"));
    host.state(patchState(JSON::toString(rack)));
    rack.getDynamicObject()->setProperty("usePatchTempo",true);
    local.state(patchState(JSON::toString(rack)));
    auto onset=[](const std::vector<float>& audio){
        auto it=std::find_if(audio.begin(),audio.end(),[](float x){return std::abs(x)>.0001f;});
        check(it!=audio.end(),"Delay did not echo the input note");
        return int(it-audio.begin())/2;
    };
    check(JSON::parse(rackState(*host.rack))["outputs"][0]["node"].toString()=="echo","Host delay fixture did not load");
    check(bool(JSON::parse(rackState(*local.rack))["usePatchTempo"]),"Patch tempo fixture did not load");
    // Settle the graph crossfade before playing the test note.
    Session direct(format,type,48000);
    for(auto* session:{&direct,&host,&local})session->play(4800,false);
    const int dry=onset(direct.play(4000,false,true));
    const int hostDelay=onset(host.play(40000,false,true))-dry;
    const int patchDelay=onset(local.play(40000,false,true))-dry;
    std::cout<<"Measured quarter-note delays in frames: "<<hostDelay<<" and "<<patchDelay<<" (dry onset "<<dry<<")\n";
    check(std::abs(hostDelay-24000)<=2 && std::abs(patchDelay-36000)<=2,"Quarter-note echo missed the selected tempo");
    std::cout<<"PASS Dual looping delay quarter-note echoes at "<<hostDelay/48.<<" ms (120 host BPM) and "
             <<patchDelay/48.<<" ms (80 patch BPM)\n";
}

}
int main(int argc,char** argv) {
    ScopedJuceInitialiser_GUI gui;
    try {
        check(argc>=3 && argc<=5,"Arguments: VST3 bundle and sequenced .optisynth fixture");
        const auto bundle=File::getCurrentWorkingDirectory().getChildFile(argv[1]);
        const auto patch=File::getCurrentWorkingDirectory().getChildFile(argv[2]).loadFileAsString();
        check(!patch.isEmpty(),"Fixture missing");
        VST3PluginFormat format;
        OwnedArray<PluginDescription> types;
        format.findAllTypesForFile(types,bundle.getFullPathName());
        check(types.size()==1 && types[0]->name=="Optisynth" && types[0]->isInstrument,"Wrong VST3 identity");
        checkRatings();
        checkDelayTempo(format,*types[0]);
        if(argc>=4){
            checkHostedMovement(format,*types[0],File::getCurrentWorkingDirectory().getChildFile(argv[3]));
            checkHostedMulti(format,*types[0],patch,File::getCurrentWorkingDirectory().getChildFile(argv[3]));
            Session editor(format,*types[0],48000);
            checkHostWindow(*editor.rack,File::getCurrentWorkingDirectory().getChildFile(argv[3]),
                [&]{return JSON::parse(rackState(*editor.rack));},[&]{editor.state(patchState(patch));},argc==5?String(argv[4]).getIntValue():-1);
            MemoryBlock edited;
            editor.rack->getStateInformation(edited);
            Session reopened(format,*types[0],48000);
            reopened.state(edited);
            const auto sounding=editor.play(48000,true);
            check(rms(sounding)>.0001 && sounding==reopened.play(48000,true),
                  "Edited track audio changed across a fresh host session");
        }
        for(double rate:{44100.,48000.,96000.}) {
            Session keys(format,*types[0],rate), track(format,*types[0],rate);
            auto input=keys.play(12000,false,true);
            check(std::all_of(input.begin(),input.begin()+2*73,[](float f){return f==0;}),"Early MIDI onset");
            check(rms(input)>.0001,"Keyboard patch silent");
            const auto original=rackState(*keys.rack);
            track.state(patchState(patch));
            const auto imported=rackState(*track.rack);
            check(original!=imported && rackState(*keys.rack)==original,"Patch import or instance isolation failed");
            track.state(patchState("{}"));
            check(rackState(*track.rack)==imported,"Invalid state damaged prior rack");
            MemoryBlock saved;
            track.rack->getStateInformation(saved);
            Session recalled(format,*types[0],rate);
            recalled.state(saved);
            check(rackState(*recalled.rack)==imported,"Full state recall failed");
            check(rms(track.play(257,false))<1.e-7 && rms(recalled.play(257,false))<1.e-7,"Sequencer ran while stopped");
            track.sample=recalled.sample=int64(rate*2);  // mid-song start
            auto first=track.play(int(rate),true), again=recalled.play(int(rate),true);
            check(rms(first)>.0001 && first==again,"Host playback or deterministic state recall failed");
            std::cout<<rate<<" Hz, MIDI RMS "<<rms(input)<<", sequencer RMS "<<rms(first)
                     <<", fresh instance PCM recall exact\n";
        }
        // Only step 3 sounds, one quarter per step. Seek to beat 2 in mid-play,
        // then wrap to a rest. Run at 60 BPM to distinguish host and preset tempo.
        auto sparse=JSON::parse(patch);
        auto& sequence=sparse["nodes"].getArray()->getReference(0);
        check(sequence["type"].toString()=="seq.pattern","Expected Pattern timing fixture");
        auto* params=sequence["parameters"].getDynamicObject();
        params->setProperty("length",4); params->setProperty("division",3);
        for(int step=1;step<=4;++step)params->setProperty("step"+String(step)+"_on",step==3?1:0);
        Session timing(format,*types[0],48000);
        timing.state(patchState(JSON::toString(sparse)));
        timing.bpm=60;
        check(rms(timing.play(48000,true))<1.e-6,"Rest at project start failed");
        timing.sample=96000; // incoming PPQ jumps forward to sounding step 3
        check(rms(timing.play(9600,true))>.0001,"Seek missed sounding step");
        timing.sample=0;     // host loop back to beat zero, allow the old release to decay
        timing.play(48000,true);
        check(rms(timing.play(40000,true))<1.e-5,"Wrapped rest or host tempo failed");
        check(rms(timing.play(16000,true))>.0001,"Step three failed after loop wrap");
        sparse.getDynamicObject()->setProperty("tempo",120);
        sparse.getDynamicObject()->setProperty("usePatchTempo",true);
        Session fixed(format,*types[0],48000),reference(format,*types[0],48000);
        for(auto* instance:{&fixed,&reference}){
            instance->state(patchState(JSON::toString(sparse)));
            instance->sample=48000; // one second from song start: patch beat two
        }
        fixed.bpm=60;
        auto playing=fixed.play(16000,true);
        check(rms(playing)>.0001 && playing==reference.play(16000,true),"Patch tempo mid-song start failed");
        fixed.bpm=160;
        check(fixed.play(48000,true)==reference.play(48000,true),"Host tempo change disturbed patch sequence");
        fixed.sample=reference.sample=0;
        check(fixed.play(80000,true)==reference.play(80000,true),"Patch tempo loop recall mismatch");
        const String missing=R"({"format":"optisynth.rack","version":4,"gain":0.25,"tempo":120,
          "nodes":[{"id":"sample","type":"sample.player","parameters":{}}],"connections":[],
          "samples":{"sample":{"path":"/missing-optisynth-host-check/clip.wav","fingerprint":""}},
          "outputs":[{"node":"sample","port":"out"}],"modulations":[],"spectral":{}})";
        timing.state(patchState(missing));
        check(JSON::parse(rackState(*timing.rack))["samples"]["sample"]["path"].toString().endsWith("clip.wav"),
              "Missing sample lost from a resaved session");
        const String drum=R"({"format":"optisynth.rack","version":4,"gain":0.25,"tempo":120,
          "nodes":[{"id":"kit","type":"drum.machine","parameters":{}}],"connections":[],
          "samples":{"kit__drum_0":{"path":"builtin:drum/Agogo_High_v1_rr1_Mid.wav","fingerprint":""}},
          "outputs":[{"node":"kit","port":"out"}],"modulations":[],"spectral":{}})";
        Session drums(format,*types[0],48000);
        drums.state(patchState(drum));
        const auto ref=JSON::parse(rackState(*drums.rack))["samples"]["kit__drum_0"];
        check(ref["fingerprint"].toString().length()==16,"Bundled drum recording failed to resolve inside VST3");
        check(rms(drums.play(96000,true))>.0001,"Optidrummer failed to play in host");
        std::cout<<"PASS host seek, loop, tempo, missing-file preservation and bundled drum playback\n";
        std::cout<<"PASS "<<types[0]->name<<", host UID "<<String::toHexString(types[0]->uniqueId)<<"\n";
    } catch(const std::exception& e) { std::cerr<<"FAIL "<<e.what()<<"\n";return 1; }
}
