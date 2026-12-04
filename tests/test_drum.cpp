// Drum machine engine checks (request 229).
#include "../src/drum/drum_kits.h"
#include "../src/drum/drum_arrangement.h"
#include <cstdio>
#include <cstdlib>
#include <new>
#include <stdexcept>

static bool countAllocations = false;
static size_t allocations = 0;
void* operator new(std::size_t n) {
    if (countAllocations) ++allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

using namespace optisynth::drum;
namespace {
int checks = 0;
void check(bool ok, const char* why) { ++checks; if (!ok) throw std::runtime_error(why); }

// A decaying noise burst standing in for a recording.
SamplePtr synthetic(const std::string& name, float seconds = .3f, bool stereo = true, double rate = 44100) {
    auto b = std::make_shared<SampleBuffer>();
    b->name = name; b->rate = rate;
    const size_t n = size_t(seconds * float(rate));
    b->left.resize(n); if (stereo) b->right.resize(n);
    Rng rng(uint32_t(name.size()) * 31u + 7u);
    for (size_t i = 0; i < n; ++i) {
        const float env = std::exp(-float(i) / float(rate) * 18.f);
        b->left[i] = rng.bi() * env;
        if (stereo) b->right[i] = rng.bi() * env;
    }
    b->onset = 1; b->peak = 1;
    return b;
}
SampleLoader stubLoader() {
    return [](const std::string& name) { return synthetic(name); };
}
std::vector<float> renderVoice(const VoiceSpec& v, float seconds, float velocity = .9f, Macros m = {}) {
    Voice voice;
    Hit hit; hit.velocity = velocity; hit.seed = 3;
    voice.trigger(v, m, hit);
    const size_t n = size_t(seconds * kRate);
    std::vector<float> l(n), r(n);
    for (size_t p = 0; p < n; p += 64) voice.render(l.data() + p, r.data() + p, int(std::min<size_t>(64, n - p)));
    return l;
}
float peakOf(const std::vector<float>& x) { float p = 0; for (float v : x) p = std::max(p, std::abs(v)); return p; }
bool finite(const std::vector<float>& x) { for (float v : x) if (!std::isfinite(v)) return false; return true; }
float magnitudeAt(const std::vector<float>& x, float hz, size_t start = 0, size_t length = 9600) {
    double re = 0, im = 0;
    length = std::min(length, x.size() - start);
    for (size_t i = 0; i < length; ++i) {
        const double w = .5 - .5 * std::cos(2 * M_PI * double(i) / double(length));
        const double ph = 2 * M_PI * double(hz) * double(i) / double(kRate);
        re += x[start + i] * w * std::cos(ph); im -= x[start + i] * w * std::sin(ph);
    }
    return float(std::sqrt(re * re + im * im));
}
float strongestBetween(const std::vector<float>& x, float lo, float hi, size_t start = 0) {
    float best = 0, at = lo;
    for (float hz = lo; hz <= hi; hz *= 1.005f) { const float m = magnitudeAt(x, hz, start); if (m > best) { best = m; at = hz; } }
    return at;
}
LayerSpec modalLayer(Body b, float note, int stroke = 0) {
    LayerSpec l; l.source = Source::Modal; l.modal.body = b; l.modal.note = note; l.modal.stroke = stroke;
    l.modal.decay = b == Body::Frame || b == Body::Pakhawaj ? 1.f : .8f;
    return l;
}
VoiceSpec only(LayerSpec l) { VoiceSpec v; v.layers[0] = std::move(l); return v; }

void generators() {
    const auto e = euclid(3, 8);
    check(e[0] && e[3] && e[6] && std::count(e.begin(), e.end(), true) == 3, "Euclid 3 of 8 is the tresillo");
    const auto r = euclid(3, 8, 1);
    check(r[1] && r[4] && r[7], "Euclid rotation moves every hit");
    const auto five = euclid(5, 16);
    check(std::count(five.begin(), five.end(), true) == 5, "Euclid places exactly k hits");
    check(realignSteps({16, 5}) == 80, "5 against 16 realigns after 80 steps (5 bars)");
    check(realignSteps({16, 12, 5, 7}) == 1680, "Several odd lanes realign at their least common multiple");

    const Cycle t = teentaal();
    check(t.khali(8) && t.khali(11) && !t.khali(0) && !t.khali(12), "Teentaal's third vibhag is khali");
    const Cycle s = sevenEight();
    check(s.groupStart(2) && s.groupStart(4) && !s.groupStart(3) && s.beats() == 3.5f, "7/8 groups 2+2+3");
    check(rupak().khali(0), "Rupak begins on khali");

    // Tihai lands on sam in Teentaal, Jhaptaal and Rupak (acceptance example).
    using B = Bol;
    const std::vector<Bol> longPhrase = {B::Ti, B::Rest, B::Ra, B::Rest, B::Ki, B::Rest, B::Ta, B::Rest, B::Dha, B::Rest, B::Rest, B::Rest};
    const std::vector<Bol> shortPhrase = {B::Ti, B::Ra, B::Ki, B::Ta, B::Dha, B::Rest};
    struct Case { Cycle c; std::vector<Bol> phrase; int gap; };
    for (const auto& c : {Case{teentaal(), longPhrase, 0}, Case{jhaptaal(), longPhrase, 2}, Case{rupak(), shortPhrase, 1}}) {
        const int steps = c.c.stepsAt(.25f);
        const Tihai th = buildTihai(c.phrase, c.gap, steps);
        check(th.start >= 0, "The tihai starts inside the cycle");
        check(!th.positions.empty() && th.positions.back() == steps, "The tihai's last stroke lands on sam");
        check(th.bols.back() == B::Dha, "The landing stroke is Dha");
        const int period = int(c.phrase.size()) + c.gap;
        const int per = int(th.positions.size()) / 3;
        check(int(th.positions.size()) == per * 3 && th.positions[size_t(per)] - th.positions[0] == period,
              "The phrase repeats three times at equal spacing");
    }
    LanePattern dayan, bayan;
    dayan.length = bayan.length = 64;
    writeTheka(thekaFor("Teentaal"), 1, 4, dayan, bayan);
    bool khaliClear = true;
    for (int i = 33; i < 48; ++i) khaliClear = khaliClear && !bayan.steps[size_t(i)].on();
    check(khaliClear && bayan.steps[32].on(), "Khali vibhag (Dha Tin Tin Ta): the bayan rests after its first Dha");
    check(dayan.steps[0].on() && bayan.steps[0].on() && dayan.hits() == 16, "Theka: Dha on sam, one stroke per matra");
    check(dayan.steps[0].velocity > dayan.steps[4].velocity, "Sam is accented");
    LanePattern d2, b2; d2.length = b2.length = 64;
    writeTheka(thekaFor("Teentaal"), 2, 4, d2, b2);
    check(d2.hits() == 32 && d2.steps[2].on(), "Dugun plays two bols per matra");

    const auto hats = hatGroup(fourFour(), HatStyle::OffBeat, {});
    int closed = 0, open = 0;
    for (const auto& st : hats.steps) { closed += st.on() && st.artic == kClosed; open += st.on() && st.artic == kOpen; }
    check(closed == 3 && open == 1, "Off-beat hats: three closed and the open hat on the last off-beat");
    const auto contour = hatGroup(fourFour(), HatStyle::Contour, {});
    check(contour.steps[2].velocity > contour.steps[1].velocity && contour.steps[14].artic == kOpen
          && contour.steps[15].on(), "Contour hats lean on off-beats and close the open hat");
    const auto kick = idiom(Role::Kick, fourFour());
    check(kick.hits() == 4 && kick.steps[12].on(), "Kick idiom: four on the floor");
    const auto shaker = idiom(Role::Shaker, fourFour());
    check(shaker.steps[3].velocity > shaker.steps[4].velocity, "Shaker accents every third sixteenth");

    // Delay awareness.
    EchoSpec echo{3, .5f, .8f, 6};
    LanePattern base; base.set(0, 1);
    const auto map = echoMap(base, echo);
    check(std::abs(map[3] - .8f) < 1e-5f && std::abs(map[6] - .4f) < 1e-5f, "Echoes land every delay time, falling by the feedback");
    LanePattern leave = base;
    placeWithDelay(leave, {3, 6, 9, 5, 10}, 2, .8f, echo, DelayMode::LeaveRoom, 1);
    check(!leave.steps[3].on() && !leave.steps[6].on() && leave.hits() == 3, "Leave room skips steps under strong echoes");
    LanePattern completes;
    placeWithDelay(completes, {0, 4, 8}, 2, .8f, echo, DelayMode::EchoCompletes, 1);
    bool clear = true;
    for (int i = 0; i < 16; ++i)
        if (completes.steps[size_t(i)].on())
            for (int k = 1; k <= 2; ++k) clear = clear && !completes.steps[size_t((i + 3 * k) % 16)].on();
    check(completes.hits() == 2 && clear, "Echo completes: the first two bounces fall on empty steps");
}

void voices() {
    // Every body sounds, stays finite and lands in a sane level range.
    for (Body b : {Body::Membrane, Body::Tabla, Body::Bayan, Body::Bar, Body::Wood, Body::Bell, Body::Plate,
                   Body::Vessel, Body::Metal, Body::Frame, Body::Pakhawaj}) {
        const auto out = renderVoice(only(modalLayer(b, 52)), .6f);
        check(finite(out), "Modal bodies are finite");
        const float p = peakOf(out);
        check(p > .02f && p < 3.f, "Modal bodies produce a usable level");
    }
    const auto tom = renderVoice(only(modalLayer(Body::Membrane, 45)), .5f);
    const float f0 = strongestBetween(tom, 60, 400, 2400);
    check(std::abs(f0 - 110.f) < 6.f, "Membrane fundamental follows the note");
    auto na = modalLayer(Body::Tabla, 61, 0); na.modal.decay = 1;
    const auto naOut = renderVoice(only(na), .5f);
    const float sa = midiHz(61);
    check(magnitudeAt(naOut, 2 * sa, 4800) > magnitudeAt(naOut, sa, 4800), "Na damps the tabla fundamental");
    auto tun = modalLayer(Body::Tabla, 61, 2); tun.modal.decay = 1;
    const auto tunOut = renderVoice(only(tun), .5f);
    check(magnitudeAt(tunOut, sa, 4800) > magnitudeAt(tunOut, 2 * sa, 4800), "Tun rings the fundamental");
    auto glide = modalLayer(Body::Membrane, 45); glide.modal.glide = 7; glide.modal.glideTime = .08f;
    const auto glideOut = renderVoice(only(glide), .6f, 1.f);
    check(strongestBetween(glideOut, 60, 400, 0) > strongestBetween(glideOut, 60, 400, 14400), "Tension glide falls to the note");

    SynthSpec k; k.note = 33; k.pitchEnv = 24; k.pitchTime = .02f; k.decay = .5f;
    LayerSpec kl; kl.source = Source::Synth; kl.synth = k;
    const auto kickOut = renderVoice(only(kl), .5f);
    check(finite(kickOut) && peakOf(kickOut) > .3f, "Synth kick sounds");
    check(std::abs(strongestBetween(kickOut, 30, 200, 9600) - midiHz(33)) < 4.f, "Kick settles on its note after the sweep");
    SynthSpec hat; hat.wave = Wave::Metal; hat.note = 81; hat.filterOscillator = true; hat.filter = FilterMode::High;
    hat.cutoff = 7000; hat.decay = .05f; hat.noise = .3f; hat.noiseDecay = .04f;
    LayerSpec hl; hl.source = Source::Synth; hl.synth = hat;
    const auto hatOut = renderVoice(only(hl), .2f);
    check(finite(hatOut) && peakOf(hatOut) > .02f, "Metal hat sounds");
    check(magnitudeAt(hatOut, 9000, 0, 4800) > 4 * magnitudeAt(hatOut, 300, 0, 4800), "Metal hat is bright");
    SynthSpec clap; clap.oscillator = 0; clap.noise = 1; clap.noiseShape = NoiseShape::Clap; clap.noiseDecay = .2f;
    clap.cutoff = 1200; clap.resonance = 1.1f;
    LayerSpec cl; cl.source = Source::Synth; cl.synth = clap;
    const auto clapOut = renderVoice(only(cl), .4f);
    float early = 0, gap = 0;
    for (int i = 0; i < 200; ++i) early = std::max(early, std::abs(clapOut[size_t(400 + i)]));
    for (int i = 0; i < 60; ++i) gap = std::max(gap, std::abs(clapOut[size_t(330 + i)]));
    check(early > gap * 1.5f, "Clap noise has separate hand contacts");

    // Samples: velocity layers, round robin, pitch and reverse.
    SampleSet set;
    for (const char* n : {"a", "bb", "ccc", "dddd"}) set.files.push_back(synthetic(n));
    set.velocityLayers = 2;
    check(set.choose(.2f, 0)->name == "a" && set.choose(.2f, 1)->name == "bb", "Round robin inside the soft layer");
    check(set.choose(.9f, 0)->name == "ccc" && set.choose(.9f, 3)->name == "dddd", "Loud hits use the loud layer");
    LayerSpec sl; sl.source = Source::Sample; sl.sample.set.files = {synthetic("one", .3f)};
    auto plain = renderVoice(only(sl), .6f);
    sl.sample.tune = 12;
    auto up = renderVoice(only(sl), .6f);
    auto lastSound = [](const std::vector<float>& x) { size_t last = 0; for (size_t i = 0; i < x.size(); ++i) if (std::abs(x[i]) > 1e-6f) last = i; return last; };
    check(std::abs(float(lastSound(up)) / float(lastSound(plain)) - .5f) < .03f, "An octave up plays the file in half the time");
    sl.sample.tune = 0; sl.sample.reverse = true;
    auto reversed = renderVoice(only(sl), .6f);
    check(peakOf(reversed) > .1f && std::abs(reversed[100]) < std::abs(reversed[size_t(lastSound(reversed) - 200)]) + .5f,
          "Reverse playback sounds");

    // Mixed: noise from a recording rings the body at its pitch.
    LayerSpec mx; mx.source = Source::Mixed; mx.modal.body = Body::Membrane; mx.modal.note = 57; mx.modal.decay = .8f;
    mx.modal.direct = 0; mx.sample.set.files = {synthetic("burst", .05f, false)};
    const auto mixedOut = renderVoice(only(mx), .6f);
    check(finite(mixedOut) && peakOf(mixedOut) > .02f, "A sample excites the modal body");
    check(std::abs(strongestBetween(mixedOut, 120, 400, 4800) - 220.f) < 10.f, "The excited body rings at its own pitch");
    mx.sample.set.files.clear();
    check(peakOf(renderVoice(only(mx), .3f)) > .005f, "Without a sample, Mixed falls back to a noise exciter");

    // Macros change sound in the expected direction.
    SynthSpec n; n.oscillator = 0; n.noise = 1; n.noiseDecay = .3f; n.filter = FilterMode::Low; n.cutoff = 2000;
    LayerSpec nl; nl.source = Source::Synth; nl.synth = n;
    Macros bright; bright.tone = 1;
    Macros dark; dark.tone = -1;
    const auto b1 = renderVoice(only(nl), .2f, .9f, bright), d1 = renderVoice(only(nl), .2f, .9f, dark);
    check(magnitudeAt(b1, 6000, 0, 4800) > 3 * magnitudeAt(d1, 6000, 0, 4800), "Tone brightens");
    Macros longer; longer.decay = 1;
    const auto shortTom = renderVoice(only(modalLayer(Body::Membrane, 45)), 1.5f);
    const auto longTom = renderVoice(only(modalLayer(Body::Membrane, 45)), 1.5f, .9f, longer);
    auto tail = [](const std::vector<float>& x) { float e = 0; for (size_t i = 48000; i < x.size(); ++i) e += x[i] * x[i]; return e; };
    check(tail(longTom) > 4 * tail(shortTom), "Decay lengthens");
}

Kit testKit() {
    Kit k; k.name = "test"; k.bpm = 120; k.cycle = fourFour(); k.seed = 5;
    SynthSpec s; s.note = 40; s.decay = .2f;
    LaneSpec a; a.name = "A"; a.voices[0].layers[0].source = Source::Synth; a.voices[0].layers[0].synth = s;
    LaneSpec b = a; b.name = "B";
    k.lanes = {a, b};
    Part p;
    p.lanes[0] = idiom(Role::Kick, k.cycle);
    p.lanes[1].length = 5; p.lanes[1].set(0, .8f);
    k.parts = {p};
    k.song = {{0, 6}};
    return k;
}

std::vector<HitEvent> eventsOf(Kit k, int block, std::vector<float>* out = nullptr) {
    Machine m(std::move(k));
    std::vector<HitEvent> log;
    m.recordHits(&log);
    const size_t frames = size_t(m.kit().songBeats() * 60.0 / double(m.kit().bpm) * kRate);
    std::vector<float> l(frames), r(frames);
    for (size_t p = 0; p < frames; p += size_t(block)) m.render(l.data() + p, r.data() + p, int(std::min<size_t>(size_t(block), frames - p)));
    if (out) *out = l;
    return log;
}

void conditionalRim() {
    Kit k = factoryKit("Organic drift", stubLoader());
    k.parts.resize(1);
    k.song = {{0,4,false}};
    auto& lane = k.parts[0].lanes[2];
    lane.length = 16;
    lane.set(14,.54f);
    auto& step = lane.steps[14];
    step.of = step.every = 4;
    step.ratchet = 2;
    step.lastRepeatSend = true;
    step.send = .85f;
    step.macro[1] = -.7f;
    auto times = [](const auto& log,int laneIndex) {
        std::vector<double> t;
        for(const auto& e:log)if(e.lane==laneIndex)t.push_back(e.beat);
        return t;
    };
    const auto played = eventsOf(k,127);
    check(times(played,2)==std::vector<double>({15.5,15.625}), "Tak answers on the last cycle, with two distinct strikes");
    step.muted = true;
    lane.evolve.euclidMin = lane.evolve.euclidMax = 16;
    auto muted = eventsOf(k,512);
    check(std::none_of(muted.begin(),muted.end(),[](const auto& e){return e.lane==2&&e.step==14;}),
          "Muted step suppresses a generated Euclidean hit at that position");
    check(times(played,0)==times(muted,0),"Editing the answering lane keeps the doum placement");
    auto old=parseArrangement("optidrummer 1\npart 0 A\nstep 0 0 0 0.5 1 0 2 0 1 4 0 0 0.4 0 0 0 0 0 0\nsong 0 4 0\n");
    const auto& legacy=old.parts[0].lanes[0].steps[0];
    check(legacy.on()&&!legacy.lastRepeatSend&&legacy.of==4&&legacy.ratchet==2,"Existing patch keeps its original throw and condition");
}

void sequencer() {
    // Polymeter: a 5-step lane against a 16-step kick realigns after five bars.
    const auto log = eventsOf(testKit(), 512);
    std::vector<double> together;
    for (const auto& e : log)
        if (e.lane == 1)
            for (const auto& k : log)
                if (k.lane == 0 && k.step == 0 && std::abs(k.beat - e.beat) < 1e-9) together.push_back(e.beat);
    check(together.size() == 2 && together[0] == 0 && std::abs(together[1] - 20) < 1e-9,
          "5 against 16 meets at the bar line only every five bars");
    // Scheduling does not depend on the audio block size.
    std::vector<float> a, b, c;
    const auto l1 = eventsOf(testKit(), 512, &a), l2 = eventsOf(testKit(), 37, &b), l3 = eventsOf(testKit(), 512, &c);
    bool same = l1.size() == l2.size();
    for (size_t i = 0; same && i < l1.size(); ++i) same = l1[i].lane == l2[i].lane && std::abs(l1[i].beat - l2[i].beat) < 1e-12;
    check(same, "Events are identical at any block size");
    check(a == c, "Rendering is deterministic");
    double diff = 0, ref = 0;
    for (size_t i = 0; i < a.size(); ++i) { diff += double(a[i] - b[i]) * (a[i] - b[i]); ref += double(a[i]) * a[i]; }
    check(diff < ref * 1e-6, "Audio matches across block sizes");

    // Swing delays odd sixteenths; ratchets, conditions, fills and probability.
    Kit k = testKit();
    k.swing = .66f;
    k.parts[0].lanes[0] = LanePattern{};
    for (int i = 0; i < 16; ++i) k.parts[0].lanes[0].set(i, .8f);
    k.parts[0].lanes[0].steps[4].ratchet = 3;
    k.parts[0].lanes[1] = LanePattern{};
    k.parts[0].lanes[1].set(0, .8f); k.parts[0].lanes[1].steps[0].every = 1; k.parts[0].lanes[1].steps[0].of = 2;
    k.parts[0].lanes[1].set(8, .8f); k.parts[0].lanes[1].steps[8].fill = true;
    k.parts[0].lanes[1].set(4, .8f); k.parts[0].lanes[1].steps[4].probability = .5f;
    k.song = {{0, 4}, {0, 2, true}};
    const auto ev = eventsOf(k, 256);
    bool swung = false, straight = false;
    int ratchets = 0, conditioned = 0, fills = 0, chance = 0;
    float lastRatchet = 0; bool rising = true;
    for (const auto& e : ev) {
        if (e.lane == 0 && e.step == 1 && e.beat < 4) swung = std::abs(e.beat - (.25 + .08)) < 1e-6;
        if (e.lane == 0 && e.step == 2 && e.beat < 4) straight = std::abs(e.beat - .5) < 1e-9;
        if (e.lane == 0 && e.step == 4 && e.beat < 4) { ++ratchets; rising = rising && e.velocity > lastRatchet; lastRatchet = e.velocity; }
        if (e.lane == 1 && e.step == 0) ++conditioned;
        if (e.lane == 1 && e.step == 8) ++fills;
        if (e.lane == 1 && e.step == 4) ++chance;
    }
    check(swung && straight, "Swing 66% moves odd sixteenths by a third of a sixteenth");
    check(ratchets == 3 && rising, "A ratchet of 3 plays three rising hits in its step");
    check(conditioned == 3, "Condition 1:2 plays on every other loop");
    check(fills == 2, "Fill steps play only in fill entries");
    check(chance > 0 && chance < 30, "Probability thins a step");
    check(eventsOf(k, 256).size() == ev.size(), "Probability is repeatable");

    // Choke: a closed hat silences the ringing open hat.
    Kit h; h.bpm = 120; h.cycle = fourFour();
    SynthSpec open; open.oscillator = 0; open.noise = 1; open.noiseDecay = 1.5f; open.filter = FilterMode::High; open.cutoff = 6000;
    SynthSpec shut = open; shut.noiseDecay = .03f;
    LaneSpec hats; hats.mono = true;
    hats.voices[kOpen].layers[0].source = Source::Synth; hats.voices[kOpen].layers[0].synth = open;
    hats.voices[kClosed].layers[0].source = Source::Synth; hats.voices[kClosed].layers[0].synth = shut;
    h.lanes = {hats};
    Part hp; hp.lanes[0].set(0, .9f, kOpen); hp.lanes[0].set(2, .9f, kClosed);
    Part solo; solo.lanes[0].set(0, .9f, kOpen);
    h.parts = {hp}; h.song = {{0, 1}};
    Kit h2 = h; h2.parts = {solo};
    std::vector<float> choked, ringing;
    eventsOf(h, 256, &choked); eventsOf(h2, 256, &ringing);
    auto energy = [](const std::vector<float>& x, size_t from, size_t to) { double e = 0; for (size_t i = from; i < to; ++i) e += double(x[i]) * x[i]; return e; };
    const size_t closedAt = size_t(.5 * 60.0 / 120.0 * kRate);
    check(energy(choked, closedAt + 4800, closedAt + 24000) < .05 * energy(ringing, closedAt + 4800, closedAt + 24000),
          "A closed hat chokes the open hat");
}


// Request 230: evolving patterns, shifting sounds and textures.
Kit singleLane(LanePattern p, LaneSpec lane, int bars, float bpm = 120) {
    Kit k; k.bpm = bpm; k.cycle = fourFour(); k.seed = 9;
    k.lanes = {std::move(lane)};
    Part part; part.lanes[0] = std::move(p);
    k.parts = {part}; k.song = {{0, bars}};
    return k;
}
LaneSpec sineLane(float note = 60, float decay = .15f) {
    LaneSpec l; SynthSpec s; s.note = note; s.decay = decay;
    l.voices[0].layers[0].source = Source::Synth; l.voices[0].layers[0].synth = s;
    l.variation = 0;
    return l;
}
void evolving() {
    // Rotation: every two loops the figure moves one step later.
    LanePattern r; r.set(0, .8f); r.evolve.rotateEvery = 2; r.evolve.rotateBy = 1;
    const auto rot = eventsOf(singleLane(r, sineLane(), 6), 256);
    std::vector<double> offsets;
    for (const auto& e : rot) offsets.push_back(std::fmod(e.beat, 4.0));
    check(offsets.size() == 6 && offsets[0] == 0 && offsets[1] == 0 && std::abs(offsets[2] - .25) < 1e-9
          && std::abs(offsets[4] - .5) < 1e-9, "Rotation moves the figure every two loops");
    // Live Euclid: the hit count per loop follows its swell between the limits.
    LanePattern e; e.length = 16; e.evolve.euclidMin = 2; e.evolve.euclidMax = 6; e.evolve.euclidPeriod = 8;
    const auto ev = eventsOf(singleLane(e, sineLane(), 8), 256);
    std::array<int, 8> perBar{};
    for (const auto& h : ev) ++perBar[size_t(int(h.beat / 4.0))];
    bool follows = true;
    for (int bar = 0; bar < 8; ++bar) follows = follows && perBar[size_t(bar)] == evolvedHits(e.evolve, bar * 4.0, 4.0);
    check(follows && perBar[0] == 2 && perBar[4] == 6, "Live Euclid swells from 2 to 6 hits and back");
    // Density: hits thin out at the quiet point of the swell.
    LanePattern d; for (int i = 0; i < 16; ++i) d.set(i, .7f);
    d.evolve.density = .9f; d.evolve.densityPeriod = 8;
    const auto dv = eventsOf(singleLane(d, sineLane(), 8), 256);
    int thin = 0, full = 0;
    for (const auto& h : dv) { if (h.beat < 4) ++thin; else if (h.beat >= 16 && h.beat < 20) ++full; }
    check(thin < 6 && full > 12, "Density swells from sparse to full");

    // Drift is bounded, repeatable and different for each target.
    Drift drift; drift.period = 4; drift.wander = .5f;
    bool bounded = true; float a = Machine::driftValue(drift, 1.3, 2), b = Machine::driftValue(drift, 1.3, 3);
    for (double t = 0; t < 40; t += .07) for (uint32_t k = 0; k < 8; ++k) {
        const float v = Machine::driftValue(drift, t, k); bounded = bounded && v >= -1.0001f && v <= 1.0001f;
    }
    check(bounded && a != b && a == Machine::driftValue(drift, 1.3, 2), "Drift stays in range, repeats and differs per target");

    // A timbre sequence retunes successive hits: 0 then +12 semitones.
    LaneSpec seqLane = sineLane(57, .3f);
    seqLane.timbre.length = 2; seqLane.timbre.macros[1][0] = 12;
    LanePattern q; q.set(0, .8f); q.set(8, .8f);
    std::vector<float> out;
    eventsOf(singleLane(q, seqLane, 1), 256, &out);
    const size_t second = size_t(2.0 * 60.0 / 120.0 * kRate);
    check(std::abs(strongestBetween(out, 150, 1000, 480) - 220.f) < 8.f
          && std::abs(strongestBetween(out, 150, 1000, second + 480) - 440.f) < 12.f, "The timbre sequence retunes each hit in turn");
    // It can also choose the articulation.
    LaneSpec arts = sineLane(57, .3f);
    arts.voices[1] = arts.voices[0]; arts.voices[1].layers[0].synth.note = 64;
    arts.timbre.length = 2; arts.timbre.artic[1] = 1;
    eventsOf(singleLane(q, arts, 1), 256, &out);
    check(std::abs(strongestBetween(out, 150, 1000, second + 480) - midiHz(64)) < 10.f, "The timbre sequence switches articulation");
    q.steps[8].lockArtic = true;
    eventsOf(singleLane(q, arts, 1), 127, &out);
    check(std::abs(strongestBetween(out, 150, 1000, second + 480) - midiHz(57)) < 10.f,
          "The hit's fixed stroke overrides a sequence selecting a different articulation");

    // A step lock offsets one hit's macros.
    LanePattern locked = q; locked.steps[8].macro[0] = 7;
    eventsOf(singleLane(locked, sineLane(57, .3f), 1), 256, &out);
    check(std::abs(strongestBetween(out, 150, 1000, second + 480) - midiHz(64)) < 10.f, "A step lock retunes its hit");

    // Scatter: a cloud of strikes gives several onsets in its window.
    auto onsets = [](const std::vector<float>& x, size_t window) {
        int count = 0; float env = 0, last = 0;
        for (size_t i = 0; i < window && i < x.size(); i += 48) {
            float peak = 0; for (size_t j = i; j < i + 48 && j < x.size(); ++j) peak = std::max(peak, std::abs(x[j]));
            env = peak; if (env > last * 1.8f && env > .01f) ++count; last = env;
        }
        return count;
    };
    ModalSpec bead; bead.body = Body::Wood; bead.note = 90; bead.decay = .04f; bead.hardness = .95f;
    LayerSpec one; one.source = Source::Modal; one.modal = bead;
    LayerSpec cloud = one; cloud.modal.scatter = 9; cloud.modal.spread = 80;
    check(onsets(renderVoice(only(cloud), .2f), 6000) >= 4 && onsets(renderVoice(only(one), .2f), 6000) <= 1,
          "Scattered strikes rattle like seeds");
    SynthSpec grains; grains.oscillator = 0; grains.noise = 1; grains.noiseShape = NoiseShape::Scatter;
    grains.scatter = 7; grains.spread = 120; grains.noiseDecay = .006f; grains.filter = FilterMode::High; grains.cutoff = 4000;
    LayerSpec dl; dl.source = Source::Synth; dl.synth = grains;
    check(onsets(renderVoice(only(dl), .3f), 7200) >= 3, "Dust scatters short bursts");

    // Pan spread places hits differently in the stereo field.
    LaneSpec wide = sineLane(60, .1f); wide.panSpread = 1;
    LanePattern four; for (int i = 0; i < 16; i += 4) four.set(i, .8f);
    Machine m(singleLane(four, wide, 1));
    std::vector<float> l(size_t(kRate * 2)), rr(l.size());
    for (size_t p = 0; p < l.size(); p += 256) m.render(l.data() + p, rr.data() + p, int(std::min<size_t>(256, l.size() - p)));
    std::vector<float> balance;
    for (int h = 0; h < 4; ++h) {
        double el = 0, er = 0; const size_t at = size_t(h) * 12000;
        for (size_t i = at; i < at + 4000; ++i) { el += double(l[i]) * l[i]; er += double(rr[i]) * rr[i]; }
        balance.push_back(float(el / (el + er + 1e-12)));
    }
    check(*std::max_element(balance.begin(), balance.end()) - *std::min_element(balance.begin(), balance.end()) > .2f,
          "Pan spread moves hits across the stereo field");
}

void kits() {
    for(const auto& name:factoryKitNames()){
        auto kit=factoryKit(name,stubLoader());
        std::vector<Role> roles;
        for(const auto& l:kit.lanes)roles.push_back(l.role);
        for(auto mode:{Variation::GhostAnswers,Variation::InterlockingTops,Variation::DubThrows,Variation::Tihai}){
            for(uint32_t seed:{1u,266u,0xffffffffu}){
                auto part=kit.parts.front();
                auto repeat=part;
                const bool made=varyPart(part,mode,roles,kit.cycle,kit.delay.beats,seed);
                check(made==varyPart(repeat,mode,roles,kit.cycle,kit.delay.beats,seed) && part.lanes==repeat.lanes,"Seed reproduces the same written steps");
                if(!made)continue;
                int changed=0;
                for(size_t l=0;l<roles.size();++l)changed+=!(part.lanes[l]==kit.parts.front().lanes[l]);
                check(changed==(mode==Variation::Tihai?2:1),"Only response lanes are rewritten");
                if(mode==Variation::Tihai)check(part.lanes[0].steps[0].on()&&part.lanes[1].steps[0].on(),"Both hands land on sam");
                else for(size_t l=0;l<roles.size();++l)if(roles[l]==Role::Kick||roles[l]==Role::Doum)
                    check(part.lanes[l]==kit.parts.front().lanes[l],"Bass anchor survives variation exactly");
                auto arr=factoryArrangement(kit);arr.parts[0]=part;validate(arr);
                check(parseArrangement(arrangementText(arr))==arr,"Written variation survives save and load");
            }
        }
    }
    {
        auto kit=factoryKit("Organic drift",stubLoader());
        auto part=kit.parts.front();const auto before=part;
        std::vector<Role> roles;for(const auto& lane:kit.lanes)roles.push_back(lane.role);
        std::vector<bool> audible(roles.size(),true);audible[5]=false; // muted Seeds, Shaker still plays
        check(varyPart(part,Variation::InterlockingTops,roles,kit.cycle,kit.delay.beats,266,audible)
              && part.lanes[5]==before.lanes[5] && !(part.lanes[7]==before.lanes[7]),"Tops choose an audible shaker and preserve the muted lane");
        audible.assign(roles.size(),false);
        check(!varyPart(part,Variation::DubThrows,roles,kit.cycle,kit.delay.beats,266,audible),"Unavailable responses stay disabled when all targets are muted");
    }
    check(factoryKitNames().size() == 6 && factoryKitNames()[0] == "Organic drift", "Six factory kits, organic first");
    for (const auto& name : factoryKitNames()) {
        Kit k = factoryKit(name, stubLoader());
        check(!k.lanes.empty() && !k.song.empty() && k.songBeats() > 0, "Kit has lanes and a song");
        Machine m(k);
        const size_t frames = size_t(kRate * 6);
        std::vector<float> l(frames), r(frames);
        allocations = 0; countAllocations = true;
        for (size_t p = 0; p < frames; p += 512) m.render(l.data() + p, r.data() + p, int(std::min<size_t>(512, frames - p)));
        countAllocations = false;
        check(allocations == 0, "Playback allocates nothing");
        check(finite(l) && finite(r), "Kits render finite audio");
        const float p = std::max(peakOf(l), peakOf(r));
        check(p > .03f && p <= dbGain(k.ceiling) + 1e-4f, "Kits play below the ceiling");
        const Kit tour = voiceTour(k);
        check(tour.parts.size() >= k.lanes.size(), "The voice tour plays every lane");
    }
    // The tihai part's last stroke is the first Dha of the next theka (sam).
    const Kit t = factoryKit("Teentaal", stubLoader());
    std::vector<HitEvent> log;
    Machine m(t); m.recordHits(&log);
    std::vector<float> l(size_t(kRate * 33)), r(l.size());
    for (size_t p = 0; p < l.size(); p += 512) m.render(l.data() + p, r.data() + p, int(std::min<size_t>(512, l.size() - p)));
    bool tihaiThirdPhrase = false, samAfter = false;
    for (const auto& e : log) {
        if (e.part == 3 && e.lane == 0 && e.step == 62) tihaiThirdPhrase = true;
        if (e.lane == 1 && std::abs(e.beat - 64.0) < 1e-9 && e.part == 1) samAfter = true;
    }
    check(tihaiThirdPhrase && samAfter, "The tihai runs to the end of the cycle and the bayan lands on sam");
}
} // namespace

int main() {
    try {
        generators();
        voices();
        sequencer();
        conditionalRim();
        evolving();
        kits();
        std::printf("%d drum machine checks passed\n", checks);
        return 0;
    } catch (const std::exception& e) {
        countAllocations = false;
        std::fprintf(stderr, "FAIL after %d checks: %s\n", checks, e.what());
        return 1;
    }
}
