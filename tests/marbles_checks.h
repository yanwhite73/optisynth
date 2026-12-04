#pragma once
// Agate (request 268): the open Marbles firmware behind the rack host.
#include "../src/modular/marbles_module.h"

namespace {
void marblesChecks(){
    using namespace optisynth::marbles_host;
    struct Run { std::vector<std::array<float,Outputs>> out; int allocated=0; };
    // Renders seconds of output. clockHz > 0 patches a 50% square clock into t_clock.
    auto render=[&](std::vector<std::pair<std::string,float>> params,double seconds,uint32_t seed,double clockHz=0,int stride=24){
        NodeSpec n{"agate","mod.random_sampler",std::move(params)};Module m(n,seed);
        std::vector<int> cables(Inputs,0);if(clockHz>0)cables[TClock]=1;m.patched(cables);
        const size_t width=static_cast<size_t>(stride);std::vector<float> clock(width),zero(width);
        std::vector<std::vector<float>> o(Outputs,std::vector<float>(width));
        std::vector<const float*> in(Inputs,zero.data());in[TClock]=clock.data();
        std::vector<float*> outs;for(auto& v:o)outs.push_back(v.data());
        Run r;const int frames=int(seconds*48000);
        for(int off=0;off<frames;off+=stride){
            const int size=std::min(stride,frames-off);
            for(int i=0;i<size;++i)clock[size_t(i)]=clockHz>0&&std::fmod(double(off+i)/48000.*clockHz,1.0)<.5?1.f:0.f;
            AudioBlock b{size,{}};b.inputs=in.data();b.outputs=outs.data();
            const int before=allocations;watchAllocations=true;m.process(b);watchAllocations=false;r.allocated+=allocations-before;
            for(int i=0;i<size;++i){std::array<float,Outputs> f{};for(int k=0;k<Outputs;++k)f[size_t(k)]=o[size_t(k)][size_t(i)];r.out.push_back(f);}
        }
        return r;
    };
    auto rises=[](const Run& r,int output,size_t from=0){
        std::vector<size_t> at;for(size_t i=std::max<size_t>(from,1);i<r.out.size();++i)if(r.out[i][size_t(output)]>.5f&&r.out[i-1][size_t(output)]<=.5f)at.push_back(i);
        return at;
    };
    // Internal clock: Rate at 12 o'clock is 120 BPM, two t2 pulses a second (manual).
    {
        const auto start=std::chrono::steady_clock::now();
        auto r=render({{"rate",.5f}},10.5,1);
        const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        const auto t2=rises(r,T2,24000);
        check(r.allocated==0,"Agate renders without allocating on the audio path");
        check(t2.size()>=19&&t2.size()<=21,"Agate's t2 runs at 120 BPM with Rate at 12 o'clock");
        const auto t1=rises(r,T1,24000),t3=rises(r,T3,24000);
        check(!t1.empty()&&!t3.empty()&&t1.size()+t3.size()>=t2.size()-2&&t1.size()+t3.size()<=t2.size()+2,
              "Coin toss sends each t2 pulse to t1 or t3");
        bool finite=true;for(const auto& f:r.out)for(float v:f)finite=finite&&std::isfinite(v)&&std::abs(v)<=1.f;
        check(finite,"Agate's outputs stay within +-5 V");
        std::printf("Agate: t2 %zu, t1 %zu, t3 %zu pulses in 10 s; %.3f%% of real time\n",t2.size(),t1.size(),t3.size(),100.*seconds/10.5);
    }
    // External clock at 4 Hz: after the ramp extractor has learnt the period (about four input pulses; the
    // first t2 pulse after the start comes at 1 s), t2 follows it at 1:1 with Rate at 12 o'clock.
    {
        auto r=render({{"rate",.5f}},10.5,2,4.0);
        const auto t2=rises(r,T2,72000);
        bool steady=t2.size()>=35;
        for(size_t k=1;k<t2.size();++k)steady=steady&&std::abs(double(t2[k]-t2[k-1])-12000.)<=48.;
        check(steady&&t2.size()<=37,"t2 locks to an external clock at 1:1 with Rate at 12 o'clock");
        const auto first=rises(r,T2,48);
        std::printf("Agate: external 4 Hz clock: first t2 after the start at %.3f s; %zu pulses from 1.5 to 10.5 s\n",first.empty()?-1.:double(first[0])/48000.,t2.size());
    }
    // X Range 0 to +5 V and 0 to +2 V.
    {
        auto five=render({{"x_range",1},{"spread",.7f}},6,3),two=render({{"x_range",0},{"spread",.7f}},6,3);
        float lo5=1,hi5=-1,lo2=1,hi2=-1;
        for(size_t i=24000;i<five.out.size();++i)for(int x:{X1,X2,X3}){lo5=std::min(lo5,five.out[i][size_t(x)]);hi5=std::max(hi5,five.out[i][size_t(x)]);lo2=std::min(lo2,two.out[i][size_t(x)]);hi2=std::max(hi2,two.out[i][size_t(x)]);}
        check(lo5>=-1e-4f&&hi5<=1.0001f&&hi5>.3f,"X Range 0 to +5 V");
        check(lo2>=-1e-4f&&hi2<=.4001f&&hi2>.1f,"X Range 0 to +2 V");
    }
    // Steps clockwise quantise X to the scale: every X2 value is a C major note.
    {
        auto r=render({{"x_range",1},{"steps",.8f},{"spread",.6f},{"scale",0}},8,4);
        const int major[]={0,2,4,5,7,9,11};int off=0,values=0;
        for(size_t i=48000;i<r.out.size();i+=480){
            const double semis=double(r.out[i][X2])*5.0*12.0;const double near=std::round(semis);
            const int pc=((int(near)%12)+12)%12;++values;
            if(std::abs(semis-near)>.02||std::find(std::begin(major),std::end(major),pc)==std::end(major))++off;
        }
        check(values>100&&off==0,"Steps clockwise quantises X to the major scale");
    }
    // Deja vu locked with Length at 0.38 (marbles.cc loop_length: 4 decisions): X2 repeats every 4 t2 steps.
    {
        auto x2At=[&](const Run& r){std::vector<float> v;for(size_t at:rises(r,T2,0))if(at+96<r.out.size())v.push_back(r.out[at+96][X2]);return v;};
        auto locked=x2At(render({{"x_deja_vu",2},{"length",.38f},{"steps",.5f}},12,5));
        auto free=x2At(render({{"x_deja_vu",0},{"length",.38f},{"steps",.5f}},12,5));
        bool repeats=locked.size()>16,differs=false;
        for(size_t k=4;k+4<locked.size();++k)repeats=repeats&&locked[k]==locked[k+4];
        for(size_t k=4;k+4<free.size();++k)differs=differs||free[k]!=free[k+4];
        check(repeats,"Deja vu locked loops X over 4 steps");
        check(differs,"Deja vu off keeps drawing new values");
    }
    // Callback length does not change the output (same seed).
    {
        auto a=render({{"jitter",.3f},{"x_deja_vu",1},{"deja_vu",.3f}},3,6,0,24),b=render({{"jitter",.3f},{"x_deja_vu",1},{"deja_vu",.3f}},3,6,0,7);
        check(a.out==b.out,"Agate output is independent of callback length");
    }
    // Through the rack graph.
    {
        GraphSpec g;g.nodes={{"agate","mod.random_sampler",{}},{"osc","osc.macro",{}}};
        g.connections={{{"agate","x1"},{"osc","v_oct"}},{{"agate","t1"},{"osc","trig"}}};g.outputs={{"osc","out"}};
        bool built=true;try{Runtime r(g);}catch(const std::exception& e){built=false;std::printf("Agate graph: %s\n",e.what());}
        check(built,"Agate builds in the rack graph and patches into Weft");
    }
}
}
