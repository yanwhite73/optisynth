#pragma once
#include "../src/modular/chord_arp.h"

namespace {
void chordArpChecks(){
    ChordArp arp({"arp","seq.chord_arp",{}});
    std::array<float,9> params{1,0,1,.5f,4,2,0,0,1};
    std::vector<int> pitches;
    int offs=0;
    NoteEventBlock input,output;double beat=0;
    auto step=[&](std::initializer_list<NoteEvent> events,bool playing=true,unsigned revision=1){
        input.begin(2);output.begin(2);for(auto e:events)input.push(e);
        ClockFrame clock[2];
        for(auto& t:clock){t.beat=beat;t.playing=playing;t.revision=revision;beat+=.125;}
        arp.process({2,{},nullptr,nullptr,nullptr,nullptr,params.data(),clock,&output,nullptr,&input});
        for(const auto& e:output){if(e.kind==NoteEventKind::On)pitches.push_back(e.pitch);else if(e.kind==NoteEventKind::Off)++offs;}
    };
    step({{0,1,1,NoteEventKind::On,60,.4f},{0,1,2,NoteEventKind::On,64,.8f},{0,1,3,NoteEventKind::On,67,.7f}});
    step({{0,1,1,NoteEventKind::Off},{0,1,2,NoteEventKind::Off},{0,1,3,NoteEventKind::Off}});
    step({});step({});step({});step({});
    check(pitches==std::vector<int>({60,64,67})&&offs==3,"Held arp traverses latched chord only on hits");
    ArpTake take;check(arp.controls->arp->read(take)&&take.length==5&&take.steps[1].velocity==0&&
        take.steps[2].pitch==64&&take.steps[2].velocity==.8f&&take.steps[2].gate==.5f,"Capture retains played velocity, rests and gate");
    step({{0,1,4,NoteEventKind::On,69,.9f}});check(pitches.back()==69,"New chord replaces released latch");
    step({{0,1,4,NoteEventKind::Off}});params[8]=0;auto before=pitches.size();step({});check(pitches.size()==before,"Unlatching releases stored chord");
    params[7]=1;params[2]=2;params[1]=1;beat=0;pitches.clear();
    step({{0,1,1,NoteEventKind::On,60,.4f},{0,1,2,NoteEventKind::On,64,.8f}},true,2);
    step({},true,2);step({},true,2);check(pitches==std::vector<int>({76,64}),"Down over octaves advances across rests");
    for(int i=0;i<30;++i)step({});
    check(arp.controls->arp->read(take)&&take.length==16,"Rolling capture bounded to sixteen steps");
    params[3]=1;step({});step({});before=pitches.size();step({},false,3);check(pitches.size()==before,"Stopped clock emits no attacks");
}
}
