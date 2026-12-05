#include "../src/modular/player.h"
#include "../src/modular/rack.h"
#include "../src/modular/murmur.h"   // outside the anonymous namespace below (request 254)
#include "../src/modular/warps_module.h"   // outside the anonymous namespace (request 268)
#include "../src/modular/marbles_module.h"
#include "../src/modular/skein_module.h"
#include "../src/modular/tides_module.h"
#include "../src/modular/spans_module.h"
#include "../src/modular/spans_engine.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <fstream>
#include <filesystem>
#include <new>
#include <stdexcept>
#include <limits>

static bool watchAllocations=false;
static int allocations=0;
void* operator new(std::size_t n) { if(watchAllocations)++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void* operator new[](std::size_t n) {return ::operator new(n);}
void operator delete[](void* p) noexcept {::operator delete(p);}
using namespace optisynth;
namespace {
int checks=0;
void check(bool ok,const char* label){++checks;if(!ok)throw std::runtime_error(label);}
double energy(const std::vector<float>& x) {double e=0;for(float v:x){if(!std::isfinite(v))throw std::runtime_error("nonfinite");e+=v*v;}return e;}
std::vector<float> render(GraphSpec g) {
    Runtime r(g);std::vector<float> x(48000);r.render(x.data(),24000,{48,.8f,true,true});
    r.render(x.data()+24000,24000,{48,.8f,false,false});return x;
}
void wav(const std::string& path,const std::vector<float>& x) {
    std::ofstream o(path,std::ios::binary);
    auto u16=[&](uint16_t v){o.put(v&255);o.put(v>>8);};
    auto u32=[&](uint32_t v){u16(v&65535);u16(v>>16);};
    o.write("RIFF",4);u32(36+x.size()*2);o.write("WAVEfmt ",8);u32(16);u16(1);u16(1);u32(48000);u32(96000);u16(2);u16(16);
    o.write("data",4);u32(x.size()*2);for(float v:x)u16(uint16_t(int16_t(std::clamp(v*.25f,-.95f,.95f)*32767)));
}
}
#include "sample_checks.h"
#include "hand_drum_checks.h"
#include "grain_checks.h"
#include "spectral_checks.h"
#include "sequencer_checks.h"
#include "analog_checks.h"
#include "gate_delay_checks.h"
#include "chord_arp_checks.h"
#include "mixer_meter_checks.h"
#include "twin_loops_checks.h"
#include "carillon_checks.h"
#include "murmur_checks.h"
#include "warps_checks.h"
#include "marbles_checks.h"
#include "skein_checks.h"
#include "tides_checks.h"
#include "spans_rack_checks.h"
#include "prism_checks.h"
#include "granular_tape_checks.h"
#include "physical_resonator_checks.h"
#include "texture_clouds_checks.h"
#include "macro_oscillator_checks.h"
#include "modal_synth_checks.h"
#include "pattern_checks.h"
#include "performance_checks.h"
#include "reference_sequencer_checks.h"
#include "memory_sequence_checks.h"
#include "drum_module_checks.h"
#include "player_layer_checks.h"
int main(int argc,char** argv){try {
    std::filesystem::create_directories("build/fixtures");
    std::filesystem::create_directories("build/auditions/tests");
    {
        const auto registry=moduleRegistry();
        auto prepare=[&](NodeSpec node){
            auto t=std::find_if(registry.begin(),registry.end(),[&](const auto& entry){return entry.id==node.type;});
            return t->create(node,{48000,quantum});
        };
        auto cv=prepare({"scale","mod.polarizer",{{"gain_a",-1},{"gain_b",.5f},{"bias",.25f},{"depth",.75f},{"offset",.125f}}});
        float a[]={1,-1,.5f},b[]={.5f,1,-1},gain[]={1,-1,0},out[3]{};
        const float* inputs[]={a,b,gain};float* outputs[]={out};
        static_cast<AudioModule&>(*cv).process({3,{},inputs,outputs});
        check(out[0]==-.625f && out[1]==-.625f && out[2]==-.125f,"Bipolar CV mix, gain modulation and offset");
        GraphSpec g;
        g.nodes={{"tone","osc.sine",{}},{"filter","filter.morph",{{"cutoff_hz",130.8128f},{"resonance",1}}}};
        g.connections={{{"tone","out"},{"filter","in"}}};g.outputs={{"filter","out"}};
        const auto low=render(g);
        g.nodes.back().parameters.emplace_back("morph",1);
        const auto high=render(g);
        g.nodes.back().parameters.back().second=.5f;
        const auto notch=render(g);
        g.outputs={{"filter","band"}};
        const auto band=render(g);
        check(energy(band)>10 && energy(notch)<.02*energy(band),"Band and notch separate at cutoff");
        double error=0;for(size_t i=0;i<low.size();++i)error+=std::abs(notch[i]-.5*(low[i]+high[i]));
        check(error<.01,"Continuous low-pass to high-pass morph with centred notch");
    }
    {
        GraphSpec graph;
        graph.nodes={{"tone","osc.sine",{}},{"pair","utility.stereo",{}},{"room","fx.prism_tank",{}}};
        graph.connections={{{"tone","out"},{"pair","right"}},{{"pair","out"},{"room","in"}}};
        graph.outputs={{"room","out"}};graph.nodes.back().bypassed=true;
        Runtime rack(graph);
        graph.outputs={{"pair","out"}};Runtime dry(graph);
        std::array<float,1024> left{},right{},refLeft{},refRight{};
        const Note held{57,.8f,true,true};
        rack.render(left.data(),right.data(),1024,held);dry.render(refLeft.data(),refRight.data(),1024,held);
        check(left==refLeft && right==refRight && right!=left,"Bypassed effect returns the exact stereo input from the first sample");
        rack.controls("tone")->bypassed=true;dry.render(refLeft.data(),refRight.data(),1024,{57,.8f,true,false});
        rack.render(left.data(),right.data(),1024,{57,.8f,true,false});
        check(std::abs(right[31]-refRight[31]*.75f)<1.e-6f && std::all_of(right.begin()+128,right.end(),[](float x){return x==0;}),
              "Bypassing a sounding source ramps to silence over 128 samples");
        rack.controls("tone")->bypassed=false;
        rack.render(left.data(),right.data(),1024,{57,.8f,true,false});dry.render(refLeft.data(),refRight.data(),1024,{57,.8f,true,false});
        check(std::equal(right.begin()+128,right.end(),refRight.begin()+128),"Source returns in phase with the uninterrupted reference");
    }
    {
        GraphSpec graph;
        graph.nodes={{"seq","seq.euclidean",{}},{"tone","osc.sine",{}},{"voices","voice.mix",{}}};
        graph.connections={{{"seq","notes"},{"voices","notes"}},{{"tone","out"},{"voices","in"}}};
        graph.outputs={{"voices","out"}};
        Runtime rack(graph);rack.clock.play(true);std::array<float,480> signal{};
        auto gated=[&]{for(int i=0;i<rack.voiceGroupSize();++i)if(rack.voiceNote(i).gate)return true;return false;};
        for(int i=0;i<150 && !gated();++i)rack.render(signal.data(),480,{});
        check(gated(),"Sequencer has a held note before bypass");
        rack.controls("seq")->bypassed=true;rack.render(signal.data(),480,{});
        check(!gated(),"Bypassing a sequencer releases held voices");
        bool muted=true;
        for(int i=0;i<100;++i){rack.render(signal.data(),480,{});muted=muted && !gated();}
        check(muted,"A bypassed running sequencer emits no new notes");
        rack.controls("seq")->bypassed=false;
        for(int i=0;i<150 && !gated();++i)rack.render(signal.data(),480,{});
        check(gated(),"Sequencer resumes on its running clock");
    }
    {
        MasterDynamics dynamics;
        float left=.1f,right=-.05f;
        dynamics.process(left,right,true);
        check(left==.1f && right==-.05f,"Quiet master signal passes at unity");
        left=4;right=-1;dynamics.process(left,right,true);
        check(std::abs(left-MasterDynamics::ceiling)<1e-6f && right==-.25f*left,"First transient is limited with stereo image intact");
        for(int i=0;i<48000;++i){left=.8f;right=.2f;dynamics.process(left,right,true);}
        check(std::abs(left-std::sqrt(.8f*.3548134f))<.002f && right==left*.25f,"Master settles to 2:1 above threshold");
        for(int i=0;i<96000;++i){left=.1f;right=-.04f;dynamics.process(left,right,true);}
        check(std::abs(left-.1f)<1e-5f,"Gain recovers after a loud passage");
        for(int i=0;i<480;++i){left=.8f;right=-.3f;dynamics.process(left,right,false);}
        check(left==.8f && right==-.3f,"Master bypass restores dry stereo");
        left=-1.15f;right=.575f;MasterDynamics::limitDevicePeak(left,right);
        check(std::abs(left+MasterDynamics::ceiling)<1e-6f && right==-.5f*left,"Converted overshoot trims both channels together");
    }
    // At fixed pitch, doubling bubble size halves its oscillation frequency.
    auto drop=[](float size,float decay){
        GraphSpec g;
        g.nodes={{"drop","drum.droplet",{{"size",size},{"decay",decay},{"splash",0},{"rise",0}}}};
        g.outputs={{"drop","out"}};
        return render(g);
    };
    const auto small=drop(1,.5f),large=drop(2,.5f),shortDrop=drop(1,.025f);
    auto crossings=[](const std::vector<float>& x){int n=0;for(int i=1;i<4800;++i)n+=x[i-1]<=0 && x[i]>0;return n;};
    check(std::abs(crossings(small)-2*crossings(large))<=2,"Bubble radius controls the ringing pitch");
    check(energy(small)>8*energy(shortDrop) && energy(shortDrop)>0,"Droplet damping shortens an audible strike");
    auto handStroke=[](float body,float opening,float damp,bool lift,float position=0.f){
        GraphSpec g;g.nodes={{"hand","drum.skin_vessel",{{"body",body},{"opening",opening},{"damp",damp},{"lift",10},{"position",position}}}};
        g.outputs={{"hand","out"}};Runtime r(g);
        std::vector<float> x(24000);
        r.render(x.data(),1440,{48,.85f,true,true});
        r.render(x.data()+1440,int(x.size())-1440,{48,.85f,!lift,false});
        return x;
    };
    auto skin=handStroke(0,1,.2f,true),vessel=handStroke(1,1,.2f,true),sealed=handStroke(1,0,.2f,true);
    check(skin==handStroke(0,0,.2f,true),"Aperture leaves the frame endpoint alone");
    check(vessel!=sealed && vessel!=handStroke(1,1,.2f,false),"Open aperture and hand release affect the vessel tail");
    auto ringCrossings=[](const std::vector<float>& x){int n=0;for(int i=3001;i<8000;++i)n+=x[i-1]<0 && x[i]>=0;return n;};
    check(ringCrossings(vessel)>ringCrossings(sealed)+3,"Uncovering the vessel raises the air mode");
    auto tailEnergy=[](const std::vector<float>& stroke){
        double sum=0;
        for(size_t i=4800;i<9600;++i)sum+=double(stroke[i])*stroke[i];
        return sum;
    };
    check(tailEnergy(vessel)<.55*tailEnergy(sealed),
          "Lifting the hand damps the pitched vessel tail after the bend");
    const auto shellTap=handStroke(1,1,.2f,true,1);
    check(ringCrossings(shellTap)>5*ringCrossings(vessel)
          && tailEnergy(shellTap)/energy(shellTap)>2*tailEnergy(vessel)/energy(vessel),
          "The higher shell tap rings past the low palm thud");
    auto sequencedTap=[](float precedingPosition){
        auto pattern=std::make_shared<PerformanceData>();
        auto& steps=pattern->tracks[0].patterns[0].steps;
        steps[0].on=false;steps[0].cv=precedingPosition;
        steps[1].on=true;steps[1].cv=1;
        GraphSpec g;
        g.nodes={{"pot","drum.skin_vessel",{{"body",1},{"position",0}}},
                 {"mix","voice.mix",{}},{"seq","seq.performance",{},pattern}};
        g.connections={{{"pot","out"},{"mix","in"}},{{"seq","t1_notes"},{"mix","notes"}}};
        g.modulations={{{"seq","t1_cv"},{"pot","position"},1}};
        g.outputs={{"mix","out"}};
        Runtime r(g);r.clock.tempo(92);r.clock.play(true);
        std::vector<float> audio(14000);r.render(audio.data(),int(audio.size()),{});
        return audio;
    };
    const auto steppedTap=sequencedTap(0);
    check(energy(steppedTap)>0 && steppedTap==sequencedTap(1),
          "A finger stroke takes its position from the new step at the note offset");
    check(energy(skin)>2*energy(handStroke(0,1,1,true)) && energy(vessel)>0,"Hand damping absorbs membrane energy");
    auto energySpanMs=[](const std::vector<float>& audio){
        const double total=energy(audio);double sum=0;int start=-1;
        for(int i=0;i<int(audio.size());++i){
            sum+=double(audio[i])*audio[i];
            if(start<0 && sum>=total*.05)start=i;
            if(sum>=total*.95)return (i-start)/48.;
        }
        return 0.;
    };
    const auto openSpan=energySpanMs(handStroke(0,1,.04f,true));
    const auto mutedSpan=energySpanMs(handStroke(0,1,.64f,true));
    check(openSpan>=193 && openSpan<=287 && mutedSpan>=100 && mutedSpan<=141,
          "Open and damped frame strokes reach measured VCSL energy-duration ranges");
    twinLoopsChecks();
    carillonChecks();
    murmurChecks();
    warpsChecks();
    marblesChecks();
    skeinChecks();
    tidesChecks();
    spansRackChecks();
    prismChecks();
    granularTapeChecks();
    physicalResonatorChecks();
    textureCloudsChecks();
    macroOscillatorChecks();
    modalSynthChecks();
    drumModuleChecks();
    playerLayerChecks();
    gateDelayChecks();
    mixerMeterChecks();
    chordArpChecks();
    if(argc==2 && std::string(argv[1])=="--gate-delay"){std::printf("%d device checks passed\n",checks);return 0;}
    analogChecks();
    sequencerChecks();patternChecks();performanceChecks();referenceSequencerChecks();memorySequenceChecks();
    spectralChecks();
    sampleChecks();handDrumChecks();grainChecks();
    for(int i=0;i<4;++i){auto g=rackPreset(i);validateRack(g);auto x=render(g);check(energy(x)>1e-6,"Rack starter audible");check(x==render(g),"Rack starter deterministic");wav("build/auditions/tests/rack-"+std::to_string(i)+".wav",x);}
    for(const auto* source:{"osc.variable","osc.sine"})for(const auto* filter:{"mutable.lowpass","mutable.bandpass","mutable.highpass"}){
        auto g=instrumentPatch(source,"spectral.adsr",filter,true,true);Runtime r(g);
        std::array<float,257> block{};
        for(int extreme=0;extreme<2;++extreme){
            for(const auto& n:g.nodes){auto c=r.controls(n.id);if(!c)continue;const auto& ps=panel(n.type).parameters;for(size_t j=0;j<ps.size();++j)c->values[j]=extreme?ps[j].maximum:ps[j].minimum;}
            allocations=0;watchAllocations=true;bool finite=true;
            for(int k=0;k<200;++k){r.render(block.data(),block.size(),{extreme?127:0,1,true,k==0});for(float v:block)finite&=std::isfinite(v);}
            watchAllocations=false;check(finite&&allocations==0,"New oscillator/filter extremes finite without allocation");
        }
    }
    {
        auto g=rackPreset(2);Runtime r(g);auto c=r.controls("resonator");std::array<float,10000> block{};
        for(int extreme=0;extreme<2;++extreme){const auto& ps=panel("modal.resonator").parameters;for(size_t j=0;j<ps.size();++j)c->values[j]=extreme?ps[j].maximum:ps[j].minimum;
            allocations=0;watchAllocations=true;r.render(block.data(),block.size(),{extreme?127:0,1,true,true});watchAllocations=false;
            check(allocations==0&&std::all_of(block.begin(),block.end(),[](float v){return std::isfinite(v);}),"External resonator bounds and allocation");
        }
        g=rackPreset(3);Runtime pair(g);auto a=pair.controls("source"),b=pair.controls("second");a->values[0]=12;
        check(a!=b&&b->values[0].load()==7.05f,"Two oscillator instances have independent controls");
        auto before=render(g);g.nodes.push_back({"dormant","modal.resonator",{}});validateRack(g);
        Runtime dormant(g);check(!dormant.controls("dormant")&&render(g)==before,"Unused resonator unconstructed and silent");
        g.nodes.back().parameters={{"brightness",2}};bool rejected=false;try{validateRack(g);}catch(const std::invalid_argument&){rejected=true;}check(rejected,"Dormant parameters validated");
        g=rackPreset(0);g.outputs={{"envelope","out"}};rejected=false;try{validateRack(g);}catch(const std::invalid_argument&){rejected=true;}check(rejected,"Control signal cannot become audio root");
        // Low and high outputs should discriminate a low sine at a high cutoff.
        auto lp=instrumentPatch("osc.sine","spectral.adsr","mutable.lowpass",false,false);
        auto hp=instrumentPatch("osc.sine","spectral.adsr","mutable.highpass",false,false);
        check(energy(render(lp))>energy(render(hp))*100,"Mutable low/high filter responses differ correctly");
        auto plain=instrumentPatch("osc.variable","spectral.adsr","filter.bypass",false,false);
        auto sync=plain;sync.nodes[0].parameters={{"sync",3}};
        check(render(plain)!=render(sync),"Hard sync changes oscillator sound");
    }
    for(int preset:{1,2}){
        const auto base=rackPreset(preset);
        const auto dry=render(base);
        for(const char* port:{"mat","bright","decay"}){
            auto patch=base;
            patch.nodes.push_back({"lfo","mod.lfo",{{"depth",0.f}}});
            setRackConnection(patch,{preset==1?"source":"resonator",port},{"lfo","out"});
            check(render(patch)==dry,"Zero CV preserves original modal render");
            patch.nodes.back().parameters={{"depth",.35f}};
            const auto wet=render(patch);
            double difference=0;
            for(size_t i=0;i<wet.size();++i)difference+=std::abs(wet[i]-dry[i]);
            check(difference>0.01 && energy(wet)>0,"Modal CV input changes the rendered sound");
        }
    }
    {
        auto g=rackPreset(2);
        g.nodes.push_back({"meter","mod.lfo",{{"rate",1},{"depth",.6f}}});
        g.modulations.push_back({{"meter","out"},{"resonator","brightness"},.2f});
        Runtime r(g);std::vector<float> quarter(12000);
        r.render(quarter.data(),int(quarter.size()),{});
        const auto meter=r.controls("meter");
        check(std::abs(meter->lfoOutput.load()-.6f)<.001f,"Panel reads the rendered LFO at its positive peak");
        r.render(quarter.data(),int(quarter.size()),{});
        check(std::abs(meter->lfoOutput.load())<.001f,"Panel follows the same LFO back to zero");
    }
    {
        // The third LFO uses a cable into the voice group. Its neighbours use
        // matrix routes, as in Prism afterimage after splitting and adding LFOs.
        GraphSpec g;
        g.nodes={{"strike","modal.voice",{}},{"voices","voice.mix",{{"voices",4}}}};
        g.connections={{{"strike","out"},{"voices","in"}}};
        g.outputs={{"voices","out"}};
        for(int i=1;i<=4;++i){
            const auto id="lfo"+std::to_string(i);
            g.nodes.push_back({id,"mod.lfo",{{"rate",float(i)}}});
            if(i==3)g.connections.push_back({{id,"out"},{"strike","mat"}});
            else g.modulations.push_back({{id,"out"},{"strike","brightness"},.05f});
        }
        Runtime r(g);
        std::vector<float> scratch(48000);
        int elapsed=0;
        auto advance=[&](int frames){r.render(scratch.data(),frames,{});elapsed+=frames;};
        auto key=[&](int pitch,bool on){
            NoteEventBlock keys;keys.begin(quantum);
            auto event=keyEvent(pitch,on);event.offset=7;keys.push(event);
            float left[quantum],right[quantum];r.render(left,right,quantum,{},nullptr,&keys);elapsed+=quantum;
        };
        auto checkFree=[&]{
            for(int i=1;i<=4;++i){
                const auto handle=r.controls("lfo"+std::to_string(i));
                const double expected=std::sin(6.283185307179586*i*(elapsed-1)/48000.);
                check(handle && std::abs(handle->lfoOutput.load()-expected)<.0001,
                      "All four active LFOs follow audio time across polyphonic note allocation");
            }
        };
        advance(3100);checkFree();
        key(48,true);checkFree();advance(1300);key(55,true);checkFree();
        key(48,false);key(55,false);advance(48000);checkFree();key(62,true);checkFree();
        r.controls("lfo3")->values[3]=1;
        key(65,true);
        const double reset=std::sin(6.283185307179586*3*(quantum-7-1)/48000.);
        check(std::abs(r.controls("lfo3")->lfoOutput.load()-reset)<.0001,
              "Reset-enabled cabled LFO restarts at the note event sample");
        r.controls("lfo3")->values[3]=0;advance(883);checkFree();
    }
    for(const auto* source:{"modal.voice","drum.analog"}) {
        auto g=instrumentPatch(source,"spectral.ahdsfr","filter.bypass",false,false);
        Runtime r(g);check(r.activeModules()==2,"Dormant envelope and VCA excluded");
        check(!r.controls("envelope"),"No dormant controls allocated");
        auto x=render(g);check(energy(x)>1e-6,"Source audible");
        check(x==render(g),"Deterministic retrigger and recall");
        wav(std::string("build/auditions/tests/")+source+".wav",x);
        g.nodes[0].parameters={{"decay",.9f}};
        auto y=render(g);double delta=0;for(size_t i=0;i<x.size();++i)delta+=std::abs(x[i]-y[i]);
        check(delta>1,"Contextual decay changes audio");
        for(const auto* filter:{"spectral.lowpass","spectral.highpass","spectral.bandpass","spectral.notch"}) {
            g=instrumentPatch(source,"spectral.adsr",filter,true,true);
            Runtime live(g);auto c=live.controls("source");auto f=live.controls("filter");
            std::array<float,257> block{};
            for(int extreme=0;extreme<2;++extreme) {
                for(size_t i=0;i<panel(source).parameters.size();++i)c->values[i]=extreme?panel(source).parameters[i].maximum:panel(source).parameters[i].minimum;
                for(size_t i=0;i<panel(filter).parameters.size();++i)f->values[i]=extreme?panel(filter).parameters[i].maximum:panel(filter).parameters[i].minimum;
                allocations=0;watchAllocations=true;
                for(int k=0;k<100;++k){live.render(block.data(),block.size(),{extreme?127:0,1,true,k==0});for(float v:block)if(!std::isfinite(v))std::abort();}
                watchAllocations=false;check(allocations==0,"No allocation in audio render at extremes");
            }
        }
    }
    {
        auto patch=instrumentPatch("osc.sine","spectral.adsr","filter.bypass",true,false);
        for(auto& node:patch.nodes)if(node.id=="envelope")node.parameters={{"attack",.005f},{"sustain",1.f},{"release",.01f}};
        Player player;
        std::vector<float> block(48000);
        auto renderSecond=[&]{player.collect();player.render(block.data(),int(block.size()));return energy(block);};
        auto install=[&]{player.publish(std::make_unique<Runtime>(patch));};
        install();
        check(renderSecond()<1e-8,"Idle keyboard rack is silent before Generate requests its audition");
        player.auditionGenerated(false);
        check(renderSecond()>1 && renderSecond()>1 && renderSecond()>1,"A generated keyboard rack auditions all three notes");
        check(renderSecond()<1e-6 && !player.playing.load(),"Audition releases the voice and leaves transport stopped");
        install();player.auditionGenerated(false);
        renderSecond();player.note(72,true);
        for(int i=0;i<4;++i)renderSecond();
        check(energy(block)>1,"A held performance note takes over and survives the end of the audition");
        player.note(72,false);
        install();player.auditionGenerated(false);install();
        renderSecond();
        check(renderSecond()<1e-6,"Replacing a queued generated rack cancels its audition");
    }
    {
        // Request 206: voice groups play from key events, so the audition must send them as well as the mono note.
        Player player;std::vector<float> block(48000);
        auto renderSecond=[&]{player.collect();player.render(block.data(),int(block.size()));return energy(block);};
        player.publish(std::make_unique<Runtime>(padPatch(0)));
        check(renderSecond()<1e-8,"An idle analog pad is silent before its audition");
        player.auditionGenerated(false);
        double heard=0;for(int i=0;i<3;++i)heard+=renderSecond();
        check(heard>1e-3,"A generated analog pad auditions through its voice group");
    }
    auto g=instrumentPatch("modal.voice","spectral.ahdsfr","spectral.lowpass",true,true);
    Runtime r(g);check(r.activeModules()==4,"One shared envelope for amplitude and filter");
    auto e=r.controls("envelope");e->values[5]=0;
    std::array<float,10000> b{};r.render(b.data(),b.size(),{48,.8f,true,true});
    r.render(b.data(),b.size(),{48,.8f,false,false});
    check(std::abs(b.back())<1e-10,"Envelope release closes VCA");
    // Inserting a second source/mixer uses the same runtime, not fixed slots.
    g.nodes.push_back({"second","drum.analog",{}});g.nodes.push_back({"mix","utility.mix",{}});
    g.connections[0].source={"mix","out"};
    g.connections.push_back({{"source","out"},{"mix","a"}});
    g.connections.push_back({{"second","out"},{"mix","b"}});
    check(energy(render(g))>1e-6,"Two engines share envelope and filter");
    for(double rate:{44100.,48000.,96000.,192000.}) {
        Player p;OutputConverter convert;convert.prepare(rate);
        p.publish(std::make_unique<Runtime>(g));p.note(48,true);
        allocations=0;watchAllocations=true;convert.render(p,b.data(),b.size());watchAllocations=false;
        check(allocations==0,"Conversion, handoff and playback allocate nothing");
        double power=0;bool bounded=true;for(float v:b){bounded&=std::isfinite(v)&&std::abs(v)<=MasterDynamics::ceiling+1e-6f;power+=v*v;}
        check(bounded,"10,000 converted samples finite and bounded");
        check(power>1e-6,"Converted output audible");
        p.publish(std::make_unique<Runtime>(instrumentPatch("drum.analog","spectral.adsr","filter.bypass",false,false)));
        allocations=0;watchAllocations=true;convert.render(p,b.data(),b.size());watchAllocations=false;
        check(allocations==0,"Plan crossfade allocates nothing");p.collect();
    }
    auto bad=g;bad.nodes[0].parameters={{"not-a-control",1}};
    bool rejected=false;try{Runtime invalid(bad);}catch(const std::invalid_argument&){rejected=true;}
    check(rejected,"Unknown saved control rejected");
    Runtime bench(g);auto start=std::chrono::steady_clock::now();
    for(int i=0;i<500;++i)bench.render(b.data(),b.size(),{48,.8f,true,i%5==0});
    double seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    std::printf("%d modular checks passed; 104.17 seconds audio in %.3f seconds (%.2f%% of one core)\n",checks,seconds,seconds/104.1667*100);
    return 0;
}catch(const std::exception& e){watchAllocations=false;std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;}}
