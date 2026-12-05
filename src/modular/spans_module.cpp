#include "spans_module.h"
#include "spans_engine.h"

namespace optisynth::spans {
namespace {
constexpr size_t columns = SpansEngine::columns;
constexpr float voltsPerRackUnit = 5.f;
constexpr float voltsPerSlider = 8.f;
enum Param { Slider, Pot, Type, Loop, Count };
}
Panel definition() {
    Panel p{"mod.segments","Segment generator","Six segments. Each patched gate begins a new group.","modulator",{}};
    for (size_t i = 0; i < columns; ++i) {
        auto n = std::to_string(i + 1);
        p.parameters.push_back({"slider"+n,"Slider "+n,"",0,1,.5f});
        p.parameters.push_back({"pot"+n,"Knob "+n,"",0,1,.5f});
        p.parameters.push_back({"type"+n,"Type "+n,"",0,2,0,false,1,{"Ramp","Step","Hold"}});
        p.parameters.push_back({"loop"+n,"Loop "+n,"",0,1,0,false,1,{"Off","Loop"}});
    }
    return p;
}
void ports(ModuleType& t) {
    t.inputs.clear();
    t.outputs.clear();
    for (auto prefix : {"gate","cv"})
        for (size_t i = 1; i <= columns; ++i) t.inputs.push_back({prefix+std::to_string(i),SignalType::Control});
    for (size_t i = 1; i <= columns; ++i) t.outputs.push_back({"out"+std::to_string(i),SignalType::Control});
}

namespace {
class Module final : public AudioModule {
public:
    explicit Module(const NodeSpec& n) : spec(panel(n.type)) {
        for (size_t i = 0; i < spec.parameters.size(); ++i) controls->values[i] = spec.parameters[i].initial;
        for (const auto& setting : n.parameters) {
            const auto& id=setting.first;
            const float value=setting.second;
            auto it = std::find_if(spec.parameters.begin(),spec.parameters.end(),[&](const auto& p){return p.id==id;});
            if (it==spec.parameters.end() || !std::isfinite(value) || value<it->minimum || value>it->maximum)
                throw std::invalid_argument("Invalid segment generator parameter: "+id);
            controls->values[size_t(it-spec.parameters.begin())] = value;
        }
    }
    void patched(const std::vector<int>& ports) override {
        for (size_t i=0;i<wired.size();++i) wired[i]=i<ports.size() && ports[i]!=0;
    }
    void process(const AudioBlock& b) noexcept override {
        for (int n=0;n<b.frames;++n) {
            for (size_t i=0;i<columns;++i) {
                const bool high=wired[i] && b.inputs[i][n]>(inputHigh[i]?.10f:.20f);
                if (high!=inputHigh[i]) {
                    if (high) rose[i]=true;
                    else fell[i]=true;
                    inputHigh[i]=high;
                }
            }
            phase+=125;
            if (phase>=192) { // Exactly 31,250 / 48,000, across arbitrary host blocks.
                phase-=192;
                for (size_t i=0;i<columns;++i) {
                    // Carry sub-tick pulses across the rate boundary, including short low retriggers.
                    if (!sampledHigh[i] && rose[i]) { sampledHigh[i]=true; rose[i]=false; }
                    else if (sampledHigh[i] && fell[i]) { sampledHigh[i]=false; fell[i]=false; }
                    else sampledHigh[i]=inputHigh[i];
                    gates[i][cursor]=sampledHigh[i];
                    previous[i]=current[i];
                    current[i]=output[i][cursor];
                }
                if (++cursor==SpansEngine::blockSize) {
                    renderBlock(b,n);
                    cursor=0;
                }
            }
            const float fraction=float(phase)/192.f;
            for (size_t i=0;i<columns;++i)
                b.outputs[i][n]=(previous[i]+fraction*(current[i]-previous[i]))*(voltsPerSlider/voltsPerRackUnit);
        }
    }
private:
    void renderBlock(const AudioBlock& b,int n) {
        SpansEngine::Controls settings{};
        bool changed=!configured;
        for (size_t i=0;i<columns;++i) {
            const auto value=[&](size_t param) {
                const size_t k=i*Count+param;
                const auto& p=spec.parameters[k];
                float v=b.parameters?b.parameters[k]:controls->values[k].load(std::memory_order_relaxed);
                return std::isfinite(v)?std::clamp(v,p.minimum,p.maximum):p.initial;
            };
            const auto type=static_cast<SpansEngine::Type>(std::lround(value(Type)));
            const bool loop=value(Loop)>=.5f;
            auto& c=layout[i];
            changed |= c.type!=type || c.loop!=loop || c.gatePatched!=wired[i];
            c={type,loop,wired[i]};
            const float cv=wired[columns+i]?b.inputs[columns+i][n]:0;
            settings[i]={value(Slider),std::isfinite(cv)?cv*(voltsPerRackUnit/voltsPerSlider):0,value(Pot)};
        }
        if (changed) { engine.configure(layout); configured=true; }
        const unsigned active=engine.process(settings,gates,output);
        unsigned patchedMask=0;
        for (size_t i=0;i<columns;++i) if (wired[i]) patchedMask |= 1u<<i;
        controls->display[0].store(int(active|(patchedMask<<6)),std::memory_order_relaxed);
    }
    const Panel& spec;
    SpansEngine engine;
    SpansEngine::Layout layout{};
    SpansEngine::Gates gates{};
    SpansEngine::Outputs output{};
    std::array<bool,2*columns> wired{};
    std::array<bool,columns> inputHigh{},sampledHigh{},rose{},fell{};
    std::array<float,columns> previous{},current{};
    size_t cursor=0;
    int phase=0;
    bool configured=false;
};
}
std::unique_ptr<AudioModule> make(const NodeSpec& n) { return std::make_unique<Module>(n); }
}
