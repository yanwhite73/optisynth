#pragma once
#include "runtime.h"
#include "dld_firmware.h"

namespace optisynth {
namespace twin {
enum Param { Time,Range,Feed,Feedback,Mix,Hold,Reverse,Lock,Window,Stride };
enum Input { Stereo,InA,InB,ReturnA,ReturnB,Ping,HoldA,HoldB,ReverseA,ReverseB,TimeA,TimeB,FeedA,FeedB,FeedbackA,FeedbackB,Inputs };
enum Output { Main,OutA,OutB,SendA,SendB,Clock,LoopA,LoopB };
inline Panel definition(){
    Panel p{"fx.twin_loops","Twin looping delay","Two independent DLD v5 loop memories on one ping clock","effect",{}};
    for(int ch=0;ch<2;++ch){
        std::string k=ch?"b_":"a_",s=ch?"B ":"A ";
        p.parameters.push_back({k+"time",s+"Time","",0,16,ch?4.f:2.f,false,1,{"1","1½","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16"}});
        p.parameters.push_back({k+"range",s+"Range","",0,2,0,false,1,{"×⅛","×1","+16"}});
        p.parameters.push_back({k+"feed",s+"Feed","",0,1,1});
        p.parameters.push_back({k+"feedback",s+"Feedback","",0,1,.55f});
        p.parameters.push_back({k+"mix",s+"Mix","",0,1,.55f});
        for(auto action:{"Hold","Reverse","Lock"}){
            std::string id=action;id[0]=char(std::tolower(id[0]));
            p.parameters.push_back({k+id,s+action,"",0,1,0,false,1,{"Off","On"}});
        }
        p.parameters.push_back({k+"window",s+"Window","loops",-4,4,0,false,.01});
    }
    return p;
}
inline void ports(ModuleType& t){
    t.inputs={{"in",SignalType::Audio,false,2},{"a",SignalType::Audio},{"b",SignalType::Audio},
        {"ret_a",SignalType::Audio},{"ret_b",SignalType::Audio}};
    for(auto id:{"ping","hold_a","hold_b","rev_a","rev_b","time_a","time_b","feed_a","feed_b","regen_a","regen_b"})
        t.inputs.push_back({id,SignalType::Control});
    t.outputs={{"out",SignalType::Audio,false,2},{"a",SignalType::Audio},{"b",SignalType::Audio},
        {"send_a",SignalType::Audio},{"send_b",SignalType::Audio},{"clock",SignalType::Control},
        {"loop_a",SignalType::Control},{"loop_b",SignalType::Control}};
}
class Module final: public AudioModule {
    dld::Core core{};
    std::array<bool,Inputs> connected{};
    bool bOut=false,pingHigh=false,seenPing=false,triggerHigh[4]{},toggles[4]{};
    uint32_t sincePing=0,masterFrames=0,period=24000;
    float window[2]{};
    uint32_t appliedPeriod[2]{};
    int16_t input[2][16]{},output[2][16]{};
    int phase=0;
    const Panel& spec;
    static float ratio(int i){return i==0?1.f:i==1?1.5f:float(i);}
    static int16_t encode(float x){
        if(!std::isfinite(x))return 0;
        return int16_t(std::lrint(std::clamp(x,-1.f,32767.f/32768.f)*32768.f));
    }
    void setupChannel(int ch,const float* p,const AudioBlock& b,int i){
        using C=dld::Core;
        const auto value=[&](int j){int k=ch*Stride+j;return p?p[k]:controls->values[k].load(std::memory_order_relaxed);};
        auto& mode=core.mode[ch];auto& param=core.param[ch];
        const bool lock=value(Lock)>=.5f;
        if(lock && !mode[C::PING_LOCKED])core.locked_ping_time[ch]=period;
        mode[C::PING_LOCKED]=lock;
        float want=ratio(std::clamp(int(std::lround(value(Time))),0,16));
        const float cv=std::clamp(b.inputs[TimeA+ch][i],-1.f,1.f);
        float cvRatio=ratio(std::min(16,int(std::lround(std::abs(cv)*16))));
        want*=cv<0?1.f/cvRatio:cvRatio;
        int range=int(std::lround(value(Range)));
        want=range==0?want*.125f:range==2?want+16:want;
        const auto newPeriod=lock?core.locked_ping_time[ch]:period;
        if(want!=param[C::TIME] || newPeriod!=appliedPeriod[ch]){
            param[C::TIME]=want;core.set_divmult_time(ch);appliedPeriod[ch]=newPeriod;
        }
        const float feed=std::clamp(value(Feed)+std::max(0.f,b.inputs[FeedA+ch][i]),0.f,1.f)*4095.f;
        param[C::LEVEL]=feed<30?0:feed>=4066?1:(feed-30)/4066;
        const float reg=4095.f*value(Feedback);
        float gain=reg<3500?reg/3500:reg<=4000?1:(reg-3050)/950;
        param[C::REGEN]=std::clamp(gain+std::max(0.f,b.inputs[FeedbackA+ch][i]),0.f,1.1f);
        const auto mix=std::clamp(int(std::lround(value(Mix)*4095)),0,4095);
        param[C::MIX_DRY]=dld::epp_lut[mix];param[C::MIX_WET]=dld::epp_lut[4095-mix];
        const bool hold=(value(Hold)>=.5f)!=toggles[ch],rev=(value(Reverse)>=.5f)!=toggles[ch+2];
        const bool holding=mode[C::INF]==C::INF_ON||mode[C::INF]==C::INF_TRANSITIONING_ON;
        if(hold!=holding)core.change_inf_mode(ch);
        if(rev!=bool(mode[C::REV]) && !core.doing_reverse_fade[ch]){
            mode[C::REV]=rev;
            if(mode[C::INF]!=C::INF_OFF)core.reverse_loop(ch);else core.swap_read_write(ch);
        }
        const float position=value(Window),delta=position-window[ch];window[ch]=position;
        if(delta && holding)core.scroll_loop(ch,std::abs(delta),delta<0);
    }
public:
    explicit Module(const NodeSpec& n):spec(panel(n.type)){
        core.initialise();
        for(size_t i=0;i<spec.parameters.size();++i){
            const auto& p=spec.parameters[i];float v=p.initial;
            for(const auto& kv:n.parameters)if(kv.first==p.id)v=kv.second;
            controls->values[i]=std::clamp(v,p.minimum,p.maximum);
        }
    }
    void patched(const std::vector<int>& ports) override{
        for(size_t i=0;i<connected.size();++i)connected[i]=i<ports.size()&&ports[i]!=0;
    }
    void patchedOutputs(const std::vector<bool>& ports) override{bOut=ports.size()>OutB&&ports[OutB];}
    void process(const AudioBlock& b) noexcept override{
        for(int i=0;i<b.frames;++i){
            bool edge=b.inputs[Ping][i]>.5f;
            if(connected[Ping]){
                if(edge&&!pingHigh){
                    if(seenPing)period=std::clamp(sincePing,4u,8388608u);
                    seenPing=true;sincePing=masterFrames=0;
                }
                if(sincePing<8388608)++sincePing;
            }else if(b.clock){
                period=uint32_t(std::lround(2880000/std::clamp(b.clock[i].tempo,20.,300.)));
            }
            pingHigh=edge;core.ping_time=period;
            for(int j=0;j<4;++j){
                const bool hi=b.inputs[HoldA+j][i]>.5f;
                if(hi&&!triggerHigh[j])toggles[j]=!toggles[j];
                triggerHigh[j]=hi;
            }
            const float a=connected[InA]?b.inputs[InA][i]:b.inputs[Stereo][i];
            const float r=connected[InB]?b.inputs[InB][i]:connected[Stereo]&&!connected[InA]?b.inputsRight[Stereo][i]:a;
            const int k=phase*4;
            b.outputs[Main][i]=output[0][k]/32768.f;b.outputsRight[Main][i]=output[1][k]/32768.f;
            b.outputs[OutB][i]=b.outputsRight[Main][i];b.outputs[OutA][i]=b.outputs[Main][i]+(bOut?0:b.outputs[OutB][i]);
            b.outputs[Clock][i]=masterFrames<std::min(1056u,std::max(1u,period/2));
            for(int ch=0;ch<2;++ch){
                b.outputs[SendA+ch][i]=output[ch][k+2]/32768.f;
                b.outputs[LoopA+ch][i]=core.loopClockFrames[ch]<std::min(1056u,std::max(1u,uint32_t(core.divmult_time[ch])/2));
                if(++core.loopClockFrames[ch]>=core.divmult_time[ch])core.loopClockFrames[ch]=0;
                input[ch][k]=encode(ch?r:a);input[ch][k+2]=encode(b.inputs[ReturnA+ch][i]);
                if(phase==3){
                    setupChannel(ch,b.parameters,b,i);
                    core.process_audio_block_codec(input[ch],output[ch],8,ch);
                }
            }
            phase=(phase+1)%4;if(++masterFrames>=period)masterFrames=0;
        }
    }
};
} // namespace twin
} // namespace optisynth
