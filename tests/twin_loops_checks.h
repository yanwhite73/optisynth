#pragma once
#include "../src/modular/twin_loops.h"

namespace {
void twinLoopsChecks(){
    using namespace optisynth::twin;
    constexpr int total=72000;
    struct Take {std::vector<float> a,b,send;};
    auto run=[&](bool hold,bool reverse,int stride,bool drift=false){
        NodeSpec n{"delay","fx.twin_loops",{{"a_time",0},{"b_time",2},{"a_feedback",0},{"b_feedback",0},
                    {"a_feed",1},{"b_feed",1},{"a_mix",1},{"b_mix",1}}};
        Module d(n);std::vector<int> cables(Inputs);cables[InA]=1;d.patched(cables);d.patchedOutputs({true,true,true});
        Take t{std::vector<float>(total),std::vector<float>(total),std::vector<float>(total)};
        float zero[24]{},hint[24]{},sig[24]{},obuf[8][24]{},rbuf[24]{};
        const float* in[Inputs];std::fill_n(in,Inputs,zero);in[InA]=sig;in[HoldB]=hint;
        const float* right[]={zero};float* out[8],*outRight[]={rbuf};for(int k=0;k<8;++k)out[k]=obuf[k];
        ClockFrame clk[24]{};
        int before=allocations;
        auto start=std::chrono::steady_clock::now();
        watchAllocations=true;
        for(int off=0;off<total;){
            int size=std::min(stride,total-off);
            // Break before knob changes to compare the same score at every callback size.
            for(int edge:{28000,52000,60000})if(off<edge)size=std::min(size,edge-off);
            if(off==28000 && reverse)d.controls->values[Stride+Reverse]=1;
            if(off==52000 && reverse)d.controls->values[Stride+Reverse]=0;
            for(int i=0;i<size;++i){
                const int pos=off+i;
                sig[i]=(pos>=15000 && pos<15140)?.65f:pos>=38000 && pos<38120?-.55f:0.f;
                hint[i]=hold&&(pos==19300||pos==59000);
                clk[i].tempo=drift&&pos>=60000?90.:120.;
            }
            d.process({size,{},in,out,right,outRight,nullptr,clk});
            std::copy_n(out[OutA],size,t.a.begin()+off);std::copy_n(out[OutB],size,t.b.begin()+off);
            std::copy_n(out[SendB],size,t.send.begin()+off);off+=size;
        }
        watchAllocations=false;check(allocations==before,"Twin loops render does not allocate");
        if(!hold&&!reverse)std::printf("Twin loops: %.2f%% of real time\n",100.*std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()/(total/48000.));
        return t;
    };
    auto baseline=run(false,false,24),held=run(true,false,19),flipped=run(true,true,24,true);
    auto peak=[](const auto& samples,int first,int last){
        float x=0;for(int i=first;i<last;++i)x=std::max(x,std::abs(samples[i]));return x;};
    check(peak(baseline.a,0,18004)==0 && peak(baseline.a,18004,18144)>.1f,"A returns one eighth of the ping period after the burst plus four codec frames");
    check(peak(baseline.b,0,21004)==0 && peak(baseline.b,21004,21144)>.1f,"A input normals to B, returning at twice A's delay");
    check(baseline.b==baseline.send,"Wet mix equals the independent send");
    check(held.a==baseline.a,"Holding B leaves A sample-identical");
    check(peak(baseline.b,26900,27300)<.02f && peak(held.b,26900,27300)>.1f,"Hold captures and replays B after feedback is zero");
    check(held.b!=flipped.b && flipped.a!=flipped.b,"Reverse and tempo changes exercise separate loop heads");
    auto split=run(true,true,7,true);check(split.a==flipped.a && split.b==flipped.b,"Firmware groups are independent of callback length");
}
}
