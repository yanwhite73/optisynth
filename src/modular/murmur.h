#pragma once
// Murmur (requests 253-254): the Ensemble Oscillator in the rack, one engine per voice, with an
// FM voice section (Optisynth's addition) for basses and chords. docs/research/modules/MURMUR.md.
#include "runtime.h"
#include "murmur_engine.h"

#include <array>
#include <cmath>
#include <memory>
#include <string>

namespace optisynth::murmur {

inline Panel definition(){
    Panel p{"osc.murmur","Sine ensemble","Sixteen sine oscillators on a scale with cross FM, feedback and wavefolding, from the open Ensemble Oscillator design; plays notes as an FM bass or chord voice","source",{}};
    auto& v=p.parameters;
    // The hardware's controls: knob positions, through Control's laws in the engine.
    v.push_back({"root","Root","",0,1,.5f});
    v.push_back({"pitch","Pitch","",0,1,.5f});
    v.push_back({"spread","Spread","",0,1,0});
    v.push_back({"detune","Detune","",0,1,0});
    v.push_back({"balance","Balance","",0,1,.5f});
    v.push_back({"cross_fm","Cross FM","",0,1,0});
    v.push_back({"twist","Twist","",0,1,0});
    v.push_back({"warp","Warp","",0,1,0});
    v.push_back({"scale","Scale","",0,9,0,false,1,{"1","2","3","4","5","6","7","8","9","10"}});
    v.push_back({"scale_group","Scale group","",0,2,0,false,1,{"12TET","Octave","Free"}});
    v.push_back({"fm_mode","Cross FM","",0,2,0,false,1,{"Up","All","Down"}});
    v.push_back({"twist_mode","Twist mode","",0,2,0,false,1,{"Ramp","Pulsar","Crush"}});
    v.push_back({"warp_mode","Warp mode","",0,2,0,false,1,{"Fold","Cheb","Segment"}});
    v.push_back({"oscillators","Oscillators","",1,16,16,false,1});
    v.push_back({"stereo_mode","Stereo","",0,2,0,false,1,{"Alternate","Low / high","Lowest / rest"}});
    v.push_back({"freeze_mode","Freeze mode","",0,2,1,false,1,{"Alternate","Low / high","Lowest / rest"}});
    v.push_back({"crossfade","Crossfading","",0,1,.5f});
    v.push_back({"freeze","Freeze","",0,1,0,false,1,{"Off","On"}});
    // Optisynth's voice section.
    v.push_back({"keys","Keys","",0,1,1,false,1,{"Drone","Notes"}});
    v.push_back({"ratio","FM ratio","",0,6,0,false,1,{"Knob","3:2","2:1","3:1","4:1","5:1","6:1"}});
    v.push_back({"glide","Glide","ms",0,1000,0,false,1});
    v.push_back({"legato","Legato","",0,1,0,false,1,{"Off","On"}});
    v.push_back({"attack","Attack","ms",.5f,2000,2,true,.1});
    v.push_back({"decay","Decay","ms",5,8000,900,true,1});
    v.push_back({"sustain","Sustain","",0,1,.15f});
    v.push_back({"release","Release","ms",5,8000,250,true,1});
    v.push_back({"knock_decay","Knock decay","ms",2,2000,120,true,1});
    v.push_back({"knock_fm","Knock > Cross FM","",0,1,.35f});
    v.push_back({"knock_twist","Knock > Twist","",0,1,.15f});
    v.push_back({"knock_warp","Knock > Warp","",0,1,.2f});
    v.push_back({"knock_pitch","Knock > Pitch","st",0,24,0,false,.5});
    v.push_back({"velocity","Velocity > Knock","",0,1,.5f});
    v.push_back({"sub","Sub","",0,1,0});
    v.push_back({"lfo1_rate","LFO 1 rate","",0,8,4,false,1,{"4 bars","2 bars","1 bar","1/2","1/4","1/8","1/16","1/8 T","1/16 T"}});
    v.push_back({"lfo1_fm","LFO 1 > Cross FM","",0,1,0});
    v.push_back({"lfo1_warp","LFO 1 > Warp","",0,1,0});
    v.push_back({"lfo2_rate","LFO 2 rate","",0,8,2,false,1,{"4 bars","2 bars","1 bar","1/2","1/4","1/8","1/16","1/8 T","1/16 T"}});
    v.push_back({"lfo2_twist","LFO 2 > Twist","",0,1,0});
    v.push_back({"lfo2_spread","LFO 2 > Spread","",0,1,0});
    v.push_back({"lfo_retrigger","LFO reset","",0,1,0,false,1,{"Free","On note"}});
    v.push_back({"level","Level","",0,1,.7f});
    return p;
}

enum Input { InPitch,InRoot,InSpread,InBalance,InCrossFm,InTwist,InWarp,InScale,InFreeze,Inputs };
inline void ports(ModuleType& t){
    t.inputs={};
    for(auto id:{"pitch","root","spread","balance","cross_fm","twist","warp","scale","freeze"})
        t.inputs.push_back({id,SignalType::Control});
    t.outputs={{"out",SignalType::Audio,false,2}};
}

class Module final : public AudioModule {
public:
    explicit Module(const NodeSpec& n):spec(panel(n.type)),engine(std::make_unique<Engine>()){
        for(size_t i=0;i<spec.parameters.size();++i){
            const auto& p=spec.parameters[i];float v=p.initial;
            for(const auto& kv:n.parameters)if(kv.first==p.id)v=kv.second;
            controls->values[i]=std::clamp(v,p.minimum,p.maximum);
        }
        auto find=[&](const char* id){for(size_t i=0;i<spec.parameters.size();++i)if(spec.parameters[i].id==id)return int(i);
                                         throw std::invalid_argument(std::string("Sine ensemble parameter ")+id);};
        for(const char* id:{"root","pitch","spread","detune","balance","cross_fm","twist","warp","scale","scale_group","fm_mode",
                            "twist_mode","warp_mode","oscillators","stereo_mode","freeze_mode","crossfade","freeze","keys","ratio","glide",
                            "legato","attack","decay","sustain","release","knock_decay","knock_fm","knock_twist","knock_warp","knock_pitch",
                            "velocity","sub","lfo1_rate","lfo1_fm","lfo1_warp","lfo2_rate","lfo2_twist","lfo2_spread","lfo_retrigger","level"})
            ids.push_back(find(id));
    }
    void patched(const std::vector<int>& ports) override{for(size_t i=0;i<connected.size();++i)connected[i]=i<ports.size()&&ports[i]!=0;}
    void process(const AudioBlock& b) noexcept override{
        modulated=b.parameters;
        for(int i=0;i<b.frames;++i){
            if(pos==0)block(b,i);
            const float env=ampStep();
            b.outputs[0][i]=outL[pos]*env;
            if(b.outputsRight)b.outputsRight[0][i]=outR[pos]*env;
            if(++pos==Engine::kBlock)pos=0;
        }
    }
    float currentPitch() const {return glidePitch;}   // for tests
private:
    enum P { Root,PitchK,SpreadK,Detune,BalanceK,CrossFmK,TwistK,WarpK,ScaleK,ScaleGroup,FmMode,TwistMode,WarpMode,Oscillators,StereoMode,
             FreezeMode,Crossfade,FreezeK,Keys,Ratio,Glide,Legato,Attack,Decay,Sustain,Release,KnockDecay,KnockFm,KnockTwist,KnockWarp,
             KnockPitch,Velocity,Sub,Lfo1Rate,Lfo1Fm,Lfo1Warp,Lfo2Rate,Lfo2Twist,Lfo2Spread,LfoRetrigger,Level };
    const Panel& spec;
    std::unique_ptr<Engine> engine;
    std::vector<int> ids;
    std::array<bool,Inputs> connected{};
    const float* modulated=nullptr;
    int pos=0;
    float outL[Engine::kBlock]{},outR[Engine::kBlock]{};
    // Voice state
    bool gate=false;float velocity=.8f;
    float glidePitch=-1;int targetNote=60;
    enum Stage { Idle,AttackStage,DecayStage,SustainStage,ReleaseStage } stage=Idle;
    float amp=0,knock=0,knockScale=1;
    double lfoPhase[2]{};double subPhase=0;
    float ampRateAttack=0,ampRateDecay=0,ampRateRelease=0,sustainLevel=0,gain=.7f,subLevel=0;

    float value(P p) const {const int k=ids[size_t(p)];return modulated?modulated[k]:controls->values[size_t(k)].load(std::memory_order_relaxed);}
    int ivalue(P p) const {return int(std::lround(value(p)));}
    static float coefficient(float ms){return 1.f-std::exp(-1.f/std::max(1.f,ms*.048f));}   // one-pole per sample at 48 kHz
    float cv(const AudioBlock& b,Input in,int i) const {return connected[in]?b.inputs[in][i]:0.f;}   // rack 1.0 = 5 V = full CV
    float ampStep(){
        switch(stage){
            case AttackStage: amp+=(1.08f-amp)*ampRateAttack;if(amp>=1.f){amp=1.f;stage=DecayStage;}break;
            case DecayStage: amp+=(sustainLevel-amp)*ampRateDecay;if(std::abs(amp-sustainLevel)<1e-4f)stage=SustainStage;break;
            case SustainStage: amp=sustainLevel;break;
            case ReleaseStage: amp+=(0.f-amp)*ampRateRelease;if(amp<1e-5f){amp=0;stage=Idle;}break;
            case Idle: break;
        }
        return amp*gain;
    }
    // Synced LFO length in beats for each division choice.
    static double beats(int choice){static constexpr double b[9]={16,8,4,2,1,.5,.25,1./3,1./6};return b[std::clamp(choice,0,8)];}
    void block(const AudioBlock& b,int i){
        const bool drone=ivalue(Keys)==0;
        // Notes: a new gate (or a new pitch in legato) starts the envelopes; the knock scales with velocity.
        const Note& note=b.note;
        const bool newGate=note.gate&&(!gate||note.trigger);
        if(drone){stage=SustainStage;sustainLevel=1;amp=1;}
        else if(newGate&&!(ivalue(Legato)&&gate&&!note.trigger)){
            stage=AttackStage;knock=1;velocity=note.velocity;
            knockScale=1.f-value(Velocity)*(1.f-std::clamp(velocity,0.f,1.f));
            if(ivalue(LfoRetrigger)){lfoPhase[0]=lfoPhase[1]=0;}
        }
        if(!drone&&gate&&!note.gate&&stage!=Idle)stage=ReleaseStage;
        if(note.gate||glidePitch<0)targetNote=note.midi;
        gate=note.gate;
        ampRateAttack=coefficient(value(Attack));ampRateDecay=coefficient(value(Decay));ampRateRelease=coefficient(value(Release));
        if(!drone)sustainLevel=std::clamp(value(Sustain),0.f,1.f);
        gain=std::clamp(value(Level),0.f,1.f);subLevel=std::clamp(value(Sub),0.f,1.f);
        // Glide: the set time covers about 95 % of the interval (three time constants).
        const float target=drone?60.f:float(targetNote)+note.bend;
        if(glidePitch<0||value(Glide)<1.f)glidePitch=target;
        else glidePitch+=(target-glidePitch)*(1.f-std::exp(-3.f*float(Engine::kBlock)/(value(Glide)*48.f)));
        // Knock: an exponential decay per block, scaled by velocity.
        const float k=knock*knockScale;
        knock*=std::exp(-float(Engine::kBlock)/(std::max(2.f,value(KnockDecay))*48.f));
        // LFOs, synced to the host tempo (bipolar sine).
        const double tempo=b.clock?std::clamp(b.clock[i].tempo,20.,300.):120.;
        float lfo[2];
        for(int l=0;l<2;++l){
            lfoPhase[l]+=double(Engine::kBlock)/48000.*tempo/60./beats(ivalue(l?Lfo2Rate:Lfo1Rate));
            lfoPhase[l]-=std::floor(lfoPhase[l]);
            lfo[l]=float(std::sin(6.283185307179586*lfoPhase[l]));
        }
        static constexpr float ratioSemitones[7]={0,7,12,19,24,28,31};
        Knobs kn;
        kn.root=value(Root)+cv(b,InRoot,i);
        kn.pitch=value(PitchK);
        kn.spread=value(SpreadK)+cv(b,InSpread,i)+value(Lfo2Spread)*.25f*lfo[1];
        kn.detune=value(Detune);
        kn.balance=value(BalanceK)+cv(b,InBalance,i);
        kn.crossFm=value(CrossFmK)+cv(b,InCrossFm,i)+value(KnockFm)*k+value(Lfo1Fm)*.5f*lfo[0];
        kn.twist=value(TwistK)+cv(b,InTwist,i)+value(KnockTwist)*k+value(Lfo2Twist)*.5f*lfo[1];
        kn.warp=value(WarpK)+cv(b,InWarp,i)+value(KnockWarp)*k+value(Lfo1Warp)*.5f*lfo[0];
        kn.crossfade=value(Crossfade);
        kn.scale=std::clamp(ivalue(ScaleK)+int(std::lround(cv(b,InScale,i)*9.f)),0,9);
        kn.pitchSemitones=cv(b,InPitch,i)*60.f+(drone?0.f:glidePitch-60.f)+value(KnockPitch)*k;   // 1V/oct: 5 V = 60 semitones
        kn.spreadSemitones=ratioSemitones[std::clamp(ivalue(Ratio),0,6)];
        kn.modulationMode=ivalue(FmMode);kn.scaleGroup=ivalue(ScaleGroup);kn.twistMode=ivalue(TwistMode);kn.warpMode=ivalue(WarpMode);
        kn.oscillators=ivalue(Oscillators);kn.stereoMode=ivalue(StereoMode);kn.freezeMode=ivalue(FreezeMode);
        kn.freeze=(value(FreezeK)>=.5f)!=(connected[InFreeze]&&b.inputs[InFreeze][i]>.4f);
        engine->process(kn,outL,outR);
        // Sub: a sine one octave below the root oscillator.
        if(subLevel>0){
            const double hz=440.*std::exp2((double(engine->lowestPitch())-12.-69.)/12.);
            for(int s=0;s<Engine::kBlock;++s){subPhase+=hz/48000.;subPhase-=std::floor(subPhase);
                const float x=subLevel*.5f*float(std::sin(6.283185307179586*subPhase));outL[s]+=x;outR[s]+=x;}
        }
    }
};

} // namespace optisynth::murmur
