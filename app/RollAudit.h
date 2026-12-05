#pragma once
#include "FavouriteRanges.h"
#include "../src/modular/player.h"

// Request 185: measure what rolls do to real patches. Renders nothing to disk but a CSV and a summary;
// it opens no audio device and never writes a preset.
//
//   Optisynth --roll-audit "<folder>" [amount=83] [controls=12-16] [modules=3-8] [model=46] [rolls=8] [patches=<folder>] [diceAmount=10-35]
//
// For every factory preset and every patch under patches/, each roll mode is drawn `rolls` times.
// Each draw records:
//   - whether the 0.0.47 level check (1.5 s of one held note, refusing only a 60 dB drop) accepted it;
//   - its level over three seconds of real playing (rollListen);
//   - what the current check (rollChecked) delivers from the same starting point.
namespace optisynth {
inline RollLoudness legacyProbe(const RackDocument& d){
    Runtime r(d.graph,sampleBank(d),d.spectral);
    const bool sequenced=std::any_of(d.graph.nodes.begin(),d.graph.nodes.end(),[](const NodeSpec& n){return n.type.rfind("seq.",0)==0;});
    r.clock.tempo(d.tempo);if(sequenced)r.clock.play(true);
    std::array<float,480> left{},right{};double sum=0;float peak=0;
    for(int block=0;block<150;++block){
        r.render(left.data(),right.data(),480,{57,.8f,!sequenced&&block<100,!sequenced&&block==0},nullptr,nullptr);
        for(size_t k=0;k<left.size();++k){const float l=left[k]*d.gain,rr=right[k]*d.gain;
            if(!std::isfinite(l)||!std::isfinite(rr))return {0,0,false};
            sum+=double(l)*l+double(rr)*rr;peak=std::max({peak,std::abs(l),std::abs(rr)});}
    }
    return {std::sqrt(sum/(2.0*150*480)),peak,true};
}
inline bool legacyAccepts(const RollLoudness& before,const RollLoudness& after){
    if(!after.finite)return false;
    const double change=20*std::log10((after.rms+1e-12)/before.rms);
    return !(change<-60||change>12||(after.peak>=.99f&&before.peak<.99f));
}
// Compare the first raw Vary draw with the checked result from the same seed.
inline juce::String varyImpactAudit(const juce::File& folder,const RollSettings& settings,int rolls,
                                    std::vector<std::pair<std::string,RackDocument>>& patches, std::shared_ptr<const PatchVariation::FavouriteRanges> ranges){
    juce::String csv="patch,nodes,seed,raw_level_safe,raw_distance,accepted,checked_distance,repeat_distance,draws,subtle,first_edits,checked_edits\n";
    const auto registry=moduleRegistry();
    auto edits=[](const RackDocument& original,const RackDocument& candidate){
        juce::StringArray changed;
        for(const auto& n:candidate.graph.nodes){
            auto old=std::find_if(original.graph.nodes.begin(),original.graph.nodes.end(),[&](const auto& x){return x.id==n.id;});
            if(old==original.graph.nodes.end()){changed.add(n.id+" added");continue;}
            for(const auto& p:panel(n.type).parameters){
                if(nodeParameter(original.graph,n.id,p.id,p.initial)!=nodeParameter(candidate.graph,n.id,p.id,p.initial))
                    changed.add(n.id+"."+p.id);
            }
            if(n.performance!=old->performance)changed.add(n.id+" score");
            if(n.drum!=old->drum)changed.add(n.id+" drum pattern");
        }
        return changed.joinIntoString(" ");
    };
    int accepted=0,total=0;
    for(auto& [name,doc]:patches){
        prepareSamples(doc);
        const auto before=rollRender(doc);
        const auto profile=rollProfile(before),repeat=rollProfile(rollRender(doc));
        const auto natural=rollProfileDistance(profile,repeat);
        auto distance=[&](const RollTake& t){auto p=rollProfile(t);return std::min(rollProfileDistance(profile,p),rollProfileDistance(repeat,p));};
        for(int seed=1;seed<=rolls;++seed){
            PatchVariation first(seed*104729+7),checked(seed*104729+7);first.favouriteRanges=checked.favouriteRanges=ranges;
            auto raw=doc;juce::String rawEdits,checkedEdits;
            bool safe=false;double initial=0,final=0;RollOutcome outcome;
            try{
                first.apply(raw,Roll::patch,"",settings,registry);
                auto take=rollRender(raw);safe=rollVerdict(before.loudness,take.loudness).accepted;
                initial=distance(take);rawEdits=edits(doc,raw);
            }catch(const std::invalid_argument& e){rawEdits=e.what();}
            try{outcome=rollChecked(checked,doc,Roll::patch,"",settings,registry);}
            catch(const std::invalid_argument& e){outcome.lastReason=e.what();}
            if(outcome.doc){
                if(settings.varyRoutes){
                    Runtime playing(doc.graph,sampleBank(doc),doc.spectral);
                    std::map<std::string,std::shared_ptr<Controls>> live;
                    for(const auto& n:doc.graph.nodes)live[n.id]=playing.controls(n.id);
                    std::array<float,quantum> block{};
                    playing.render(block.data(),quantum,{57,.8f,true,true});
                    const auto& result=*outcome.doc;
                    Runtime updated(result.graph,sampleBank(result),result.spectral);
                    std::map<std::string,std::vector<float>> expected;
                    for(const auto& n:result.graph.nodes)if(auto h=updated.controls(n.id)){
                        for(size_t k=0;k<panel(n.type).parameters.size();++k)
                            expected[n.id].push_back(h->values[k].load());
                    }
                    updated.prepareMovementEdit(live,doc.graph);
                    updated.continueMovementFrom(playing);
                    updated.render(block.data(),quantum,{57,.8f,true,false});
                    for(const auto& [id,values]:expected){
                        auto h=updated.controls(id);
                        for(size_t k=0;k<values.size();++k)
                            if(h->values[k].load()!=values[k])
                                throw std::runtime_error("Live Vary mismatch in "+name+" / "+id+" control "+std::to_string(k));
                    }
                }
                ++accepted;final=distance(rollRender(*outcome.doc));checkedEdits=edits(doc,*outcome.doc);
            }else checkedEdits=outcome.lastReason;
            ++total;
            csv<<juce::String(name).replace(","," ")<<","<<int(doc.graph.nodes.size())<<","<<seed<<","<<int(safe)<<","<<initial<<","
               <<int(bool(outcome.doc))<<","<<final<<","<<natural<<","<<outcome.draws<<","<<int(outcome.subtlePatch)<<","
               <<rawEdits.replace(","," ")<<","<<checkedEdits.replace(","," ")<<"\n";
        }
    }
    if(!folder.getChildFile("vary-impact.csv").replaceWithText(csv))throw std::runtime_error("Cannot save Vary audit");
    return juce::String(accepted)+" of "+juce::String(total)+" Vary rolls applied across "+juce::String(int(patches.size()))+" patches.\n";
}
// Reproduce a real Generate draw, including rejection and sample recall, for each
// device. Skip the expensive render if the first candidate offers no new coverage.
inline juce::String deviceCoverageAudit(const juce::File& folder){
    const auto registry=moduleRegistry();
    std::map<std::string,int> reached;
    const auto expected=registry.size()-1; // "No filter" intentionally passes its input through.
    juce::String report="device,seed,preview_rms,peak\n";
    for(int seed=1;seed<=12000 && reached.size()<expected;++seed){
        RollSettings settings;
        settings.evenDevices=seed%2;settings.modulesMin=settings.modulesMax=2+seed%7;
        settings.families[kSequencers].chance=seed%3?65:0;
        settings.routesMin=0;settings.routesMax=2;
        PatchVariation proposal(seed),verified(seed);
        auto starter=settings.evenDevices?proposal.drawStarter(settings):std::string{};
        std::string name;
        try{
            auto draft=proposal.generate(settings,registry,name,starter);
            if(std::none_of(draft.graph.nodes.begin(),draft.graph.nodes.end(),[&](const auto& n){return !reached.count(n.type);}))continue;
        }catch(const std::invalid_argument&){continue;}
        auto result=generateChecked(verified,settings,registry);
        if(!result.doc)continue;
        auto recalled=readRack(rackJSON(*result.doc));
        prepareSamples(recalled);
        const auto heard=measurePlayerOutput(recalled,true);
        if(!heard.finite || heard.rms<std::pow(10.,-45./20.) || heard.peak>MasterDynamics::ceiling+1e-5f)continue;
        auto active=compileGraph(recalled.graph,registry).nodes;
        for(int i:active){
            const auto& type=recalled.graph.nodes[size_t(i)].type;
            if(reached.emplace(type,seed).second)
                report<<juce::String(type)<<","<<seed<<","<<heard.rms<<","<<heard.peak<<"\n";
        }
    }
    if(!folder.createDirectory() || !folder.getChildFile("device-coverage.csv").replaceWithText(report))
        throw std::runtime_error("Could not write device coverage receipt");
    std::string missing;
    for(const auto& t:registry)if(t.id!="filter.bypass" && !reached.count(t.id))missing+=" "+t.id;
    if(!missing.empty())throw std::runtime_error("Missing from audible, recalled generated patches:"+missing);
    // A sounding carrier cannot stand in for a working modulation route. Start with
    // each source disconnected, use the normal routing roll, and compare the same
    // performance with just the new route enabled and disabled.
    juce::String routes="source,destination,seed,difference_db,repeat_db\n";
    for(const auto& type:{"mod.segments","mod.poly_slope","mod.random_sampler"}){
        RackDocument fixture;
        fixture.graph.nodes={{"voice","osc.variable",{{"shape",.45f},{"sync",2}}},
                             {"source",type,{}}};
        auto& source=fixture.graph.nodes.back();
        if(source.type=="mod.segments")source.parameters={{"loop3",1},{"slider3",.3f}};
        if(source.type=="mod.poly_slope")source.parameters={{"range",0},{"mode",1},{"frequency",8}};
        fixture.graph.outputs={{"voice","out"}};
        RollSettings settings;settings.routesMin=settings.routesMax=1;settings.depthMin=settings.depthMax=55;
        bool heard=false;
        const auto baseline=rollRender(fixture);
        const double repeat=rollDifference(baseline.samples,rollRender(fixture).samples);
        for(int seed=1;seed<=128 && !heard;++seed){
            PatchVariation generator(seed);
            auto routed=fixture;
            generator.apply(routed,Roll::modulation,"",settings,registry);
            const auto& route=routed.graph.modulations.back();
            if(route.source.node!="source")continue;
            const auto take=rollRender(routed);
            const auto difference=rollDifference(baseline.samples,take.samples);
            heard=take.loudness.finite && take.loudness.rms>.0056 && take.loudness.peak<.99 && difference>=std::max(-36.,repeat+6);
            if(heard)routes<<type<<"."<<juce::String(route.source.port)<<","<<juce::String(route.destination.port)<<","<<seed<<","<<difference<<","<<repeat<<"\n";
        }
        if(!heard)throw std::runtime_error(std::string("No audible route from disconnected ")+type);
    }
    if(!folder.getChildFile("route-impact.csv").replaceWithText(routes))throw std::runtime_error("Could not write route impact");
    return juce::String(int(reached.size()))+" devices covered in audible generated racks.\n";
}
inline juce::String rollAudit(const juce::File& folder,const juce::StringArray& args){
    // The panel's defaults since request 205: controls as a 10-30% share. controls=a-b switches to fixed counts.
    if(args.contains("devices=1"))return deviceCoverageAudit(folder);
    RollSettings s;s.share=true;int rolls=8;juce::File extra,ratingsFile;std::vector<juce::File> selectedFiles;std::optional<ModuleDiceRange> localDice;bool impact=false;
    for(const auto& a:args){
        const auto key=a.upToFirstOccurrenceOf("=",false,false),value=a.fromFirstOccurrenceOf("=",false,false);
        auto range=[&](int& lo,int& hi){lo=value.upToFirstOccurrenceOf("-",false,false).getIntValue();hi=value.contains("-")?value.fromFirstOccurrenceOf("-",false,false).getIntValue():lo;};
        if(key=="amount")s.amount=value.getIntValue();else if(key=="model")s.modelChance=value.getIntValue();else if(key=="rolls")rolls=value.getIntValue();
        else if(key=="diceAmount"){localDice.emplace();range(localDice->amountMin,localDice->amountMax);}
        else if(key=="evenDevices")s.evenDevices=value.getIntValue()!=0;
        else if(key=="deviceRoutes" || key=="routeDepth"){if(key=="routeDepth")range(s.depthMin,s.depthMax);}
        else if(key=="favouriteSettings")ratingsFile=juce::File(value.unquoted());
        else if(key=="impact")impact=value.getIntValue()!=0;
        else if(key=="reroute")s.varyRoutes=value.getIntValue()!=0;
        else if(key=="profile"){
            auto data=juce::JSON::parse(juce::File(value.unquoted()));
            if(!data.isObject())throw std::invalid_argument("Invalid audit settings file");
            s=RollSettings::fromVar(data);
        }
        else if(key=="patchFile")selectedFiles.emplace_back(value.unquoted());
        else if(key=="patches")extra=juce::File(value.unquoted());
        else if(key=="controls"){range(s.controlsMin,s.controlsMax);s.share=false;}else if(key=="share"){range(s.shareMin,s.shareMax);s.share=true;}
        else if(key=="modules"){if(value.endsWith("all")){s.modulesMin=value.upToFirstOccurrenceOf("-",false,false).getIntValue();s.modulesMax=RollSettings::kAllModules;}else range(s.modulesMin,s.modulesMax);}
        else if(key=="lfos")range(s.routesMin,s.routesMax);
        else throw std::runtime_error("Unknown audit option "+a.toStdString());
    }
    s.validate();
    if(localDice){
        localDice->countMin=s.controlsMin;
        localDice->countMax=s.controlsMax;
        if(!localDice->valid())throw std::invalid_argument("Invalid audit dice range");
    }
    if(!folder.createDirectory())throw std::runtime_error("Cannot create "+folder.getFullPathName().toStdString());
    std::vector<std::pair<std::string,RackDocument>> patches;
    for(const auto& file:selectedFiles)patches.push_back({file.getFileNameWithoutExtension().toStdString(),readRack(juce::JSON::parse(file))});
    if(selectedFiles.empty())for(const auto& f:factoryPresets())patches.push_back({"factory "+std::to_string(f.starter)+" "+f.info.name,factoryDocument(f.starter,.25f)});
    if(extra.isDirectory())for(const auto& file:extra.findChildFiles(juce::File::findFiles,true,"*.optisynth"))
        try{patches.push_back({file.getFileNameWithoutExtension().toStdString(),readRack(juce::JSON::parse(file))});}catch(...){}
    if(args.contains("deviceRoutes=1")){
        juce::String csv="patch,module,outcome,connection_or_reason\n";
        const auto registry=moduleRegistry();
        int heard=0,tested=0;
        for(auto& [name,doc]:patches){
            // Normal preset loading prunes obsolete curated panel entries before publishing.
            prunePanel(doc);
            prepareSamples(doc);
            const auto active=compileGraph(doc.graph,registry).nodes;
            if(active.empty())continue;
            auto chosen=active.front();
            for(int i:active)if(isSequencerModule(doc.graph.nodes[size_t(i)].type)){chosen=i;break;}
            const auto focus=doc.graph.nodes[size_t(chosen)].id;
            PatchVariation generator(137+tested++);
            RollOutcome result;
            try{result=rollChecked(generator,doc,Roll::deviceRouting,focus,s,registry);}
            catch(const std::invalid_argument& e){result.lastReason=e.what();}
            if(result.doc){
                auto recalled=readRack(rackJSON(*result.doc));prepareSamples(recalled);
                const auto level=rollListen(recalled);
                if(!level.finite || level.rms<1.e-5)throw std::runtime_error("Inaudible recalled device routing on "+name);
                auto originalWiring=*result.doc;originalWiring.graph.connections=doc.graph.connections;
                originalWiring.graph.modulations=doc.graph.modulations;
                if(juce::JSON::toString(rackJSON(originalWiring))!=juce::JSON::toString(rackJSON(doc)))
                    throw std::runtime_error("Routing die changed something besides wiring on "+name);
                ++heard;
            }
            csv<<juce::String(name).replace(","," ")<<","<<focus<<","<<(result.doc?"applied":"retained")<<","
               <<juce::String(result.doc?result.result:result.lastReason).replace(","," ")<<"\n";
        }
        if(!folder.getChildFile("device-routes.csv").replaceWithText(csv) || !heard)throw std::runtime_error("Device routing audit failed");
        return juce::String(heard)+" audible edits across "+juce::String(tested)+" patches.\n";
    }
    std::shared_ptr<const PatchVariation::FavouriteRanges> ranges;
    if(ratingsFile!=juce::File{}){
        if(!ratingsFile.existsAsFile())throw std::runtime_error("Missing favourites settings file");
        FavouriteRangeCache cache;
        ranges=cache.get(ratingsFile,juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Optisynth/Presets"));
        s.preferFavourites=true;
        std::fprintf(stderr,"Favourite ranges: %zu matched device parameters.\n",ranges->size());
    }
    if(impact)return varyImpactAudit(folder,s,rolls,patches,ranges);
    struct Tally { int draws=0,legacyAccepted=0,legacySilent=0,accepted=0,failed=0,eased=0,drawsUsed=0,rawJudged=0,rawInaudible=0,checkedJudged=0,checkedInaudible=0; };
    std::map<std::string,Tally> tally;
    juce::String csv="patch,mode,seed,legacy_accepted,actual_change_db,silent,checked_accepted,checked_change_db,checked_draws,eased_amount,reason\n";
    juce::String masterLevels="patch,raw_rms,raw_peak,master_rms,device_peak\n";
    int skipped=0;const auto registry=moduleRegistry();
    for(auto& [name,doc]:patches){
        if(rolls==0)break;   // rolls=0: generated racks only
        std::fprintf(stderr,"Auditing %s\n",name.c_str());
        try{prepareSamples(doc);}catch(...){}
        RollLoudness before,legacyBefore;
        try{before=rollListen(doc);legacyBefore=legacyProbe(doc);}catch(...){++skipped;continue;}
        if(!before.finite||before.rms<=1e-4){++skipped;continue;}   // silent before any roll: nothing to judge
        const auto output=measurePlayerOutput(doc,false);
        if(!output.finite || output.rms<=1e-5 || output.peak>MasterDynamics::ceiling+1e-6f)
            throw std::runtime_error("Master output failed for "+name);
        masterLevels<<juce::String(name).replace(","," ")<<","<<before.rms<<","<<before.peak<<","<<output.rms<<","<<output.peak<<"\n";
        std::vector<std::string> targets;
        for(const auto& node:doc.graph.nodes)if(PatchVariation::canRoll(doc,node))targets.push_back(node.id);
        // Request 203: per-edit audibility for targeted rolls, against two takes of the unedited patch.
        std::map<int,std::pair<std::vector<float>,double>> reference;   // seconds -> (take, take-to-take difference)
        auto takeFor=[&](int seconds)->const std::pair<std::vector<float>,double>&{
            auto it=reference.find(seconds);
            if(it==reference.end()){
                auto a=rollRender(doc,seconds),b=rollRender(doc,seconds);
                it=reference.emplace(seconds,std::make_pair(a.samples,rollDifference(a.samples,b.samples))).first;
            }
            return it->second;
        };
        for(auto mode:{Roll::module,Roll::patch,Roll::chain,Roll::modulation,Roll::cv,Roll::rerollRoutes}){   // Vary patch covers the old selection roll (request 205)
            const std::string modeName=mode==Roll::module?"module":mode==Roll::patch?"patch":mode==Roll::subset?"selection":mode==Roll::chain?"chain":mode==Roll::cv?"cv cable":
                mode==Roll::rerollRoutes?"reroll routes":"modulation";
            const bool targeted=mode==Roll::module||mode==Roll::modulation||mode==Roll::cv||mode==Roll::rerollRoutes;
            const int seconds=mode==Roll::modulation||mode==Roll::cv||mode==Roll::rerollRoutes?6:3;
            for(int seed=1;seed<=rolls;++seed){
                if(mode==Roll::module && targets.empty())continue;
                const auto focus=mode==Roll::module?targets[size_t(seed-1)%targets.size()]:std::string{};
                auto baseline=doc;
                if(localDice && mode==Roll::module)baseline.diceRanges[focus]=*localDice;
                // Request 212: reroll routes starts from the patch with routes added by an earlier roll.
                if(mode==Roll::rerollRoutes){PatchVariation pre(uint32_t(seed*6151+3));try{pre.apply(baseline,Roll::modulation,"",s,registry);}catch(...){continue;}}
                auto next=baseline;PatchVariation g(uint32_t(seed*7919+int(std::hash<std::string>{}(name)%1000)));g.favouriteRanges=ranges;
                try{g.apply(next,mode,focus,s,registry);}catch(...){continue;}
                // Request 213: control rolls never change cables or movements.
                auto wiring=[mode](const RackDocument& x){std::string w;
                    if(mode==Roll::patch)for(const auto& n:x.graph.nodes)if(PatchVariation::rollMovement(n.id))for(const auto& p:n.parameters)w+=n.id+"."+p.first+"="+std::to_string(p.second)+";";
                    for(const auto& c:x.graph.connections)w+=c.source.node+"."+c.source.port+">"+c.destination.node+"."+c.destination.port+";";
                    for(const auto& m:x.graph.modulations)w+=m.source.node+"."+m.source.port+"~"+m.destination.node+"."+m.destination.port+"="+std::to_string(m.amount)+";";
                    return w;};
                if((mode==Roll::module||mode==Roll::patch)&&wiring(next)!=wiring(baseline))
                    throw std::runtime_error("A "+modeName+" roll changed the cables or movements of "+name);
                auto& t=tally[modeName];++t.draws;
                RollLoudness actual,legacy;
                try{actual=rollListen(next);legacy=legacyProbe(next);}catch(...){actual={0,0,false};legacy={0,0,false};}
                const bool legacyOk=legacyAccepts(legacyBefore,legacy);
                if(targeted){
                    try{
                        std::pair<std::vector<float>,double> own;
                        if(mode==Roll::rerollRoutes){auto a=rollRender(baseline,seconds),b=rollRender(baseline,seconds);own={a.samples,rollDifference(a.samples,b.samples)};}
                        const auto& ref=mode==Roll::rerollRoutes?own:takeFor(seconds);
                        if(ref.second<-15){
                            ++t.rawJudged;
                            if(rollDifference(ref.first,rollRender(next,seconds).samples)<std::max(ref.second+6,-36.0))++t.rawInaudible;
                        }
                    }catch(...){}
                }
                const auto verdict=rollVerdict(before,actual);
                const bool silent=!actual.finite||verdict.change<-20||actual.rms<std::pow(10.0,-54/20.0);
                if(legacyOk){++t.legacyAccepted;if(silent)++t.legacySilent;}
                PatchVariation h(uint32_t(seed*104729+7));h.favouriteRanges=ranges;
                RollOutcome outcome;
                try{outcome=rollChecked(h,baseline,mode,focus,s,registry);}catch(...){}
                if(mode==Roll::module && outcome.doc){
                    auto others=*outcome.doc;
                    for(size_t i=0;i<doc.graph.nodes.size();++i)if(doc.graph.nodes[i].id==focus)others.graph.nodes.at(i)=doc.graph.nodes[i];
                    if(juce::JSON::toString(rackJSON(others))!=juce::JSON::toString(rackJSON(baseline)))
                        throw std::runtime_error("Module die changed another part of "+name);
                }
                if(outcome.doc){++t.accepted;t.drawsUsed+=outcome.draws;if(outcome.eased>=0)++t.eased;
                    if(targeted&&outcome.audibilityJudged){++t.checkedJudged;if(outcome.moved<-36)++t.checkedInaudible;}}else ++t.failed;
                csv<<juce::String(name).replace(","," ")<<","<<modeName<<","<<seed<<","<<int(legacyOk)<<","<<juce::String(verdict.change,1)<<","<<int(silent)<<","
                   <<int(bool(outcome.doc))<<","<<juce::String(outcome.verdict.change,1)<<","<<outcome.draws<<","<<outcome.eased<<","<<juce::String(outcome.lastReason).replace(","," ")<<"\n";
            }
        }
    }
    juce::String summary;
    summary<<"Roll audit: Amount "<<s.amount<<"%, controls "<<(s.share?juce::String(s.shareMin)+"-"+juce::String(s.shareMax)+"% of each module":juce::String(s.controlsMin)+"-"+juce::String(s.controlsMax))
           <<", modules "<<s.modulesMin<<"-"<<(s.modulesMax==RollSettings::kAllModules?juce::String("all"):juce::String(s.modulesMax))<<", LFOs "<<s.routesMin<<"-"<<s.routesMax
           <<", model change "<<s.modelChance<<"%, "<<rolls<<" draws per mode per patch; "<<int(patches.size())-skipped<<" patches judged, "<<skipped<<" silent or unrenderable before rolling.\n";
    if(localDice)summary<<"Targeted module dice used a local Amount range of "<<localDice->amountMin<<"–"<<localDice->amountMax<<"%.\n";
    for(const auto& [mode,t]:tally)
        summary<<mode<<": "<<t.draws<<" draws. Old check accepted "<<t.legacyAccepted<<", of which "<<t.legacySilent<<" were silent or more than 20 dB down. "
               <<"New check: "<<t.accepted<<" sounding results ("<<t.eased<<" with Amount eased), "<<t.failed<<" refused after ten draws, "
               <<juce::String(t.accepted?double(t.drawsUsed)/t.accepted:0.0,1)<<" draws on average."
               <<(t.rawJudged?juce::String(" Single draws with no audible change: ")+juce::String(t.rawInaudible)+" of "+juce::String(t.rawJudged)
                              +"; after the check: "+juce::String(t.checkedInaudible)+" of "+juce::String(t.checkedJudged)+".":juce::String())<<"\n";
    juce::String generations="seed,modules,rms_dbfs,peak,attempts,patch\n";
    constexpr int generationCount=64;
    for(int seed=1;seed<=generationCount;++seed){
        PatchVariation generator(uint32_t(65537*seed));generator.favouriteRanges=ranges;
        auto generationSettings=s;
        // Exercise note-driven and clock-driven graphs at each range profile.
        if(seed%2==0 && s.modulesMax>=2){generationSettings.families[kSequencers].included=true;generationSettings.families[kSequencers].chance=100;
            generationSettings.modulesMin=std::max(2,s.modulesMin);}
        auto result=generateChecked(generator,generationSettings,registry);
        if(!result.doc)throw std::runtime_error("Generation seed "+std::to_string(seed)+": "+result.lastReason);
        const auto& doc=*result.doc;
        const auto l=measurePlayerOutput(doc,true);
        const int count=PatchVariation::budgetCount(doc);
        if(!l.finite || l.rms<std::pow(10.,-45/20.) || l.peak>MasterDynamics::ceiling+1e-6f || count<generationSettings.modulesMin || count>std::min(generationSettings.modulesMax,8))
            throw std::runtime_error("Generated rack failed independent playback or module-count check: seed "+std::to_string(seed)+", "+std::to_string(count)+" modules ("
                +std::to_string(generationSettings.modulesMin)+"-"+std::to_string(generationSettings.modulesMax)+"), rms "+std::to_string(l.rms)+", peak "+std::to_string(l.peak)+": "+result.summary);
        generations<<seed<<","<<count<<","<<juce::String(20*std::log10(l.rms),2)<<","<<juce::String(l.peak,4)<<","<<result.attempts
                   <<","<<juce::String(result.summary).replace(","," /")<<"\n";
    }
    summary<<generationCount<<" generated racks passed independent playback, peak and module-count checks.\n";
    if(!folder.getChildFile("generated-racks.csv").replaceWithText(generations))throw std::runtime_error("Cannot write generation audit");
    if(!folder.getChildFile("master-output.csv").replaceWithText(masterLevels))throw std::runtime_error("Cannot write master output levels");
    folder.getChildFile("roll-audit.csv").replaceWithText(csv);
    folder.getChildFile("roll-audit.txt").replaceWithText(summary);
    return summary;
}
}
