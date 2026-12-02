#pragma once
// Carillon (request 245): rack-level checks. Firmware fidelity is checked separately by
// tools/compare_smr_firmware.py against the pinned upstream sources.
#include "../src/modular/carillon.h"

namespace {
void carillonChecks(){
    using namespace optisynth::carillon;
    struct Take { std::vector<float> odds,evens,mono,env1; int allocations=0; };
    // Render `total` frames. `strike` puts a 4-sample 5 V pulse into the odds input every `strike` frames.
    auto run=[&](std::vector<std::pair<std::string,float>> params,int total,int stride,int strike,bool oddsOutPatched,
                 std::function<void(Module&,int)> at={})->Take{
        NodeSpec n{"carillon","resonator.carillon",std::move(params)};
        Module m(n);
        std::vector<int> cables(Inputs);if(strike)cables[Odds]=1;m.patched(cables);
        std::vector<bool> outs(Outputs,false);outs[OddsOut]=oddsOutPatched;outs[EvensOut]=true;m.patchedOutputs(outs);
        Take t{std::vector<float>(size_t(total)),std::vector<float>(size_t(total)),std::vector<float>(size_t(total)),std::vector<float>(size_t(total))};
        std::vector<float> zero(24),sig(24);std::vector<std::vector<float>> ob(Outputs,std::vector<float>(24));std::vector<float> right(24);
        std::vector<const float*> in(Inputs,zero.data());in[Odds]=sig.data();
        std::vector<float*> out(Outputs);for(int k=0;k<Outputs;++k)out[size_t(k)]=ob[size_t(k)].data();
        float* outRight[Outputs]{};outRight[Out]=right.data();
        const float* inRight[Inputs]{};
        for(int off=0;off<total;){
            const int size=std::min(stride,total-off);
            if(at)at(m,off);
            for(int i=0;i<size;++i)sig[size_t(i)]=strike&&((off+i)%strike)<4?1.f:0.f;
            const int before=allocations;watchAllocations=true;
            m.process({size,{},in.data(),out.data(),inRight,outRight});
            watchAllocations=false;t.allocations+=allocations-before;
            for(int i=0;i<size;++i){t.odds[size_t(off+i)]=ob[OddsOut][size_t(i)];t.evens[size_t(off+i)]=right[size_t(i)];
                                    t.mono[size_t(off+i)]=ob[EvensOut][size_t(i)];t.env1[size_t(off+i)]=ob[Env1][size_t(i)];}
            off+=size;
        }
        return t;
    };
    auto rms=[](const std::vector<float>& x,int a,int b){double e=0;for(int i=a;i<b;++i)e+=double(x[size_t(i)])*x[size_t(i)];return std::sqrt(e/std::max(1,b-a));};
    auto finite=[](const std::vector<float>& x){return std::all_of(x.begin(),x.end(),[](float v){return std::isfinite(v)&&std::abs(v)<=2.5f;});};

    // 1. Nothing patched: the internal noise normal sounds through six bands; no allocation.
    const auto start=std::chrono::steady_clock::now();
    auto drone=run({{"res",.7f}},96000,24,0,true);
    const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    check(drone.allocations==0,"Carillon renders without allocating on the audio path");
    check(finite(drone.odds)&&finite(drone.evens),"Carillon output stays finite and within the jack swing");
    check(rms(drone.odds,48000,96000)>1e-4&&rms(drone.evens,48000,96000)>1e-4,"With nothing patched the noise normal sounds on both outputs");
    std::printf("Carillon: noise drone odds %.4f evens %.4f rms; %.2f%% of real time (two-pass, six channels)\n",
                rms(drone.odds,48000,96000),rms(drone.evens,48000,96000),100.*seconds/2.0);

    // 2. Callback size does not change the result.
    auto split=run({{"res",.7f}},48000,7,0,true);
    auto whole=run({{"res",.7f}},48000,24,0,true);
    check(split.odds==whole.odds&&split.evens==whole.evens,"Carillon output is independent of callback length");

    // 3. Struck chord: pulses into the odds input ring channels 1/3/5 at high Q and decay between strikes.
    auto struck=run({{"res",.8f},{"morph",0}},96000,24,24000,true);
    const double ring=rms(struck.odds,24100,26000),late=rms(struck.odds,45000,47900);
    check(ring>1e-3&&late<ring,"Pulses strike a ringing chord that decays between strikes");
    std::printf("Carillon: struck chord %.4f just after the strike, %.4f before the next\n",ring,late);
    check(rms(struck.env1,24100,30000)>1e-3,"Env Out 1 follows the struck channel");

    // 4. Mono output: the evens jack carries the average of both sides when odds OUT is unpatched.
    auto mono=run({{"res",.6f}},24000,24,0,false);
    bool average=true;for(int i=0;i<24000;++i)average&=std::abs(mono.mono[size_t(i)]-.5f*(mono.odds[size_t(i)]+mono.evens[size_t(i)]))<1e-6f;
    check(average,"Evens OUT sums both sides when odds OUT is unpatched");

    // 5. Panel rotation: one step clockwise moves every unlocked channel one note once the morph completes.
    {
        NodeSpec n{"carillon","resonator.carillon",{{"morph",0},{"lock3",1}}};Module m(n);
        std::vector<int> cables(Inputs);m.patched(cables);m.patchedOutputs(std::vector<bool>(Outputs,true));
        int before[6];for(int c=0;c<6;++c)before[c]=m.firmware().note[c];
        const int position=[&]{for(size_t i=0;i<panel("resonator.carillon").parameters.size();++i)
            if(panel("resonator.carillon").parameters[i].id=="position")return int(i);return -1;}();
        m.controls->values[size_t(position)]=1;
        std::vector<float> zero(24);std::vector<std::vector<float>> ob(Outputs,std::vector<float>(24));std::vector<float> right(24);
        std::vector<const float*> in(Inputs,zero.data());std::vector<float*> out(Outputs);for(int k=0;k<Outputs;++k)out[size_t(k)]=ob[size_t(k)].data();
        float* outRight[Outputs]{};outRight[Out]=right.data();const float* inRight[Inputs]{};
        for(int b=0;b<400;++b)m.process({24,{},in.data(),out.data(),inRight,outRight});
        bool moved=true;for(int c=0;c<6;++c)moved&=c==2?m.firmware().note[c]==before[c]:m.firmware().note[c]==(before[c]+1)%20||m.firmware().note[c]==(before[c]+2)%20;
        check(moved,"Rotation moves the unlocked channels and leaves the locked one");
    }
    // 5b. Through the rack graph: sockets resolve and a drum lane strikes the chord.
    {
        GraphSpec wired;wired.nodes={{"drums","drum.machine",{{"kit",0}}},{"bells","resonator.carillon",{{"res",.66f}}}};
        wired.connections={{{"drums","out"},{"bells","in"}}};wired.outputs={{"bells","out"}};
        bool built=true;try{Runtime r(wired);}catch(const std::exception&){built=false;}
        check(built,"A cable into Carillon's stereo input resolves in the rack graph");
        GraphSpec alone;alone.nodes={{"bells","resonator.carillon",{{"res",.7f}}}};alone.outputs={{"bells","out"}};
        Runtime r(alone);std::vector<float> l(48000),rr(48000);r.render(l.data(),rr.data(),48000,{});
        double e=0;bool ok=true;for(size_t i=0;i<l.size();++i){e+=double(l[i])*l[i]+double(rr[i])*rr[i];ok&=std::isfinite(l[i])&&std::isfinite(rr[i]);}
        check(ok&&e>0,"Carillon alone in a graph sounds from its noise normal");
    }
    // 6. BpRe has no custom-bank tables: Carillon applies the firmware's Max-Q fallback instead of reading past them.
    {
        NodeSpec n{"carillon","resonator.carillon",{{"bank",19},{"filter",2}}};Module m(n);
        std::vector<int> cables(Inputs);m.patched(cables);m.patchedOutputs(std::vector<bool>(Outputs,true));
        std::vector<float> zero(24);std::vector<std::vector<float>> ob(Outputs,std::vector<float>(24));std::vector<float> right(24);
        std::vector<const float*> in(Inputs,zero.data());std::vector<float*> out(Outputs);for(int k=0;k<Outputs;++k)out[size_t(k)]=ob[size_t(k)].data();
        float* outRight[Outputs]{};outRight[Out]=right.data();const float* inRight[Inputs]{};
        for(int b=0;b<40;++b)m.process({24,{},in.data(),out.data(),inRight,outRight});
        check(m.firmware().filter_type==optisynth::smr::Core::MAXQ,"BpRe with the custom bank falls back to the Max-Q filter");
    }
}
}
