#include <JuceHeader.h>
#include "../../src/drum/drum_kits.h"
#include "../../app/RackEditor.h"
#include "../../src/modular/player.h"

namespace {
using namespace juce;
using namespace optisynth;
constexpr int maxPatchBytes = 2 * 1024 * 1024;

class ModularInstrument final : public AudioProcessor, public HostedRack, private Timer {
public:
    ModularInstrument() : AudioProcessor(BusesProperties().withOutput("Main", AudioChannelSet::stereo(), true)) {
        const auto resources = File::getSpecialLocation(File::currentApplicationFile).getChildFile("Contents/Resources/Optidrummer");
        setDrumSampleFolder(resources.getFullPathName().toStdString());
        install(factoryDocument(0, RackDocument{}.gain));
        state.preset="factory:0";
        startTimerHz(20);
    }

    ~ModularInstrument() override { stopTimer(); }
    const String getName() const override { return "Optisynth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    bool isBusesLayoutSupported(const BusesLayout& b) const override {
        return b.getMainOutputChannelSet() == AudioChannelSet::stereo() && b.getMainInputChannelSet().isDisabled();
    }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;

    void prepareToPlay(double rate, int) override {
        converter.prepare(rate);
        hostRate = rate;
        setLatencySamples(roundToInt(15 * rate / 48000.0));
        reset();
    }
    void reset() override {
        clearKeys();
        player.bend = player.wheel = 0;
        expectedBeat.reset();
        expectedSeconds.reset();
        wasPlaying = false;
    }
    void releaseResources() override { reset(); }
    void processBlock(AudioBuffer<float>& audio, MidiBuffer& midi) override {
        ScopedNoDenormals quiet;
        const int frames = audio.getNumSamples();
        blocks.fetch_add(1,std::memory_order_relaxed);
        updateTransport(frames);
        {
            const auto read = uiKeys.read(uiKeys.getNumReady());
            read.forEach([this](int index) {
                const auto input = keyEvents[size_t(index)];
                if(input.note < 0)clearKeys();
                else handle(input.velocity > 0 ? MidiMessage::noteOn(1,input.note,input.velocity)
                                               : MidiMessage::noteOff(1,input.note));
            });
        }
        if(keyOverflow.exchange(false))clearKeys();
        int cursor = 0;
        auto renderTo = [&](int end) {
            if (end <= cursor) return;
            converter.render(player, audio.getWritePointer(0, cursor), audio.getWritePointer(1, cursor), end - cursor, true);
            cursor = end;
        };
        for (auto event : midi) {
            if (event.numBytes < 1 || event.numBytes > 3) continue;
            renderTo(std::clamp(event.samplePosition, 0, frames));
            handle(event.getMessage());
        }
        renderTo(frames);
        midi.clear();
    }
    void getStateInformation(MemoryBlock& out) override {
        String text;
        var saved;
        {
            const ScopedLock guard(stateLock);
            text=unavailableState;
            if(text.isEmpty())saved=layeredState ? multiState() : rackJSON(state.document);
        }
        if(text.isEmpty())text=JSON::toString(saved,true);
        out.replaceAll(text.toRawUTF8(),text.getNumBytesAsUTF8());
    }
    void setStateInformation(const void* bytes, int size) override {
        try {
            if (bytes == nullptr || size <= 0 || size > 16*1024*1024) throw std::invalid_argument("Invalid patch state size");
            auto text = String::fromUTF8(static_cast<const char*>(bytes), size);
            const auto root=JSON::parse(text);
            if(root["format"].toString()=="optisynth-set"){
                auto next=parseMulti(root,File{});
                try{installMulti(std::move(next),root);}
                catch(const std::exception& e){preserveUnavailable(text,e.what());}
                return;
            }
            if(size>maxPatchBytes)throw std::invalid_argument("Rack state too large");
            auto doc=readRack(root);
            try {
                install(doc);
            } catch (const std::exception& e) {
                // Preserve a valid session document even if its external WAV is offline.
                preserveUnavailable(text,e.what(),std::move(doc));
            }
        } catch (const std::exception& e) { showError(e.what()); }
    }
    Player& engine() override { return player; }
    uint64_t revision() const override { return generation.load(); }
    Snapshot snapshot() override {
        const ScopedLock guard(stateLock);
        return state;
    }
    uint64_t audioBlocks() const override { return blocks.load(std::memory_order_relaxed); }
    double hostBpm() const override { return currentBpm.load(std::memory_order_relaxed); }
    void keyboardNote(int note,float velocity) override {
        auto slot=uiKeys.write(1);
        if(slot.blockSize1+slot.blockSize2==0)keyOverflow=true;
        else slot.forEach([&](int index){keyEvents[size_t(index)]={note,velocity};});
    }
    void edit(uint64_t generationSeen,const RackDocument& doc,const std::string& preset,bool edited) override {
        const ScopedLock guard(stateLock);
        if(state.revision!=generationSeen || unavailableState.isNotEmpty())return;
        state.document=doc;
        state.preset=preset;
        state.edited=edited;
        tempoChoice.store({doc.tempo,doc.usePatchTempo});
        player.gain=doc.gain;
        notifyHost=true;
    }
    void layout(uint64_t seen,int layer,bool multi,const Layers& others,const StoredLayer& active,
                const PresetInfo& info,const std::string& key) override {
        const ScopedLock guard(stateLock);
        if(state.revision!=seen || unavailableState.isNotEmpty())return;
        layeredState|=multi;
        state.layer=layer;
        state.multi=multi;
        state.layers=others;
        state.layers[size_t(layer)]={};
        state.multiInfo=info;
        state.multiKey=key;
        bindActive(state,active);
        tempoChoice.store({active.document.tempo,active.document.usePatchTempo});
        notifyHost=true;
    }
    void loadMulti(const var& root,const File& file) override {
        auto next=parseMulti(root,file);
        installMulti(std::move(next),root);
        notifyHost=true;
    }
    bool publish(uint64_t generationSeen,const RackDocument& doc,const Handles& handles,
                 std::shared_ptr<RouteControls> routes,std::unique_ptr<Runtime> runtime,bool movement) override {
        const ScopedLock guard(stateLock);
        if(state.revision!=generationSeen)return false;
        state.document=doc;
        state.handles=handles;
        state.routes=std::move(routes);
        state.active=int(runtime->activeModules());
        player.gain=doc.gain;
        tempoChoice.store({doc.tempo,doc.usePatchTempo});
        state.error.clear();
        unavailableState.clear();
        player.publish(std::move(runtime),movement);
        return true;
    }
private:
    void timerCallback() override {
        player.collect();
        if(notifyHost.exchange(false))updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }
    bool layeredState=false;
    static void bindActive(Snapshot& next,const StoredLayer& active){
        next.document=active.document;
        next.handles=active.handles;
        next.routes=active.routes;
        next.active=active.activeCount;
        next.preset=active.presetKey;
        next.edited=active.presetDirty;
    }
    var multiState(){
        Array<var> rows;
        for(int i=0;i<Player::layerCount;++i){
            const auto& other=state.layers[size_t(i)];
            const auto& doc=i==state.layer?state.document:other.document;
            const bool used=i==state.layer?!doc.graph.nodes.empty():other.used;
            auto* row=new DynamicObject;
            row->setProperty("used",used);
            if(used){
                row->setProperty("patch",rackJSON(doc));
                row->setProperty("preset",String(i==state.layer?state.preset:other.presetKey));
            }
            row->setProperty("mix",layerMixJSON(player.mix(i)));
            rows.add(var(row));
        }
        auto* root=new DynamicObject;
        root->setProperty("format","optisynth-set");root->setProperty("version",1);
        root->setProperty("selected",state.layer);root->setProperty("layers",rows);
        root->setProperty("usePatchTempo",state.document.usePatchTempo);
        root->setProperty("multiMode",state.multi);root->setProperty("multiKey",String(state.multiKey));
        root->setProperty("info",multiInfoJSON(state.multiInfo));root->setProperty("tempo",state.document.tempo);
        return var(root);
    }
    static Snapshot parseMulti(const var& root,const File& file){
        const auto* rows=root["layers"].getArray();
        const int index=int(root["selected"]);
        if(root["format"].toString()!="optisynth-set" || int(root["version"])!=1 || !rows ||
           rows->size()!=Player::layerCount || index<0 || index>=Player::layerCount)
            throw std::invalid_argument("Invalid four-layer multi");
        Snapshot next;
        next.layer=index;
        next.multi=bool(root.getProperty("multiMode",true));
        next.multiKey=file==File{}?root["multiKey"].toString().toStdString():"user:"+file.getFullPathName().toStdString();
        next.multiInfo=readMultiInfo(root,file);
        const float tempo=std::clamp(float(double(root.getProperty("tempo",120))),20.f,300.f);
        for(int i=0;i<Player::layerCount;++i){
            const auto& row=(*rows)[i];
            auto& l=next.layers[size_t(i)];
            l.used=bool(row["used"]);
            if(l.used)l.document=readRack(row["patch"]);
            l.document.tempo=tempo;
            l.presetKey=row["preset"].toString().toStdString();
        }
        auto& selected=next.layers[size_t(index)].document;
        selected.usePatchTempo=bool(root.getProperty("usePatchTempo",selected.usePatchTempo));
        return next;
    }
    void installMulti(Snapshot next,const var& root){
        std::array<std::unique_ptr<Runtime>,Player::layerCount> runtimes;
        for(int i=0;i<Player::layerCount;++i){
            auto& l=next.layers[size_t(i)];
            if(!l.used)continue;
            prepareSamples(l.document);
            auto& rt=runtimes[size_t(i)];
            rt=std::make_unique<Runtime>(l.document.graph,sampleBank(l.document),l.document.spectral);
            for(const auto& n:l.document.graph.nodes)l.handles[n.id]=rt->controls(n.id);
            l.routes=rt->routeControls();
            l.activeCount=int(rt->activeModules());
        }
        bindActive(next,next.layers[size_t(next.layer)]);
        const ScopedLock guard(stateLock);
        player.selectLayer(next.layer);
        player.selectedOnly=!next.multi;
        for(int i=0;i<Player::layerCount;++i){
            restoreLayerMix(player.mix(i),root["layers"][i]["mix"]);
            player.setLayerGain(i,next.layers[size_t(i)].document.gain);
            if(runtimes[size_t(i)])player.publish(i,std::move(runtimes[size_t(i)]));
            else player.clearLayer(i);
        }
        next.layers[size_t(next.layer)]={};
        player.gain=next.document.gain;
        tempoChoice.store({next.document.tempo,next.document.usePatchTempo});
        unavailableState.clear();layeredState=true;
        next.revision=++generation;state=std::move(next);
    }
    void preserveUnavailable(const String& text,const char* reason,RackDocument doc={}){
        const ScopedLock guard(stateLock);
        for(int i=0;i<Player::layerCount;++i)player.clearLayer(i);
        player.selectLayer(0);player.selectedOnly=true;
        state={};state.document=std::move(doc);state.error="Patch unavailable: "+String(reason);
        unavailableState=text;state.revision=++generation;
    }
    void install(RackDocument doc) {
        prepareSamples(doc);
        auto runtime=std::make_unique<Runtime>(doc.graph,sampleBank(doc),doc.spectral);
        Snapshot next;
        for(const auto& n:doc.graph.nodes)next.handles[n.id]=runtime->controls(n.id);
        next.routes=runtime->routeControls();
        next.active=int(runtime->activeModules());
        next.document=std::move(doc);
        const ScopedLock guard(stateLock);
        player.selectLayer(0);player.selectedOnly=true;layeredState=false;
        for(int i=0;i<Player::layerCount;++i){
            if(i>0 && player.mix(i).loaded.load())player.clearLayer(i);
            restoreLayerMix(player.mix(i),var{});
        }
        player.gain=next.document.gain;
        tempoChoice.store({next.document.tempo,next.document.usePatchTempo});
        player.publish(std::move(runtime));
        unavailableState.clear();
        next.revision=++generation;
        state=std::move(next);
    }
    void showError(const String& message) {
        const ScopedLock guard(stateLock);
        state.error="Patch load failed: "+message;
        state.revision=++generation;
    }
    void updateTransport(int frames) {
        auto* head = getPlayHead();
        const auto position = head != nullptr ? head->getPosition() : Optional<AudioPlayHead::PositionInfo>{};
        bool running = position && position->getIsPlaying();
        const auto choice=tempoChoice.load(std::memory_order_relaxed);
        double hostTempo=choice.bpm;
        int beats = 4, unit = 4;
        std::optional<double> seek;
        std::optional<double> hostBeat,seconds;
        if(position){
            if(auto t=position->getBpm();t && std::isfinite(*t) && *t>=1 && *t<=1000)hostTempo=*t;
            if(auto sig=position->getTimeSignature()){beats=sig->numerator;unit=sig->denominator;}
            if(auto p=position->getPpqPosition();p && std::isfinite(*p))hostBeat=*p;
            if(auto sample=position->getTimeInSamples())seconds=double(*sample)/hostRate;
            else if(auto t=position->getTimeInSeconds();t && std::isfinite(*t))seconds=*t;
        }
        const double bpm=choice.usePatch?choice.bpm:hostTempo;
        const double blockSeconds=running?frames/hostRate:0.;
        const bool changed=running!=wasPlaying || choice.usePatch!=wasPatchTempo;
        // In patch mode the local beat advances in seconds at the saved BPM.
        // Host tempo automation must not drag it back onto the host's PPQ grid.
        if(choice.usePatch && seconds){
            if(changed || !expectedSeconds || std::abs(*seconds-*expectedSeconds)>2./hostRate)
                seek=*seconds*bpm/60.;
        }else if(hostBeat){
            if(changed || !expectedBeat || std::abs(*hostBeat-*expectedBeat)>2.*hostTempo/(60.*hostRate))
                seek=choice.usePatch?*hostBeat*bpm/hostTempo:*hostBeat;
        }
        expectedSeconds=seconds;
        expectedBeat=hostBeat;
        if(expectedSeconds)*expectedSeconds+=blockSeconds;
        if(expectedBeat)*expectedBeat+=blockSeconds*hostTempo/60.;
        currentBpm=hostTempo;
        player.hostTransport(running,bpm,beats,unit,seek);
        wasPatchTempo=choice.usePatch;
        wasPlaying = running;
    }
    void clearKeys() {
        order.fill(0);
        deferred.fill(false);
        sustain = false;
        player.releaseAll();
        player.note(0, false);
    }
    void releaseKey(int note) {
        if (!order[note]) return;
        order[note] = 0;
        player.noteEvent(note, 0, false);
        if (note == lastNote) {
            lastNote = int(std::max_element(order.begin(), order.end()) - order.begin());
            player.note(lastNote, order[lastNote] != 0);
        }
    }
    void handle(const MidiMessage& m) {
        if (m.isNoteOn()) {
            lastNote = m.getNoteNumber();
            deferred[lastNote] = false;
            order[lastNote] = ++serial;
            player.note(lastNote, true);
            player.noteEvent(lastNote, m.getFloatVelocity(), true);
        } else if (m.isNoteOff()) {
            if (sustain) deferred[m.getNoteNumber()] = true;
            else releaseKey(m.getNoteNumber());
        } else if (m.isSustainPedalOn()) sustain = true;
        else if (m.isSustainPedalOff()) {
            sustain = false;
            for (int i=0; i<128; ++i) if (deferred[i]) { releaseKey(i); deferred[i]=false; }
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) clearKeys();
        else if (m.isPitchWheel()) player.bend = (m.getPitchWheelValue()-8192) / 4096.f;
        else if (m.isController() && m.getControllerNumber()==1) player.wheel = m.getControllerValue()/127.f;
    }
    Player player;
    OutputConverter converter;
    CriticalSection stateLock;
    Snapshot state;
    String unavailableState;
    std::atomic<uint64_t> generation{0},blocks{0};
    std::atomic<double> currentBpm{120};
    std::atomic<bool> notifyHost{false},keyOverflow{false};
    struct KeyEvent {int note;float velocity;};
    std::array<KeyEvent,256> keyEvents{};
    AbstractFifo uiKeys{int(keyEvents.size())};
    struct TempoChoice {float bpm; uint32_t usePatch;};
    static_assert(std::atomic<TempoChoice>::is_always_lock_free);
    std::atomic<TempoChoice> tempoChoice{TempoChoice{120,0}};
    std::optional<double> expectedSeconds;
    bool wasPatchTempo=false;
    double hostRate = 48000;
    std::optional<double> expectedBeat;
    std::array<uint64_t,128> order{};
    std::array<bool,128> deferred{};
    uint64_t serial = 0;
    int lastNote = 0;
    bool wasPlaying = false, sustain = false;
};

class InstrumentEditor final : public AudioProcessorEditor {
public:
    explicit InstrumentEditor(ModularInstrument& processor) : AudioProcessorEditor(processor),
        rack(File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("Application Support/Optisynth/VST3.settings"),
             File::getSpecialLocation(File::userMusicDirectory).getChildFile("Optisynth/Presets"),&processor) {
        addAndMakeVisible(rack);
        setResizable(true,true);
        setResizeLimits(760,540,2560,1600);
        const auto* display=Desktop::getInstance().getDisplays().getPrimaryDisplay();
        const auto area=display ? display->userArea : Rectangle<int>(0,0,1280,900);
        setSize(std::clamp(area.getWidth()-60,760,1320),std::clamp(area.getHeight()-100,540,840));
    }
    void resized() override {
        const float scale=std::min({1.f,getWidth()/1120.f,getHeight()/800.f});
        rack.setTransform(AffineTransform::scale(scale));
        rack.setBounds(0,0,roundToInt(getWidth()/scale),roundToInt(getHeight()/scale));
    }
private:
    RackSynth rack;
};
AudioProcessorEditor* ModularInstrument::createEditor() { return new InstrumentEditor(*this); }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ModularInstrument(); }
