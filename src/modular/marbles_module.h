#pragma once
// Agate (request 268): the open Marbles random sampler firmware (MIT, pichenettes/eurorack f4cfa76) in the
// rack. The t and X/Y generators, the CV reader channels, the note filter and the self-patching detector
// run unchanged at the firmware's 32 kHz in 5-frame blocks; this host replaces the hardware: ADCs, DAC,
// clock and gate GPIO, the random number peripheral, buttons and flash settings. Process() below follows
// marbles.cc Process() line by line. See docs/research/modules/WARPS_MARBLES_TIDES.md.
#include "runtime.h"
#include "marbles/clock_self_patching_detector.h"
#include "marbles/cv_reader_channel.h"
#include "marbles/io_buffer.h"
#include "marbles/note_filter.h"
#include "marbles/random/random_generator.h"
#include "marbles/random/random_stream.h"
#include "marbles/random/t_generator.h"
#include "marbles/random/x_y_generator.h"
#include "stmlib/dsp/hysteresis_quantizer.h"
#include "stmlib/utils/gate_flags.h"

#include <array>
#include <memory>
#include <random>

namespace marbles {
#include "marbles/preset_scales.inc"
}

namespace optisynth::marbles_host {

// Copied unchanged from marbles/drivers/adc.h and marbles/settings.h, which also hold hardware and flash
// code and are not vendored.
enum AdcParameter {
  ADC_CHANNEL_DEJA_VU_AMOUNT,
  ADC_CHANNEL_DEJA_VU_LENGTH,
  ADC_CHANNEL_X_SPREAD_2 = ADC_CHANNEL_DEJA_VU_LENGTH,
  ADC_CHANNEL_T_RATE,
  ADC_CHANNEL_T_BIAS,
  ADC_CHANNEL_T_JITTER,
  ADC_CHANNEL_X_SPREAD,
  ADC_CHANNEL_X_BIAS,
  ADC_CHANNEL_X_STEPS,
  ADC_CHANNEL_LAST
};
enum AdcGroup { ADC_GROUP_POT = 0, ADC_GROUP_CV = ADC_CHANNEL_LAST };
enum DejaVuState { DEJA_VU_OFF, DEJA_VU_ON, DEJA_VU_LOCKED };
constexpr int kNumScales = 6;

inline Panel definition(){
    return {"mod.random_sampler","Random sampler","Random sampler: jittery clocks and random gates, and random voltages shaped by spread, bias and steps into smooth curves or scale notes, with deja vu loops, from the open Marbles design","modulator",{
        {"rate","Rate","",0,1,.5f},
        {"t_bias","t Bias","",0,1,.5f},
        {"jitter","Jitter","",0,1,0},
        {"deja_vu","Deja vu","",0,1,0},
        {"length","Length","",0,1,.5f},
        {"spread","Spread","",0,1,.5f},
        {"x_bias","X Bias","",0,1,.5f},
        {"steps","Steps","",0,1,.5f},
        {"t_model","t Mode","",0,5,0,false,1,{"Coin toss","Ratios","Alternating","Independent coin tosses","Divider","Three states"}},
        {"t_range","t Range","",0,2,1,false,1,{"Quarter speed","Normal","Four times"}},
        {"t_deja_vu","t Deja vu","",0,2,0,false,1,{"Off","On","Locked"}},
        {"x_deja_vu","X Deja vu","",0,2,0,false,1,{"Off","On","Locked"}},
        {"x_mode","X Channels","",0,2,0,false,1,{"Identical","Bump","Tilt"}},
        {"x_range","X Range","",0,2,2,false,1,{"0 to +2 V","0 to +5 V","-5 to +5 V"}},
        {"x_external","X External","",0,1,0,false,1,{"Off","Spread CV"}},
        {"scale","Scale","",0,5,0,false,1,{"Major","Minor","Pentatonic","Pelog","Raag Bhairav That","Raag Shri"}},
        {"gate_length","Gate length","",0,1,.5f},
        {"gate_random","Gate length random","",0,1,0},
        {"y_rate","Y Rate","",0,1,.5f},
        {"y_spread","Y Spread","",0,1,.5f},
        {"y_bias","Y Bias","",0,1,.5f},
        {"y_steps","Y Steps","",0,1,0},
        {"reset_mode","Reset inputs","",0,1,0,false,1,{"Off","Jitter and Steps CV reset"}}}};
}

enum Input { TClock,XClock,RateCv,TBiasCv,JitterCv,DejaVuCv,SpreadCv,XBiasCv,StepsCv,Inputs };
enum Output { T1,T2,T3,X1,X2,X3,Y,Outputs };
inline void ports(ModuleType& t){
    t.inputs={{"t_clock",SignalType::Control},{"x_clock",SignalType::Control},{"rate",SignalType::Control},
              {"t_bias",SignalType::Control},{"jitter",SignalType::Control},{"deja_vu",SignalType::Control},
              {"spread",SignalType::Control},{"x_bias",SignalType::Control},{"steps",SignalType::Control}};
    t.outputs={{"t1",SignalType::Control},{"t2",SignalType::Control},{"t3",SignalType::Control},
               {"x1",SignalType::Control},{"x2",SignalType::Control},{"x3",SignalType::Control},{"y",SignalType::Control}};
}

// marbles.cc: deja vu loop lengths and Y divider ratios, copied unchanged.
inline const int kLoopLength[]={
    1,
    2,2,2,2,2,2,2,2,2,2,2,
    3,3,3,3,3,3,3,3,3,3,3,
    4,4,4,4,4,4,4,4,4,4,4,4,
    5,5,5,5,
    6,6,6,6,6,6,6,6,6,6,6,6,
    7,7,
    8,8,8,8,8,8,8,8,8,
    10,10,10,
    12,12,12,12,12,12,12,
    14,14,
    16};
inline const marbles::Ratio kYDividerRatios[]={{1,64},{1,48},{1,32},{1,24},{1,16},{1,12},{1,8},{1,6},{1,4},{1,3},{1,2},{1,1}};

class Module final : public AudioModule {
public:
    explicit Module(const NodeSpec& n,uint32_t seed=0):spec(panel(n.type)),state(std::make_unique<Firmware>()){
        for(size_t i=0;i<spec.parameters.size();++i){
            const auto& p=spec.parameters[i];float v=p.initial;
            for(const auto& kv:n.parameters)if(kv.first==p.id)v=kv.second;
            controls->values[i]=std::clamp(v,p.minimum,p.maximum);
        }
        // The hardware's random number peripheral: a per-instance generator, seeded here (off the audio thread).
        rng.seed(seed?seed:std::random_device{}());
        state->init();
    }
    void patched(const std::vector<int>& ports) override{for(size_t i=0;i<connected.size();++i)connected[i]=i<ports.size()&&ports[i]!=0;}
    void process(const AudioBlock& b) noexcept override{
        modulated=b.parameters;
        for(int i=0;i<b.frames;++i){
            // Clock inputs: Schmitt trigger at about 1 V rising, 0.5 V falling (rack 1.0 = 5 V).
            for(int c=0;c<2;++c){
                const float v=connected[size_t(c)]?b.inputs[c][i]:0.f;
                high[c]=high[c]?v>.1f:v>.2f;
            }
            // The ADC converts continuously; the firmware reads the latest values once per block.
            for(int c=RateCv;c<Inputs;++c)cv[c]=connected[size_t(c)]?b.inputs[c][i]:0.f;
            // 48 kHz to 32 kHz: two firmware frames for every three rack samples.
            phase+=2;
            if(phase>=3){phase-=3;frame();}
            for(int o=0;o<Outputs;++o)b.outputs[o][i]=held[o];
        }
    }
    // For tests: the firmware's last parameter reading.
    float parameter(int adcChannel) const {return state->parameters[adcChannel];}
private:
    enum P { Rate,TBias,Jitter,DejaVu,Length,Spread,XBias,Steps,TModel,TRange,TDejaVu,XDejaVu,XMode,XRange,XExternal,Scale,
             GateLength,GateRandom,YRate,YSpread,YBias,YSteps,ResetMode };
    static constexpr int kBlock=int(marbles::kBlockSize),kGateDelay=2;
    struct Firmware {
        marbles::ClockSelfPatchingDetector selfPatching[marbles::kNumGateOutputs];
        marbles::CvReaderChannel channel[ADC_CHANNEL_LAST];
        float cvScale[ADC_CHANNEL_LAST],cvOffset[ADC_CHANNEL_LAST],attenuverter[ADC_CHANNEL_LAST];
        stmlib::HysteresisQuantizer2 dejaVuLength;
        marbles::NoteFilter noteFilter;
        marbles::RandomGenerator randomGenerator;
        marbles::RandomStream randomStream;
        marbles::TGenerator t;
        marbles::XYGenerator xy;
        marbles::IOBuffer::Block block{};
        float parameters[ADC_CHANNEL_LAST]{};
        stmlib::GateFlags hiddenGates[ADC_CHANNEL_LAST]{};
        float rampBuffer[marbles::kBlockSize*4]{};
        bool gates[marbles::kBlockSize*2]{};
        float voltages[marbles::kBlockSize*4]{};
        marbles::Ramps ramps{};
        marbles::GroupSettings x{},y{};
        bool gateDelayTail[marbles::kNumGateOutputs][kGateDelay]{};
        void init(){
            // settings.cc factory calibration: CV = raw x -2 + 1, except Rate: raw x -120 + 60 semitones.
            for(size_t i=0;i<size_t(ADC_CHANNEL_LAST);++i){cvScale[i]=-2.f;cvOffset[i]=1.f;}
            cvScale[ADC_CHANNEL_T_RATE]=-120.f;cvOffset[ADC_CHANNEL_T_RATE]=60.f;
            // CvReader::Init: channel settings and the virtual attenuverters.
            static const marbles::CvReaderChannel::Settings settings[]={
                {0.05f,1.0f,0.0f,0.01f,0.0f,1.0f,0.00f},{0.05f,1.0f,0.0f,0.01f,0.0f,1.0f,0.00f},
                {0.2f,120.0f,-60.0f,0.01f,-120.0f,120.0f,0.001f},{0.05f,1.05f,-0.025f,0.01f,0.0f,1.0f,0.00f},
                {0.05f,1.0f,0.0f,0.01f,0.0f,1.0f,0.00f},{0.1f,1.0f,0.0f,0.01f,0.0f,1.0f,0.01f},
                {0.1f,1.0f,0.0f,0.01f,0.0f,1.0f,0.02f},{0.05f,1.0f,0.0f,0.01f,0.0f,1.0f,0.02f}};
            for(size_t i=0;i<size_t(ADC_CHANNEL_LAST);++i){channel[i].Init(&cvScale[i],&cvOffset[i],settings[i]);attenuverter[i]=1.f;}
            attenuverter[ADC_CHANNEL_DEJA_VU_LENGTH]=0.5f;
            for(int i:{ADC_CHANNEL_DEJA_VU_AMOUNT,ADC_CHANNEL_T_BIAS,ADC_CHANNEL_T_JITTER,ADC_CHANNEL_X_SPREAD,ADC_CHANNEL_X_BIAS,ADC_CHANNEL_X_STEPS})attenuverter[i]=1.01f;
            // marbles.cc Init().
            noteFilter.Init();
            dejaVuLength.Init(int(sizeof(kLoopLength)/sizeof(int)),0.25f,false);
            randomGenerator.Init(1);
            randomStream.Init(&randomGenerator);
            t.Init(&randomStream,32000.f);
            xy.Init(&randomStream,32000.f);
            for(int i=0;i<kNumScales;++i)xy.LoadScale(i,marbles::preset_scales[i]);
            for(size_t i=0;i<marbles::kNumGateOutputs;++i)selfPatching[i].Init(i);
            ramps.master=&rampBuffer[0];ramps.external=&rampBuffer[marbles::kBlockSize];
            ramps.slave[0]=&rampBuffer[marbles::kBlockSize*2];ramps.slave[1]=&rampBuffer[marbles::kBlockSize*3];
        }
    };
    const Panel& spec;
    std::unique_ptr<Firmware> state;
    std::array<bool,Inputs> connected{};
    const float* modulated=nullptr;
    std::mt19937 rng;
    bool high[2]{};
    stmlib::GateFlags clockFlags[2]{stmlib::GATE_FLAG_LOW,stmlib::GATE_FLAG_LOW};
    int phase=0,frameIndex=0;
    // Output frames of the last rendered block, played while the next block's inputs are captured.
    float outputFrame[kBlock][Outputs]{};
    float held[Outputs]{};
    float cv[Inputs]{};

    float value(P p) const {return modulated?modulated[p]:controls->values[size_t(p)].load(std::memory_order_relaxed);}
    int choice(P p) const {return int(std::lround(value(p)));}
    static uint8_t byte(float v){return uint8_t(std::clamp(v,0.f,1.f)*255.0f);}
    // ADC readings: 16-bit words. A CV input reads 0.5 at 0 V and falls 0.1 per volt.
    static uint16_t adc(float x){return uint16_t(std::clamp(std::lround(double(x)*65536.0),0L,65535L));}

    // One 32 kHz frame: clock_inputs.Read and gate_outputs.Write for this frame, then the block when full.
    void frame(){
        auto& f=*state;
        for(int c=0;c<2;++c){
            clockFlags[c]=stmlib::ExtractGateFlags(clockFlags[c],high[c]);
            f.block.input[c][frameIndex]=clockFlags[c];
        }
        // What the gate outputs show while this frame's inputs are read (for the self-patching detector).
        f.block.gate_output[0][frameIndex]=outputFrame[frameIndex][T1]>.5f;
        f.block.gate_output[1][frameIndex]=outputFrame[frameIndex][T2]>.5f;
        f.block.gate_output[2][frameIndex]=outputFrame[frameIndex][T3]>.5f;
        for(int o=0;o<Outputs;++o)held[o]=outputFrame[frameIndex][o];
        // The random number peripheral delivers one word per sample (FillBuffer: rng.readable()).
        f.randomStream.Write(uint32_t(rng()));
        if(++frameIndex==kBlock){frameIndex=0;render();}
    }
    void readAdc(uint16_t* raw) const {
        // Pots in ADC_GROUP_POT order (marbles drivers/adc.h): deja vu amount, length, rate, t bias, jitter,
        // spread, X bias, steps. CV group: the same, with the Spread CV read again in the length slot.
        const float pots[ADC_CHANNEL_LAST]={value(DejaVu),value(Length),value(Rate),value(TBias),value(Jitter),value(Spread),value(XBias),value(Steps)};
        const int cvInputs[ADC_CHANNEL_LAST]={DejaVuCv,SpreadCv,RateCv,TBiasCv,JitterCv,SpreadCv,XBiasCv,StepsCv};
        for(size_t i=0;i<size_t(ADC_CHANNEL_LAST);++i){
            raw[ADC_GROUP_POT+i]=adc(pots[i]);
            const int in=cvInputs[i];
            const float rack=cv[in];
            raw[ADC_GROUP_CV+i]=adc(0.5f-rack*0.5f);
        }
    }
    // marbles.cc Process(), for the 5 frames just captured.
    void render(){
        auto& f=*state;
        using namespace marbles;
        using namespace stmlib;
        const bool explicitReset=choice(ResetMode)==1;
        uint16_t raw[ADC_CHANNEL_LAST*2];
        readAdc(raw);
        // CvReader::Process
        f.attenuverter[ADC_CHANNEL_T_JITTER]=explicitReset?0.5f:1.01f;
        f.attenuverter[ADC_CHANNEL_X_STEPS]=explicitReset?0.5f:1.01f;
        for(int i=0;i<ADC_CHANNEL_LAST;++i){
            f.parameters[i]=f.channel[i].Process(float(raw[ADC_GROUP_POT+i])/65536.0f,float(raw[ADC_GROUP_CV+i])/65536.0f,f.attenuverter[i]);
            f.hiddenGates[i]=f.channel[i].gate_flags();
        }
        float dejaVu=f.parameters[ADC_CHANNEL_DEJA_VU_AMOUNT];
        if(dejaVu<0.47f)dejaVu*=1.06382978723f;
        else if(dejaVu>0.53f)dejaVu=0.5f+(dejaVu-0.53f)*1.06382978723f;
        else dejaVu=0.5f;
        f.block.input_patched[0]=connected[TClock];
        f.block.input_patched[1]=connected[XClock];
        GateFlags* tClock=f.block.input[0];
        GateFlags* xyClock=f.block.input[1];
        ClockSource xyClockSource=CLOCK_SOURCE_INTERNAL_T1_T2_T3;
        if(f.block.input_patched[1]){
            xyClockSource=CLOCK_SOURCE_EXTERNAL;
            size_t bestScore=8;
            for(size_t i=0;i<kNumGateOutputs;++i){
                const size_t score=f.selfPatching[i].Process(&f.block,kBlockSize);
                if(score>=bestScore){xyClockSource=ClockSource(CLOCK_SOURCE_INTERNAL_T1+i);bestScore=score;}
            }
        }
        const int dejaVuLength=f.dejaVuLength.Lookup(kLoopLength,f.parameters[ADC_CHANNEL_DEJA_VU_LENGTH]);
        bool tSectionReset=explicitReset&&(f.hiddenGates[ADC_CHANNEL_T_JITTER]&GATE_FLAG_RISING);
        const int tDejaVu=choice(TDejaVu),xDejaVu=choice(XDejaVu);
        f.t.set_model(TGeneratorModel(choice(TModel)));
        f.t.set_range(TGeneratorRange(choice(TRange)));
        f.t.set_rate(f.parameters[ADC_CHANNEL_T_RATE]);
        f.t.set_bias(f.parameters[ADC_CHANNEL_T_BIAS]);
        f.t.set_jitter(f.parameters[ADC_CHANNEL_T_JITTER]);
        f.t.set_deja_vu(tDejaVu==DEJA_VU_LOCKED?0.5f:(tDejaVu==DEJA_VU_ON?dejaVu:0.0f));
        f.t.set_length(dejaVuLength);
        f.t.set_pulse_width_mean(float(byte(value(GateLength)))/256.0f);
        f.t.set_pulse_width_std(float(byte(value(GateRandom)))/256.0f);
        f.t.Process(f.block.input_patched[0],&tSectionReset,tClock,f.ramps,f.gates,kBlockSize);
        const float noteCv=0.5f*(f.channel[ADC_CHANNEL_X_SPREAD].scaled_raw_cv()+f.channel[ADC_CHANNEL_X_SPREAD_2].scaled_raw_cv());
        const float u=f.noteFilter.Process(0.5f*(noteCv+1.0f));
        const bool registerMode=choice(XExternal)==1;
        f.x.control_mode=ControlMode(choice(XMode));
        f.x.voltage_range=VoltageRange(choice(XRange)%3);
        f.x.register_mode=registerMode;
        f.x.register_value=u;
        f.attenuverter[ADC_CHANNEL_X_SPREAD]=registerMode?0.5f:1.0f;
        f.x.spread=f.parameters[ADC_CHANNEL_X_SPREAD];
        f.x.bias=f.parameters[ADC_CHANNEL_X_BIAS];
        f.x.steps=f.parameters[ADC_CHANNEL_X_STEPS];
        f.x.deja_vu=xDejaVu==DEJA_VU_LOCKED?0.5f:(xDejaVu==DEJA_VU_ON?dejaVu:0.0f);
        f.x.length=dejaVuLength;
        f.x.ratio.p=1;f.x.ratio.q=1;
        f.y.control_mode=CONTROL_MODE_IDENTICAL;
        f.y.voltage_range=VOLTAGE_RANGE_FULL;
        f.y.register_mode=false;
        f.y.register_value=0.0f;
        f.y.spread=float(byte(value(YSpread)))/256.0f;
        f.y.bias=float(byte(value(YBias)))/256.0f;
        f.y.steps=float(byte(value(YSteps)))/256.0f;
        f.y.deja_vu=0.0f;
        f.y.length=1;
        f.y.ratio=kYDividerRatios[uint16_t(byte(value(YRate)))*12>>8];
        f.y.scale_index=f.x.scale_index=choice(Scale);
        bool xSectionReset=explicitReset&&(f.hiddenGates[ADC_CHANNEL_X_STEPS]&GATE_FLAG_RISING);
        if(xyClockSource!=CLOCK_SOURCE_EXTERNAL)xSectionReset|=tSectionReset;
        f.xy.Process(xyClockSource,f.x,f.y,&xSectionReset,xyClock,f.ramps,f.voltages,kBlockSize);
        // DacCode clamps to +-5 V; rack 1.0 = 5 V. Gates are 0 or 1, delayed two frames as on the hardware.
        bool gateOut[kNumGateOutputs][kBlockSize+kGateDelay];
        for(size_t i=0;i<kBlockSize;++i){
            for(int c=0;c<4;++c)outputFrame[i][c==3?Y:X1+c]=std::clamp(f.voltages[i*4+size_t(c)],-5.0f,5.0f)/5.0f;
            gateOut[0][i+kGateDelay]=f.gates[i*2];
            gateOut[1][i+kGateDelay]=f.ramps.master[i]<0.5f;
            gateOut[2][i+kGateDelay]=f.gates[i*2+1];
        }
        for(size_t i=0;i<kNumGateOutputs;++i)for(int j=0;j<kGateDelay;++j){
            gateOut[i][j]=f.gateDelayTail[i][j];
            f.gateDelayTail[i][j]=gateOut[i][kBlockSize+size_t(j)];
        }
        for(size_t i=0;i<kBlockSize;++i){
            outputFrame[i][T1]=gateOut[0][i]?1.f:0.f;
            outputFrame[i][T2]=gateOut[1][i]?1.f:0.f;
            outputFrame[i][T3]=gateOut[2][i]?1.f:0.f;
        }
    }
};

} // namespace optisynth::marbles_host
