// Request 151: Cumulus hosts the unchanged Clouds DSP. These checks hold the host to the
// behaviour the Clouds manual and firmware document.
#include "../src/modular/texture_clouds.h"
#include <chrono>

static void textureCloudsChecks() {
    using Settings = std::vector<std::pair<std::string, float>>;
    enum { InStereo, InL, InR, FreezeIn, TrigIn, PositionCv, SizeCv, VOctCv, BlendCv, DensityCv, TextureCv, Inputs };
    struct Take { std::vector<float> l, r; };
    auto render = [](Settings settings, std::vector<int> patched, double seconds,
                     std::function<void(int, std::array<std::array<float, quantum>, Inputs>&)> feed, bool watch = false) {
        Take take;
        auto unit = makeAnalog({"cumulus", "fx.granular_texture", std::move(settings)}, {});
        patched.resize(Inputs, 0);
        unit->patched(patched);
        std::array<std::array<float, quantum>, Inputs> in{};
        std::array<float, quantum> outL{}, outR{};
        const float* inputs[Inputs];
        for (int i = 0; i < Inputs; ++i) inputs[i] = in[size_t(i)].data();
        float* dstL[]{outL.data()}; float* dstR[]{outR.data()};
        const int total = int(seconds * 48000) / quantum * quantum;
        if (watch) { allocations = 0; watchAllocations = true; }
        for (int pos = 0; pos < total; pos += quantum) {
            for (auto& channel : in) channel.fill(0);
            feed(pos, in);
            unit->process({quantum, {}, inputs, dstL, inputs, dstR});
            if (!watch) { take.l.insert(take.l.end(), outL.begin(), outL.end()); take.r.insert(take.r.end(), outR.begin(), outR.end()); }
        }
        if (watch) { watchAllocations = false; check(allocations == 0, "Cumulus renders without allocation"); }
        return take;
    };
    auto sine = [](double hz, float level, double until = 1e9) {
        return [hz, level, until](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
            for (int i = 0; i < quantum; ++i) {
                const double t = double(pos + i) / 48000;
                in[InL][size_t(i)] = t < until ? level * float(std::sin(6.283185307179586 * hz * t)) : 0.f;
            }
        };
    };
    auto slice = [](const std::vector<float>& x, double from, double to) {
        return std::vector<float>(x.begin() + long(from * 48000), x.begin() + long(std::min<double>(to * 48000, double(x.size()))));
    };
    auto rms = [](const std::vector<float>& x) { double s = 0; for (float v : x) s += double(v) * v; return std::sqrt(s / double(std::max<size_t>(1, x.size()))); };
    auto tone = [](const std::vector<float>& x, double hz) {
        const double w = 6.283185307179586 * hz / 48000, c = 2 * std::cos(w); double s1 = 0, s2 = 0;
        for (float v : x) { const double s = v + c * s1 - s2; s2 = s1; s1 = s; }
        return std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / double(x.size());
    };
    // Share of energy away from the tone and its first harmonics.
    auto impurity = [&](const std::vector<float>& x, double hz) {
        double total = 0, near = 0;
        for (double f = 40; f < 15000; f += 20) {
            const double e = std::pow(tone(x, f), 2.0);
            total += e;
            for (int k = 1; k <= 6; ++k) if (std::abs(f - k * hz) < 30) near += e;
        }
        return (total - near) / (total + 1e-30);
    };
    const std::vector<int> left{0, 1};

    check(textureCloudsPitch(.5f) == 0 && textureCloudsPitch(0) == -24 && textureCloudsPitch(1) == 24, "Pitch knob spans two octaves either way");

    // Fully dry: the input passes through the 32 kHz codec at the crossfade's 0.707 (lut_xfade_out[0]).
    const auto dry = render({{"dry_wet", 0}}, left, 1.0, sine(440, .4f));
    const double dryRatio = rms(slice(dry.l, .5, 1)) / (.4 / std::sqrt(2.0));
    std::printf("Cumulus dry gain %.3f, right %.3f\n", dryRatio, rms(slice(dry.r, .5, 1)) / (.4 / std::sqrt(2.0)));
    check(std::abs(dryRatio - .7071) < .05 && rms(slice(dry.r, .5, 1)) > .18, "Dry signal passes at the crossfade's level; IN R follows IN L");
    check(impurity(slice(dry.l, .5, 1), 440) < 1e-3, "The dry path through the codec stays clean");

    // Granular: Density at 12 o'clock plays no grains; clockwise plays random grains.
    const auto none = render({{"dry_wet", 1}, {"density", .5f}}, left, 2.0, sine(440, .4f));
    const auto some = render({{"dry_wet", 1}, {"density", .8f}}, left, 2.0, sine(440, .4f));
    check(rms(slice(none.l, 1, 2)) < .002 && rms(slice(some.l, 1, 2)) > .02, "Density sets the grain rate, none at 12 o'clock");

    // TRIG plays one grain with Density at 12 o'clock.
    auto trig = [&](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
        sine(440, .4f)(pos, in);
        for (int i = 0; i < quantum; ++i) in[TrigIn][size_t(i)] = (pos + i) >= 48000 && (pos + i) < 48480 ? 1.f : 0.f;
    };
    const auto trigged = render({{"dry_wet", 1}, {"density", .5f}, {"size", .6f}}, {0, 1, 0, 0, 1}, 2.0, trig);
    check(rms(slice(trigged.l, .5, .95)) < .002 && rms(slice(trigged.l, 1.0, 1.3)) > .01, "A trigger plays a grain");

    // Freeze keeps the material after the source stops.
    auto stopping = sine(440, .4f, 1.0);
    const auto held = render({{"dry_wet", 1}, {"density", .8f}, {"freeze", 1}}, left, 2.5, [&](int pos, auto& in) { stopping(pos, in); });
    const auto lost = render({{"dry_wet", 1}, {"density", .8f}}, left, 2.5, [&](int pos, auto& in) { stopping(pos, in); });
    check(rms(slice(held.l, .2, .8)) < .001, "Recalling Freeze on keeps the empty buffer frozen despite incoming audio");
    // The freeze switch is on from the start, so nothing was recorded; use the gate instead.
    auto gated = [&](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
        stopping(pos, in);
        for (int i = 0; i < quantum; ++i) in[FreezeIn][size_t(i)] = (pos + i) >= 43200 ? 1.f : 0.f;
    };
    const auto frozen = render({{"dry_wet", 1}, {"density", .8f}}, {0, 1, 0, 1}, 2.5, gated);
    check(rms(slice(frozen.l, 1.8, 2.5)) > 5 * rms(slice(lost.l, 1.8, 2.5)), "The Freeze gate holds the buffer after the source stops");

    // Four playback modes, each its own sound, all finite.
    std::vector<std::vector<float>> modes;
    for (int m = 0; m < 4; ++m) modes.push_back(slice(render({{"dry_wet", 1}, {"mode", float(m)}, {"density", .75f}, {"position", .3f}}, left, 3.0,
                                                             sine(330, .4f)).l, 1.5, 3));
    bool distinct = true;
    for (int a = 0; a < 4; ++a) {
        std::printf("Cumulus mode %d level %.4f\n", a, rms(modes[size_t(a)]));
        distinct &= rms(modes[size_t(a)]) > .005 && std::all_of(modes[size_t(a)].begin(), modes[size_t(a)].end(), [](float v) { return std::isfinite(v); });
        for (int b = a + 1; b < 4; ++b) {
            double s = 0, x = 0, y = 0;
            for (size_t i = 0; i < modes[size_t(a)].size(); ++i) { s += double(modes[size_t(a)][i]) * modes[size_t(b)][i]; x += double(modes[size_t(a)][i]) * modes[size_t(a)][i]; y += double(modes[size_t(b)][i]) * modes[size_t(b)][i]; }
            distinct &= s / std::sqrt(x * y + 1e-30) < .95;
        }
    }
    check(distinct, "Granular, stretch, looping delay and spectral modes all sound and differ");

    // Quality: 8-bit mu-law adds noise to the recording (wet path).
    // Looping delay, Density 0 (no diffusion), a short delay. Not frozen, the delay time glides to
    // Position with a 0.6 s time constant (looping_sample_player.h), lowering the pitch while it moves;
    // measure once it has settled.
    // (8-bit runs internally at 16 kHz, so the same per-sample glide takes twice as long: 1.25 s.)
    const Settings settle{{"dry_wet", 1}, {"mode", 2}, {"density", 0}, {"position", .01f}};
    auto with = [](Settings s, std::pair<std::string, float> extra) { s.push_back(extra); return s; };
    const auto hi = render(with(settle, {"quality", 0}), left, 4.0, sine(440, .4f));
    const auto lo = render(with(settle, {"quality", 2}), left, 4.0, sine(440, .4f));
    const auto hiSeg = slice(hi.l, 3, 4), loSeg = slice(lo.l, 3, 4);
    const double hiNoise = impurity(hiSeg, 440), loNoise = impurity(loSeg, 440);
    std::printf("Cumulus looping delay noise share: 16-bit %.2e, 8-bit %.2e\n", hiNoise, loNoise);
    auto peak = [&](const std::vector<float>& x) { double best = 0, at = 0; for (double f = 380; f <= 500; f += 1) { const double v = tone(x, f); if (v > best) { best = v; at = f; } } return at; };
    std::printf("Cumulus looping delay settled peak: 16-bit %.0f Hz, 8-bit %.0f Hz\n", peak(hiSeg), peak(loSeg));
    check(std::abs(peak(hiSeg) - 440) <= 3 && std::abs(peak(loSeg) - 440) <= 3, "The looping delay settles to the input pitch");
    check(loNoise > 3 * hiNoise, "8-bit quality is noisier than 16-bit");

    // V/OCT: +1 V transposes the stretched signal up an octave.
    auto octave = [&](int pos, std::array<std::array<float, quantum>, Inputs>& in) {
        sine(220, .4f)(pos, in); for (auto& v : in[VOctCv]) v = .2f; };
    const auto up = render({{"dry_wet", 1}, {"mode", 1}, {"density", .5f}}, {0, 1, 0, 0, 0, 0, 0, 1}, 2.0, octave);
    const auto seg = slice(up.l, 1, 2);
    std::printf("Cumulus stretch +1 V: 440 Hz %.5f, 220 Hz %.5f\n", tone(seg, 440), tone(seg, 220));
    check(tone(seg, 440) > 3 * tone(seg, 220), "V/OCT transposes by an octave per volt");

    // No allocation; cost per mode in an optimised build.
    render({{"dry_wet", 1}, {"mode", 3}}, left, .5, sine(440, .4f), true);
    for (int m = 0; m < 4; ++m) {
        const auto start = std::chrono::steady_clock::now();
        render({{"dry_wet", 1}, {"mode", float(m)}, {"density", .8f}}, left, 3.0, sine(440, .4f));
        const double share = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() / 3.0;
        std::printf("Cumulus mode %d: %.1f%% of real time\n", m, share * 100);
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
        continue;
#endif
#endif
        check(share < .25, "Cumulus runs well inside real time");
    }

    // On identical loop input the optional curve should lift midrange returns
    // and postpone the onset of regeneration while retaining both end stops.
    auto tailAt = [&](float feedback, int gentle) {
        Settings settings{{"mode", 2}, {"dry_wet", 1}, {"position", .42f}, {"density", .5f},
                          {"texture", .5f}, {"feedback", feedback}};
        if (gentle >= 0) settings.emplace_back("gentle_feedback", float(gentle));
        return rms(slice(render(settings, left, 4, sine(440, .25f, .35)).l, 1.3, 2.3));
    };
    check(tailAt(.5f, -1) == tailAt(.5f, 0), "Old patches recall the original feedback curve");
    check(tailAt(0, 0) == tailAt(0, 1) && tailAt(1, 0) == tailAt(1, 1),
          "Feedback curves share zero return and maximum regeneration");
    check(tailAt(.5f, 1) > 1.6 * tailAt(.5f, 0) && tailAt(.9f, 1) < tailAt(.9f, 0),
          "Gentler feedback brings up middle repeats and extends the decaying range");

    // In the rack, fed by an oscillator.
    GraphSpec g;
    g.nodes = {{"tone", "osc.sine", {{"level", .5f}}}, {"cumulus", "fx.granular_texture", {{"dry_wet", .7f}}}};
    g.connections = {{{"tone", "out"}, {"cumulus", "in_l"}}};
    g.outputs = {{"cumulus", "out"}};
    Runtime rack(g);
    std::vector<float> l(96000), r(96000);
    for (int at = 0; at < 96000; at += 512) rack.render(l.data() + at, r.data() + at, std::min(512, 96000 - at), {69, .8f, true, at == 0});
    check(rms(slice(l, 1, 2)) > .02 && rms(slice(r, 1, 2)) > .02, "Cumulus processes audio in the rack");
}
