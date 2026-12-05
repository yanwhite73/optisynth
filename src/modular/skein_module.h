#pragma once
// Skein (request 299): the open Braids macro-oscillator firmware (MIT, pichenettes/eurorack f4cfa76) in
// the rack. MacroOscillator, the quantizer, the AD envelope, the signature waveshaper and the drift source
// run unchanged at the firmware's 96 kHz in 24-sample blocks. This host does the job of braids.cc (the
// timer interrupt and RenderBlock), the panel's analogue knob and CV summing into the ADC, and the
// settings menu. Laws and assumptions: docs/research/modules/SKEIN.md.
#include "runtime.h"
#include "firmware_host.h"
#include "braids/envelope.h"
#include "braids/macro_oscillator.h"
#include "braids/quantizer.h"
#include "braids/quantizer_scales.h"
#include "braids/resources.h"
#include "braids/settings.h"
#include "braids/signature_waveshaper.h"
#include "braids/vco_jitter_source.h"
#include "stmlib/utils/dsp.h"

#include <array>
#include <cstring>
#include <functional>
#include <utility>

namespace optisynth::skein {

inline const std::vector<std::string>& modelNames(){
    // braids/settings.h MacroOscillatorShape order; the 4-letter display names (settings.cc algo_values)
    // are given for the models the manual names that way.
    static const std::vector<std::string> names{
        "CSAW: notched saw","Morph: triangle, saw, square, pulse","Saw and square","FOLD: sine and triangle folder",
        "Buzz: sine to comb","Square with sub","Saw with sub","Square sync","Saw sync","Triple saw","Triple square",
        "Triple triangle","Triple sine","RING: three ring-modulated sines","Saw swarm","Saw comb","TOY: circuit-bent",
        "ZLPF: digital low-pass","ZPKF: digital peak","ZBPF: digital band-pass","ZHPF: digital high-pass","VOSM: VOSIM formants",
        "VOWL: vowels","VFOF: vowels (FOF)","HARM: harmonics","FM: two-operator","FBFM: feedback FM","WTFM: chaotic feedback FM",
        "PLUK: plucked string","BOWD: bowed string","BLOW: reed","FLUT: flute","BELL: struck bell","DRUM: struck drum",
        "KICK: 808 bass drum","CYMB: 808 cymbal","SNAR: 808 snare","WTBL: wavetables","WMAP: wave map","WLIN: wave line",
        "WTx4: paraphonic wavetables","NOIS: filtered noise","TWNQ: twin peaks noise","CLKN: clocked noise",
        "CLOU: granular cloud","PRTC: particle noise","QPSK: digital modulation"};
    return names;
}
inline const std::vector<std::string>& scaleNames(){
    // braids/quantizer_scales.h, in table order (comments in that file).
    static const std::vector<std::string> names{
        "Off","Semitones","Ionian","Dorian","Phrygian","Lydian","Mixolydian","Aeolian","Locrian","Blues major","Blues minor",
        "Pentatonic major","Pentatonic minor","Folk","Japanese","Gamelan","Gypsy","Arabian","Flamenco","Whole tone",
        "Pythagorean","Quarter-tone Eb","Quarter-tone E","Quarter-tone Ea","Bhairav","Gunakri","Marwa","Shree","Purvi",
        "Bilawal","Yaman","Kafi","Bhimpalasree","Darbari","Rageshree","Khamaj","Mimal","Parameshwari","Rangeshwari",
        "Gangeshwari","Kameshwari","Pa kafi","Natbhairav","M kauns","Bairagi","B todi","Chandradeep","Kaushik todi","Jogeshwari"};
    return names;
}
inline Panel definition(){
    const std::vector<std::string> sixteen{"0","1","2","3","4","5","6","7","8","9","10","11","12","13","14","15"};
    const std::vector<std::string> intensity{"Off","1","2","3","Full"};
    return {"osc.skein","Macro oscillator","Macro oscillator: 47 models from analogue shapes and sync to FM, physical models, drums, wavetables and noise, with bit and rate reduction and an AD envelope, from the open Braids design","source",{
        {"coarse","Coarse","",0,1,.5f},
        {"fine","Fine","",0,1,.5f},
        {"fm_amount","FM amount","",-1,1,0},
        {"timbre","Timbre","",0,1,.5f},
        {"modulation","Timbre CV amount","",-1,1,0},
        {"color","Color","",0,1,.5f},
        {"model","Model","",0,46,0,false,1,modelNames()},
        {"meta","Meta (FM selects the model)","",0,1,0,false,1,{"Off","On"}},
        {"bits","Bits","",0,6,6,false,1,{"2 bit","3 bit","4 bit","6 bit","8 bit","12 bit","16 bit"}},
        {"rate","Sample rate","",0,6,6,false,1,{"4 kHz","8 kHz","16 kHz","24 kHz","32 kHz","48 kHz","96 kHz"}},
        {"trig_source","Trigger source","",0,1,0,false,1,{"Trig input","Auto (pitch changes)"}},
        {"trig_delay","Trigger delay","",0,6,1,false,1,{"None","125 \xc2\xb5s","250 \xc2\xb5s","500 \xc2\xb5s","1 ms","2 ms","4 ms"}},
        {"pitch_range","Coarse range","",0,4,0,false,1,{"External: V/OCT \xc2\xb1" "4 octaves","Free: C4 \xc2\xb1" "4 octaves","Extended","440 Hz","LFO"}},
        {"octave","Octave","",0,4,2,false,1,{"-2","-1","0","+1","+2"}},
        {"quantizer","Quantizer","",0,48,0,false,1,scaleNames()},
        {"root","Root","",0,11,0,false,1,{"C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B"}},
        {"flatten","Flatten (VCO tuning)","",0,1,0,false,1,{"Off","On"}},
        {"drift","Drift","",0,4,0,false,1,intensity},
        {"signature","Signature","",0,4,0,false,1,intensity},
        {"env_attack","Envelope attack","",0,15,0,false,1,sixteen},
        {"env_decay","Envelope decay","",0,15,5,false,1,sixteen},
        {"env_fm","Envelope to FM","",0,15,0,false,1,sixteen},
        {"env_timbre","Envelope to Timbre","",0,15,0,false,1,sixteen},
        {"env_color","Envelope to Color","",0,15,0,false,1,sixteen},
        {"env_vca","Envelope to VCA","",0,1,0,false,1,{"Off","On"}},
        {"keys","Notes","",0,1,0,false,1,{"Pitch and trigger","Pitch only"}}}};
}

// Socket order follows the panel: TRIG, V/OCT, FM, TIMBRE, COLOR. The rack appends the notes input to
// every source-family module, so it comes last.
enum Input { Trig,VOct,FmCv,TimbreCv,ColorCv,Notes,Inputs };
inline void ports(ModuleType& t){
    t.inputs={{"trig",SignalType::Control},{"v_oct",SignalType::Control},{"fm",SignalType::Control},
              {"timbre",SignalType::Control},{"color",SignalType::Control}};
    t.outputs={{"out",SignalType::Audio}};
}

constexpr float kRackVolts=5.f;
// Pitch ADC: 408.5 codes per volt (12 x 128 x 4096 / 15401, the factory pitch_cv_scale); code 1638 is the
// Coarse knob's centre in settings.h's FREE range.
constexpr float kPitchCodesPerVolt=12.f*128.f*4096.f/15401.f;
constexpr float kPitchCentreCode=1638.f;
// FM ADC: assumed to span +-5 V over the 12-bit range around the factory fm_cv_offset (2048).
constexpr float kFmCodesPerVolt=2048.f/5.f;

class Module final : public AudioModule {
public:
    explicit Module(const NodeSpec& n):spec(panel(n.type)),state(firmware::makeZeroed<Firmware>()){
        for(size_t i=0;i<spec.parameters.size();++i){
            const auto& p=spec.parameters[i];float v=p.initial;
            for(const auto& kv:n.parameters)if(kv.first==p.id)v=kv.second;
            controls->values[i]=std::clamp(v,p.minimum,p.maximum);
        }
        auto& f=*state;
        // braids.cc Init(), in order, without the hardware drivers.
        initSettings(f.settings);
        f.osc.Init();
        f.quantizer.Init();
        f.envelope.Init();
        // GetUniqueId(1) seeds the signature waveshaper on the hardware: each unit has its own
        // imperfections. Here each module keeps its own, fixed across saves, from its node id.
        f.ws.Init(uint32_t(std::hash<std::string>{}(n.id)));
        f.jitter.Init();
        down.Init();
    }
    void patched(const std::vector<int>& ports) override{for(size_t i=0;i<connected.size();++i)connected[i]=i<ports.size()&&ports[i]!=0;}
    void process(const AudioBlock& b) noexcept override{
        modulated=b.parameters;
        // Notes stand in for a MIDI interface's V/OCT and TRIG when neither socket is patched (as Weft).
        notesActive=connected[Notes]||(!connected[VOct]&&!connected[Trig]);
        if(notesActive&&(b.note.gate||b.note.trigger)){
            noteVolts=(float(b.note.midi)-60.f+b.note.bend)/12.f;notePlayed=true;
            if(b.note.trigger&&value(Keys)<.5f)noteStrike=true;
        }
        for(int i=0;i<b.frames;++i){
            const float trig=connected[Trig]?b.inputs[Trig][i]:0.f;
            trigHigh=trigHigh?trig>.1f:trig>.2f;
            for(int c=VOct;c<=ColorCv;++c)cv[c]=connected[size_t(c)]?b.inputs[c][i]*kRackVolts:0.f;
            // Two 96 kHz interrupt ticks per rack sample; a rising edge lands on the first.
            const bool raised=(trigHigh&&!trigWasHigh)||std::exchange(noteStrike,false);
            trigWasHigh=trigHigh;
            tick(raised);tick(false);
            b.outputs[0][i]=out[pos];
            if(++pos==kHost){pos=0;render();}
        }
    }
private:
    enum P { Coarse,Fine,FmAmount,Timbre,Modulation,Color,Model,Meta,Bits,Rate,TrigSource,TrigDelay,PitchRange,Octave,
             Quantizer,Root,Flatten,Drift,Signature,EnvAttack,EnvDecay,EnvFm,EnvTimbre,EnvColor,EnvVca,Keys };
    static constexpr int kBlock=24,kHost=12,kScan=12;
    struct Firmware {
        braids::Settings settings;
        braids::MacroOscillator osc;
        braids::Quantizer quantizer;
        braids::Envelope envelope;
        braids::SignatureWaveshaper ws;
        braids::VcoJitterSource jitter;
    };
    // settings.cc kInitSettings, with the rack's pitch calibration (SKEIN.md): 0 V at Coarse noon is C4.
    static void initSettings(braids::Settings& s){
        auto& d=*s.mutable_data();
        std::memset(&d,0,sizeof(d));
        d.shape=braids::MACRO_OSC_SHAPE_CSAW;d.resolution=braids::RESOLUTION_16_BIT;d.sample_rate=braids::SAMPLE_RATE_96K;
        d.trig_delay=1;d.pitch_range=braids::PITCH_RANGE_EXTERNAL;d.pitch_octave=2;d.brightness=2;d.ad_decay=5;
        d.pitch_cv_scale=15401;
        d.pitch_cv_offset=(60<<7)-(15401*int32_t(kPitchCentreCode)>>12);
        d.fm_cv_offset=2048;
        d.parameter_cv_offset[0]=d.parameter_cv_offset[1]=0;
        d.parameter_cv_scale[0]=d.parameter_cv_scale[1]=32768;
    }
    const Panel& spec;
    firmware::Zeroed<Firmware> state;
    stmlib::SampleRateConverter<stmlib::SRC_DOWN,2,48> down;
    std::array<bool,Inputs> connected{};
    const float* modulated=nullptr;
    // Interrupt state (braids.cc): sync samples for the block being captured, the trigger delay, the ADC.
    uint8_t sync[kBlock]{};
    int tickIndex=0,scanTick=0;
    bool triggerDetected=false,triggerFlag=false;
    uint16_t triggerDelay=0;
    int32_t adc[4]{};
    // RenderBlock statics.
    int16_t previousPitch=0,previousShape=0;
    uint16_t gainLp=0;
    uint8_t currentScale=0xff;
    // Host.
    float cv[Inputs]{};
    float out[kHost]{};
    int pos=0;
    bool trigHigh=false,trigWasHigh=false,notesActive=true,notePlayed=false,noteStrike=false;
    float noteVolts=0;

    float value(P p) const {return modulated?modulated[p]:controls->values[size_t(p)].load(std::memory_order_relaxed);}
    int choice(P p) const {return int(std::lround(value(p)));}
    static int32_t code(float x){return std::clamp(int32_t(std::lround(x)),int32_t(0),int32_t(4095));}
    // The panel's analogue sums, as the 12-bit ADC reads them (SKEIN.md).
    void readAdc(){
        adc[0]=code((value(Timbre)+value(Modulation)*cv[TimbreCv]/kRackVolts)*4095.f);
        adc[1]=code((value(Color)+cv[ColorCv]/kRackVolts)*4095.f);
        const float voct=cv[VOct]+(notesActive&&notePlayed?noteVolts:0.f);
        const float coarse=(value(Coarse)-.5f)*8.f,fine=(value(Fine)-.5f)*2.f/12.f;
        adc[2]=code(kPitchCentreCode+kPitchCodesPerVolt*(voct+coarse+fine));
        adc[3]=code(2048.f+value(FmAmount)*cv[FmCv]*kFmCodesPerVolt);
    }
    // TIM1_UP_IRQHandler, without the DAC write (the host reads the rendered block instead).
    void tick(bool raised){
        sync[tickIndex]=raised;
        triggerDetected=triggerDetected||raised;
        if(++scanTick==kScan){
            scanTick=0;
            readAdc();
            if(triggerDetected){
                const int delay=choice(TrigDelay);
                triggerDelay=uint16_t((delay?(1<<delay):0)+1);
                triggerDetected=false;
            }
            if(triggerDelay&&--triggerDelay==0)triggerFlag=true;
        }
        if(++tickIndex==kBlock)tickIndex=0;
    }
    void applySettings(braids::Settings& s) const {
        auto& d=*s.mutable_data();
        d.shape=uint8_t(std::clamp(choice(Model),0,46));
        d.resolution=uint8_t(std::clamp(choice(Bits),0,6));
        d.sample_rate=uint8_t(std::clamp(choice(Rate),0,6));
        d.ad_timbre=uint8_t(std::clamp(choice(EnvTimbre),0,15));
        d.auto_trig=uint8_t(choice(TrigSource)==1);
        d.trig_delay=uint8_t(std::clamp(choice(TrigDelay),0,6));
        d.meta_modulation=uint8_t(choice(Meta)==1);
        d.pitch_range=uint8_t(std::clamp(choice(PitchRange),0,4));
        d.pitch_octave=uint8_t(std::clamp(choice(Octave),0,4));
        d.quantizer_scale=uint8_t(std::clamp(choice(Quantizer),0,48));
        d.vco_flatten=uint8_t(choice(Flatten)==1);
        d.vco_drift=uint8_t(std::clamp(choice(Drift),0,4));
        d.signature=uint8_t(std::clamp(choice(Signature),0,4));
        d.ad_attack=uint8_t(std::clamp(choice(EnvAttack),0,15));
        d.ad_decay=uint8_t(std::clamp(choice(EnvDecay),0,15));
        d.ad_fm=uint8_t(std::clamp(choice(EnvFm),0,15));
        d.ad_color=uint8_t(std::clamp(choice(EnvColor),0,15));
        d.ad_vca=uint8_t(choice(EnvVca)==1);
        d.quantizer_root=uint8_t(std::clamp(choice(Root),0,11));
    }
    // braids.cc main loop (scale change) and RenderBlock(), for the 24 samples just captured.
    void render(){
        using namespace braids;
        auto& f=*state;
        auto& settings=f.settings;
        applySettings(settings);
        if(currentScale!=settings.GetValue(SETTING_QUANTIZER_SCALE)){
            currentScale=settings.GetValue(SETTING_QUANTIZER_SCALE);
            f.quantizer.Configure(scales[currentScale]);
        }
        f.envelope.Update(settings.GetValue(SETTING_AD_ATTACK)*8,settings.GetValue(SETTING_AD_DECAY)*8);
        const uint32_t adValue=f.envelope.Render();
        if(settings.meta_modulation()){
            int16_t shape=int16_t(adc[3]);
            shape=int16_t(shape-settings.data().fm_cv_offset);
            if(shape>previousShape+2||shape<previousShape-2)previousShape=shape;
            else shape=previousShape;
            shape=int16_t(MACRO_OSC_SHAPE_LAST*shape>>11);
            shape=int16_t(shape+settings.shape());
            if(shape>=MACRO_OSC_SHAPE_LAST_ACCESSIBLE_FROM_META)shape=MACRO_OSC_SHAPE_LAST_ACCESSIBLE_FROM_META;
            else if(shape<=0)shape=0;
            f.osc.set_shape(static_cast<MacroOscillatorShape>(shape));
        }else{
            f.osc.set_shape(settings.shape());
        }
        uint16_t parameters[2];
        for(uint16_t i=0;i<2;++i){
            int32_t v=settings.adc_to_parameter(i,adc[i]);
            const Setting adModSetting=i==0?SETTING_AD_TIMBRE:SETTING_AD_COLOR;
            v+=int32_t(adValue*settings.GetValue(adModSetting)>>5);
            parameters[i]=uint16_t(std::clamp(v,int32_t(0),int32_t(32767)));
        }
        f.osc.set_parameters(int16_t(parameters[0]),int16_t(parameters[1]));
        int32_t pitch=f.quantizer.Process(settings.adc_to_pitch(adc[2]),(60+settings.quantizer_root())<<7);
        if(!settings.meta_modulation())pitch+=settings.adc_to_fm(adc[3]);
        const int32_t pitchDelta=pitch-previousPitch;
        if(settings.data().auto_trig&&(pitchDelta>=0x40||-pitchDelta>=0x40))triggerDetected=true;
        previousPitch=int16_t(pitch);
        pitch+=f.jitter.Render(settings.vco_drift());
        // internal_adc.value(): disabled on this host (SKEIN.md).
        pitch+=int32_t(adValue*settings.GetValue(SETTING_AD_FM)>>7);
        pitch=std::clamp(pitch,int32_t(0),int32_t(16383));
        if(settings.vco_flatten())pitch=Interpolate88(lut_vco_detune,uint16_t(pitch<<2));
        f.osc.set_pitch(int16_t(pitch+settings.pitch_transposition()));
        if(triggerFlag){
            f.osc.Strike();
            f.envelope.Trigger(ENV_SEGMENT_ATTACK);
            triggerFlag=false;
        }
        if(settings.GetValue(SETTING_AD_VCA)!=0||settings.GetValue(SETTING_AD_TIMBRE)!=0
           ||settings.GetValue(SETTING_AD_COLOR)!=0||settings.GetValue(SETTING_AD_FM)!=0)
            std::memset(sync,0,sizeof(sync));
        int16_t buffer[kBlock];
        f.osc.Render(sync,buffer,kBlock);
        std::memset(sync,0,sizeof(sync));
        static const uint16_t bitReductionMasks[]={0xc000,0xe000,0xf000,0xf800,0xff00,0xfff0,0xffff};
        static const size_t decimationFactors[]={24,12,6,4,3,2,1};
        int16_t heldSample=0;
        const size_t decimation=decimationFactors[settings.data().sample_rate];
        const uint16_t bitMask=bitReductionMasks[settings.data().resolution];
        const int32_t gain=settings.GetValue(SETTING_AD_VCA)?int32_t(adValue):65535;
        const uint16_t signature=uint16_t(settings.signature()*settings.signature()*4095);
        float wide[kBlock];
        for(size_t i=0;i<size_t(kBlock);++i){
            if(i%decimation==0)heldSample=int16_t(buffer[i]&bitMask);
            const int16_t sample=int16_t(heldSample*gainLp>>16);
            gainLp=uint16_t(gainLp+((gain-gainLp)>>4));
            const int16_t warped=int16_t(f.ws.Transform(sample));
            buffer[i]=stmlib::Mix(sample,warped,signature);
            // The DAC writes -sample + 32768 into an inverting output stage; rack 1.0 is full scale.
            wide[i]=float(buffer[i])/32768.f;
        }
        down.Process(wide,out,size_t(kBlock));
    }
};

} // namespace optisynth::skein
