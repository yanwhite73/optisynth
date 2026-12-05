// Weft: the Plaits DSP (Emilie Gillet, MIT), compiled unchanged from third_party/mutable/plaits,
// in a host that does the job of the firmware's main loop (plaits.cc), panel and CV handling
// (ui.cc, pot_controller.h) and default calibration (settings.cc). Each host rule cites its
// upstream source. Design and evidence: docs/research/modules/WEFT.md.
#include "macro_oscillator.h"
#include "firmware_host.h"

#include "plaits/dsp/voice.h"
#include "stmlib/dsp/hysteresis_quantizer.h"
#include "stmlib/utils/buffer_allocator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace optisynth {
namespace {
enum Param { Frequency, Harmonics, Timbre, Morph, TimbreAmt, FmAmt, MorphAmt, Model,
             LpgColour, Decay, Range, Root, Navigation, Keys, ParamCount };
// Socket order follows the panel: MODEL, TIMBRE, FM, MORPH, HARMO, then TRIG, LEVEL, V/OCT.
// The rack appends the notes input to every source-family module, so it comes last.
enum Input { ModelCv, TimbreCv, FmCv, MorphCv, HarmoCv, Trig, Level, VOct, Notes, InputCount };
constexpr int kBlock = int(plaits::kBlockSize);   // plaits.cc renders 12 samples per DAC interrupt
constexpr float kRackVolts = 5.f;                 // rack control 1.0 is 5 V
// CV scaling, per volt, after calibration has zeroed each channel at 0 V (ui.cc CalibrateC1).
// Scales are settings.cc's defaults; the volt span of each ADC channel is the published input
// range (FM, TIMBRE, MORPH +/-8 V; HARMO, MODEL +/-5 V; TRIG, LEVEL 0..8 V; V/OCT 12 st/V).
constexpr float kModelPerVolt = 1.03f / 5.f, kNotePerVolt = 12.f, kFmPerVolt = 60.f / 8.f,
                kHarmonicsPerVolt = 1.f / 5.f, kTimbrePerVolt = 1.6f / 8.f,
                kTriggerPerVolt = (.4f + .6f) / 8.f, kLevelPerVolt = (.49f + .6f) / 8.f;
// dsp.h tunes against the codec's real frame clock, 47872.34 Hz. The rack runs at exactly
// 48 kHz, which would play every model 4.6 cents sharp; the host lowers the root to compensate.
const float kTuning = -12.f * std::log2(48000.f / plaits::kCorrectedSampleRate);
// ui.cc: one-pole smoothing of each pot, applied once per block (PotController::ProcessControlRate).
constexpr float kPotLp[ParamCount] = {.005f, .005f, .01f, .01f, .005f, .005f, .005f};
// plaits.cc: char shared_buffer[16384], shared by every engine (Voice::Init frees it before each).
// On this 64-bit host the largest user, the particle engine's diffuser, takes all 16384 bytes and
// the next, the inharmonic string, 15520 (build/studies/plaits/engine_ram.txt).
constexpr size_t kSharedRam = 16384;

struct Firmware {
    plaits::Voice voice;
    alignas(16) char ram[kSharedRam];
};

class Weft final : public AudioModule {
public:
    explicit Weft(const NodeSpec& node) : definition(panel(node.type)) {
        for (size_t i = 0; i < definition.parameters.size(); ++i) controls->values[i].store(definition.parameters[i].initial);
        for (const auto& saved : node.parameters) {
            const auto it = std::find_if(definition.parameters.begin(), definition.parameters.end(),
                                         [&](const Parameter& p) { return p.id == saved.first; });
            if (it == definition.parameters.end() || !std::isfinite(saved.second) || saved.second < it->minimum || saved.second > it->maximum)
                throw std::invalid_argument("Invalid parameter: " + node.id + "." + saved.first);
            controls->values[size_t(it - definition.parameters.begin())].store(saved.second);
        }
        firmware = firmware::makeZeroed<Firmware>();
        stmlib::BufferAllocator allocator(firmware->ram, kSharedRam);
        firmware->voice.Init(&allocator);
        octaveQuantizer.Init(9, .01f, false);   // ui.cc
        // Pots start where they are saved rather than sweeping up from zero as at power-on.
        for (int i = 0; i <= MorphAmt; ++i) pot[size_t(i)] = potInput(nullptr, i);
        patch = plaits::Patch{};
        patch.engine = 8;
        modulations = plaits::Modulations{};
    }

    void patched(const std::vector<int>& sources) override {
        for (int i = 0; i < InputCount && size_t(i) < sources.size(); ++i) wired[size_t(i)] = sources[size_t(i)] != 0;
    }

    void process(const AudioBlock& b) noexcept override {
        // Notes stand in for the V/OCT and TRIG pair of a MIDI interface. Keyboard notes reach an
        // unwired Weft unless its own V/OCT or TRIG socket is patched.
        const bool notesActive = wired[Notes] || (!wired[VOct] && !wired[Trig]);
        if (notesActive && (b.note.gate || b.note.trigger)) {
            noteValue = float(b.note.midi) - 60.f + b.note.bend;
            notePlayed = true;
            if (b.note.trigger) attack = true;
        }
        for (int i = 0; i < b.frames; ++i) {
            b.outputs[0][i] = out[size_t(position)];
            b.outputs[1][i] = aux[size_t(position)];
            trigPeak = std::max(trigPeak, b.inputs[Trig][i]);
            gateSeen |= notesActive && b.note.gate;
            if (++position == kBlock) {
                for (int k = ModelCv; k <= VOct; ++k) lastCv[size_t(k)] = b.inputs[k][i];
                block(b.parameters, notesActive);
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
    // The ADC reading of a pot, 0..1; attenuverters are stored as -1..1.
    float potInput(const float* effective, int i) const {
        const float v = parameter(effective, i);
        return i >= TimbreAmt ? (v + 1.f) * .5f : v;
    }
    float volts(int input) const { return wired[size_t(input)] ? lastCv[size_t(input)] * kRackVolts : 0.f; }

    void block(const float* effective, bool notesActive) noexcept {
        // ui.cc Poll: pots, then the CV channels, then the root note.
        for (int i = 0; i <= MorphAmt; ++i) pot[size_t(i)] += kPotLp[i] * (potInput(effective, i) - pot[size_t(i)]);
        const float transposition = pot[Frequency] * 2.f - 1.f;
        patch.harmonics = pot[Harmonics];
        patch.timbre = pot[Timbre];
        patch.morph = pot[Morph];
        patch.timbre_modulation_amount = pot[TimbreAmt] * 2.f - 1.f;
        patch.frequency_modulation_amount = pot[FmAmt] * 2.f - 1.f;
        patch.morph_modulation_amount = pot[MorphAmt] * 2.f - 1.f;
        patch.engine = std::clamp(int(std::lround(parameter(effective, Model))), 0, 23);
        patch.lpg_colour = parameter(effective, LpgColour);
        patch.decay = parameter(effective, Decay);

        const int range = std::clamp(int(std::lround(parameter(effective, Range))), 0, 10);
        const float root = parameter(effective, Root);
        if (range == 0) patch.note = -48.37f + transposition * 60.f;
        else if (range == 9) patch.note = 53.f + root * 14.f + 12.f * float(octaveQuantizer.Process(.5f * transposition + .5f) - 4);
        else if (range == 10) patch.note = 60.f + transposition * 48.f;
        else patch.note = transposition * 7.f + float(range) * 12.f;
        patch.note += kTuning;

        // Note gate as the TRIG input. A new note under a held one needs one low block to
        // make the rising edge that voice.cc looks for.
        const bool strike = notesActive && parameter(effective, Keys) < .5f;
        float noteTrigger = 0.f;
        if (strike) {
            noteTrigger = gateSeen || attack ? 1.f : 0.f;
            if (attack && noteHigh) noteTrigger = 0.f;
            else attack = false;
        } else {
            attack = false;
        }
        noteHigh = noteTrigger > 0.f;
        gateSeen = false;

        modulations.engine = volts(ModelCv) * kModelPerVolt;
        const float note = volts(VOct) * kNotePerVolt + (notesActive && notePlayed ? noteValue : 0.f);
        pitchLp += .7f * (note - pitchLp);   // ui.cc: ONE_POLE(pitch_lp_, modulations_->note, 0.7f)
        modulations.note = pitchLp;
        modulations.frequency = volts(FmCv) * kFmPerVolt;
        modulations.harmonics = volts(HarmoCv) * kHarmonicsPerVolt;
        modulations.timbre = volts(TimbreCv) * kTimbrePerVolt;
        modulations.morph = volts(MorphCv) * kTimbrePerVolt;
        // The TRIG ADC is sampled once per block; the host keeps the block's peak so a short
        // rack trigger between two samples is not lost.
        const float trigSocket = wired[Trig] ? trigPeak * kRackVolts * kTriggerPerVolt : 0.f;
        trigPeak = 0.f;
        modulations.trigger = std::max(trigSocket, noteTrigger);
        modulations.level = volts(Level) * kLevelPerVolt;
        // ui.cc DetectNormalization: the five normalled sockets report whether they are patched.
        modulations.frequency_patched = wired[FmCv];
        modulations.timbre_patched = wired[TimbreCv];
        modulations.morph_patched = wired[MorphCv];
        modulations.trigger_patched = wired[Trig] || strike;
        modulations.level_patched = wired[Level];

        plaits::Voice::Frame frames[kBlock];
        firmware->voice.Render(patch, modulations, frames, size_t(kBlock));
        // voice.cc writes inverted 16-bit samples for the inverting output stage.
        for (int i = 0; i < kBlock; ++i) {
            out[size_t(i)] = -float(frames[i].out) / 32768.f;
            aux[size_t(i)] = -float(frames[i].aux) / 32768.f;
        }
        const bool high = modulations.trigger > .3f;
        triggerLight = high && !triggerWasHigh ? 1.f : triggerLight * .97f;
        triggerWasHigh = high;
        // Stored plus one, so zero means the voice has not rendered yet.
        controls->meters[kWeftActiveEngine].store(float(firmware->voice.active_engine() + 1), std::memory_order_relaxed);
        controls->meters[kWeftTriggered].store(triggerLight, std::memory_order_relaxed);
    }

    Panel definition;
    firmware::Zeroed<Firmware> firmware;
    plaits::Patch patch;
    plaits::Modulations modulations;
    stmlib::HysteresisQuantizer2 octaveQuantizer;
    std::array<float, ParamCount> pot{};
    std::array<float, InputCount> lastCv{};
    std::array<bool, InputCount> wired{};
    std::array<float, kBlock> out{}, aux{};
    int position = 0;
    float noteValue = 0, pitchLp = 0, trigPeak = 0, triggerLight = 0;
    bool notePlayed = false, attack = false, noteHigh = false, gateSeen = false, triggerWasHigh = false;
};

const char* const kModelNames[24] = {
    // Bank 0: the eight models added in firmware 1.2.
    "Classic waveforms and filter", "Phase distortion", "Six-op FM: basses and leads",
    "Six-op FM: keys and percussion", "Six-op FM: organs, pads, strings", "Wave terrain",
    "String machine", "Chiptune chords and arpeggios",
    // Bank 1: pitched models.
    "Pair of classic waveforms", "Waveshaping", "Two-operator FM", "Granular formants",
    "Harmonic oscillator", "Wavetable", "Chords", "Vowels and speech",
    // Bank 2: noise and percussion.
    "Granular cloud", "Filtered noise", "Particle noise", "Inharmonic string",
    "Modal resonator", "Analog bass drum", "Analog snare drum", "Analog hi-hat"};
}  // namespace

const char* macroOscillatorModelName(int engine) { return kModelNames[std::clamp(engine, 0, 23)]; }

float macroOscillatorNote(float frequency, int range, float root) {
    const float transposition = std::clamp(frequency, 0.f, 1.f) * 2.f - 1.f;
    if (range <= 0) return -48.37f + transposition * 60.f;
    if (range == 9) return 53.f + std::clamp(root, 0.f, 1.f) * 14.f + 12.f * std::round(4.f * transposition);
    if (range >= 10) return 60.f + transposition * 48.f;
    return transposition * 7.f + float(range) * 12.f;
}

float macroOscillatorAmount(float knob) {
    float a = std::clamp(knob, -1.f, 1.f);
    a *= std::max(std::fabs(a) - .05f, .05f);
    return a * 1.05f;
}

Panel macroOscillatorPanel() {
    std::vector<std::string> models(std::begin(kModelNames), std::end(kModelNames));
    return {"osc.macro", "Macro oscillator 2", "Macro oscillator: 24 synthesis models with an internal low-pass gate, from the open Plaits design", "source", {
        {"frequency", "Frequency", "", 0, 1, .5f},
        {"harmonics", "Harmonics", "", 0, 1, .5f},
        {"timbre", "Timbre", "", 0, 1, .5f},
        {"morph", "Morph", "", 0, 1, .5f},
        {"timbre_amt", "Timbre amount", "", -1, 1, 0},
        {"fm_amt", "FM amount", "", -1, 1, 0},
        {"morph_amt", "Morph amount", "", -1, 1, 0},
        {"model", "Model", "", 0, 23, 8, false, 1, models},
        {"lpg_colour", "LPG response", "", 0, 1, 0},
        {"decay", "LPG decay", "", 0, 1, .5f},
        {"range", "Frequency range", "", 0, 10, 10, false, 1,
         {"LFO", "C0 \xc2\xb1" "7 st", "C1 \xc2\xb1" "7 st", "C2 \xc2\xb1" "7 st", "C3 \xc2\xb1" "7 st", "C4 \xc2\xb1" "7 st",
          "C5 \xc2\xb1" "7 st", "C6 \xc2\xb1" "7 st", "C7 \xc2\xb1" "7 st", "Octaves", "C0 to C8"}},
        {"root", "Octave root", "", 0, 1, .5f},
        {"navigation", "Model buttons", "", 0, 1, 0, false, 1, {"Two banks", "Previous / next"}},
        {"keys", "Notes", "", 0, 1, 0, false, 1, {"Pitch and trigger", "Pitch only"}}}};
}

void macroOscillatorPorts(ModuleType& type) {
    type.inputs = {{"model", SignalType::Control}, {"timbre", SignalType::Control}, {"fm", SignalType::Control},
                   {"morph", SignalType::Control}, {"harmo", SignalType::Control}, {"trig", SignalType::Control},
                   {"level", SignalType::Control}, {"v_oct", SignalType::Control}};
    type.outputs = {{"out", SignalType::Audio}, {"aux", SignalType::Audio}};
}

std::unique_ptr<AudioModule> makeMacroOscillator(const NodeSpec& node) { return std::make_unique<Weft>(node); }
}  // namespace optisynth
