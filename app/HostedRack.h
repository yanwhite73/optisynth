#pragma once
#include "PatchIO.h"
#include "../src/modular/player.h"

namespace optisynth {
inline juce::var layerMixJSON(const Player::LayerMix& m){
    auto* mix=new juce::DynamicObject;
    mix->setProperty("level",double(m.level.load()));mix->setProperty("pan",double(m.pan.load()));
    mix->setProperty("mute",m.mute.load());mix->setProperty("solo",m.solo.load());mix->setProperty("keys",m.keys.load());
    mix->setProperty("lowCut",m.lowCut.load());mix->setProperty("cutoffHz",double(m.cutoffHz.load()));
    mix->setProperty("compress",m.compress.load());mix->setProperty("thresholdDb",double(m.thresholdDb.load()));
    return juce::var(mix);
}
inline void restoreLayerMix(Player::LayerMix& m,const juce::var& mv){
    m.level=std::clamp(float(double(mv.getProperty("level",1.0))),0.f,1.5f);m.pan=std::clamp(float(double(mv.getProperty("pan",0.0))),-1.f,1.f);
    m.mute=bool(mv.getProperty("mute",false));m.solo=bool(mv.getProperty("solo",false));m.keys=bool(mv.getProperty("keys",false));
    m.lowCut=bool(mv.getProperty("lowCut",false));m.compress=bool(mv.getProperty("compress",false));
    m.cutoffHz=std::clamp(float(double(mv.getProperty("cutoffHz",LayerInserts::defaultCutHz))),20.f,2000.f);
    m.thresholdDb=std::clamp(float(double(mv.getProperty("thresholdDb",LayerInserts::defaultThresholdDb))),-48.f,0.f);
}
}

// The processor owns both sound and patch state across editor lifetimes.
// The editor binds to the existing controls without re-publishing the graph.
struct HostedRack {
    using Handles = std::map<std::string, std::shared_ptr<optisynth::Controls>>;
    struct StoredLayer {
        bool used=false;
        optisynth::RackDocument document;
        Handles handles;
        std::shared_ptr<optisynth::RouteControls> routes;
        std::string presetKey,selected;
        bool presetDirty=false;
        int activeCount=0;
    };
    using Layers=std::array<StoredLayer,optisynth::Player::layerCount>;
    struct Snapshot {
        Layers layers;
        int layer=0;
        bool multi=false;
        optisynth::PresetInfo multiInfo;
        std::string multiKey;
        optisynth::RackDocument document;
        Handles handles;
        std::shared_ptr<optisynth::RouteControls> routes;
        int active = 0;
        uint64_t revision = 0;
        juce::String error;
        std::string preset;
        bool edited = false;
    };
    virtual ~HostedRack() = default;
    virtual optisynth::Player& engine() = 0;
    virtual uint64_t revision() const = 0;
    virtual Snapshot snapshot() = 0;
    virtual void edit(uint64_t, const optisynth::RackDocument&, const std::string&, bool) = 0;
    virtual void layout(uint64_t,int,bool,const Layers&,const StoredLayer&,const optisynth::PresetInfo&,const std::string&) = 0;
    virtual void loadMulti(const juce::var&,const juce::File&) = 0;
    virtual bool publish(uint64_t, const optisynth::RackDocument&, const Handles&,
                         std::shared_ptr<optisynth::RouteControls>, std::unique_ptr<optisynth::Runtime>, bool) = 0;
    virtual void keyboardNote(int note, float velocity) = 0;
    virtual uint64_t audioBlocks() const = 0;
    virtual double hostBpm() const = 0;
};
