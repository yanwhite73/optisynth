// Request 167: Weft hosts the unchanged Plaits DSP. These checks hold the host to the behaviour
// the Plaits manual and firmware (plaits.cc, ui.cc, voice.cc, settings.cc) document.
#include "../src/modular/macro_oscillator.h"
#include "../src/modular/firmware_host.h"
#include "plaits/dsp/voice.h"
#include "stmlib/utils/buffer_allocator.h"
#include <chrono>

static void macroOscillatorChecks() {
    using Settings = std::vector<std::pair<std::string, float>>;
    enum { ModelCv, TimbreCv, FmCv, MorphCv, HarmoCv, Trig, Level, VOct, Notes, Inputs };
    struct Take { std::vector<float> out, aux; std::vector<int> engine; };
    struct Hit { double at, until; int midi; };
    using Feed = std::function<void(int, std::array<std::array<float, quantum>, Inputs>&)>;
    // Render seconds. Notes start at `at` and are held until `until`; patched lists wired inputs.
    auto render = [](Settings settings, std::vector<int> patched, double seconds, std::vector<Hit> hits,
                     Feed feed = {}, bool watch = false) {
        Take take;
        auto unit = makeAnalog({"weft", "osc.macro", std::move(settings)}, {});
        patched.resize(Inputs, 0);
        unit->patched(patched);
        std::array<std::array<float, quantum>, Inputs> in{};
        std::array<float, quantum> out{}, aux{};
        const float* inputs[Inputs];
        for (int i = 0; i < Inputs; ++i) inputs[i] = in[size_t(i)].data();
        float* dst[]{out.data(), aux.data()};
        const int total = int(seconds * 48000) / quantum * quantum;
        if (watch) { allocations = 0; watchAllocations = true; }
        for (int pos = 0; pos < total; pos += quantum) {
            for (auto& channel : in) channel.fill(0);
            if (feed) feed(pos, in);
            Note note;
            for (const auto& h : hits) {
                const int start = int(h.at * 48000) / quantum * quantum, end = int(h.until * 48000);
                if (pos >= start && pos < end) note = {h.midi, .8f, true, pos == start};
            }
            unit->process({quantum, note, inputs, dst, inputs, dst});
            if (!watch) {
                take.out.insert(take.out.end(), out.begin(), out.end());
                take.aux.insert(take.aux.end(), aux.begin(), aux.end());
                take.engine.push_back(int(unit->controls->meters[kWeftActiveEngine].load()) - 1);
            }
        }
        if (watch) { watchAllocations = false; check(allocations == 0, "Weft renders without allocation"); }
        return take;
    };
    auto slice = [](const std::vector<float>& x, double from, double to) {
        return std::vector<float>(x.begin() + long(from * 48000), x.begin() + long(std::min<double>(to * 48000, double(x.size()))));
    };
    auto rms = [](const std::vector<float>& x) { double s = 0; for (float v : x) s += double(v) * v; return std::sqrt(s / double(std::max<size_t>(1, x.size()))); };
    auto peak = [](const std::vector<float>& x) { float p = 0; for (float v : x) p = std::max(p, std::abs(v)); return p; };
    auto finite = [](const std::vector<float>& x) { return std::all_of(x.begin(), x.end(), [](float v) { return std::isfinite(v); }); };
    // Fundamental from upward zero crossings with linear interpolation, after a DC-blocking high-pass.
    auto frequency = [](const std::vector<float>& x) {
        double first = -1, last = -1; int count = 0; double y = 0, prev = 0, hp = 0;
        for (size_t i = 0; i < x.size(); ++i) {
            hp = .999 * (hp + x[i] - prev); prev = x[i];
            if (i && y < 0 && hp >= 0) {
                const double t = double(i) - 1 + (-y) / (hp - y);
                if (first < 0) first = t; else { last = t; ++count; }
            }
            y = hp;
        }
        return count > 0 ? 48000.0 * count / (last - first) : 0.0;
    };
    auto centroid = [](const std::vector<float>& x) {
        double num = 0, den = 0;
        for (double hz = 100; hz < 12000; hz *= 1.06) {
            const double w = 6.283185307179586 * hz / 48000, c = 2 * std::cos(w); double s1 = 0, s2 = 0;
            for (float v : x) { const double s = v + c * s1 - s2; s2 = s1; s1 = s; }
            const double e = s1 * s1 + s2 * s2 - c * s1 * s2;
            num += e * hz; den += e;
        }
        return num / (den + 1e-30);
    };
    auto similarity = [](const std::vector<float>& a, const std::vector<float>& b) {
        double s = 0, x = 0, y = 0;
        for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) { s += double(a[i]) * b[i]; x += double(a[i]) * a[i]; y += double(b[i]) * b[i]; }
        return std::abs(s) / std::sqrt(x * y + 1e-30);
    };
    std::vector<int> notesIn(Inputs, 0); notesIn[Notes] = 1;
    const Settings drone{{"keys", 1}};   // notes set the pitch only: TRIG stays unpatched

    // Panel laws (ui.cc, voice.cc).
    check(macroOscillatorNote(.5f, 10, .5f) == 60 && macroOscillatorNote(0, 10, .5f) == 12 && macroOscillatorNote(1, 10, .5f) == 108,
          "Full range spans C0 to C8 around C4");
    check(macroOscillatorNote(.5f, 1, .5f) == 12 && macroOscillatorNote(1, 8, .5f) == 103, "Narrow ranges are a root C plus or minus 7 semitones");
    check(std::abs(macroOscillatorAmount(1) - .9975f) < 1e-6f && macroOscillatorAmount(0) == 0 &&
          std::abs(macroOscillatorAmount(.04f) - .04f * .05f * 1.05f) < 1e-7f, "Attenuverters follow voice.cc's law with its dead band");

    // The host drives the firmware Voice exactly as plaits.cc does: identical samples to a direct
    // render of the upstream desktop test's voice settings (plaits_test.cc TestVoice), one block later.
    {
        const Settings s{{"model", 9}, {"frequency", .5f}, {"harmonics", .3f}, {"timbre", .7f}, {"morph", .7f}, {"decay", .1f}, {"keys", 1}};
        std::vector<int> trig(Inputs, 0); trig[Trig] = 1;
        auto pulses = [](int pos, std::array<std::array<float, quantum>, Inputs>& in) {   // 5 V for 60 of every 6000 samples
            for (int i = 0; i < quantum; ++i) in[Trig][size_t(i)] = (pos + i) % 6000 < 60 ? 1.f : 0.f;
        };
        const auto host = render(s, trig, 1.5, {}, pulses);
        struct Ram { plaits::Voice voice; alignas(16) char ram[16384]; };
        auto ref = optisynth::firmware::makeZeroed<Ram>();
        stmlib::BufferAllocator allocator(ref->ram, sizeof(ref->ram));
        ref->voice.Init(&allocator);
        plaits::Patch patch{}; plaits::Modulations m{};
        patch.engine = 9; patch.note = 60.f - 12.f * std::log2(48000.f / plaits::kCorrectedSampleRate);
        patch.harmonics = .3f; patch.timbre = .7f; patch.morph = .7f; patch.decay = .1f; patch.lpg_colour = 0;
        m.trigger_patched = true;
        std::vector<float> reference;
        for (int pos = 0; pos + 12 <= int(host.out.size()); pos += 12) {
            m.trigger = pos % 6000 < 60 ? 5.f * .125f : 0.f;
            plaits::Voice::Frame frames[12];
            ref->voice.Render(patch, m, frames, 12);
            for (auto& f : frames) reference.push_back(-float(f.out) / 32768.f);
        }
        double worst = 0;
        for (size_t i = 0; i + 12 < host.out.size(); ++i) worst = std::max(worst, double(std::abs(host.out[i + 12] - reference[i])));
        std::printf("Weft against a direct firmware render: largest difference %.3g\n", worst);
        check(worst == 0 && rms(host.out) > .01, "The host reproduces the firmware voice sample for sample");
    }

    // A note plays at its written pitch with Frequency at 12 o'clock: A3 is 220 Hz, corrected for
    // the firmware's 47872 Hz codec clock. Two-operator FM with no modulation is a pure sine.
    const auto a3 = render({{"model", 10}, {"timbre", 0}, {"morph", .5f}, {"keys", 1}}, notesIn, 1.5, {{.01, 2, 57}});
    const double f0 = frequency(slice(a3.out, .5, 1.5));
    std::printf("Weft A3 pitch: %.3f Hz\n", f0);
    check(std::abs(f0 / 220.0 - 1) < .0005, "A note plays at its written pitch");

    // V/OCT: 1 V up one octave. FM: 1 V with the attenuverter fully up adds 7.5 semitones (ui.cc scale,
    // published +/-8 V span) times voice.cc's attenuverter law.
    std::vector<int> vOct(Inputs, 0); vOct[VOct] = 1;
    const auto octave = render({{"model", 10}, {"timbre", 0}, {"morph", .5f}, {"keys", 1}}, vOct, 1.5, {},
                               [](int, auto& in) { in[VOct].fill(.2f); });
    check(std::abs(frequency(slice(octave.out, .5, 1.5)) / (2 * 261.626) - 1) < .001, "1 V at V/OCT raises C4 by an octave");
    std::vector<int> fm(Inputs, 0); fm[FmCv] = 1;
    const auto bent = render({{"model", 10}, {"timbre", 0}, {"morph", .5f}, {"keys", 1}, {"fm_amt", 1}}, fm, 1.5, {},
                             [](int, auto& in) { in[FmCv].fill(.2f); });
    const double fmSemitones = 12 * std::log2(frequency(slice(bent.out, .5, 1.5)) / 261.626);
    std::printf("Weft FM, 1 V, attenuverter full: %.3f semitones\n", fmSemitones);
    check(std::abs(fmSemitones - 7.5 * .9975) < .02, "FM follows the calibrated scale and attenuverter law");

    // Frequency ranges (ui.cc): C3 plus or minus 7 semitones, and the LFO range.
    const auto c3 = render({{"model", 10}, {"timbre", 0}, {"morph", .5f}, {"keys", 1}, {"range", 4}}, {}, 1.5, {});
    check(std::abs(frequency(slice(c3.out, .5, 1.5)) / 130.813 - 1) < .001, "The C3 range centres on C3");
    const auto lfo = render({{"model", 10}, {"timbre", 0}, {"morph", .5f}, {"keys", 1}, {"range", 0}, {"frequency", 1}}, {}, 3, {});
    const double lfoHz = frequency(slice(lfo.out, .5, 3));
    std::printf("Weft LFO range, Frequency fully up: %.2f Hz\n", lfoHz);
    check(lfoHz > 5 && lfoHz < 20, "The LFO range reaches about 16 Hz");

    // All 24 models sound, unpatched, on OUT and AUX, and differ from each other.
    std::vector<std::vector<float>> outs;
    bool allSound = true, allFinite = true, withinScale = true;
    for (int m = 0; m < 24; ++m) {
        const auto t = render({{"model", float(m)}, {"keys", 1}}, {}, 1.0, {});
        const auto o = slice(t.out, .3, 1), a = slice(t.aux, .3, 1);
        std::printf("Weft model %2d %-32s out %.3f aux %.3f peak %.3f\n", m, macroOscillatorModelName(m), rms(o), rms(a), std::max(peak(t.out), peak(t.aux)));
        allSound &= rms(o) > 1e-3 && rms(a) > 1e-4 && t.engine.back() == m;
        allFinite &= finite(t.out) && finite(t.aux);
        withinScale &= peak(t.out) <= 1 && peak(t.aux) <= 1;
        outs.push_back(o);
    }
    check(allSound, "All 24 models sound on OUT and AUX with TRIG unpatched");
    check(allFinite && withinScale, "All models stay finite and within full scale");
    bool distinct = true;
    for (int a = 0; a < 24; ++a) for (int b = a + 1; b < 24; ++b) distinct &= similarity(outs[size_t(a)], outs[size_t(b)]) < .98;
    check(distinct, "The 24 models differ from each other");

    // TRIG patched (here by notes): silent until struck, then the LPG or the model's own envelope decays.
    int struckModels = 0;
    for (int m = 0; m < 24; ++m) {
        const auto t = render({{"model", float(m)}, {"decay", .3f}}, notesIn, 1.2, {{.3, .35, 57}});
        const double before = rms(slice(t.out, .05, .29)), after = rms(slice(t.out, .31, .5));
        std::printf("Weft model %2d struck: before %.5f after %.4f\n", m, before, after);
        struckModels += before < 1e-3 && after > 1e-3;
    }
    std::printf("Weft models silent until struck: %d of 24\n", struckModels);
    check(struckModels >= 22, "With TRIG patched the models wait for a trigger");

    // The internal LPG: a struck note decays; LEVEL patched opens it without a trigger.
    const auto ping = render({{"model", 8}, {"decay", .2f}}, notesIn, 1.5, {{.1, .15, 57}});
    check(rms(slice(ping.out, .12, .25)) > 10 * rms(slice(ping.out, 1.2, 1.5)), "A struck note decays through the LPG");
    std::vector<int> level(Inputs, 0); level[Level] = 1;
    const auto open = render({{"model", 8}}, level, 1, {}, [](int, auto& in) { in[Level].fill(1.f); });
    const auto shut = render({{"model", 8}}, level, 1, {}, [](int, auto& in) { in[Level].fill(0.f); });
    check(rms(slice(open.out, .3, 1)) > .05 && rms(slice(shut.out, .3, 1)) < .1 * rms(slice(open.out, .3, 1)), "LEVEL opens and closes the LPG");

    // The internal decay envelope is normalled to TIMBRE when TRIG is patched (manual, F).
    std::vector<int> trigLevel(Inputs, 0); trigLevel[Trig] = 1; trigLevel[Level] = 1;
    auto strikes = [](int pos, auto& in) { in[Level].fill(1.f); for (int i = 0; i < quantum; ++i) in[Trig][size_t(i)] = (pos + i) % 48000 < 480 ? 1.f : 0.f; };
    // Decay 0.7 gives the envelope a time constant of about 120 ms (voice.cc short_decay).
    const auto swept = render({{"model", 8}, {"timbre", .1f}, {"timbre_amt", 1}, {"decay", .7f}}, trigLevel, 1, {}, strikes);
    const auto still = render({{"model", 8}, {"timbre", .1f}, {"timbre_amt", 0}, {"decay", .7f}}, trigLevel, 1, {}, strikes);
    const double sweptEarly = centroid(slice(swept.out, .005, .05)), sweptLate = centroid(slice(swept.out, .7, .9));
    const double stillEarly = centroid(slice(still.out, .005, .05)), stillLate = centroid(slice(still.out, .7, .9));
    std::printf("Weft TIMBRE envelope: swept %.0f -> %.0f Hz, unswept %.0f -> %.0f Hz\n", sweptEarly, sweptLate, stillEarly, stillLate);
    check(sweptEarly > 1.3 * sweptLate && stillEarly < 1.15 * stillLate, "The internal envelope sweeps TIMBRE through its attenuverter");

    // MODEL CV: +1 V adds 1.03 x 23 / 5 models; with TRIG patched it is sampled on each trigger.
    std::vector<int> model(Inputs, 0); model[ModelCv] = 1;
    const auto moved = render({{"model", 8}, {"keys", 1}}, model, .3, {}, [](int, auto& in) { in[ModelCv].fill(.2f); });
    check(moved.engine.back() == 13, "1 V at MODEL moves five models on");
    std::vector<int> modelTrig(Inputs, 0); modelTrig[ModelCv] = 1; modelTrig[Trig] = 1;
    const auto held = render({{"model", 8}}, modelTrig, 1.0, {}, [](int pos, auto& in) {
        in[ModelCv].fill(pos < 24000 ? 0.f : .2f);
        for (int i = 0; i < quantum; ++i) in[Trig][size_t(i)] = (pos + i) % 19200 < 240 ? 1.f : 0.f;
    });
    check(held.engine[size_t(24000 / quantum + 20)] == 8 && held.engine.back() == 13, "With TRIG patched, MODEL changes on the next trigger");

    // Overlapping notes retrigger: the second strike lifts the decaying LPG again.
    const auto legato = render({{"model", 8}, {"decay", .25f}}, notesIn, 1.4, {{.1, 1.0, 57}, {.7, 1.4, 60}});
    check(rms(slice(legato.out, .72, .8)) > 3 * rms(slice(legato.out, .6, .68)), "A new note under a held one strikes again");

    // Six-op FM: the two voices alternate, so a second note leaves the first ringing.
    const auto sixop = render({{"model", 4}}, notesIn, 1.6, {{.1, .5, 57}, {.6, 1.6, 64}});
    check(rms(slice(sixop.out, .2, .4)) > .01 && rms(slice(sixop.out, .8, 1.2)) > .01, "The six-operator models play notes");

    // No allocation on the audio path; cost of every model in an optimised build.
    render({{"model", 18}}, notesIn, .5, {{.05, .3, 57}}, {}, true);
    double worstShare = 0; int worstModel = 0;
    for (int m = 0; m < 24; ++m) {
        const auto start = std::chrono::steady_clock::now();
        render({{"model", float(m)}}, notesIn, 2.0, {{.05, .5, 57}, {.6, 1.0, 64}, {1.1, 1.5, 69}, {1.6, 2, 60}});
        const double share = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / 2.0;
        std::printf("Weft model %2d: %.2f%% of real time\n", m, share * 100);
        if (share > worstShare) { worstShare = share; worstModel = m; }
    }
    std::printf("Weft heaviest model %d: %.2f%% of real time\n", worstModel, worstShare * 100);
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
    worstShare = 0;   // sanitizer builds are several times slower; the budget applies to optimised builds
#endif
#endif
    check(worstShare < .1, "Every Weft model runs well inside real time");

    // In the rack: silent until a key, the keyboard plays an unpatched Weft, a sequencer plays it.
    GraphSpec keyboard;
    keyboard.nodes = {{"weft", "osc.macro", {{"model", 8}}}};
    keyboard.outputs = {{"weft", "out"}};
    Runtime live(keyboard);
    std::vector<float> idleL(12000), idleR(12000), keyL(24000), keyR(24000);
    live.render(idleL.data(), idleR.data(), 12000, {});
    live.render(keyL.data(), keyR.data(), 24000, {57, .8f, true, true});
    check(rms(idleL) < 1e-4 && rms(keyL) > .01, "An unpatched Weft waits for, then plays, the rack keyboard");

    GraphSpec g;
    g.nodes = {{"seq", "seq.pattern", {}}, {"weft", "osc.macro", {{"model", 10}}}};
    g.connections = {{{"seq", "notes"}, {"weft", "notes"}}};
    g.outputs = {{"weft", "out"}};
    Runtime rack(g);
    rack.clock.tempo(120); rack.clock.play(true);
    std::vector<float> l(96000), r(96000);
    for (int at = 0; at < 96000; at += 480) rack.render(l.data() + at, r.data() + at, std::min(480, 96000 - at), {});
    check(rms(l) > .005, "A sequencer plays Weft in the rack");
}
