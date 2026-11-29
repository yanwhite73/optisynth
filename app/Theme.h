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
}
