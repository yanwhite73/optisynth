#pragma once
#include <JuceHeader.h>
#include "../src/modular/runtime.h"

// Requests 186, 188, 189: one family colour scheme used by the module browser, Randomise and the
// module cards, so what a module is reads at a glance.
namespace optiui {
enum ModuleFamily { kFamilySources, kFamilyResonators, kFamilyFilters, kFamilyEnvelopes, kFamilyModulation, kFamilyEffects, kFamilySequencers, kFamilyUtilities, kFamilyCount };
inline int moduleFamily(const std::string& type){
    if(type.rfind("seq.",0)==0)return kFamilySequencers;
    const auto& f=optisynth::panel(type).family;
    if(f=="source"||f=="engine")return kFamilySources;
    if(f=="resonator")return kFamilyResonators;
    if(f=="filter")return kFamilyFilters;
    if(f=="envelope")return kFamilyEnvelopes;
    if(f=="modulator")return kFamilyModulation;
    if(f=="effect")return kFamilyEffects;
    if(f=="sequencer"||f=="performance"||f=="arpeggiator")return kFamilySequencers;
    return kFamilyUtilities;
}
inline const char* familyName(int f){
    static const char* names[kFamilyCount]={"Sources","Resonators","Filters","Envelopes","Modulation","Effects","Sequencers","Utilities"};
    return names[std::clamp(f,0,kFamilyCount-1)];
}
inline juce::Colour familyColour(int f){
    static const juce::uint32 c[kFamilyCount]={0xff4fb3d9,0xffa78bfa,0xff7bc96f,0xffe6b450,0xffef8a4c,0xff5c8df0,0xffe86fa5,0xff9aa3a8};
    return juce::Colour(c[std::clamp(f,0,kFamilyCount-1)]);
}
// Surfaces and text shared by the new panels.
namespace theme {
inline const juce::Colour surface(0xff1c2125),raised(0xff252b30),line(0xff3a4247),text(0xffe8e5d8),dim(0xff9aa3a8),accent(0xff86b9c7),primary(0xffe0a458);
}
// Request 207: the next free slot in the rack and on the synth panel offers to add a module.
struct AddTile final : juce::Button {
    AddTile():juce::Button("Add module"){setTooltip("Add a module: browse, filter and sort the catalogue");setTitle("Add module");}
    void paintButton(juce::Graphics& g,bool over,bool down) override {
        auto r=getLocalBounds().toFloat().reduced(3);
        const auto colour=over||down?theme::accent:theme::line.brighter(.4f);
        juce::Path outline;outline.addRoundedRectangle(r,6);
        juce::Path dashed;const float dashes[]={6,5};juce::PathStrokeType(1.5f).createDashedStroke(dashed,outline,dashes,2);
        g.setColour(colour.withAlpha(down?.25f:over?.12f:.05f));g.fillRoundedRectangle(r,6);
        g.setColour(colour);g.fillPath(dashed);
        const auto c=r.getCentre().translated(0,-10);
        g.drawLine(c.x-14,c.y,c.x+14,c.y,3);g.drawLine(c.x,c.y-14,c.x,c.y+14,3);
        g.setFont(juce::Font(juce::FontOptions(13.f)));g.drawText("Add module",r.withTop(c.y+20).withHeight(20).toNearestInt(),juce::Justification::centredTop);
    }
};
}
