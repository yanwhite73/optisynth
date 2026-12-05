#include "grain_sampler.h"
#include "runtime.h"
#include "hand_drum.h"
#include "memory_sequence.h"
#include "sequencer.h"
#include "chord_arp.h"
#include "analog.h"
#include "performance.h"
#include "reference_sequencers.h"
#include "drum_machine_module.h"
#include "../core/envelope.h"
#include "../core/effects.h"
#include "plaits/dsp/drums/analog_bass_drum.h"
#include "plaits/dsp/physical_modelling/modal_voice.h"
#include "plaits/dsp/oscillator/variable_shape_oscillator.h"
#include <cmath>
#include <stdexcept>

namespace optisynth {
const std::vector<Panel>& panels() {
    static const std::vector<Panel> list = [] {
        std::vector<Panel> p{
            {"sample.player", "Sample player", "WAV one-shot or held loop / stereo files mixed to mono", "source", {
                {"transpose","Pitch","st",-36,36,0}, {"root_note","Root note","note",0,127,48,false,1},
                {"start","Start","",0,1,0}, {"end","End","",0,1,1},
                {"level","Level","",0,1,.8f}, {"loop","Loop while held","",0,1,0,false,1}}},
            {"osc.variable", "VA oscillator", "Triangle / saw / pulse with hard sync", "source", {
                {"transpose","Pitch","st",-36,36,0}, {"shape","Shape","",0,1,.5f},
                {"pulse_width","Pulse width","",.01f,.99f,.5f},
                {"sync","Sync ratio",":1",1,16,1,true}, {"level","Level","",0,1,.5f}}},
            {"osc.sine", "Sine oscillator", "Continuous sine wave", "source", {
                {"transpose","Pitch","st",-36,36,0}, {"level","Level","",0,1,.5f}}},
            {"modal.resonator", "Modal resonator", "Excite 24 modes with another module", "resonator", {
                {"transpose","Pitch","st",-36,36,0}, {"structure","Material","",0,1,.35f},
                {"brightness","Brightness","",0,1,.5f}, {"decay","Decay","",0,1,.45f},
                {"input_gain","Excitation","",0,1,.25f}}},
            {"modal.voice", "Modal percussion", "Strike a bank of 24 resonant modes", "source", {
                {"transpose","Pitch","st",-36,36,0},
                {"structure","Material","",0,1,.35f},
                {"brightness","Brightness","",0,1,.5f},
                {"decay","Decay","",0,1,.45f}}},
            {"drum.skin_vessel","Skin and vessel","Hand percussion: membrane, air cavity and clay shell","source",{
                {"body","Frame to udu","",0,1,.5f},{"position","Strike position","",0,1,.32f},
                {"damp","Hand damping","",0,1,.3f},{"opening","Hole opening","",0,1,.85f},
                {"lift","Hand lift","ms",5,250,55,true},{"touch","Hardness","",0,1,.4f}}},
            {"drum.droplet","Water droplet","Damped bubble resonance with a short surface impact","source",{
                {"size","Bubble size","",.4f,3,1,true},{"decay","Ring time","s",.02f,.65f,.16f,true},
                {"rise","Pitch rise","",0,.8f,.32f},{"splash","Surface","",0,1,.22f}}},
            {"drum.analog", "Bass drum", "Pulse, bridged-T resonance and feedback", "source", {
                {"transpose","Pitch","st",-36,36,-12},
                {"tone","Tone","",0,1,.35f},
                {"decay","Decay","",0,1,.35f},
                {"attack_fm","Attack FM","",0,1,.45f},
                {"self_fm","Self FM","",0,1,.15f}}},
            {"spectral.ahdsfr","Spectral AHDSFR","Shape attack, hold, decay, fade and release","envelope",{
                {"attack","Attack","s",0,8,.005f,true}, {"hold","Hold","s",0,8,0,true},
                {"decay","Decay","s",0,12,.6f,true}, {"sustain","Sustain","",0,1,.5f},
                {"fade","Fade","dB/s",-24,24,0}, {"release","Release","s",0,12,1.5f,true},
                {"attack_curve","A curve","",.2f,1.8f,1},
                {"decay_curve","D curve","",.2f,1.8f,1},
                {"release_curve","R curve","",.2f,1.8f,1}}},
            {"spectral.adsr","Spectral ADSR","Four-stage configuration of the Spectral envelope","envelope",{
                {"attack","Attack","s",0,8,.005f,true}, {"decay","Decay","s",0,12,.6f,true},
                {"sustain","Sustain","",0,1,.5f}, {"release","Release","s",0,12,1.5f,true}}},
            {"filter.morph","Notch Morph VCF","Sweep low-pass through notch to high-pass; separate band-pass output","filter",{
                {"cutoff_hz","Cutoff","Hz",20,18000,900,true},{"resonance","Resonance","Q",.5f,8,.85f,true},
                {"env_octaves","FM depth","oct",-6,6,2},{"morph","LP to HP","",0,1,0}}},
            {"mod.polarizer","CV Polarizer","Mix or invert two control signals, scale them with CV, then add an offset","modulator",{
                {"gain_a","A amount","",-1,1,1},{"gain_b","B amount","",-1,1,1},
                {"bias","Manual gain","",-1,1,1},{"depth","Gain CV depth","",-1,1,1},{"offset","Offset","",-1,1,0}}},
            {"filter.bypass","No filter","Pass the source through unchanged","filter",{}},
            {"utility.vca","VCA","Audio multiplied by a shared envelope","utility",{}},
            {"utility.mix","Mixer","Sum two independently adjustable audio sources","utility",{
                {"gain_a","Input A","",0,2,1}, {"gain_b","Input B","",0,2,1}}}
        };
        const char* ids[] = {"spectral.lowpass","spectral.highpass","spectral.bandpass","spectral.notch"};
        const char* names[] = {"Spectral low-pass","Spectral high-pass","Spectral band-pass","Spectral notch"};
        for (int i=0;i<4;++i) p.push_back({ids[i],names[i],"Spectral filter effect with optional envelope modulation","filter",{
            {"cutoff_hz","Cutoff","Hz",20,20480,10000,true},
            {"resonance","Resonance","",0,1,.2f},
            {"saturation","Saturation","",0,1,0},
            {"env_octaves","Env amount","oct",-6,6,2},
            {"mod_rate_hz","LFO rate","Hz",.01f,20,.5f,true},
            {"mod_depth","LFO depth","",0,1,0}}});
        const char* miIds[]={"mutable.lowpass","mutable.bandpass","mutable.highpass"};
        const char* miNames[]={"Digital SVF low-pass","Digital SVF band-pass","Digital SVF high-pass"};
        for(int i=0;i<3;++i)p.push_back({miIds[i],miNames[i],"Resonant state-variable filter","filter",{
            {"cutoff_hz","Cutoff","Hz",20,20000,2500,true},
            {"resonance","Resonance","Q",.5f,20,.707f,true},
            {"env_octaves","Mod amount","oct",-6,6,2}}});
        p.push_back(performancePanel());
        p.push_back(memoryPanel());
        for(auto& model:referenceSequencerPanels())p.push_back(std::move(model));
        Panel spectral{"spectral.engine","Spectral engine","Complete instrument / stereo / latest-voice modulation outputs","engine",{}};
        for(const auto& s:partials::liveControlSpecs())spectral.parameters.push_back({s.id,s.name,s.unit,s.minimum,s.maximum,s.initial,s.logarithmic});
        spectral.parameters.push_back({"tempo","Tempo","BPM",20,300,120,false,.1});p.push_back(std::move(spectral));
        p.push_back({"utility.downmix","Stereo to mono","Explicit average: (left + right) / 2","utility",{}});
        p.push_back({"utility.stereo","Stereo pair","Left and right mono inputs to stereo","utility",{}});
        p.push_back({"utility.stereo_mix","Stereo mixer","Mix two stereo sources without collapsing their image","utility",{
            {"gain_a","Input A","",0,2,1},{"gain_b","Input B","",0,2,1}}});
        p.push_back({"mod.lfo","LFO","Independent sine / triangle / ramp / pulse modulation","modulator",{
            {"rate","Rate","Hz",.01f,30,1,true},{"depth","Depth","",0,1,1},
            {"wave","Shape","",0,3,0,false,1},{"retrigger","Note reset","",0,1,0,false,1}}});
        for(bool barrel:{false,true}){
            Panel hand{barrel?"drum.pakhawaj":"drum.frame",barrel?"Pakhawaj":"Frame drum",
                "C bass / D open / E slap / F stopped / G fingers. Velocity selects the contact layer.","source",{
                {"tune","Tuning","st",-12,12,0},{"position","Strike radius","",0,1,.42f},
                {"hard","Contact stiffness","",0,1,.5f},{"decay","Head decay","x",.25f,2,1,true},
                {"pressure","Hand pressure","",0,1,0},{"couple","Sympathy","",0,1,.42f},
                {"body_tune","Passive tune","st",-12,12,0},{"body_decay","Passive loss time","x",.2f,3,1,true},
                {"area","Contact area","",0,1,.38f}}};
            hand.parameters.push_back({"skin","Recorded skin","",0,1,.78f});
            p.push_back(std::move(hand));
        }
        p.push_back(chordArpPanel());
        for(auto& sequencer:sequencerPanels())p.push_back(std::move(sequencer));
        for(auto& analog:analogPanels())p.push_back(std::move(analog));
        p.push_back(grainSamplerPanel());   // request 216
        p.push_back(drumMachinePanel());    // request 231: Optidrummer
        return p;
    }();
    return list;
}
const Panel& panel(const std::string& type) {
    for (const auto& p : panels()) if (p.type == type) return p;
    throw std::invalid_argument("Unknown module: " + type);
}
namespace {
class Module : public AudioModule {
public:
    explicit Module(const NodeSpec& node) : definition(panel(node.type)) {
        for (std::size_t i=0;i<definition.parameters.size();++i) {
            values[i] = definition.parameters[i].initial;
            controls->values[i].store(values[i]);
        }
        for (const auto& pair : node.parameters) {
            auto it = std::find_if(definition.parameters.begin(),definition.parameters.end(),
                                   [&](const Parameter& p){return p.id==pair.first;});
            if (it==definition.parameters.end() || !std::isfinite(pair.second) ||
                pair.second<it->minimum || pair.second>it->maximum)
                throw std::invalid_argument("Invalid parameter: " + node.id + "." + pair.first);
            const auto i=std::distance(definition.parameters.begin(),it);
            controls->values[i].store(pair.second);values[i]=pair.second;
        }
    }
    void wake() noexcept override { snap = true; }
    void update(const AudioBlock& b) noexcept {
        const float amount = -std::expm1(-b.frames/(48000.f*.005f));
        const float rate_ = snap ? 1.f : amount; snap = false;
        for (std::size_t i=0;i<definition.parameters.size();++i) {
            const auto& p=definition.parameters[i];
            float target=b.parameters?b.parameters[i]:controls->values[i].load(std::memory_order_relaxed);
            if (!std::isfinite(target)) target=p.initial;
            target=std::clamp(target,p.minimum,p.maximum);
            if(p.step>=1)values[i]=std::round(target);else values[i] += rate_*(target-values[i]);
        }
    }
    const Panel& definition;
    std::array<float,maxParameters> values{};
    bool snap=false;
};
float noteFrequency(const AudioBlock& b,float transpose,bool useBend=false) {
    const float bend=useBend&&b.inputs&&b.inputs[0]?b.inputs[0][0]*48.f:0.f;
    return std::clamp(440.f*std::exp2((b.note.midi+transpose+bend-69.f)/12.f)/48000.f,8.f/48000,.24f);
}
class SamplePlayer final : public Module {
public:
    SamplePlayer(const NodeSpec& n,SamplePtr data):Module(n),sample(std::move(data)){
        if(sample&&(!std::isfinite(sample->rate)||sample->rate<8000||sample->rate>384000||sample->mono.empty()||sample->mono.size()>maximumSampleFrames))throw std::invalid_argument("Invalid prepared sample");
    }
    void process(const AudioBlock& b) noexcept override {
        update(b);std::fill_n(b.outputs[0],b.frames,0.f);if(!sample||sample->mono.empty())return;
        const auto count=sample->mono.size();
        if(b.note.trigger){
            auto trim=[&](int i){float v=b.parameters?b.parameters[size_t(i)]:controls->values[size_t(i)].load();return std::isfinite(v)?std::clamp(v,0.f,1.f):definition.parameters[size_t(i)].initial;};
            first=size_t(trim(2)*double(count-1));last=std::max(first+1,size_t(std::ceil(trim(3)*double(count))));last=std::min(last,count);
            position=double(first);age=0;release=1;playing=true;
        }
        const bool loop=values[5]>=.5f;const double rate=sample->rate/48000.*std::exp2((b.note.midi-values[1]+values[0])/12.);
        for(int i=0;i<b.frames&&playing;++i){
            if(position>=double(last)){if(loop&&b.note.gate)position=first+std::fmod(position-first,double(last-first));else{playing=false;break;}}
            const auto index=size_t(position),next=std::min(index+1,last-1);const float fraction=float(position-index);
            float value=sample->mono[index]+fraction*(sample->mono[next]-sample->mono[index]);
            if(loop&&!b.note.gate){release=std::max(0.f,release-1.f/240);if(release==0){playing=false;break;}}
            const float edge=std::min(1.f,float((double(last)-position)/std::max(1.,rate*16)));
            const float attack=std::min(1.f,float(++age)/8.f);
            b.outputs[0][i]=value*values[4]*std::clamp(b.note.velocity,0.f,1.f)*edge*attack*release;
            position+=rate;
        }
    }
private:
    SamplePtr sample;double position=0;size_t first=0,last=0;uint64_t age=0;float release=1;bool playing=false;
};
class VariableOsc final : public Module {
public:
    explicit VariableOsc(const NodeSpec& n):Module(n){osc.Init();}
    void process(const AudioBlock& b) noexcept override {
        update(b);const float f=noteFrequency(b,values[0],true);
        if(values[3]<=1.00001f)osc.Render(f,values[2],values[1],b.outputs[0],b.frames);
        else osc.Render(f,std::min(.249f,f*values[3]),values[2],values[1],b.outputs[0],b.frames);
        for(int i=0;i<b.frames;++i)b.outputs[0][i]*=values[4];
    }
private:plaits::VariableShapeOscillator osc;
};
class Sine final : public Module {
public:
    explicit Sine(const NodeSpec& n):Module(n){osc.Init();}
    void process(const AudioBlock& b) noexcept override {
        update(b);osc.Render(noteFrequency(b,values[0],true),b.outputs[0],b.frames);
        for(int i=0;i<b.frames;++i)b.outputs[0][i]*=values[1];
    }
private:plaits::SineOscillator osc;
};
class Resonator final : public Module {
public:
    explicit Resonator(const NodeSpec& n):Module(n){resonator.Init(.015f,plaits::kMaxNumModes);}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        for(int i=0;i<b.frames;++i)input[i]=b.inputs[0][i]*values[4];
        resonator.Process(noteFrequency(b,values[0]),std::clamp(values[1]+b.inputs[1][0],0.f,.999999f),
            std::clamp(values[2]+b.inputs[2][0],0.f,1.f),std::clamp(values[3]+b.inputs[3][0],0.f,1.f),input.data(),b.outputs[0],b.frames);
    }
private:plaits::Resonator resonator;std::array<float,quantum> input{};
};
class MutableFilter final : public Module {
public:
    MutableFilter(const NodeSpec& n,int mode):Module(n),mode_(mode){filter.Init();}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        const float f=std::clamp(values[0]*std::exp2(values[2]*b.inputs[1][0])/48000.f,20.f/48000,.45f);
        filter.set_f_q<stmlib::FREQUENCY_ACCURATE>(f,values[1]);
        if(mode_==0)filter.Process<stmlib::FILTER_MODE_LOW_PASS>(b.inputs[0],b.outputs[0],b.frames);
        else if(mode_==1)filter.Process<stmlib::FILTER_MODE_BAND_PASS_NORMALIZED>(b.inputs[0],b.outputs[0],b.frames);
        else filter.Process<stmlib::FILTER_MODE_HIGH_PASS>(b.inputs[0],b.outputs[0],b.frames);
    }
private:stmlib::Svf filter;int mode_;
};
class NotchMorph final : public Module {
public:
    explicit NotchMorph(const NodeSpec& n):Module(n){filter.Init();}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        const float frequency=values[0]*std::exp2(values[2]*b.inputs[1][0]);
        filter.set_f_q<stmlib::FREQUENCY_ACCURATE>(std::clamp(frequency/48000.f,20.f/48000,.45f),values[1]);
        for(int i=0;i<b.frames;++i){
            float low=0,high=0;
            const float input=b.inputs[0][i];
            filter.Process<stmlib::FILTER_MODE_LOW_PASS,stmlib::FILTER_MODE_HIGH_PASS>(input,&low,&high);
            b.outputs[0][i]=low+(high-low)*values[3];
            b.outputs[1][i]=input-low-high; // Normalized band-pass from the same state update.
        }
    }
private:
    stmlib::Svf filter;
};

class CvPolarizer final : public Module {
public:
    explicit CvPolarizer(const NodeSpec& n):Module(n){}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        for(int i=0;i<b.frames;++i){
            const float mix=values[0]*b.inputs[0][i]+values[1]*b.inputs[1][i];
            b.outputs[0][i]=mix*(values[2]+values[3]*b.inputs[2][i])+values[4];
        }
    }
};

class Modal final : public Module {
public:
    explicit Modal(const NodeSpec& n) : Module(n) { voice.Init(); }
    void process(const AudioBlock& b) noexcept override {
        update(b);
        float f=440.f*std::exp2((b.note.midi+values[0]-69.f)/12.f)/48000.f;
        // Interpolate reads index+1 even at a zero fractional offset. The source
        // stiffness array has 65 entries, so never pass an exact index of 64.
        voice.Render(false,b.note.trigger,std::clamp(b.note.velocity,0.f,1.f),
            std::clamp(f,8.f/48000,.2f),std::clamp(values[1]+b.inputs[0][0],0.f,.999999f),
            std::clamp(values[2]+b.inputs[1][0],0.f,1.f),std::clamp(values[3]+b.inputs[2][0],0.f,1.f),
            temp.data(),b.outputs[0],b.outputs[1],b.frames);
    }
private:
    plaits::ModalVoice voice;
    std::array<float,quantum> temp{};
};
// A pitched, damped bubble mode and a short filtered impact. Keep four tails
// so a soft second strike can ring over the first.
class Droplet final : public Module {
    struct Strike { float phase=0,frequency=0,amplitude=0,contact=0,noise=0; };
    std::array<Strike,4> strikes{};
    size_t next=0;
    uint32_t random=71;
public:
    using Module::Module;
    void process(const AudioBlock& b) noexcept override {
        update(b);
        if(b.note.trigger){
            auto& hit=strikes[next++%strikes.size()];
            hit={};
            hit.frequency=noteFrequency(b,12)/values[0];
            hit.amplitude=std::clamp(b.note.velocity,0.f,1.f);
            hit.contact=1;
        }
        const float damping=std::exp(-6.907755f/(48000*values[1]));
        for(int i=0;i<b.frames;++i){
            float sample=0;
            for(auto& hit:strikes){
                if(hit.amplitude<.00001f)continue;
                random=1664525u*random+1013904223u;
                hit.noise+=.22f*(float(random>>8)/8388608.f-1-hit.noise);
                const float ring=std::sin(6.2831853f*hit.phase)*(1-hit.contact);
                sample+=hit.amplitude*(.67f*ring+values[3]*hit.contact*hit.noise);
                hit.phase+=std::min(.45f,hit.frequency*(1-values[2]*hit.contact));
                hit.phase-=std::floor(hit.phase);
                hit.contact*=.9965f;
                hit.amplitude*=damping;
            }
            b.outputs[0][i]=sample;
        }
    }
};
// The lowest mode develops into the vessel's air resonance. Upper membrane
// modes move towards short shell resonances. Rotations preserve state during
// a pitch sweep, including when the player's hand uncovers the side hole.
class SkinVessel final : public Module {
    struct Mode { float x=0,y=0; };
    std::array<Mode,6> modes{};
    float aperture=0,contact=0,noise=0;
    uint32_t seed=913;
public:
    using Module::Module;
    void process(const AudioBlock& b) noexcept override {
        update(b);
        const float body=values[0],damp=values[2],hard=values[5];
        // Position describes this hit. Sample its CV at contact, before knob smoothing.
        const float position=b.note.trigger && b.parameters?b.parameters[1]:values[1];
        const float velocity=std::clamp(b.note.velocity,0.f,1.f);
        if(b.note.trigger)aperture=0;
        const float openTarget=b.note.gate?0.f:values[3];
        aperture+=(openTarget-aperture)*(-std::expm1(-b.frames/(48.f*values[4])));
        const float base=noteFrequency(b,0);
        // Ratios of the first circular membrane modes; the vessel's upper
        // ratios and loss times are voicing choices for a hollow ceramic tap.
        const float head[]={1,1.593f,2.135f,2.295f,2.653f,2.918f};
        const float pot[]={.59f*std::sqrt(1+2.9f*aperture),8.8f,4.25f,11.7f,14.1f,17.35f};
        const float headDrive[]={1-.79f*position,.65f*position,.47f*position*position,
            .32f*std::abs(1-2.2f*position),.32f*position,.25f*position*position};
        const float palm=1-position;
        const float potDrive[]={.045f+1.14f*palm*palm,.045f+1.32f*position*position,
            .23f*position,.39f*position,.21f*position,.10f*position};
        const float headTail[]={1.24f,1.55f,1.1f,.80f,.62f,.40f};
        // Trapping air gives a bass thud. Lifting the palm vents it further.
        // A finger tap excites the separate, longer-lived upper shell mode.
        const float potTail[]={.49f-.15f*aperture,.57f,.14f,.22f,.13f,.08f};
        std::array<float,6> cosine,sine;
        for(size_t k=0;k<modes.size();++k){
            const float frequency=base*(head[k]+body*(pot[k]-head[k]));
            const float decay=(headTail[k]+body*(potTail[k]-headTail[k]))/(1+(2.3f+body)*damp);
            const float radius=std::exp(-6.907755f/(48000*decay));
            const float angle=6.2831853f*std::min(frequency,.45f);
            cosine[k]=radius*std::cos(angle);
            sine[k]=radius*std::sin(angle);
            if(b.note.trigger && frequency<.45f){
                const float brightness=k==0?1.f:(.22f+.78f*hard)*(.4f+.6f*velocity);
                modes[k].y+=velocity*brightness*(headDrive[k]+body*(potDrive[k]-headDrive[k]));
            }
        }
        if(b.note.trigger)contact=velocity*(.04f+.22f*hard)*(.35f+.65f*position);
        for(int i=0;i<b.frames;++i){
            float out=0;
            for(size_t k=0;k<modes.size();++k){
                auto& m=modes[k];const float x=cosine[k]*m.x+sine[k]*m.y;
                m.y=cosine[k]*m.y-sine[k]*m.x;m.x=x;out+=x;
            }
            if(contact>1e-6f){
                seed=seed*1664525u+1013904223u;
                noise+=(.16f+.49f*hard)*(float(seed>>8)/8388608.f-1-noise);
                out+=noise*contact;contact*=.994f;
            }
            b.outputs[0][i]=.58f*out;
        }
        for(auto& m:modes)if(std::abs(m.x)+std::abs(m.y)<1e-15f)m={};
    }
};
class HandDrum final : public Module {
public:
    HandDrum(const NodeSpec& n,const SampleBank& samples,int voice)
        :Module(n),head(n.type=="drum.pakhawaj",n.id,samples,voice){}
    void process(const AudioBlock& b) noexcept override {update(b);head.render(b,values.data());}
private:
    handdrum::Head head;
};
class Drum final : public Module {
public:
    explicit Drum(const NodeSpec& n) : Module(n) { drum.Init(); }
    void process(const AudioBlock& b) noexcept override {
        update(b);
        float f=440.f*std::exp2((b.note.midi+values[0]-69.f)/12.f)/48000.f;
        drum.Render(false,b.note.trigger,std::clamp(b.note.velocity,0.f,1.f),
            std::clamp(f,8.f/48000,.2f),values[1],values[2],values[3],values[4],b.outputs[0],b.frames);
    }
private:
    plaits::AnalogBassDrum drum;
};
class Env final : public Module {
public:
    explicit Env(const NodeSpec& n) : Module(n), full(n.type=="spectral.ahdsfr") {}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        partials::EnvelopeParams p;
        if (full) {
            p.attack=values[0];p.hold=values[1];p.decay=values[2];p.sustain=values[3];
            p.fade=values[4];p.release=values[5];p.attackCurve=values[6];
            p.decayCurve=values[7];p.releaseCurve=values[8];
        } else { p.attack=values[0];p.decay=values[1];p.sustain=values[2];p.release=values[3]; }
        if (b.note.trigger) env.start(p); else env.updateParams(p);
        if (!b.note.gate && (gate || b.note.trigger)) env.noteOff();
        gate=b.note.gate;
        for (int i=0;i<b.frames;++i) b.outputs[0][i]=env.advance(1.f/48000);
    }
private:
    partials::Envelope env;
    bool full,gate=false;
};
class Filter final : public Module {
public:
    Filter(const NodeSpec& n, int mode) : Module(n), fx(partials::makeEffect("filter")) {
        fx->prepare(48000,{{"type",float(mode)}});
    }
    void process(const AudioBlock& b) noexcept override {
        update(b);
        for (int i=0;i<b.frames;++i) b.outputs[0][i]=right[i]=b.inputs[0][i];
        const float cutoff=std::clamp(values[0]*std::exp2(values[3]*b.inputs[1][0]),20.f,20480.f);
        const float c[]={cutoff,values[1],values[2],values[4],values[5],0};
        fx->updateControls(c);
        fx->process(b.outputs[0],right.data(),b.frames);
    }
private:
    std::unique_ptr<partials::Effect> fx;
    std::array<float,quantum> right{};
};
// Keep the largest absolute sample between UI polls, including a single clipped transient.
void meterMix(Controls& c,const float* left,const float* right,int frames) noexcept {
    for(int ch=0;ch<(right?2:1);++ch){
        const auto* signal=ch?right:left;float peak=0;
        for(int i=0;i<frames;++i)peak=std::max(peak,std::abs(signal[i]));
        if(peak>=1.f)c.meters[size_t(ch+2)].store(1,std::memory_order_relaxed);
        auto& value=c.meters[size_t(ch)];
        float prev=value.load(std::memory_order_relaxed);
        while(peak>prev&&!value.compare_exchange_weak(prev,peak,std::memory_order_relaxed)){}
    }
}
// Independent mixer trims ride the existing (possibly modulated) gains.
class MixerTrim {
public:
    MixerTrim(const NodeSpec& n,Controls& c):current(n.inputTrims){
        for(size_t i=0;i<2;++i)c.inputTrims[i]=current[i];
    }
    void process(const AudioBlock& block,Controls& c,float a,float b,bool stereo) noexcept {
        const float targetA=c.inputTrims[0].load(std::memory_order_relaxed),targetB=c.inputTrims[1].load(std::memory_order_relaxed);
        if(targetA==current[0] && targetB==current[1]){
            const float x=a*targetA,y=b*targetB;
            auto sum=[&](float* out,const float* left,const float* right){
                for(int i=0;i<block.frames;++i)out[i]=left[i]*x+right[i]*y;
            };
            sum(block.outputs[0],block.inputs[0],block.inputs[1]);
            if(stereo)sum(block.outputsRight[0],block.inputsRight[0],block.inputsRight[1]);
            meterMix(c,block.outputs[0],stereo?block.outputsRight[0]:nullptr,block.frames);
            return;
        }
        const float da=(targetA-current[0])/block.frames,db=(targetB-current[1])/block.frames;
        for(int i=0;i<block.frames;++i){
            current[0]+=da;current[1]+=db;
            float x=current[0]*a,y=current[1]*b;
            block.outputs[0][i]=block.inputs[0][i]*x+block.inputs[1][i]*y;
            if(stereo)block.outputsRight[0][i]=block.inputsRight[0][i]*x+block.inputsRight[1][i]*y;
        }
        current={targetA,targetB};
        meterMix(c,block.outputs[0],stereo?block.outputsRight[0]:nullptr,block.frames);
    }
private:
    std::array<float,2> current;
};
class Utility final : public Module {
public:
    Utility(const NodeSpec& n,int kind):Module(n),kind_(kind),trim(n,*controls){}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        if(kind_==2){trim.process(b,*controls,values[0],values[1],false);return;}
        for(int i=0;i<b.frames;++i)b.outputs[0][i]=kind_==0?b.inputs[0][i]:b.inputs[0][i]*b.inputs[1][i];
    }
private: int kind_; MixerTrim trim;
};
class StereoUtility final:public Module {
public:
    StereoUtility(const NodeSpec& n,int kind):Module(n),kind_(kind),trim(n,*controls){}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        if(kind_==2){trim.process(b,*controls,values[0],values[1],true);return;}
        for(int i=0;i<b.frames;++i){
            if(kind_==0)b.outputs[0][i]=.5f*(b.inputs[0][i]+b.inputsRight[0][i]);
            else{b.outputs[0][i]=b.inputs[0][i];b.outputsRight[0][i]=b.inputs[1][i];}
        }
    }
private:int kind_; MixerTrim trim;
};
class Lfo final:public Module {
public:
    explicit Lfo(const NodeSpec& n):Module(n){}
    double* freeLfoPhase() noexcept override {return &freePhase;}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        if(values[3]<.5f)noteOrigin=0;
        else if(b.note.trigger)noteOrigin=freePhase;
        double phase=freePhase-noteOrigin;
        if(phase<0)phase+=1;
        for(int i=0;i<b.frames;++i){
            const int shape=int(values[2]);
            const float v=shape==0?float(std::sin(6.283185307179586*phase)):shape==1?float(1-4*std::abs(phase-.5)):shape==2?float(2*phase-1):phase<.5?1.f:-1.f;
            b.outputs[0][i]=v*values[1];phase+=values[0]/48000.;phase-=std::floor(phase);
        }
        freePhase=phase+noteOrigin;freePhase-=std::floor(freePhase);
        controls->lfoPhase.store(float(phase),std::memory_order_relaxed);
        controls->lfoRate.store(values[0],std::memory_order_relaxed);
        controls->lfoOutput.store(b.outputs[0][b.frames-1],std::memory_order_relaxed);
    }
private:double freePhase=0,noteOrigin=0;
};
}
Registry moduleRegistry(const SampleBank& samples,const SpectralBank& spectral) {
    Registry r;
    for (const auto& p : panels()) {
        ModuleType type;type.id=p.type;
        const auto id=p.type;
        type.outputs={{"out", p.family=="envelope"||p.family=="modulator"?SignalType::Control:SignalType::Audio}};
        for(const auto& parameter:p.parameters)type.parameters.push_back(parameter.id);
        if(id=="spectral.engine"){
            type.outputs={{"out",SignalType::Audio,false,2}};
            for(const auto* name:{"lfo1","lfo2","lfo3","lfo4","lfo5","mainenv","amp1","amp2","amp3","amp4","cut1","cut2","cut3","cut4","mod1","mod2","mod3"})type.outputs.push_back({name,SignalType::Control});
        }
        if(id=="utility.downmix")type.inputs={{"in",SignalType::Audio,false,2}};
        if(id=="utility.stereo"){type.inputs={{"left",SignalType::Audio,false},{"right",SignalType::Audio,false}};type.outputs={{"out",SignalType::Audio,false,2}};}
        if(id=="utility.stereo_mix"){type.inputs={{"a",SignalType::Audio,false,2},{"b",SignalType::Audio,false,2}};type.outputs={{"out",SignalType::Audio,false,2}};}
        if (id=="modal.voice") type.outputs.push_back({"exciter",SignalType::Audio});
        if (id=="modal.resonator") type.inputs={{"in",SignalType::Audio,false}};
        if(id=="modal.voice" || id=="modal.resonator")
            for(const auto* cv:{"mat","bright","decay"})type.inputs.push_back({cv,SignalType::Control});
        if (p.family=="filter") type.inputs={{"in",SignalType::Audio,false},{"mod",SignalType::Control,false}};
        if(id=="filter.morph")type.outputs.push_back({"band",SignalType::Audio});
        if(id=="mod.polarizer")type.inputs={{"a",SignalType::Control},{"b",SignalType::Control},{"gain",SignalType::Control}};
        if (id=="utility.vca") type.inputs={{"in",SignalType::Audio,false},{"gain",SignalType::Control,false}};
        if (id=="utility.mix") type.inputs={{"a",SignalType::Audio,false},{"b",SignalType::Audio,false}};
        if(isAnalog(id))analogPorts(id,type);
        if(id=="osc.variable"||id=="osc.sine")type.inputs.push_back({"bend",SignalType::Control,false});
        if(p.family=="source"||p.family=="envelope"||p.family=="engine"||p.family=="resonator"||id=="mod.lfo")type.inputs.push_back({"notes",SignalType::Event,false});
        if(id=="seq.chord_arp"){type.inputs={{"chord",SignalType::Event}};type.outputs={{"notes",SignalType::Event}};}
        if(isSequencer(id))type.outputs={{"notes",SignalType::Event}};
        if(id=="seq.pattern"){type.outputs.push_back({"cv1",SignalType::Control});type.outputs.push_back({"cv2",SignalType::Control});}
        if(id=="seq.performance"){type.outputs.clear();for(int t=1;t<=4;++t){const auto prefix="t"+std::to_string(t)+"_";type.outputs.push_back({prefix+"notes",SignalType::Event});for(const char* name:{"gate","bend","cv"})type.outputs.push_back({prefix+name,SignalType::Control});}type.outputs.push_back({"all_notes",SignalType::Event});}
        if(id=="seq.memory")type.outputs={{"notes",SignalType::Event},{"gate",SignalType::Control},{"pitch",SignalType::Control},{"accent",SignalType::Control}};
        if(isReferenceSequencer(id))referenceSequencerPorts(id,type);
        if(id=="sample.grain")grainSamplerPorts(type);
        if(id=="drum.machine")type.outputs={{"out",SignalType::Audio,false,2}};
        type.create=[id,assets=(id=="drum.machine"||id=="sample.player"||id=="sample.grain"||handdrum::isHandDrum(id))?samples:SampleBank{},engines=id=="spectral.engine"?spectral:SpectralBank{}](const NodeSpec& n,const PrepareContext& c)->std::unique_ptr<PreparedModule> {
            if(c.sampleRate!=48000 || c.maximumBlock>quantum) throw std::invalid_argument("Module requires 48 kHz / <=24 frame blocks");
            if(id=="seq.memory")return std::make_unique<MemorySequence>(n);
            if(id=="drum.machine")return makeDrumMachine(n,assets);
            if(isAnalog(id))return makeAnalog(n,c);
            if(id=="seq.chord_arp")return std::make_unique<ChordArp>(n);
            if(isSequencer(id))return makeSequencer(n);
            if(isReferenceSequencer(id))return makeReferenceSequencer(n);
            if(id=="seq.performance")return makePerformance(n);
            if(id=="sample.player"){auto it=assets.find(n.id);return std::make_unique<SamplePlayer>(n,it==assets.end()?SamplePtr{}:it->second);}
            if(id=="sample.grain"){auto it=assets.find(n.id);return makeGrainSampler(n,it==assets.end()?SamplePtr{}:it->second,c.voice);}
            if(id=="spectral.engine"){auto it=engines.find(n.id);return makeSpectral(n,it==engines.end()?SpectralPtr{}:it->second);}
            if(id=="mod.polarizer")return std::make_unique<CvPolarizer>(n);
            if(id=="filter.morph")return std::make_unique<NotchMorph>(n);
            if(id=="mod.lfo")return std::make_unique<Lfo>(n);
            if(id=="utility.downmix")return std::make_unique<StereoUtility>(n,0);
            if(id=="utility.stereo")return std::make_unique<StereoUtility>(n,1);
            if(id=="utility.stereo_mix")return std::make_unique<StereoUtility>(n,2);
            if(id=="modal.voice")return std::make_unique<Modal>(n);
            if(id=="modal.resonator")return std::make_unique<Resonator>(n);
            if(id=="osc.variable")return std::make_unique<VariableOsc>(n);
            if(id=="osc.sine")return std::make_unique<Sine>(n);
            const char* miIds[]={"mutable.lowpass","mutable.bandpass","mutable.highpass"};
            for(int i=0;i<3;++i)if(id==miIds[i])return std::make_unique<MutableFilter>(n,i);
            if(handdrum::isHandDrum(id))return std::make_unique<HandDrum>(n,assets,c.voice);
            if(id=="drum.skin_vessel")return std::make_unique<SkinVessel>(n);
            if(id=="drum.droplet")return std::make_unique<Droplet>(n);
            if(id=="drum.analog")return std::make_unique<Drum>(n);
            if(id=="spectral.ahdsfr" || id=="spectral.adsr")return std::make_unique<Env>(n);
            if(id=="filter.bypass")return std::make_unique<Utility>(n,0);
            if(id=="utility.vca")return std::make_unique<Utility>(n,1);
            if(id=="utility.mix")return std::make_unique<Utility>(n,2);
            const char* ids[]={"spectral.lowpass","spectral.highpass","spectral.bandpass","spectral.notch"};
            for(int i=0;i<4;++i)if(id==ids[i])return std::make_unique<Filter>(n,i);
            throw std::invalid_argument("No factory for module");
        };
        r.push_back(std::move(type));
    }
    return r;
}
} // namespace optisynth
