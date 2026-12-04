#include "drum_kits.h"

namespace optisynth::drum {
namespace {
using Names = std::vector<std::string>;

LayerSpec synth(const SynthSpec& s, float level = 1) {
    LayerSpec l; l.source = Source::Synth; l.synth = s; l.level = level; return l;
}
LayerSpec sample(const SampleSet& set, float level = 1, float highpass = 0, float cutoff = 20000,
                 float decay = 0, float tune = 0) {
    LayerSpec l; l.source = Source::Sample; l.level = level;
    l.sample.set = set; l.sample.highpass = highpass; l.sample.cutoff = cutoff;
    l.sample.decay = decay; l.sample.tune = tune;
    return l;
}
LayerSpec modal(const ModalSpec& m, float level = 1) {
    LayerSpec l; l.source = Source::Modal; l.modal = m; l.level = level; return l;
}
LayerSpec mixed(const ModalSpec& m, const SampleSet& exciter, float excite, float direct, float level = 1) {
    LayerSpec l; l.source = Source::Mixed; l.modal = m; l.level = level;
    l.modal.excite = excite; l.modal.direct = direct; l.sample.set = exciter;
    return l;
}
VoiceSpec voice(LayerSpec body, LayerSpec transient = {}, LayerSpec air = {}, float drive = 0) {
    VoiceSpec v;
    v.layers[kBody] = std::move(body); v.layers[kTransient] = std::move(transient); v.layers[kAir] = std::move(air);
    v.drive = drive;
    return v;
}
LaneSpec lane(const char* name, Role role, VoiceSpec v, float level, float pan, int bus) {
    LaneSpec l; l.name = name; l.role = role; l.voices[0] = std::move(v); l.level = level; l.pan = pan; l.bus = bus;
    return l;
}
SynthSpec kickBody(float note, float sweep, float sweepTime, float decay) {
    SynthSpec s; s.note = note; s.pitchEnv = sweep; s.pitchTime = sweepTime; s.decay = decay; return s;
}
SynthSpec beater(float click, float noise, float cutoff) {
    SynthSpec s; s.oscillator = 0; s.decay = .01f; s.click = click; s.noise = noise; s.noiseDecay = .016f;
    s.filter = FilterMode::High; s.cutoff = cutoff; s.resonance = .7f;
    return s;
}
SynthSpec metal(float note, FilterMode mode, float cutoff, float decay, float noise) {
    SynthSpec s; s.wave = Wave::Metal; s.note = note; s.filterOscillator = true; s.filter = mode;
    s.cutoff = cutoff; s.resonance = mode == FilterMode::Band ? 1.2f : .8f; s.decay = decay;
    s.noise = noise; s.noiseDecay = decay * .9f;
    return s;
}
SynthSpec clapNoise(float cutoff, float tail) {
    SynthSpec s; s.oscillator = 0; s.decay = .01f; s.noise = 1; s.noiseShape = NoiseShape::Clap;
    s.noiseDecay = tail; s.filter = FilterMode::Band; s.cutoff = cutoff; s.resonance = 1.1f;
    return s;
}
ModalSpec body(Body b, float note, float decay, float hardness, float noise = .1f) {
    ModalSpec m; m.body = b; m.note = note; m.decay = decay; m.hardness = hardness; m.noise = noise; return m;
}
// Parts contain all 16 lanes and their steps. Construct variations directly in
// the kit's storage so sample preparation fits on the background worker stack.
Part& firstPart(Kit& kit, size_t count, const char* name) {
    kit.parts.reserve(count);
    auto& part = kit.parts.emplace_back();
    part.name = name;
    for (auto& lane : part.lanes) lane.length = 0;
    return part;
}
LanePattern lengthOf(LanePattern p, int length) { p.length = length; return p; }
LanePattern euclidLane(int hits, int length, int rotate, float velocity, float accent = .15f) {
    LanePattern p; p.length = length; writeEuclid(p, hits, rotate, velocity, accent); return p;
}
void hatVoices(LaneSpec& l, const SampleLoader& load, float metalNote, FilterMode mode, float cutoff, float sampleCutoff) {
    const SampleSet closed = sampleSet(load, {"HiHat_HitC_v1_rr1_Mid.wav", "HiHat_HitC_v1_rr2_Mid.wav",
        "HiHat_HitC_v2_rr1_Mid.wav", "HiHat_HitC_v2_rr2_Mid.wav", "HiHat_HitC_v3_rr1_Mid.wav",
        "HiHat_HitC_v3_rr2_Mid.wav", "HiHat_HitC_v4_rr1_Mid.wav", "HiHat_HitC_v4_rr2_Mid.wav"}, 4);
    l.voices[kClosed] = voice(synth(metal(metalNote, mode, cutoff, .045f, .35f), .4f),
                              sample(closed, .75f, 500, sampleCutoff, .35f));
    l.voices[kOpen] = voice(synth(metal(metalNote, mode, cutoff, .55f, .3f), .35f),
                            sample(sampleSet(load, {"HiHat_HitO_rr1_Mid.wav"}), .75f, 500, sampleCutoff, .75f));
    l.voices[kPedal] = voice(synth(metal(metalNote, mode, cutoff, .025f, .2f), .2f),
                             sample(sampleSet(load, {"HiHat_Close_rr1_Mid.wav", "HiHat_Close_rr2_Mid.wav"}), .7f, 400, sampleCutoff));
    l.mono = true;
}
void standardDynamics(Kit& k) {
    k.buses[0] = {-10, 3, 5, 120, 1, 1};
    k.buses[1] = {-16, 2, 3, 80, 1, 1};
    k.buses[2] = {-16, 2, 5, 120, 1, 1};
    k.buses[3] = {-14, 2, 8, 150, 1, 1};
    k.glue = {-10, 1.6f, 15, 200, 0, 1};
}


// ----- Request 230: drift, timbre sequences, live patterns and textures -----
Drift drifting(float period, float tone, float decay = 0, float tune = 0, float pan = 0, float wander = .3f, float phase = 0) {
    Drift d; d.period = period; d.depth[2] = tone; d.depth[1] = decay; d.depth[0] = tune; d.pan = pan;
    d.wander = wander; d.phase = phase;
    return d;
}
// Tune (semitones), tone and articulation per hit; shorter lists repeat their last value.
TimbreSequence sequence(std::vector<float> tune, std::vector<float> tone = {}, std::vector<int> artic = {}) {
    TimbreSequence t;
    t.length = int(std::min<size_t>(16, std::max({tune.size(), tone.size(), artic.size()})));
    for (int i = 0; i < t.length; ++i) {
        if (!tune.empty()) t.macros[size_t(i)][0] = tune[std::min(size_t(i), tune.size() - 1)];
        if (!tone.empty()) t.macros[size_t(i)][2] = tone[std::min(size_t(i), tone.size() - 1)];
        if (!artic.empty()) t.artic[size_t(i)] = int8_t(artic[std::min(size_t(i), artic.size() - 1)]);
    }
    return t;
}
// A lane whose Euclidean hit count swells between two values over `period` cycles.
LanePattern live(int length, int minHits, int maxHits, float period, int rotateEvery = 0, int rotateBy = 1,
                 float stepBeats = .25f, float velocity = .65f, float phase = 0) {
    LanePattern p; p.length = length; p.stepBeats = stepBeats;
    p.evolve.euclidMin = minHits; p.evolve.euclidMax = maxHits; p.evolve.euclidPeriod = period; p.evolve.euclidPhase = phase;
    p.evolve.rotateEvery = rotateEvery; p.evolve.rotateBy = rotateBy; p.evolve.velocity = velocity;
    return p;
}
LanePattern swelling(LanePattern p, float density, float period, float phase = 0) {
    p.evolve.density = density; p.evolve.densityPeriod = period; p.evolve.densityPhase = phase;
    return p;
}
// Seeds or beads: a short cloud of tiny hard strikes on a small wooden body.
VoiceSpec seeds(float note, int count, float spreadMs) {
    ModalSpec m = body(Body::Wood, note, .045f, .95f, .45f);
    m.scatter = count; m.spread = spreadMs; m.damping = .7f;
    return voice(modal(m));
}
// Seeds in a gourd: the cloud excites a small vessel's shell.
VoiceSpec gourd(float note, int count, float spreadMs) {
    ModalSpec m = body(Body::Vessel, note, .12f, .9f, .5f);
    m.stroke = 1; m.scatter = count; m.spread = spreadMs;
    return voice(modal(m));
}
// Dust: a cloud of tiny high noise bursts.
VoiceSpec dust(int count, float spreadMs, float cutoff) {
    SynthSpec s; s.oscillator = 0; s.decay = .01f; s.noise = 1; s.noiseShape = NoiseShape::Scatter;
    s.scatter = count; s.spread = spreadMs; s.noiseDecay = .007f; s.filter = FilterMode::High; s.cutoff = cutoff; s.resonance = .8f;
    return voice(synth(s));
}
// A brush swish: band noise that swells in and closes as it falls.
VoiceSpec swish(float cutoff, float length) {
    SynthSpec s; s.oscillator = 0; s.decay = .01f; s.noise = 1; s.noiseDecay = length;
    s.filter = FilterMode::Band; s.cutoff = cutoff; s.resonance = .9f; s.filterEnv = .8f; s.filterTime = length * .5f;
    VoiceSpec v = voice(synth(s)); v.attack = 38;
    return v;
}
// A water drip: a sine that rises quickly into its note.
VoiceSpec drip(float note) {
    SynthSpec s; s.note = note; s.pitchEnv = -15; s.pitchTime = .009f; s.decay = .075f;
    return voice(synth(s));
}

// ---------------------------------------------------------------------------
// Organic first (request 230): minimal and psychedelic, with polyrhythms that
// evolve (live Euclid lanes, rotations, swells), sounds that shift (drift and
// per-hit timbre sequences) and quiet textures (seeds, dust, swishes, drips).
Kit organicDrift(const SampleLoader& load) {
    Kit k; k.name = "Organic drift"; k.bpm = 96; k.swing = .54f; k.cycle = fourFour(); k.seed = 230;
    ModalSpec frameBass = body(Body::Frame, 46, 1, .35f, .12f); frameBass.position = .2f;
    auto doum = lane("Doum", Role::Doum, voice(sample(sampleSet(load, {"HDrumL_Hit_v2_rr1_Sum.wav", "HDrumL_Hit_v2_rr2_Sum.wav",
        "HDrumL_Hit_v3_rr1_Sum.wav", "HDrumL_Hit_v3_rr2_Sum.wav"}, 2), .8f), modal(frameBass, .5f)), .7f, -.05f, 3);
    doum.reverbSend = .12f; doum.drift = drifting(11, .25f, .2f, 0, 0, .4f);
    ModalSpec hole = body(Body::Vessel, 40, .7f, .2f, .08f); hole.glide = -3; hole.glideTime = .05f;
    ModalSpec shell = body(Body::Vessel, 40, .5f, .7f, .2f); shell.stroke = 1;
    LaneSpec udu = lane("Udu", Role::Perc, voice(modal(hole)), .43f, -.3f, 3);
    udu.voices[1] = voice(modal(shell));
    udu.timbre = sequence({0, 3, 7, -2, 5}, {}, {0, 1, 1, 0, 1});
    udu.drift = drifting(9, .3f, 0, 0, .25f, .5f, .3f);
    udu.reverbSend = .18f; udu.delaySend = .12f;
    auto tak = lane("Tak", Role::Tak, voice(sample(sampleSet(load, {"Darbuka_2_hit_vl1_rr1.wav", "Darbuka_2_hit_vl1_rr2.wav",
        "Darbuka_2_hit_vl2_rr1.wav", "Darbuka_2_hit_vl2_rr2.wav"}, 2), .9f)), .6f, .28f, 3);
    tak.reverbSend = .1f; tak.drift = drifting(13, .3f, .25f, 0, 0, .5f, .6f);
    auto ka = lane("Ka", Role::Ghost, voice(sample(sampleSet(load, {"Darbuka_3_hit_vl1_rr1.wav", "Darbuka_3_hit_vl1_rr2.wav",
        "Darbuka_3_hit_vl2_rr1.wav", "Darbuka_3_hit_vl2_rr2.wav"}, 2), .9f)), .45f, .36f, 3);
    ka.variation = .5f; ka.panSpread = .35f;
    ModalSpec slap = body(Body::Frame, 50, 1, .7f, .15f); slap.stroke = 2; slap.position = .7f;
    ModalSpec finger = body(Body::Frame, 50, 1, .6f, .12f); finger.stroke = 4; finger.position = .8f;
    LaneSpec frame = lane("Frame triplets", Role::Slap, voice(modal(slap)), .22f, -.15f, 3);
    frame.voices[1] = voice(modal(finger));
    frame.timbre = sequence({0}, {.3f, -.2f, 0, -.4f}, {0, 1, 1, 1});
    auto seedLane = lane("Seeds", Role::Shaker, seeds(91, 9, 70), .15f, .1f, 1);
    seedLane.panSpread = .6f; seedLane.reverbSend = .2f; seedLane.drift = drifting(7, .5f, .3f, 0, 0, .7f);
    auto dustLane = lane("Dust", Role::Other, dust(7, 140, 4500), .25f, 0, 1);
    dustLane.panSpread = .8f; dustLane.delaySend = .15f; dustLane.drift = drifting(5, .6f, .4f, 0, 0, .8f);
    auto shaker = lane("Shaker", Role::Shaker, voice(sample(sampleSet(load, {"Mid_ShakerDouble_Down_rr1.wav",
        "Mid_ShakerDouble_Down_rr2.wav", "Mid_ShakerDouble_Up_rr1.wav", "Mid_ShakerDouble_Up_rr2.wav"}), .8f, 900)), .3f, .45f, 1);
    shaker.drift = drifting(13, .4f, .3f, 0, .2f, .4f);
    LaneSpec log = lane("Log drum", Role::Perc, voice(sample(sampleSet(load, {"LogDrumHi_MedM_v1_rr1_Sum.wav",
        "LogDrumHi_MedM_v2_rr1_Sum.wav", "LogDrumHi_MedM_v3_rr1_Sum.wav"}, 3))), .3f, -.42f, 2);
    log.voices[1] = voice(sample(sampleSet(load, {"LogDrumLo_MedM_v1_rr1_Sum.wav", "LogDrumLo_MedM_v2_rr1_Sum.wav",
        "LogDrumLo_MedM_v3_rr1_Sum.wav"}, 3)));
    log.timbre = sequence({0, 3, 5, 7, 10}, {}, {0, 1, 0, 0, 1});
    log.delaySend = .3f;
    ModalSpec tine = body(Body::Bar, 76, .9f, .7f, .05f);
    auto kalimba = lane("Tine", Role::Bell, voice(modal(tine)), .15f, .3f, 2);
    kalimba.timbre = sequence({0, 7, 3, 10});
    kalimba.drift = drifting(17, .2f, .3f, .25f, 0, .5f);
    kalimba.delaySend = .45f; kalimba.reverbSend = .3f; kalimba.panSpread = .3f;
    auto brush = lane("Swish", Role::Other, swish(2800, .3f), .27f, 0, 1);
    brush.reverbSend = .2f; brush.drift = drifting(6, .3f, .2f, 0, .7f, .3f);
    auto drops = lane("Drip", Role::Other, drip(88), .17f, 0, 2);
    drops.delaySend = .45f; drops.panSpread = .7f; drops.drift = drifting(10, .3f, 0, 1.f, 0, .6f);
    k.lanes = {doum, udu, tak, ka, frame, seedLane, dustLane, shaker, log, kalimba, brush, drops};

    const Cycle& c = k.cycle;
    IdiomOptions o; o.seed = 31;
    Part& A = firstPart(k, 4, "A");
    { LanePattern d; d.set(0, .95f); d.set(6, .7f); d.set(10, .8f); A.lanes[0] = d; }
    A.lanes[7] = swelling(idiom(Role::Shaker, c, o), .35f, 6);
    A.lanes[5] = euclidLane(4, 11, 0, .7f, .2f); A.lanes[5].evolve.rotateEvery = 2;
    A.lanes[6] = swelling(euclidLane(5, 9, 1, .6f), .6f, 20, .25f);
    for (int i = 0; i < 9; ++i) A.lanes[6].steps[size_t(i)].probability = .75f;
    Part& B = k.parts.emplace_back(A); B.name = "B";
    B.lanes[1] = live(7, 2, 4, 12, 3, 2, .25f, .75f);
    { LanePattern t; t.set(4, .7f); t.set(12, .75f); t.set(14, .45f); t.steps[14].probability = .6f; B.lanes[2] = swelling(t, .4f, 8, .5f); }
    { IdiomOptions g = o; g.density = .5f; B.lanes[3] = swelling(idiom(Role::Ghost, c, g), .8f, 16); }
    B.lanes[4] = live(12, 3, 7, 10, 2, 1, 1.f / 3.f, .6f, .5f);
    Part& C = k.parts.emplace_back(B); C.name = "C";
    C.lanes[8] = euclidLane(3, 10, 2, .6f);
    C.lanes[9] = swelling(euclidLane(3, 13, 0, .6f), .5f, 12, .5f);
    { LanePattern w; w.set(4, .7f); w.set(12, .65f);
      for (int i : {4, 12}) { w.steps[size_t(i)].micro = .15f; w.steps[size_t(i)].probability = .8f; }
      C.lanes[10] = w; }
    C.lanes[11] = euclidLane(2, 15, 3, .6f);
    for (int i = 0; i < 15; ++i) C.lanes[11].steps[size_t(i)].probability = .7f;
    Part& D = k.parts.emplace_back(C); D.name = "D break";
    D.lanes[0].length = 0; D.lanes[2].length = 0; D.lanes[3].length = 0; D.lanes[8].length = 0;
    k.song = {{0, 4}, {1, 8}, {2, 12}, {3, 4}, {2, 8}};

    k.delay = {.75f, .38f, true, 4500, 300, .25f, 1, .2f};
    k.reverb = {.65f, 2.4f, .45f, .02f, 1, .85f, 0};
    k.rumble.on = false;
    standardDynamics(k);
    k.buses[3] = {-16, 2, 6, 120, 1, 1};
    return k;
}

// Techno second (request 230): minimal and psychedelic at 126 BPM.
Kit psychedelic(const SampleLoader& load) {
    Kit k; k.name = "Psychedelic 126"; k.bpm = 126; k.swing = .52f; k.cycle = fourFour(); k.seed = 126;
    auto kick = lane("Kick", Role::Kick, voice(synth(kickBody(31, 26, .025f, .45f)), synth(beater(.45f, .2f, 2200), .55f), {}, .2f), .95f, 0, 0);
    kick.mono = true; kick.sidechain = true; kick.rumbleSend = .35f; kick.variation = .1f;
    kick.drift = drifting(16, .15f, .15f, 0, 0, .2f);
    LaneSpec hats; hats.name = "Hats"; hats.role = Role::Hats; hats.level = .4f; hats.pan = .15f; hats.bus = 1;
    hatVoices(hats, load, 81, FilterMode::High, 7500, 16000);
    hats.drift = drifting(11, .4f, .3f, 0, 0, .3f); hats.panSpread = .15f; hats.variation = .4f;
    ModalSpec wood = body(Body::Wood, 79, .08f, .85f, .15f); wood.damping = .6f;
    auto rim = lane("Rim", Role::Rim, voice(mixed(wood, sampleSet(load, {"Claves1_Hit_v1_rr1_Mid.wav",
        "Claves1_Hit_v2_rr1_Mid.wav", "Claves1_Hit_v3_rr1_Mid.wav"}, 3), 1, .45f)), .7f, -.25f, 2);
    rim.timbre = sequence({0, 0, 0}, {.3f, -.3f, 0}); rim.delaySend = .25f;
    SynthSpec fm; fm.note = 79; fm.fmRatio = 3.5f; fm.fmIndex = 3.5f; fm.fmDecay = .04f; fm.decay = .1f; fm.pitchEnv = 4; fm.pitchTime = .005f;
    auto blip = lane("FM blip", Role::Blip, voice(synth(fm)), .24f, .4f, 2);
    blip.timbre = sequence({0, 7, 12, 3, 10}, {.4f, -.3f, .2f, -.5f, .6f});
    blip.drift = drifting(9, .5f, .3f, 0, .3f, .5f); blip.delaySend = .4f; blip.reverbSend = .15f;
    ModalSpec plate = body(Body::Plate, 74, .5f, .75f, .1f); plate.damping = .55f;
    auto ping = lane("Ping", Role::Perc, voice(modal(plate)), .2f, -.4f, 2);
    ping.timbre = sequence({0, 5, 12}); ping.drift = drifting(23, .3f, .2f, .3f, 0, .6f);
    ping.delaySend = .45f; ping.reverbSend = .2f;
    auto bell = lane("Bell", Role::Bell, voice(modal(body(Body::Bell, 69, 1.4f, .6f, .05f))), .13f, .2f, 2);
    bell.timbre = sequence({0, -5, 3, 7}); bell.delaySend = .5f; bell.reverbSend = .3f; bell.panSpread = .4f;
    auto shaker = lane("Shaker", Role::Shaker, voice(sample(sampleSet(load, {"Mid_ShakerHighFaster_Down_rr1.wav",
        "Mid_ShakerHighFaster_Down_rr2.wav", "Mid_ShakerHighFaster_Up_rr1.wav", "Mid_ShakerHighFaster_Up_rr2.wav"}), .8f, 1500)), .4f, .38f, 1);
    shaker.drift = drifting(7, .4f, .3f, 0, .3f, .4f);
    auto seedLane = lane("Seeds", Role::Shaker, gourd(64, 11, 90), .17f, -.1f, 1);
    seedLane.panSpread = .6f; seedLane.drift = drifting(12, .5f, .4f, 0, 0, .7f); seedLane.reverbSend = .15f;
    auto dustLane = lane("Dust", Role::Other, dust(6, 110, 5500), .26f, 0, 1);
    dustLane.panSpread = .8f; dustLane.delaySend = .2f; dustLane.drift = drifting(5, .6f, .4f, 0, 0, .8f);
    ModalSpec skin = body(Body::Membrane, 57, .35f, .6f, .12f); skin.position = .5f;
    auto triplets = lane("Triplets", Role::Perc, voice(modal(skin)), .3f, -.35f, 2);
    triplets.timbre = sequence({0, 5, 0, 7}, {0, .3f, -.3f, .2f}); triplets.delaySend = .2f;
    triplets.drift = drifting(14, .3f, .3f, 0, 0, .5f);
    auto clap = lane("Clap", Role::Clap, voice(sample(sampleSet(load, {"Clap_rr1.wav", "Clap_rr2.wav", "Clap_rr3.wav",
        "Clap_rr4.wav", "Clap_rr5.wav", "Clap_rr6.wav"}), .85f, 250), {}, synth(clapNoise(1250, .25f), .4f)), .55f, 0, 1);
    clap.reverbSend = .35f;
    auto drops = lane("Drip", Role::Other, drip(86), .17f, 0, 2);
    drops.delaySend = .45f; drops.panSpread = .7f; drops.drift = drifting(10, .3f, 0, 1.f, 0, .6f);
    k.lanes = {kick, hats, rim, blip, ping, bell, shaker, seedLane, dustLane, triplets, clap, drops};

    const Cycle& c = k.cycle;
    IdiomOptions o; o.seed = 41;
    Part& A = firstPart(k, 4, "A");
    A.lanes[0] = idiom(Role::Kick, c, o);
    { IdiomOptions h = o; h.density = .7f; A.lanes[1] = swelling(hatGroup(c, HatStyle::Contour, h), .3f, 8); }
    A.lanes[6] = lengthOf(idiom(Role::Shaker, c, o), 12);
    A.lanes[8] = swelling(euclidLane(5, 13, 0, .6f), .5f, 16);
    Part& B = k.parts.emplace_back(A); B.name = "B";
    B.lanes[2] = live(16, 3, 6, 12, 4, 3, .25f, .65f);
    B.lanes[3] = live(7, 2, 4, 10, 0, 1, .25f, .55f, .3f);
    B.lanes[7] = euclidLane(4, 11, 2, .6f); B.lanes[7].evolve.rotateEvery = 3;
    Part& C = k.parts.emplace_back(B); C.name = "C";
    C.lanes[4] = euclidLane(2, 5, 0, .6f);
    C.lanes[5] = swelling(euclidLane(2, 9, 4, .6f), .7f, 16, .5f);
    C.lanes[9] = live(12, 2, 5, 8, 2, 1, 1.f / 3.f, .6f);
    { LanePattern cl; cl.set(12, .75f); cl.steps[12].probability = .5f; C.lanes[10] = cl; }
    C.lanes[11] = euclidLane(2, 15, 6, .6f);
    for (int i = 0; i < 15; ++i) C.lanes[11].steps[size_t(i)].probability = .65f;
    Part& D = k.parts.emplace_back(C); D.name = "D break";
    D.lanes[0].length = 0; D.lanes[10].length = 0; D.lanes[6].length = 0;
    k.song = {{0, 8}, {1, 8}, {2, 16}, {3, 4}, {2, 12}};

    k.delay = {.75f, .45f, true, 4000, 350, .3f, 1, .2f};
    k.reverb = {.6f, 2.2f, .5f, .02f, 1, .85f, .3f};
    k.rumble = {true, 2.6f, 125, .8f, .85f, .3f};
    standardDynamics(k);
    return k;
}

// ---------------------------------------------------------------------------
Kit hypnotic(const SampleLoader& load) {
    Kit k; k.name = "Hypnotic 124"; k.bpm = 124; k.swing = .53f; k.cycle = fourFour(); k.seed = 124;
    // 0 Kick: a swept sine body with a beater click; keys the sidechain.
    auto kick = lane("Kick", Role::Kick, voice(synth(kickBody(31, 30, .028f, .55f)), synth(beater(.6f, .35f, 1800), .7f), {}, .25f), .95f, 0, 0);
    kick.mono = true; kick.sidechain = true; kick.rumbleSend = .45f; kick.variation = .1f;
    auto ghost = lane("Ghost kick", Role::GhostKick, voice(synth(kickBody(31, 22, .022f, .32f)), synth(beater(.5f, .25f, 1800), .5f), {}, .2f), .55f, 0, 0);
    ghost.mono = true; ghost.rumbleSend = .25f; ghost.variation = .15f;
    SynthSpec gal = kickBody(38, 16, .014f, .16f); gal.attack = .0025f;
    auto gallop = lane("Gallop", Role::Gallop, voice(synth(gal)), .42f, 0, 0);
    gallop.mono = true;
    auto clap = lane("Clap", Role::Clap, voice(sample(sampleSet(load, {"Clap_rr1.wav", "Clap_rr2.wav", "Clap_rr3.wav",
        "Clap_rr4.wav", "Clap_rr5.wav", "Clap_rr6.wav"}), .85f, 250), {}, synth(clapNoise(1250, .2f), .45f)), .62f, .05f, 1);
    clap.reverbSend = .22f; clap.variation = .35f;
    ModalSpec rimBody = body(Body::Wood, 79, .08f, .85f, .15f); rimBody.damping = .6f;
    auto rim = lane("Rim", Role::Rim, voice(mixed(rimBody, sampleSet(load, {"Claves1_Hit_v1_rr1_Mid.wav",
        "Claves1_Hit_v2_rr1_Mid.wav", "Claves1_Hit_v3_rr1_Mid.wav"}, 3), 1, .45f)), .55f, -.25f, 2);
    rim.delaySend = .22f;
    LaneSpec hats; hats.name = "Hats"; hats.role = Role::Hats; hats.level = .5f; hats.pan = .18f; hats.bus = 1;
    hatVoices(hats, load, 81, FilterMode::High, 7500, 20000);
    hats.reverbSend = .04f; hats.variation = .35f;
    ModalSpec rideBody = body(Body::Metal, 74, 1.4f, .85f, .3f); rideBody.damping = .55f;
    auto ride = lane("Ride", Role::Ride, voice(modal(rideBody, .35f), {}, sample(sampleSet(load,
        {"susCymb1_hit_stick_pp1.wav", "susCymb1_hit_stick_mp1.wav"}, 2), .85f, 900, 20000, 1.4f)), .32f, -.3f, 1);
    ride.reverbSend = .1f;
    auto shaker = lane("Shaker", Role::Shaker, voice(sample(sampleSet(load, {"Mid_ShakerHighFaster_Down_rr1.wav",
        "Mid_ShakerHighFaster_Down_rr2.wav", "Mid_ShakerHighFaster_Up_rr1.wav", "Mid_ShakerHighFaster_Up_rr2.wav"}), .8f, 1500)), .38f, .38f, 1);
    ModalSpec tomBody = body(Body::Membrane, 45, .8f, .5f, .12f);
    tomBody.damping = .55f; tomBody.position = .35f; tomBody.glide = 4; tomBody.glideTime = .05f;
    auto tom = lane("Tom", Role::Tom, voice(modal(tomBody)), .55f, .22f, 2);
    tom.delaySend = .5f; tom.reverbSend = .12f;
    ModalSpec plate = body(Body::Plate, 74, .45f, .75f, .1f); plate.damping = .55f; plate.position = .4f;
    auto perc = lane("Perc", Role::Perc, voice(mixed(plate, sampleSet(load, {"Agogo_High_v1_rr1_Mid.wav",
        "Agogo_High_v2_rr1_Mid.wav", "Agogo_High_v3_rr1_Mid.wav"}, 3), .8f, .35f)), .4f, -.42f, 2);
    perc.delaySend = .4f;
    SynthSpec fm; fm.note = 79; fm.fmRatio = 3.5f; fm.fmIndex = 4.5f; fm.fmDecay = .035f; fm.decay = .1f;
    fm.pitchEnv = 4; fm.pitchTime = .005f;
    auto blip = lane("FM blip", Role::Blip, voice(synth(fm)), .3f, .45f, 2);
    blip.delaySend = .38f; blip.reverbSend = .18f;
    auto low = lane("Low perc", Role::Perc, voice(sample(sampleSet(load, {"Tumba_HitN_v1_rr1_Sum.wav",
        "Tumba_HitN_v2_rr1_Sum.wav", "Tumba_HitN_v3_rr1_Sum.wav"}, 3), .9f, 0, 20000, 0, -1)), .45f, -.12f, 2);
    low.reverbSend = .08f;
    clap.level = .87f;
    rim.level = .86f;
    hats.level = .46f;
    ride.level = .3f;
    shaker.level = .45f;
    tom.level = .42f;
    perc.level = .79f;
    blip.level = .24f;
    low.level = .34f;
    // Lane levels above: K-weighted loudness against the kick (build/reviews/drum-machine-p0/balance.txt).
    k.lanes = {kick, ghost, gallop, clap, rim, hats, ride, shaker, tom, perc, blip, low};

    const Cycle& c = k.cycle;
    IdiomOptions o; o.seed = 7;
    Part& A = firstPart(k, 4, "A intro");
    A.lanes[0] = idiom(Role::Kick, c, o);
    { IdiomOptions h = o; h.density = .2f; A.lanes[5] = hatGroup(c, HatStyle::OffBeat, h); }
    A.lanes[7] = lengthOf(idiom(Role::Shaker, c, o), 12);
    Part& B = k.parts.emplace_back(A); B.name = "B groove";
    B.lanes[1] = idiom(Role::GhostKick, c, o);
    B.lanes[3] = idiom(Role::Clap, c, o);
    { IdiomOptions r = o; r.density = .2f; B.lanes[4] = idiom(Role::Rim, c, r); }
    B.lanes[9] = euclidLane(2, 5, 0, .65f);
    B.lanes[10] = euclidLane(3, 7, 1, .55f, .2f);
    { static constexpr float notes[3] = {0, 7, 12}; int n = 0;
      for (int i = 0; i < 7; ++i) if (B.lanes[10].steps[size_t(i)].on()) B.lanes[10].steps[size_t(i)].tune = notes[n++ % 3]; }
    Part& C = k.parts.emplace_back(B); C.name = "C full";
    { IdiomOptions h = o; h.density = .7f; C.lanes[5] = hatGroup(c, HatStyle::Contour, h); }
    { IdiomOptions g = o; g.density = .5f; C.lanes[2] = idiom(Role::Gallop, c, g); }
    C.lanes[6] = idiom(Role::Ride, c, o);
    EchoSpec echo{3, k.delay.feedback, .5f, 6};
    k.delay.beats = .75f; k.delay.feedback = .42f; echo.feedback = .42f;
    C.lanes[8] = LanePattern{};
    placeWithDelay(C.lanes[8], {14, 6, 10}, 1, .75f, echo, DelayMode::EchoCompletes, 3);
    C.lanes[11] = euclidLane(3, 16, 3, .6f);
    Part& D = k.parts.emplace_back(C); D.name = "D break";
    D.lanes[0].length = 0; D.lanes[1].length = 0; D.lanes[2].length = 0; D.lanes[6].length = 0; D.lanes[11].length = 0;
    D.lanes[3].length = 0;
    D.lanes[8] = LanePattern{};
    placeWithDelay(D.lanes[8], {2, 14, 6, 10}, 2, .7f, echo, DelayMode::EchoCompletes, 5);
    k.song = {{0, 4}, {1, 4}, {2, 6}, {3, 2}, {2, 4}};

    k.delay.pingPong = true; k.delay.lowpass = 5000; k.delay.highpass = 300; k.delay.wow = .1f; k.delay.toReverb = .12f;
    k.reverb = {.55f, 1.6f, .55f, .02f, 1, .9f, .3f};
    k.rumble = {true, 2.6f, 130, .9f, .85f, .35f};
    standardDynamics(k);
    return k;
}

// ---------------------------------------------------------------------------
Kit dub(const SampleLoader& load) {
    Kit k; k.name = "Dub 120"; k.bpm = 120; k.swing = .55f; k.cycle = fourFour(); k.seed = 120;
    auto kick = lane("Kick", Role::Kick, voice(synth(kickBody(30, 18, .03f, .75f)), sample(sampleSet(load,
        {"Cajon_hit1_mp_rr1.wav", "Cajon_hit1_f_rr1.wav"}, 2), .5f, 0, 3000), {}, .12f), .95f, 0, 0);
    kick.mono = true; kick.sidechain = true; kick.rumbleSend = .8f; kick.variation = .1f;
    ModalSpec wood = body(Body::Wood, 76, .06f, .8f, .12f); wood.damping = .7f;
    auto rim = lane("Rim", Role::Rim, voice(mixed(wood, sampleSet(load, {"Claves1_Hit_v1_rr1_Mid.wav",
        "Claves1_Hit_v2_rr1_Mid.wav", "Claves1_Hit_v3_rr1_Mid.wav"}, 3), 1, .5f)), .45f, -.3f, 2);
    rim.delaySend = .2f; rim.reverbSend = .1f;
    LaneSpec hats; hats.name = "Hats"; hats.role = Role::Hats; hats.level = .42f; hats.pan = .2f; hats.bus = 1;
    hatVoices(hats, load, 79, FilterMode::Band, 6000, 8000);
    hats.delaySend = .08f; hats.reverbSend = .08f; hats.variation = .4f;
    auto shaker = lane("Shaker", Role::Shaker, voice(sample(sampleSet(load, {"Mid_Shaker_Slap_rr1.wav",
        "Mid_Shaker_Slap_rr2.wav", "Mid_ShakerDouble_Down_rr1.wav", "Mid_ShakerDouble_Down_rr2.wav"}), .8f, 1200)), .3f, -.35f, 1);
    ModalSpec tomBody = body(Body::Membrane, 50, .55f, .45f, .1f); tomBody.glide = 3; tomBody.position = .3f;
    auto tom = lane("Echo tom", Role::Tom, voice(modal(tomBody)), .5f, .1f, 2);
    tom.delaySend = .65f;
    auto clap = lane("Clap", Role::Clap, voice(sample(sampleSet(load, {"Clap_rr1.wav", "Clap_rr2.wav", "Clap_rr3.wav",
        "Clap_rr4.wav", "Clap_rr5.wav", "Clap_rr6.wav"}), .9f, 300, 5000), {}, synth(clapNoise(1100, .25f), .3f)), .42f, 0, 1);
    clap.reverbSend = .45f; clap.delaySend = .15f;
    ModalSpec bell = body(Body::Bell, 69, 1.6f, .6f, .05f);
    auto ping = lane("Bell", Role::Bell, voice(modal(bell)), .22f, -.15f, 2);
    ping.delaySend = .55f; ping.reverbSend = .35f;
    auto conga = lane("Conga", Role::Perc, voice(sample(sampleSet(load, {"Conga_HitFM_v1_rr1_Sum.wav",
        "Conga_HitFM_v2_rr1_Sum.wav"}, 2), 1)), .5f, .3f, 2);
    conga.delaySend = .3f;
    auto ghost = lane("Ghost kick", Role::GhostKick, voice(synth(kickBody(30, 12, .025f, .3f))), .4f, 0, 0);
    ghost.mono = true; ghost.rumbleSend = .5f;
    auto ride = lane("Ride", Role::Ride, voice(sample(sampleSet(load, {"susCymb1_hit_stick_pp1.wav"}), .7f, 1500, 20000, .9f)), .2f, -.4f, 1);
    ride.reverbSend = .2f;
    rim.level = 1.2f;
    hats.level = .55f;
    clap.level = .78f;
    ping.level = .165f;
    conga.level = .37f;
    ghost.level = .6f;
    ride.level = .5f;
    k.lanes = {kick, rim, hats, shaker, tom, clap, ping, conga, ghost, ride};

    const Cycle& c = k.cycle;
    IdiomOptions o; o.seed = 11;
    Part& A = firstPart(k, 3, "A");
    A.lanes[0] = idiom(Role::Kick, c, o);
    LanePattern r; r.set(3, .7f); r.set(10, .75f); r.set(14, .5f);
    r.steps[10].send = .8f; r.steps[10].every = 2; r.steps[10].of = 2; // a throw every other bar
    LanePattern rPlain = r; rPlain.steps[10].every = 0; rPlain.steps[10].of = 0; rPlain.steps[10].send = 0;
    A.lanes[1] = r;
    { IdiomOptions h = o; h.density = .6f; A.lanes[2] = hatGroup(c, HatStyle::Contour, h); }
    A.lanes[3] = idiom(Role::Shaker, c, o);
    for (int i = 0; i < 16; ++i) if (i % 3) A.lanes[3].steps[size_t(i)].probability = .8f;
    A.lanes[8] = idiom(Role::GhostKick, c, o);
    Part& B = k.parts.emplace_back(A); B.name = "B";
    LanePattern clapP; clapP.set(4, .8f); clapP.set(12, .75f); clapP.steps[12].probability = .75f;
    B.lanes[5] = clapP;
    EchoSpec echo{3, .58f, .65f, 6};
    B.lanes[4] = LanePattern{};
    placeWithDelay(B.lanes[4], {2, 6, 9, 13}, 1, .8f, echo, DelayMode::EchoCompletes, 9);
    B.lanes[6] = euclidLane(2, 16, 5, .7f);
    { int n = 0; for (int i = 0; i < 16; ++i) if (B.lanes[6].steps[size_t(i)].on()) B.lanes[6].steps[size_t(i)].tune = n++ ? 3.f : 0.f; }
    B.lanes[7] = euclidLane(3, 16, 6, .6f);
    B.lanes[9] = idiom(Role::Ride, c, o);
    Part& C = k.parts.emplace_back(B); C.name = "C break";
    C.lanes[0].length = 0; C.lanes[8].length = 0; C.lanes[5].length = 0; C.lanes[9].length = 0;
    C.lanes[1] = rPlain; C.lanes[1].steps[3].send = .7f; C.lanes[1].steps[14].send = .9f;
    k.song = {{0, 4}, {1, 6}, {2, 2}, {1, 4}};

    k.delay = {.75f, .58f, true, 2600, 350, .3f, 1, .3f};
    k.reverb = {.8f, 3.2f, .6f, .03f, 1, .85f, .5f};
    k.rumble = {true, 3.5f, 115, 1.1f, .9f, .4f};
    standardDynamics(k);
    return k;
}

// ---------------------------------------------------------------------------
Kit organic(const SampleLoader& load) {
    Kit k; k.name = "Organic 7-8"; k.bpm = 100; k.swing = .5f; k.cycle = sevenEight(); k.seed = 78;
    ModalSpec frameBass = body(Body::Frame, 46, 1, .35f, .12f); frameBass.position = .2f; frameBass.stroke = 0;
    auto doum = lane("Doum", Role::Doum, voice(sample(sampleSet(load, {"HDrumL_Hit_v2_rr1_Sum.wav", "HDrumL_Hit_v2_rr2_Sum.wav",
        "HDrumL_Hit_v3_rr1_Sum.wav", "HDrumL_Hit_v3_rr2_Sum.wav"}, 2), .8f), modal(frameBass, .5f)), .7f, -.05f, 3);
    doum.reverbSend = .12f;
    auto tak = lane("Tak", Role::Tak, voice(sample(sampleSet(load, {"Darbuka_2_hit_vl1_rr1.wav", "Darbuka_2_hit_vl1_rr2.wav",
        "Darbuka_2_hit_vl2_rr1.wav", "Darbuka_2_hit_vl2_rr2.wav"}, 2), .9f)), .5f, .28f, 3);
    tak.reverbSend = .1f;
    auto ka = lane("Ka", Role::Ghost, voice(sample(sampleSet(load, {"Darbuka_3_hit_vl1_rr1.wav", "Darbuka_3_hit_vl1_rr2.wav",
        "Darbuka_3_hit_vl2_rr1.wav", "Darbuka_3_hit_vl2_rr2.wav"}, 2), .9f)), .45f, .36f, 3);
    ka.variation = .5f;
    ModalSpec hole = body(Body::Vessel, 40, .7f, .2f, .08f); hole.stroke = 0; hole.glide = -3; hole.glideTime = .05f;
    ModalSpec shell = body(Body::Vessel, 40, .5f, .7f, .2f); shell.stroke = 1;
    LaneSpec udu = lane("Udu", Role::Perc, voice(modal(hole)), .6f, -.3f, 3);
    udu.voices[1] = voice(modal(shell));
    udu.reverbSend = .18f;
    ModalSpec slap = body(Body::Frame, 50, 1, .7f, .15f); slap.stroke = 2; slap.position = .7f;
    ModalSpec finger = body(Body::Frame, 50, 1, .6f, .12f); finger.stroke = 4; finger.position = .8f;
    LaneSpec frame = lane("Frame", Role::Slap, voice(modal(slap)), .45f, -.15f, 3);
    frame.voices[1] = voice(modal(finger));
    auto shaker = lane("Shaker", Role::Shaker, voice(sample(sampleSet(load, {"Mid_ShakerDouble_Down_rr1.wav",
        "Mid_ShakerDouble_Down_rr2.wav", "Mid_ShakerDouble_Up_rr1.wav", "Mid_ShakerDouble_Up_rr2.wav"}), .8f, 900)), .32f, .48f, 1);
    LaneSpec bongo = lane("Bongo", Role::Perc, voice(sample(sampleSet(load, {"BongoH_Hit1_v1_rr1_Mid.wav",
        "BongoH_Hit1_v2_rr1_Mid.wav", "BongoH_Hit1_v3_rr1_Mid.wav"}, 3))), .45f, .22f, 3);
    bongo.voices[1] = voice(sample(sampleSet(load, {"BongoL_Hit1_v1_rr1_Mid.wav", "BongoL_Hit1_v2_rr1_Mid.wav",
        "BongoL_Hit1_v3_rr1_Mid.wav"}, 3)));
    LaneSpec log = lane("Log drum", Role::Perc, voice(sample(sampleSet(load, {"LogDrumHi_MedM_v1_rr1_Sum.wav",
        "LogDrumHi_MedM_v2_rr1_Sum.wav", "LogDrumHi_MedM_v3_rr1_Sum.wav"}, 3))), .4f, -.42f, 2);
    log.voices[1] = voice(sample(sampleSet(load, {"LogDrumLo_MedM_v1_rr1_Sum.wav", "LogDrumLo_MedM_v2_rr1_Sum.wav",
        "LogDrumLo_MedM_v3_rr1_Sum.wav"}, 3)));
    log.delaySend = .25f;
    ModalSpec deep = body(Body::Membrane, 33, .55f, .3f, .05f); deep.position = .08f;
    auto kick = lane("Kick", Role::Kick, voice(mixed(deep, sampleSet(load, {"bassdrum_hit_mf1.wav"}), .7f, .25f),
        synth(kickBody(33, 10, .03f, .3f), .6f)), .62f, 0, 0);
    kick.sidechain = true; kick.mono = true; kick.rumbleSend = .2f;
    kick.voices[0].layers[kBody].sample.decay = .3f; // only the strike of the 5 s concert bass drum excites the head
    LaneSpec bell = lane("Bell", Role::Bell, voice(sample(sampleSet(load, {"Agogo_Low_v1_rr1_Mid.wav", "Agogo_Low_v2_rr1_Mid.wav"}, 2))), .28f, .55f, 2);
    bell.voices[1] = voice(sample(sampleSet(load, {"Agogo_High_v1_rr1_Mid.wav", "Agogo_High_v2_rr1_Mid.wav", "Agogo_High_v3_rr1_Mid.wav"}, 3)));
    bell.delaySend = .2f;
    auto tamb = lane("Tambourine", Role::Shaker, voice(sample(sampleSet(load, {"Tamb1_Hit_v1_rr1_Mid.wav", "Tamb1_Hit_v2_rr1_Mid.wav"}, 2), .8f, 2000)), .25f, -.5f, 1);
    kick.level = .2f;
    udu.level = .5f;
    frame.level = .33f;
    tak.level = .67f;
    log.level = .31f;
    bell.level = .19f;
    k.lanes = {doum, tak, ka, udu, frame, shaker, bongo, log, kick, bell, tamb};

    const Cycle& c = k.cycle; // 14 sixteenths: groups start at 0, 4 and 8
    IdiomOptions o; o.seed = 21;
    Part& A = firstPart(k, 4, "A");
    A.lanes[0] = idiom(Role::Doum, c, o);
    A.lanes[1] = idiom(Role::Tak, c, o);
    A.lanes[5] = idiom(Role::Shaker, c, o);
    for (int i = 0; i < 14; ++i) if (i % 3) A.lanes[5].steps[size_t(i)].probability = .85f;
    Part& B = k.parts.emplace_back(A); B.name = "B";
    { LanePattern u; u.length = 14; u.set(3, .7f, 1); u.set(6, .85f, 0); u.set(10, .6f, 1); u.set(11, .5f, 1); u.set(12, .8f, 0); B.lanes[3] = u; }
    { IdiomOptions g = o; g.density = .5f; B.lanes[2] = idiom(Role::Ghost, c, g); }
    B.lanes[6] = euclidLane(5, 14, 1, .6f);
    { int n = 0; for (int i = 0; i < 14; ++i) if (B.lanes[6].steps[size_t(i)].on()) B.lanes[6].steps[size_t(i)].artic = uint8_t(n++ % 2); }
    { LanePattern kk; kk.length = 14; kk.set(0, .9f); kk.set(8, .75f); B.lanes[8] = kk; }
    Part& C = k.parts.emplace_back(B); C.name = "C";
    { IdiomOptions s = o; s.density = .7f; C.lanes[4] = idiom(Role::Slap, c, s);
      C.lanes[4].set(13, .45f, 1); C.lanes[4].steps[13].ratchet = 2; }
    C.lanes[7] = euclidLane(3, 9, 0, .6f);
    { int n = 0; for (int i = 0; i < 9; ++i) if (C.lanes[7].steps[size_t(i)].on()) C.lanes[7].steps[size_t(i)].artic = uint8_t(n++ == 1); }
    C.lanes[9] = idiom(Role::Bell, c, o);
    for (int i = 0; i < 14; ++i) {
        auto& s = C.lanes[9].steps[size_t(i)];
        if (s.on()) s.artic = (i == 0 || i == 4 || i == 8) ? 0 : 1;
    }
    C.lanes[10].length = 14; C.lanes[10].set(12, .7f); C.lanes[10].steps[12].fill = true;
    Part& D = k.parts.emplace_back(C); D.name = "D break";
    D.lanes[0].length = 0; D.lanes[1].length = 0; D.lanes[2].length = 0; D.lanes[6].length = 0;
    D.lanes[8].length = 0; D.lanes[9].length = 0;
    D.lanes[4] = LanePattern{}; D.lanes[4].length = 14; D.lanes[4].set(13, .5f, 1); D.lanes[4].steps[13].ratchet = 3;
    k.song = {{0, 4}, {1, 6}, {2, 4}, {3, 2, true}, {2, 3, true}};

    k.delay = {.5f, .32f, true, 6000, 200, .1f, 1, .1f};
    k.reverb = {.45f, 1.4f, .45f, .012f, 1, .8f, .1f};
    k.rumble.on = false;
    standardDynamics(k);
    k.buses[3] = {-16, 2, 6, 120, 1, 1};
    return k;
}

// ---------------------------------------------------------------------------
Kit tala(const SampleLoader& load) {
    Kit k; k.name = "Teentaal"; k.bpm = 120; k.swing = .5f; k.cycle = teentaal(); k.seed = 16;
    LaneSpec dayan; dayan.name = "Dayan"; dayan.role = Role::Dayan; dayan.level = .7f; dayan.pan = .12f; dayan.bus = 3;
    for (int s = 0; s < 4; ++s) {
        ModalSpec m = body(Body::Tabla, 61, s == 2 ? 1.3f : 1.f, s == 3 ? .6f : .75f, s == 3 ? .3f : .15f);
        m.stroke = s;
        // Closed strokes are short, so they carry less energy; lift them to be heard in TiRaKiTa.
        dayan.voices[size_t(s)] = voice(modal(m, s == 3 ? 2.2f : 1.f));
    }
    dayan.reverbSend = .12f; dayan.variation = .25f;
    LaneSpec bayan; bayan.name = "Bayan"; bayan.role = Role::Bayan; bayan.level = .75f; bayan.pan = -.1f; bayan.bus = 3;
    ModalSpec ge = body(Body::Bayan, 40, .9f, .3f, .1f); ge.glide = -2; ge.glideTime = .12f;
    ModalSpec ke = body(Body::Bayan, 40, .07f, .5f, .35f); ke.stroke = 1;
    ModalSpec meend = ge; meend.stroke = 2; meend.glide = -5; meend.glideTime = .3f;
    bayan.voices[0] = voice(modal(ge)); bayan.voices[1] = voice(modal(ke, 1.8f)); bayan.voices[2] = voice(modal(meend));
    bayan.reverbSend = .1f; bayan.variation = .25f;
    LaneSpec manjira = lane("Manjira", Role::Bell, voice(modal(body(Body::Bell, 93, 1.6f, .95f, .15f))), .2f, .4f, 2);
    manjira.voices[1] = voice(modal(body(Body::Bell, 93, .15f, .9f, .2f)));
    manjira.reverbSend = .2f;
    auto boom = lane("Sam", Role::Kick, voice(synth(kickBody(29, 14, .04f, 1.4f)), sample(sampleSet(load,
        {"HDrumL_Hit_v3_rr1_Sum.wav", "HDrumL_Hit_v3_rr2_Sum.wav"}), .6f)), .55f, 0, 0);
    boom.rumbleSend = .4f; boom.reverbSend = .1f;
    auto shaker = lane("Shaker", Role::Shaker, voice(sample(sampleSet(load, {"Mid_ShakerHighFaster_Down_rr1.wav",
        "Mid_ShakerHighFaster_Down_rr2.wav", "Mid_ShakerHighFaster_Up_rr1.wav", "Mid_ShakerHighFaster_Up_rr2.wav"}), .8f, 1500)), .18f, -.45f, 1);
    boom.level = .41f;
    manjira.level = .17f;
    shaker.level = .42f;
    k.lanes = {dayan, bayan, manjira, boom, shaker};

    const Theka theka = thekaFor("Teentaal");
    const int steps = 64; // four steps per matra
    k.parts.reserve(4);
    auto base = [&](int laya) -> Part& {
        auto& p = k.parts.emplace_back(); p.name = "Theka";
        for (auto& l : p.lanes) l.length = 0;
        p.lanes[0].length = steps; p.lanes[1].length = steps;
        writeTheka(theka, laya, 4, p.lanes[0], p.lanes[1]);
        LanePattern m; m.length = steps;
        m.set(0, 1.f); m.set(16, .55f); m.set(32, .35f, 1); m.set(48, .55f);
        p.lanes[2] = m;
        return p;
    };
    Part& T1a = base(1);
    Part& T1b = k.parts.emplace_back(T1a); T1b.name = "Theka with sam";
    T1b.lanes[3].length = steps; T1b.lanes[3].set(0, .9f);
    Part& T2 = base(2); T2.name = "Dugun (double)";
    T2.lanes[3] = T1b.lanes[3];
    T2.lanes[4].length = steps;
    for (int i = 2; i < steps; i += 4) { T2.lanes[4].set(i, .5f); T2.lanes[4].steps[size_t(i)].probability = .7f; }
    Part& T3 = k.parts.emplace_back(T1b); T3.name = "Tihai";
    for (int i = 32; i < steps; ++i) { T3.lanes[0].steps[size_t(i)] = Step{}; T3.lanes[1].steps[size_t(i)] = Step{}; }
    T3.lanes[2].steps[32] = Step{}; T3.lanes[2].steps[48] = Step{};
    using B = Bol;
    const std::vector<Bol> phrase = {B::Ti, B::Rest, B::Ra, B::Rest, B::Ki, B::Rest, B::Ta, B::Rest, B::Dha, B::Rest, B::Rest, B::Rest};
    const Tihai t = buildTihai(phrase, 0, steps);
    writeBols(t.positions, t.bols, T3.lanes[0], T3.lanes[1], .9f);
    // The tihai's last Dha is the first stroke of the following theka: sam.
    k.song = {{0, 1}, {1, 1}, {2, 1}, {3, 1}, {1, 1}};

    k.delay = {1.f, .25f, true, 5000, 250, .05f, 1, .1f};
    k.reverb = {.6f, 1.9f, .5f, .02f, 1, .8f, 0};
    k.rumble = {true, 3.f, 110, .7f, 0, .2f};
    standardDynamics(k);
    k.buses[3] = {-15, 1.8f, 8, 150, 1, 1};
    k.master = .7f;
    return k;
}
} // namespace

std::vector<std::string> factoryKitNames() {
    return {"Organic drift", "Psychedelic 126", "Hypnotic 124", "Dub 120", "Organic 7-8", "Teentaal"};
}

Kit factoryKit(const std::string& name, const SampleLoader& load) {
    if (name == "Organic drift") return organicDrift(load);
    if (name == "Psychedelic 126") return psychedelic(load);
    if (name == "Hypnotic 124") return hypnotic(load);
    if (name == "Dub 120") return dub(load);
    if (name == "Organic 7-8") return organic(load);
    if (name == "Teentaal") return tala(load);
    return {};
}

Kit voiceTour(const Kit& source) {
    Kit k;
    k.name = source.name + " voices";
    k.bpm = 110; k.swing = .5f; k.cycle = fourFour(); k.seed = source.seed;
    k.lanes = source.lanes;
    for (auto& l : k.lanes) { l.delaySend = l.rumbleSend = 0; l.reverbSend = std::min(l.reverbSend, .05f); l.duck = 0; l.variation = 0; }
    k.delay.feedback = 0; k.delay.level = 0;
    k.reverb = {.4f, .9f, .5f, .01f, 1, .6f, 0};
    k.rumble.on = false;
    k.buses = source.buses; k.glue = source.glue;
    for (size_t l = 0; l < k.lanes.size(); ++l)
        for (int a = 0; a < 4; ++a) {
            const auto& v = k.lanes[l].voices[size_t(a)];
            const bool defined = v.layers[0].source != Source::Off || v.layers[1].source != Source::Off
                                 || v.layers[2].source != Source::Off;
            if (!defined) continue;
            Part p; p.name = k.lanes[l].name;
            for (auto& lp : p.lanes) lp.length = 0;
            p.lanes[l].length = 16;
            p.lanes[l].set(0, .45f, uint8_t(a)); p.lanes[l].set(4, .75f, uint8_t(a)); p.lanes[l].set(8, 1.f, uint8_t(a));
            k.parts.push_back(p);
            k.song.push_back({int(k.parts.size()) - 1, 1});
        }
    return k;
}
} // namespace optisynth::drum
