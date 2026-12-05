// Halo: the Rings DSP (Émilie Gillet, MIT), compiled unchanged from third_party/mutable/rings,
// in a host that does the job of the firmware's main loop (rings.cc), CV scaling
// (cv_scaler.cc) and buttons (ui.cc). Each host rule below cites its upstream source.
#include "physical_resonator.h"

#include "rings/dsp/part.h"
#include "rings/dsp/string_synth_part.h"
#include "rings/dsp/strummer.h"
#include "stmlib/dsp/dsp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <vector>

namespace optisynth {
namespace {
enum Param { Frequency, Structure, Brightness, Damping, Position,
             FmAmt, StructureAmt, BrightnessAmt, DampingAmt, PositionAmt,
             Polyphony, Model, StringSynth, ParamCount };
// The rack appends the notes input to every resonator-family module, so it comes last.
enum Input { In, Strum, Pitch, Fm, StructureCv, BrightnessCv, DampingCv, PositionCv, Notes, InputCount };
constexpr int kBlock = int(rings::kMaxBlockSize);   // 24 samples at 48 kHz, as the codec delivers them
constexpr float kGateThreshold = .25f;
// Rack control 1.0 is 5 V. The Rings ADC spans 10 V over 0..1, so 1 V is 0.1 (cv_scaler.cc).
constexpr float kVolt = .1f, kRackVolts = 5.f;
// The FM socket is normalled to 1/12 V, so its attenuverter fine-tunes by about one semitone (manual).
constexpr float kFmNormal = kVolt / 12.f;
constexpr float kNoiseGateThreshold = .00003f;   // rings.cc
// Notes play at their written pitch with Frequency at 12 o'clock (tonic 12 + 30).
constexpr int kNoteOffset = 42;
// The strummer ignores strums for 10 ms (Strummer::Init(0.01f, ...)). Queued notes wait for it.
constexpr int kStrumSpacing = 21;

// The firmware's Part, StringSynthPart and Strummer are globals, so they start zeroed
// before Init(); their constructors are empty. Allocate them the same way.
template <class T> struct ZeroedDelete { void operator()(T* p) const { p->~T(); std::free(p); } };
template <class T> using Zeroed = std::unique_ptr<T, ZeroedDelete<T>>;
template <class T> Zeroed<T> makeZeroed() {
    void* memory = std::calloc(1, sizeof(T));
    if (!memory) throw std::bad_alloc();
    return Zeroed<T>(new (memory) T());
}

float quadratic(float raw) { const float v = raw - .5f, v2 = v * v * 4.f * 3.3f; return v < 0 ? -v2 : v2; }
float quartic(float raw) { const float v = raw - .5f, v2 = v * v * 4.f, v4 = v2 * v2 * 3.3f; return v < 0 ? -v4 : v4; }

class Halo final : public AudioModule {
public:
    explicit Halo(const NodeSpec& node) : definition(panel(node.type)) {
        for (size_t i = 0; i < definition.parameters.size(); ++i) controls->values[i].store(definition.parameters[i].initial);
        for (const auto& saved : node.parameters) {
            const auto& id = saved.first;
            const float value = saved.second;
            const auto it = std::find_if(definition.parameters.begin(), definition.parameters.end(), [&](const Parameter& p) { return p.id == id; });
            if (it == definition.parameters.end() || !std::isfinite(value) || value < it->minimum || value > it->maximum)
                throw std::invalid_argument("Invalid parameter: " + node.id + "." + id);
            controls->values[size_t(it - definition.parameters.begin())].store(value);
        }
        reverb.assign(32768, 0);   // rings.cc: uint16_t reverb_buffer[32768], shared by both parts
        part = makeZeroed<rings::Part>();
        synth = makeZeroed<rings::StringSynthPart>();
        strummer = makeZeroed<rings::Strummer>();
        part->Init(reverb.data());
        synth->Init(reverb.data());
        strummer->Init(.01f, rings::kSampleRate / float(kBlock));
        // cv_scaler.cc channel settings: one-pole coefficients per block.
        static constexpr float cvLp[InputCount] = {0, 0, 1.f, 1.f, .1f, .1f, .05f, .01f, 0};
        std::copy(std::begin(cvLp), std::end(cvLp), lpCv.begin());
        for (int i = 0; i < ParamCount; ++i) {
            float raw = controls->values[size_t(i)].load();
            if (i >= FmAmt && i <= PositionAmt) raw = (raw + 1.f) * .5f;
            pot[size_t(i)] = i == FmAmt ? quartic(raw) : i > FmAmt && i <= PositionAmt ? quadratic(raw) : raw;
        }
        applyModes(true);
    }

    void patched(const std::vector<int>& sources) override {
        for (int i = 0; i < InputCount && size_t(i) < sources.size(); ++i) wired[size_t(i)] = sources[size_t(i)] != 0;
    }

    void patchedOutputs(const std::vector<bool>& outputs) override {
        singleMonoJack = outputs[1] != outputs[2];
    }

    void process(const AudioBlock& b) noexcept override {
        // A note input splits the block at each event; the trigger belongs to the slice's first sample.
        const bool acceptsKeyboard = !wired[Pitch] && !wired[Strum] && !wired[In];
        if (b.note.trigger && (wired[Notes] || acceptsKeyboard) && queued < int(queue.size())) {
            queue[size_t((head + queued++) % int(queue.size()))] = b.note.midi;
            keyboardPlayed = !wired[Notes];
        }
        for (int i = 0; i < b.frames; ++i) {
            b.outputs[0][i] = outL[size_t(position)];
            b.outputsRight[0][i] = outR[size_t(position)];
            const float left = outL[size_t(position)], right = outR[size_t(position)];
            b.outputs[1][i] = singleMonoJack ? .5f * (left + right) : left;
            b.outputs[2][i] = singleMonoJack ? .5f * (left + right) : right;
            input[size_t(position)] = b.inputs[In][i];
            strumHigh |= b.inputs[Strum][i] > kGateThreshold && !strumWasHigh;
            strumWasHigh = b.inputs[Strum][i] > kGateThreshold;
            if (++position == kBlock) {
                for (int k = Pitch; k <= PositionCv; ++k) lastCv[size_t(k)] = b.inputs[k][i];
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

    // ui.cc: the polyphony and model buttons call set_polyphony / set_model / set_fx.
    void applyModes(bool force) noexcept {
        const int polyphony = 1 + std::clamp(int(std::lround(controls->values[Polyphony].load())), 0, 3);
        const int model = std::clamp(int(std::lround(controls->values[Model].load())), 0, 5);
        if (force || polyphony != currentPolyphony) { part->set_polyphony(polyphony); synth->set_polyphony(polyphony); currentPolyphony = polyphony; }
        if (force || model != currentModel) { part->set_model(rings::ResonatorModel(model)); synth->set_fx(rings::FxType(model)); currentModel = model; }
    }

    void block(const float* effective) noexcept {
        // Pots and attenuverters, smoothed as cv_scaler.cc does (pots 0.01, attenuverters 0.005).
        for (int i = Frequency; i <= PositionAmt; ++i) {
            float raw = parameter(effective, i);
            if (i >= FmAmt) raw = (raw + 1.f) * .5f;
            const float value = i == FmAmt ? quartic(raw) : i > FmAmt ? quadratic(raw) : raw;
            pot[size_t(i)] += (i >= FmAmt ? .005f : .01f) * (value - pot[size_t(i)]);
        }
        // CV inputs in Rings units, then the same one-pole filters.
        for (int k = Pitch; k <= PositionCv; ++k) {
            float v = wired[size_t(k)] ? lastCv[size_t(k)] * kRackVolts * kVolt : 0.f;
            if (k == Fm && !wired[Fm]) v = kFmNormal;
            if (k == Pitch) v = wired[Pitch] ? lastCv[size_t(k)] * 60.f : 0.f;   // semitones, 1 V/oct
            cv[size_t(k)] += lpCv[size_t(k)] * (v - cv[size_t(k)]);
        }
        applyModes(false);

        rings::Patch patch;
        auto attenuvert = [&](int potIndex, int amtIndex, int cvIndex, float hi) {
            return std::clamp(cv[size_t(cvIndex)] * pot[size_t(amtIndex)] + pot[size_t(potIndex)], 0.f, hi);
        };
        patch.structure = attenuvert(Structure, StructureAmt, StructureCv, .9995f);
        patch.brightness = attenuvert(Brightness, BrightnessAmt, BrightnessCv, 1.f);
        patch.damping = attenuvert(Damping, DampingAmt, DampingCv, 1.f);
        patch.position = attenuvert(Position, PositionAmt, PositionCv, 1.f);

        rings::PerformanceState state;
        // FM: 48 semitones per Rings unit, slewed unless it jumps by 0.8 (cv_scaler.cc).
        const float fm = cv[Fm] * 48.f, error = fm - fmCv;
        fmCv = std::fabs(error) >= .8f ? fm : fmCv + .02f * error;
        state.fm = std::clamp(fmCv * pot[FmAmt], -48.f, 48.f);
        // Frequency: 0..60 semitones, quantised with hysteresis when a pitch source is patched.
        const float transpose = 60.f * pot[Frequency];
        const float hysteresis = transpose - float(quantised) > 0 ? -.3f : .3f;
        quantised = int(transpose + hysteresis + .5f);
        // A note input is the V/OCT and STRUM pair of the hardware; queued notes wait out the strummer.
        bool noteStrum = false;
        if (blocksSinceNote < kStrumSpacing) ++blocksSinceNote;
        if (queued && blocksSinceNote >= kStrumSpacing) {
            noteValue = float(queue[size_t(head)] - kNoteOffset);
            head = (head + 1) % int(queue.size()); --queued; blocksSinceNote = 0; noteStrum = true;
        }
        state.internal_exciter = !wired[In];
        const bool notesDrive = wired[Notes] || keyboardPlayed;
        state.internal_strum = !wired[Strum] && !notesDrive;
        state.internal_note = !wired[Pitch] && !notesDrive;
        state.note = (notesDrive ? noteValue : 0.f) + cv[Pitch];
        state.tonic = 12.f + float(quantised);
        state.strum = strumHigh || noteStrum;
        strumHigh = false;
        if (state.internal_note) { state.note = 0.f; state.tonic = 12.f + transpose; }   // no quantisation
        // Chord for the sympathetic strings and the string synth, with hysteresis (cv_scaler.cc).
        float chordValue = (cv[StructureCv] * pot[StructureAmt] + pot[Structure]) * float(rings::kNumChords - 1);
        const float chordHysteresis = chordValue - float(chord) > 0 ? -.1f : .1f;
        chord = std::clamp(int(chordValue + chordHysteresis + .5f), 0, int(rings::kNumChords) - 1);
        state.chord = chord;

        float in[kBlock], out[kBlock], aux[kBlock];
        const bool stringSynth = parameter(effective, StringSynth) >= .5f;
        if (stringSynth) {
            for (int i = 0; i < kBlock; ++i) in[i] = input[size_t(i)];
            strummer->Process(nullptr, size_t(kBlock), &state);
            synth->Process(state, patch, in, out, aux, size_t(kBlock));
        } else {
            for (int i = 0; i < kBlock; ++i) {   // rings.cc noise gate
                const float sample = input[size_t(i)];
                const float e = sample * sample - inLevel;
                inLevel += e * (e > 0 ? .1f : .0001f);
                const float gain = inLevel <= kNoiseGateThreshold ? (1.f / kNoiseGateThreshold) * inLevel : 1.f;
                in[i] = gain * sample;
            }
            strummer->Process(in, size_t(kBlock), &state);
            part->Process(state, patch, in, out, aux, size_t(kBlock));
        }
        // The codec clips at full scale (Clip16 in rings.cc).
        for (int i = 0; i < kBlock; ++i) { outL[size_t(i)] = std::clamp(out[i], -1.f, 1.f); outR[size_t(i)] = std::clamp(aux[i], -1.f, 1.f); }
        if (state.strum) strumLight = 1.f; else strumLight *= .97f;
        controls->meters[kHaloStrum].store(strumLight, std::memory_order_relaxed);
        controls->meters[kHaloInternalExciter].store(state.internal_exciter ? 1.f : 0.f, std::memory_order_relaxed);
    }

    Panel definition;
    Zeroed<rings::Part> part;
    Zeroed<rings::StringSynthPart> synth;
    Zeroed<rings::Strummer> strummer;
    std::vector<uint16_t> reverb;
    std::array<float, ParamCount> pot{};
    std::array<float, InputCount> cv{}, lpCv{}, lastCv{};
    std::array<bool, InputCount> wired{};
    std::array<float, kBlock> input{}, outL{}, outR{};
    std::array<int, 8> queue{};
    int head = 0, queued = 0, blocksSinceNote = kStrumSpacing, position = 0, quantised = 0, chord = 0;
    int currentPolyphony = 0, currentModel = -1;
    float noteValue = 0, fmCv = 0, inLevel = 0, strumLight = 0;
    bool singleMonoJack = false;
    bool keyboardPlayed = false;
    bool strumHigh = false, strumWasHigh = false;
};
}  // namespace

float physicalResonatorTranspose(float knob) { return 60.f * std::clamp(knob, 0.f, 1.f) - 30.f; }
float physicalResonatorAmount(float knob, bool fm) {
    const float raw = (std::clamp(knob, -1.f, 1.f) + 1.f) * .5f;
    return fm ? quartic(raw) : quadratic(raw);
}

Panel physicalResonatorPanel() {
    return {"resonator.physical", "Physical resonator", "Physical resonator: modal bodies, sympathetic and inharmonic strings, FM, from the open Rings design", "resonator", {
        {"frequency", "Frequency", "", 0, 1, .5f},
        {"structure", "Structure", "", 0, 1, .4f},
        {"brightness", "Brightness", "", 0, 1, .5f},
        {"damping", "Damping", "", 0, 1, .5f},
        {"position", "Position", "", 0, 1, .4f},
        {"fm_amt", "FM amount", "", -1, 1, 0},
        {"structure_amt", "Structure amount", "", -1, 1, 0},
        {"brightness_amt", "Brightness amount", "", -1, 1, 0},
        {"damping_amt", "Damping amount", "", -1, 1, 0},
        {"position_amt", "Position amount", "", -1, 1, 0},
        {"polyphony", "Polyphony", "", 0, 3, 0, false, 1, {"1 voice", "2 voices", "3 voices", "4 voices"}},
        {"model", "Resonator", "", 0, 5, 0, false, 1, {"Modal", "Sympathetic strings", "Inharmonic string",
                                                         "FM voice", "Quantised sympathetic strings", "String and reverb"}},
        {"string_synth", "String synth", "", 0, 1, 0, false, 1}}};
}

void physicalResonatorPorts(ModuleType& type) {
    // Socket names follow the Rings panel's short labels.
    type.inputs = {{"in", SignalType::Audio}, {"strum", SignalType::Control},
                   {"v_oct", SignalType::Control}, {"fm", SignalType::Control}, {"struc", SignalType::Control},
                   {"bright", SignalType::Control}, {"damp", SignalType::Control}, {"pos", SignalType::Control}};
    type.outputs = {{"out", SignalType::Audio, false, 2}, {"odd", SignalType::Audio}, {"even", SignalType::Audio}};
}

std::unique_ptr<AudioModule> makePhysicalResonator(const NodeSpec& node) { return std::make_unique<Halo>(node); }
}  // namespace optisynth
