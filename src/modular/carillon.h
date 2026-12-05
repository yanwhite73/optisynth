#pragma once
// Carillon (request 245): the 4ms SMR v5.1.1 firmware in the rack. docs/research/modules/CARILLON.md
// describes the firmware schedule, the analogue stages modelled from the schematic, and the
// controls that replace hardware gestures.
#include "runtime.h"
#include "firmware_host.h"
#include "carillon_firmware.h"

#include <array>
#include <memory>
#include <string>

namespace optisynth::carillon {

inline const std::vector<std::string>& bankNames(){
    static const std::vector<std::string> names{
        "Major chords","Minor chords","Intervals (equal)","Triads (equal)","Chromatic","Whole steps (equal)",
        "Intervals (just)","Triads (just)","Whole steps (just)","Indian pentatonic","Shrutis","Mesopotamian",
        "Gamelan pelog","Alpha scale A","Alpha scale B","Gamma scale","17 per octave","Bohlen-Pierce",
        "Filter-bank bands","Custom"};
    return names;
}

inline Panel definition(){
    Panel p{"resonator.carillon","Multiband resonator","Six tuned resonant bands that rotate and spread around a ring of notes, from the open SMR design","effect",{}};
    auto& v=p.parameters;
    v.push_back({"res","Res (Q)","",0,1,.55f});
    v.push_back({"spread","Spread","",0,1,0});
    v.push_back({"morph","Morph","",0,1,.3f});
    v.push_back({"nudge_odds","Nudge 1·3·5","",0,1,0});
    v.push_back({"nudge_evens","Nudge 2·4·6","",0,1,0});
    for(int c=1;c<=6;++c)v.push_back({"level"+std::to_string(c),"Level "+std::to_string(c),"",0,1,.7f});
    for(int c=1;c<=6;++c)v.push_back({"lock"+std::to_string(c),"Lock "+std::to_string(c),"",0,1,0,false,1,{"Off","On"}});
    for(int c=1;c<=6;++c)v.push_back({"transpose"+std::to_string(c),"Transpose "+std::to_string(c),"st",-6,6,0,false,1});
    for(int c=1;c<=6;++c)v.push_back({"qlock"+std::to_string(c),"Q lock "+std::to_string(c),"",0,1,0,false,1,{"Off","On"}});
    for(int c=1;c<=6;++c)v.push_back({"qhold"+std::to_string(c),"Locked Q "+std::to_string(c),"",0,1,.55f});
    v.push_back({"position","Rotation","",0,19,0,false,1});
    v.push_back({"scale","Scale","",0,10,6,false,1,{"1","2","3","4","5","6","7","8","9","10","11"}});
    v.push_back({"bank","Bank","",0,19,0,false,1,bankNames()});
    v.push_back({"filter","Filter","",0,2,0,false,1,{"Two-pass","One-pass","BpRe"}});
    v.push_back({"env","Env out","",0,3,1,false,1,{"Slow","Fast","Trigger","1V/oct"}});
    v.push_back({"pre_post","Env source","",0,1,0,false,1,{"Post","Pre"}});
    v.push_back({"odds_mode","Odds side","",0,1,0,false,1,{"1·3·5","1 only"}});
    v.push_back({"evens_mode","Evens side","",0,1,0,false,1,{"2·4·6","6 only"}});
    v.push_back({"scale_rotation","Scale rotation","",0,1,0,false,1,{"Off","On"}});
    v.push_back({"cv_slew","CV slew","",0,1,0,false,1,{"Off","On"}});
    v.push_back({"forbidden","Forbidden notes","",0,1048575,0,false,1});
    return p;
}

enum Input { In,Odds,Evens,Level1,Res=Level1+6,RotCV,RotCW,RotCCW,SpreadCV,MorphCV,ScaleCV,FreqOdds,FreqEvens,LockOdds,LockEvens,Inputs };
enum Output { Out,EvensOut,OddsOut,Env1,Outputs=Env1+6 };

inline void ports(ModuleType& t){
    t.inputs={{"in",SignalType::Audio,false,2},{"odds",SignalType::Audio},{"evens",SignalType::Audio}};
    for(int c=1;c<=6;++c)t.inputs.push_back({"level"+std::to_string(c),SignalType::Control});
    for(auto id:{"res","rot_cv","rot_cw","rot_ccw","spread","morph","scale","freq135","freq246","lock135","lock246"})   // named after the 135|1 and 246|6 sides
        t.inputs.push_back({id,SignalType::Control});
    t.outputs={{"out",SignalType::Audio,false,2},{"evens",SignalType::Audio},{"odds",SignalType::Audio}};
    for(int c=1;c<=6;++c)t.outputs.push_back({"env"+std::to_string(c),SignalType::Control});
}

// Rack 1.0 = 5 V. Gains from the schematic (smrf-v1.0.1b) and the WM8731 data sheet: CARILLON.md.
struct Analog {
    static constexpr double kInputGain=-0.1;               // buffer, then 100k/10k inverting stage
    static constexpr double kCodecFullScaleIn=2.0*1.41421356; // line in at -6 dB: 2 V rms
    static constexpr double kCodecFullScaleOut=1.41421356;   // DAC: 1 V rms
    static constexpr double kOutputGain=-10.0;              // 10k/100k inverting stage
    static constexpr double kClip=10.5;                      // TL082 swing on +-12 V (typical)
    static constexpr double kDacNoiseVolts=3.3;
};

class Module final : public AudioModule {
public:
    explicit Module(const NodeSpec& n):spec(panel(n.type)),core(std::make_unique<smr::Core>()){
        for(size_t i=0;i<spec.parameters.size();++i){
            const auto& p=spec.parameters[i];float v=p.initial;
            for(const auto& kv:n.parameters)if(kv.first==p.id)v=kv.second;
            controls->values[i]=std::clamp(v,p.minimum,p.maximum);
        }
        auto find=[&](const std::string& id){for(size_t i=0;i<spec.parameters.size();++i)if(spec.parameters[i].id==id)return int(i);
                                              throw std::invalid_argument("Multiband resonator parameter "+id);};
        P.res=find("res");P.spread=find("spread");P.morph=find("morph");P.nudgeOdds=find("nudge_odds");P.nudgeEvens=find("nudge_evens");
        for(int c=0;c<6;++c){const auto n1=std::to_string(c+1);
            P.level[c]=find("level"+n1);P.lock[c]=find("lock"+n1);P.transpose[c]=find("transpose"+n1);P.qlock[c]=find("qlock"+n1);P.qhold[c]=find("qhold"+n1);}
        P.position=find("position");P.scale=find("scale");P.bank=find("bank");P.filter=find("filter");P.env=find("env");P.prePost=find("pre_post");
        P.oddsMode=find("odds_mode");P.evensMode=find("evens_mode");P.scaleRotation=find("scale_rotation");P.cvSlew=find("cv_slew");P.forbidden=find("forbidden");
        bridgeUp[0].Init();bridgeUp[1].Init();bridgeDown[0].Init();bridgeDown[1].Init();
        boot();
    }
    void patched(const std::vector<int>& ports) override{
        for(size_t i=0;i<connected.size();++i)connected[i]=i<ports.size()&&ports[i]!=0;
        stereoIn=ports.size()>In&&ports[In]==2;
    }
    void patchedOutputs(const std::vector<bool>& ports) override{oddsPatched=ports.size()>OddsOut&&ports[OddsOut];}
    void process(const AudioBlock& b) noexcept override{
        modulated=b.parameters;   // modulation routes move Rotation, Spread and the rest like a hand on the control
        for(int i=0;i<b.frames;++i){
            const float hostL=connected[Odds]?b.inputs[Odds][i]:connected[In]?b.inputs[In][i]:0.f;
            const float hostR=connected[Evens]?b.inputs[Evens][i]:connected[In]&&stereoIn&&b.inputsRight?b.inputsRight[In][i]:hostL;
            inOdds[pos]=hostL;inEvens[pos]=hostR;
            for(int c=0;c<6;++c)cvLevel[size_t(c)]=connected[size_t(Level1+c)]?b.inputs[Level1+c][i]:1.f;
            edges(b,i);
            const float a=outOdds[pos],e=outEvens[pos];
            b.outputs[Out][i]=a;if(b.outputsRight)b.outputsRight[Out][i]=e;
            b.outputs[OddsOut][i]=a;
            b.outputs[EvensOut][i]=oddsPatched?e:.5f*(a+e);   // 1 kOhm passive sum when odds OUT is unpatched
            for(int c=0;c<6;++c){envSmooth[size_t(c)]+=(envTarget[size_t(c)]-envSmooth[size_t(c)])*.25f;b.outputs[Env1+c][i]=envSmooth[size_t(c)];}
            if(++pos==kHost){pos=0;setControls(b,i);runFirmwareBlock();}
        }
    }
    const smr::Core& firmware() const {return *core;}   // for tests
    // Packed channel state in Controls::display[0..5]; [6] is the forbidden mask.
    static int note(int s){return s&31;}
    static int scale(int s){return (s>>5)&15;}
    static int bank(int s){return (s>>9)&31;}
    static bool locked(int s){return (s>>14)&1;}
    static bool qLocked(int s){return (s>>15)&1;}
    static float morph(int s){return float((s>>16)&63)/63.f;}
    static int target(int s){return (s>>22)&31;}
    static float envLight(int s){return float((s>>27)&15)/15.f;}
private:
    static constexpr int kHost=8,kCodec=16;   // one SMR block: 16 frames at 96 kHz = 8 rack frames
    struct Indices { int res,spread,morph,nudgeOdds,nudgeEvens,level[6],lock[6],transpose[6],qlock[6],qhold[6],
                     position,scale,bank,filter,env,prePost,oddsMode,evensMode,scaleRotation,cvSlew,forbidden; } P{};
    const Panel& spec;
    std::unique_ptr<smr::Core> core;
    std::array<bool,Inputs> connected{};
    bool stereoIn=false,oddsPatched=false;
    int pos=0;
    float inOdds[kHost]{},inEvens[kHost]{},outOdds[kHost]{},outEvens[kHost]{};
    std::array<float,6> cvLevel{1,1,1,1,1,1},envTarget{},envSmooth{};
    stmlib::SampleRateConverter<stmlib::SRC_UP,2,48> bridgeUp[2];
    stmlib::SampleRateConverter<stmlib::SRC_DOWN,2,48> bridgeDown[2];
    double inHp[2]{},inHpPrev[2]{},adcHp[2]{},adcHpPrev[2]{},deemph[2]{},deemphPrev[2]{},outHp[2]{},outHpPrev[2]{};
    uint32_t lfsr=0xAAA,noiseCycles=0;
    bool triggerHigh[4]{};
    std::array<float,64> applied{};
    int16_t codecIn[64]{},codecOut[64]{};

    const float* modulated=nullptr;
    float value(int k) const {return modulated?modulated[k]:controls->values[size_t(k)].load(std::memory_order_relaxed);}
    int ivalue(int k) const {return int(std::lround(value(k)));}
    bool on(int k) const {return value(k)>=.5f;}
    static uint16_t adc(double unit){return uint16_t(std::clamp(std::lround(unit*4095.0),0L,4095L));}
    bool changed(int k){const float now=value(k);if(now==applied[size_t(k)])return false;applied[size_t(k)]=now;return true;}

    // Preset recall, like loading a settings slot: notes, scale, bank, locks and tuning take effect at once.
    void boot(){
        auto& c=*core;
        writeAdcs(nullptr,0);
        c.boot();
        const int position=ivalue(P.position),scale=std::clamp(ivalue(P.scale),0,10),bank=std::clamp(ivalue(P.bank),0,19);
        for(int i=0;i<6;++i){
            c.note[i]=uint8_t((i+5+position)%20);c.motion_fadeto_note[i]=int8_t(c.note[i]);c.motion_spread_dest[i]=int8_t(c.note[i]);
            c.scale[i]=uint8_t(scale);c.motion_scale_dest[i]=c.motion_fadeto_scale[i]=int8_t(scale);c.scale_bank[i]=uint8_t(bank);
        }
        if(c.spread!=1){
            c.update_spread(c.spread);
            for(int i=0;i<6;++i){c.note[i]=uint8_t(c.motion_spread_dest[i]);c.motion_fadeto_note[i]=c.motion_spread_dest[i];c.motion_spread_dir[i]=0;}
        }
        for(int i=0;i<6;++i){c.lock[i]=uint8_t(on(P.lock[i]));c.transpose(i,ivalue(P.transpose[i]));}
        applyForbidden(uint32_t(ivalue(P.forbidden)));
        c.select_filter(ivalue(P.filter));
        c.select_env_mode(smr::Core::Env_Out_Modes(std::clamp(ivalue(P.env),0,3)));
        for(size_t i=0;i<spec.parameters.size();++i)applied[i]=value(int(i));
        publish();
    }
    void applyForbidden(uint32_t mask){
        mask&=0xFFFFFu;
        while(__builtin_popcount(mask)>14)mask&=mask-1;   // the firmware allows at most 14
        core->freqblock=mask;core->num_freq_blocked=__builtin_popcount(mask);
    }
    // Rotate and lock trigger jacks: 2 V threshold (0.4 here), rising edge.
    void edges(const AudioBlock& b,int i){
        const int jacks[4]={RotCW,RotCCW,LockOdds,LockEvens};
        for(int k=0;k<4;++k){
            const bool high=connected[size_t(jacks[k])]&&b.inputs[jacks[k]][i]>.4f;
            if(high&&!triggerHigh[k]){
                if(k==0)core->rotate_up();else if(k==1)core->rotate_down();
                else if(k==2)core->do_LOCK135=1;else core->do_LOCK246=1;
            }
            triggerHigh[k]=high;
        }
    }
    void writeAdcs(const AudioBlock* b,int i){
        auto& c=*core;
        auto cv=[&](int port)->double{return b&&connected[size_t(port)]?double(b->inputs[port][i])*5.0:0.0;};   // volts
        c.potadc_buffer[smr::Core::QPOT_ADC]=adc(double(value(P.res)));
        for(int k=0;k<6;++k)c.potadc_buffer[smr::Core::SLIDER_ADC_BASE+k]=adc(double(value(P.level[k])));
        for(int k=0;k<6;++k)c.adc_buffer[smr::Core::LEVEL_ADC_BASE+k]=adc(double(cvLevel[size_t(k)]));   // 0..5 V; unpatched reads 5 V
        c.adc_buffer[smr::Core::QVAL_ADC]=adc(cv(Res)/5.0);
        c.adc_buffer[smr::Core::MORPH_ADC]=adc(double(value(P.morph))+cv(MorphCV)/10.0);
        c.adc_buffer[smr::Core::SPREAD_ADC]=adc(double(value(P.spread))+cv(SpreadCV)/10.0);
        c.adc_buffer[smr::Core::ROTCV_ADC]=adc(cv(RotCV)/5.0);
        c.adc_buffer[smr::Core::SCALE_ADC]=adc(cv(ScaleCV)/5.0);
        c.adc_buffer[smr::Core::FREQNUDGE1_ADC]=adc(double(value(P.nudgeOdds)));
        c.adc_buffer[smr::Core::FREQNUDGE6_ADC]=adc(double(value(P.nudgeEvens)));
        c.adc_buffer[smr::Core::FREQCV1_ADC]=adc(cv(FreqOdds)/10.0);
        c.adc_buffer[smr::Core::FREQCV6_ADC]=adc(cv(FreqEvens)/10.0);
        c.sw_env_pre=on(P.prePost);c.sw_mod135_single=on(P.oddsMode);c.sw_mod246_single=on(P.evensMode);
        c.sw_scale_rotation=on(P.scaleRotation);c.sw_cvlag=on(P.cvSlew);
    }
    // Panel actions arrive as parameter changes; each is applied once, as the matching gesture would be.
    void setControls(const AudioBlock& b,int i){
        auto& c=*core;
        writeAdcs(&b,i);
        {const int before=int(std::lround(applied[size_t(P.position)]));
         if(changed(P.position)){int d=((ivalue(P.position)-before)%20+30)%20-10;for(;d>0;--d)c.rotate_up();for(;d<0;++d)c.rotate_down();}}
        {const int before=int(std::lround(applied[size_t(P.scale)]));
         if(changed(P.scale))for(int d=ivalue(P.scale)-before;d!=0;d+=d>0?-1:1){if(d>0)c.change_scale_up();else c.change_scale_down();}}
        if(changed(P.bank))c.select_bank(ivalue(P.bank));
        for(int k=0;k<6;++k){
            if(changed(P.lock[k]))c.toggle_lock(k);   // a press toggles, as the Lock button does
            if(changed(P.transpose[k]))c.transpose(k,ivalue(P.transpose[k]));
            if(on(P.qlock[k]))c.q_lock(k,float(adc(double(value(P.qhold[k])))));   // Q-lock is its own switch here
            else if(c.q_locked[k])c.q_locked[k]=0;
        }
        if(changed(P.forbidden))applyForbidden(uint32_t(ivalue(P.forbidden)));
        if(changed(P.filter))c.select_filter(ivalue(P.filter));
        if(changed(P.env))c.select_env_mode(smr::Core::Env_Out_Modes(std::clamp(ivalue(P.env),0,3)));
    }
    // STM32 DAC noise: 12-bit LFSR X^12+X^6+X^4+X+1 seeded 0xAAA, stepped by TIM6 at 84 MHz / 16385.
    double noiseVolts(){
        noiseCycles+=875;                      // 84 MHz / 96 kHz
        while(noiseCycles>=16385){noiseCycles-=16385;
            const uint32_t bit=((lfsr>>11)^(lfsr>>5)^(lfsr>>3)^lfsr)&1u;lfsr=((lfsr<<1)|bit)&0xFFFu;}
        return Analog::kDacNoiseVolts*double(lfsr)/4095.0;
    }
    static double highpass(double x,double& y,double& xPrev,double coefficient){y=coefficient*(y+x-xPrev);xPrev=x;return y;}
    void runFirmwareBlock(){
        float wideIn[2][kCodec],wideOut[2][kCodec],down[2][kHost];
        bridgeUp[0].Process(inOdds,wideIn[0],kHost);bridgeUp[1].Process(inEvens,wideIn[1],kHost);
        const bool noiseOdds=!connected[Odds]&&!connected[In];
        constexpr double acCoupling=0.99995,adcHighpass=0.99952,outCoupling=0.99999;   // ~0.8 Hz, ~7.4 Hz, ~0.16 Hz at 96 kHz
        for(int k=0;k<kCodec;++k){
            const double noise=noiseVolts();
            double volts[2]={noiseOdds?noise:double(wideIn[0][k])*5.0,0};
            volts[1]=connected[Evens]||(connected[In]&&stereoIn)?double(wideIn[1][k])*5.0:volts[0];
            for(int ch=0;ch<2;++ch){
                const double jack=std::clamp(volts[ch],-Analog::kClip,Analog::kClip);
                double codec=highpass(Analog::kInputGain*jack,inHp[ch],inHpPrev[ch],acCoupling);
                codec=highpass(codec,adcHp[ch],adcHpPrev[ch],adcHighpass);
                const int32_t s24=int32_t(std::clamp(std::lround(codec/Analog::kCodecFullScaleIn*8388608.0),-8388608L,8388607L));
                const int32_t word=s24*256;   // 24-bit sample in a 32-bit frame
                codecIn[4*k+2*ch]=int16_t(word>>16);codecIn[4*k+2*ch+1]=int16_t(word&0xFFFF);
            }
        }
        core->run_block(codecIn,codecOut);
        for(int k=0;k<kCodec;++k)for(int ch=0;ch<2;++ch){
            // Codec left (filtered_buffer: channels 2/4/6) feeds the evens OUT jack; right feeds odds OUT.
            const int32_t word=int32_t((uint32_t(uint16_t(codecOut[4*k+2*ch]))<<16)|uint16_t(codecOut[4*k+2*ch+1]));
            double v=double(word)/2147483648.0*Analog::kCodecFullScaleOut;
            v=deemphasis(v,ch);
            v=std::clamp(v*Analog::kOutputGain,-Analog::kClip,Analog::kClip);
            v=highpass(v,outHp[ch],outHpPrev[ch],outCoupling);
            wideOut[ch==0?1:0][k]=float(v/5.0);
        }
        bridgeDown[0].Process(wideOut[0],down[0],kCodec);bridgeDown[1].Process(wideOut[1],down[1],kCodec);
        for(int k=0;k<kHost;++k){outOdds[k]=down[0][k];outEvens[k]=down[1][k];}
        for(int c=0;c<6;++c)envTarget[size_t(c)]=float(double(core->envout_cc[c])/4096.0*8.0/5.0);   // PWM 0..4096 = 0..8 V
        publish();
    }
    // WM8731 48 kHz de-emphasis (50/15 us shelf) designed for 48 kHz but clocked at 96 kHz: corners an octave up.
    double deemphasis(double x,int ch){
        constexpr double fs=48000.0,t1=50e-6,t2=15e-6,k=2*fs;
        constexpr double b0=(1+k*t2)/(1+k*t1),b1=(1-k*t2)/(1+k*t1),a1=(1-k*t1)/(1+k*t1);
        const double y=b0*x+b1*deemphPrev[ch]-a1*deemph[ch];
        deemphPrev[ch]=x;deemph[ch]=y;return y;
    }
    void publish(){
        const auto& c=*core;
        for(int i=0;i<6;++i){
            const int light=int(std::clamp(envTarget[size_t(i)]/1.6f,0.f,1.f)*15.f);
            controls->display[size_t(i)].store(int(c.note[i])|(int(c.scale[i])<<5)|(int(c.scale_bank[i])<<9)|(int(c.lock[i])<<14)
                |(int(c.q_locked[i])<<15)|(int(std::clamp(c.motion_morphpos[i],0.f,1.f)*63)<<16)|(int(c.motion_fadeto_note[i]&31)<<22)|(light<<27),
                std::memory_order_relaxed);
        }
        controls->display[6].store(int(c.freqblock),std::memory_order_relaxed);
    }
};

} // namespace optisynth::carillon
