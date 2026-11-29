// Request 151: Halo hosts the unchanged Rings DSP. These checks hold the host to the
// behaviour the Rings manual and firmware document.
#include "../src/modular/physical_resonator.h"
#include <chrono>

static void physicalResonatorChecks() {
    using Settings = std::vector<std::pair<std::string, float>>;
    enum { In, Strum, Pitch, Fm, StructureCv, BrightnessCv, DampingCv, PositionCv, Notes, Inputs };
    struct Take { std::vector<float> l, r, odd, even; };
    struct Hit { double at; int midi; };
    // Render seconds; notes strum at the given times. patched lists the wired inputs.
    auto render = [](Settings settings, std::vector<int> patched, double seconds, std::vector<Hit> hits,
                     std::function<void(int, std::array<std::array<float, quantum>, Inputs>&)> feed = {}, bool watch = false) {
        Take take;
        auto unit = makeAnalog({"halo", "resonator.physical", std::move(settings)}, {});
        patched.resize(Inputs, 0);
        unit->patched(patched);
        std::array<std::array<float, quantum>, Inputs> in{};
        std::array<float, quantum> outL{}, outR{}, odd{}, even{};
        const float* inputs[Inputs];
        for (int i = 0; i < Inputs; ++i) inputs[i] = in[size_t(i)].data();
        float* dst[]{outL.data(), odd.data(), even.data()}; float* dstR[]{outR.data(), odd.data(), even.data()};
        const int total = int(seconds * 48000) / quantum * quantum;
        if (watch) { allocations = 0; watchAllocations = true; }
        Note note;
        for (int pos = 0; pos < total; pos += quantum) {
            for (auto& channel : in) channel.fill(0);
            if (feed) feed(pos, in);
            note.trigger = false;
            for (const auto& h : hits) if (int(h.at * 48000) / quantum * quantum == pos) { note = {h.midi, .8f, true, true}; }
            unit->process({quantum, note, inputs, dst, inputs, dstR});
            if (!watch) {
                take.l.insert(take.l.end(), outL.begin(), outL.end()); take.r.insert(take.r.end(), outR.begin(), outR.end());
                take.odd.insert(take.odd.end(), odd.begin(), odd.end()); take.even.insert(take.even.end(), even.begin(), even.end());
            }
        }
        if (watch) { watchAllocations = false; check(allocations == 0, "Halo renders without allocation"); }
        return take;
    };
    auto slice = [](const std::vector<float>& x, double from, double to) {
        return std::vector<float>(x.begin() + long(from * 48000), x.begin() + long(std::min<double>(to * 48000, double(x.size()))));
    };
    auto mix = [](const Take& t) { std::vector<float> m(t.l.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = t.l[i] + t.r[i]; return m; };
    auto rms = [](const std::vector<float>& x) { double s = 0; for (float v : x) s += double(v) * v; return std::sqrt(s / double(std::max<size_t>(1, x.size()))); };
    // Energy at one frequency (Goertzel), normalised by length.
    auto tone = [](const std::vector<float>& x, double hz) {
        const double w = 6.283185307179586 * hz / 48000, c = 2 * std::cos(w); double s1 = 0, s2 = 0;
        for (float v : x) { const double s = v + c * s1 - s2; s2 = s1; s1 = s; }
        return std::sqrt(s1 * s1 + s2 * s2 - c * s1 * s2) / double(x.size());
    };
    // Strongest period between 2 and 20 ms, by normalised autocorrelation.
    auto pitch = [](const std::vector<float>& x) {
        int best = 0; double score = -1;
        for (int lag = 96; lag <= 960; ++lag) {
            double s = 0, a = 0, b = 0;
            for (size_t i = 0; i + size_t(lag) < x.size(); ++i) { s += double(x[i]) * x[i + size_t(lag)]; a += double(x[i]) * x[i]; b += double(x[i + size_t(lag)]) * x[i + size_t(lag)]; }
            const double r = s / std::sqrt(a * b + 1e-30);
            if (r > score) { score = r; best = lag; }
        }
        return 48000.0 / best;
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
    std::vector<int> notesIn(Inputs, 0); notesIn[Notes] = 1;   // Notes patched: the V/OCT and STRUM pair

    // Panel laws from cv_scaler.cc.
    check(physicalResonatorTranspose(.5f) == 0 && physicalResonatorTranspose(0) == -30 && physicalResonatorTranspose(1) == 30,
          "Frequency spans five octaves around 12 o'clock");
    check(std::abs(physicalResonatorAmount(1, true) - 3.3f) < 1e-5f && std::abs(physicalResonatorAmount(-1, false) + 3.3f) < 1e-5f &&
          physicalResonatorAmount(0, true) == 0, "Attenuverters follow the quartic (FM) and quadratic laws");

    // A note sounds at its written pitch with Frequency at 12 o'clock (string, harmonic structure).
    const auto a3 = render({{"model", 2}, {"structure", 0}, {"position", .25f}}, notesIn, 1.0, {{.05, 57}});
    const double f0 = pitch(slice(mix(a3), .2, .5));
    std::printf("Halo A3 pitch: %.2f Hz\n", f0);
    check(std::abs(f0 / 220.0 - 1) < .01, "A note plays at its written pitch");
    check(rms(slice(mix(a3), 0, .04)) < 1e-6 && rms(slice(mix(a3), .1, .3)) > .005, "The internal exciter sounds only when strummed");
    check(rms(slice(a3.odd, .1, .3)) > .001 && rms(slice(a3.even, .1, .3)) > .001 &&
          rms(slice(a3.l, .1, .3)) == rms(slice(a3.odd, .1, .3)), "Odd and even pickups reach their own outputs and the stereo pair");

    // Polyphony: in four-voice mode the first note keeps ringing under the second.
    const auto poly4 = render({{"model", 0}, {"polyphony", 3}, {"damping", .8f}}, notesIn, 1.2, {{.05, 57}, {.4, 64}});
    const auto poly1 = render({{"model", 0}, {"polyphony", 0}, {"damping", .8f}}, notesIn, 1.2, {{.05, 57}, {.4, 64}});
    const double kept4 = tone(slice(mix(poly4), .6, 1.0), 220), kept1 = tone(slice(mix(poly1), .6, 1.0), 220);
    std::printf("Halo A3 under E4: four voices %.6f, one voice %.6f\n", kept4, kept1);
    check(kept4 > 4 * kept1, "Four voices overlap; one voice moves to the new note");

    // Damping sets the decay; brightness opens the spectrum.
    const auto dark = render({{"model", 0}, {"damping", .2f}}, notesIn, 1.6, {{.05, 57}});
    const auto long_ = render({{"model", 0}, {"damping", .9f}}, notesIn, 1.6, {{.05, 57}});
    check(rms(slice(mix(long_), 1.1, 1.5)) > 10 * rms(slice(mix(dark), 1.1, 1.5)), "Damping lengthens the decay");
    const auto dull = render({{"model", 0}, {"brightness", .15f}}, notesIn, .6, {{.05, 57}});
    const auto bright = render({{"model", 0}, {"brightness", .9f}}, notesIn, .6, {{.05, 57}});
    check(centroid(slice(mix(bright), .06, .3)) > 1.5 * centroid(slice(mix(dull), .06, .3)), "Brightness raises the spectral centre");

    // Six resonator models, each its own sound.
    std::vector<std::vector<float>> models;
    for (int m = 0; m < 6; ++m) models.push_back(slice(mix(render({{"model", float(m)}}, notesIn, .5, {{.05, 57}})), .05, .45));
    bool distinct = true;
    for (int a = 0; a < 6; ++a) for (int b = a + 1; b < 6; ++b) {
        double s = 0, x = 0, y = 0;
        for (size_t i = 0; i < models[size_t(a)].size(); ++i) { s += double(models[size_t(a)][i]) * models[size_t(b)][i]; x += double(models[size_t(a)][i]) * models[size_t(a)][i]; y += double(models[size_t(b)][i]) * models[size_t(b)][i]; }
        distinct &= x > 1e-6 && y > 1e-6 && s / std::sqrt(x * y) < .9;
    }
    check(distinct, "All six resonator models sound and differ");

    // Only IN patched: a sharp transient strums (onset detector), silence does not.
    auto burst = [](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
        for (int i = 0; i < quantum; ++i) { const int n = pos + i; in[In][size_t(i)] = n >= 9600 && n < 9700 ? (n % 7 < 3 ? .8f : -.8f) : 0.f; }
    };
    const auto struck = render({{"model", 0}}, {1}, 1.0, {}, burst);
    const auto quiet = render({{"model", 0}}, {1}, 1.0, {});
    check(rms(slice(mix(struck), .3, .6)) > .002 && rms(slice(mix(quiet), .3, .6)) < 1e-6, "An audio transient excites the resonator");

    // The hidden string synth plays notes.
    const auto strings = render({{"string_synth", 1}, {"polyphony", 2}}, notesIn, 1.0, {{.05, 57}, {.3, 61}, {.55, 64}});
    check(rms(slice(mix(strings), .6, .9)) > .005, "The string synth mode plays");

    // No allocation on the audio path; cost in an optimised build.
    render({{"model", 0}, {"polyphony", 3}}, notesIn, .5, {{.05, 57}, {.2, 61}}, {}, true);
    for (int m : {0, 2, 3}) {
        const auto start = std::chrono::steady_clock::now();
        render({{"model", float(m)}, {"polyphony", 3}}, notesIn, 4.0, {{.05, 57}, {.5, 61}, {1, 64}, {1.5, 69}});
        const double share = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / 4.0;
        std::printf("Halo model %d, four voices: %.1f%% of real time\n", m, share * 100);
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
        continue;   // sanitizer builds are several times slower; the budget applies to optimised builds
#endif
#endif
        check(share < .25, "Halo runs well inside real time");
    }

    GraphSpec keyboard;
    keyboard.nodes = {{"halo", "resonator.physical", {{"model", 1}}}};
    keyboard.outputs = {{"halo", "out"}};
    Runtime live(keyboard);
    std::vector<float> keyLeft(24000), keyRight(24000);
    live.render(keyLeft.data(), keyRight.data(), 24000, {57, .8f, true, true});
    check(rms(keyLeft) + rms(keyRight) > .01, "An unpatched Halo plays the rack keyboard");

    for (const char* jack : {"odd", "even"}) {
        keyboard.outputs = {{"halo", jack}};
        Runtime mono(keyboard);
        std::vector<float> left(24000), right(24000);
        mono.render(left.data(), right.data(), 24000, {57, .8f, true, true});
        check(rms(left) > .005 && left == right, "A single Halo jack delivers a mono keyboard signal");
    }

    // In the rack: the runtime reports the patched note input and a sequencer plays the resonator.
    GraphSpec g;
    g.nodes = {{"seq", "seq.pattern", {}}, {"halo", "resonator.physical", {{"model", 1}}}};
    g.connections = {{{"seq", "notes"}, {"halo", "notes"}}};
    g.outputs = {{"halo", "out"}};
    Runtime rack(g);
    rack.clock.tempo(120); rack.clock.play(true);
    std::vector<float> l(96000), r(96000);
    for (int at = 0; at < 96000; at += 512) rack.render(l.data() + at, r.data() + at, std::min(512, 96000 - at), {});
    check(rms(l) > .002 && rms(r) > .002, "A sequencer plays Halo in the rack");
}
