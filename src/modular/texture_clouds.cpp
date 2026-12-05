// Cumulus: the Clouds DSP (Émilie Gillet, MIT), compiled unchanged from third_party/mutable/clouds,
// in a host that does the job of the firmware's main loop (clouds.cc), CV scaling (cv_scaler.cc),
// buttons (ui.cc) and codec. Each host rule below cites its upstream source.
#include "texture_clouds.h"
#include "firmware_host.h"

#include "clouds/dsp/granular_processor.h"
#include "clouds/resources.h"
#include "stmlib/dsp/dsp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace optisynth {
namespace {
enum Param { Position, Size, Pitch, Density, Texture, InputGain, DryWet, Spread, Feedback, Reverb,
             BlendTarget, Freeze, Quality, Mode, GentleFeedback, ParamCount };
enum Input { InStereo, InL, InR, FreezeIn, TrigIn, PositionCv, SizeCv, VOctCv, BlendCv, DensityCv, TextureCv, InputCount };
constexpr int kCodecBlock = 32;                  // clouds.cc: codec.Start(32, ...) at 32 kHz
constexpr int kHostBlock = kCodecBlock * 3 / 2;  // the same millisecond at 48 kHz
constexpr int kAdcLatency = 5;                   // cv_scaler.h
constexpr float kGateThreshold = .25f;
// Rack control 1.0 is 5 V. The CV inputs are calibrated for +-5 V over the ADC's 10 V span (manual).
constexpr float kRackToAdc = .5f;

// At 90% travel the original processor is still at 0.82, near the end
// of the measured decaying range. Join smoothly to its full gain at 100%.
float gentlerFeedback(float x) {
    constexpr float knee = .9f, level = .82f;
    if (x <= knee) return level * (3.f * x) / (knee + 2.f * x);
    const float t = (x - knee) / (1.f - knee);
    const float slope = level * (1.f - knee) / (3.f * knee);
    return level + t * (slope + t * (1.f - level - slope));
}

class Cumulus final : public AudioModule {
public:
    explicit Cumulus(const NodeSpec& node) : definition(panel(node.type)) {
        for (size_t i = 0; i < definition.parameters.size(); ++i) controls->values[i].store(definition.parameters[i].initial);
        for (const auto& saved : node.parameters) {
            const auto& id = saved.first;
            const float value = saved.second;
            const auto it = std::find_if(definition.parameters.begin(), definition.parameters.end(), [&](const Parameter& p) { return p.id == id; });
            if (it == definition.parameters.end() || !std::isfinite(value) || value < it->minimum || value > it->maximum)
                throw std::invalid_argument("Invalid parameter: " + node.id + "." + id);
            controls->values[size_t(it - definition.parameters.begin())].store(value);
        }
        // clouds.cc: uint8_t block_mem[118784] and block_ccm[65536 - 128].
        large.reset(new uint8_t[118784]()); small.reset(new uint8_t[65536 - 128]());
        processor = firmware::makeZeroed<clouds::GranularProcessor>();
        processor->Init(large.get(), 118784, small.get(), 65536 - 128);
        curveMix = controls->values[GentleFeedback].load() >= .5f ? 1.f : 0.f;
        quality = std::clamp(int(std::lround(controls->values[Quality].load())), 0, 3);
        mode = std::clamp(int(std::lround(controls->values[Mode].load())), 0, 3);
        processor->set_quality(quality);
        processor->set_playback_mode(clouds::PlaybackMode(mode));
        freezeParam = controls->values[Freeze].load() >= .5f;
        auto* p = processor->mutable_parameters();
        p->trigger = p->gate = false;
        processor->Prepare();   // clouds_test.cc prepares once before the first block
        processor->set_freeze(freezeParam);
        bridge.reset();
        // Start the smoothers at their targets, as a module that has been powered on for a while.
        for (int i = 0; i < ParamCount; ++i) pot[size_t(i)] = controls->values[size_t(i)].load();
        for (int i = 0; i < 4; ++i) blend[size_t(i)] = controls->values[size_t(DryWet + i)].load();
    }

    void patched(const std::vector<int>& sources) override {
        for (int i = 0; i < InputCount && size_t(i) < sources.size(); ++i) wired[size_t(i)] = sources[size_t(i)] != 0;
    }

    void process(const AudioBlock& b) noexcept override {
        for (int i = 0; i < b.frames; ++i) {
            b.outputs[0][i] = heldL[size_t(position)];
            b.outputsRight[0][i] = heldR[size_t(position)];
            // IN R is normalled to IN L (manual); In takes a stereo cable from the rack.
            const float left = wired[InL] ? b.inputs[InL][i] : wired[InStereo] ? b.inputs[InStereo][i] : 0.f;
            const float right = wired[InR] ? b.inputs[InR][i] : wired[InStereo] ? b.inputsRight[InStereo][i] : left;
            pendingL[size_t(position)] = left;
            pendingR[size_t(position)] = right;
            freezeHigh = freezeHigh || b.inputs[FreezeIn][i] > kGateThreshold;
            freezeLow = freezeLow || b.inputs[FreezeIn][i] <= kGateThreshold;
            const bool trig = b.inputs[TrigIn][i] > kGateThreshold;
            trigRise = trigRise || (trig && !trigWas);
            trigGate = trigGate || trig;
            trigWas = trig;
            if (++position == kHostBlock) {
                for (int k = PositionCv; k < InputCount; ++k) lastCv[size_t(k)] = b.inputs[k][i];
                lastFreeze = b.inputs[FreezeIn][i] > kGateThreshold;
                block(b.parameters);
                position = 0;
            }
        }
    }

private:
    float parameter(const float* effective, int i) const {
        const auto& p = definition.parameters[size_t(i)];
        const float v = effective ? effective[i] : controls->values[size_t(i)].load(std::memory_order_relaxed);
        return std::isfinite(v) ? std::clamp(v, p.minimum, p.maximum) : p.initial;
    }
    float cvIn(int k) const { return wired[size_t(k)] ? lastCv[size_t(k)] * kRackToAdc : 0.f; }

    void block(const float* effective) noexcept {
        // ui.cc: quality and playback mode are set from the buttons; Prepare() resets the buffers.
        const int q = std::clamp(int(std::lround(parameter(effective, Quality))), 0, 3);
        const int m = std::clamp(int(std::lround(parameter(effective, Mode))), 0, 3);
        if (q != quality || m != mode) {
            const bool wasFrozen = processor->frozen();
            quality = q;
            mode = m;
            processor->set_quality(q);
            processor->set_playback_mode(clouds::PlaybackMode(m));
            processor->Prepare();
            processor->set_freeze(wasFrozen);
        }
        // Freeze: the button toggles; the gate's edges set and clear it (ui.cc, cv_scaler.cc).
        const bool button = parameter(effective, Freeze) >= .5f;
        if (button != freezeParam) { freezeParam = button; processor->set_freeze(button); }
        if (wired[FreezeIn]) {
            if (lastFreeze && !freezeWas) processor->set_freeze(true);
            else if (!lastFreeze && freezeWas) processor->set_freeze(false);
            freezeWas = lastFreeze;
        }
        freezeHigh = freezeLow = false;

        // cv_scaler.cc: one-pole smoothing per block with the firmware's coefficients.
        auto smooth = [](float& state, float target, float coefficient) { state += coefficient * (target - state); };
        smooth(pot[Position], parameter(effective, Position) + cvIn(PositionCv), .05f);   // pot and CV share one ADC channel
        smooth(pot[Density], parameter(effective, Density) + cvIn(DensityCv), .01f);
        smooth(pot[Size], parameter(effective, Size), .01f);
        smooth(cvSize, cvIn(SizeCv), .1f);
        smooth(pot[Pitch], parameter(effective, Pitch), .01f);
        smooth(pot[Texture], parameter(effective, Texture), .01f);
        smooth(cvTexture, cvIn(TextureCv), .01f);
        smooth(cvBlend, cvIn(BlendCv), .2f);
        auto* p = processor->mutable_parameters();
        p->position = pot[Position];
        p->texture = std::clamp(pot[Texture] + 2.f * cvTexture, 0.f, 1.f);
        p->density = std::clamp(pot[Density], 0.f, 1.f);
        p->size = std::clamp(pot[Size] + cvSize, 0.f, 1.f);
        // Blend: four values; the BLEND CV modulates the selected one (UpdateBlendParameters).
        const int target = std::clamp(int(std::lround(parameter(effective, BlendTarget))), 0, 3);
        for (int i = 0; i < 4; ++i) {
            smooth(blend[size_t(i)], parameter(effective, DryWet + i), .05f);
            smooth(blendMod[size_t(i)], i == target ? 2.f * cvBlend : 0.f, i == target ? .1f : .002f);
        }
        p->dry_wet = std::clamp((blend[0] + blendMod[0]) * 1.05f - .025f, 0.f, 1.f);
        p->stereo_spread = std::clamp(blend[1] + blendMod[1], 0.f, 1.f);
        const float feedback = std::clamp(blend[2] + blendMod[2], 0.f, 1.f);
        const float targetMix = parameter(effective, GentleFeedback) >= .5f ? 1.f : 0.f;
        // Crossfade over 20 codec blocks (20 ms) when switching a ringing loop.
        curveMix += std::clamp(targetMix - curveMix, -.05f, .05f);
        p->feedback = feedback + curveMix * (gentlerFeedback(feedback) - feedback);
        p->reverb = std::clamp(blend[3] + blendMod[3], 0.f, 1.f);
        // Pitch: the quantised pot law plus V/OCT, slewed unless it jumps by half a semitone.
        const float noteIn = wired[VOctCv] ? lastCv[VOctCv] * 60.f : 0.f;
        if (std::fabs(noteIn - note) > .5f) note = noteIn; else note += .2f * (noteIn - note);
        p->pitch = std::clamp(textureCloudsPitch(pot[Pitch]) + note, -48.f, 48.f);
        // TRIG and its gate reach the processor kAdcLatency blocks later.
        p->trigger = trigHistory[0]; p->gate = gateHistory[0];
        for (int i = 0; i < kAdcLatency - 1; ++i) { trigHistory[size_t(i)] = trigHistory[size_t(i + 1)]; gateHistory[size_t(i)] = gateHistory[size_t(i + 1)]; }
        trigHistory[kAdcLatency - 1] = trigRise && wired[TrigIn];
        gateHistory[kAdcLatency - 1] = trigGate && wired[TrigIn];
        trigRise = trigGate = false;

        // Codec: 48 kHz to 32 kHz, input gain, 16-bit frames, then back.
        const float gain = std::pow(10.f, parameter(effective, InputGain) / 20.f);
        float hostL[kHostBlock], hostR[kHostBlock], codecL[kCodecBlock], codecR[kCodecBlock];
        for (int i = 0; i < kHostBlock; ++i) { hostL[i] = pendingL[size_t(i)] * gain; hostR[i] = pendingR[size_t(i)] * gain; }
        const float* hostIn[2] = {hostL, hostR};
        float* codecOut[2] = {codecL, codecR};
        bridge.down(hostIn, codecOut);
        clouds::ShortFrame in[kCodecBlock], out[kCodecBlock];
        float peak = 0;
        for (int i = 0; i < kCodecBlock; ++i) {
            in[i].l = stmlib::Clip16(int32_t(codecL[i] * 32768.f));
            in[i].r = stmlib::Clip16(int32_t(codecR[i] * 32768.f));
            peak = std::max(peak, std::max(std::fabs(codecL[i]), std::fabs(codecR[i])));
        }
        processor->Process(in, out, size_t(kCodecBlock));
        processor->Prepare();   // the firmware's idle loop; clouds_test.cc calls it after each block
        // SoftConvert halves the signal to leave room for its soft clipping; the output stage restores it
        // (assumption: no schematic here). Fully dry then gives the crossfade's 0.707 x input.
        for (int i = 0; i < kCodecBlock; ++i) { codecL[i] = out[i].l / 16384.f; codecR[i] = out[i].r / 16384.f; }
        const float* codecIn[2] = {codecL, codecR};
        float* hostOut[2] = {heldL.data(), heldR.data()};
        bridge.up(codecIn, hostOut);
        // meter.h follows the input, or the output when frozen.
        float outPeak = 0;
        for (int i = 0; i < kCodecBlock; ++i) outPeak = std::max(outPeak, std::max(std::fabs(codecL[i]), std::fabs(codecR[i])));
        const bool frozen = processor->frozen();
        const float level = frozen ? outPeak : peak;
        meter = std::max(level, meter * .97f);
        controls->meters[kCumulusLevel].store(meter, std::memory_order_relaxed);
        controls->meters[kCumulusFrozen].store(frozen ? 1.f : 0.f, std::memory_order_relaxed);
        controls->meters[kCumulusClipping].store(level > .97f ? 1.f : 0.f, std::memory_order_relaxed);
    }

    float curveMix = 0.f;
    Panel definition;
    firmware::Zeroed<clouds::GranularProcessor> processor;
    std::unique_ptr<uint8_t[]> large, small;
    firmware::Bridge32k<kHostBlock> bridge;
    std::array<float, ParamCount> pot{};
    std::array<float, 4> blend{}, blendMod{};
    std::array<float, InputCount> lastCv{};
    std::array<bool, InputCount> wired{};
    std::array<float, kHostBlock> pendingL{}, pendingR{}, heldL{}, heldR{};
    std::array<bool, kAdcLatency> trigHistory{}, gateHistory{};
    float cvSize = 0, cvTexture = 0, cvBlend = 0, note = 0, meter = 0;
    int position = 0, quality = 0, mode = 0;
    bool freezeParam = false, freezeWas = false, lastFreeze = false, freezeHigh = false, freezeLow = false;
    bool trigRise = false, trigGate = false, trigWas = false;
};
}  // namespace

float textureCloudsPitch(float knob) {
    if (knob >= 1.f) return clouds::lut_quantized_pitch[1024];
    return stmlib::Interpolate(clouds::lut_quantized_pitch, std::max(knob, 0.f), 1024.f);
}

Panel textureCloudsPanel() {
    return {"fx.granular_texture", "Texture synthesizer", "Texture synthesizer: granular, time-stretch, looping delay and spectral modes from the open Clouds design", "effect", {
        {"position", "Position", "", 0, 1, .4f},
        {"size", "Size", "", 0, 1, .5f},
        {"pitch", "Pitch", "", 0, 1, .5f},
        {"density", "Density", "", 0, 1, .7f},
        {"texture", "Texture", "", 0, 1, .5f},
        {"input_gain", "Input gain", "dB", -18, 6, 0},
        {"dry_wet", "Dry/wet", "", 0, 1, .5f},
        {"spread", "Stereo spread", "", 0, 1, 0},
        {"feedback", "Feedback", "", 0, 1, 0},
        {"reverb", "Reverb", "", 0, 1, 0},
        {"blend_target", "Blend CV target", "", 0, 3, 0, false, 1, {"Dry/wet", "Stereo spread", "Feedback", "Reverb"}},
        {"freeze", "Freeze", "", 0, 1, 0, false, 1},
        {"quality", "Quality", "", 0, 3, 0, false, 1, {"16-bit stereo, 1 s", "16-bit mono, 2 s", "8-bit stereo, 4 s", "8-bit mono, 8 s"}},
        {"mode", "Mode", "", 0, 3, 0, false, 1, {"Granular", "Pitch shifter / time stretcher", "Looping delay", "Spectral"}},
        {"gentle_feedback", "Gentler feedback", "", 0, 1, 0, false, 1}}};
}

void textureCloudsPorts(ModuleType& type) {
    type.inputs = {{"in", SignalType::Audio, false, 2}, {"in_l", SignalType::Audio}, {"in_r", SignalType::Audio},
                   {"freeze", SignalType::Control}, {"trig", SignalType::Control}, {"position", SignalType::Control},
                   {"size", SignalType::Control}, {"v_oct", SignalType::Control}, {"blend", SignalType::Control},
                   {"density", SignalType::Control}, {"texture", SignalType::Control}};
    type.outputs = {{"out", SignalType::Audio, false, 2}};
}

std::unique_ptr<AudioModule> makeTextureClouds(const NodeSpec& node) { return std::make_unique<Cumulus>(node); }
}  // namespace optisynth
