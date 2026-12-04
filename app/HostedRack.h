#pragma once
#include "PatchIO.h"
#include "../src/modular/player.h"

// The processor owns both sound and patch state across editor lifetimes.
// The editor binds to the existing controls without re-publishing the graph.
struct HostedRack {
    using Handles = std::map<std::string, std::shared_ptr<optisynth::Controls>>;
    struct Snapshot {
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
    virtual bool publish(uint64_t, const optisynth::RackDocument&, const Handles&,
                         std::shared_ptr<optisynth::RouteControls>, std::unique_ptr<optisynth::Runtime>, bool) = 0;
    virtual void keyboardNote(int note, float velocity) = 0;
    virtual uint64_t audioBlocks() const = 0;
    virtual double hostBpm() const = 0;
};
