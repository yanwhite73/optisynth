#pragma once
// Twill (request 268): the open Warps meta-modulator firmware behind the rack host.
#include "../src/modular/warps_module.h"

namespace {
void warpsChecks(){
    using namespace optisynth::warps_host;
    // Render seconds of audio with sines on the patched inputs; returns the main output.
    auto render=[&](std::vector<std::pair<std::string,float>> params,bool carrier,bool modulator,float fc,float fm,int frames,int* allocated=nullptr,int stride=24){
        NodeSpec n{"warps","fx.meta_modulator",std::move(params)};Module m(n);
        std::vector<int> cables(Inputs,0);cables[Carrier]=carrier;cables[Modulator]=modulator;m.patched(cables);
        std::vector<float> c(24),md(24),zero(24),o(24),a(24),out;
        std::vector<const float*> in(Inputs,zero.data());in[Carrier]=c.data();in[Modulator]=md.data();
        float* outs[]={o.data(),a.data()};
        int before=allocations;
        for(int off=0;off<frames;off+=stride){
            const int size=std::min(stride,frames-off);
            for(int i=0;i<size;++i){const double t=double(off+i)/48000.;c[size_t(i)]=.8f*float(std::sin(6.283185307*fc*t));md[size_t(i)]=.8f*float(std::sin(6.283185307*fm*t));}
            AudioBlock b{size,{}};b.inputs=in.data();b.outputs=outs;
            watchAllocations=true;m.process(b);watchAllocations=false;
            for(int i=0;i<size;++i)out.push_back(o[size_t(i)]);
        }
        if(allocated)*allocated=allocations-before;
        return out;
    };
    auto power=[](const std::vector<float>& x,double hz,size_t from){   // Goertzel power at hz
        const double w=6.283185307*hz/48000.,cw=2*std::cos(w);double s1=0,s2=0;
        for(size_t i=from;i<x.size();++i){const double s=double(x[i])+cw*s1-s2;s2=s1;s1=s;}
        return (s1*s1+s2*s2-cw*s1*s2)/double(x.size()-from);
    };
    auto finite=[](const std::vector<float>& x){return std::all_of(x.begin(),x.end(),[](float v){return std::isfinite(v)&&std::abs(v)<3.f;});};
    // Analog ring modulation (algorithm 0.25): 500 Hz x 120 Hz gives 380 and 620 Hz, not 500.
    {
        int allocated=0;const auto start=std::chrono::steady_clock::now();
        auto x=render({{"algorithm",.25f},{"timbre",.5f},{"level1",.8f},{"level2",.8f}},true,true,500,120,48000,&allocated);
        const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        check(allocated==0,"Twill renders without allocating on the audio path");
        check(finite(x),"Twill output stays finite");
        const double sum=power(x,620,4800),diff=power(x,380,4800),carrier=power(x,500,4800);
        check(sum>carrier*4&&diff>carrier*4,"Ring modulation gives the sum and difference frequencies");
        std::printf("Twill: ring modulation 620 Hz / 500 Hz power %.1f; %.2f%% of real time\n",sum/std::max(1e-12,carrier),100.*seconds);
    }
    // Crossfade (algorithm 0, timbre 0): the carrier passes.
    {
        auto x=render({{"algorithm",0},{"timbre",0},{"level1",.8f},{"level2",.8f}},true,true,500,120,24000);
        check(power(x,500,4800)>power(x,120,4800)*4,"Crossfade at timbre 0 passes the carrier");
    }
    // Internal oscillator: it replaces the carrier, AUX carries its raw waveform, and with the Level 1 CV
    // unpatched its note is 60 x Level 1 + 12 + 24 (cv_scaler.cc): Level 1 at 0.5 gives MIDI 66, 370 Hz.
    {
        NodeSpec n{"twill","fx.meta_modulator",{{"algorithm",0},{"timbre",0},{"oscillator",1},{"level1",.5f},{"level2",.8f}}};Module m(n);
        std::vector<int> cables(Inputs,0);cables[Modulator]=1;m.patched(cables);
        std::vector<float> md(24),zero(24),o(24),a(24),aux,out;
        std::vector<const float*> in(Inputs,zero.data());in[Modulator]=md.data();
        float* outs[]={o.data(),a.data()};
        for(int off=0;off<24000;off+=24){
            for(int i=0;i<24;++i)md[size_t(i)]=.8f*float(std::sin(6.283185307*120*double(off+i)/48000.));
            AudioBlock b{24,{}};b.inputs=in.data();b.outputs=outs;m.process(b);
            aux.insert(aux.end(),a.begin(),a.end());out.insert(out.end(),o.begin(),o.end());
        }
        double e=0;for(size_t i=4800;i<out.size();++i)e+=double(out[i])*out[i];
        check(e/double(out.size()-4800)>1e-4,"The internal oscillator sounds with the carrier unpatched");
        const double at=power(aux,369.99,4800),below=power(aux,329.63,4800),above=power(aux,415.3,4800);
        check(at>below*20&&at>above*20,"AUX carries the internal oscillator at the note Level 1 sets (370 Hz)");
        check(std::abs(m.parameters().note-66.f)<.01f,"Level 1 at 0.5 with its CV unpatched sets note 66");
    }
    // Frequency shifter, external carrier: single-sideband product. Carrier 300 Hz, modulator 1 kHz,
    // Timbre fully up selects the upper sideband (1.3 kHz) over the lower (700 Hz) and the input.
    {
        auto x=render({{"mode",1},{"oscillator",0},{"timbre",1},{"level1",0},{"level2",1}},true,true,300,1000,48000);
        const double upper=power(x,1300,9600),lower=power(x,700,9600),input=power(x,1000,9600);
        check(finite(x)&&upper>lower*4&&upper>input*4,"The frequency shifter gives the upper sideband at Timbre fully up");
        std::printf("Twill: frequency shifter upper/lower sideband power %.1f\n",upper/std::max(1e-12,lower));
    }
    // Vocoder (algorithm 1) and callback size.
    {
        auto x=render({{"algorithm",1},{"timbre",.5f},{"level1",.8f},{"level2",.8f}},true,true,220,330,24000);
        check(finite(x),"The vocoder stays finite");
        auto a=render({{"algorithm",.5f}},true,true,300,200,12000,nullptr,24),b=render({{"algorithm",.5f}},true,true,300,200,12000,nullptr,7);
        check(a==b,"Twill output is independent of callback length");
    }
    // Through the rack graph.
    {
        GraphSpec g;g.nodes={{"warps","fx.meta_modulator",{{"oscillator",1}}}};g.outputs={{"warps","out"}};
        bool built=true;try{Runtime r(g);}catch(const std::exception&){built=false;}
        check(built,"Twill builds in the rack graph");
    }
}
}
