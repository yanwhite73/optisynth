#pragma once
#include "sequencer.h"
#include <array>
#include <atomic>

namespace optisynth {
// Audio publishes completed clock steps. The message thread can read a coherent
// take without stopping the clock or taking ownership of the sounding module.
struct ArpStep { int pitch=60; float velocity=0,gate=.5f; };
struct ArpTake { std::array<ArpStep,16> steps{}; int length=0,division=1; };
class ArpCapture {
    struct Slot { std::atomic<int> pitch{60}; std::atomic<float> velocity{0},gate{.5f}; };
    std::array<Slot,16> slots;
    std::atomic<unsigned> revision{0},count{0},head{0};
    std::atomic<int> division{1};
public:
    void clear() noexcept {++revision;count=0;head=0;++revision;}
    void append(ArpStep step,int div) noexcept {
        ++revision;
        auto pos=head.load();slots[pos].pitch=step.pitch;slots[pos].velocity=step.velocity;slots[pos].gate=step.gate;
        division=div;head=(pos+1)%16;count=std::min(16u,count.load()+1);++revision;
    }
    bool read(ArpTake& take) const noexcept {
        for(int attempt=0;attempt<4;++attempt){
            auto version=revision.load();if(version&1)continue;
            take.length=int(count.load());take.division=division.load();
            const auto start=(head.load()+16-unsigned(take.length))%16;
            bool audible=false;
            for(int i=0;i<take.length;++i){const auto& s=slots[(start+unsigned(i))%16];
                take.steps[size_t(i)]={s.pitch.load(),s.velocity.load(),s.gate.load()};audible|=take.steps[size_t(i)].velocity>0;}
            if(version==revision.load())return audible;
        }
        return false;
    }
};
inline Panel chordArpPanel(){
    return {"seq.chord_arp","Chord arp","Hold keys or patch a chord. Play seq clocks the notes.","arpeggiator",{
        {"division","Step","",0,5,1,false,1,{"1/32","1/16","1/8","1/4","1/2","1 bar"}},
        {"order","Order","",0,3,0,false,1,{"Up","Down","Pendulum","Played"}},
        {"octaves","Octaves","",1,4,1,false,1},{"gate","Gate","",.02f,1,.52f},
        {"length","Steps","",1,32,8,false,1},{"hits","Hits","",0,32,5,false,1},{"rotation","Rotation","",0,31,0,false,1},
        {"advance","Advance","",0,1,0,false,1,{"On hit","Every step"}},{"latch","Latch","",0,1,0,false,1,{"Off","On"}}}};
}
class ChordArp final:public AudioModule {
    HeldNotes fingers,chord;
    GridClock grid;
    bool latched=false,recording=false,engaged=false;
    int lastDiv=-1;
    uint64_t cursor=0,identity=0,sounding=0;
    double offBeat=0,start=0,span=.25;
    ArpStep pending;
    HeldNote choose(int order,int octaves) const noexcept {
        std::array<const HeldNote*,maximumHeldNotes> notes{};int count=0;
        for(const auto& n:chord.notes())if(n.active)notes[size_t(count++)]=&n;
        std::sort(notes.begin(),notes.begin()+count,[order](const auto* a,const auto* b){
            if(order!=3 && a->pitch!=b->pitch)return a->pitch<b->pitch;
            return a->order<b->order;
        });
        const int size=count*octaves;
        int index=int(cursor%uint64_t(size));
        if(order==1)index=size-1-index;
        if(order==2&&size>1){index=int(cursor%uint64_t(size*2-2));if(index>=size)index=2*size-2-index;}
        auto n=*notes[size_t(index%count)];n.pitch=std::min(127,n.pitch+12*(index/count));return n;
    }
public:
    explicit ChordArp(const NodeSpec& n){
        const auto p=chordArpPanel();controls->arp=std::make_shared<ArpCapture>();
        for(size_t i=0;i<p.parameters.size();++i){
            float value=p.parameters[i].initial;for(const auto& saved:n.parameters)if(saved.first==p.parameters[i].id)value=saved.second;
            controls->values[i]=value;
        }
    }
    void process(const AudioBlock& b) noexcept override {
        const auto* p=b.parameters;auto* out=b.events;if(!p||!b.clock||!out)return;
        const int div=int(std::round(p[0]));const bool latch=p[8]>=.5f;
        if(latched&&!latch)chord=fingers;
        latched=latch;
        const auto* input=b.incomingNotes;
        const auto* event=input?input->begin():nullptr;
        const auto* end=input?input->end():nullptr;
        if(input){fingers.beginBlock(*input);chord.beginBlock(*input);if(input->failed())engaged=false;}
        grid.division(sequenceDivision(div));
        for(int i=0;i<b.frames;++i){
            const auto& t=b.clock[i];const auto tick=grid.consume(t);
            auto release=[&]{
                if(!sounding)return;
                out->push({uint32_t(i),1,sounding,NoteEventKind::Off,0,0});sounding=0;
                if(recording)pending.gate=std::clamp(float((t.beat-start)/span),.01f,1.f);
            };
            if(tick.reset || div!=lastDiv){
                release();cursor=0;recording=false;engaged=false;
                if(t.playing)controls->arp->clear();
                lastDiv=div;
            }
            while(event!=end && int(event->offset)==i){
                const auto& e=*event++;
                const bool fresh=fingers.size()==0;
                const auto changed=fingers.apply(e);
                if(changed==NoteChange::Overflow){chord.clear();continue;}
                if(e.kind==NoteEventKind::Reset){chord.clear(e.source);continue;}
                if(e.kind==NoteEventKind::On){
                    if(fresh){chord.clear();cursor=0;}
                    chord.apply(e);
                }else if(!latch)chord.apply(e);
            }
            if(!t.playing||!chord.size()||t.beat+1e-10>=offBeat)release();
            if(!tick.tick)continue;
            release();
            if(recording)controls->arp->append(pending,lastDiv);
            const int length=int(std::round(p[4]));
            const int step=int((tick.index%length+length)%length);
            controls->playhead=step;
            const bool hit=euclideanHit(step,length,int(std::round(p[5])),int(std::round(p[6])));
            pending={};start=t.beat;span=sequenceDivision(div);
            if(chord.size()){
                engaged=true;
                if(hit){
                    const auto n=choose(int(std::round(p[1])),int(std::round(p[2])));
                    sounding=++identity;offBeat=t.beat+span*p[3];pending={n.pitch,n.velocity,p[3]};
                    out->push({uint32_t(i),1,sounding,NoteEventKind::On,n.pitch,n.velocity});
                }
                if(hit||p[7]>=.5f)++cursor;
            }
            controls->stepFired=hit && chord.size();recording=engaged;
        }
    }
};
}
