#pragma once
#include "pattern.h"
#include "sequencer.h"
#include <stdexcept>

namespace optisynth {
enum MemoryParameter { MemLength,MemDivision,MemSeed,MemDensity,MemGate,MemRhythmDrift,MemRoot,MemScale,MemSpread,MemPitchDrift,MemRhythmTake,MemPitchTake,MemCount };

inline const Panel& memoryPanel(){
    static const Panel spec{"seq.memory","Memory loom","Clocked pitch and rhythm memories with independent mutation and capture","sequencer",{
        {"length","Loop length","steps",1,32,8,false,1},
        {"division","Clock","",0,5,1,false,1,{"1/32","1/16","1/8","1/4","1/2","1 bar"}},
        {"seed","Seed","",1,65535,719,false,1},
        {"density","Density","",0,1,.7f},{"gate","Gate length","",.04f,.98f,.42f},
        {"rhythm_drift","Change every","laps",0,16,0,false,1},
        {"root","Root","MIDI",24,84,50,false,1},
        {"scale","Scale","",0,6,4,false,1,{"Chromatic","Major","Minor","Dorian","Major pent.","Minor pent.","Mixolydian"}},
        {"spread","Pitch span","st",0,36,19,false,1},
        {"pitch_drift","Change every","laps",0,16,1,false,1},
        {"rhythm_take","Rhythm take","",0,65535,0,false,1},
        {"pitch_take","Pitch take","",0,65535,0,false,1}
    }};return spec;
}
inline uint32_t memoryHash(uint32_t x) noexcept {
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
}
struct MemoryCell {bool hit;int pitch;float accent;};

// Each turn revises exactly one stored draw. A coprime stride visits every slot.
// The turn for any slot can be recovered directly after a seek or preset recall.
inline unsigned memoryRevision(unsigned seed,int length,int slot,unsigned take) noexcept {
    const int stride=(seed&1u)?length-1:1;
    const unsigned rank=(slot*stride+seed%unsigned(length))%unsigned(length);
    return take/unsigned(length)+(rank<take%unsigned(length));
}
inline unsigned memoryDraw(unsigned seed,int length,int slot,unsigned take) noexcept {
    const unsigned revision=memoryRevision(seed,length,slot,take);
    return memoryHash(seed ^ (0x85ebca6bu*unsigned(slot+1)) ^ (0x9e3779b9u*revision));
}
inline MemoryCell memoryCell(unsigned seed,int length,int slot,unsigned rhythmTake,unsigned pitchTake,float density,int root,int scale,int spread) noexcept {
    const auto rhythm=memoryDraw(memoryHash(seed),length,slot,rhythmTake);
    const unsigned pitchSeed=memoryHash(seed+1);
    std::array<int,37> pitches{};
    unsigned count=0;
    for(int note=root;note<=root+spread;++note)
        if(patternQuantize(note,scale,root%12)==note)pitches[count++]=note;
    // Walk the available degrees. Consecutive revisions differ even after quantising.
    const unsigned start=memoryHash(pitchSeed^unsigned(slot));
    const unsigned stride=(start&1u)?1:count-1;
    const int note=pitches[(start%count+stride*memoryRevision(pitchSeed,length,slot,pitchTake))%count];
    const float u=float(rhythm>>8)*(1.f/16777216.f);
    const float accent=.45f+.52f*float(rhythm&65535u)/65535.f;
    return {u<density,note,accent};
}
class MemorySequence final:public AudioModule {
    struct Lane {
        int previousBase=-1,previousDrift=-1,audible=0,anchorTake=0;
        uint64_t anchorLap=0;
        int read(int base,int drift,uint64_t lap,bool reset) noexcept {
            if(reset || previousBase<0){anchorTake=base;anchorLap=0;}
            else if(base!=previousBase || drift!=previousDrift){
                anchorTake=(base!=previousBase || drift==0)?base:audible;anchorLap=lap;
            }
            if(lap<anchorLap){anchorTake=base;anchorLap=0;}
            previousBase=base;previousDrift=drift;
            audible=int((unsigned(anchorTake)+(drift?(lap-anchorLap)/unsigned(drift):0))&65535u);
            return audible;
        }
    } rhythmLane,pitchLane;
    GridClock grid;
    bool resetMemory=true;
    int heldPitch=0;
    uint64_t held=0,identity=0;
    double off=0;
public:
    explicit MemorySequence(const NodeSpec& node){
        const auto& ps=memoryPanel().parameters;
        for(int i=0;i<MemCount;++i)controls->values[i]=ps[i].initial;
        for(const auto& entry:node.parameters){
            auto it=std::find_if(ps.begin(),ps.end(),[&](const Parameter& p){return p.id==entry.first;});
            if(it==ps.end()||!std::isfinite(entry.second)||entry.second<it->minimum||entry.second>it->maximum)throw std::invalid_argument("Invalid Memory loom parameter");
            controls->values[size_t(it-ps.begin())]=entry.second;
        }
        controls->laneHeads[0]=int(controls->values[MemRhythmTake].load());
        controls->laneHeads[1]=int(controls->values[MemPitchTake].load());
    }
    void process(const AudioBlock& b) noexcept override{
        if(!b.clock||!b.events)return;
        std::array<float,MemCount> p{};
        for(int k=0;k<MemCount;++k){
            auto& d=memoryPanel().parameters[size_t(k)];
            const float x=b.parameters?b.parameters[k]:controls->values[k].load();
            const float v=std::clamp(std::isfinite(x)?x:d.initial,d.minimum,d.maximum);
            p[k]=d.step>=1?std::round(v):v;
        }
        const int length=int(p[MemLength]);const double span=sequenceDivision(int(p[MemDivision]));
        grid.division(span);
        for(int i=0;i<b.frames;++i){
            const auto& time=b.clock[i];const auto tick=grid.consume(time);
            auto release=[&]{if(held){b.events->push({uint32_t(i),1,held,NoteEventKind::Off,heldPitch,0});held=0;}};
            if(tick.reset)resetMemory=true;
            if(tick.reset||!time.playing||time.beat+1e-10>=off)release();
            if(!time.playing){controls->playhead=-1;controls->stepFired=false;}
            if(tick.tick && time.playing){
                release();
                const int slot=int((tick.index%length+length)%length);
                const uint64_t lap=uint64_t(std::max<int64_t>(0,tick.index))/unsigned(length);
                const int lastRhythm=rhythmLane.read(int(p[MemRhythmTake]),int(p[MemRhythmDrift]),lap,resetMemory);
                const int lastPitch=pitchLane.read(int(p[MemPitchTake]),int(p[MemPitchDrift]),lap,resetMemory);
                resetMemory=false;
                controls->laneHeads[0]=lastRhythm;controls->laneHeads[1]=lastPitch;controls->playhead=slot;
                const auto cell=memoryCell(unsigned(p[MemSeed]),length,slot,unsigned(lastRhythm),unsigned(lastPitch),p[MemDensity],int(p[MemRoot]),int(p[MemScale]),int(p[MemSpread]));
                controls->stepFired=cell.hit;heldPitch=cell.pitch;accent_=cell.hit?cell.accent:0;
                if(cell.hit){held=++identity;off=time.beat+span*p[MemGate];b.events->push({uint32_t(i),1,held,NoteEventKind::On,heldPitch,cell.accent});}
            }
            if(b.events->failed())held=0;
            if(b.outputs){b.outputs[1][i]=held?1.f:0.f;b.outputs[2][i]=heldPitch/127.f;b.outputs[3][i]=held?accent_:0.f;}
        }
    }
private:
    float accent_=0;
};
}
