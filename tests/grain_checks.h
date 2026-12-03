#pragma once
// Request 216: grain sampler checks (docs/architecture/GRAIN_SAMPLER.md).
#include "../src/modular/grain_sampler.h"
#include <chrono>
namespace {
void grainChecks(){
    const auto stereo=decodeWave(fixture(16,2));
    check(stereo->left.size()==128&&std::abs(stereo->left[0]-.5f)<1e-3f&&std::abs(stereo->right[0]+.25f)<1e-3f&&std::abs(stereo->mono[0]-.125f)<1e-3f,
          "A stereo WAV keeps both channels as well as the mono mix");
    check(decodeWave(fixture(16,1))->left.empty(),"A mono WAV keeps one channel");
    const auto vowels=vowelSample();
    check(vowels->left.size()==size_t(6*48000)&&vowels->left!=vowels->right&&vowelSample()->left==vowels->left,"Built-in vowels are stereo and identical every time");
    float vowelPeak=0;for(float x:vowels->left)vowelPeak=std::max(vowelPeak,std::abs(x));
    check(vowelPeak>.5f&&vowelPeak<=.81f,"Built-in vowels are normalised");

    auto graph=[](std::vector<std::pair<std::string,float>> p){GraphSpec g;g.nodes={{"grain","sample.grain",std::move(p)}};g.outputs={{"grain","out"}};return g;};
    struct Take{std::vector<float> left,right;float scan=-1,active=0;};
    auto play=[](const GraphSpec& g,const SamplePtr& s,double seconds,double gateSeconds){
        Runtime r(g,s?SampleBank{{"grain",s}}:SampleBank{});
        Take t;t.left.resize(size_t(seconds*48000));t.right.resize(t.left.size());
        const size_t gateEnd=size_t(gateSeconds*48000);
        for(size_t i=0;i<t.left.size();i+=quantum){const int n=int(std::min<size_t>(quantum,t.left.size()-i));
            r.render(t.left.data()+i,t.right.data()+i,n,{60,.8f,i<gateEnd,i==0});
            t.active=std::max(t.active,r.controls("grain")->meters[kGrainActive].load());}
        t.scan=r.controls("grain")->meters[kGrainScan].load();
        return t;
    };
    auto rms=[](const std::vector<float>& x,size_t from,size_t to){double s=0;for(size_t i=from;i<to;++i)s+=double(x[i])*x[i];return std::sqrt(s/double(std::max<size_t>(1,to-from)));};
    auto finite=[](const Take& t){float peak=0;for(size_t i=0;i<t.left.size();++i){if(!std::isfinite(t.left[i])||!std::isfinite(t.right[i]))return -1.f;peak=std::max({peak,std::abs(t.left[i]),std::abs(t.right[i])});}return peak;};

    {const auto silent=play(graph({}),{},1,1);check(rms(silent.left,0,silent.left.size())==0,"No recording, no sound");}
    for(float mode:{0.f,1.f}){
        const auto t=play(graph({{"mode",mode},{"release",.05f}}),vowels,4,3);
        const float peak=finite(t);
        check(peak>0&&peak<1.f,mode?"Cloud mode stays finite and below full scale":"Grains mode stays finite and below full scale");
        check(rms(t.left,48000,144000)>.01&&rms(t.right,48000,144000)>.01,mode?"Cloud mode sounds on both channels":"Grains mode sounds on both channels");
        bool differ=false;for(size_t i=48000;i<144000&&!differ;++i)differ=std::abs(t.left[i]-t.right[i])>1e-4f;
        check(differ,"Spread and the stereo recording give different channels");
        check(rms(t.left,size_t(3.6*48000),t.left.size())<1e-4,"After release the grains finish and the voice falls silent");
    }
    {
        const auto still=play(graph({{"position",.25f},{"scan",0}}),vowels,1,1);
        check(std::abs(still.scan-.25f)<1e-3f,"Scan 0 holds the read point");
        const auto moving=play(graph({{"position",.25f},{"scan",1}}),vowels,1,1);
        check(std::abs(moving.scan-(.25f+1.f/6.f))<.01f,"Scan 1 advances the read point in real time");
        const auto back=play(graph({{"position",.25f},{"scan",-1}}),vowels,1,1);
        check(std::abs(back.scan-(.25f-1.f/6.f))<.01f,"Negative Scan moves backwards");
    }
    {
        const auto crowded=play(graph({{"size",2},{"density",16},{"mode",1}}),vowels,3,3);
        check(crowded.active<=1.f&&finite(crowded)>0,"The grain pool holds at the longest grains and highest density");
        const auto tiny=play(graph({{"size",.002f},{"density",16},{"pitch",36},{"pitch_spray",12},{"reverse",1}}),vowels,1,1);
        check(finite(tiny)>=0&&finite(tiny)<1.f,"Shortest grains at the highest pitch stay finite");
        const auto a=play(graph({{"mode",1},{"spray",.6f},{"pitch_spray",5}}),vowels,1,1),b=play(graph({{"mode",1},{"spray",.6f},{"pitch_spray",5}}),vowels,1,1);
        check(a.left==b.left,"The same patch renders the same cloud");
    }
    {
        // Polyphony: the mono output into a Voice mixer, played by keyboard events.
        auto voiced=[&](std::vector<std::pair<std::string,float>> p){
            GraphSpec g;g.nodes={{"grain","sample.grain",std::move(p)},{"voices","voice.mix",{{"voices",8},{"level",.55f}}}};
            g.connections={{{"grain","mono"},{"voices","in"}}};g.outputs={{"voices","out"}};
            Runtime r(g,{{"grain",vowels}});std::vector<float> L(96000),R(96000);
            for(size_t i=0;i<L.size();i+=480){NoteEventBlock keys;keys.begin(480);
                if(i==0)for(int k:{57,61,64})keys.push({0,1,uint64_t(k),NoteEventKind::On,k,.8f});
                r.render(L.data()+i,R.data()+i,480,{57,.8f,true,i==0},nullptr,keys.size()?&keys:nullptr);}
            double sum=0;for(size_t i=48000;i<L.size();++i)sum+=double(L[i])*L[i];return std::sqrt(sum/48000);};
        const double quick=voiced({{"attack",.005f}}),slow=voiced({{"mode",0},{"position",.45f},{"size",.32f},{"density",5},{"spray",.08f},{"attack",.9f},{"release",3}});
        std::printf("Grain sampler in a voice group: rms %.4f (fast attack), %.4f (Frozen vowels settings)\n",quick,slow);
        check(quick>.01&&slow>.01,"The grain sampler sounds in a voice group");
    }
    {
        Runtime r(graph({{"mode",1},{"density",16},{"size",.04f}}),{{"grain",vowels}});
        std::array<float,quantum> l{},rr{};
        allocations=0;watchAllocations=true;
        for(int i=0;i<4000;++i)r.render(l.data(),rr.data(),quantum,{60,.8f,true,i==0});
        watchAllocations=false;check(allocations==0,"No allocation while grains play");
    }
    {
        // Eight voices at the highest density with 120 ms grains: 16 grains each on average.
        std::vector<std::unique_ptr<Runtime>> voices;
        for(int v=0;v<8;++v)voices.push_back(std::make_unique<Runtime>(graph({{"mode",1},{"density",16},{"size",.12f}}),SampleBank{{"grain",vowels}}));
        std::array<float,quantum> l{},rr{};const int blocks=10*48000/quantum;
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<blocks;++i)for(int v=0;v<8;++v)voices[size_t(v)]->render(l.data(),rr.data(),quantum,{48+v*3,.8f,true,i==0});
        const double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
        std::printf("Grain sampler: 8 voices x density 16 x 120 ms, 10 s audio in %.3f s (%.1f%% of one core)\n",seconds,seconds*10);
        check(std::all_of(l.begin(),l.end(),[](float v){return std::isfinite(v);}) &&
              std::all_of(rr.begin(),rr.end(),[](float v){return std::isfinite(v);}),"Dense grain render finishes with finite stereo output");
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
        return; // The throughput budget measures the optimised build.
#endif
#endif
        check(seconds<2.5,"Eight dense grain voices use under a quarter of one core");
    }
}
}
