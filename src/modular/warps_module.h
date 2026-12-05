#pragma once
// Twill (request 268): the open Warps meta-modulator firmware (MIT, pichenettes/eurorack f4cfa76) in
// the rack. The DSP (warps::Modulator) runs unchanged at its own 96 kHz in 60-frame blocks; this
// host replaces the hardware: codec, ADCs, the normalisation probe and the button. See
// docs/research/modules/WARPS_MARBLES_TIDES.md.
#include "runtime.h"
#include "firmware_host.h"
#include "warps/dsp/modulator.h"
#include "warps/resources.h"

#include <array>
#include <memory>

namespace optisynth::warps_host {

inline Panel definition(){
    return {"fx.meta_modulator","Meta modulator","Meta-modulator: crossfade, wavefolding, diode and multiplier ring modulation, XOR, comparison and a 20-band vocoder between carrier and modulator, with an internal oscillator, from the open Warps design","effect",{
        {"algorithm","Algorithm","",0,1,0},
        {"timbre","Timbre","",0,1,.5f},
        {"level1","Level 1","",0,1,.7f},
        {"level2","Level 2","",0,1,.7f},
        {"oscillator","Internal oscillator","",0,3,0,false,1,{"Off: carrier input","Sine (vocoder: saw)","Triangle (vocoder: pulse)","Saw (vocoder: noise)"}},
        {"mode","Mode","",0,1,0,false,1,{"Meta-modulator","Frequency shifter"}}}};
}

enum Input { Carrier,Modulator,Level1Cv,Level2Cv,AlgorithmCv,TimbreCv,Inputs };
enum Output { Out,Aux,Outputs };
inline void ports(ModuleType& t){
    // Socket names stay short enough for the card's jack labels: "mod" is the modulator input, "algo" the
    // Algorithm CV.
    t.inputs={{"carrier",SignalType::Audio},{"mod",SignalType::Audio},{"level1",SignalType::Control},
              {"level2",SignalType::Control},{"algo",SignalType::Control},{"timbre",SignalType::Control}};
    t.outputs={{"out",SignalType::Audio},{"aux",SignalType::Audio}};
}

// Hardware levels: the line input gain is set for 16 Vpp, so int16 full scale is +-8 V. Rack 1.0 = 5 V.
constexpr float kRackToCodec=5.f/8.f;
// CV inputs after calibration (settings.cc factory data: offset 0.909 at 0 V, C1 0.8 at 1 V): 0.10909 per
// volt. The Algorithm and Timbre inputs are assumed to share that scale around their 0.5 offsets.
constexpr float kCvPerRackUnit=5.f*(0.909f-0.8f);

class Module final : public AudioModule {
public:
    explicit Module(const NodeSpec& n):spec(panel(n.type)),modulator(firmware::makeZeroed<warps::Modulator>()){
        for(size_t i=0;i<spec.parameters.size();++i){
            const auto& p=spec.parameters[i];float v=p.initial;
            for(const auto& kv:n.parameters)if(kv.first==p.id)v=kv.second;
            controls->values[i]=std::clamp(v,p.minimum,p.maximum);
        }
        modulator->Init(96000.f);
        up[0].Init();up[1].Init();down[0].Init();down[1].Init();
    }
    void patched(const std::vector<int>& ports) override{for(size_t i=0;i<connected.size();++i)connected[i]=i<ports.size()&&ports[i]!=0;}
    void process(const AudioBlock& b) noexcept override{
        modulated=b.parameters;
        for(int i=0;i<b.frames;++i){
            inC[pos]=connected[Carrier]?b.inputs[Carrier][i]:0.f;
            inM[pos]=connected[Modulator]?b.inputs[Modulator][i]:0.f;
            for(int c=0;c<4;++c)cv[c]=connected[size_t(Level1Cv+c)]?b.inputs[Level1Cv+c][i]:0.f;
            b.outputs[Out][i]=outMain[pos];b.outputs[Aux][i]=outAux[pos];
            if(++pos==kHost){pos=0;block();}
        }
    }
    const warps::Parameters& parameters() const {return *modulator->mutable_parameters();}   // for tests
private:
    static constexpr int kHost=30,kCodec=60;   // the firmware's 60-frame block at 96 kHz
    enum P { Algorithm,Timbre,Level1,Level2,Oscillator,Mode };
    const Panel& spec;
    firmware::Zeroed<warps::Modulator> modulator;
    std::array<bool,Inputs> connected{};
    const float* modulated=nullptr;
    int pos=0;
    float inC[kHost]{},inM[kHost]{},outMain[kHost]{},outAux[kHost]{};
    float cv[4]{};
    stmlib::SampleRateConverter<stmlib::SRC_UP,2,48> up[2];
    stmlib::SampleRateConverter<stmlib::SRC_DOWN,2,48> down[2];
    // cv_scaler.cc state: low-passed pots and CVs, and the slewed oscillator note.
    float lpPot[4]{},lpCv[4]{},noteCv=0,notePot=0;
    bool first=true;

    float value(P p) const {return modulated?modulated[p]:controls->values[size_t(p)].load(std::memory_order_relaxed);}
    // CvScaler::Read, with the rack's patch state in place of the normalisation probe.
    void read(){
        auto& p=*modulator->mutable_parameters();
        const float pots[4]={value(Level1),value(Level2),value(Algorithm),value(Timbre)};
        // CvScaler: cv = calibrated offset - ADC reading, which rises with the input voltage.
        const float cvs[4]={cv[0]*kCvPerRackUnit,cv[1]*kCvPerRackUnit,cv[2]*kCvPerRackUnit,cv[3]*kCvPerRackUnit};
        for(int k=0;k<4;++k){
            if(first){lpPot[k]=pots[k];lpCv[k]=cvs[k];}
            lpPot[k]+=0.33f*0.08f*(pots[k]-lpPot[k]);
            lpCv[k]+=0.08f*(cvs[k]-lpCv[k]);
        }
        first=false;
        auto bind=[&](int k,bool unwrap,float scale,bool attenuate){
            float pot=lpPot[k];
            if(unwrap)pot=stmlib::Interpolate(warps::lut_pot_curve,pot,512.0f);
            float value=attenuate?(pot*pot*lpCv[k]*scale):(pot+lpCv[k]*scale);
            return std::clamp(value,0.0f,1.0f);
        };
        p.channel_drive[0]=bind(0,false,1.6f,true);
        p.channel_drive[1]=bind(1,false,1.6f,true);
        p.modulation_algorithm=bind(2,true,2.0f,false);
        p.modulation_parameter=bind(3,false,2.0f,false);
        if(p.modulation_algorithm<=0.125f){p.modulation_algorithm=std::clamp(p.modulation_algorithm*1.08f-0.01f,0.0f,1.0f);}
        p.frequency_shift_pot=lpPot[2];
        float shiftCv=lpCv[2];
        p.frequency_shift_cv=std::clamp(shiftCv*2.0f,-1.0f,1.0f);
        p.phase_shift=std::clamp(lpPot[2]+shiftCv*2.0f,0.0f,1.0f);
        // Internal oscillator pitch: Level 1 pot over 5 octaves, Level 1 CV at 1V/oct (rack 1.0 = 5 V). With the
        // factory calibration (pitch_offset 100, pitch_scale -110) the CV note is 12 semitones per volt from 0 V.
        float note=cv[0]*5.f*12.f;
        const float interval=note-noteCv;
        if(interval<-0.4f||interval>0.4f)noteCv=note;else noteCv+=0.1f*interval;
        notePot+=0.1f*(60.0f*pots[0]+12.0f-notePot);
        p.note=notePot+noteCv;
        // Unpatched level CVs are normalised: the drive is the pot squared.
        if(!connected[Level1Cv])p.channel_drive[0]=lpPot[0]*lpPot[0];
        if(!connected[Level2Cv])p.channel_drive[1]=lpPot[1]*lpPot[1];
        if(!connected[Level1Cv])p.note=notePot+24.0f;
        // The button's state. Entering the hardware's frequency shifter also sets the sine; here the
        // oscillator stays as set, so the shifter can use the external carrier or the internal one.
        p.carrier_shape=int32_t(std::lround(value(Oscillator)));
        modulator->set_easter_egg(value(Mode)>=.5f);
    }
    void block(){
        float wide[2][kCodec],outWide[2][kCodec];
        up[0].Process(inC,wide[0],kHost);up[1].Process(inM,wide[1],kHost);
        warps::ShortFrame in[kCodec],out[kCodec];
        for(int k=0;k<kCodec;++k){
            // An unpatched carrier is zero, as DetectAudioNormalization makes it.
            in[k].l=int16_t(stmlib::Clip16(int32_t(std::lround(wide[0][k]*kRackToCodec*32767.f))));
            in[k].r=int16_t(stmlib::Clip16(int32_t(std::lround(wide[1][k]*kRackToCodec*32767.f))));
        }
        read();
        modulator->Process(in,out,kCodec);
        for(int k=0;k<kCodec;++k){outWide[0][k]=float(out[k].l)/32768.f/kRackToCodec;outWide[1][k]=float(out[k].r)/32768.f/kRackToCodec;}
        down[0].Process(outWide[0],outMain,kCodec);down[1].Process(outWide[1],outAux,kCodec);
    }
};

} // namespace optisynth::warps_host
