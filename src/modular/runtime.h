#pragma once
#include "graph.h"
#include "sample.h"
#include "spectral.h"
#include "timing.h"
#include <algorithm>
#include <cmath>
#include <array>
#include <atomic>
#include <map>

namespace optisynth {
class ArpCapture;
class PerformanceExchange;
struct ReferenceSequenceState;
namespace drum { class Exchange; }
class VoiceMixer;
constexpr int quantum = 24, maxParameters = 768, maximumVoices = 16;
struct Parameter {
    std::string id, label, unit;
    float minimum, maximum, initial;
    bool logarithmic = false;
    double step = .0001;
    std::vector<std::string> choices{}; // optional names for stepped values
};
inline float movementValue(const Parameter& p,float base,float offset) noexcept {
    offset=std::clamp(offset,-1.f,1.f);
    if(offset==0)return base;
    const float value=p.logarithmic&&p.minimum>0?base*std::exp(offset*std::log(p.maximum/p.minimum))
                                                :base+offset*(p.maximum-p.minimum);
    return std::clamp(value,p.minimum,p.maximum);
}
struct Panel {
    std::string type, name, description, family;
    std::vector<Parameter> parameters;
};
const std::vector<Panel>& panels();
const Panel& panel(const std::string& type);
struct Controls {
    std::array<std::atomic<float>,2> inputTrims{{1.f,1.f}};
    std::atomic<bool> bypassed{false};
    std::array<std::atomic<float>, maxParameters> values{};
    std::atomic<int> playhead{-1};
    std::atomic<float> lfoPhase{-1}, lfoRate{0}, lfoOutput{0};
    // Module-specific displays read by the panel, such as input level and grain lights (request 137).
    std::array<std::atomic<float>,4> meters{};
    std::array<std::atomic<int>,4> laneHeads{};
    std::array<std::atomic<int>,8> display{};   // module-specific packed state, e.g. Carillon's ring (request 245)
    std::atomic<int> cycle{0};
    std::atomic<bool> stepFired{false};
    // UI batches publish an even revision; audio retains the last complete edit.
    std::atomic<uint64_t> editRevision{0};
    std::shared_ptr<ArpCapture> arp;
    std::shared_ptr<PerformanceExchange> performance;
    std::shared_ptr<ReferenceSequenceState> referenceSequence;
    std::shared_ptr<drum::Exchange> drum; // Optidrummer patterns, playheads and pads (request 231)
};
struct RouteControls {
    std::array<std::atomic<float>,kMaximumPorts> outputTrims{};
    std::vector<Endpoint> listenPoints; // Immutable after preparation, in processing order.
    std::atomic<int> listenPoint{-1};
    std::array<std::atomic<float>,kMaximumModulations> amounts{}; };
// bend is in semitones and wheel in 0..1; both are shared performance controls.
struct Note { int midi = 48; float velocity = .8f; bool gate = false, trigger = false; float bend = 0, wheel = 0; };
struct AudioBlock {
    int frames;
    Note note;
    const float* const* inputs;
    float* const* outputs;
    const float* const* inputsRight = nullptr;
    float* const* outputsRight = nullptr;
    const float* parameters = nullptr;
    const ClockFrame* clock = nullptr;
    NoteEventBlock* events = nullptr;
    NoteEventBlock* const* eventOutputs = nullptr; // indexed by resolved output port
    const NoteEventBlock* incomingNotes=nullptr;
};
class AudioModule : public PreparedModule {
public:
    std::shared_ptr<Controls> controls = std::make_shared<Controls>();
    virtual void process(const AudioBlock&) noexcept = 0;
    // A sleeping voice is about to run again: jump smoothed controls to their targets.
    virtual void wake() noexcept {}
    // Audio-thread phase shared with a newly woken copy of this LFO.
    virtual double* freeLfoPhase() noexcept {return nullptr;}
    virtual SpectralPtr spectralState() const { return {}; }
    // Called off the audio thread once wiring is known: one entry per input port,
    // 0 when unpatched, otherwise the source output's channel count (1 or 2).
    virtual void patched(const std::vector<int>&) {}
    virtual void patchedOutputs(const std::vector<bool>&) {}
};
Registry moduleRegistry(const SampleBank& samples={},const SpectralBank& spectral={});

// Construct and resolve controls on loader/UI only; render has no allocation,
// ownership changes, locks or string lookup. Mono/stereo ports at 48 kHz, with
// shared monophonic note context; Spectral retains its internal voice/arp engine.
// A voice.mix node makes everything patched upstream of it run once per voice
// (request 57). Keyboard events then allocate voices; without one, behaviour is mono.
class Runtime {
public:
    explicit Runtime(const GraphSpec&,const SampleBank& samples={},const SpectralBank& spectral={});
    void render(float* out, int frames, Note note) noexcept;
    // keys: optional keyboard note events for a voice group, applied in the first quantum.
    void render(float* left,float* right,int frames,Note note,const ClockFrame* clockFrames=nullptr,const NoteEventBlock* keys=nullptr) noexcept;
    // Called on the UI thread for a movement edit within the same patch.
    void prepareMovementEdit(const std::map<std::string,std::shared_ptr<Controls>>& existing,
                             const GraphSpec& previous);
    // Called once at the audio block boundary. All lookup/storage was prepared off-thread.
    void continueMovementFrom(Runtime& previous) noexcept;
    SampleClock clock; // offline default; Player supplies the shared transport
    std::shared_ptr<Controls> controls(const std::string& node) const;
    SpectralBank spectralBank() const;
    std::shared_ptr<RouteControls> routeControls() const { return routes_; }
    std::size_t activeModules() const { return nodes_.size(); }
    // Offline inspection of the voice group (not for concurrent use with render).
    int voiceGroupSize() const noexcept { return mixer_<0?0:maximumVoices; }
    Note voiceNote(int voice) const noexcept { return voice>=0&&voice<maximumVoices?slots_[size_t(voice)].note:Note{}; }
    int awakeVoices() const noexcept { int n=0;for(const auto& s:slots_)n+=s.awake;return n; }
private:
    struct NodeBuffers {
        std::unique_ptr<PreparedModule> owner;
        AudioModule* module = nullptr;
        double* lfoPhase = nullptr;
        std::vector<std::array<float, quantum>> outputs;
        std::vector<std::array<float, quantum>> right;
        std::vector<const float*> in;
        std::vector<float*> out;
        std::vector<const float*> inRight;
        std::vector<float*> outRight;
        std::vector<Parameter> parameters;
        std::vector<int> channels;
        struct Route { const float* source; int parameter,index; };
        std::vector<Route> routes;
        std::array<float,maxParameters> effective{},offset{},base{},candidate{};
        NoteEventBlock events;
        std::vector<NoteEventBlock> additionalEvents;
        std::vector<NoteEventBlock*> eventOutputs;
        const NoteEventBlock* noteInput=nullptr;
        struct DryTap { size_t port; const float* left; const float* right; float gain; };
        std::vector<DryTap> dryTaps;
        float dryMix=0;
        bool bypassWasOn=false;
        bool receivesChord=false;
        HeldNotes held;
        Note routedNote;
        std::vector<const float*> sliceIn,sliceRight;
        std::vector<float*> sliceOut,sliceOutRight;
    };
    struct VoiceChange { int offset; Note note; };
    struct VoiceSlot { Note note; bool active=false,awake=false,tuned=false; uint32_t source=0; uint64_t noteId=0, started=0, released=0; float pitch=0,target=0,detune=0,level=0; int quiet=0; };
    void prepareBuffers(NodeBuffers&, AudioModule*, const ModuleType&, const std::string& type);
    NodeBuffers& instance(int node,int voice) noexcept { return voice==0?nodes_[size_t(node)]:voiceCopies_[size_t(node)][size_t(voice-1)]; }
    void prepareBypass(NodeBuffers&,const ModuleType&,const std::vector<int>& patched,bool bypassed);
    static void applyBypass(NodeBuffers&,int frames) noexcept;
    void computeParameters(NodeBuffers&, int sampleOffset = 0) noexcept;
    void processNode(NodeBuffers&,int frames,const ClockFrame*,const Note&,const NoteEventBlock*) noexcept;
    void processVoice(NodeBuffers&,int frames,const ClockFrame*,int voice) noexcept;
    // keyboard: live keys merged with a sequencer-driven note input (voice mixer "Keyboard: Plays too").
    void allocate(const NoteEventBlock*,const NoteEventBlock* keyboard,int frames,int voices,const Note& performance) noexcept;
    void updateTuning(int scale,int root) noexcept;
    float tuned(int midi) const noexcept { return float(midi)+tuning_[size_t(std::clamp(midi,0,127))]; }
    void pushChange(int voice,int offset,const Note&) noexcept;
    GraphSpec spec_;
    PreparedGraph graph_;
    std::vector<NodeBuffers> nodes_;
    std::vector<int> order_;
    int mixer_=-1;
    VoiceMixer* voiceMixer_=nullptr;
    std::vector<char> voiceNode_;
    std::vector<std::vector<NodeBuffers>> voiceCopies_;
    std::map<const Controls*,int> continuingNodes_;
    friend class Player;
    uint64_t patchGeneration_=0;
    std::array<VoiceSlot,maximumVoices> slots_{};
    std::array<Note,maximumVoices> voiceStart_{};
    std::array<std::array<VoiceChange,32>,maximumVoices> changes_{};
    std::array<int,maximumVoices> changeCount_{};
    std::array<const float*,maximumVoices> mixLeft_{},mixRight_{},liveLeft_{},liveRight_{};
    std::array<float,128> tuning_{};
    std::array<bool,maximumVoices> woke_{};
    int tuningScale_=0,tuningRoot_=0;
    uint64_t voiceClock_=0;
    std::array<float, quantum> zero_{};
    std::array<float,kMaximumPorts> rootLevel_{};
    std::vector<std::array<const float*,2>> listenBuffers_;
    int lastListen_=-1;
    std::vector<const float*> roots_;
    std::vector<const float*> rightRoots_;
    std::shared_ptr<RouteControls> routes_=std::make_shared<RouteControls>();
};
// First playable patch builder; arbitrary graphs also work through Runtime.
GraphSpec instrumentPatch(const std::string& source, const std::string& envelope,
                          const std::string& filter, bool amplitudeEnvelope,
                          bool filterEnvelope);
} // namespace optisynth
