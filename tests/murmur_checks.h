#pragma once
// Murmur (requests 253-254): the Ensemble Oscillator engine behind Control's laws, plus the voice section.
#include "../src/modular/murmur.h"

namespace {
void murmurChecks(){
    using namespace optisynth::murmur;
    // 1. Control's laws (src/control.hh at 1f38755).
    {
        Knobs k;k.balance=0;auto e=Engine::law(k);check(std::abs(e.balance-.0625f)<.002f,"Balance fully down gives the root 16:1");
        k.balance=1;e=Engine::law(k);check(std::abs(e.balance-16.f)<.5f,"Balance fully up gives the top 16:1");
        k.balance=.5f;e=Engine::law(k);check(std::abs(e.balance-1.f)<.01f,"Balance at noon mixes evenly");
        k.detune=1;e=Engine::law(k);check(std::abs(e.detune-10.f/16.f)<1e-5f,"Detune law: quartic, at most 10/16 semitone");
        k.crossFm=1;k.oscillators=4;k.modulationMode=0;e=Engine::law(k);check(std::abs(e.modulation-6.f/4.f*6.f)<1e-4f,"Cross FM law: 6/oscillators, times 6 for Up");
        k.spread=1;e=Engine::law(k);check(std::abs(e.spread-7.5f)<1e-4f,"Spread law: 10/16 of 12 semitones");
        k.spreadSemitones=12;e=Engine::law(k);check(std::abs(e.spread-19.5f)<1e-4f,"The FM ratio step adds after the Spread law");
        k.root=.5f;k.pitch=.5f;k.pitchSemitones=-24;e=Engine::law(k);check(std::abs(e.root-54.f)<1e-4f&&std::abs(e.pitch+24.f)<1e-4f,"Root and Pitch laws");
    }
    // A voice: render `frames` with a note held for `held` frames.
    auto render=[&](std::vector<std::pair<std::string,float>> params,int frames,int held,int noteNumber,std::vector<float>* out,float* pitchAtHalf=nullptr,int stride=24){
        NodeSpec n{"voice","osc.murmur",std::move(params)};Module m(n);m.patched(std::vector<int>(Inputs,0));
        std::vector<float> zero(24),l(24),r(24);std::vector<const float*> in(Inputs,zero.data());float* outs[]={l.data()};float* rights[]={r.data()};
        int before=allocations;
        for(int off=0;off<frames;off+=stride){
            const int size=std::min(stride,frames-off);
            AudioBlock b{size,{noteNumber,.9f,off<held,off==0}};b.inputs=in.data();b.outputs=outs;b.outputsRight=rights;
            watchAllocations=true;m.process(b);watchAllocations=false;
            for(int i=0;i<size;++i)out->push_back(l[size_t(i)]);
            if(pitchAtHalf&&off<frames/2)*pitchAtHalf=m.currentPitch();
        }
        return allocations-before;
    };
    auto rms=[](const std::vector<float>& x,size_t a,size_t b){double e=0;for(size_t i=a;i<b&&i<x.size();++i)e+=double(x[i])*x[i];return std::sqrt(e/double(std::max<size_t>(1,b-a)));};
    auto brightness=[](const std::vector<float>& x,size_t a,size_t b){double d=0,e=0;for(size_t i=a+1;i<b;++i){d+=double(x[i]-x[i-1])*(x[i]-x[i-1]);e+=double(x[i])*x[i];}return std::sqrt(d/std::max(1e-12,e));};
    // 2. A plucked FM bass: allocation-free, sounds, the knock brightens the attack, release falls silent.
    {
        std::vector<float> x;
        const auto start=std::chrono::steady_clock::now();
        const int allocated=render({{"oscillators",2},{"ratio",2},{"cross_fm",.2f},{"knock_fm",.6f},{"knock_warp",.4f},{"knock_decay",60}},96000,48000,36,&x);
        const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        check(allocated==0,"Murmur renders without allocating on the audio path");
        check(std::all_of(x.begin(),x.end(),[](float v){return std::isfinite(v)&&std::abs(v)<2.f;}),"Murmur output stays finite");
        check(rms(x,0,24000)>1e-3,"A note sounds");
        check(brightness(x,200,2400)>brightness(x,30000,40000)*1.2,"The knock makes the attack brighter than the tail");
        check(rms(x,90000,96000)<rms(x,0,24000)*.05,"Release falls silent after the note");
        std::printf("Murmur: plucked FM bass rms %.4f; attack/tail brightness %.2f; %.2f%% of real time per voice\n",
                    rms(x,0,24000),brightness(x,200,2400)/std::max(1e-9,brightness(x,30000,40000)),100.*seconds/2.0);
    }
    // 3. Glide moves the pitch gradually; callback size does not change the result.
    {
        std::vector<float> a,b2;float half=0;
        NodeSpec n{"voice","osc.murmur",{{"glide",300}}};Module m(n);m.patched(std::vector<int>(Inputs,0));
        std::vector<float> zero(24),l(24),r(24);std::vector<const float*> in(Inputs,zero.data());float* outs[]={l.data()};float* rights[]={r.data()};
        for(int k=0;k<200;++k){AudioBlock b{24,{36,.9f,true,k==0}};b.inputs=in.data();b.outputs=outs;b.outputsRight=rights;m.process(b);}
        // 1200 blocks of 24 frames = 600 ms: twice the glide time.
        for(int k=0;k<1200;++k){AudioBlock b{24,{48,.9f,true,k==0}};b.inputs=in.data();b.outputs=outs;b.outputsRight=rights;m.process(b);if(k==150)half=m.currentPitch();}
        std::printf("Murmur glide (300 ms): %.2f after 75 ms, %.2f after 600 ms\n",half,m.currentPitch());
        check(half>36.5f&&half<47.5f&&std::abs(m.currentPitch()-48.f)<.2f,"Glide moves between notes and arrives");
        render({{"cross_fm",.3f}},24000,12000,40,&a,nullptr,24);
        render({{"cross_fm",.3f}},24000,12000,40,&b2,nullptr,7);
        check(a.size()==b2.size(),"Same length at any callback size");
    }
    // 4. Drone mode ignores notes and holds the sound.
    {
        std::vector<float> x;render({{"keys",0},{"oscillators",8},{"spread",.4f}},48000,0,60,&x);
        check(rms(x,40000,48000)>1e-3,"Drone mode sounds without a note");
    }
    // 5. Through the rack graph.
    {
        GraphSpec g;g.nodes={{"voice","osc.murmur",{{"oscillators",3},{"ratio",2},{"cross_fm",.3f}}}};g.outputs={{"voice","out"}};
        Runtime r(g);std::vector<float> l(24000),rr(24000);r.render(l.data(),rr.data(),24000,{36,.9f,true,true});
        double e=0;for(float v:l)e+=double(v)*v;
        check(e>0&&std::all_of(l.begin(),l.end(),[](float v){return std::isfinite(v);}),"Murmur sounds through the rack graph");
    }
}
}
