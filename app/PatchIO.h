#pragma once
#include "../src/modular/hand_drum.h"
#include "../src/modular/design_origin.h"
#include <JuceHeader.h>
#include "../src/modular/rack.h"
#include "../src/modular/sequencer.h"
#include "../src/modular/pattern.h"
#include "../src/modular/analog.h"
#include "../src/modular/reference_sequencers.h"
#include "../src/modular/drum_machine_module.h"
#include "../src/drum/drum_kits.h"
#include "PerformanceStateIO.h"
#include <set>

namespace optisynth {
struct SampleReference { std::string path,fingerprint;SamplePtr data; };
// Request 71: browser metadata, preferred view and synth-panel layout travel with the patch.
struct PresetInfo { std::string name,category,description; std::vector<std::string> tags; };
struct PanelControl { std::string node,parameter,label; };   // empty parameter: open the module's editor
struct PanelSection { std::string title; std::vector<PanelControl> controls; };
struct PanelLayout { std::string style; std::vector<PanelSection> sections; };
struct ModuleDiceRange {
    int amountMin=35,amountMax=35,countMin=2,countMax=6;
    bool valid() const {
        return 0<=amountMin && amountMin<=amountMax && amountMax<=100 &&
               1<=countMin && countMin<=countMax && countMax<=16;
    }
};
struct RackDocument { GraphSpec graph; float gain=.25f; std::map<std::string,SampleReference> samples; SpectralBank spectral; float tempo=120;
    PresetInfo info; std::string view; PanelLayout panel;
    std::vector<std::vector<std::string>> rows;   // request 72: rack rows chosen by hand; empty = wrap to the window
    std::set<std::string> rollLocks; // Whole modules or individual controls protected from rolls.
    std::map<std::string,ModuleDiceRange> diceRanges;
    bool usePatchTempo=false;
    std::set<std::string> routingDice;
};
inline SpectralPtr effectiveSpectral(const RackDocument& d,const std::string& id){
    auto state=d.spectral.find(id);if(state==d.spectral.end()||!state->second)return {};
    auto patch=state->second->patch;auto values=partials::liveValues(patch);const auto& specs=panel("spectral.engine").parameters;
    for(const auto& node:d.graph.nodes)if(node.id==id)for(const auto& v:node.parameters){
        const auto p=std::find_if(specs.begin(),specs.end(),[&](const Parameter& x){return x.id==v.first;});
        if(p!=specs.end()&&size_t(p-specs.begin())<values.size())values[size_t(p-specs.begin())]=v.second;
    }
    partials::applyLiveValues(patch,values);return spectralPreset(std::move(patch),state->second->tables);
}
inline const std::vector<std::string>& presetCategories() {
    static const std::vector<std::string> c{"Pad","Keys","Lead","Ostinato","Bass","Drums","Percussion","Sequence","Texture","Drone","Template"};return c;   // Drums: request 238
}
inline const std::vector<std::string>& panelStyles() {static const std::vector<std::string> s{"graphite","slate","walnut","ivory"};return s;}
// Tags are lower-case words joined by hyphens, at most 32 characters, 16 per preset.
inline std::string normaliseTag(const std::string& text) {
    std::string t;bool gap=false;
    for(unsigned char c:text){
        if(std::isalnum(c)){if(gap&&!t.empty())t+='-';gap=false;t+=char(std::tolower(c));}
        else if(c=='-'||c=='_'||c==' '||c=='+'||c=='.')gap=true;
    }
    return t.substr(0,32);
}
inline std::vector<std::string> parseTags(const std::string& text) {
    std::vector<std::string> tags;size_t start=0;
    while(start<=text.size()){
        const auto end=std::min(text.find(',',start),text.size());auto tag=normaliseTag(text.substr(start,end-start));
        if(!tag.empty()&&std::find(tags.begin(),tags.end(),tag)==tags.end()&&tags.size()<16)tags.push_back(tag);
        start=end+1;
    }
    return tags;
}
inline bool isSequencerModule(const std::string& type){return isSequencer(type)||type=="seq.performance"||isReferenceSequencer(type);}
// Curated front panels for the four pad starters (padPatch node IDs).
inline PanelLayout padPanel(int model) {
    const bool prophet=model==1,xpander=model==2,drone=model==3;
    PanelLayout l;l.style=prophet?"walnut":model==0?"slate":xpander?"graphite":"ivory";
    auto vco=[](const char* title,const char* node){PanelSection s{title,{}};
        for(const char* p:{"transpose","fine","saw","pulse","triangle","pulse_width","drift"})s.controls.push_back({node,p,""});return s;};
    l.sections.push_back(vco("OSCILLATOR A","vco1"));l.sections.push_back(vco("OSCILLATOR B","vco2"));
    l.sections.push_back({"MIXER",{{"osc_mix","gain_a","Osc A"},{"osc_mix","gain_b","Osc B"}}});
    if(prophet)l.sections.push_back({"POLY-MOD",{{"polymod","osc_amount","Osc B"},{"polymod","env_amount","Filter env"},{"vco1","fm_depth","Freq A"},{"vco1","pwm_depth","PW A"},{"filter","fm_depth","Filter"}}});
    PanelSection f{"FILTER",{{"filter","cutoff_hz",""},{"filter","resonance",""},{"filter","env_octaves",""},{"filter","key_track",""},{"filter","drive",""}}};
    if(!prophet)f.controls.push_back({"filter","fm_depth","FM depth"});
    f.controls.push_back({"filter",prophet?"poles":xpander?"pole_mix":"mode",""});f.controls.push_back({"filter","quality",""});
    l.sections.push_back(f);
    auto env=[](const char* title,const char* node){return PanelSection{title,{{node,"attack",""},{node,"decay",""},{node,"sustain",""},{node,"release",""},{node,"velocity",""}}};};
    l.sections.push_back(env("FILTER ENVELOPE","filter_env"));l.sections.push_back(env("AMP ENVELOPE","amp_env"));
    PanelSection v{"VOICES",{{"voices","voices",""},{"voices","unison",""},{"voices","detune",""},{"voices","glide",""},{"voices","spread",""},{"voices","level",""}}};
    if(drone){v.controls.push_back({"voices","tuning",""});v.controls.push_back({"voices","root",""});}
    l.sections.push_back(v);
    l.sections.push_back({"MODULATION",{{"breath","rate","LFO rate"},{"breath","depth","LFO depth"},{"wheel","amount","Wheel"}}});
    PanelSection fx{"EFFECTS",{}};
    if(prophet)fx.controls={{"delay","mix","Delay"},{"delay","time_l_ms",""},{"delay","feedback",""}};
    else fx.controls={{"chorus","mix","Chorus"},{"chorus","rate_hz",""}};
    for(const char* p:{"mix","time_s","damping"})fx.controls.push_back({"reverb",p,std::string(p)=="mix"?"Reverb":""});
    l.sections.push_back(fx);return l;
}
// UTC revision time belongs to the sound; preserve it across unrelated app builds.
struct FactoryPreset { int starter; int64_t updatedSeconds; PresetInfo info; std::string view; };
// Browser order follows the former starter menu: instrument sounds, pads, then sequencer racks.
inline const std::vector<FactoryPreset>& factoryPresets() {
    static const std::vector<FactoryPreset> list{
        {0,1794935289,{"VA oscillator + filter","Template","Variable-shape oscillator, envelope-swept low-pass filter and VCA. A plain subtractive starting point.",{"subtractive","starter"}},"modular"},
        {1,1794935289,{"Modal percussion","Percussion","A struck bank of 24 resonant modes with an AHDSFR envelope.",{"modal","physical-model","struck"}},"modular"},
        {2,1794935289,{"Drum into resonator","Percussion","Analog-style drum exciting a modal resonator, then a band-pass filter.",{"drum","physical-model"}},"modular"},
        {3,1794935289,{"Two oscillators + shared filter","Template","Two variable oscillators a fifth apart, mixed into one filter.",{"subtractive","starter","detuned"}},"modular"},
        {4,1794940108,{"Sample into resonator","Percussion","The built-in click sample exciting a modal resonator. Drop a WAV on the sample player.",{"sample","physical-model"}},"modular"},
        {5,1794940108,{"Sample attack + resonator","Keys","The sample attack blended with its resonated tail.",{"sample","layered"}},"modular"},
        {6,1794943185,{"Spectral stereo + external LFO","Texture","The full spectral engine in stereo, its filter swept by a rack LFO.",{"stereo","evolving"}},"modular"},
        {7,1794943185,{"Spectral audio + LFO into resonator","Texture","The spectral engine through a modal resonator; the engine's LFO moves resonator brightness.",{"evolving"}},"modular"},
        {21,1795378702,{"Reed squelch","Bass","Two struck optical gates blend a resonant saw and a short sub. Play short notes with varying velocity.",{"squelch","pluck"}},"panel"},
        {22,1795378702,{"Glass loops","Percussion","Struck modal glass into independent clocked echoes. Hold one side and play over it.",{"modal","looping-delay","glass"}},"panel"},
        {25,1795523516,{"Optical vapour","Pad","An eight-voice reed chord. Play seq for overlapping reed lines, or hold keys for the octave swell.",{"polyphonic","swell"}},"panel"},
        {49,1795965000,{"Chord arp / Held wire","Ostinato","Press Play seq, then hold a chord. Latch keeps it sounding until the next chord. Save played steps on the arp card captures the phrase as an editable preset.",{"arpeggiator","held-chord","string","capture"}},"modular"},
        {51,1795966800,{"Memory loom / Passing thread","Sequence","An eight-step plucked-string figure. The accents repeat while one pitch decision evolves each lap. Catch pitch to keep a pass, then use Change one below the rhythm strip to loosen its pattern of accents.",{"generative","plucked-string","sequence"}},"modular"},
        {66,1796385600,{"Optidrummer / Hide and grain","Drums","Press Play. Doum holds the phrase together while two cabasa rubs trade weight. In part B the ka answers between the bass strokes.",{"frame","cabasa","ghosts","drum-machine"}},"modular"},
        {67,1796385601,{"Optidrummer / Wood into wire","Drums","A dry kick and a pair of claves mark the first two bars. In B the echo tom sends the last stroke of a double into the delay.",{"dub","claves","delay","drum-machine"}},"modular"},
        {68,1796383496,{"Meta modulator / Ring-mod percussion","Percussion","Drums ring-modulate the meta modulator's internal sine oscillator, turning skins into metal. Press Play seq. Turn Algorithm towards the multiplier and XOR, Timbre for the drive, and Oscillator pitch to retune the metal.",{"ring-mod","percussion","metallic","techno"}},"panel"},
        {69,1796383496,{"Meta modulator / Vocoded chords","Texture","The drums speak through a multiband resonator noise chord: the meta modulator's 20-band vocoder imposes the drums' rhythm and colour on the chord. Press Play seq. Timbre shifts the formants; Algorithm fully up freezes them.",{"vocoder","chords","rhythmic","evolving"}},"panel"},
        {72,1796396400,{"Tidal modulator / Four soundings","Drone","Four pitches from one cycling slope form a stereo chord. Shift selects the interval set. A second tidal modulator slowly changes the waveform.",{"drone","chord","stereo","sustained"}},"panel"},
        {84,1796474319,{"Macro oscillator / 808 machine","Drums","Three macro oscillator voices on the 808 models, each played by its own Euclidean sequencer: KICK, SNAR and CYMB. Press Play seq. Timbre sets each drum's decay or balance, Color its tone.",{"808","drums","techno","euclidean"}},"panel"},
        {85,1796474320,{"Macro oscillator / Meta morph","Sequence","META is on: a slow LFO into the FM input moves the macro oscillator through its models while a Memory loom line plays, from the analogue shapes through the digital filters, formants and FM. Press Play seq. FM amount sets how far it travels.",{"meta","morphing","evolving","sequence"}},"panel"},
        {86,1796474321,{"Macro oscillator / Vowel choir","Pad","Three voices of the macro oscillator's FOF vowel model. A slow envelope on Timbre moves each note from a to u while it holds. Press Play seq. Color shifts the formants.",{"vowels","choir","formant","pad"}},"panel"},
        {87,1796474322,{"Macro oscillator / Quantized plucks","Sequence","The random sampler's voltages and gates play the macro oscillator's plucked string. Its own quantizer puts the pitches on A minor pentatonic, and deja vu keeps a slowly changing loop. Press Play seq. Turn Quantizer for other scales.",{"generative","pluck","quantized","pentatonic"}},"panel"},
        {88,1796474323,{"Macro oscillator / Wave map lead","Lead","A Memory loom line on the macro oscillator's 16 x 16 wave map. Two slow LFOs travel across the map while the envelope brightens each note. Press Play seq.",{"wavetable","lead","evolving","digital"}},"panel"},
        {89,1796474324,{"Macro oscillator / Crushed FM bass","Bass","Feedback FM with the envelope on the FM amount, reduced to 8 bits at 16 kHz. Press Play seq. Timbre sets the modulation, Color the ratio, Bits and Sample rate the grit.",{"bass","fm","bit-crushed","techno"}},"panel"},
        {90,1796474325,{"Macro oscillator / Paraphonic chords","Keys","One macro oscillator voice playing WTx4: four wavetable voices in a chord. Color chooses the chord structure, Timbre morphs the waves. Press Play seq.",{"chords","wavetable","paraphonic","keys"}},"panel"},
        {91,1796474326,{"Macro oscillator / Granular cloud","Drone","The macro oscillator's granular cloud of sine grains, with two slow LFOs moving the density and the pitch scatter, into a long reverb. Plays without a sequencer.",{"granular","drone","texture","ambient"}},"panel"},
        {92,1796474327,{"Phaser / Swarm sweep","Texture","The macro oscillator's seven detuned saws through the Phaser: a slow sweep with feedback across the stereo field. Turn the Phaser's Rate, Depth and Feedback.",{"sweep","saws","drone","stereo"}},"panel"},
        {93,1796474328,{"SVF / Band-pass pluck","Sequence","A saw line through the Digital SVF band-pass. The envelope sweeps the resonant band up three octaves on each note. Press Play seq. Turn Resonance and Mod amount.",{"filter","band-pass","resonant","pluck"}},"panel"},
        {94,1796474329,{"SVF / High-pass shimmer","Texture","A bright saw drone through the Digital SVF high-pass, its cutoff swept by a slow LFO, into reverb. The low end thins and returns.",{"filter","high-pass","sweep","shimmer"}},"panel"},
        {95,1796474330,{"Spectral / Notch sweep","Pad","A slow line through the spectral high-pass and notch filters. The notch's own LFO sweeps it, and the AHDSFR envelope's hold and fade shape each note. Press Play seq.",{"filter","notch","envelope","pad"}},"panel"},
        {97,1796566356,{"Prophet / Brass","Lead","After the Prophet-5's factory Brass: two saws an octave down, a quick filter blip into a dark, sustained body. Play chords. The mod wheel adds vibrato.",{"brass","polyphonic","vintage","chords"}},"panel"},
        {98,1796566357,{"Prophet / Low strings","Pad","After the Prophet-5's factory Low Strings: a saw an octave down under a detuned saw, swelling in. Play chords. The mod wheel adds vibrato.",{"strings","polyphonic","vintage","swell"}},"panel"},
        {99,1796566358,{"Prophet / Sync lead","Lead","After the Prophet-5's factory Sync 1: oscillator A hard-synced to B, the filter envelope sweeping A's pitch for the tearing sync sweep. Play single lines. The mod wheel adds vibrato.",{"sync","lead","vintage","sweep"}},"panel"},
        {100,1796566359,{"Prophet / Electric piano","Keys","After the Prophet-5's factory Electric Piano: two square waves through a slowly closing filter, decaying like a struck note. Velocity sets the brightness and level.",{"piano","polyphonic","vintage","velocity"}},"panel"},
        {101,1796566360,{"Prophet / Clangerous bells","Keys","After the Prophet-5's factory Clangerous Bells: poly-mod, oscillator B frequency-modulating A at a non-harmonic ratio for metallic partials. Play sparse chords; they ring on.",{"bells","fm","metallic","vintage"}},"panel"},
        {102,1796566361,{"Prophet / Unison glide lead","Lead","After the Prophet-5's factory UniGlide: all five voices stacked on one note, detuned, gliding between notes through a resonant filter. Play legato lines. The mod wheel adds vibrato.",{"unison","glide","resonant","vintage"}},"panel"},
        {96,1796474331,{"Spectral / Band-pass steps","Sequence","A Euclidean rhythm through the spectral band-pass and low-pass. The AHDSFR envelope opens the band on each step. Press Play seq. Turn Cutoff and Resonance.",{"filter","band-pass","envelope","euclidean"}},"panel"},
        {82,1796471003,{"Macro oscillator / Sync bass","Bass","A Memory loom line on the macro oscillator's saw sync. The AD envelope opens the slave oscillator and shapes each note. Press Play seq. Turn Timbre for the sync interval, Color to blend the oscillators, and Envelope to Timbre for the bite.",{"bass","sync","techno","acid"}},"panel"},
        {83,1796471004,{"Macro oscillator / Crushed bells","Texture","The macro oscillator's struck bells, played four voices at a time, through 24 kHz, 8-bit reduction, into reverb. Press Play seq. Timbre sets the damping, Color the inharmonicity.",{"bells","bit-crushed","evolving","digital"}},"panel"},
        {74,1796399200,{"Segment generator / Held and released","Pad","Press Play seq. A bowed-string phrase alternates long holds with short responses. Segment generator columns 3–6 shape the bow envelope while column 1 slowly changes the string colour.",{"bowed","strings","swell"}},"panel"},
        {75,1796399201,{"Segment generator / Three-step lantern","Ostinato","Press Play seq. Three pitches cycle across a syncopated gate rhythm at 79 BPM. Column 6 sets the pluck decay. The dotted echo answers in the gaps.",{"ostinato","syncopated","dotted-echoes"}},"panel"},
        {73,1796396401,{"Tidal modulator / Lantern steps","Sequence","Press Play seq. A sparse 79 BPM mallet line with dotted echoes. Four phases from the tidal modulator move the strike colour, decay, echo return and wet mix.",{"sequence","mallet","dotted-echoes","sparse"}},"panel"},
        {70,1796386654,{"Random sampler / Generative bells","Sequence","The random sampler's gates and scale notes play two macro oscillator 2 voices: a modal bell on t1 and an inharmonic string on t3. Deja vu keeps an eight-step loop that slowly changes. Turn Deja vu towards 12 o'clock to lock the loop, down to set it free.",{"generative","random","bells","pentatonic"}},"panel"},
        {71,1796386654,{"Random sampler / Wandering chord","Drone","The random sampler's smooth voltages turn and spread a multiband resonator noise chord: no two passes alike. Steps shapes the movement from glides to jumps; Rate sets the pace.",{"random","drone","evolving","resonator"}},"panel"},
        {64,1796302800,{"Sine ensemble / Hypnotic FM bass","Bass","A Memory loom line plays a two-oscillator FM bass from the open Ensemble Oscillator design. Press Play seq. Each note knocks the Cross FM, fold and feedback open and lets them settle; two slow tempo-locked waves keep the tone moving. Try Knock > Cross FM, FM ratio and Glide.",{"fm","bass","hypnotic","sequence","evolving"}},"panel"},
        {65,1796302800,{"Sine ensemble / Ensemble drone","Drone","Ten sine oscillators on a scale, cross-modulating each other through Chebyshev warping, with no note needed. Slow waves move the FM and the spread, so the cluster shifts between chord and timbre. Turn Spread, Cross FM and Warp.",{"fm","drone","evolving","chords"}},"panel"},
        {62,1796250000,{"Multiband resonator / Struck chords","Percussion","Organic drift's drums strike six tuned bands, as the manual's marimba-and-gong patch: each hit rings a chord. Press Play seq. A slow wave turns the Rotation control and moves the chord around the ring at the Morph speed; Res (Q) runs from wood block to bell.",{"resonator","chords","percussion","evolving"}},"panel"},
        {63,1796250000,{"Multiband resonator / Noise chord","Drone","Nothing patched into the multiband resonator: its internal noise sounds through six resonant bands tuned to a pentatonic scale. Two slow waves rotate and spread the chord. Turn Res (Q) down for filtered noise or up for pure tones.",{"resonator","drone","evolving"}},"panel"},
        {50,1795966200,{"Twin looping delay / Shuttle glass","Sequence","A four-bar plucked phrase and two independent echo memories. Play seq. Hold B in the second half, reverse the captured phrase, then lower A Feed to hear its short repeats fade.",{"looping-delay","four-bars","plucked"}},"panel"},
        {48,1795953141,{"Macro oscillator 2 / Model walk","Sequence","One melody, a new synthesis model every bar. The sequencer's second lane steps the MODEL input and each note picks the change up, so you hear FM, waveshaping, harmonics, formants, chords, the modal resonator, wave terrain and the classic waveforms in turn. Press a model button to move the starting point.",{"sequence","generative"}},"panel"},
        {47,1795953140,{"Macro oscillator 2 / Struck FM","Sequence","A wandering pentatonic line strikes two-operator FM through the low-pass gate, over a slow harmonic bass. The internal envelope opens the modulation on every note. Turn Timbre and Harmonics, or press a model button.",{"fm","generative"}},"panel"},
        {46,1795953629,{"Modal synthesizer / Bowed resonance","Texture","A slow, wandering line bowed on a modal body, with a soft mallet at each onset and the module's own reverb. Bow, Geometry and Position drift slowly; try Contour, Space and the Resonator choice.",{"modal","bowed","sequence","generative"}},"panel"},
        {45,1795953628,{"Modal synthesizer / Bow and mallet","Keys","Each key strikes the body and then bows it while held. Bow and Strike set the blend, Contour the swell, Geometry the material and Space the width and room.",{"modal","bowed","keyboard"}},"panel"},
        {44,1795790106,{"Texture synthesizer / Drifting repeats","Texture","Play a few short notes. Position sets the delay, Drift rate moves it slowly, and Freeze holds the captured phrase.",{"delay","keyboard","movement"}},"panel"},
        {43,1795790105,{"Physical resonator / Open strings","Keys","Play a broken chord and let the strings overlap. Structure retunes the sympathetic strings and Damping sets how long they ring.",{"strings","keyboard"}},"panel"},
        {52,1796083200,{"Vowel cloud","Texture","Press Play seq: a slow Memory loom phrase drifts through a cloud of grains from a built-in vowel chord, into a long reverb. Play the keys too, or drop a WAV on the grain sampler to use your own recording.",{"granular","sample","texture","evolving","sequence"}},"modular"},
        {53,1796083200,{"Frozen vowels","Pad","Press Play seq: overlapping half notes build slow chords from frozen grains of the built-in vowel recording, the read point drifting. Play chords on the keys too.",{"granular","sample","pad","polyphonic","sequence"}},"panel"},
        {54,1796083200,{"Vowel stretch","Keys","Press Play seq: each held note reads the vowel recording at its own speed at any pitch, so the vowels move in time whatever key plays.",{"granular","sample","time-stretch","sequence"}},"panel"},
        {42,1795782633,{"Resonator into texture","Texture","A sequence strums the physical resonator's sympathetic strings and the texture synthesizer turns them into a granular cloud with reverb. Try the physical resonator's Resonator button and the texture synthesizer's Freeze.",{"granular","sequence","ambient"}},"panel"},
        {41,1795778989,{"Granular processor / Handpan drift","Texture","A steel handpan improvises in D minor and the granular processor turns it into slow clouds: long smooth grains, then an octave shimmer, then Freeze holds the harmony while the melody carries on. Each pass wanders differently.",{"granular","generative","handpan","ambient"}},"panel"},
        {40,1795734175,{"Seed rain","Texture","The reed chord falling through the granular processor's grains. Density sets how often seeds fall and Time how far back they reach. Press Freeze to hold the cloud.",{"granular","texture","reverb"}},"panel"},
        {24,1795523516,{"Prism afterimage","Ostinato","A pitched triangle mallet with a changing ceramic strike. Play seq for the four-bar mallet phrase and dotted echo.",{"mallet","modal","echo"}},"panel"},
        {23,1795378702,{"String afterglow","Pad","Slow drifting strings with ensemble movement and two independently held stereo echoes.",{"strings","swells","looping-delay"}},"panel"},
        {15,1795102287,{"OB swell","Pad","Oberheim-style 2-pole pad: two drifting saws, slow filter swell, chorus and long reverb. 8 voices.",{"analog","oberheim","swell","warm","ambient"}},"panel"},
        {16,1795102287,{"Prophet poly-mod","Pad","Prophet-style 4-pole pad; oscillator B and the filter envelope poly-modulate oscillator A and the filter. Stereo delay. 8 voices.",{"analog","prophet","evolving"}},"panel"},
        {19,1795118367,{"Xpander unison glide","Pad","Xpander-style HP2 + LP1 pole mix, 16 voices with unison 2 and glide.",{"analog","xpander","unison","glide","bright"}},"panel"},
        {20,1795118367,{"Just-intonation harmonic drone","Drone","Harmonic-series tuning on D, very slow envelopes and an 18 s reverb.",{"analog","just-intonation","drone","ambient","evolving"}},"panel"},
        {8,1795091315,{"Pattern / melodic voice","Sequence","Step pattern sequencer playing a filtered oscillator voice.",{"melodic","step"}},"modular"},
        {9,1795091315,{"Euclidean / modal percussion","Sequence","Euclidean rhythm generator striking modal percussion.",{"euclidean","percussion","modal"}},"modular"},
        {10,1795091315,{"Stage / pulsing voice","Sequence","Stage sequencer with per-stage pulses driving a voice.",{"pulsing","step"}},"modular"},
        {11,1795096264,{"Motion / Night current","Sequence","Berlin-school motion sequence on the spectral engine; CV lanes move filter cutoff and wave mix.",{"berlin-school","motion","evolving","dark"}},"modular"},
        {12,1795096264,{"Motion / Glass tide","Sequence","Brighter, higher motion sequence with an 11-step pitch lane against a 32-step loop.",{"berlin-school","motion","bright"}},"modular"},
        {13,1795100331,{"Performance / Four currents","Sequence","Four-track performance sequencer: bass voice, spectral, glass and drum.",{"multi-track","berlin-school"}},"modular"},
        {14,1795100331,{"Performance / Clockwork garden","Sequence","Four-track performance rack with swung, rooted patterns and chimes.",{"multi-track","generative"}},"modular"},
        {17,1795105055,{"Probability / Glass branches","Sequence","Weighted-probability pitch grid driving the spectral motion voice.",{"generative"}},"modular"},
        {18,1795105055,{"Orbit / Four satellites","Sequence","Four Euclidean rings with drift, each with its own accent lane.",{"euclidean","polyrhythm","generative"}},"modular"},
        {29,1795714101,{"Pakhawaj / Two hands","Drums","A dry twelve-beat study with bass, treble and coincident strokes. C bass, D open, E slap, F stopped, G fingers. The wheel adds hand pressure.",{"dhrupad","hand-percussion","physical-model"}},"panel"},
        {28,1795714100,{"Frame drum / Skin and rim","Drums","Five articulations across C D E F G. Two strike zones and three strengths per articulation use local frame-drum WAVs when present.",{"multisample","physical-model","hand-percussion"}},"panel"},
        {27,1795531650,{"Skin and vessel","Drums","Turn Frame to udu while the pattern plays. Strike position moves from palm to rim or shell. Short gates let the hand lift off the pot.",{"udu","physical-model","hand-percussion"}},"panel"},
        {26,1795523931,{"Clay and water","Drums","Four interlocking roles at 92 BPM. Fixed low strokes anchor softer rim, droplet and fingertip variations. Drop a local WAV on contact in the Modular view.",{"organic","drum-machine","physical-model"}},"panel"},
        {81,1796471100,{"Utilities / Reed current","Sequence","A held note brings in filter motion. Manual gain admits the LFO between accents; A amount reverses the sweep. Play seq for the seven-step phrase.",{"utilities","subtractive","polarizer","notch"}},"modular"},
        {61,1796230800,{"Optidrummer / Fourth-cycle rim","Drums","Organic drift at 96 BPM. On the fourth pass through part A, Tak step 15 plays two short rim strikes. Only the second adds a delay throw.",{"organic","rim","conditional","dub"}}, "modular"},
        {55,1796148388,{"Optidrummer / Organic drift","Drums","Frame drum, modelled udu, darbuka, frame-drum triplets, seeds, dust, swishes and drips. Lanes of 7, 9, 10, 11, 12, 13 and 15 steps evolve and shift their sounds. Play seq, then Open Optidrummer.",{"drum-machine","organic","polyrhythm","evolving"}},"modular"},
        {56,1796148388,{"Optidrummer / Psychedelic 126","Drums","Minimal psychedelic techno: a swept kick and rumble, drifting hats, live Euclidean rim and FM blip, plate and bell pings on 5 and 9, gourd seeds and triplets.",{"drum-machine","techno","polyrhythm","evolving"}},"modular"},
        {57,1796148388,{"Optidrummer / Hypnotic 124","Drums","Hypnotic techno: synth kick with ghost and gallop layers, clap, hats, a 12-step shaker, 5-step perc, 7-step FM blip and an echo tom.",{"drum-machine","techno","hypnotic"}},"modular"},
        {58,1796148388,{"Optidrummer / Dub 120","Drums","Dub techno: soft kick and heavy rumble, rim throws into the delay, dark hats, a modal bell ping and conga.",{"drum-machine","dub","techno"}},"modular"},
        {59,1796148388,{"Optidrummer / Organic 7-8","Drums","2+2+3 at 100 BPM: frame drum, darbuka, modelled udu and frame slaps, bongos, a 9-step log drum and agogo.",{"drum-machine","organic","odd-meter"}},"modular"},
        {60,1796148388,{"Optidrummer / Teentaal","Drums","Modelled tabla and bayan play the Teentaal theka, then the dugun, then a tihai that lands on sam.",{"drum-machine","tala","tabla"}},"modular"}};
    return list;
}
inline const FactoryPreset* factoryPreset(int starter) {
    for(const auto& f:factoryPresets())if(f.starter==starter)return &f;return nullptr;
}
// Four bars in bank A. Tied steps sustain one note identity across the grid.
inline PerformancePtr prismPerformance(bool mallet) {
    auto data=std::make_shared<PerformanceData>();
    const std::array<std::string,4> names = mallet
        ? std::array<std::string,4>{"Mallet","Track 2","Track 3","Track 4"}
        : std::array<std::string,4>{"Bass reed","Inner reed","Middle reed","Upper reed"};
    for(int lane=0;lane<performanceTracks;++lane) {
        auto& track=data->tracks[lane];
        track.name=names[lane];
        for(auto& pattern:track.patterns) {
            pattern.last=63;
            pattern.scale=0;
            for(auto& step:pattern.steps)step.on=false;
        }
    }
    struct NoteSpan { int lane,start,length,pitch; float velocity; };
    auto write=[&](std::initializer_list<NoteSpan> notes) {
        for(const auto& n:notes) {
            auto& steps=data->tracks[n.lane].patterns[0].steps;
            for(int i=0;i<n.length;++i) {
                auto& step=steps[n.start+i];
                step.on=true;
                step.pitch=n.pitch;
                step.velocity=n.velocity;
                step.gate=1;
                step.tie=i+1<n.length;
            }
        }
    };
    if(mallet)write({
        {0,0,2,62,.90f},{0,4,1,69,.56f},{0,6,2,74,.77f},{0,11,1,64,.48f},{0,14,2,69,.66f},
        {0,16,2,62,.78f},{0,20,1,69,.53f},{0,22,3,77,.82f},{0,29,2,72,.60f},
        {0,32,2,65,.89f},{0,36,1,69,.55f},{0,38,2,76,.76f},{0,43,1,67,.49f},{0,46,2,72,.62f},
        {0,48,3,62,.83f},{0,54,2,69,.60f},{0,58,3,74,.74f}});
    else write({
        {0,0,16,50,.74f},{0,16,16,53,.68f},{0,32,14,48,.70f},{0,48,7,50,.68f},
        {1,1,28,57,.62f},{1,33,15,55,.56f},{1,49,7,57,.56f},
        {2,4,11,64,.63f},{2,18,12,65,.59f},{2,36,18,62,.64f},
        {3,8,16,69,.48f},{3,25,6,67,.53f},{3,40,8,64,.50f},{3,51,6,65,.48f}});
    return data;
}
inline RackDocument clayAndWater(float gain) {
    RackDocument d;
    d.gain=gain;
    d.tempo=92;
    auto data=std::make_shared<PerformanceData>();
    const char* names[]={"Palm","Wood rim","Water","Top line"};
    for(int t=0;t<4;++t){
        auto& track=data->tracks[t];
        track.name=names[t];
        for(auto& bank:track.patterns){
            bank.scale=0;
            bank.last=31;
            bank.swing=t==0?0:.065f;
            for(auto& step:bank.steps)step.on=false;
        }
    }
    auto hit=[&](int t,int at,int pitch,float velocity,float chance=1.f){
        auto& step=data->tracks[t].patterns[0].steps[at];
        step.on=true;step.pitch=pitch;step.velocity=velocity;step.chance=chance;
        step.cv=velocity-.5f;
    };
    for(int bar:{0,16}){
        hit(0,bar,45,.92f);hit(0,bar+10,48,.67f);
        hit(1,bar+4,58,.72f);hit(1,bar+12,60,.78f);hit(1,bar+15,62,.29f,.48f);
        hit(2,bar+6,65,.52f);hit(2,bar+13,69,.38f,.6f);
        hit(3,bar+2,58,.52f);hit(3,bar+7,62,.30f,.65f);hit(3,bar+11,60,.42f);
    }
    hit(0,22,50,.38f,.58f);hit(2,31,72,.35f,.42f);hit(3,30,63,.34f,.55f);
    d.graph.nodes={{"sequence","seq.performance",{},data},
        {"palm","drum.analog",{{"transpose",-5},{"attack_fm",.26f},{"self_fm",.12f},{"decay",.24f},{"tone",.30f}}},
        {"rim","modal.voice",{{"structure",.25f},{"brightness",.43f},{"decay",.19f}}},
        {"water","drum.droplet",{{"size",1.15f},{"decay",.21f},{"rise",.48f},{"splash",.23f}}},
        {"contact","sample.player",{{"root_note",60},{"level",.8f}}},
        {"shell","modal.resonator",{{"structure",.36f},{"decay",.24f},{"brightness",.43f},{"input_gain",.9f}}},
        {"fingers","utility.mix",{{"gain_a",.36f},{"gain_b",.8f}}},
        {"hands","utility.mix",{{"gain_a",.73f},{"gain_b",.47f}}},
        {"accents","utility.mix",{{"gain_a",.40f},{"gain_b",.67f}}},
        {"kit","utility.mix",{{"gain_a",.85f},{"gain_b",.8f}}}};
    d.samples["contact"]={"builtin:click","builtin-click-v1",{}};
    d.graph.connections={{{"sequence","t1_notes"},{"palm","notes"}},{{"sequence","t2_notes"},{"rim","notes"}},
        {{"sequence","t3_notes"},{"water","notes"}},{{"sequence","t4_notes"},{"contact","notes"}},
        {{"sequence","t4_notes"},{"shell","notes"}},{{"contact","out"},{"shell","in"}},
        {{"contact","out"},{"fingers","a"}},{{"shell","out"},{"fingers","b"}},
        {{"palm","out"},{"hands","a"}},{{"rim","out"},{"hands","b"}},
        {{"water","out"},{"accents","a"}},{{"fingers","out"},{"accents","b"}},
        {{"hands","out"},{"kit","a"}},{{"accents","out"},{"kit","b"}}};
    d.graph.modulations={{{"sequence","t2_cv"},{"rim","brightness"},.25f}};
    d.graph.outputs={{"kit","out"}};
    d.panel={"walnut",{
        {"PALM",{{"hands","gain_a","Level"},{"palm","attack_fm","Attack FM"},{"palm","decay","Decay"}}},
        {"WOOD RIM",{{"hands","gain_b","Level"},{"rim","structure","Material"},{"rim","brightness","Brightness"}}},
        {"WATER",{{"accents","gain_a","Level"},{"water","size","Size"},{"water","rise","Pitch rise"},{"water","decay","Ring time"},{"water","splash","Surface"}}},
        {"TOP LINE",{{"accents","gain_b","Level"},{"fingers","gain_a","Direct"},{"fingers","gain_b","Shell"},{"shell","decay","Decay"}}}}};
    return d;
}
// Requests 145, 147 and 149: Mala in its sweet spot. Long, smooth grains on tonal, ringing
// material. A steel tuned-percussion voice improvises in D minor (a handpan's Kurd layout):
// track 1 random-walks the scale in eighths with rests by chance, track 2 places the low ding,
// track 4 holds Freeze and sets the grains' pitch to exact notches. Nothing is randomised in
// Mala except a slow drift of Time; Shape 0.66 gives symmetric grains with no clicks.
inline RackDocument handpanDrift(float gain) {
    RackDocument d;d.gain=gain*1.5f;d.tempo=76;   // the voice enters Mala with headroom; the patch gain restores the level
    auto data=std::make_shared<PerformanceData>();
    const char* names[]={"Right hand","Ding","Track 3","Freeze / pitch"};
    for(int t=0;t<4;++t){
        auto& track=data->tracks[size_t(t)];track.name=names[t];
        for(auto& bank:track.patterns){bank.scale=0;for(auto& step:bank.steps)step.on=false;}
    }
    // Right hand: the scale above the ding, walked one step at a time (traversal 5).
    auto& hand=data->tracks[0].patterns[0];hand.first=0;hand.last=9;hand.division=2;hand.traversal=5;
    const int scale[]={57,58,60,62,64,65,67,69,72,74};
    const float velocity[]={.62f,.5f,.66f,.78f,.58f,.7f,.55f,.74f,.6f,.52f};
    for(int i=0;i<10;++i){
        auto& s=hand.steps[size_t(i)];s.on=true;s.pitch=scale[i];s.velocity=velocity[i];s.gate=.5f;
        s.chance=i==3||i==7?.75f:.55f;s.ratchets=i==4||i==8?2:1;   // D and A ring most; flams on E and C
    }
    // Ding: low D on the first beat of most bars, an answering A now and then.
    auto& ding=data->tracks[1].patterns[0];ding.last=31;ding.division=2;
    for(auto [at,pitch,v,chance]:std::initializer_list<std::tuple<int,int,float,float>>{
            {0,50,.85f,1.f},{6,50,.5f,.35f},{8,50,.7f,.8f},{12,57,.45f,.4f},{16,50,.8f,.9f},{22,50,.45f,.35f},{24,50,.65f,.7f},{28,57,.5f,.45f}}){
        auto& s=ding.steps[size_t(at)];s.on=true;s.pitch=pitch;s.velocity=v;s.gate=.5f;s.chance=chance;
    }
    // Track 4, one step per beat for 16 bars: cloud, octave shimmer, freeze, a fifth over the frozen cloud.
    auto& space=data->tracks[3].patterns[0];space.last=63;space.division=3;
    for(int i=0;i<64;++i){
        auto& s=space.steps[size_t(i)];const int bar=i/4;
        s.cv=bar>=4&&bar<8?.858f:bar>=12&&bar<14?.692f:0;          // +12 and +7 semitone notches
        s.on=bar>=8&&bar<14;s.tie=true;s.gate=1;                       // Freeze held for bars 9-14
    }
    d.graph.nodes={{"sequence","seq.performance",{},data},
        {"pan","modal.voice",{{"structure",.5f},{"brightness",.3f},{"decay",.62f}}},
        {"voices","voice.mix",{{"voices",8},{"spread",.35f},{"level",.36f}}},
        {"ding","modal.voice",{{"transpose",0},{"structure",.5f},{"brightness",.26f},{"decay",.72f}}},
        {"ding_pair","utility.stereo",{}},
        {"hands","utility.stereo_mix",{{"gain_a",1},{"gain_b",.45f}}},
        {"granular","fx.granular_tape",{{"density",.74f},{"time",.22f},{"time_amt",.12f},{"size",.84f},{"size_amt",0},
            {"shape",.66f},{"shape_amt",0},{"pitch",0},{"pitch_amt",0},{"feedback",.35f},{"dry_wet",.45f},
            {"reverb",.5f},{"quality",2},{"input_gain",.02f}}},
        // Slow movement at modest depths: the cloud breathes, nothing jumps.
        {"move_pan_brightness","mod.lfo",{{"rate",.07f},{"depth",1},{"wave",0},{"retrigger",0}}},
        {"move_mala_size","mod.lfo",{{"rate",.045f},{"depth",1},{"wave",0},{"retrigger",0}}},
        {"move_mala_dry_wet","mod.lfo",{{"rate",.03f},{"depth",1},{"wave",0},{"retrigger",0}}}};
    d.graph.connections={{{"sequence","t1_notes"},{"voices","notes"}},{{"pan","out"},{"voices","in"}},
        {{"sequence","t2_notes"},{"ding","notes"}},{{"ding","out"},{"ding_pair","left"}},{{"ding","out"},{"ding_pair","right"}},
        {{"voices","out"},{"hands","a"}},{{"ding_pair","out"},{"hands","b"}},{{"hands","out"},{"granular","in"}},
        {{"sequence","t4_gate"},{"granular","freeze"}}};
    d.graph.modulations={{{"sequence","t4_cv"},{"granular","pitch"},.5f},
        {{"move_pan_brightness","out"},{"pan","brightness"},.05f},{{"move_mala_size","out"},{"granular","size"},.06f},
        {{"move_mala_dry_wet","out"},{"granular","dry_wet"},.1f}};
    d.graph.outputs={{"granular","out"}};
    d.panel={"slate",{{"HANDPAN",{{"pan","structure","Material"},{"pan","brightness","Brightness"},{"pan","decay","Ring"},{"hands","gain_b","Ding"}}},
        {"GRANULAR / GRAINS",{{"granular","density","Density"},{"granular","time","Time"},{"granular","size","Size"},{"granular","shape","Shape"},{"granular","pitch","Pitch"}}},
        {"GRANULAR / SPACE",{{"granular","feedback","Feedback"},{"granular","dry_wet","Dry/wet"},{"granular","reverb","Reverb"},{"granular","freeze","Freeze"}}}}};
    return d;
}
// Request 156: the classic pairing. One sequence strums Halo's sympathetic strings with its internal
// exciter (the Rings manual: one CV line from a sequencer is enough), and Cumulus turns the strings into
// a granular cloud with reverb. Both stay close to their own defaults.
inline RackDocument haloIntoCumulus(float gain) {
    RackDocument d;d.gain=gain*1.3f;d.tempo=72;
    auto data=std::make_shared<PerformanceData>();
    const char* names[]={"Strings","Track 2","Track 3","Track 4"};
    for(int t=0;t<4;++t){auto& track=data->tracks[size_t(t)];track.name=names[t];
        for(auto& bank:track.patterns){bank.scale=0;for(auto& step:bank.steps)step.on=false;}}
    auto& line=data->tracks[0].patterns[0];line.last=15;line.division=2;
    for(auto [at,pitch,chance]:std::initializer_list<std::tuple<int,int,float>>{
            {0,50,1.f},{2,57,.8f},{3,62,.5f},{4,65,.9f},{6,67,.6f},{8,62,1.f},{10,57,.7f},{11,60,.5f},{12,53,.9f},{14,57,.6f}}){
        auto& s=line.steps[size_t(at)];s.on=true;s.pitch=pitch;s.velocity=.8f;s.gate=.5f;s.chance=chance;
    }
    d.graph.nodes={{"sequence","seq.performance",{},data},
        {"physical","resonator.physical",{{"model",1},{"polyphony",3},{"structure",.3f},{"brightness",.5f},{"damping",.7f},{"position",.3f}}},
        {"texture","fx.granular_texture",{{"position",.35f},{"size",.6f},{"density",.65f},{"texture",.62f},
            {"dry_wet",.45f},{"spread",.7f},{"feedback",.2f},{"reverb",.5f}}}};
    d.graph.connections={{{"sequence","t1_notes"},{"physical","notes"}},{{"physical","out"},{"texture","in"}}};
    d.graph.outputs={{"texture","out"}};
    d.panel={"slate",{{"PHYSICAL RESONATOR",{{"physical","frequency","Frequency"},{"physical","structure","Structure"},{"physical","brightness","Brightness"},
                                 {"physical","damping","Damping"},{"physical","position","Position"}}},
        {"TEXTURE SYNTHESIZER",{{"texture","position","Position"},{"texture","size","Size"},{"texture","density","Density"},{"texture","texture","Texture"},
                    {"texture","dry_wet","Dry/wet"},{"texture","feedback","Feedback"},{"texture","gentle_feedback","Gentler feedback"},
                     {"texture","reverb","Reverb"},{"texture","freeze","Freeze"}}}}};
    return d;
}
// Request 167: Weft, the open Plaits design. Both patches strike the internal low-pass gate from
// the sequencer's notes, as a MIDI interface's gate into TRIG would, and use the internal decay
// envelope through the TIMBRE attenuverter (the manual's normalled envelope). Cumulus adds space;
// its right input is normalled to the left, as on Clouds, so one mono cable feeds both.
inline PerformancePtr weftSequence(bool walk) {
    auto data=std::make_shared<PerformanceData>();
    const char* names[]={"Melody",walk?"Model":"Bass","Track 3","Track 4"};
    for(int t=0;t<4;++t){auto& track=data->tracks[size_t(t)];track.name=names[t];
        for(auto& bank:track.patterns){bank.scale=0;for(auto& step:bank.steps)step.on=false;}}
    auto& line=data->tracks[0].patterns[0];line.division=2;
    if(!walk){
        // D minor pentatonic, walked one step at a time (traversal 5): an improvised line.
        const int scale[]={50,53,55,57,60,62,65,67,69,72,74,77};
        const float chance[]={.9f,.55f,.7f,.85f,.6f,.9f,.55f,.75f,.65f,.6f,.5f,.45f};
        line.last=11;line.traversal=5;
        for(int i=0;i<12;++i){auto& s=line.steps[size_t(i)];s.on=true;s.pitch=scale[i];s.velocity=.8f;s.gate=.35f;s.chance=chance[i];s.ratchets=i==5||i==9?2:1;}
        // Bass: D and A on the bar, now and then a low F or C.
        auto& bass=data->tracks[1].patterns[0];bass.last=15;bass.division=3;
        for(auto [at,pitch,chance]:std::initializer_list<std::tuple<int,int,float>>{
                {0,38,1.f},{4,33,.85f},{6,41,.35f},{8,38,.9f},{12,36,.6f},{14,33,.4f}}){
            auto& s=bass.steps[size_t(at)];s.on=true;s.pitch=pitch;s.velocity=.8f;s.gate=.8f;s.chance=chance;
        }
    }else{
        // A D minor ninth arpeggio, up and down (traversal 3), with gaps.
        const int notes[]={50,57,60,62,65,69,72,74};
        const float chance[]={1.f,.8f,.7f,.9f,.75f,.85f,.6f,.7f};
        line.last=7;line.traversal=3;
        for(int i=0;i<8;++i){auto& s=line.steps[size_t(i)];s.on=true;s.pitch=notes[i];s.velocity=.8f;s.gate=.4f;s.chance=chance[i];}
        // One step per bar: the MODEL CV offset from the first green model. 1 V moves 1.03 x 23 / 5
        // models (settings.cc, ui.cc), so offset k is k / 23.69 of the rack's 5 V unit.
        auto& tour=data->tracks[1].patterns[0];tour.last=7;tour.division=5;
        // FM, waveshaping, harmonic, formants, chords, modal resonator, wave terrain (a 1.2 model,
        // below the green bank), pair of classic waveforms. The quietest models with these settings,
        // wavetable and inharmonic string, sit 9 dB under the rest and are left out
        // (build/studies/plaits/model-walk-levels.txt).
        const int offsets[]={2,1,4,3,6,12,-3,0};
        for(int i=0;i<8;++i){auto& s=tour.steps[size_t(i)];s.cv=float(offsets[i])/23.69f;}
    }
    return data;
}
inline RackDocument weftStruckFm(float gain) {
    RackDocument d;d.gain=gain*1.4f;d.tempo=80;
    d.graph.nodes={{"sequence","seq.performance",{},weftSequence(false)},
        {"macro","osc.macro",{{"model",10},{"harmonics",.5f},{"timbre",.22f},{"morph",.56f},{"timbre_amt",.55f},
            {"decay",.5f},{"lpg_colour",.5f}}},
        {"bass","osc.macro",{{"model",12},{"harmonics",.3f},{"timbre",.12f},{"morph",.35f},{"timbre_amt",.25f},
            {"decay",.74f},{"lpg_colour",.7f}}},
        {"blend","utility.mix",{{"gain_a",.8f},{"gain_b",.55f}}},
        {"texture","fx.granular_texture",{{"position",.4f},{"size",.55f},{"density",.6f},{"texture",.7f},
            {"dry_wet",.3f},{"spread",.7f},{"feedback",.15f},{"reverb",.55f}}},
        // Slow drift in the modulation index and feedback: every pass of the line sounds a little different.
        {"move_weft_timbre","mod.lfo",{{"rate",.06f},{"depth",1},{"wave",0},{"retrigger",0}}},
        {"move_weft_morph","mod.lfo",{{"rate",.035f},{"depth",1},{"wave",0},{"retrigger",0}}}};
    d.graph.connections={{{"sequence","t1_notes"},{"macro","notes"}},{{"sequence","t2_notes"},{"bass","notes"}},
        {{"macro","out"},{"blend","a"}},{{"bass","out"},{"blend","b"}},{{"blend","out"},{"texture","in_l"}}};
    d.graph.modulations={{{"move_weft_timbre","out"},{"macro","timbre"},.08f},{{"move_weft_morph","out"},{"macro","morph"},.1f}};
    d.graph.outputs={{"texture","out"}};
    d.panel={"ivory",{{"MACRO OSC 2 / LINE",{{"macro","harmonics","Harmonics"},{"macro","timbre","Timbre"},{"macro","morph","Morph"},
                                       {"macro","timbre_amt","Envelope"},{"macro","decay","Decay"},{"macro","lpg_colour","LPG response"}}},
        {"MACRO OSC 2 / BASS",{{"bass","timbre","Timbre"},{"bass","decay","Decay"},{"blend","gain_b","Level"}}},
        {"SPACE",{{"texture","dry_wet","Grains"},{"texture","reverb","Reverb"},{"texture","freeze","Freeze"}}}}};
    return d;
}
inline RackDocument weftModelWalk(float gain) {
    RackDocument d;d.gain=gain*1.5f;d.tempo=92;
    d.graph.nodes={{"sequence","seq.performance",{},weftSequence(true)},
        {"macro","osc.macro",{{"model",8},{"harmonics",.45f},{"timbre",.35f},{"morph",.45f},{"timbre_amt",.4f},{"morph_amt",.2f},
            {"decay",.55f},{"lpg_colour",.4f}}},
        {"texture","fx.granular_texture",{{"position",.3f},{"size",.5f},{"density",.55f},{"texture",.7f},
            {"dry_wet",.25f},{"spread",.65f},{"feedback",.1f},{"reverb",.5f}}}};
    d.graph.connections={{{"sequence","t1_notes"},{"macro","notes"}},{{"sequence","t2_cv"},{"macro","model"}},{{"macro","out"},{"texture","in_l"}}};
    d.graph.outputs={{"texture","out"}};
    d.panel={"ivory",{{"MACRO OSCILLATOR 2",{{"macro","frequency","Frequency"},{"macro","harmonics","Harmonics"},{"macro","timbre","Timbre"},{"macro","morph","Morph"}}},
        {"STRIKE",{{"macro","timbre_amt","Timbre env"},{"macro","morph_amt","Morph env"},{"macro","decay","Decay"},{"macro","lpg_colour","LPG response"}}},
        {"SPACE",{{"texture","dry_wet","Grains"},{"texture","reverb","Reverb"},{"texture","freeze","Freeze"}}}}};
    return d;
}
// Request 165: Aether, the open Elements design. Both examples stay on the harmonic GEOMETRY notch so
// notes read as pitched, blend a held bow with a soft strike, and use the module's own SPACE reverb.
inline NodeSpec aetherVoice(std::vector<std::pair<std::string,float>> changes={}) {
    NodeSpec n{"modal_synth","resonator.modal_synth",{{"contour",.72f},{"bow",.5f},{"bow_timbre",.55f},{"blow",.1f},{"flow",.5f},
        {"blow_timbre",.35f},{"strike",.45f},{"mallet",.3f},{"strike_timbre",.45f},{"geometry",.275f},{"brightness",.5f},
        {"damping",.62f},{"position",.22f},{"space",.75f}}};
    for(const auto& [id,v]:changes){bool found=false;for(auto& p:n.parameters)if(p.first==id){p.second=v;found=true;}if(!found)n.parameters.push_back({id,v});}
    return n;
}
inline PanelLayout aetherPanel() {
    return {"slate",{{"EXCITER",{{"modal_synth","contour","Contour"},{"modal_synth","bow","Bow"},{"modal_synth","blow","Blow"},{"modal_synth","strike","Strike"},
                                 {"modal_synth","bow_timbre","Bow timbre"},{"modal_synth","mallet","Mallet"}}},
        {"RESONATOR",{{"modal_synth","geometry","Geometry"},{"modal_synth","brightness","Brightness"},{"modal_synth","damping","Damping"},
                      {"modal_synth","position","Position"},{"modal_synth","space","Space"},{"modal_synth","model","Resonator"}}}}};
}
inline RackDocument aetherBowAndMallet(float gain) {
    RackDocument d;d.gain=gain;
    d.graph.nodes={aetherVoice()};
    d.graph.outputs={{"modal_synth","out"}};
    d.panel=aetherPanel();
    return d;
}
// A slow quarter-note line in D dorian with chances, long gates for the bow, and three slow
// drifts: bow grain, the exact point on the GEOMETRY notch, and the pickup position.
inline RackDocument aetherBowedResonance(float gain) {
    RackDocument d;d.gain=gain*3.f;d.tempo=66;   // the voice alone peaks near -20 dBFS; bring it to the factory loudness
    auto data=std::make_shared<PerformanceData>();
    const char* names[]={"Bow","Track 2","Track 3","Track 4"};
    for(int t=0;t<4;++t){auto& track=data->tracks[size_t(t)];track.name=names[t];
        for(auto& bank:track.patterns){bank.scale=0;for(auto& step:bank.steps)step.on=false;}}
    auto& line=data->tracks[0].patterns[0];line.last=15;line.division=3;
    for(auto [at,pitch,chance]:std::initializer_list<std::tuple<int,int,float>>{
            {0,50,1.f},{2,57,.8f},{4,53,.7f},{5,55,.4f},{6,60,.6f},{8,50,1.f},{10,62,.6f},{11,60,.4f},{12,57,.8f},{14,52,.5f},{15,55,.3f}}){
        auto& s=line.steps[size_t(at)];s.on=true;s.pitch=pitch;s.velocity=.8f;s.gate=.9f;s.chance=chance;
    }
    d.graph.nodes={{"sequence","seq.performance",{},data},aetherVoice({{"contour",.7f},{"bow",.55f},{"bow_timbre",.5f},{"blow",.12f},
            {"blow_timbre",.3f},{"strike",.3f},{"strike_timbre",.35f},{"geometry",.29f},{"brightness",.45f},{"damping",.7f},{"position",.2f},{"space",.82f}}),
        {"move_aether_bow_timbre","mod.lfo",{{"rate",.07f},{"wave",0},{"depth",1},{"retrigger",0}}},
        {"move_aether_geometry","mod.lfo",{{"rate",.031f},{"wave",0},{"depth",1},{"retrigger",0}}},
        {"move_aether_position","mod.lfo",{{"rate",.05f},{"wave",0},{"depth",1},{"retrigger",0}}}};
    d.graph.connections={{{"sequence","t1_notes"},{"modal_synth","notes"}}};
    d.graph.modulations={{{"move_aether_bow_timbre","out"},{"modal_synth","bow_timbre"},.1f},
        {{"move_aether_geometry","out"},{"modal_synth","geometry"},.02f},{{"move_aether_position","out"},{"modal_synth","position"},.08f}};
    d.graph.outputs={{"modal_synth","out"}};
    d.panel=aetherPanel();
    return d;
}
inline RackDocument shuttleGlass(float gain){
    RackDocument d;d.gain=gain*1.65f;d.tempo=104;
    auto score=std::make_shared<PerformanceData>();
    for(auto& t:score->tracks)for(auto& p:t.patterns)for(auto& s:p.steps)s.on=false;
    auto& t=score->tracks[0];t.name="Pluck";auto& phrase=t.patterns[0];
    phrase.last=31;phrase.division=2;phrase.scale=0;
    for(auto [at,pitch,vel]:std::initializer_list<std::tuple<int,int,float>>{
            {0,57,.9f},{3,64,.51f},{5,69,.68f},{8,60,.72f},{10,67,.45f},{13,71,.73f},
            {16,53,.86f},{19,60,.58f},{21,67,.75f},{24,55,.8f},{27,62,.55f},{29,69,.64f}}){
        auto& step=phrase.steps[size_t(at)];step.on=true;step.pitch=pitch;step.velocity=vel;step.gate=.35f;
    }
    d.graph.nodes={{"sequence","seq.performance",{{"chain",0}},score},
        {"glass","osc.macro",{{"model",10},{"harmonics",.42f},{"timbre",.24f},{"morph",.57f},
            {"timbre_amt",.4f},{"decay",.33f},{"lpg_colour",.58f}}},
        {"memory","fx.twin_loops",{{"a_time",3},{"a_range",0},{"a_feedback",.43f},{"a_mix",.39f},
            {"b_time",2},{"b_range",1},{"b_feedback",.42f},{"b_feed",.86f},{"b_mix",.47f}}}};
    d.graph.connections={{{"sequence","t1_notes"},{"glass","notes"}},{{"glass","out"},{"memory","a"}}};
    d.graph.outputs={{"memory","out"}};
    d.panel={"slate",{{"SHORT ECHO / LEFT",{{"memory","a_feed","Feed A"},{"memory","a_feedback","Feedback A"},{"memory","a_mix","Mix A"}}},
        {"PHRASE LOOP / RIGHT",{{"memory","b_hold","Hold B"},{"memory","b_reverse","Reverse B"},{"memory","b_window","Window B"},{"memory","b_mix","Mix B"}}},
        {"PLUCK",{{"glass","timbre","FM colour"},{"glass","decay","Decay"}}}}};
    return d;
}
// Request 216: the grain sampler with the built-in vowel recording.
inline RackDocument grainStarter(int which,float) {
    // Trims measured with each patch's own sequence (request 219) so it sits near the other factory sounds (rms ~0.03).
    RackDocument d;d.gain=which==52?.35f:which==53?.52f:.6f;d.tempo=90;
    if(which==52){
        d.tempo=72;
        d.graph.nodes={{"sequence","seq.memory",{{"length",8},{"division",4},{"seed",2203},{"density",.85f},{"gate",.9f},{"root",57},{"scale",5},{"spread",12},{"pitch_drift",2}}},
            {"grains","sample.grain",{{"mode",1},{"position",.2f},{"scan",.08f},{"size",.18f},{"density",6},{"shape",.5f},{"spray",.35f},{"spread",.75f},{"attack",.4f},{"release",2.5f},{"level",.8f}}},
            {"space","fx.reverb",{{"mix",.35f},{"time_s",9},{"damping",.4f},{"mod_depth",12},{"predelay_ms",30}}}};
        d.graph.connections={{{"sequence","notes"},{"grains","notes"}},{{"grains","out"},{"space","in"}}};d.graph.outputs={{"space","out"}};
        d.panel={"graphite",{{"CLOUD",{{"grains","","Recording"},{"grains","position","Position"},{"grains","scan","Scan"},{"grains","size","Size"},{"grains","density","Density"},
            {"grains","spray","Spray"},{"grains","pitch_spray","Pitch spray"},{"grains","shape","Shape"}}},
            {"VOICE",{{"grains","attack","Attack"},{"grains","release","Release"},{"grains","spread","Spread"},{"space","mix","Reverb"}}}}};
    }else if(which==53){
        d.tempo=64;
        d.graph.nodes={{"sequence","seq.memory",{{"length",6},{"division",4},{"seed",4127},{"density",1},{"gate",.95f},{"root",48},{"scale",2},{"spread",12},{"pitch_drift",1}}},
            {"drift","mod.lfo",{{"rate",.05f},{"wave",0},{"depth",1}}},
            {"grains","sample.grain",{{"mode",0},{"position",.45f},{"scan",0},{"size",.32f},{"density",5},{"shape",.5f},{"spray",.08f},{"spread",.5f},{"attack",.9f},{"release",3},{"level",.8f}}},
            {"voices","voice.mix",{{"voices",8},{"spread",.8f},{"level",2.f}}},
            {"chorus","fx.chorus",{{"mix",.3f},{"rate_hz",.2f}}},
            {"space","fx.reverb",{{"mix",.32f},{"time_s",10},{"damping",.35f},{"mod_depth",14},{"predelay_ms",40}}}};
        d.graph.connections={{{"sequence","notes"},{"voices","notes"}},{{"grains","mono"},{"voices","in"}},{{"voices","out"},{"chorus","in"}},{{"chorus","out"},{"space","in"}}};
        d.graph.modulations={{{"drift","out"},{"grains","position"},.12f}};
        d.graph.outputs={{"space","out"}};
        d.panel={"graphite",{{"GRAINS",{{"grains","","Recording"},{"grains","position","Position"},{"grains","size","Size"},{"grains","density","Density"},{"grains","spray","Spray"},{"grains","shape","Shape"}}},
            {"MOVEMENT",{{"drift","rate","Drift rate"}}},
            {"VOICE",{{"grains","attack","Attack"},{"grains","release","Release"},{"chorus","mix","Chorus"},{"space","mix","Reverb"}}}}};
    }else{
        d.tempo=84;
        d.graph.nodes={{"sequence","seq.memory",{{"length",8},{"division",4},{"seed",913},{"density",.85f},{"gate",.9f},{"root",60},{"scale",1},{"spread",12},{"pitch_drift",2}}},
            {"grains","sample.grain",{{"mode",0},{"position",0},{"scan",1},{"size",.07f},{"density",4},{"shape",.5f},{"spray",.01f},{"spread",.2f},{"attack",.005f},{"release",.4f},{"level",.8f}}},
            {"echo","fx.delay",{{"mix",.18f},{"time_l_ms",380},{"time_r_ms",570},{"feedback",.3f},{"lowpass_hz",4200}}}};
        d.graph.connections={{{"sequence","notes"},{"grains","notes"}},{{"grains","out"},{"echo","in"}}};d.graph.outputs={{"echo","out"}};
        d.panel={"graphite",{{"STRETCH",{{"grains","","Recording"},{"grains","scan","Speed"},{"grains","size","Size"},{"grains","density","Density"},{"grains","shape","Shape"},{"grains","pitch","Pitch"}}},
            {"VOICE",{{"grains","attack","Attack"},{"grains","release","Release"},{"grains","level","Level"},{"echo","mix","Echo"}}}}};
    }
    d.samples["grains"]={"builtin:vowels","builtin-vowels-v1",{}};
    return d;
}
// Request 231: Optidrummer, one starter per factory kit (55 Organic drift … 60 Teentaal).
// Request 268: Agate, the open Marbles random sampler.
inline RackDocument spansStarter(int which) {
    RackDocument d;
    auto score=std::make_shared<PerformanceData>();
    for(auto& track:score->tracks)for(auto& bank:track.patterns)for(auto& s:bank.steps)s.on=false;
    auto& phrase=score->tracks[0].patterns[0];
    phrase.scale=0;
    if(which==74){
        d.tempo=69;d.gain=.33f;
        phrase.last=7;phrase.division=4;
        for(auto [at,pitch,gate]:std::initializer_list<std::tuple<int,int,float>>{
            {0,50,.94f},{1,57,.28f},{2,60,.83f},{4,55,.85f},{5,58,.36f},{6,53,.68f},{7,52,.26f}}){
            auto& s=phrase.steps[at];s.on=true;s.pitch=pitch;s.gate=gate;
        }
        d.graph.nodes={{"phrase","seq.performance",{},score},
            {"bow","mod.segments",{{"loop1",1},{"slider1",.05f},{"pot1",.47f},{"slider3",.49f},{"pot3",.34f},
                {"slider4",.4f},{"pot4",.53f},{"type5",2},{"loop5",1},{"slider5",.61f},{"slider6",.50f},{"pot6",.53f}}},
            {"strings","osc.macro",{{"model",6},{"keys",1},{"timbre",.38f},{"timbre_amt",.68f},{"harmonics",.34f},{"morph",.35f}}},
            {"amp","utility.vca",{}},{"pair","utility.stereo",{}},{"room","fx.reverb",{{"mix",.18f},{"time_s",3},{"damping",.62f}}}};
        d.graph.connections={{{"phrase","t1_notes"},{"strings","notes"}},{{"phrase","t1_gate"},{"bow","gate3"}},
            {{"bow","out1"},{"strings","timbre"}},{{"bow","out3"},{"amp","gain"}},{{"strings","out"},{"amp","in"}},
            {{"amp","out"},{"pair","left"}},{{"amp","out"},{"pair","right"}},{{"pair","out"},{"room","in"}}};
        d.graph.outputs={{"room","out"}};
        d.panel={"ivory",{{"BOW ENVELOPE",{{"bow","slider3","Attack"},{"bow","slider4","Decay"},{"bow","slider5","Sustain"},{"bow","slider6","Release"}}},
                          {"STRINGS",{{"bow","slider1","Colour rate"},{"strings","timbre","Timbre"},{"room","mix","Room"}}}}};
    }else{
        d.tempo=79;d.gain=.48f;
        phrase.last=15;phrase.division=2;
        for(int at:{0,1,3,4,6,8,9,12,14}){
            auto& s=phrase.steps[at];s.on=true;s.gate=.2f;
        }
        d.graph.nodes={{"clock","seq.performance",{},score},
            {"steps","mod.segments",{{"type1",2},{"slider1",0},{"pot1",0},{"type2",1},{"type3",1},{"type4",1},
                {"slider2",0},{"slider3",7.f/96},{"slider4",10.f/96},{"pot2",0},{"pot3",0},{"pot4",.08f},
                {"slider5",.15f},{"pot5",.42f},{"slider6",.40f},{"pot6",.45f}}},
            {"reed","osc.macro",{{"model",12},{"frequency",.417f},{"harmonics",.26f},{"timbre",.29f},{"morph",.27f}}},
            {"pluck","utility.vca",{}},{"pair","utility.stereo",{}},
            {"echo","fx.delay",{{"time_l_ms",379.75f},{"time_r_ms",569.62f},{"mix",.25f},{"feedback",.29f},{"highpass_hz",275},{"lowpass_hz",3200}}}};
        d.graph.connections={{{"clock","t1_gate"},{"steps","gate1"}},{{"clock","t1_gate"},{"steps","gate5"}},
            {{"steps","out1"},{"reed","v_oct"}},{{"steps","out5"},{"pluck","gain"}},{{"reed","out"},{"pluck","in"}},
            {{"pluck","out"},{"pair","left"}},{{"pluck","out"},{"pair","right"}},{{"pair","out"},{"echo","in"}}};
        d.graph.outputs={{"echo","out"}};
        d.panel={"slate",{{"PITCH LOOP",{{"steps","slider2","First pitch"},{"steps","slider3","Second pitch"},{"steps","slider4","Third pitch"}}},
                          {"ARTICULATION",{{"steps","slider5","Attack"},{"steps","slider6","Decay"},{"reed","timbre","Reed colour"},{"echo","mix","Echo"}}}}};
    }
    return d;
}

inline RackDocument estuaryStarter(int which){
    RackDocument d;
    d.tempo=79;
    NodeSpec movement{"movement","mod.poly_slope",{{"range",0},{"output",2},{"shift",.88f},{"frequency",-5},{"shape",.42f},{"smoothness",.34f}}};
    if(which==72){
        d.gain=.14f;
        d.graph.nodes={movement,{"chord","mod.poly_slope",{{"range",2},{"output",3},{"frequency",2},{"shift",.69f},{"shape",.46f},{"smoothness",.36f},{"shape_amt",.65f},{"slope_amt",.68f}}},
                       {"left","utility.mix",{{"gain_a",.55f},{"gain_b",.36f}}},{"right","utility.mix",{{"gain_a",.46f},{"gain_b",.42f}}},
                       {"stereo","utility.stereo",{}},{"space","fx.reverb",{{"time_s",4.2f},{"mix",.16f},{"damping",.55f}}}};
        d.graph.connections={{{"chord","out1"},{"left","a"}},{{"chord","out3"},{"left","b"}},{{"chord","out2"},{"right","a"}},{{"chord","out4"},{"right","b"}},
                             {{"left","out"},{"stereo","left"}},{{"right","out"},{"stereo","right"}},{{"stereo","out"},{"space","in"}},
                             {{"movement","cv1"},{"chord","shape"}},{{"movement","cv3"},{"chord","slope"}}};
        d.graph.outputs={{"space","out"}};
        d.panel={"ivory",{{"CHORD",{{"chord","shift","Intervals"},{"chord","frequency","Pitch"},{"chord","smoothness","Smoothness"},{"chord","shape","Shape"}}},
                          {"MOVEMENT",{{"movement","frequency","Rate"},{"movement","shift","Phase spread"},{"chord","shape_amt","Shape depth"},{"space","mix","Space"}}}}};
    }else{
        d.gain=.55f;
        auto score=std::make_shared<PerformanceData>();
        for(auto& track:score->tracks)for(auto& bank:track.patterns)for(auto& step:bank.steps)step.on=false;
        auto& line=score->tracks[0].patterns[0];line.last=15;line.division=2;line.scale=0;
        for(auto [at,pitch,velocity]:std::initializer_list<std::tuple<int,int,float>>{
            {0,50,.93f},{3,62,.57f},{6,57,.8f},{8,53,.72f},{11,65,.46f},{14,60,.63f}}){
            auto& s=line.steps[at];s.on=true;s.pitch=pitch;s.velocity=velocity;s.gate=.30f;
        }
        d.graph.nodes={movement,{"sequence","seq.performance",{},score},
            {"mallet","osc.macro",{{"model",20},{"timbre",.36f},{"morph",.4f},{"harmonics",.34f},{"decay",.42f},{"lpg_colour",.52f}}},
            {"pair","utility.stereo",{}},{"echo","fx.delay",{{"time_l_ms",379.75f},{"time_r_ms",569.62f},{"mix",.22f},{"feedback",.25f},{"highpass_hz",260},{"lowpass_hz",3700}}}};
        d.graph.connections={{{"sequence","t1_notes"},{"mallet","notes"}},{{"mallet","out"},{"pair","left"}},{{"mallet","out"},{"pair","right"}},{{"pair","out"},{"echo","in"}}};
        d.graph.modulations={{{"movement","cv1"},{"mallet","timbre"},.12f},{{"movement","cv2"},{"mallet","decay"},.08f},
                             {{"movement","cv3"},{"echo","feedback"},.05f},{{"movement","cv4"},{"echo","mix"},.05f}};
        d.graph.outputs={{"echo","out"}};
        d.panel={"slate",{{"TIDAL MODULATOR",{{"movement","frequency","Rate"},{"movement","shift","Phase spread"},{"movement","slope","Slope"}}},
                          {"MALLET AND ECHO",{{"mallet","timbre","Timbre"},{"mallet","decay","Decay"},{"echo","mix","Echo"}}}}};
    }
    return d;
}

inline RackDocument marblesStarter(int which){
    RackDocument d;
    if(which==70){
        d.gain=.8f;d.tempo=120;
        d.graph.nodes={{"sampler","mod.random_sampler",{{"rate",.5f},{"jitter",.08f},{"t_deja_vu",1},{"x_deja_vu",1},{"deja_vu",.3f},
                {"length",.7f},{"spread",.45f},{"steps",.8f},{"scale",2},{"x_range",0}}},
            {"bell","osc.macro",{{"model",20},{"harmonics",.4f},{"timbre",.45f},{"morph",.6f},{"decay",.6f},{"lpg_colour",.5f}}},
            {"string","osc.macro",{{"model",19},{"frequency",.375f},{"harmonics",.3f},{"timbre",.4f},{"morph",.5f},{"decay",.7f},{"lpg_colour",.6f}}},
            {"blend","utility.mix",{{"gain_a",.8f},{"gain_b",.6f}}},{"pair","utility.stereo",{}},
            {"space","fx.reverb",{{"mix",.3f},{"time_s",5},{"damping",.4f}}}};
        d.graph.connections={{{"sampler","x1"},{"bell","v_oct"}},{{"sampler","t1"},{"bell","trig"}},
            {{"sampler","x3"},{"string","v_oct"}},{{"sampler","t3"},{"string","trig"}},
            {{"bell","out"},{"blend","a"}},{{"string","out"},{"blend","b"}},
            {{"blend","out"},{"pair","left"}},{{"blend","out"},{"pair","right"}},{{"pair","out"},{"space","in"}}};
        d.graph.outputs={{"space","out"}};
        d.panel={"ivory",{{"RANDOM SAMPLER",{{"sampler","rate","Rate"},{"sampler","deja_vu","Deja vu"},{"sampler","spread","Spread"},{"sampler","steps","Steps"}}},
            {"VOICES",{{"bell","timbre","Bell timbre"},{"string","decay","String decay"}}},{"SPACE",{{"space","mix","Reverb"}}}}};
        return d;
    }
    // The Noise chord (factory 63) with Agate's smooth random voltages in place of its two LFOs.
    d.gain=.42f;d.tempo=80;
    d.graph.nodes={{"bells","resonator.carillon",{{"res",.8f},{"morph",.85f},{"spread",.2f},{"bank",9},{"scale",4},{"position",10},
                {"level1",.7f},{"level2",.65f},{"level3",.75f},{"level4",.6f},{"level5",.6f},{"level6",.5f}}},
        {"sampler","mod.random_sampler",{{"rate",.3f},{"t_range",0},{"spread",.5f},{"steps",.15f},{"x_range",2},{"y_spread",.6f}}}};
    d.graph.modulations={{{"sampler","x1"},{"bells","position"},.3f},{{"sampler","y"},{"bells","spread"},.15f}};
    d.graph.outputs={{"bells","out"}};
    d.panel={"slate",{{"DRONE",{{"bells","res","Res (Q)"},{"bells","morph","Morph"}}},
        {"RANDOM SAMPLER",{{"sampler","rate","Rate"},{"sampler","steps","Steps"},{"sampler","spread","Spread"}}}}};
    return d;
}
// Request 324: playable patches after the Prophet-5's factory programmes. Each voice follows the Prophet-5
// Rev 3: two CEM3340-style VCOs, the 4-pole OTA filter, two ADSRs, poly-mod where the programme uses it,
// five voices. Shaping values come from fitting each patch to an offline render of the matching original
// programme (Arturia Prophet V3, tools/reference_render/fit_patch.py); deliberate departures are noted.
// The mod wheel adds vibrato (an LFO scaled by the wheel); velocity is light, as the original had none.
inline RackDocument prophetPatch(int which){
    RackDocument d;d.gain=.8f;d.tempo=110;
    using Values=std::vector<std::pair<std::string,float>>;
    // B stays at full level when it only drives sync or poly-mod; the mixer leaves it out of the audio (mixB 0).
    struct Voice { Values a,b,filter,filterEnv,ampEnv,voices; bool polymod=false,sync=false; float pmOsc=0,pmEnv=0,mixA=.7f,mixB=.7f; };
    Voice v;
    const Values saws={{"saw",1}};
    switch(which){
    case 97:   // 11-Brass. Release lengthened from the original's instant cut to 0.12 s for playing.
        d.gain=0.261f;   // measured rms 0.0918 at 0.8 from the keyboard in the native suite; trimmed to ~0.03
        v={{{"transpose",-12},{"saw",1},{"drift",.25f},{"level",.55f}},{{"transpose",-12},{"fine",-6},{"saw",1},{"drift",.25f},{"level",.55f}},
           {{"cutoff_hz",150},{"resonance",.5f},{"poles",1},{"env_octaves",.75f},{"key_track",.5f},{"drive",.3f}},
           {{"attack",.007f},{"decay",.1f},{"sustain",.2f},{"release",.1f},{"velocity",.2f}},
           {{"attack",.08f},{"decay",.35f},{"sustain",.68f},{"release",.12f},{"velocity",.15f}},{{"voices",5},{"spread",.5f},{"level",1}}};
        break;
    case 98:   // 12-LowStrings.
        d.gain=0.186f;   // measured rms 0.1288 at 0.8 from the keyboard in the native suite; trimmed to ~0.03
        v={{{"transpose",-12},{"saw",1},{"drift",.3f},{"level",.55f}},{{"transpose",0},{"fine",6},{"saw",1},{"drift",.3f},{"level",.6f}},
           {{"cutoff_hz",800},{"resonance",0},{"poles",1},{"env_octaves",2.4f},{"key_track",.5f},{"drive",.25f}},
           {{"attack",.002f},{"decay",.05f},{"sustain",.3f},{"release",.3f},{"velocity",.1f}},
           {{"attack",.27f},{"decay",.06f},{"sustain",.74f},{"release",.17f},{"velocity",.15f}},{{"voices",5},{"spread",.7f},{"level",1}}};
        break;
    case 99:   // 17-Sync1: A hard-synced to B; the filter envelope sweeps A through poly-mod. Only A is heard.
        d.gain=0.215f;   // measured rms 0.1117 at 0.8 from the keyboard in the native suite; trimmed to ~0.03
        v={{{"transpose",-6},{"saw",1},{"fm_depth",.5f},{"drift",.25f},{"level",.55f}},{{"transpose",-12},{"saw",1},{"drift",.25f},{"level",.55f}},
           {{"cutoff_hz",1600},{"resonance",.2f},{"poles",1},{"env_octaves",2},{"key_track",.5f},{"drive",.3f}},
           {{"attack",.028f},{"decay",2.8f},{"sustain",.3f},{"release",.1f},{"velocity",.2f}},
           {{"attack",.11f},{"decay",6},{"sustain",1},{"release",.035f},{"velocity",.15f}},{{"voices",5},{"spread",.4f},{"level",1}},true,true,0,.75f,.9f,0};
        break;
    case 100:  // 33-ElectricPiano. Amp attack set to a struck note (the fit's 0.23 s attack did not match the reference's 0.02 s).
        d.gain=0.716f;   // measured rms 0.0335 at 0.8 from the keyboard in the native suite; trimmed to ~0.03
        v={{{"pulse",1},{"pulse_width",.5f},{"drift",.2f},{"level",.55f}},{{"fine",4},{"pulse",1},{"pulse_width",.5f},{"drift",.2f},{"level",.4f}},
           {{"cutoff_hz",100},{"resonance",.1f},{"poles",1},{"env_octaves",3.5f},{"key_track",.6f},{"drive",.25f}},
           {{"attack",.001f},{"decay",4},{"sustain",0},{"release",.2f},{"velocity",.4f}},
           {{"attack",.004f},{"decay",2},{"sustain",0},{"release",.3f},{"velocity",.45f}},{{"voices",5},{"spread",.6f},{"level",1}}};
        break;
    case 101:  // 48-ClangerousBells: B (pulse, +11.6 st) frequency-modulates A (triangle) through poly-mod. Fast attack.
        d.gain=0.202f;   // measured rms 0.1188 at 0.8 from the keyboard in the native suite; trimmed to ~0.03
        v={{{"triangle",1},{"saw",0},{"fm_depth",.5f},{"drift",.2f},{"level",.55f}},{{"transpose",11.6f},{"pulse",1},{"saw",0},{"drift",.2f},{"level",.55f}},
           {{"cutoff_hz",800},{"resonance",.2f},{"poles",1},{"env_octaves",2},{"key_track",.6f},{"drive",.2f}},
           {{"attack",.001f},{"decay",.3f},{"sustain",.3f},{"release",.5f},{"velocity",.2f}},
           {{"attack",.002f},{"decay",2},{"sustain",.55f},{"release",1.6f},{"velocity",.3f}},{{"voices",5},{"spread",.7f},{"level",1}},true,false,.5f,0,.9f,0};
        break;
    default:   // 102: 21-UniGlideWithRes. Set by design: the reference's single note mostly measures the glide arriving.
        d.gain=0.138f;   // measured rms 0.1745 at 0.8 from the keyboard in the native suite; trimmed to ~0.03
        v={{{"transpose",-12},{"saw",1},{"drift",.3f},{"level",.55f}},{{"transpose",-12},{"fine",-8},{"saw",1},{"drift",.3f},{"level",.55f}},
           {{"cutoff_hz",420},{"resonance",.6f},{"poles",1},{"env_octaves",3},{"key_track",.5f},{"drive",.35f}},
           {{"attack",.05f},{"decay",.6f},{"sustain",.4f},{"release",.3f},{"velocity",.2f}},
           {{"attack",.01f},{"decay",.5f},{"sustain",.9f},{"release",.2f},{"velocity",.15f}},
           {{"voices",5},{"unison",5},{"detune",9},{"glide",.25f},{"spread",.6f},{"level",1}}};
        break;
    }
    d.graph.nodes={{"vco_a","analog.vco",v.a},{"vco_b","analog.vco",v.b},{"osc_mix","utility.mix",{{"gain_a",v.mixA},{"gain_b",v.mixB}}},
        {"filter","analog.filter",v.filter},{"filter_env","analog.env",v.filterEnv},{"amp_env","analog.env",v.ampEnv},
        {"vca","analog.vca",{}},{"voices","voice.mix",v.voices},
        {"wheel","mod.wheel",{}},{"vibrato_lfo","mod.lfo",{{"rate",5.5f},{"depth",1}}},{"vibrato","mod.polarizer",{{"gain_a",1},{"gain_b",0},{"bias",0},{"depth",1}}}};
    d.graph.connections={{{"vco_a","out"},{"osc_mix","a"}},{{"vco_b","out"},{"osc_mix","b"}},{{"osc_mix","out"},{"filter","in"}},
        {{"filter_env","out"},{"filter","mod"}},{{"filter","out"},{"vca","in"}},{{"amp_env","out"},{"vca","cv"}},{{"vca","out"},{"voices","in"}},
        {{"vibrato_lfo","out"},{"vibrato","a"}},{{"wheel","out"},{"vibrato","gain"}}};
    if(v.polymod){
        d.graph.nodes.push_back({"polymod","analog.polymod",{{"osc_amount",v.pmOsc},{"env_amount",v.pmEnv}}});
        for(Connection c:std::vector<Connection>{{{"vco_b","out"},{"polymod","osc"}},{{"filter_env","out"},{"polymod","env"}},{{"polymod","fm"},{"vco_a","fm"}}})
            d.graph.connections.push_back(c);
    }
    if(v.sync)d.graph.connections.push_back({{"vco_b","out"},{"vco_a","sync"}});
    d.graph.modulations={{{"vibrato","out"},{"vco_a","fine"},.3f},{{"vibrato","out"},{"vco_b","fine"},.3f}};
    // A touch of space after the dry Prophet voice.
    const bool lead=which==99||which==102;
    d.graph.nodes.push_back({"space","fx.reverb",{{"mix",lead?.12f:which==101?.3f:.18f},{"time_s",which==101?4.f:2.5f},{"damping",.45f},{"predelay_ms",20}}});
    d.graph.connections.push_back({{"voices","out"},{"space","in"}});
    d.graph.outputs={{"space","out"}};
    d.panel={"walnut",{{"FILTER",{{"filter","cutoff_hz","Cutoff"},{"filter","resonance","Resonance"},{"filter","env_octaves","Envelope"}}},
        {"FILTER ENVELOPE",{{"filter_env","attack","Attack"},{"filter_env","decay","Decay"},{"filter_env","sustain","Sustain"}}},
        {"AMP",{{"amp_env","attack","Attack"},{"amp_env","release","Release"},{"space","mix","Space"}}}}};
    return d;
}
// Request 305: example patches for Skein (84-91) and for modules that had none (92-96).
inline RackDocument examplePatch(int which){
    RackDocument d;d.gain=.8f;d.tempo=120;
    auto stereo=[&](const std::string& from,const std::string& to){
        d.graph.nodes.push_back({"pair","utility.stereo",{}});
        d.graph.connections.push_back({{from,"out"},{"pair","left"}});d.graph.connections.push_back({{from,"out"},{"pair","right"}});
        d.graph.connections.push_back({{"pair","out"},{to,"in"}});};
    switch(which){
    case 84:   // Skein 808 models from three Euclidean sequencers.
        d.gain=0.198f;   // measured rms 0.1213 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=124;
        d.graph.nodes={{"kick_steps","seq.euclidean",{{"length",16},{"hits",4},{"pitch",31},{"gate",.2f},{"division",3}}},
            {"snare_steps","seq.euclidean",{{"length",16},{"hits",2},{"rotation",4},{"pitch",53},{"gate",.2f},{"division",3}}},
            {"hat_steps","seq.euclidean",{{"length",16},{"hits",7},{"rotation",1},{"pitch",72},{"gate",.1f},{"division",3}}},
            {"kick","osc.skein",{{"model",34},{"timbre",.55f},{"color",.4f}}},
            {"snare","osc.skein",{{"model",36},{"timbre",.5f},{"color",.55f}}},
            {"hat","osc.skein",{{"model",35},{"timbre",.75f},{"color",.7f}}},
            {"drums","utility.mix",{{"gain_a",1},{"gain_b",.8f}}},{"kit","utility.mix",{{"gain_a",1},{"gain_b",.45f}}},
            {"room","fx.reverb",{{"mix",.12f},{"time_s",1.2f},{"damping",.5f}}}};
        d.graph.connections={{{"kick_steps","notes"},{"kick","notes"}},{{"snare_steps","notes"},{"snare","notes"}},{{"hat_steps","notes"},{"hat","notes"}},
            {{"kick","out"},{"drums","a"}},{{"snare","out"},{"drums","b"}},{{"drums","out"},{"kit","a"}},{{"hat","out"},{"kit","b"}}};
        stereo("kit","room");d.graph.outputs={{"room","out"}};
        d.panel={"graphite",{{"KICK",{{"kick","timbre","Decay"},{"kick","color","Tone"}}},{"SNARE",{{"snare","timbre","Modes"},{"snare","color","Noise"}}},
            {"CYMBAL",{{"hat","timbre","Cutoff"},{"hat","color","Noise"}}}}};
        return d;
    case 85:   // META: an LFO into FM selects the model.
        d.gain=0.396f;   // measured rms 0.0606 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=110;
        d.graph.nodes={{"sequence","seq.memory",{{"length",8},{"division",4},{"seed",5150},{"density",.8f},{"gate",.5f},{"root",48},{"scale",2},{"spread",10},{"pitch_drift",.3f}}},
            {"shapes","osc.skein",{{"model",16},{"meta",1},{"fm_amount",.3f},{"timbre",.45f},{"color",.5f},{"env_decay",7},{"env_vca",1},{"env_timbre",4}}},
            {"travel","mod.lfo",{{"rate",.04f},{"depth",1},{"wave",1}}},
            {"echo","fx.delay",{{"time_l_ms",409},{"time_r_ms",545},{"feedback",.35f},{"mix",.22f},{"highpass_hz",200},{"lowpass_hz",4000}}}};
        d.graph.connections={{{"sequence","notes"},{"shapes","notes"}},{{"travel","out"},{"shapes","fm"}}};
        stereo("shapes","echo");d.graph.outputs={{"echo","out"}};
        d.panel={"slate",{{"META",{{"shapes","model","Centre model"},{"shapes","fm_amount","Travel"},{"travel","rate","Speed"}}},
            {"SOUND",{{"shapes","timbre","Timbre"},{"shapes","color","Color"},{"echo","mix","Echo"}}}}};
        return d;
    case 86:   // FOF vowels, three voices; the envelope on Timbre moves the vowel.
        d.gain=0.155f;   // measured rms 0.1551 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=72;
        d.graph.nodes={{"sequence","seq.memory",{{"length",6},{"division",1},{"seed",3303},{"density",.7f},{"gate",.9f},{"root",48},{"scale",2},{"spread",12},{"pitch_drift",.2f}}},
            {"choir","osc.skein",{{"model",23},{"timbre",.1f},{"color",.45f},{"env_attack",9},{"env_decay",13},{"env_timbre",10}}},
            {"voices","voice.mix",{{"voices",3},{"spread",.8f}}},
            {"space","fx.reverb",{{"mix",.4f},{"time_s",7},{"damping",.4f},{"predelay_ms",30}}}};
        d.graph.connections={{{"sequence","notes"},{"voices","notes"}},{{"choir","out"},{"voices","in"}},{{"voices","out"},{"space","in"}}};
        d.graph.outputs={{"space","out"}};
        d.panel={"ivory",{{"CHOIR",{{"choir","color","Formant shift"},{"choir","env_timbre","Vowel movement"},{"choir","env_decay","Vowel time"}}},
            {"SPACE",{{"space","mix","Reverb"}}}}};
        return d;
    case 87:   // Agate's random voltages, quantized by Skein's own quantizer.
        d.gain=0.293f;   // measured rms 0.0818 at 0.8 in the native suite; trimmed to ~0.03
        d.graph.nodes={{"sampler","mod.random_sampler",{{"rate",.5f},{"t_deja_vu",1},{"x_deja_vu",1},{"deja_vu",.25f},{"length",.7f},{"spread",.6f},{"steps",.5f},{"x_range",0}}},
            {"pluck","osc.skein",{{"model",28},{"octave",1},{"quantizer",12},{"root",9},{"timbre",.6f},{"color",.35f}}},
            {"echo","fx.delay",{{"time_l_ms",375},{"time_r_ms",500},{"feedback",.4f},{"mix",.25f},{"highpass_hz",250},{"lowpass_hz",5000}}}};
        d.graph.connections={{{"sampler","x1"},{"pluck","v_oct"}},{{"sampler","t1"},{"pluck","trig"}}};
        stereo("pluck","echo");d.graph.outputs={{"echo","out"}};
        d.panel={"walnut",{{"RANDOM SAMPLER",{{"sampler","deja_vu","Deja vu"},{"sampler","spread","Range"},{"sampler","rate","Rate"}}},
            {"MACRO OSCILLATOR",{{"pluck","quantizer","Scale"},{"pluck","root","Root"},{"pluck","timbre","Damping"},{"pluck","color","Position"}}}}};
        return d;
    case 88:   // The 16 x 16 wave map, crossed by two LFOs.
        d.gain=0.488f;   // measured rms 0.0492 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=100;
        d.graph.nodes={{"sequence","seq.memory",{{"length",8},{"division",3},{"seed",818},{"density",.75f},{"gate",.6f},{"root",60},{"scale",2},{"spread",12},{"pitch_drift",.35f}}},
            {"lead","osc.skein",{{"model",38},{"timbre",.4f},{"color",.5f},{"env_decay",6},{"env_color",5},{"env_vca",1}}},
            {"across","mod.lfo",{{"rate",.11f},{"depth",1}}},{"down","mod.lfo",{{"rate",.07f},{"depth",1},{"wave",1}}},
            {"echo","fx.delay",{{"time_l_ms",450},{"time_r_ms",600},{"feedback",.3f},{"mix",.2f},{"highpass_hz",300},{"lowpass_hz",6000}}}};
        d.graph.connections={{{"sequence","notes"},{"lead","notes"}}};
        d.graph.modulations={{{"across","out"},{"lead","timbre"},.3f},{{"down","out"},{"lead","color"},.3f}};
        stereo("lead","echo");d.graph.outputs={{"echo","out"}};
        d.panel={"slate",{{"WAVE MAP",{{"lead","timbre","X"},{"lead","color","Y"},{"lead","env_color","Envelope > Y"}}},{"SPACE",{{"echo","mix","Echo"}}}}};
        return d;
    case 89:   // Feedback FM, crushed.
        d.gain=0.638f;   // measured rms 0.0376 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=126;
        d.graph.nodes={{"sequence","seq.memory",{{"length",16},{"division",4},{"seed",4242},{"density",.65f},{"gate",.4f},{"root",36},{"scale",2},{"spread",7},{"pitch_drift",.3f}}},
            {"bass","osc.skein",{{"model",26},{"timbre",.25f},{"color",.3f},{"bits",4},{"rate",2},{"env_decay",5},{"env_fm",3},{"env_timbre",7},{"env_vca",1}}},
            {"echo","fx.delay",{{"time_l_ms",357},{"time_r_ms",476},{"feedback",.25f},{"mix",.15f},{"highpass_hz",200},{"lowpass_hz",3000}}}};
        d.graph.connections={{{"sequence","notes"},{"bass","notes"}}};
        stereo("bass","echo");d.graph.outputs={{"echo","out"}};
        d.panel={"graphite",{{"FM",{{"bass","timbre","Modulation"},{"bass","color","Ratio"},{"bass","env_timbre","Envelope > FM"}}},
            {"CRUSH",{{"bass","bits","Bits"},{"bass","rate","Sample rate"}}}}};
        return d;
    case 90:   // WTx4: four wavetable voices in one Skein voice.
        d.gain=0.171f;   // measured rms 0.1402 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=84;
        d.graph.nodes={{"sequence","seq.memory",{{"length",4},{"division",1},{"seed",1717},{"density",.9f},{"gate",.85f},{"root",48},{"scale",2},{"spread",7},{"pitch_drift",.25f}}},
            {"chords","osc.skein",{{"model",40},{"timbre",.35f},{"color",.4f},{"env_attack",3},{"env_decay",11},{"env_vca",1},{"env_timbre",3}}},
            {"space","fx.reverb",{{"mix",.3f},{"time_s",4},{"damping",.45f}}}};
        d.graph.connections={{{"sequence","notes"},{"chords","notes"}}};
        stereo("chords","space");d.graph.outputs={{"space","out"}};
        d.panel={"ivory",{{"CHORDS",{{"chords","color","Chord"},{"chords","timbre","Waves"},{"chords","env_decay","Length"}}},{"SPACE",{{"space","mix","Reverb"}}}}};
        return d;
    case 91:   // The granular cloud, untriggered.
        d.gain=0.0686f;   // measured rms 0.3499 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=60;
        d.graph.nodes={{"cloud","osc.skein",{{"model",44},{"coarse",.4f},{"timbre",.5f},{"color",.3f}}},
            {"density","mod.lfo",{{"rate",.05f},{"depth",1},{"wave",1}}},{"scatter","mod.lfo",{{"rate",.031f},{"depth",1}}},
            {"space","fx.reverb",{{"mix",.45f},{"time_s",9},{"damping",.35f},{"predelay_ms",40}}}};
        d.graph.modulations={{{"density","out"},{"cloud","timbre"},.35f},{{"scatter","out"},{"cloud","color"},.25f}};
        stereo("cloud","space");d.graph.outputs={{"space","out"}};
        d.panel={"walnut",{{"CLOUD",{{"cloud","timbre","Density"},{"cloud","color","Scatter"},{"cloud","coarse","Pitch"}}},{"SPACE",{{"space","mix","Reverb"}}}}};
        return d;
    case 92:   // The Phaser on Skein's saw swarm.
        d.gain=0.115f;   // measured rms 0.2079 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=70;
        d.graph.nodes={{"swarm","osc.skein",{{"model",14},{"coarse",.375f},{"timbre",.35f},{"color",.3f}}},
            {"pair","utility.stereo",{}},
            {"phaser","fx.phaser",{{"mix",.6f},{"center_hz",900},{"depth",.8f},{"feedback",.6f},{"stereo",.8f},{"rate_hz",.08f}}},
            {"space","fx.reverb",{{"mix",.25f},{"time_s",5},{"damping",.4f}}}};
        d.graph.connections={{{"swarm","out"},{"pair","left"}},{{"swarm","out"},{"pair","right"}},{{"pair","out"},{"phaser","in"}},{{"phaser","out"},{"space","in"}}};
        d.graph.outputs={{"space","out"}};
        d.panel={"slate",{{"PHASER",{{"phaser","rate_hz","Rate"},{"phaser","depth","Depth"},{"phaser","feedback","Feedback"},{"phaser","center_hz","Centre"}}},
            {"SOURCE",{{"swarm","timbre","Detune"}}}}};
        return d;
    case 93:   // Digital SVF band-pass, swept by an envelope.
        d.gain=0.94f;   // measured rms 0.0179 at 0.8 with the saw at 0.7; the saw is now at full level, aiming for ~0.03
        d.tempo=118;
        d.graph.nodes={{"steps","seq.pattern",{{"length",8},{"division",3},{"gate",.35f},{"step1_pitch",45},{"step2_pitch",48},{"step3_pitch",52},{"step4_on",0},
                {"step5_pitch",45},{"step6_pitch",55},{"step7_pitch",52},{"step8_pitch",57}}},
            {"saw","osc.variable",{{"shape",1},{"level",1}}},
            {"env","spectral.adsr",{{"attack",.002f},{"decay",.22f},{"sustain",.1f},{"release",.15f}}},
            {"band","mutable.bandpass",{{"cutoff_hz",350},{"resonance",6},{"env_octaves",3}}},
            {"amp","utility.vca",{}},
            {"echo","fx.delay",{{"time_l_ms",381},{"time_r_ms",508},{"feedback",.3f},{"mix",.18f},{"highpass_hz",200},{"lowpass_hz",5000}}}};
        d.graph.connections={{{"steps","notes"},{"saw","notes"}},{{"steps","notes"},{"env","notes"}},{{"saw","out"},{"band","in"}},
            {{"env","out"},{"band","mod"}},{{"band","out"},{"amp","in"}},{{"env","out"},{"amp","gain"}}};
        stereo("amp","echo");d.graph.outputs={{"echo","out"}};
        d.panel={"graphite",{{"SVF BAND-PASS",{{"band","cutoff_hz","Cutoff"},{"band","resonance","Resonance"},{"band","env_octaves","Mod amount"}}},
            {"ENVELOPE",{{"env","decay","Decay"}}}}};
        return d;
    case 94:   // Digital SVF high-pass, swept by an LFO.
        d.gain=0.129f;   // measured rms 0.7448 at 0.8 with the saw at 0.6; the saw is now at 0.15, aiming for ~0.03
        d.tempo=70;
        d.graph.nodes={{"saw","osc.variable",{{"transpose",-12},{"shape",1},{"level",.15f}}},
            {"sweep","mod.lfo",{{"rate",.06f},{"depth",1},{"wave",1}}},
            {"high","mutable.highpass",{{"cutoff_hz",700},{"resonance",3},{"env_octaves",2.5f}}},
            {"space","fx.reverb",{{"mix",.4f},{"time_s",6},{"damping",.3f}}}};
        d.graph.connections={{{"saw","out"},{"high","in"}},{{"sweep","out"},{"high","mod"}}};
        stereo("high","space");d.graph.outputs={{"space","out"}};
        d.panel={"ivory",{{"SVF HIGH-PASS",{{"high","cutoff_hz","Cutoff"},{"high","resonance","Resonance"},{"high","env_octaves","Sweep"}}},
            {"LFO",{{"sweep","rate","Rate"}}},{"SPACE",{{"space","mix","Reverb"}}}}};
        return d;
    case 95:   // Spectral high-pass and notch, with the AHDSFR envelope.
        d.gain=0.339f;   // measured rms 0.0707 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=66;
        d.graph.nodes={{"steps","seq.pattern",{{"length",4},{"division",0},{"gate",.9f},{"step1_pitch",50},{"step2_pitch",53},{"step3_pitch",57},{"step4_pitch",55}}},
            {"tone","osc.variable",{{"shape",.7f},{"pulse_width",.4f},{"level",.7f}}},
            {"env","spectral.ahdsfr",{{"attack",.6f},{"hold",.4f},{"decay",1.2f},{"sustain",.7f},{"fade",-3},{"release",2.5f}}},
            {"thin","spectral.highpass",{{"cutoff_hz",140},{"resonance",.1f}}},
            {"notch","spectral.notch",{{"cutoff_hz",1200},{"resonance",.6f},{"mod_rate_hz",.09f},{"mod_depth",.8f}}},
            {"amp","utility.vca",{}},
            {"space","fx.reverb",{{"mix",.35f},{"time_s",6},{"damping",.4f}}}};
        d.graph.connections={{{"steps","notes"},{"tone","notes"}},{{"steps","notes"},{"env","notes"}},{{"tone","out"},{"thin","in"}},
            {{"thin","out"},{"notch","in"}},{{"notch","out"},{"amp","in"}},{{"env","out"},{"amp","gain"}}};
        stereo("amp","space");d.graph.outputs={{"space","out"}};
        d.panel={"ivory",{{"NOTCH",{{"notch","cutoff_hz","Notch"},{"notch","mod_rate_hz","Sweep rate"},{"notch","mod_depth","Sweep depth"}}},
            {"AHDSFR",{{"env","hold","Hold"},{"env","fade","Fade"},{"env","release","Release"}}}}};
        return d;
    default:   // 96: spectral band-pass and low-pass on a Euclidean rhythm.
        d.gain=0.407f;   // measured rms 0.059 at 0.8 in the native suite; trimmed to ~0.03
        d.tempo=112;
        d.graph.nodes={{"steps","seq.euclidean",{{"length",13},{"hits",5},{"pitch",43},{"gate",.3f},{"division",3}}},
            {"tone","osc.variable",{{"shape",.9f},{"level",.7f}}},
            {"env","spectral.ahdsfr",{{"attack",.003f},{"hold",.02f},{"decay",.3f},{"sustain",0},{"release",.2f},{"decay_curve",.6f}}},
            {"band","spectral.bandpass",{{"cutoff_hz",500},{"resonance",.7f},{"env_octaves",3}}},
            {"smooth","spectral.lowpass",{{"cutoff_hz",3500},{"resonance",.1f}}},
            {"amp","utility.vca",{}},
            {"echo","fx.delay",{{"time_l_ms",402},{"time_r_ms",536},{"feedback",.35f},{"mix",.2f},{"highpass_hz",150},{"lowpass_hz",4500}}}};
        d.graph.connections={{{"steps","notes"},{"tone","notes"}},{{"steps","notes"},{"env","notes"}},{{"tone","out"},{"band","in"}},{{"env","out"},{"band","mod"}},
            {{"band","out"},{"smooth","in"}},{{"smooth","out"},{"amp","in"}},{{"env","out"},{"amp","gain"}}};
        stereo("amp","echo");d.graph.outputs={{"echo","out"}};
        d.panel={"walnut",{{"BAND-PASS",{{"band","cutoff_hz","Cutoff"},{"band","resonance","Resonance"},{"band","env_octaves","Envelope"}}},
            {"EUCLID",{{"steps","hits","Hits"},{"steps","length","Length"}}}}};
        return d;
    }
}
// Request 299: Skein, the open Braids macro oscillator.
inline RackDocument skeinStarter(int which){
    RackDocument d;
    if(which==82){
        // Measured rms 0.0377 at gain 0.8 (mixer level 1.2, decay 6); trimmed to ~0.03.
        d.gain=.637f;d.tempo=124;
        d.graph.nodes={{"sequence","seq.memory",{{"length",8},{"division",4},{"seed",2481},{"density",.72f},{"gate",.45f},{"root",36},{"scale",2},{"spread",7},{"pitch_drift",.4f}}},
            {"bass","osc.skein",{{"model",8},{"timbre",.3f},{"color",.7f},{"env_attack",0},{"env_decay",6},{"env_timbre",9},{"env_vca",1}}},
            // Measured rms 0.0088, peak 0.31 at mixer level 0.5 with decay 4: a short envelope with a high crest factor.
            {"voices","voice.mix",{{"voices",1},{"level",1.2f}}},
            {"echo","fx.delay",{{"time_l_ms",362.9f},{"time_r_ms",483.9f},{"feedback",.3f},{"mix",.18f},{"highpass_hz",200},{"lowpass_hz",3000}}}};
        d.graph.connections={{{"sequence","notes"},{"voices","notes"}},{{"bass","out"},{"voices","in"}},{{"voices","out"},{"echo","in"}}};
        d.graph.outputs={{"echo","out"}};
        d.panel={"graphite",{{"MACRO OSCILLATOR",{{"bass","timbre","Sync interval"},{"bass","color","Blend"},{"bass","env_timbre","Envelope > Timbre"},{"bass","env_decay","Decay"}}},
            {"SPACE",{{"echo","mix","Echo"}}}}};
        return d;
    }
    d.gain=.8f;d.tempo=96;
    d.graph.nodes={{"sequence","seq.memory",{{"length",12},{"division",4},{"seed",907},{"density",.5f},{"gate",.3f},{"root",60},{"scale",2},{"spread",12},{"pitch_drift",.25f}}},
        // No Signature here: its per-unit skew adds a DC offset to every voice, sounding or not (SKEIN.md).
        {"bells","osc.skein",{{"model",32},{"timbre",.55f},{"color",.3f},{"rate",3},{"bits",4}}},
        {"voices","voice.mix",{{"voices",4}}},
        {"space","fx.reverb",{{"mix",.35f},{"time_s",6},{"damping",.45f},{"predelay_ms",20}}}};
    d.graph.connections={{{"sequence","notes"},{"voices","notes"}},{{"bells","out"},{"voices","in"}},{{"voices","out"},{"space","in"}}};
    d.graph.outputs={{"space","out"}};
    d.panel={"slate",{{"MACRO OSCILLATOR",{{"bells","timbre","Damping"},{"bells","color","Inharmonicity"},{"bells","bits","Bits"},{"bells","rate","Sample rate"}}},
        {"SPACE",{{"space","mix","Reverb"}}}}};
    return d;
}
// Request 268: Twill, the open Warps meta-modulator.
inline RackDocument warpsStarter(int which){
    RackDocument d;
    const auto spec=drum::factoryKit(drum::factoryKitNames()[0],[](const std::string&){return drum::SamplePtr{};});
    d.tempo=spec.bpm;
    NodeSpec drums{"drums","drum.machine",{{"kit",0}}};drums.drum=drumFactoryArrangement(0);
    if(which==68){
        // Measured rms 0.249 at gain 0.8: the multiplier saturates near full scale. Trimmed to ~0.03.
        d.gain=.096f;
        d.graph.nodes={drums,{"mono","utility.downmix",{}},
            {"modulator","fx.meta_modulator",{{"algorithm",.25f},{"timbre",.45f},{"level1",.42f},{"level2",.85f},{"oscillator",1}}},
            {"pair","utility.stereo",{}},
            {"space","fx.delay",{{"time_l_ms",241.9f},{"time_r_ms",362.9f},{"feedback",.28f},{"mix",.2f},{"highpass_hz",300},{"lowpass_hz",5000}}}};
        d.graph.connections={{{"drums","out"},{"mono","in"}},{{"mono","out"},{"modulator","mod"}},
            {{"modulator","out"},{"pair","left"}},{{"modulator","out"},{"pair","right"}},{{"pair","out"},{"space","in"}}};
        d.graph.outputs={{"space","out"}};
        d.panel={"slate",{{"META MODULATOR",{{"modulator","algorithm","Algorithm"},{"modulator","timbre","Timbre"},{"modulator","level1","Oscillator pitch"},{"modulator","level2","Drum level"}}},
            {"SPACE",{{"space","mix","Echo"}}}}};
        return d;
    }
    d.graph.nodes={drums,{"drum_mono","utility.downmix",{}},
        {"chord","resonator.carillon",{{"res",.8f},{"morph",.85f},{"spread",.2f},{"bank",9},{"scale",4},{"position",10}}},{"chord_mono","utility.downmix",{}},
        {"modulator","fx.meta_modulator",{{"algorithm",.85f},{"timbre",.5f},{"level1",.95f},{"level2",.85f}}},
        {"pair","utility.stereo",{}},{"space","fx.reverb",{{"mix",.25f},{"time_s",4},{"damping",.4f}}}};
    // Level 1 near full drives the quiet noise chord into the amplifier's saturation (pre-gain up to 24x),
    // giving the vocoder a full carrier. Measured rms 0.0038 at Level 1 0.8; 0.0361 at 0.95 and gain 0.8,
    // trimmed to ~0.03.
    d.gain=.66f;
    d.graph.connections={{{"drums","out"},{"drum_mono","in"}},{{"drum_mono","out"},{"modulator","mod"}},
        {{"chord","out"},{"chord_mono","in"}},{{"chord_mono","out"},{"modulator","carrier"}},
        {{"modulator","out"},{"pair","left"}},{{"modulator","out"},{"pair","right"}},{{"pair","out"},{"space","in"}}};
    d.graph.outputs={{"space","out"}};
    d.panel={"slate",{{"META MODULATOR",{{"modulator","algorithm","Algorithm"},{"modulator","timbre","Timbre"},{"modulator","level1","Chord level"},{"modulator","level2","Drum level"}}},
        {"CHORD",{{"chord","res","Res (Q)"},{"chord","bank","Bank"}}},{"SPACE",{{"space","mix","Reverb"}}}}};
    return d;
}
// Requests 253-254: Murmur, the open Ensemble Oscillator with its FM voice section.
inline RackDocument murmurStarter(int which){
    RackDocument d;
    if(which==64){
        d.gain=.8f;d.tempo=124;
        d.graph.nodes={{"sequence","seq.memory",{{"length",8},{"division",4},{"seed",2481},{"density",.72f},{"gate",.45f},{"root",36},{"scale",2},{"spread",7},{"pitch_drift",.4f}}},
            {"bass","osc.murmur",{{"root",60.f/108.f},{"oscillators",2},{"ratio",2},{"balance",.38f},{"cross_fm",.16f},{"twist",.1f},{"warp",.08f},
                {"knock_decay",90},{"knock_fm",.5f},{"knock_twist",.2f},{"knock_warp",.3f},{"velocity",.5f},
                {"attack",2},{"decay",700},{"sustain",.2f},{"release",180},{"glide",40},{"legato",1},{"sub",.35f},
                {"lfo1_rate",3},{"lfo1_fm",.25f},{"lfo1_warp",.2f},{"lfo2_rate",1},{"lfo2_twist",.15f},{"level",.8f}}},
            {"mono","utility.downmix",{}},   // voice.mix takes mono; Murmur's output is a stereo pair
            {"voices","voice.mix",{{"voices",1},{"level",1.9f}}},   // 0.0154 rms at level 1: trimmed to ~0.03
            {"echo","fx.delay",{{"time_l_ms",362.9f},{"time_r_ms",483.9f},{"feedback",.3f},{"mix",.18f},{"highpass_hz",200},{"lowpass_hz",3000}}}};
        d.graph.connections={{{"sequence","notes"},{"voices","notes"}},{{"bass","out"},{"mono","in"}},{{"mono","out"},{"voices","in"}},{{"voices","out"},{"echo","in"}}};
        d.graph.outputs={{"echo","out"}};
        d.panel={"graphite",{{"FM",{{"bass","cross_fm","Cross FM"},{"bass","ratio","FM ratio"},{"bass","twist","Feedback"},{"bass","warp","Fold"}}},
            {"KNOCK",{{"bass","knock_fm","Knock > FM"},{"bass","knock_warp","Knock > Fold"},{"bass","knock_decay","Knock decay"}}},
            {"VOICE",{{"bass","glide","Glide"},{"bass","decay","Decay"},{"bass","sub","Sub"},{"echo","mix","Echo"}}}}};
        return d;
    }
    d.gain=.145f;d.tempo=70;   // 0.1656 rms at 0.8: trimmed to ~0.03
    d.graph.nodes={{"cluster","osc.murmur",{{"keys",0},{"oscillators",10},{"root",.42f},{"spread",.38f},{"scale",3},{"fm_mode",1},{"cross_fm",.15f},
            {"warp_mode",1},{"warp",.25f},{"twist",.05f},{"detune",.3f},{"balance",.45f},
            {"lfo1_rate",0},{"lfo1_fm",.3f},{"lfo1_warp",.3f},{"lfo2_rate",1},{"lfo2_spread",.2f},{"lfo2_twist",.1f},{"level",.6f}}},
        {"space","fx.reverb",{{"mix",.35f},{"time_s",9},{"damping",.4f},{"mod_depth",10},{"predelay_ms",30}}}};
    d.graph.connections={{{"cluster","out"},{"space","in"}}};
    d.graph.outputs={{"space","out"}};
    d.panel={"graphite",{{"CLUSTER",{{"cluster","spread","Spread"},{"cluster","cross_fm","Cross FM"},{"cluster","warp","Warp"},{"cluster","balance","Balance"}}},
        {"SPACE",{{"space","mix","Reverb"}}}}};
    return d;
}
// Request 245: Carillon, the open SMR design.
inline RackDocument carillonStarter(int which){
    RackDocument d;
    if(which==62){
        const auto spec=drum::factoryKit(drum::factoryKitNames()[0],[](const std::string&){return drum::SamplePtr{};});
        d.gain=.29f;d.tempo=spec.bpm;   // 0.0466 rms at 0.45 with 0.0.75's Organic drift: trimmed to ~0.03 like the other factory sounds
        NodeSpec drums{"drums","drum.machine",{{"kit",0}}};drums.drum=drumFactoryArrangement(0);
        d.graph.nodes={drums,
            {"bells","resonator.carillon",{{"res",.66f},{"morph",.55f},{"spread",.12f},{"bank",0},{"scale",2},{"position",10},
                {"level1",.8f},{"level2",.75f},{"level3",.8f},{"level4",.7f},{"level5",.75f},{"level6",.65f}}},
            {"turn","mod.lfo",{{"rate",.035f},{"wave",0},{"depth",1},{"retrigger",0}}}};
        d.graph.connections={{{"drums","out"},{"bells","in"}}};
        d.graph.modulations={{{"turn","out"},{"bells","position"},.2f}};
        d.graph.outputs={{"bells","out"}};
        d.panel={"slate",{{"BELLS",{{"bells","res","Res (Q)"},{"bells","morph","Morph"},{"bells","spread","Spread"}}},
            {"TUNING",{{"bells","bank","Bank"},{"bells","nudge_odds","Nudge 1·3·5"},{"bells","nudge_evens","Nudge 2·4·6"}}}}};
        return d;
    }
    d.gain=.42f;d.tempo=80;   // measured 0.057 rms at 0.8: trimmed to ~0.03
    d.graph.nodes={{"bells","resonator.carillon",{{"res",.8f},{"morph",.85f},{"spread",.2f},{"bank",9},{"scale",4},{"position",10},
                {"level1",.7f},{"level2",.65f},{"level3",.75f},{"level4",.6f},{"level5",.6f},{"level6",.5f}}},
        {"turn","mod.lfo",{{"rate",.02f},{"wave",0},{"depth",1},{"retrigger",0}}},
        {"breathe","mod.lfo",{{"rate",.013f},{"wave",0},{"depth",1},{"retrigger",0}}}};
    d.graph.modulations={{{"turn","out"},{"bells","position"},.3f},{{"breathe","out"},{"bells","spread"},.15f}};
    d.graph.outputs={{"bells","out"}};
    d.panel={"slate",{{"DRONE",{{"bells","res","Res (Q)"},{"bells","morph","Morph"},{"bells","spread","Spread"}}},
        {"TUNING",{{"bells","bank","Bank"},{"bells","nudge_odds","Nudge 1·3·5"},{"bells","nudge_evens","Nudge 2·4·6"}}}}};
    return d;
}
inline RackDocument optidrummerStarter(int which){
    const int kit=std::clamp(which==67?3:which==61||which==66?0:which-55,0,int(drum::factoryKitNames().size())-1);
    const auto spec=drum::factoryKit(drum::factoryKitNames()[size_t(kit)],[](const std::string&){return drum::SamplePtr{};});
    RackDocument d;d.gain=.7f;d.tempo=spec.bpm;
    NodeSpec n{"drums","drum.machine",{{"kit",float(kit)}}};n.drum=drumFactoryArrangement(kit);
    if(which==61){
        auto demo=std::make_shared<drum::Arrangement>(*n.drum);
        auto& rim=demo->parts[0].lanes[2];
        rim.length=16;
        rim.set(14,.54f);
        auto& answer=rim.steps[14];
        answer.every=4;answer.of=4;answer.ratchet=2;
        answer.macro[1]=-.7f;answer.send=.85f;answer.lastRepeatSend=true;
        demo->song={{0,4,false}};
        n.drum=std::move(demo);
    }
    if(which==66 || which==67){
        const bool organic=which==66;
        auto pattern=std::make_shared<drum::Arrangement>();
        auto a=n.drum->parts.front();
        const int accentLane=organic?5:1;
        auto& accent=a.lanes[size_t(accentLane)];
        accent={};accent.length=16;
        if(organic){
            a.name="Palm and grain";
            accent.set(2,.34f);accent.set(7,.76f);accent.set(10,.41f);accent.set(15,.59f);
            accent.steps[7].micro=.085f;accent.steps[15].probability=.75f;
        }else{
            a.name="Dry wood";
            accent.set(4,.72f);accent.set(11,.38f);accent.set(12,.83f);
            a.lanes[4].clear();a.lanes[4].evolve={};
        }
        d.samples[drumStrokeKey(n.id,accentLane,0,0)]={organic?"builtin:drum/Cabasa1_Rub_v1_rr1_Mid.wav":"builtin:drum/Claves2_Hit_v1_rr1_Mid.wav",{},{}};
        d.samples[drumStrokeKey(n.id,accentLane,0,1)]={organic?"builtin:drum/Cabasa1_Rub_v2_rr1_Mid.wav":"builtin:drum/Claves2_Hit_v2_rr1_Mid.wav",{},{}};
        auto b=a;
        std::vector<drum::Role> roles;
        for(const auto& lane:spec.lanes)roles.push_back(lane.role);
        drum::varyPart(b,organic?drum::Variation::GhostAnswers:drum::Variation::DubThrows,roles,spec.cycle,spec.delay.beats,267);
        pattern->parts={a,b};pattern->song={{0,2,false},{1,2,false}};
        n.drum=std::move(pattern);
    }
    d.graph.nodes={n};d.graph.outputs={{"drums","out"}};
    return d;
}
inline RackDocument starterDocument(int which,float gain) {
    if(which==81){
        RackDocument d;d.tempo=84;d.gain=.50f;
        d.graph.nodes={{"steps","seq.pattern",{{"length",7},{"division",2},{"step2_on",0},{"step3_pitch",55},
                {"step4_pitch",58},{"step5_on",0},{"step6_pitch",53},{"step7_pitch",50},{"gate",.83f}}},
            {"reed","osc.variable",{{"shape",.82f},{"pulse_width",.35f},{"level",.69f}}},
            {"breath","spectral.adsr",{{"attack",.045f},{"decay",.29f},{"sustain",.57f},{"release",.22f}}},
            {"ripple","mod.lfo",{{"rate",3.4f}}},
            {"depth","mod.polarizer",{{"bias",0},{"depth",1},{"gain_a",.9f}}},
            {"colour","filter.morph",{{"cutoff_hz",650},{"resonance",1.35f},{"env_octaves",2.7f},{"morph",.18f}}},
            {"amp","utility.vca",{}}};
        d.graph.connections={{{"steps","notes"},{"breath","notes"}},{{"steps","notes"},{"reed","notes"}},
            {{"reed","out"},{"colour","in"}},{{"ripple","out"},{"depth","a"}},{{"breath","out"},{"depth","gain"}},
            {{"depth","out"},{"colour","mod"}},{{"colour","out"},{"amp","in"}},{{"breath","out"},{"amp","gain"}}};
        d.graph.outputs={{"amp","out"}};
        return d;
    }
    if((which>=55&&which<=61)||which==66||which==67)return optidrummerStarter(which);
    if(which==62||which==63)return carillonStarter(which);
    if(which==64||which==65)return murmurStarter(which);
    if(which==68||which==69)return warpsStarter(which);
    if(which==82||which==83)return skeinStarter(which);
    if(which>=84&&which<=96)return examplePatch(which);
    if(which>=97&&which<=102)return prophetPatch(which);
    if(which==74||which==75)return spansStarter(which);
    if(which==72||which==73)return estuaryStarter(which);
    if(which==70||which==71)return marblesStarter(which);
    if(which>=52&&which<=54)return grainStarter(which,gain);
    if(which==49){
        RackDocument d;d.gain=.84f;d.tempo=98;
        d.graph.nodes={{"arp","seq.chord_arp",{{"length",7},{"hits",5},{"octaves",2},{"gate",.48f},{"latch",1}}},
            aetherVoice({{"model",1},{"bow",0},{"blow",0},{"strike",.73f},{"mallet",.27f},{"brightness",.57f},{"damping",.53f},{"space",.64f}})};
        d.graph.connections={{{"arp","notes"},{"modal_synth","notes"}}};d.graph.outputs={{"modal_synth","out"}};
        return d;
    }
    if(which==51){
        RackDocument d;d.gain=.94f;d.tempo=92;
        d.graph.nodes={{"memory","seq.memory",{{"seed",719},{"length",8},{"division",2},{"pitch_drift",1},{"root",50},{"scale",5},{"spread",21},{"density",.74f}}},
            aetherVoice({{"model",1},{"bow",0},{"blow",0},{"strike",.36f},{"mallet",.10f},{"strike_timbre",.30f},{"geometry",.14f},{"brightness",.37f},{"damping",.49f},{"space",.45f}}),
            {"answer","fx.delay",{{"time_l_ms",489.13f},{"time_r_ms",815.22f},{"feedback",.32f},{"mix",.24f},{"highpass_hz",320},{"lowpass_hz",2600}}}};
        d.graph.connections={{{"memory","notes"},{"modal_synth","notes"}},{{"memory","accent"},{"modal_synth","strength"}},{{"modal_synth","out"},{"answer","in"}}};
        d.graph.outputs={{"answer","out"}};return d;
    }
    if(which==50)return shuttleGlass(gain);
    if(which==45)return aetherBowAndMallet(gain);
    if(which==46)return aetherBowedResonance(gain);
    if(which==47)return weftStruckFm(gain);
    if(which==48)return weftModelWalk(gain);
    if (which == 43) {
        RackDocument d;
        d.gain = gain;
        d.graph.nodes = {{"physical","resonator.physical",{{"model",1},{"polyphony",3},{"structure",.30f},
            {"brightness",.44f},{"damping",.71f},{"position",.27f}}}};
        d.graph.outputs = {{"physical","out"}};
        d.panel = {"slate", {{"SYMPATHETIC STRINGS", {{"physical","structure","Structure"},{"physical","damping","Damping"},
            {"physical","brightness","Brightness"},{"physical","position","Position"},{"physical","frequency","Tune"}}}}};
        return d;
    }
    if (which == 44) {
        RackDocument d;
        d.gain = gain;
        d.graph.nodes = {
            {"tap","modal.voice",{{"structure",.24f},{"brightness",.46f},{"decay",.18f}}},
            {"move_cumulus_position","mod.lfo",{{"rate",.065f},{"wave",0},{"depth",1},{"retrigger",0}}},
            {"texture","fx.granular_texture",{{"mode",2},{"position",.42f},{"size",.5f},{"density",.5f},
                {"texture",.5f},{"feedback",.48f},{"dry_wet",.52f},{"reverb",.12f},{"spread",.55f}}}
        };
        d.graph.connections = {{{"tap","out"},{"texture","in_l"}}};
        d.graph.modulations = {{{"move_cumulus_position","out"},{"texture","position"},.018f}};
        d.graph.outputs = {{"texture","out"}};
        d.panel = {"slate", {{"STRUCK SOURCE", {{"tap","structure","Material"},{"tap","brightness","Brightness"},{"tap","decay","Decay"}}},
            {"LOOPING DELAY", {{"texture","position","Position"},{"move_cumulus_position","rate","Drift rate"},
                {"texture","feedback","Feedback"},{"texture","gentle_feedback","Gentler feedback"},{"texture","dry_wet","Dry/wet"},{"texture","reverb","Reverb"},
                {"texture","freeze","Freeze"}}}}};
        return d;
    }
    if(which==42)return haloIntoCumulus(gain);
    if(which==41)return handpanDrift(gain);
    // Programme item 1 (request 136): the open Beads design as Mala, fed by the Optical vapour reeds.
    if(which==40){
        auto d=starterDocument(25,gain);
        for(auto& n:d.graph.nodes)if(n.id=="shimmer")
            n=NodeSpec{"granular","fx.granular_tape",{{"density",.72f},{"time",.32f},{"time_amt",.3f},{"size",.64f},{"size_amt",.2f},
                {"shape",.55f},{"feedback",.28f},{"dry_wet",.58f},{"reverb",.42f},{"quality",2}}};
        for(auto& c:d.graph.connections)for(auto* e:{&c.source,&c.destination})if(e->node=="shimmer")e->node="granular";
        d.graph.outputs={{"granular","out"}};
        d.panel.sections.erase(std::remove_if(d.panel.sections.begin(),d.panel.sections.end(),[](const PanelSection& s){return s.title=="SPACE";}),d.panel.sections.end());
        d.panel.sections.push_back({"GRANULAR PROCESSOR",{{"granular","density","Density"},{"granular","time","Time"},{"granular","size","Size"},{"granular","shape","Shape"},
            {"granular","pitch","Pitch"},{"granular","feedback","Feedback"},{"granular","dry_wet","Dry/wet"},{"granular","reverb","Reverb"},{"granular","freeze","Freeze"}}});
        return d;
    }
    if(which==28||which==29){
        const bool barrel=which==29;
        RackDocument d;d.gain=gain;d.tempo=barrel?84:99;
        auto sequence=std::make_shared<PerformanceData>();
        sequence->tracks[0].name=barrel?"Bass head":"Palm";
        sequence->tracks[1].name=barrel?"Treble head":"Edge and fingers";
        for(auto& track:sequence->tracks)for(auto& bank:track.patterns){
            bank.scale=0;bank.last=barrel?47:31;bank.division=1;
            for(auto& step:bank.steps)step.on=false;
        }
        auto hit=[&](int hand,int at,int key,float velocity,float gate=.6f,float chance=1.f,int repeat=1){
            auto& step=sequence->tracks[hand].patterns[0].steps[at];
            step.on=true;step.pitch=48+key;step.velocity=velocity;step.gate=gate;step.chance=chance;step.ratchets=repeat;
        };
        if(barrel){
            // An original 12-beat exercise, with two simultaneous hands on the return.
            for(int at:{0,4,16,24,36,44})hit(0,at,0,at==0?.93f:at==24?.84f:.68f);
            hit(0,14,5,.45f,.28f);hit(0,31,5,.36f,.26f);hit(0,42,0,.56f);
            for(int at:{0,4,8,20,24,32,40,44})hit(1,at,at==8||at==40?7:2,at%12==0?.87f:.71f);
            hit(1,12,5,.58f,.29f);hit(1,18,4,.48f);hit(1,27,5,.41f,.26f);
            hit(1,28,4,.74f);hit(1,34,7,.46f);hit(1,38,5,.53f,.33f);
            hit(1,46,4,.57f,.45f,1,2);
        }else{
            for(int at:{0,10,16,22,26})hit(0,at,0,at%16==0?.92f:.72f);
            hit(0,7,5,.34f,.3f,.72f);hit(0,29,2,.47f);
            for(int at:{4,12,20,28})hit(1,at,at==20?2:4,at==12?.85f:.72f);
            hit(1,3,7,.30f,.3f);hit(1,6,5,.52f);hit(1,14,7,.41f,.4f,1,2);
            hit(1,19,5,.4f);hit(1,24,2,.61f);hit(1,31,7,.38f,.45f,.72f,2);
        }
        d.graph.nodes={{"sequence","seq.performance",{},sequence},{"head",barrel?"drum.pakhawaj":"drum.frame",{}},
                       {"voices","voice.mix",{{"voices",8},{"spread",.035f},{"level",.91f}}}};
        d.graph.connections={{{"sequence","all_notes"},{"voices","notes"}},{{"head","out"},{"voices","in"}}};
        d.graph.outputs={{"voices","out"}};
        d.panel={"walnut",{{"HAND / STRIKE",{{"head","position","Centre to edge"},{"head","hard","Stiffness"},{"head","pressure","Pressure"}}},
                            {"MEMBRANE / BODY",{{"head","tune","Tension / tune"},{"head","decay","Damping time"},{"head","area","Contact area"}}},
                            {"SYMPATHETIC RESPONSE",{{"head","couple","Coupling"},{"head","body_tune","Passive tune"},{"head","body_decay","Ring time"}}}}};
        if(!barrel){
            const auto library=juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile(
                "Audiopool/library/Organic.Loops.Frame.Drums.MULTiFORMAT/FRD_SOUNDS_&_FX/FRD_FRAME_DRUMS");
            for(int stroke=0;stroke<5;++stroke)for(int zone=0;zone<2;++zone)for(int v=0;v<3;++v){
                const int file=handdrum::frameFiles[stroke][zone][v];
                const auto wav=library.getChildFile("FRD_FrameDrums_"+juce::String(file).paddedLeft('0',2)+".wav");
                if(wav.existsAsFile())d.samples[handdrum::sampleKey("head",stroke*6+zone*3+v)]={wav.getFullPathName().toStdString(),{},{}};
            }
        }
        d.panel.sections.front().controls.push_back({"head","skin","Recorded skin"});
        d.panel.sections.push_back({"STROKES / SAMPLES",{{"head","","Stroke map"}}});
        return d;
    }
    if(which==27){
        RackDocument d;d.gain=gain;d.tempo=92;
        auto data=std::make_shared<PerformanceData>();
        for(auto& track:data->tracks){
            for(auto& bank:track.patterns){
                bank.scale=0;bank.last=31;
                for(auto& step:bank.steps)step.on=false;
            }
        }
        auto& hand=data->tracks[0];hand.name="Hand strokes";
        for(int t=1;t<4;++t)data->tracks[t].name="Track "+std::to_string(t+1);
        // Position CV alternates palms with fingers; the gate is hand contact time.
        struct Hit {int step,pitch;float velocity,gate,position;};
        for(const Hit h:std::initializer_list<Hit>{
            {0,46,.93f,.23f,-.52f},{3,46,.42f,.68f,.58f},{6,48,.73f,.38f,-.28f},
            {10,46,.81f,.86f,-.41f},{12,51,.54f,.28f,.68f},{15,48,.31f,.44f,.45f},
            {16,46,.94f,.20f,-.54f},{20,51,.51f,.72f,.66f},{22,48,.70f,.34f,-.20f},
            {26,46,.77f,.79f,-.37f},{29,51,.49f,.23f,.60f}}){
            auto& step=hand.patterns[0].steps[h.step];step.on=true;step.pitch=h.pitch;
            step.velocity=h.velocity;step.gate=h.gate;step.cv=h.position;
        }
        d.graph.nodes={{"hand","drum.skin_vessel",{{"body",.48f},{"position",.43f}}},
            {"voices","voice.mix",{{"voices",5},{"spread",.1f},{"level",.9f}}},
            {"sequence","seq.performance",{},data}};
        d.graph.connections={{{"hand","out"},{"voices","in"}},{{"sequence","t1_notes"},{"voices","notes"}}};
        d.graph.modulations={{{"sequence","t1_cv"},{"hand","position"},.54f}};
        d.graph.outputs={{"voices","out"}};
        d.panel={"walnut",{{"BODY",{{"hand","body","Frame to udu"},{"hand","position","Strike position"},{"hand","damp","Hand damping"}}},
            {"TOUCH",{{"hand","touch","Hardness"},{"hand","opening","Hole opening"},{"hand","lift","Hand lift"}}}}};
        return d;
    }
    if(which==26)return clayAndWater(gain);
    if(which==24 || which==25) {
        RackDocument d;
        d.gain=gain;
        if(which==24) {
            d.tempo=100;
            d.graph.nodes={
                {"body","analog.vco",{{"saw",0},{"triangle",1},{"level",.86f},{"drift",.05f},{"fm_depth",.42f}}},
                {"harmonic","osc.sine",{{"transpose",19.02f},{"level",.87f}}},
                {"impact","analog.env",{{"attack",.001f},{"decay",.105f},{"sustain",0},{"release",.09f},{"velocity",1}}},
                {"fm_index","utility.vca",{}},
                {"strike","modal.voice",{{"structure",.18f},{"brightness",.46f},{"decay",.19f}}},
                {"blend","utility.mix",{{"gain_a",.88f},{"gain_b",.30f}}},
                {"timbre","mod.lfo",{{"rate",.38f}}},
                {"amp_env","analog.env",{{"attack",.006f},{"decay",.48f},{"sustain",.085f},{"release",.31f},{"velocity",.72f}}},
                {"vca","utility.vca",{}},{"voices","voice.mix",{{"voices",6},{"level",.93f},{"spread",.19f}}},
                {"shimmer","fx.prism_tank",{{"sync",3},{"mix",.26f},{"echo",1},{"feedback",0},{"tank",0},
                    {"size",.49f},{"decay",.29f},{"diffusion",.43f},{"tone",.12f},{"shift",0},{"motion",.035f}}}};
            d.graph.connections={{{"harmonic","out"},{"fm_index","in"}},{{"impact","out"},{"fm_index","gain"}},
                {{"fm_index","out"},{"body","fm"}},{{"body","out"},{"blend","a"}},{{"strike","out"},{"blend","b"}},
                {{"blend","out"},{"vca","in"}}};
            d.graph.modulations={{{"timbre","out"},{"strike","brightness"},.22f},
                                 {{"timbre","out"},{"blend","gain_b"},.12f}};
            d.panel={"ivory",{{"MALLET",{{"body","fm_depth","Hardness"},{"blend","gain_b","Strike"},{"strike","structure","Material"},
                {"strike","brightness","Brightness"},{"timbre","rate","Colour rate"}}},
                {"DOTTED RETURN",{{"shimmer","sync","Division"},{"shimmer","mix","Echo mix"},{"shimmer","feedback","Repeats"}}}}};
        } else {
            d.tempo=80;
            d.graph.nodes={
                {"reed","analog.vco",{{"saw",.22f},{"pulse",.36f},{"triangle",.9f},{"pulse_width",.39f},
                    {"pwm_depth",.14f},{"drift",.18f},{"level",.64f}}},
                {"overtone","analog.vco",{{"transpose",12},{"fine",3.5f},{"saw",.21f},{"triangle",1},{"drift",.26f},{"level",.43f}}},
                {"rise","analog.env",{{"attack",1.45f},{"decay",2.8f},{"sustain",.77f},{"release",1.45f},{"velocity",.33f}}},
                {"gate","analog.dual_lpg",{{"a_control",.59f},{"a_damp",.36f},{"a_keys",.17f},
                    {"b_control",0},{"b_damp",.27f},{"b_keys",0}}},
                {"breath","mod.lfo",{{"rate",.16f}}},{"swell","mod.lfo",{{"rate",.093f}}},
                {"amp_env","analog.env",{{"attack",.16f},{"decay",1.1f},{"sustain",.79f},{"release",1.65f},{"velocity",.55f}}},
                {"vca","utility.vca",{}},{"voices","voice.mix",{{"voices",8},{"level",.73f},{"spread",.44f}}},
                {"shimmer","fx.prism_tank",{{"mix",.14f},{"predelay",37},{"size",.71f},{"decay",.59f},
                    {"echo",0},{"feedback",0},{"shift",0},{"tone",.13f},{"diffusion",.70f},{"motion",.08f}}}};
            d.graph.connections={{{"reed","out"},{"gate","a_in"}},{{"overtone","out"},{"gate","b_in"}},
                {{"rise","out"},{"gate","b_cv"}},{{"breath","out"},{"reed","pwm"}},{{"gate","sum"},{"vca","in"}}};
            d.graph.modulations={{{"swell","out"},{"gate","a_control"},.19f}};
            d.panel={"slate",{{"REED",{{"gate","a_control","Opening"},{"gate","a_damp","Damp"},{"reed","pwm_depth","Pulse motion"},
                {"breath","rate","Pulse rate"},{"swell","rate","Gate rate"}}},
                {"OCTAVE BLOOM",{{"overtone","level","Level"},{"rise","attack","Rise"},{"rise","release","Fade"},{"overtone","fine","Detune"}}}}};
        }
        d.graph.nodes.push_back({"sequence","seq.performance",{},prismPerformance(which==24)});
        d.graph.connections.push_back({{"sequence","all_notes"},{"voices","notes"}});
        d.graph.connections.push_back({{"amp_env","out"},{"vca","gain"}});
        d.graph.connections.push_back({{"vca","out"},{"voices","in"}});
        d.graph.connections.push_back({{"voices","out"},{"shimmer","in"}});
        d.graph.outputs={{"shimmer","out"}};
        d.panel.sections.push_back({"AMP ADSR",{{"amp_env","attack","Attack"},{"amp_env","decay","Decay"},
                                                {"amp_env","sustain","Sustain"},{"amp_env","release","Release"}}});
        if(which==25)d.panel.sections.push_back({"SPACE",{{"shimmer","mix","Mix"},{"shimmer","decay","Regeneration"},{"shimmer","freeze","Freeze"}}});
        return d;
    }
    if(which>=21 && which<=23) {
        RackDocument d;
        d.gain=gain;
        const PanelSection ampEnvelope{"AMP ADSR",{{"amp_env","attack","Attack"},{"amp_env","decay","Decay"},
                                                   {"amp_env","sustain","Sustain"},{"amp_env","release","Release"}}};
        if(which==21) {
            d.graph.nodes={{"reed","analog.vco",{{"level",.9f}}},{"sub","osc.sine",{{"transpose",-12},{"level",.5f}}},
                {"sweep","analog.env",{{"attack",.002f},{"decay",.17f},{"sustain",0},{"release",.12f},{"velocity",.8f}}},
                {"filter","analog.filter",{{"cutoff_hz",380},{"resonance",.8f},{"env_octaves",3.2f},{"drive",.36f}}},
                {"amp_env","analog.env",{{"attack",.003f},{"decay",.24f},{"sustain",.7f},{"release",.14f},{"velocity",0}}},
                {"vca","utility.vca",{}},
                {"gate","analog.dual_lpg",{{"a_control",.16f},{"a_damp",.23f},{"b_damp",.65f},{"b_keys",.75f}}},
                {"voices","voice.mix",{{"voices",1},{"level",1},{"spread",0}}}};
            d.graph.connections={{{"reed","out"},{"filter","in"}},{{"sweep","out"},{"filter","mod"}},
                {{"sub","out"},{"filter","fm"}},{{"filter","out"},{"gate","a_in"}},{{"sub","out"},{"gate","b_in"}},{{"gate","sum"},{"vca","in"}},
                {{"amp_env","out"},{"vca","gain"}},{{"vca","out"},{"voices","in"}}};
            d.graph.outputs={{"voices","out"}};
            d.panel={"graphite",{{"REED",{{"filter","cutoff_hz","Cutoff"},{"filter","resonance","Resonance"},{"sweep","decay","Sweep decay"},{"filter","env_octaves","Sweep depth"},{"filter","fm_depth","FM depth"}}}}};
            d.panel.sections.push_back(ampEnvelope);
            for(const std::string ch : {"a","b"})
                d.panel.sections.push_back({ch=="a"?"GATE A / REED":"GATE B / SUB",
                    {{"gate",ch+"_control","Open"},{"gate",ch+"_damp","Damp"},{"gate",ch+"_keys","Key strike"}}});
            return d;
        }
        if(which==22) {
            d.tempo=108;
            d.graph.nodes={{"glass","modal.voice",{{"transpose",12},{"structure",.64f},{"brightness",.74f},{"decay",.29f}}},
                           {"amp_env","analog.env",{{"attack",.001f},{"decay",.35f},{"sustain",.85f},{"release",.65f},{"velocity",0}}},
                           {"vca","utility.vca",{}},
                           {"voices","voice.mix",{{"voices",6},{"level",1},{"spread",.3f}}},
                           {"delay","fx.dual_loop",{{"a_mix",.49f},{"b_mix",.53f},{"b_feedback",.58f}}}};
            d.graph.connections={{{"glass","out"},{"vca","in"}},{{"amp_env","out"},{"vca","gain"}},
                                 {{"vca","out"},{"voices","in"}},{{"voices","out"},{"delay","in"}}};
            d.panel={"ivory",{{"STRUCK GLASS",{{"glass","structure","Material"},{"glass","brightness","Brightness"},{"glass","decay","Ring"}}}}};
        } else {
            d.graph=padPatch(0);
            d.graph.nodes.push_back({"delay","fx.dual_loop",{{"a_time",5},{"b_time",6},{"a_mix",.21f},{"b_mix",.26f}}});
            d.graph.connections.push_back({{"reverb","out"},{"delay","in"}});
            d.panel={"slate",{{"STRINGS",{{"vco2","fine","Detune"},{"filter_env","attack","Filter rise"},{"filter","fm_depth","FM depth"},
                {"chorus","mix","Chorus"},{"reverb","mix","Reverb"}}}}};
        }
        d.panel.sections.push_back(ampEnvelope);
        d.graph.outputs={{"delay","out"}};
        for(const std::string ch : {"a","b"})
            d.panel.sections.push_back({ch=="a"?"LOOP A / LEFT":"LOOP B / RIGHT",{{"delay",ch+"_time","Division"},
                {"delay",ch+"_feed","Record feed"},{"delay",ch+"_feedback","Feedback"},{"delay",ch+"_mix","Mix"},
                {"delay",ch+"_hold","Hold"},{"delay",ch+"_reverse","Reverse"}}});
        return d;
    }
    if(which==17){auto d=starterDocument(11,gain);d.tempo=108;for(auto& n:d.graph.nodes)if(n.id=="sequence"){n.type="seq.probability";n.parameters={{"octave",4},{"density",.9f},{"swing",.12f}};n.performance.reset();}
        for(auto& m:d.graph.modulations)if(m.source.node=="sequence"){m.source.port="pitch";m.amount*=.4f;}return d;}
    if(which==18){auto d=starterDocument(13,gain);d.tempo=116;for(auto& n:d.graph.nodes)if(n.id=="sequence"){n.type="seq.orbit";n.parameters={{"ring2_drift",1},{"ring4_drift",-1}};n.performance.reset();}
        d.graph.connections.erase(std::remove_if(d.graph.connections.begin(),d.graph.connections.end(),[](const Connection& c){return c.source.node=="sequence"&&c.source.port=="t1_bend";}),d.graph.connections.end());
        for(auto& c:d.graph.connections)if(c.source.node=="sequence")c.source.port="r"+c.source.port.substr(1);
        for(auto& m:d.graph.modulations)if(m.source.node=="sequence")m.source.port="r"+m.source.port.substr(1,1)+"_accent";return d;}

    if(which==15||which==16||which==19||which==20){RackDocument d;d.gain=gain;d.graph=padPatch(which<19?which-15:which-17);return d;}
    if(which==13||which==14){
        auto d=starterDocument(11,gain);d.tempo=which==13?104:118;
        auto data=std::make_shared<PerformanceData>(defaultPerformance());
        if(which==14){data->seed=8107;for(auto& track:data->tracks)for(auto& p:track.patterns){p.traversal=3;p.root=2;p.swing=.12f;}data->tracks[2].name="Chimes";}
        for(auto& p:data->tracks[3].patterns)for(auto& s:p.steps)s.pitch=48;
        d.graph.nodes={{"sequence","seq.performance",{},data},{"bass","osc.variable",{{"shape",.3f},{"level",.28f}}},
            {"bass_env","spectral.adsr",{{"attack",.003f},{"decay",.19f},{"sustain",.35f},{"release",.2f}}},
            {"bass_filter","mutable.lowpass",{{"cutoff_hz",900},{"resonance",1.8f},{"env_octaves",2}}},{"bass_vca","utility.vca",{}},
            {"spectral","spectral.engine",{}},{"glass","modal.voice",{{"structure",.45f},{"brightness",.45f},{"decay",.35f}}},
            {"drum","drum.analog",{{"decay",.2f},{"attack_fm",.22f}}},
            {"rhythm_mix","utility.mix",{{"gain_a",.5f},{"gain_b",.35f}}},{"voice_mix","utility.mix",{{"gain_a",.7f},{"gain_b",.5f}}},
            {"pair","utility.stereo",{}},{"output","utility.stereo_mix",{{"gain_a",.7f},{"gain_b",.6f}}}};
        d.graph.connections={{{"sequence","t1_notes"},{"bass","notes"}},{{"sequence","t1_notes"},{"bass_env","notes"}},{{"sequence","t1_bend"},{"bass","bend"}},
            {{"bass","out"},{"bass_filter","in"}},{{"bass_env","out"},{"bass_filter","mod"}},{{"bass_filter","out"},{"bass_vca","in"}},{{"bass_env","out"},{"bass_vca","gain"}},
            {{"sequence","t2_notes"},{"spectral","notes"}},{{"sequence","t3_notes"},{"glass","notes"}},{{"sequence","t4_notes"},{"drum","notes"}},
            {{"glass","out"},{"rhythm_mix","a"}},{{"drum","out"},{"rhythm_mix","b"}},{{"bass_vca","out"},{"voice_mix","a"}},{{"rhythm_mix","out"},{"voice_mix","b"}},
            {{"voice_mix","out"},{"pair","left"}},{{"voice_mix","out"},{"pair","right"}},{{"pair","out"},{"output","a"}},{{"spectral","out"},{"output","b"}}};
        d.graph.modulations={{{"sequence","t1_cv"},{"bass_filter","cutoff_hz"},.08f},{{"sequence","t2_cv"},{"spectral","osc1_filter_cutoff"},.09f},{{"sequence","t3_cv"},{"glass","brightness"},.15f},{{"sequence","t4_cv"},{"drum","tone"},.12f}};
        d.graph.outputs={{"output","out"}};return d;
    }
    if(which==11||which==12){
        RackDocument d;d.gain=gain;d.tempo=which==11?96:112;
        auto sound=spectralDemoPatch();sound.name=which==11?"Motion / Night current":"Motion / Glass tide";
        sound.mainVolumeDb=-12;sound.osc[0].unisonVoices=2;sound.osc[0].route1=1;sound.osc[0].filter.cutoffHz=which==11?950:2200;
        sound.ampEnv[0].attack=.003f;sound.ampEnv[0].decay=.24f;sound.ampEnv[0].sustain=.18f;sound.ampEnv[0].release=.28f;
        sound.mainEnv.release=.3f;
        sound.fx[0]={"delay_stereo",true,2,{{"wet",.32f},{"time_l_ms",float(45000/d.tempo)},{"time_r_ms",float(60000/d.tempo)},{"feedback",.42f},{"highpass_hz",180},{"lowpass_hz",5200},{"cross",1}}};
        sound.fx[1]={"reverb",true,0,{{"wet",.24f},{"time_s",4.8f},{"damping",.4f}}};
        if(which==12){sound.osc[0].waveMix=.85f;sound.osc[0].unisonDetune=4;}
        d.spectral["spectral"]=spectralPreset(sound);
        NodeSpec sequence{"sequence","seq.pattern",{{"length",32},{"pitch_length",which==11?7.f:11.f},{"velocity_length",5},{"cv1_length",11},{"cv2_length",7},{"scale",2},{"gate",.68f},{"swing",.08f},{"cv_slew",.035f},{"seed",713},{"keyboard_transpose",1}}};
        constexpr int notes[]={48,55,60,58,51,63,55,67,60,58,51};
        for(int i=0;i<64;++i){
            sequence.parameters.push_back({patternKey(i,Pitch),float(notes[i%11]+(which==12?12:0))});
            sequence.parameters.push_back({patternKey(i,Velocity),i%4==0?1.f:.65f});
            sequence.parameters.push_back({patternKey(i,On),i%8==6?0.f:1.f});
            sequence.parameters.push_back({patternKey(i,Chance),i%4==3?.72f:1.f});
            sequence.parameters.push_back({patternKey(i,Ratchet),i%16==15?3.f:1.f});
            sequence.parameters.push_back({patternKey(i,Condition),i%16==14?8.f:0.f});
            sequence.parameters.push_back({patternKey(i,CV1),float(std::sin(i*1.7)*.65)});
            sequence.parameters.push_back({patternKey(i,CV2),float(std::cos(i*.77)*.7)});
        }
        d.graph.nodes={std::move(sequence),{"spectral","spectral.engine",{}}};
        d.graph.connections={{{"sequence","notes"},{"spectral","notes"}}};d.graph.outputs={{"spectral","out"}};
        d.graph.modulations={{{"sequence","cv1"},{"spectral","osc1_filter_cutoff"},.10f},{{"sequence","cv2"},{"spectral","osc1_wave_mix"},.18f}};
        return d;
    }
    if(which>=8&&which<=10)return {sequencerPatch(which-8),gain};
    RackDocument d{rackPreset(which),gain,{}};
    if(which==4||which==5)d.samples["source"]={"builtin:click","builtin-click-v1",{}};
    if(which>=6){
        d.graph.nodes={{"spectral","spectral.engine",{}}};d.graph.connections.clear();d.graph.outputs={{"spectral","out"}};
        d.spectral["spectral"]=spectralPreset(spectralDemoPatch());
        if(which==6){d.graph.nodes.push_back({"lfo","mod.lfo",{{"rate",.3f}}});d.graph.modulations={{{"lfo","out"},{"spectral","osc1_filter_cutoff"},.16f}};}
        else {d.graph.nodes.push_back({"mono","utility.downmix",{}});d.graph.nodes.push_back({"resonator","modal.resonator",{{"input_gain",.3f}}});
            d.graph.connections={{{"spectral","out"},{"mono","in"}},{{"mono","out"},{"resonator","in"}}};d.graph.outputs={{"resonator","out"}};
            d.graph.modulations={{{"spectral","lfo1"},{"resonator","brightness"},.25f}};
        }
    }
    return d;
}
// A factory starter with its browser metadata, preferred view and curated panel.
inline RackDocument factoryDocument(int which,float gain) {
    auto d=starterDocument(which,gain);
    if(const auto* f=factoryPreset(which)){d.info=f->info;d.view=f->view;}
    if(which==15||which==16||which==19||which==20)d.panel=padPanel(which<19?which-15:which-17);
    return d;
}
// Instrument starters provide a new sound graph. Carry the edited note generator
// into that graph when requested. Sequencer starters supply their own patterns.
// Each factory sound brings its own level, as a saved user preset does: its trim applies to the
// default document gain, not to the previous sound's gain, so browsing cannot compound the trims
// (request 165: Bowed resonance x3 then Halo into Cumulus x1.3 played at x3.9).
inline bool hasClockedPattern(const RackDocument& patch) {
    return std::any_of(patch.graph.nodes.begin(), patch.graph.nodes.end(), [](const NodeSpec& node) {
        return node.type.rfind("seq.", 0) == 0 || node.type == "drum.machine";
    });
}
inline RackDocument withCurrentSequence(const RackDocument& current, RackDocument next, bool keepSequence, bool keepPatchTempo=false) {
    auto isSequence = [](const NodeSpec& n) { return n.type.rfind("seq.", 0) == 0; };
    // Optidrummer (request 231) carries its own sequencer, so its patches load as saved.
    if (!keepSequence || hasClockedPattern(next))
        return next;
    const auto& nodes = current.graph.nodes;
    auto seq = std::find_if(nodes.begin(), nodes.end(), isSequence);
    if (seq == nodes.end()) return next;
    if (std::any_of(std::next(seq), nodes.end(), isSequence))
        throw std::invalid_argument("Multiple sequencers in this rack. Save it and turn off Keep sequence to load a starter.");
    if (std::any_of(next.graph.nodes.begin(), next.graph.nodes.end(), [&](const NodeSpec& n){ return n.id == seq->id; }))
        throw std::invalid_argument("Sequencer ID conflicts with this starter. Current rack kept.");

    const bool polyphonic = std::any_of(next.graph.nodes.begin(), next.graph.nodes.end(),
        [](const NodeSpec& n){ return n.type == "voice.mix"; });
    const auto registry = moduleRegistry();
    const bool usedAllNotes=std::any_of(current.graph.connections.begin(),current.graph.connections.end(),
        [&](const Connection& c){return c.source.node==seq->id && c.source.port=="all_notes";});
    const auto port = usedAllNotes || seq->type == "seq.orbit" ? "all_notes" :
                      seq->type == "seq.performance" ? "t1_notes" : "notes";
    for (const auto& node : next.graph.nodes) {
        if (polyphonic && node.type != "voice.mix") continue;
        const auto type = std::find_if(registry.begin(), registry.end(),
            [&](const ModuleType& t){ return t.id == node.type; });
        if (type != registry.end() && std::any_of(type->inputs.begin(), type->inputs.end(),
            [](const Port& p){ return p.type == SignalType::Event && p.id == "notes"; }))
            setRackConnection(next.graph, {node.id, "notes"}, {seq->id, port});
    }
    next.graph.nodes.insert(next.graph.nodes.begin(), *seq);
    if(current.routingDice.count(seq->id))next.routingDice.insert(seq->id);
    if(auto it=current.diceRanges.find(seq->id);it!=current.diceRanges.end())next.diceRanges.emplace(*it);
    if(!keepPatchTempo && !next.usePatchTempo)next.tempo = current.tempo;
    return next;
}
inline RackDocument chooseStarter(const RackDocument& current,int index,bool keepSequence){
    return withCurrentSequence(current,factoryDocument(index,RackDocument{}.gain),keepSequence);
}
inline const NodeSpec* sampleOwner(const GraphSpec& graph,const std::string& key){
    for(const auto& n:graph.nodes){
        if((n.type=="sample.player"||n.type=="sample.grain")&&key==n.id)return &n;
        if(n.type=="drum.machine" && key.rfind(n.id+"__drum_",0)==0)
            for(int slot=0;slot<drumLanes*8;++slot)
                if(key==drumStrokeKey(n.id,slot/8,(slot/2)%4,slot%2))return &n;
        if(handdrum::isHandDrum(n.type)&&key.rfind(n.id+"__skin_",0)==0)
            for(int i=0;i<30;++i)if(key==handdrum::sampleKey(n.id,i))return &n;
    }
    return nullptr;
}
inline void pruneSampleReferences(RackDocument& d) {
    for(auto it=d.routingDice.begin();it!=d.routingDice.end();){
        if(std::none_of(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const auto& n){return n.id==*it;}))it=d.routingDice.erase(it);
        else ++it;
    }
    for(auto it=d.diceRanges.begin();it!=d.diceRanges.end();){
        if(std::none_of(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const auto& n){return n.id==it->first;}))it=d.diceRanges.erase(it);
        else ++it;
    }
    for(auto it=d.samples.begin();it!=d.samples.end();){
        if(!sampleOwner(d.graph,it->first))it=d.samples.erase(it);
        else ++it;
    }
    for(auto it=d.spectral.begin();it!=d.spectral.end();){
        if(std::none_of(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==it->first&&n.type=="spectral.engine";}))it=d.spectral.erase(it);else ++it;
    }
    for(auto& n:d.graph.nodes)if(n.type=="spectral.engine"){
        auto& preset=d.spectral[n.id];if(!preset)preset=spectralPreset(partials::defaultPatch());
        const auto values=partials::liveValues(preset->patch);const auto& specs=panel(n.type).parameters;
        for(size_t i=0;i<values.size();++i)if(std::none_of(n.parameters.begin(),n.parameters.end(),[&](const auto& p){return p.first==specs[i].id;}))
            n.parameters.push_back({specs[i].id,std::clamp(values[i],specs[i].minimum,specs[i].maximum)});
    }
}
// "vco1" -> "VCO 1", "filter_env" -> "FILTER ENV".
inline std::string panelTitle(const std::string& id) {
    std::string t;
    for(size_t i=0;i<id.size();++i){const unsigned char c=static_cast<unsigned char>(id[i]);
        if(c=='_'||c=='-'||c=='.'){t+=' ';continue;}
        if(std::isdigit(c)&&i>0&&std::isalpha(static_cast<unsigned char>(id[i-1])))t+=' ';
        t+=char(std::toupper(c));}
    return t;
}
inline const Parameter* findParameter(const std::string& type,const std::string& id) {
    for(const auto& p:panel(type).parameters)if(p.id==id)return &p;return nullptr;
}
inline bool panelControlValid(const RackDocument& d,const PanelControl& c) {
    const auto n=std::find_if(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& x){return x.id==c.node;});
    if(n==d.graph.nodes.end())return false;
    return c.parameter.empty()?(isSequencerModule(n->type)||handdrum::isHandDrum(n->type)||n->type=="drum.machine"):findParameter(n->type,c.parameter)!=nullptr;
}
// Patches without a curated layout: one section per module in rack order.
inline PanelLayout autoPanel(const RackDocument& d) {
    PanelLayout l{"graphite",{}};
    for(const auto& n:d.graph.nodes){
        PanelSection s{panelTitle(n.id),{}};
        if(isSequencerModule(n.type))s.controls.push_back({n.id,"",""});
        else if(n.type=="drum.machine"){   // request 231: the editor, what plays, fill and level
            s.controls.push_back({n.id,"",""});
            for(const char* p:{"part","fill","level"})s.controls.push_back({n.id,p,""});
        }
        else if(n.type=="spectral.engine"){
            for(const char* p:{"main_volume","osc1_wave_mix","osc1_filter_cutoff","osc1_filter_resonance","osc1_filter_envelope","lfo1_rate"})s.controls.push_back({n.id,p,""});
        } else for(const auto& p:panel(n.type).parameters){
            PanelControl c{n.id,p.id,""};
            if(n.type=="utility.mix"||n.type=="utility.stereo_mix"){const std::string port=p.id=="gain_a"?"a":"b";
                for(const auto& link:d.graph.connections)if(link.destination.node==n.id&&link.destination.port==port)c.label=panelTitle(link.source.node);}
            s.controls.push_back(std::move(c));
        }
        if(!s.controls.empty())l.sections.push_back(std::move(s));
    }
    return l;
}
inline const PanelLayout& effectivePanel(const RackDocument& d,PanelLayout& scratch) {
    if(!d.panel.sections.empty())return d.panel;scratch=autoPanel(d);return scratch;
}
// Rows keep only existing modules; new modules join the last row.
inline void pruneRows(RackDocument& d) {
    if(d.rows.empty())return;std::set<std::string> placed;
    for(auto& row:d.rows)row.erase(std::remove_if(row.begin(),row.end(),[&](const std::string& id){
        return placed.count(id)||std::none_of(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id;})||!placed.insert(id).second;}),row.end());
    d.rows.erase(std::remove_if(d.rows.begin(),d.rows.end(),[](const auto& row){return row.empty();}),d.rows.end());
    for(const auto& n:d.graph.nodes)if(!placed.count(n.id)){if(d.rows.empty())d.rows.emplace_back();d.rows.back().push_back(n.id);}
}
// Module replacement or removal can orphan curated controls; drop them.
inline void prunePanel(RackDocument& d) {
    for(auto& s:d.panel.sections)s.controls.erase(std::remove_if(s.controls.begin(),s.controls.end(),[&](const PanelControl& c){return !panelControlValid(d,c);}),s.controls.end());
    d.panel.sections.erase(std::remove_if(d.panel.sections.begin(),d.panel.sections.end(),[](const PanelSection& s){return s.controls.empty();}),d.panel.sections.end());
}
inline SampleBank sampleBank(const RackDocument& d) {
    SampleBank b;for(const auto& s:d.samples)if(s.second.data)b[s.first]=s.second.data;return b;
}
inline bool needsSamples(const RackDocument& d) {
    auto plan=compileGraph(d.graph,moduleRegistry());
    for(auto i:plan.nodes){
        const auto& node=d.graph.nodes[i];if(node.type=="spectral.engine")return true;
        for(const auto& [key,ref]:d.samples)if(!ref.data&&sampleOwner(d.graph,key)==&node)return true;
    }
    return false;
}
inline bool bundledDrumPath(const juce::String& path){
    const auto name=path.fromFirstOccurrenceOf("builtin:drum/",false,false);
    return path.startsWith("builtin:drum/") && name.endsWithIgnoreCase(".wav") &&
           name.length()>4 && !name.containsAnyOf("/\\\\:") && !name.startsWithChar('.');
}
inline void prepareSamples(RackDocument& d,const CancelSample& cancelled={}) {
    validateRack(d.graph);const auto plan=compileGraph(d.graph,moduleRegistry());
    std::set<std::string> active;for(auto i:plan.nodes)active.insert(d.graph.nodes[i].id);
    for(auto& s:d.spectral)if(!active.count(s.first)&&s.second)s.second=spectralPreset(s.second->patch);
    std::map<std::string,SamplePtr> loaded;std::set<const SampleData*> counted;size_t bytes=0;
    for(auto& s:d.samples){auto& ref=s.second;
        if(cancelled&&cancelled())throw std::runtime_error("Sample load cancelled");
        const auto* owner=sampleOwner(d.graph,s.first);
        if(!owner||!active.count(owner->id)){ref.data.reset();continue;}
        if(!ref.data&&handdrum::isHandDrum(owner->type)&&!juce::File(ref.path).existsAsFile())continue;
        if(!ref.data){
            auto it=loaded.find(ref.path);
            if(it!=loaded.end())ref.data=it->second;
            else if(ref.path=="builtin:click")ref.data=demoSample();
            else if(ref.path=="builtin:vowels")ref.data=vowelSample();
            else {
                auto path=ref.path;
                if(bundledDrumPath(path)){
                    auto name=juce::String(path).fromFirstOccurrenceOf("builtin:drum/",false,false);
                    path=drumRecordingPath(name.toStdString());
                    if(path.empty())throw std::runtime_error("Missing bundled Optidrummer recording: "+name.toStdString());
                }
                ref.data=loadWave(path,cancelled);
            }
            loaded[ref.path]=ref.data;
        }
        if(!ref.fingerprint.empty()&&ref.fingerprint!=ref.data->fingerprint)throw std::runtime_error("Sample file changed: "+ref.path+". Load WAV again to use the new audio.");
        ref.fingerprint=ref.data->fingerprint;
        if(counted.insert(ref.data.get()).second)bytes+=(ref.data->mono.size()+ref.data->left.size()+ref.data->right.size())*sizeof(float);
        if(bytes>maximumBankBytes)throw std::runtime_error("Active samples exceed 128 MiB");
    }
}
inline float number(const juce::var& v) {
    if((!v.isDouble()&&!v.isInt())||!std::isfinite(double(v)))throw std::invalid_argument("Expected a finite number");
    return float(double(v));
}
inline std::string identifier(const juce::var& v) {
    if(!v.isString()||v.toString().isEmpty()||v.toString().length()>128)throw std::invalid_argument("Invalid module/port identity");
    return v.toString().toStdString();
}
inline juce::var endpointJSON(const Endpoint& e) {
    auto* v=new juce::DynamicObject;v->setProperty("node",juce::String(e.node));v->setProperty("port",juce::String(e.port));return v;
}
inline Endpoint readEndpoint(const juce::var& v) {
    if(!v.isObject())throw std::invalid_argument("Invalid endpoint");
    return {identifier(v["node"]),identifier(v["port"])};
}
inline juce::var rackJSON(const RackDocument& document) {
    auto* root=new juce::DynamicObject;root->setProperty("format","optisynth.rack");root->setProperty("version",6);root->setProperty("gain",document.gain);root->setProperty("tempo",document.tempo);
    if(document.usePatchTempo)root->setProperty("usePatchTempo",true);
    auto* assets=new juce::DynamicObject;
    for(const auto& s:document.samples){auto* ref=new juce::DynamicObject;ref->setProperty("path",juce::String(s.second.path));ref->setProperty("fingerprint",juce::String(s.second.fingerprint));assets->setProperty(juce::Identifier(s.first),juce::var(ref));}
    root->setProperty("samples",juce::var(assets));
    auto* engines=new juce::DynamicObject;
    for(const auto& s:document.spectral)if(s.second)engines->setProperty(juce::Identifier(s.first),juce::String(partials::patchText(s.second->patch)));
    root->setProperty("spectral",juce::var(engines));
    juce::Array<juce::var> modulation;
    for(const auto& m:document.graph.modulations){auto* row=new juce::DynamicObject;row->setProperty("from",endpointJSON(m.source));row->setProperty("to",endpointJSON(m.destination));row->setProperty("amount",m.amount);if(m.bypassed)row->setProperty("bypassed",true);modulation.add(row);}
    root->setProperty("modulations",modulation);
    juce::Array<juce::var> nodes,links,outputs;
    for(const auto& n:document.graph.nodes) {
        auto* node=new juce::DynamicObject;node->setProperty("id",juce::String(n.id));node->setProperty("type",juce::String(n.type));
        auto* params=new juce::DynamicObject;for(const auto& p:n.parameters)params->setProperty(juce::Identifier(juce::String(p.first)),p.second);
        if(document.routingDice.count(n.id))node->setProperty("routingDie",true);
        if(auto it=document.diceRanges.find(n.id);it!=document.diceRanges.end()){
            const auto& r=it->second;
            auto* range=new juce::DynamicObject;
            range->setProperty("amountMin",r.amountMin);range->setProperty("amountMax",r.amountMax);
            range->setProperty("countMin",r.countMin);range->setProperty("countMax",r.countMax);
            node->setProperty("diceRange",juce::var(range));
        }
        if(isAudioMixer(n.type) && n.inputTrims!=std::array<float,2>{1,1}){
            juce::Array<juce::var> trims;for(float trim:n.inputTrims)trims.add(trim);
            node->setProperty("inputTrims",trims);
        }
        if(n.bypassed)node->setProperty("bypassed",true);
        node->setProperty("parameters",juce::var(params));
        if(n.type=="seq.performance")node->setProperty("performance",performanceJSON(n.performance?*n.performance:defaultPerformance()));
        if(n.type=="drum.machine"&&n.drum)node->setProperty("drum",juce::String(drum::arrangementText(*n.drum)));
        nodes.add(node);
    }
    for(const auto& c:document.graph.connections){auto* link=new juce::DynamicObject;link->setProperty("from",endpointJSON(c.source));link->setProperty("to",endpointJSON(c.destination));links.add(link);}
    for(const auto& e:document.graph.outputs){
        auto endpoint=endpointJSON(e);
        if(e.trim!=1.f)endpoint.getDynamicObject()->setProperty("trim",e.trim);
        outputs.add(endpoint);
    }
    root->setProperty("nodes",nodes);root->setProperty("connections",links);root->setProperty("outputs",outputs);
    auto* info=new juce::DynamicObject;info->setProperty("name",juce::String(document.info.name));info->setProperty("category",juce::String(document.info.category));
    info->setProperty("description",juce::String(document.info.description));
    juce::Array<juce::var> tags;for(const auto& t:document.info.tags)tags.add(juce::String(t));info->setProperty("tags",tags);
    root->setProperty("info",juce::var(info));root->setProperty("view",juce::String(document.view));
    auto* layout=new juce::DynamicObject;layout->setProperty("style",juce::String(document.panel.style));juce::Array<juce::var> sections;
    for(const auto& section:document.panel.sections){auto* row=new juce::DynamicObject;row->setProperty("title",juce::String(section.title));juce::Array<juce::var> controls;
        for(const auto& c:section.controls){auto* control=new juce::DynamicObject;control->setProperty("node",juce::String(c.node));control->setProperty("parameter",juce::String(c.parameter));control->setProperty("label",juce::String(c.label));controls.add(control);}
        row->setProperty("controls",controls);sections.add(row);}
    layout->setProperty("sections",sections);root->setProperty("panel",juce::var(layout));
    auto* rack=new juce::DynamicObject;juce::Array<juce::var> rows;
    for(const auto& row:document.rows){juce::Array<juce::var> ids;for(const auto& id:row)ids.add(juce::String(id));rows.add(ids);}
    rack->setProperty("rows",rows);
    if(!document.rollLocks.empty()){juce::Array<juce::var> locks;for(const auto& l:document.rollLocks)locks.add(juce::String(l));rack->setProperty("rollLocks",locks);}
    root->setProperty("rack",juce::var(rack));return root;
}
inline std::string boundedText(const juce::var& v,int maximum,const char* what) {
    if(v.isVoid())return {};
    if(!v.isString()||v.toString().length()>maximum)throw std::invalid_argument(std::string("Invalid ")+what);
    return v.toString().toStdString();
}
// Version 6: browser metadata, preferred view, synth-panel layout. All optional.
inline void readPresetFields(const juce::var& value,RackDocument& d) {
    const auto& info=value["info"];
    if(!info.isVoid()){
        if(!info.isObject())throw std::invalid_argument("Invalid preset info");
        d.info.name=boundedText(info["name"],80,"preset name");d.info.category=boundedText(info["category"],32,"preset category");
        d.info.description=boundedText(info["description"],2000,"preset description");
        if(!info["tags"].isVoid()){auto* tags=info["tags"].getArray();if(!tags||tags->size()>16)throw std::invalid_argument("Invalid preset tags");
            for(const auto& t:*tags){const auto tag=normaliseTag(boundedText(t,32,"preset tag"));if(tag.empty())throw std::invalid_argument("Empty preset tag");
                if(std::find(d.info.tags.begin(),d.info.tags.end(),tag)==d.info.tags.end())d.info.tags.push_back(tag);}}
    }
    d.view=boundedText(value["view"],16,"view");
    if(!d.view.empty()&&d.view!="panel"&&d.view!="modular")throw std::invalid_argument("Unknown view");
    const auto& layout=value["panel"];
    if(!layout.isVoid()){
        if(!layout.isObject())throw std::invalid_argument("Invalid panel layout");
        d.panel.style=boundedText(layout["style"],16,"panel style");
        if(!d.panel.style.empty()&&std::find(panelStyles().begin(),panelStyles().end(),d.panel.style)==panelStyles().end())throw std::invalid_argument("Unknown panel style");
        auto* sections=layout["sections"].getArray();if(!sections||sections->size()>24)throw std::invalid_argument("Invalid panel sections");
        for(const auto& v:*sections){
            auto* controls=v["controls"].getArray();if(!v.isObject()||!controls||controls->size()>48)throw std::invalid_argument("Invalid panel section");
            PanelSection section{boundedText(v["title"],40,"panel title"),{}};
            for(const auto& c:*controls){if(!c.isObject())throw std::invalid_argument("Invalid panel control");
                section.controls.push_back({identifier(c["node"]),boundedText(c["parameter"],128,"panel parameter"),boundedText(c["label"],40,"panel label")});}
            d.panel.sections.push_back(std::move(section));
        }
    }
    const auto& rack=value["rack"];
    if(!rack.isVoid()){
        auto* rows=rack["rows"].getArray();if(!rack.isObject()||!rows||rows->size()>kMaximumNodes)throw std::invalid_argument("Invalid rack rows");
        for(const auto& row:*rows){auto* ids=row.getArray();if(!ids||ids->size()>kMaximumNodes)throw std::invalid_argument("Invalid rack row");
            std::vector<std::string> list;for(const auto& id:*ids)list.push_back(identifier(id));d.rows.push_back(std::move(list));}
        if(const auto& locks=rack["rollLocks"];!locks.isVoid()){
            auto* list=locks.getArray();if(!list||list->size()>kMaximumNodes*8)throw std::invalid_argument("Invalid roll locks");
            for(const auto& l:*list){const auto text=boundedText(l,200,"roll lock");if(text.empty())throw std::invalid_argument("Empty roll lock");d.rollLocks.insert(text);}
        }
    }
}
inline RackDocument readRack(const juce::var& value) {
    if(!value.isObject()||!value["version"].isInt()||int(value["version"])<1||int(value["version"])>6)throw std::invalid_argument("Unsupported patch version");
    RackDocument d;d.gain=number(value["gain"]);
    if(int(value["version"])>=4){d.tempo=number(value["tempo"]);if(d.tempo<20||d.tempo>300)throw std::invalid_argument("Tempo outside range");}
    if(value.hasProperty("usePatchTempo")){
        if(!value["usePatchTempo"].isBool())throw std::invalid_argument("Invalid patch tempo source");
        d.usePatchTempo=bool(value["usePatchTempo"]);
    }
    if(d.gain<0||d.gain>1)throw std::invalid_argument("Output gain outside range");
    if(value["format"].toString()=="optisynth.instrument") {
        if(int(value["version"])!=1)throw std::invalid_argument("Unsupported legacy patch version");
        auto source=identifier(value["source"]),env=identifier(value["envelope"]),filter=identifier(value["filter"]);
        if(panel(source).family!="source"||panel(env).family!="envelope"||panel(filter).family!="filter")throw std::invalid_argument("Invalid legacy module family");
        if(!value["amplitudeEnvelope"].isBool()||!value["filterEnvelope"].isBool())throw std::invalid_argument("Invalid legacy routing");
        d.graph=instrumentPatch(source,env,filter,bool(value["amplitudeEnvelope"]),bool(value["filterEnvelope"])&&filter!="filter.bypass");
        auto* parameters=value["parameters"].getDynamicObject();if(!parameters)throw std::invalid_argument("Missing legacy parameters");
        for(const auto& entry:parameters->getProperties()) {
            const auto type=entry.name.toString().toStdString();const auto& specs=panel(type).parameters;
            auto* vals=entry.value.getDynamicObject();if(!vals)throw std::invalid_argument("Invalid legacy parameters");
            for(const auto& p:vals->getProperties()) {
                const auto id=p.name.toString().toStdString();float f=number(p.value);
                auto spec=std::find_if(specs.begin(),specs.end(),[&](const Parameter& s){return s.id==id;});
                if(spec==specs.end()||f<spec->minimum||f>spec->maximum)throw std::invalid_argument("Invalid legacy parameter value");
                for(auto& node:d.graph.nodes)if(node.type==type)node.parameters.push_back({id,f});
            }
        }
    } else if(value["format"].toString()=="optisynth.rack") {
        auto* nodes=value["nodes"].getArray();auto* links=value["connections"].getArray();auto* outputs=value["outputs"].getArray();
        if(!nodes||!links||!outputs||nodes->size()>kMaximumNodes||links->size()>kMaximumConnections||outputs->size()>kMaximumPorts)throw std::invalid_argument("Invalid/oversized rack");
        for(const auto& v:*nodes){
            NodeSpec n{identifier(v["id"]),identifier(v["type"]),{}};
            if(bool(v["routingDie"]))d.routingDice.insert(n.id);
            if(v.hasProperty("diceRange")){
                const auto& r=v["diceRange"];
                for(auto k:{"amountMin","amountMax","countMin","countMax"})
                    if(!r[k].isInt())throw std::invalid_argument("Invalid module dice range");
                ModuleDiceRange range{int(r["amountMin"]),int(r["amountMax"]),int(r["countMin"]),int(r["countMax"])};
                if(!range.valid())throw std::invalid_argument("Invalid module dice limits");
                d.diceRanges.emplace(n.id,range);
            }
            if(v.hasProperty("inputTrims")){
                const auto* trims=v["inputTrims"].getArray();
                if(!isAudioMixer(n.type)||!trims||trims->size()!=2)throw std::invalid_argument("Invalid mixer trims");
                for(int k=0;k<2;++k)n.inputTrims[size_t(k)]=number(trims->getReference(k));
            }
            if(v.hasProperty("bypassed")){if(!v["bypassed"].isBool())throw std::invalid_argument("Invalid module bypass");n.bypassed=bool(v["bypassed"]);}
            auto* params=v["parameters"].getDynamicObject();if(!params)throw std::invalid_argument("Missing node parameters");
            for(const auto& p:params->getProperties())n.parameters.push_back({p.name.toString().toStdString(),number(p.value)});
            if(n.type=="seq.performance")n.performance=readPerformance(v["performance"]);
            else if(v.hasProperty("performance"))throw std::invalid_argument("Performance data on incompatible module");
            if(v.hasProperty("drum")){
                if(n.type!="drum.machine"||!v["drum"].isString())throw std::invalid_argument("Optidrummer patterns on incompatible module");
                n.drum=std::make_shared<const drum::Arrangement>(drum::parseArrangement(v["drum"].toString().toStdString()));
            }
            d.graph.nodes.push_back(std::move(n));
        }
        for(const auto& v:*links)d.graph.connections.push_back({readEndpoint(v["from"]),readEndpoint(v["to"])});
        for(const auto& v:*outputs){
            OutputEndpoint output(readEndpoint(v));
            if(v.hasProperty("trim"))output.trim=number(v["trim"]);
            d.graph.outputs.push_back(output);
        }
        if(int(value["version"])>=2){
            auto* assets=value["samples"].getDynamicObject();if(!assets||assets->getProperties().size()>kMaximumNodes*drumLanes*8)throw std::invalid_argument("Invalid sample references");
            for(const auto& s:assets->getProperties()){
                const auto id=s.name.toString().toStdString();const auto& v=s.value;
                if(!v.isObject()||!v["path"].isString()||v["path"].toString().isEmpty()||v["path"].toString().length()>4096||!v["fingerprint"].isString())throw std::invalid_argument("Invalid sample reference");
                const auto path=v["path"].toString(),hash=v["fingerprint"].toString();
                if(path!="builtin:click" && path!="builtin:vowels" && !(bundledDrumPath(path)&&sampleOwner(d.graph,id)&&sampleOwner(d.graph,id)->type=="drum.machine") && !juce::File::isAbsolutePath(path))throw std::invalid_argument("Sample paths must be absolute");
                if(!hash.isEmpty()&&hash!="builtin-click-v1"&&!(path=="builtin:vowels"&&hash=="builtin-vowels-v1")&&(hash.length()!=16||!hash.containsOnly("0123456789abcdef")))throw std::invalid_argument("Invalid sample fingerprint");
                if(!sampleOwner(d.graph,id))throw std::invalid_argument("Sample reference has no sample module");
                d.samples[id]={path.toStdString(),hash.toStdString(),{}};
            }
        }
        if(int(value["version"])>=3){
            auto* engines=value["spectral"].getDynamicObject();auto* modulation=value["modulations"].getArray();
            if(!engines||engines->getProperties().size()>kMaximumNodes||!modulation||modulation->size()>kMaximumModulations)throw std::invalid_argument("Invalid engine or modulation state");
            size_t bytes=0;
            for(const auto& entry:engines->getProperties()){
                auto id=entry.name.toString().toStdString();
                if(!entry.value.isString()||std::none_of(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id&&n.type=="spectral.engine";}))throw std::invalid_argument("Orphan or malformed Spectral state");
                auto text=entry.value.toString().toStdString();bytes+=text.size();if(bytes>1024*1024)throw std::invalid_argument("Spectral state exceeds 1 MiB");
                partials::Patch patch;std::string error;if(!partials::parsePatch(text,patch,error))throw std::invalid_argument(error);
                d.spectral[id]=spectralPreset(std::move(patch));
            }
            for(const auto& m:*modulation){
                const auto bypass=m.getProperty("bypassed",false);
                if(!bypass.isBool())throw std::invalid_argument("Invalid movement bypass");
                d.graph.modulations.push_back({readEndpoint(m["from"]),readEndpoint(m["to"]),number(m["amount"]),bool(bypass)});
            }
            for(const auto& n:d.graph.nodes)if(n.type=="spectral.engine"&&!d.spectral.count(n.id))throw std::invalid_argument("Missing Spectral engine state");
        }
        if(int(value["version"])>=6)readPresetFields(value,d);
    } else throw std::invalid_argument("Not an Optisynth patch");
    validateRack(d.graph);
    {std::set<std::string> seen;for(const auto& row:d.rows)for(const auto& id:row)
        if(!seen.insert(id).second||std::none_of(d.graph.nodes.begin(),d.graph.nodes.end(),[&](const NodeSpec& n){return n.id==id;}))throw std::invalid_argument("Rack row lists a missing or repeated module: "+id);}
    for(const auto& section:d.panel.sections)for(const auto& c:section.controls)
        if(!panelControlValid(d,c))throw std::invalid_argument("Panel control refers to a missing module or parameter: "+c.node+"."+c.parameter);
    return d;
}
}
