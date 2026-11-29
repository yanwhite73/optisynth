// Request 165: Aether hosts the unchanged Elements DSP. These checks hold the host to the
// behaviour the Elements manual and firmware document.
#include "../src/modular/modal_synth.h"
#include "../src/modular/firmware_host.h"
#include "elements/dsp/part.h"
#include <chrono>

static void modalSynthChecks() {
    using Settings = std::vector<std::pair<std::string, float>>;
    enum { VOct, Fm, Gate, Strength, BlowIn, StrikeIn, BowTimbreCv, FlowCv, BlowTimbreCv, MalletCv, StrikeTimbreCv,
           GeometryCv, BrightnessCv, DampingCv, PositionCv, SpaceCv, Notes, Inputs };
    using Feed = std::function<void(int, std::array<std::array<float, quantum>, Inputs>&)>;
    struct Take { std::vector<float> l, r; };
    struct Hit { double at, until; int midi; };
    // Render seconds; notes hold from at to until. patched lists the wired inputs.
    auto render = [](Settings settings, std::vector<int> patched, double seconds, std::vector<Hit> hits, Feed feed = {}, bool watch = false) {
        Take take;
        auto unit = makeAnalog({"aether", "resonator.modal_synth", std::move(settings)}, {});
        patched.resize(Inputs, 0);
        unit->patched(patched);
        std::array<std::array<float, quantum>, Inputs> in{};
        std::array<float, quantum> outL{}, outR{}, l{}, r{};
        const float* inputs[Inputs];
        for (int i = 0; i < Inputs; ++i) inputs[i] = in[size_t(i)].data();
        float* dst[]{outL.data(), l.data(), r.data()}; float* dstR[]{outR.data(), l.data(), r.data()};
        const int total = int(seconds * 48000) / quantum * quantum;
        if (watch) { allocations = 0; watchAllocations = true; }
        for (int pos = 0; pos < total; pos += quantum) {
            for (auto& channel : in) channel.fill(0);
            if (feed) feed(pos, in);
            Note note;
            for (const auto& h : hits) {
                const int on = int(h.at * 48000) / quantum * quantum, off = int(h.until * 48000) / quantum * quantum;
                if (pos >= on && pos < off) note = {h.midi, .8f, true, pos == on};
            }
            unit->process({quantum, note, inputs, dst, inputs, dstR});
            if (!watch) { take.l.insert(take.l.end(), l.begin(), l.end()); take.r.insert(take.r.end(), r.begin(), r.end()); }
        }
        if (watch) { watchAllocations = false; check(allocations == 0, "Aether renders without allocation"); }
        return take;
    };
    auto slice = [](const std::vector<float>& x, double from, double to) {
        return std::vector<float>(x.begin() + long(from * 48000), x.begin() + long(std::min<double>(to * 48000, double(x.size()))));
    };
    auto rms = [](const std::vector<float>& x) { double s = 0; for (float v : x) s += double(v) * v; return std::sqrt(s / double(std::max<size_t>(1, x.size()))); };
    auto finite = [](const Take& t) { for (float v : t.l) if (!std::isfinite(v)) return false; for (float v : t.r) if (!std::isfinite(v)) return false; return true; };
    // Strongest period between 2 and 20 ms, by normalised autocorrelation, refined by parabola.
    auto pitch = [](const std::vector<float>& x) {
        std::vector<double> score(962, -1);
        for (int lag = 96; lag <= 960; ++lag) {
            double s = 0, a = 0, b = 0;
            for (size_t i = 0; i + size_t(lag) < x.size(); ++i) { s += double(x[i]) * x[i + size_t(lag)]; a += double(x[i]) * x[i]; b += double(x[i + size_t(lag)]) * x[i + size_t(lag)]; }
            score[size_t(lag)] = s / std::sqrt(a * b + 1e-30);
        }
        int best = 96;
        for (int lag = 97; lag <= 960; ++lag) if (score[size_t(lag)] > score[size_t(best)]) best = lag;
        double shift = 0;
        if (best > 96 && best < 960) {
            const double a = score[size_t(best - 1)], b = score[size_t(best)], c = score[size_t(best + 1)];
            shift = .5 * (a - c) / (a - 2 * b + c);
        }
        return 48000.0 / (best + shift);
    };
    auto correlation = [](const std::vector<float>& a, const std::vector<float>& b) {
        double s = 0, x = 0, y = 0;
        for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) { s += double(a[i]) * b[i]; x += double(a[i]) * a[i]; y += double(b[i]) * b[i]; }
        return x > 1e-9 && y > 1e-9 ? s / std::sqrt(x * y) : 1.0;
    };
    auto volts = [](int input, float v) { return Feed([input, v](int, std::array<std::array<float, quantum>, Inputs>& in) { in[size_t(input)].fill(v / 5.f); }); };
    auto both = [](Feed a, Feed b) { return Feed([a, b](int pos, std::array<std::array<float, quantum>, Inputs>& in) { a(pos, in); b(pos, in); }); };
    auto gatePulse = [](double from, double to) {
        return Feed([from, to](int pos, std::array<std::array<float, quantum>, Inputs>& in) { if (pos >= int(from * 48000) && pos < int(to * 48000)) in[Gate].fill(1.f); });
    };
    std::vector<int> notesIn(Inputs, 0); notesIn[Notes] = 1;
    std::vector<int> gateIn(Inputs, 0); gateIn[Gate] = 1;
    const double a3 = 220.0;

    // Panel laws from cv_scaler.cc.
    check(modalSynthCoarse(.5f) == 30 && modalSynthCoarse(0) == 0 && modalSynthCoarse(1) == 60, "COARSE spans five octaves in semitones");
    check(std::abs(modalSynthFine(1) - 2.f) < 1e-5f && std::abs(modalSynthFine(-1) + 2.f) < 1e-5f && modalSynthFine(0) == 0, "FINE spans two semitones each way");
    check(std::abs(modalSynthAmount(1, true) - 3.3f) < 1e-5f && std::abs(modalSynthAmount(-1, false) + 3.3f) < 1e-5f, "Attenuverters follow the quartic (FM) and quadratic laws");
    check(modalSynthNote(.5f, 0) == 49.f, "COARSE at 12 o'clock is MIDI note 49 at 0 V");

    // A note plays at its written pitch: the string model, and the modal resonator at its harmonic notch.
    const auto string = render({{"model", 1}, {"geometry", 0}, {"space", 0}}, notesIn, 1.0, {{.05, .5, 57}});
    const double stringHz = pitch(slice(string.r, .2, .5));
    const auto modal = render({{"geometry", .275f}, {"brightness", .4f}, {"damping", .6f}, {"space", 0}}, notesIn, 1.0, {{.05, .5, 57}});
    const double modalHz = pitch(slice(modal.r, .2, .5));
    std::printf("Aether A3: string %.2f Hz, modal %.2f Hz\n", stringHz, modalHz);
    check(std::abs(stringHz / a3 - 1) < .005 && std::abs(modalHz / a3 - 1) < .005, "A note plays at its written pitch");
    check(rms(slice(string.r, 0, .04)) < 1e-6 && rms(slice(string.r, .1, .3)) > .005, "The resonator is silent until the gate");
    check(finite(string) && finite(modal), "Output stays finite");

    // SPACE at minimum: OUT L is the exciter and OUT R the resonator (manual).
    const auto split = render({{"damping", .7f}, {"space", 0}}, notesIn, 1.0, {{.05, .5, 57}});
    std::printf("Aether split outputs at 0.3-0.6 s: L %.5f R %.5f\n", rms(slice(split.l, .3, .6)), rms(slice(split.r, .3, .6)));
    check(rms(slice(split.l, .05, .1)) > 1e-4 && rms(slice(split.l, .3, .6)) < .02 * rms(slice(split.r, .3, .6)),
          "SPACE at minimum: the strike leaves OUT L, the ringing body OUT R");
    const auto wide = render({{"damping", .7f}, {"space", .45f}}, notesIn, 1.0, {{.05, .5, 57}});
    check(rms(slice(wide.l, .3, .6)) > .3 * rms(slice(wide.r, .3, .6)) && correlation(slice(wide.l, .3, .6), slice(wide.r, .3, .6)) < .98,
          "Raising SPACE turns the outputs into a stereo pair");

    // V/OCT, the GATE input and FM.
    const auto octave = render({{"model", 1}, {"geometry", 0}, {"space", 0}}, gateIn, 1.0, {}, both(gatePulse(.05, .5), volts(VOct, 1)));
    std::vector<int> pitchGate = gateIn; pitchGate[VOct] = 1;
    const auto octave2 = render({{"model", 1}, {"geometry", 0}, {"space", 0}}, pitchGate, 1.0, {}, both(gatePulse(.05, .5), volts(VOct, 1)));
    const double c3 = 440.0 * std::pow(2.0, (49 - 69) / 12.0), c4 = 440.0 * std::pow(2.0, (61 - 69) / 12.0);
    std::printf("Aether GATE at 0 V: %.2f Hz (%.2f); 1 V: %.2f Hz (%.2f)\n", pitch(slice(octave.r, .2, .5)), c3, pitch(slice(octave2.r, .2, .5)), c4);
    check(std::abs(pitch(slice(octave.r, .2, .5)) / c3 - 1) < .005, "The GATE input strikes at the COARSE pitch");
    check(std::abs(pitch(slice(octave2.r, .2, .5)) / c4 - 1) < .005, "V/OCT tracks one octave per volt");
    std::vector<int> fmGate = gateIn; fmGate[Fm] = 1;
    const auto fm = render({{"model", 1}, {"geometry", 0}, {"space", 0}, {"coarse", 26 / 60.f}, {"fm_amt", 1}}, fmGate, 1.0, {}, both(gatePulse(.05, .5), volts(Fm, 1)));
    const double fmExpected = 440.0 * std::pow(2.0, (45 + 3.3 * 49.5 * .1 - 69) / 12.0);
    std::printf("Aether FM: 1 V at full amount %.2f Hz (%.2f)\n", pitch(slice(fm.r, .2, .5)), fmExpected);
    check(std::abs(pitch(slice(fm.r, .2, .5)) / fmExpected - 1) < .01, "FM at full amount moves 16.3 semitones per volt");

    // STRENGTH: 3 dB/V, +-15 dB at +-5 V (manual).
    std::vector<int> strengthIn = notesIn; strengthIn[Strength] = 1;
    auto strikeLevel = [&](float v) {
        // A gentle strike keeps the firmware's soft limiters linear; the resonator is linear in its input.
        const auto t = render({{"strike", .05f}, {"space", 0}, {"damping", .5f}}, strengthIn, .4, {{.05, .2, 57}}, volts(Strength, v));
        return rms(slice(t.r, .06, .3));
    };
    const double zero = strikeLevel(0), up = 20 * std::log10(strikeLevel(5) / zero), down = 20 * std::log10(strikeLevel(-5) / zero);
    std::printf("Aether STRENGTH: +5 V %+.2f dB, -5 V %+.2f dB\n", up, down);
    check(std::abs(up - 15) < 1 && std::abs(down + 15) < 1, "STRENGTH scales the exciter by 3 dB per volt");

    // Bow and blow sustain while the gate is held. CONTOUR near maximum is a fast AR envelope
    // (about 0.2 s release); at 12 o'clock the release is about 3 s (lut_env_increments).
    const auto bowed = render({{"bow", .8f}, {"strike", 0}, {"contour", .9f}, {"space", .3f}}, notesIn, 1.6, {{.05, 1.0, 50}});
    const auto blown = render({{"blow", .8f}, {"strike", 0}, {"contour", .9f}, {"space", .3f}}, notesIn, 1.6, {{.05, 1.0, 50}});
    std::printf("Aether held/released: bow %.4f/%.5f, blow %.4f/%.5f\n", rms(slice(bowed.r, .6, .95)), rms(slice(bowed.r, 1.45, 1.6)),
                rms(slice(blown.r, .6, .95)), rms(slice(blown.r, 1.45, 1.6)));
    check(rms(slice(bowed.r, .6, .95)) > .01 && rms(slice(blown.r, .6, .95)) > .005, "Bow and blow sustain while the gate is held");
    check(rms(slice(bowed.r, 1.45, 1.6)) < .3 * rms(slice(bowed.r, .6, .95)), "The bow fades after release");

    // External inputs: STRIKE IN goes straight to the resonator; BLOW IN follows the envelope.
    std::vector<int> strikeIn(Inputs, 0); strikeIn[StrikeIn] = 1;
    auto burst = [](int input) {
        return Feed([input](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
            for (int i = 0; i < quantum; ++i) { const int n = pos + i; in[size_t(input)][size_t(i)] = n >= 9600 && n < 9700 ? (n % 7 < 3 ? .8f : -.8f) : 0.f; }
        });
    };
    const auto struck = render({{"strike", 0}, {"damping", .7f}}, strikeIn, 1.0, {}, burst(StrikeIn));
    const auto quiet = render({{"strike", 0}, {"damping", .7f}}, strikeIn, 1.0, {});
    check(rms(slice(struck.r, .3, .6)) > .002 && rms(slice(quiet.r, .3, .6)) < 1e-6, "STRIKE IN excites the resonator without a gate");
    std::vector<int> blowGate = gateIn; blowGate[BlowIn] = 1;
    auto noise = [](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
        for (int i = 0; i < quantum; ++i) { uint32_t h = uint32_t(pos + i) * 2654435761u; in[BlowIn][size_t(i)] = float(int(h >> 16 & 0xffff) - 32768) / 65536.f; }
    };
    const auto breath = render({{"strike", 0}, {"blow", 0}, {"contour", .5f}}, blowGate, 1.0, {}, both(gatePulse(.05, .8), noise));
    const auto shut = render({{"strike", 0}, {"blow", 0}, {"contour", .5f}}, blowGate, 1.0, {}, noise);
    std::printf("Aether BLOW IN: gate held %.5f, gate low %.6f\n", rms(slice(breath.r, .4, .7)), rms(slice(shut.r, .4, .7)));
    check(rms(slice(breath.r, .4, .7)) > 10 * rms(slice(shut.r, .4, .7)), "BLOW IN passes through the exciter envelope");

    // SPACE: reverb past 12 o'clock, and a freeze when its CV drives it far past the end.
    const auto dry = render({{"damping", .3f}, {"space", .3f}}, notesIn, 2.5, {{.05, .3, 57}});
    const auto room = render({{"damping", .3f}, {"space", .95f}}, notesIn, 2.5, {{.05, .3, 57}});
    std::vector<int> spaceIn = notesIn; spaceIn[SpaceCv] = 1;
    // Freeze as the manual describes it: play into the reverb, then push SPACE far past its end.
    auto pushAt = [](double t) { return Feed([t](int pos, std::array<std::array<float, quantum>, Inputs>& in) { if (pos >= int(t * 48000)) in[SpaceCv].fill(1.f); }); };
    const auto frozen = render({{"damping", .3f}, {"space", 1}, {"space_amt", 1}}, spaceIn, 4.0, {{.05, .3, 57}}, pushAt(.4));
    const auto unfrozen = render({{"damping", .3f}, {"space", 1}, {"space_amt", 1}}, spaceIn, 4.0, {{.05, .3, 57}});
    std::printf("Aether tails: SPACE .3 %.6f, .95 %.6f; at 3.5 s frozen %.5f, unfrozen %.6f\n", rms(slice(dry.r, 2, 2.5)),
                rms(slice(room.r, 2, 2.5)), rms(slice(frozen.r, 3.5, 4)), rms(slice(unfrozen.r, 3.5, 4)));
    check(rms(slice(room.r, 2, 2.5)) > 10 * rms(slice(dry.r, 2, 2.5)), "SPACE past 12 o'clock adds a reverb tail");
    const double heldRatio = rms(slice(frozen.r, 3.5, 4)) / rms(slice(frozen.r, 1, 1.5));
    const double decayRatio = rms(slice(unfrozen.r, 3.5, 4)) / rms(slice(unfrozen.r, 1, 1.5));
    std::printf("Aether tail kept from 1-1.5 s to 3.5-4 s: frozen %.2f, not frozen %.3f\n", heldRatio, decayRatio);
    check(heldRatio > .8 && decayRatio < .4,
          "A high SPACE CV at maximum freezes the reverb");

    // Three resonator models and the easter egg, each its own sound.
    std::vector<std::vector<float>> sounds;
    for (int m = 0; m < 3; ++m) sounds.push_back(slice(render({{"model", float(m)}, {"space", .3f}}, notesIn, .6, {{.05, .4, 57}}).r, .05, .55));
    const auto ominous = render({{"ominous", 1}, {"bow", .5f}, {"blow", .5f}, {"space", .3f}}, notesIn, 1.0, {{.05, .8, 57}});
    sounds.push_back(slice(ominous.r, .05, .55));
    bool distinct = true;
    for (size_t a = 0; a < sounds.size(); ++a) { distinct &= rms(sounds[a]) > .002; for (size_t b = a + 1; b < sounds.size(); ++b) distinct &= correlation(sounds[a], sounds[b]) < .9; }
    check(distinct && finite(ominous), "Modal, string and sympathetic-string models and the ominous voice all sound and differ");

    // PLAY gates the exciter; a new note while one is held strikes again.
    const auto button = render({{"play", 1}}, {}, .5, {});
    check(rms(slice(button.r, .1, .4)) == 0, "A saved PLAY state does not hold the gate");
    const auto legato = render({{"damping", .2f}, {"space", 0}}, notesIn, 1.4, {{.05, .6, 57}, {.6, 1.3, 57}});
    std::printf("Aether legato second strike: before %.5f, after %.5f\n", rms(slice(legato.r, .5, .6)), rms(slice(legato.r, .62, .72)));
    check(rms(slice(legato.r, .62, .72)) > 3 * rms(slice(legato.r, .5, .6)), "A new note while one is held strikes again");

    // Request 169: when the newest of two overlapping notes ends, the pitch returns to the one still
    // held, legato, without another strike.
    {
        const Settings bowedString = {{"model", 1}, {"geometry", 0}, {"bow", .6f}, {"strike", .4f}, {"contour", .9f}, {"space", 0}};
        const auto overlap = render(bowedString, notesIn, 1.5, {{.05, 1.45, 57}, {.4, .7, 64}});
        const double back = pitch(slice(overlap.r, 1.0, 1.4)), top = pitch(slice(overlap.r, .5, .68));
        const double before = rms(slice(overlap.r, .62, .7)), after = rms(slice(overlap.r, .7, .78));
        std::printf("Aether overlapping notes: E4 %.1f Hz, then back to %.1f Hz; level %.4f -> %.4f\n", top, back, before, after);
        check(std::abs(top / 329.63 - 1) < .01 && std::abs(back / a3 - 1) < .01 && after < 2 * before,
              "Releasing the newest of two held notes returns legato to the other");
    }

    // Upstream behaviour: elements_test.cc TestPart's patch and note sequence run on Part directly at
    // 32 kHz, against the same patch played through the host's V/OCT, GATE and STRENGTH sockets.
    // TestPart strikes in its first block, while Part::Init's strength and position still ramp, and
    // changes note and gate in the same block. The firmware reads GATE two blocks after the CVs
    // (cv_scaler.cc), so a new note retunes the still-ringing resonator before the strike; that changes
    // how the old and new vibrations add by up to 1.6 dB. The direct render follows the firmware's
    // timing: note one block late (the converter's delay), gate three.
    {
        const float sequence[] = {69, 57, 45, 57, 69};
        std::vector<uint16_t> reverbBuffer(32768);
        auto part = firmware::makeZeroed<elements::Part>();
        part->Init(reverbBuffer.data());
        auto* p = part->mutable_patch();
        p->exciter_envelope_shape = 0; p->exciter_bow_level = 0; p->exciter_bow_timbre = 0;
        p->exciter_blow_level = 0; p->exciter_blow_meta = 0; p->exciter_blow_timbre = 0;
        p->exciter_strike_level = .5f; p->exciter_strike_meta = .5f; p->exciter_strike_timbre = .3f;
        p->resonator_geometry = .4f; p->resonator_brightness = .7f; p->resonator_damping = .8f;
        p->resonator_position = .3f; p->space = .1f;
        std::vector<float> direct;
        float silence[16] = {}, main[16], aux[16];
        int counter = 0;
        for (uint32_t i = 0; i < 32000 * 10; i += 16) {
            const uint32_t j = i >= 48 ? i - 48 : 0, k = i >= 16 ? i - 16 : 0;
            counter = int(k / 64000) % 5;
            elements::PerformanceState state;
            state.note = sequence[counter] - 12.f; state.modulation = 0; state.strength = .5f;
            state.gate = i >= 48 && (j % 32000) < 16000;
            part->Process(state, silence, silence, main, aux, 16);
            direct.insert(direct.end(), main, main + 16);
        }
        std::vector<int> wiredIn(Inputs, 0); wiredIn[VOct] = wiredIn[Gate] = wiredIn[Strength] = 1;
        // COARSE 14 puts MIDI 33 at 0 V; STRENGTH 0.05 V gives the test's 0.5.
        auto play = [&](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
            const double t = pos / 48000.0;
            in[VOct].fill(float((sequence[int(t / 2) % 5] - 12 - 33) / 12.0 / 5.0));
            in[Gate].fill(std::fmod(t, 1.0) < .5 ? 1.f : 0.f);
            in[Strength].fill(.05f / 5.f);
        };
        const auto host = render({{"contour", 0}, {"bow", 0}, {"bow_timbre", 0}, {"blow", 0}, {"flow", 0}, {"blow_timbre", 0},
                                  {"strike", .5f}, {"mallet", .5f}, {"strike_timbre", .3f}, {"geometry", .4f}, {"brightness", .7f},
                                  {"damping", .8f}, {"position", .3f}, {"space", .1f}, {"coarse", 14 / 60.f}}, wiredIn, 10.0, {}, play);
        // Levels in 20 ms frames, skipping the 40 ms after each strike, where the two clocks differ by a few samples.
        std::vector<double> differences;
        for (double t = 0; t + .02 <= 10; t += .02) {
            if (std::fmod(t, 1.0) < .04) continue;
            double a = 0, b = 0;
            for (int i = int(t * 32000); i < int((t + .02) * 32000); ++i) a += double(direct[size_t(i)]) * direct[size_t(i)];
            for (int i = int(t * 48000); i < int((t + .02) * 48000); ++i) b += double(host.r[size_t(i)]) * host.r[size_t(i)];
            a = std::sqrt(a / 640); b = std::sqrt(b / 960);
            if (a > 1e-3) differences.push_back(20 * std::log10((b + 1e-12) / a));
        }
        std::sort(differences.begin(), differences.end());
        const double median = differences[differences.size() / 2], spread = differences[differences.size() * 9 / 10] - differences[differences.size() / 10];
        std::printf("Aether against upstream Part: %zu frames, median %+.2f dB, 10-90%% spread %.2f dB\n", differences.size(), median, spread);
        check(differences.size() > 300 && std::abs(median) < .25 && spread < 1, "The host reproduces the upstream test patch level for level");
    }

    // Extremes: every knob and CV at both ends, all four voices, pitch and FM at their limits.
    {
        std::vector<int> all(Inputs, 1);
        bool ok = true;
        for (int m = 0; m < 4; ++m) for (float knob : {0.f, 1.f}) for (float volt : {-5.f, 5.f}) {
            Settings x = {{"model", float(m % 3)}, {"ominous", m == 3 ? 1.f : 0.f}};
            for (const char* id : {"contour", "bow", "blow", "strike", "flow", "mallet", "bow_timbre", "blow_timbre", "strike_timbre",
                                   "coarse", "geometry", "brightness", "damping", "position", "space"}) x.push_back({id, knob});
            for (const char* id : {"fine", "fm_amt", "bow_timbre_amt", "flow_amt", "blow_timbre_amt", "mallet_amt", "strike_timbre_amt",
                                   "geometry_amt", "brightness_amt", "damping_amt", "position_amt", "space_amt"}) x.push_back({id, knob * 2 - 1});
            auto extremes = [volt](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
                for (int k = 0; k < Inputs; ++k) in[size_t(k)].fill(volt / 5.f);
                for (int i = 0; i < quantum; ++i) { const float n = float((pos + i) * 7919 % 2001) / 1000.f - 1.f; in[BlowIn][size_t(i)] = n; in[StrikeIn][size_t(i)] = -n; }
                in[Gate].fill(std::fmod(pos / 48000.0, .4) < .2 ? 1.f : 0.f);
            };
            ok &= finite(render(x, all, 1.0, {{.1, .3, 20}, {.5, .9, 120}}, extremes));
        }
        check(ok, "Aether stays finite with every control and CV at its extremes");
    }

    // No allocation on the audio path; cost in an optimised build.
    render({{"bow", .5f}, {"blow", .5f}, {"strike", .5f}, {"space", .9f}}, notesIn, .5, {{.05, .3, 57}}, {}, true);
    for (int m = 0; m < 4; ++m) {
        const auto start = std::chrono::steady_clock::now();
        render({{"model", float(m % 3)}, {"ominous", m == 3 ? 1.f : 0.f}, {"bow", .5f}, {"blow", .5f}, {"strike", .5f}, {"space", .9f}},
               notesIn, 4.0, {{.05, .9, 57}, {1, 1.9, 61}, {2, 2.9, 64}, {3, 3.9, 69}});
        const double share = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / 4.0;
        std::printf("Aether %s: %.1f%% of real time\n", m == 3 ? "ominous voice" : m == 0 ? "modal" : m == 1 ? "string" : "sympathetic strings", share * 100);
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
        continue;   // sanitizer builds are several times slower; the budget applies to optimised builds
#endif
#endif
        check(share < .25, "Aether runs well inside real time");
    }

    GraphSpec keyboard;
    keyboard.nodes = {{"aether", "resonator.modal_synth", {}}};
    keyboard.outputs = {{"aether", "out"}};
    Runtime live(keyboard);
    std::vector<float> keyLeft(24000), keyRight(24000);
    live.render(keyLeft.data(), keyRight.data(), 24000, {57, .8f, true, true});
    check(rms(keyRight) > .005, "An unpatched Aether plays the rack keyboard");

    // In the rack: a sequencer plays Aether through its notes input.
    GraphSpec g;
    g.nodes = {{"seq", "seq.pattern", {}}, {"aether", "resonator.modal_synth", {}}};
    g.connections = {{{"seq", "notes"}, {"aether", "notes"}}};
    g.outputs = {{"aether", "out"}};
    Runtime rack(g);
    rack.clock.tempo(120); rack.clock.play(true);
    std::vector<float> l(96000), r(96000);
    for (int at = 0; at < 96000; at += 512) rack.render(l.data() + at, r.data() + at, std::min(512, 96000 - at), {});
    check(rms(l) > .001 && rms(r) > .002, "A sequencer plays Aether in the rack");
}
