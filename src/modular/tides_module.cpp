#include "tides_module.h"
#include "firmware_host.h"
#include "stmlib/dsp/units.h"
#include "tides2/cv_reader_channel.h"
#include "tides2/poly_slope_generator.h"
#include "tides2/ramp/ramp_extractor.h"

namespace optisynth::estuary {
Panel definition() {
    return {"mod.poly_slope","Tidal modulator","Four related envelopes, oscillators or clocked modulation signals","modulator",{
        {"frequency","Frequency","st",-48,48,0}, {"shape","Shape","",0,1,.5f},
        {"slope","Slope","",0,1,.5f}, {"smoothness","Smoothness","",0,1,.5f},
        {"shift","Shift / Level","",0,1,.5f}, {"fm_amt","FM / Fine","",-1,1,0},
        {"shape_amt","Shape CV","",-1,1,0}, {"slope_amt","Slope CV","",-1,1,0},
        {"smooth_amt","Smooth CV","",-1,1,0}, {"shift_amt","Shift CV","",-1,1,0},
        {"range","Range","",0,2,2,false,1,{"Slow","Rhythm","Audio"}},
        {"output","Outputs","",0,3,0,false,1,{"Shapes","Amplitudes","Times","Frequencies"}},
        {"mode","Cycle","",0,2,1,false,1,{"Attack / Decay","Cycling","Attack / Release"}}}};
}

void ports(ModuleType& type) {
    type.inputs.clear();
    for(const char* id:{"trig","clock","v_oct","fm","shape","slope","smooth","shift"})
        type.inputs.push_back({id,SignalType::Control});
    // These two hardware sockets also accept oscillator signals for audio-rate FM and PLL tracking.
    type.inputs.push_back({"clk_audio",SignalType::Audio});
    type.inputs.push_back({"fm_audio",SignalType::Audio});
    type.outputs.clear();
    for(int i=1;i<=4;++i)type.outputs.push_back({"out"+std::to_string(i),SignalType::Audio});
    for(int i=1;i<=4;++i)type.outputs.push_back({"cv"+std::to_string(i),SignalType::Control});
}

namespace {
enum ParameterIndex { Frequency,Shape,Slope,Smooth,Shift,FmAmount,ShapeAmount,SlopeAmount,SmoothAmount,ShiftAmount,Range,Output,Mode };
enum InputIndex { Trigger,Clock,Pitch,Fm,ShapeCV,SlopeCV,SmoothCV,ShiftCV,AudioClock,AudioFm,InputCount };
constexpr int block=8;
constexpr float rate=62500.f;
constexpr float roots[]={.125f,2.f,130.81f};
constexpr tides::Ratio ratios[]={{.0625f,16},{.125f,8},{.1666666f,6},{.25f,4},{.3333333f,3},{.5f,2},
    {.6666666f,3},{.75f,4},{.8f,5},{1,1},{1,1},{1.25f,4},{1.3333333f,3},{1.5f,2},{2,1},{3,1},{4,1},{6,1},{8,1},{16,1}};
constexpr float shapeCurve[]={0,.26f,.34f,.42f,.5f,.58f,.66f,.74f,1,1};

float centerDetent(float x) {
    if(x<.49f)return x*1.02040816f;
    return x>.51f?(x-.02f)*1.02040816f:.5f;
}

struct Firmware {
    tides::PolySlopeGenerator generator;
    tides::RampExtractor clock;
    tides::CvReaderChannel adc[6];
    stmlib::HysteresisQuantizer2 ratio;
};

class Module final : public AudioModule {
public:
    explicit Module(const NodeSpec& node):spec(panel(node.type)),dsp(firmware::makeZeroed<Firmware>()) {
        for(size_t i=0;i<spec.parameters.size();++i)controls->values[i]=spec.parameters[i].initial;
        for(const auto& setting:node.parameters){
            auto it=std::find_if(spec.parameters.begin(),spec.parameters.end(),[&](const auto& p){return p.id==setting.first;});
            if(it==spec.parameters.end() || !std::isfinite(setting.second) || setting.second<it->minimum || setting.second>it->maximum)
                throw std::invalid_argument("Invalid tidal modulator parameter: "+setting.first);
            controls->values[size_t(it-spec.parameters.begin())]=setting.second;
        }
        dsp->generator.Init();
        dsp->clock.Init(rate,40/rate);
        dsp->ratio.Init(20,.05f,false);
        for(auto& channel:dsp->adc)channel.Init();
    }

    void patched(const std::vector<int>& ports) override {
        for(size_t i=0;i<connected.size();++i)connected[i]=i<ports.size() && ports[i]!=0;
    }

    void process(const AudioBlock& b) noexcept override {
        for(int i=0;i<b.frames;++i){
            phase+=625;
            while(phase>=480){
                phase-=480;
                if(!(cursor&1)){
                    for(int g=0;g<2;++g){
                        const float level=input(b,g,i);
                        flags[g]=stmlib::ExtractGateFlags(flags[g],level>((flags[g]&stmlib::GATE_FLAG_HIGH)?.1f:.2f));
                        gates[g][cursor]=flags[g];
                    }
                }else{
                    for(int g=0;g<2;++g)gates[g][cursor]=flags[g]&stmlib::GATE_FLAG_HIGH;
                }
                previous=current;
                current=buffer[cursor];
                if(++cursor==block){
                    renderBlock(b,i);
                    cursor=0;
                }
            }
            const float fraction=float(phase)/480.f;
            for(size_t c=0;c<4;++c){
                const float v=(previous[c]+fraction*(current[c]-previous[c]))*.2f;
                b.outputs[c][i]=b.outputs[4+c][i]=v;
            }
        }
    }
private:
    float input(const AudioBlock& b,int port,int sample) const {
        if(port==Clock && connected[AudioClock])port=AudioClock;
        if(port==Fm && connected[AudioFm])port=AudioFm;
        return connected[size_t(port)]?b.inputs[port][sample]:0.f;
    }
    void renderBlock(const AudioBlock& b,int sample) {
        auto param=[&](int k){
            const auto& p=spec.parameters[size_t(k)];
            const float v=b.parameters?b.parameters[k]:controls->values[size_t(k)].load(std::memory_order_relaxed);
            return std::isfinite(v)?std::clamp(v,p.minimum,p.maximum):p.initial;
        };
        // A rack unit is 5 V. Reconstruct the board ADC before applying factory calibration.
        const float pitchAdc=std::clamp(.428f-input(b,Pitch,sample),-1.f,1.f);
        const float pitch=dsp->adc[0].Process<true,false>(centerDetent(param(Frequency)/96+.5f),96,-48,.003f,pitchAdc,-60,25.68f,.2f,1,-96,96);
        note+=(pitch-note)*.2f;
        const float fmAdc=std::clamp(-input(b,Fm,sample)*.625f,-1.f,1.f);
        float fm=dsp->adc[1].Process<false,true>(0,0,0,.003f,fmAdc,-96,0,.3f,(param(FmAmount)+1)*.5f,-96,96);
        if(!connected[Fm]&&!connected[AudioFm])fm=2*dsp->adc[1].attenuverter_lp()-1;
        const float semitones=std::clamp(note+fm,-128.f,127.f);
        float control[4];
        for(int j=0;j<4;++j){
            float pot=param(Shape+j);
            if(j==0)pot=stmlib::Interpolate(shapeCurve,pot,8);
            if(j==3)pot=centerDetent(pot);
            const float cv=std::clamp(-input(b,ShapeCV+j,sample)*.625f,-1.f,1.f);
            control[j]=dsp->adc[j+2].Process<true,true>(pot,1,0,.003f,cv,-1,0,.1f,(param(ShapeAmount+j)+1)*.5f,0,1);
        }
        const int range=int(std::round(param(Range)));
        const auto mode=tides::RampMode(std::lround(param(Mode)));
        const auto output=tides::OutputMode(std::lround(param(Output)));
        const bool audio=range==2;
        const int stride=output>=tides::OUTPUT_MODE_SLOPE_PHASE?2:1;
        const int frames=block/stride;
        stmlib::GateFlags trigger[block]{},clock[block]{};
        for(int j=0;j<frames;++j){
            trigger[j]=gates[Trigger][j*stride];
            clock[j]=gates[Clock][j*stride];
        }
        float ramp[block]{};
        float frequency;
        const bool clockPatched=connected[Clock]||connected[AudioClock];
        if(clockPatched){
            if(!clockActive){
                dsp->clock.Reset();
                // An already-high cable has no measured period on the first sample.
                // The firmware PLL divides by that period on a rising edge.
                clock[0]&=stmlib::GATE_FLAG_HIGH;
            }
            frequency=dsp->clock.Process(audio,audio&&mode==tides::RAMP_MODE_AR,dsp->ratio.Lookup(ratios,.5f+semitones*.0105f),clock,ramp,size_t(frames));
        }else{
            frequency=roots[range]/rate*stmlib::SemitonesToRatio(semitones)*stride;
        }
        clockActive=clockPatched;
        if(output!=lastOutput)dsp->generator.Reset();
        lastOutput=output;
        tides::PolySlopeGenerator::OutputSample out[block];
        dsp->generator.Render(mode,output,audio?tides::RANGE_AUDIO:tides::RANGE_CONTROL,frequency,
            control[1],control[0],control[2],control[3],trigger,clockPatched&&!connected[Trigger]?ramp:nullptr,out,size_t(frames));
        for(int i=0;i<block;++i)std::copy_n(out[i/stride].channel,4,buffer[i].begin());
    }
    const Panel& spec;
    firmware::Zeroed<Firmware> dsp;
    std::array<bool,InputCount> connected{};
    stmlib::GateFlags flags[2]{},gates[2][block]{};
    std::array<float,4> buffer[block]{},previous{},current{};
    int cursor=0,phase=0,lastOutput=-1;
    bool clockActive=false;
    float note=0;
};
}
std::unique_ptr<AudioModule> make(const NodeSpec& node){return std::make_unique<Module>(node);}
}
