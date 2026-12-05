#pragma once
// Skein (request 299): the open Braids firmware behind the rack host.
#include "../src/modular/skein_module.h"

namespace {
void skeinChecks(){
    using namespace optisynth::skein;
    struct Options { float voct=0; double trigHz=0; int stride=24; };
    // Renders seconds of output; trigHz > 0 patches a 10 ms trigger into TRIG at that rate.
    auto render=[&](std::vector<std::pair<std::string,float>> params,double seconds,Options o,int* allocated=nullptr){
        NodeSpec n{"skein","osc.skein",std::move(params)};Module m(n);
        std::vector<int> cables(Inputs,0);cables[VOct]=1;if(o.trigHz>0)cables[Trig]=1;m.patched(cables);
        const size_t width=static_cast<size_t>(o.stride);
        std::vector<float> trig(width),voct(width,o.voct/5.f),zero(width),out(width),all;
        std::vector<const float*> in(Inputs,zero.data());in[Trig]=trig.data();in[VOct]=voct.data();
        float* outs[]={out.data()};
        const int frames=int(seconds*48000);int before=allocations;
        for(int off=0;off<frames;off+=o.stride){
            const int size=std::min(o.stride,frames-off);
            for(int i=0;i<size;++i)trig[size_t(i)]=o.trigHz>0&&std::fmod(double(off+i)/48000.*o.trigHz,1.0)<.01*o.trigHz?1.f:0.f;
            AudioBlock b{size,{}};b.inputs=in.data();b.outputs=outs;
            watchAllocations=true;m.process(b);watchAllocations=false;
            all.insert(all.end(),out.begin(),out.begin()+size);
        }
        if(allocated)*allocated=allocations-before;
        return all;
    };
    auto rms=[](const std::vector<float>& x,size_t from,size_t to){double e=0;for(size_t i=from;i<to&&i<x.size();++i)e+=double(x[i])*x[i];return std::sqrt(e/double(std::max<size_t>(1,std::min(to,x.size())-from)));};
    // Fundamental from upward zero crossings, interpolated, over the last second.
    auto frequency=[](const std::vector<float>& x){
        std::vector<double> at;for(size_t i=x.size()-48000;i<x.size();++i)if(x[i-1]<0&&x[i]>=0)at.push_back(double(i-1)+double(-x[i-1])/double(x[i]-x[i-1]));
        return at.size()>2?48000.*double(at.size()-1)/(at.back()-at.front()):0.;
    };
    // Every model renders finite audio, without allocating, and none is silent when struck.
    {
        int silent=0,bad=0,allocated=0;double worst=0;std::string slowest,quiet;
        for(int model=0;model<=46;++model){
            const auto start=std::chrono::steady_clock::now();int a=0;
            auto x=render({{"model",float(model)},{"timbre",.4f},{"color",.6f}},1.0,{0,4,24},&a);
            const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
            allocated+=a;
            if(seconds>worst){worst=seconds;slowest=modelNames()[size_t(model)];}
            if(!std::all_of(x.begin(),x.end(),[](float v){return std::isfinite(v)&&std::abs(v)<=1.5f;}))++bad;
            if(rms(x,4800,x.size())<1e-3){++silent;quiet+=modelNames()[size_t(model)]+"; ";}
        }
        check(allocated==0,"Skein renders all 47 models without allocating on the audio path");
        check(bad==0,"Every Skein model stays finite and within range");
        if(silent)std::printf("Skein: silent models: %s\n",quiet.c_str());
        check(silent==0,"Every Skein model sounds when struck");
        std::printf("Skein: heaviest model %s, %.2f%% of real time\n",slowest.c_str(),100.*worst);
    }
    // Pitch: a sine (FOLD at Timbre 0, Color 0) at 0 V with Coarse at noon plays C4; +1 V doubles it.
    {
        const double c4=frequency(render({{"model",3},{"timbre",0},{"color",0}},2,{0,0,24}));
        const double c5=frequency(render({{"model",3},{"timbre",0},{"color",0}},2,{1,0,24}));
        check(std::abs(c4/261.626-1)<.005,"0 V at Coarse noon plays C4");
        check(std::abs(c5/c4-2)<.01,"V/OCT tracks one octave per volt");
        std::printf("Skein: 0 V %.2f Hz, 1 V %.2f Hz\n",c4,c5);
    }
    // Quantizer: Ionian with root C moves 1.56 semitones (0.13 V) to D.
    {
        const double d=frequency(render({{"model",3},{"timbre",0},{"color",0},{"quantizer",2}},2,{.13f,0,24}));
        check(std::abs(d/293.665-1)<.005,"The quantizer moves pitch to the scale");
    }
    // Sample-rate reduction: holding each sample for 24 ticks (the 4 kHz setting) images a C4 sine around
    // 4 kHz. The image at 4000 - 261.6 Hz is far stronger than in the clean render.
    {
        auto power=[](const std::vector<float>& x,double hz){const double w=6.283185307*hz/48000.,cw=2*std::cos(w);double s1=0,s2=0;
            for(size_t i=4800;i<x.size();++i){const double v=double(x[i])+cw*s1-s2;s2=s1;s1=v;}return (s1*s1+s2*s2-cw*s1*s2)/double(x.size()-4800);};
        const double image=4000.-261.626;
        const double clean=power(render({{"model",3},{"timbre",0},{"color",0}},1,{0,0,24}),image);
        const double crushed=power(render({{"model",3},{"timbre",0},{"color",0},{"rate",0}},1,{0,0,24}),image);
        check(crushed>clean*100,"The 4 kHz rate setting images the signal around 4 kHz");
        std::printf("Skein: 4 kHz rate image at %.0f Hz %.1f dB above the clean render\n",image,10*std::log10(crushed/std::max(1e-20,clean)));
    }
    // AD envelope on the VCA: loud after a trigger, quiet once it has decayed.
    {
        auto x=render({{"model",0},{"env_vca",1},{"env_decay",4}},2,{0,.5,24});
        check(rms(x,480,4800)>rms(x,80000,95000)*10,"The AD envelope gates the output when routed to the VCA");
    }
    // Plucked string. Selecting the model strikes it once (MacroOscillator::set_shape, as at power-on);
    // after that only TRIG plucks: the second trigger at 1 s renews the string, an unpatched TRIG does not.
    {
        auto struck=render({{"model",28}},1.2,{0,1,24}),unstruck=render({{"model",28}},1.2,{0,0,24});
        const double before=rms(struck,43200,48000),after=rms(struck,48600,53400);
        check(after>.01&&after>before*2,"TRIG plucks the string again");
        check(rms(unstruck,48600,53400)<=rms(unstruck,43200,48000)*1.05,"Without TRIG the string only decays");
    }
    // Callback length does not change the output.
    {
        auto a=render({{"model",25},{"timbre",.5f}},1,{.2f,2,24}),b=render({{"model",25},{"timbre",.5f}},1,{.2f,2,7});
        check(a==b,"Skein output is independent of callback length");
    }
    // Through the rack graph, played by notes through a voice mixer.
    {
        GraphSpec g;g.nodes={{"skein","osc.skein",{{"model",28}}},{"voices","voice.mix",{}}};
        g.connections={{{"skein","out"},{"voices","in"}}};g.outputs={{"voices","out"}};
        bool built=true;try{Runtime r(g);}catch(const std::exception& e){built=false;std::printf("Skein graph: %s\n",e.what());}
        check(built,"Skein builds in the rack graph behind a voice mixer");
    }
}
}
