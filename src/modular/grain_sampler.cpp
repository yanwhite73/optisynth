// Grain sampler (request 216). Each voice schedules grains over one immutable stereo recording.
// Every grain latches its start, length, rate, direction, pan and window at onset, so knob moves
// never click. Reads use 4-point cubic Hermite interpolation on both channels.
#include "grain_sampler.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace optisynth {
namespace {
enum Param { Mode, Position, Scan, Size, Density, Shape, Spray, Pitch, PitchSpray, Reverse, Spread, Root, Attack, Release, Level, ParamCount };
enum Input { InPosition, InSize, InDensity, InTrig };

constexpr int kTable=512;
struct Windows {
    std::array<float,kTable+1> perc{},hann{},swell{};
    Windows(){
        for(int i=0;i<=kTable;++i){
            const double t=double(i)/kTable;
            hann[size_t(i)]=float(.5-.5*std::cos(6.283185307179586*t));
            // A 3% attack, an exponential decay and a short closing ramp so every grain ends at zero.
            const double decay=t<.03?t/.03:std::exp(-(t-.03)*6.0);
            perc[size_t(i)]=float(decay*std::min(1.0,(1.0-t)/.02));
        }
        for(int i=0;i<=kTable;++i)swell[size_t(i)]=perc[size_t(kTable-i)];
    }
};
const Windows& windows(){static const Windows w;return w;}

inline float hermite(const float* x,size_t count,double position){
    const auto wrap=[count](long long i){i%=static_cast<long long>(count);return size_t(i<0?i+static_cast<long long>(count):i);};
    const long long i=static_cast<long long>(std::floor(position));const float f=float(position-double(i));
    const float y0=x[wrap(i-1)],y1=x[wrap(i)],y2=x[wrap(i+1)],y3=x[wrap(i+2)];
    const float c1=.5f*(y2-y0),c2=y0-2.5f*y1+2.f*y2-.5f*y3,c3=.5f*(y3-y0)+1.5f*(y1-y2);
    return ((c3*f+c2)*f+c1)*f+y1;
}

class GrainSampler final : public AudioModule {
public:
    GrainSampler(const NodeSpec& node,SamplePtr data,int voice):definition(panel(node.type)),sample(std::move(data)){
        for(size_t i=0;i<definition.parameters.size();++i){values[i]=definition.parameters[i].initial;controls->values[i].store(values[i]);}
        for(const auto& entry:node.parameters){
            const auto& key=entry.first;const float value=entry.second;
            const auto it=std::find_if(definition.parameters.begin(),definition.parameters.end(),[&](const Parameter& p){return p.id==key;});
            if(it==definition.parameters.end()||!std::isfinite(value)||value<it->minimum||value>it->maximum)throw std::invalid_argument("Invalid parameter: "+node.id+"."+key);
            const auto i=size_t(std::distance(definition.parameters.begin(),it));values[i]=value;controls->values[i].store(value);
        }
        if(sample){
            const auto frames=sample->mono.size();
            if(!std::isfinite(sample->rate)||sample->rate<8000||sample->rate>384000||frames<4||frames>maximumSampleFrames)throw std::invalid_argument("Invalid prepared sample");
            if(!sample->left.empty()&&(sample->left.size()!=frames||sample->right.size()!=frames))throw std::invalid_argument("Invalid stereo sample");
        }
        // Each voice copy gets its own seed, so voices in a group do not play identical clouds.
        uint32_t hash=2166136261u;for(char c:node.id)hash=(hash^uint8_t(c))*16777619u;
        random=hash^(0x9e3779b9u*uint32_t(voice+1));if(!random)random=1;
        windows();
    }
    void wake() noexcept override {snap=true;}
    void process(const AudioBlock& b) noexcept override {
        update(b);
        float* left=b.outputs[0];float* right=b.outputsRight&&b.outputsRight[0]?b.outputsRight[0]:nullptr;float* trigger=b.outputs[1];float* mono=b.outputs[2];
        std::fill_n(left,b.frames,0.f);if(right)std::fill_n(right,b.frames,0.f);std::fill_n(trigger,b.frames,0.f);std::fill_n(mono,b.frames,0.f);
        if(!sample)return;
        const size_t frames=sample->mono.size();
        const bool stereo=!sample->left.empty();
        const float* l=stereo?sample->left.data():sample->mono.data();
        const float* r=stereo?sample->right.data():sample->mono.data();
        const double ratio=sample->rate/48000.0;
        if(b.note.trigger){scanOffset=0;untilNext=0;}
        const float attackStep=1.f/std::max(1.f,values[Attack]*48000.f);
        const float releaseCoef=std::exp(std::log(.001f)/std::max(1.f,values[Release]*48000.f));
        const auto& w=windows();
        for(int i=0;i<b.frames;++i){
            const float cvPosition=input(b,InPosition,i),cvSize=input(b,InSize,i),cvDensity=input(b,InDensity,i),trig=input(b,InTrig,i);
            if(trig>.5f&&previousTrig<=.5f){scanOffset=0;untilNext=0;}
            previousTrig=trig;
            // Envelope: a linear attack while the gate is held, an exponential release to -60 dB.
            if(b.note.gate){envelope=std::min(1.f,envelope+attackStep);}
            else envelope*=releaseCoef;
            if(envelope<1e-5f)envelope=0;
            scanOffset+=double(values[Scan])/double(std::max<size_t>(1,frames))*ratio;
            scanOffset-=std::floor(scanOffset);
            const float sizeMs=std::clamp(values[Size]*1000.f*std::exp2(4.f*cvSize),2.f,2000.f);
            const float density=std::clamp(values[Density]*std::exp2(3.f*cvDensity),.5f,16.f);
            if((b.note.gate||envelope>0)&&--untilNext<=0){
                spawn(b,frames,ratio,sizeMs,density,cvPosition);
                const double mean=double(sizeMs)*48.0/density;
                untilNext=values[Mode]>=.5f?std::max(1.0,-std::log(std::max(1e-6,double(uniform())))*mean):std::max(1.0,mean);
                pulse=48;
            }
            if(pulse>0){trigger[i]=1.f;--pulse;}
            float sumL=0,sumR=0;int active=0;
            for(auto& g:grains){
                if(!g.active)continue;
                ++active;
                const float t=float(g.age)/float(g.length)*kTable;const int k=std::min(kTable-1,int(t));const float f=t-float(k);
                auto table=[&](const std::array<float,kTable+1>& x){return x[size_t(k)]+f*(x[size_t(k+1)]-x[size_t(k)]);};
                const float window=g.shapeA*table(w.perc)+g.shapeB*table(w.hann)+g.shapeC*table(w.swell);
                const float a=window*g.amplitude;
                sumL+=a*g.gainL*hermite(l,frames,g.position);
                sumR+=a*g.gainR*hermite(r,frames,g.position);
                g.position+=g.increment;
                if(g.position>=double(frames))g.position-=double(frames);else if(g.position<0)g.position+=double(frames);
                if(++g.age>=g.length)g.active=false;
            }
            activeGrains=active;
            const float gain=envelope*values[Level]*velocity;
            left[i]=sumL*gain;
            if(right)right[i]=sumR*gain;else left[i]=.5f*(sumL+sumR)*gain;
            mono[i]=.5f*(sumL+sumR)*gain;
        }
        controls->meters[kGrainScan].store(float(wrap01(values[Position]+scanOffset)),std::memory_order_relaxed);
        controls->meters[kGrainActive].store(float(activeGrains)/kMaximumGrains,std::memory_order_relaxed);
        controls->meters[kGrainLastStart].store(lastStart,std::memory_order_relaxed);
        controls->meters[kGrainEnvelope].store(envelope,std::memory_order_relaxed);
    }
private:
    struct Grain { bool active=false; double position=0,increment=1; int age=0,length=1; float amplitude=0,gainL=0,gainR=0,shapeA=0,shapeB=1,shapeC=0; };
    void update(const AudioBlock& b) noexcept {
        const float amount=-std::expm1(-b.frames/(48000.f*.005f));const float rate=snap?1.f:amount;snap=false;
        for(size_t i=0;i<definition.parameters.size();++i){
            const auto& p=definition.parameters[i];
            float target=b.parameters?b.parameters[i]:controls->values[i].load(std::memory_order_relaxed);
            if(!std::isfinite(target))target=p.initial;target=std::clamp(target,p.minimum,p.maximum);
            if(p.step>=1)values[i]=std::round(target);else values[i]+=rate*(target-values[i]);
        }
        if(b.note.trigger)velocity=std::clamp(b.note.velocity,0.f,1.f);
    }
    static float input(const AudioBlock& b,int port,int i) noexcept {const float* x=b.inputs?b.inputs[port]:nullptr;return x?(std::isfinite(x[i])?x[i]:0.f):0.f;}
    static double wrap01(double x) noexcept {return x-std::floor(x);}
    float uniform() noexcept {random^=random<<13;random^=random>>17;random^=random<<5;return float(random)*(1.f/4294967296.f);}
    float bipolar() noexcept {return uniform()*2.f-1.f;}
    void spawn(const AudioBlock& b,size_t frames,double ratio,float sizeMs,float density,float cvPosition) noexcept {
        auto slot=std::find_if(grains.begin(),grains.end(),[](const Grain& g){return !g.active;});
        if(slot==grains.end())return;   // the pool is full: skip this onset
        auto& g=*slot;
        const double base=wrap01(double(values[Position])+double(cvPosition)+scanOffset);
        const double spray=double(grainSpraySeconds(values[Spray]))*sample->rate*double(bipolar());
        double start=base*double(frames)+spray;start-=std::floor(start/double(frames))*double(frames);
        const float semitones=float(b.note.midi)-values[Root]+values[Pitch]+b.note.bend+values[PitchSpray]*bipolar();
        const bool reverse=uniform()<values[Reverse];
        g.position=start;g.increment=ratio*std::exp2(double(semitones)/12.0)*(reverse?-1.0:1.0);
        g.length=std::max(2,int(sizeMs*48.f));g.age=0;
        g.amplitude=1.f/std::sqrt(std::max(1.f,density));
        const float pan=std::clamp(.5f+.5f*values[Spread]*bipolar(),0.f,1.f);
        g.gainL=std::cos(pan*1.5707963f)*1.41421356f;g.gainR=std::sin(pan*1.5707963f)*1.41421356f;
        const float s=values[Shape];
        g.shapeA=s<.5f?1.f-2.f*s:0.f;g.shapeC=s>.5f?2.f*s-1.f:0.f;g.shapeB=1.f-g.shapeA-g.shapeC;
        g.active=true;lastStart=float(start/double(frames));
    }
    const Panel& definition;
    SamplePtr sample;
    std::array<float,maxParameters> values{};
    std::array<Grain,kMaximumGrains> grains{};
    double scanOffset=0,untilNext=0;
    float envelope=0,velocity=.8f,previousTrig=0,lastStart=0;
    int pulse=0,activeGrains=0;bool snap=false;
    uint32_t random=1;
};
}

Panel grainSamplerPanel(){
    return {"sample.grain","Grain sampler","Grains or a cloud from a stereo recording: position, scan, size, density, spray and pitch","source",{
        {"mode","Mode","",0,1,0,false,1,{"Grains","Cloud"}},
        {"position","Position","",0,1,.3f},
        {"scan","Scan","x",-2,2,0},
        {"size","Size","s",.002f,2,.12f,true},
        {"density","Density","x",.5f,16,4,true},
        {"shape","Shape","",0,1,.5f},
        {"spray","Spray","",0,1,.15f},
        {"pitch","Pitch","st",-36,36,0},
        {"pitch_spray","Pitch spray","st",0,12,0},
        {"reverse","Reverse","",0,1,0},
        {"spread","Spread","",0,1,.4f},
        {"root_note","Root note","note",0,127,60,false,1},
        {"attack","Attack","s",.001f,5,.02f,true},
        {"release","Release","s",.005f,10,.8f,true},
        {"level","Level","",0,1,.8f}}};
}

void grainSamplerPorts(ModuleType& type){
    type.inputs={{"position",SignalType::Control},{"size",SignalType::Control},{"density",SignalType::Control},{"trig",SignalType::Control},{"notes",SignalType::Event}};
    // "mono" feeds a Voice mixer, whose input is mono; it spreads the voices across the stereo field itself.
    type.outputs={{"out",SignalType::Audio,false,2},{"grain",SignalType::Control},{"mono",SignalType::Audio}};
}

std::unique_ptr<AudioModule> makeGrainSampler(const NodeSpec& node,SamplePtr sample,int voice){return std::make_unique<GrainSampler>(node,std::move(sample),voice);}
}
