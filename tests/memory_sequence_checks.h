#pragma once
#include "../src/modular/memory_sequence.h"
#include <tuple>
namespace {
void memorySequenceChecks(){
    using namespace optisynth;
    bool single=true;
    for(int length=1;length<=32;++length)for(unsigned take=0;take<120;++take){
        int changed=0;
        for(int i=0;i<length;++i)changed+=memoryDraw(9001,length,i,take)!=memoryDraw(9001,length,i,take+1);
        single&=changed==1;
    }
    bool onePitch=true;
    for(int scale=0;scale<7;++scale){
        for(unsigned take=0;take<32;++take){
            int diff=0;
            for(int i=0;i<8;++i)diff+=memoryCell(719,8,i,0,take,.7f,50,scale,21).pitch!=memoryCell(719,8,i,0,take+1,.7f,50,scale,21).pitch;
            onePitch&=diff==1;
        }
    }
    check(onePitch,"Single pitch mutation changes exactly one quantised pitch across all seven scales");
    check(single,"One mutation revises exactly one decision at every loop length");
    NodeSpec n{"memory","seq.memory",{{"length",8},{"pitch_drift",1},{"rhythm_drift",0},{"division",1},{"density",.74f}}};
    MemorySequence voice(n);
    using Step=std::tuple<bool,int,float>;
    auto play=[&](MemorySequence& m,unsigned first,int length,unsigned revision=0){
        std::vector<Step> cells;
        for(int s=0;s<length;++s){
            ClockFrame clock[2];for(int i=0;i<2;++i){clock[i].beat=(first+s)*.25+i*.249;clock[i].revision=revision;clock[i].playing=true;}
            float gate[2]{},pitch[2]{},accent[2]{};float* outs[]={nullptr,gate,pitch,accent};
            NoteEventBlock bus;bus.begin(2);m.process({2,{},nullptr,outs,nullptr,nullptr,nullptr,clock,&bus});
            bool consistent=!bus.failed()&&gate[1]==0;int ons=0,offs=0;
            for(const auto& e:bus){
                if(e.kind==NoteEventKind::On){++ons;consistent&=e.offset==0&&e.pitch==int(std::round(pitch[0]*127))&&e.velocity==accent[0];}
                if(e.kind==NoteEventKind::Off){++offs;consistent&=e.offset==1;}
            }
            if(!consistent||ons!=int(gate[0])||offs!=ons)throw std::runtime_error("Memory note bus, CV or gate mismatch");
            cells.emplace_back(gate[0]>0,int(std::round(pitch[0]*127)),accent[0]);
        }
        return cells;
    };
    const auto a=play(voice,0,8);bool evolving=false;
    for(unsigned lap=1;lap<10;++lap){
        auto b=play(voice,lap*8,8);
        for(int s=0;s<8;++s){
            if(std::get<0>(a[s])!=std::get<0>(b[s])||std::get<2>(a[s])!=std::get<2>(b[s]))throw std::runtime_error("A pitch mutation altered the rhythm lane");
            evolving|=std::get<1>(a[s])!=std::get<1>(b[s]);
        }
    }
    check(evolving,"Fixed rhythm and accents with evolving pitch");
    const auto pass=play(voice,80,8);n.parameters[1].second=0;n.parameters.emplace_back("pitch_take",voice.controls->laneHeads[1].load());
    MemorySequence recalled(n);
    check(play(recalled,0,8)==pass && play(recalled,8,8)==pass,"Captured pitch take reopens at beat zero with exact notes, rests, accents and pitches");
    recalled.controls->values[MemPitchDrift]=1;
    check(play(recalled,16,8)==pass,"Release one lane resumes from the captured phrase");
    play(recalled,24,1);check(recalled.controls->laneHeads[1]==11,"Released memory mutates after a complete lap");
    MemorySequence seek({"memory","seq.memory",{{"length",8},{"pitch_drift",1},{"rhythm_drift",0},{"density",.74f}}});
    check(play(seek,80,8,3)==pass,"Seek to a later lap regenerates the same take");
    n.parameters.emplace_back("rhythm_take",177);MemorySequence mutated(n);
    const auto different=play(mutated,0,8);bool changed=false;
    for(int s=0;s<8;++s){if(std::get<1>(pass[s])!=std::get<1>(different[s]))throw std::runtime_error("A rhythm change touched pitch memory");changed|=pass[s]!=different[s];}
    check(changed,"Changing captured rhythm preserves the other memory");
}
}
