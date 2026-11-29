#pragma once
#include "../src/modular/reference_sequencers.h"
#include "../src/modular/performance.h"
#include <JuceHeader.h>
#include <map>

namespace optisynth {
// A roll edits a sequencer's score in place. Module identity and cable endpoints
// (including the four separate Performance or Orbit lanes) belong to the patch.
inline NodeSpec rollSequence(const NodeSpec& source,bool total,juce::Random& random){
    auto result=source;
    auto between=[&](int a,int b){return a+random.nextInt(b-a+1);};
    auto frac=[&](int a,int b){return between(a,b)*.01f;};
    auto choose=[&](const std::vector<int>& pitches){return pitches[size_t(between(0,int(pitches.size())-1))];};
    std::map<std::string,float> values,edits;
    for(const auto& p:panel(source.type).parameters)values[p.id]=p.initial;
    for(const auto& p:source.parameters)values[p.first]=p.second;
    auto get=[&](const std::string& key){return int(values.at(key));};
    auto set=[&](const std::string& key,float v){values.at(key)=v;edits[key]=v;};
    auto rhythm=[&](const std::string& prefix){
        if(total){set(prefix+"length",between(4,24));set(prefix+"division",between(0,3));}
        const int length=get(prefix+"length");
        set(prefix+"hits",between(1,length));set(prefix+"rotation",between(0,length-1));set(prefix+"gate",frac(20,85));
    };
    if(source.type=="seq.performance"){
        auto data=std::make_shared<PerformanceData>(source.performance?*source.performance:defaultPerformance());
        for(auto& t:data->tracks)for(auto& p:t.patterns){
            std::vector<int> notes;
            for(int i=p.first;i<=p.last;++i)if(p.steps[i].on)notes.push_back(p.steps[i].pitch);
            if(notes.empty())continue; // Silent tracks and banks can be intentional rests.
            if(total){p.traversal=between(0,5);p.division=between(0,3);p.root=between(0,11);p.scale=between(1,6);p.swing=frac(0,25);}
            const auto anchor=between(p.first,p.last);
            for(int i=p.first;i<=p.last;++i){
                auto& s=p.steps[i];if(s.protect)continue;
                s.pitch=total?patternQuantize(between(36,84),p.scale,p.root):choose(notes);
                s.velocity=frac(52,99);s.gate=frac(22,94);s.on=i==anchor||between(0,4)!=0;
                s.cv=frac(-80,80);s.ratchets=between(0,7)==0?2:1;
                if(total){s.tie=false;s.condition=0;s.chance=1;s.slide=0;}
            }
        }
        validatePerformance(*data);result.performance=data;return result;
    }
    if(source.type=="seq.memory"){
        // Take numbers recall the same decisions on reload. Advance from the
        // patch's saved take independently for pitch and rhythm.
        set("pitch_take",(get("pitch_take")+between(1,32))%65536);
        set("rhythm_take",(get("rhythm_take")+between(1,32))%65536);
        if(total){set("seed",between(1,65535));set("length",between(1,32));set("root",between(24,84));set("scale",between(0,6));set("division",between(0,3));}
    }else if(source.type=="seq.orbit"){
        for(int r=1;r<=4;++r){
            const auto k="ring"+std::to_string(r)+"_";rhythm(k);
            set(k+"velocity",frac(55,98));if(total){set(k+"pitch",between(36,77));set(k+"drift",between(-2,2));}
        }
    }else if(source.type=="seq.chord_arp"||source.type=="seq.euclidean"){
        rhythm("");
        if(source.type=="seq.chord_arp"&&total){set("advance",between(0,1));set("order",between(0,3));set("octaves",between(1,3));}
        if(source.type=="seq.euclidean"&&total)set("pitch",between(38,74));
    }else if(source.type=="seq.probability"){
        if(total){set("traversal",between(0,3));set("scale",between(1,6));set("root",between(0,11));set("repeat",between(0,1));set("division",between(0,3));}
        std::vector<int> rows;
        for(int r=0;r<16;++r)if(!get("row"+std::to_string(r+1)+"_mute"))rows.push_back(r);
        if(rows.empty())throw std::invalid_argument("All pitch rows are muted");
        for(int i=get("first")-1;i<get("length");++i){
            if(get(probabilityKey(i,PrStepLock)))continue;
            int a=choose(rows),b=choose(rows);
            for(int r=0;r<16;++r)set(probabilityKey(i,r),r==a?between(55,100):r==b?between(10,45):0);
            set(probabilityKey(i,PrStepVelocity),frac(50,99));
        }
    }else if(source.type=="seq.stage"||source.type=="seq.pattern"){
        bool pattern=source.type=="seq.pattern";
        const int first=pattern?get("first_step")-1:0,last=get("length");
        if(first>=last)throw std::invalid_argument("Empty sequencer step range");
        if(total){
            set("division",between(0,3));
            if(pattern){set("run_mode",between(0,5));set("scale",between(1,6));set("root",between(0,11));}
        }
        std::vector<int> notes;
        for(int i=first;i<last;++i)notes.push_back(get("step"+std::to_string(i+1)+"_pitch"));
        for(int i=first;i<last;++i){
            auto k="step"+std::to_string(i+1)+"_";
            if(pattern&&get(k+"lock"))continue;
            set(k+"pitch",total?patternQuantize(between(36,84),pattern?get("scale"):2,pattern?get("root"):0):choose(notes));
            if(pattern){set(k+"on",i==first||between(0,4)!=0);set(k+"velocity",frac(50,99));set(k+"gate",frac(22,94));set(k+"cv1",frac(-80,80));set(k+"cv2",frac(-80,80));}
            else {set(k+"pulses",between(1,5));if(total)set(k+"mode",i==first?0:between(0,2));}
        }
    }else throw std::invalid_argument("Choose a sequencer to roll");
    for(auto& p:result.parameters){
        auto it=edits.find(p.first);if(it!=edits.end()){p.second=it->second;edits.erase(it);}
    }
    result.parameters.insert(result.parameters.end(),edits.begin(),edits.end());
    return result;
}
}
