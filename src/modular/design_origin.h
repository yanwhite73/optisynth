#pragma once
// Request 306: modules ported from open hardware carry a name that says what they do, and an origin
// line naming the design they follow. The upstream guideline (pichenettes/eurorack README) asks that
// "Mutable Instruments" not appear on derivative works and advises against keeping the module names
// as the derivative's name; the origin line refers to the design the module follows.
#include <string>

namespace optisynth {
inline const char* designOrigin(const std::string& type){
    if(type=="osc.skein")return "Braids";
    if(type=="osc.macro")return "Plaits";
    if(type=="fx.meta_modulator")return "Warps";
    if(type=="mod.random_sampler")return "Marbles";
    if(type=="mod.poly_slope")return "Tides 2";
    if(type=="mod.segments")return "Stages";
    if(type=="resonator.physical")return "Rings";
    if(type=="resonator.modal_synth")return "Elements";
    if(type=="fx.granular_texture")return "Clouds";
    if(type=="fx.granular_tape")return "Beads";
    if(type=="fx.prism_tank")return "Clouds Parasites";
    if(type=="resonator.carillon")return "SMR";
    if(type=="osc.murmur")return "Ensemble Oscillator";
    if(type=="fx.twin_loops")return "DLD";
    return nullptr;
}
// "Macro oscillator  ·  after Braids", or the plain name for first-party modules.
inline std::string nameWithOrigin(const std::string& name,const std::string& type){
    const char* origin=designOrigin(type);
    return origin?name+"  \xc2\xb7  after "+origin:name;
}
}
