// Aether: the Elements DSP (Émilie Gillet, MIT), compiled unchanged from third_party/mutable/elements,
// in a host that does the job of the firmware's main loop (elements.cc), CV scaling (cv_scaler.cc),
// PLAY button (ui.cc) and codec. Each host rule below cites its upstream source.
#include "modal_synth.h"
#include "firmware_host.h"

#include "elements/dsp/part.h"
#include "elements/resources.h"
#include "stmlib/dsp/dsp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace optisynth {
namespace {
// Pots in cv_scaler.cc order: exciter, resonator, then the attenuverters; then the buttons' states.
enum Param { Contour, Bow, Blow, Strike, Flow, Mallet, BowTimbre, BlowTimbre, StrikeTimbre,
             Coarse, Fine, FmAmt, Geometry, Brightness, Damping, Position, Space,
             BowTimbreAmt, FlowAmt, BlowTimbreAmt, MalletAmt, StrikeTimbreAmt,
             GeometryAmt, BrightnessAmt, DampingAmt, PositionAmt, SpaceAmt,
             Play, Model, Ominous, ParamCount };
// The rack appends the notes input to every resonator-family module, so it comes last.
enum Input { VOct, Fm, Gate, Strength, BlowIn, StrikeIn,
             BowTimbreCv, FlowCv, BlowTimbreCv, MalletCv, StrikeTimbreCv,
             GeometryCv, BrightnessCv, DampingCv, PositionCv, SpaceCv, Notes, InputCount };
constexpr int kCodecBlock = int(elements::kMaxBlockSize);   // codec.h: kAudioChunkSize 16 at 32 kHz
constexpr int kHostBlock = kCodecBlock * 3 / 2;              // the same half millisecond at 48 kHz
constexpr float kGateThreshold = .25f;
// Rack control 1.0 is 5 V. The CV inputs read 0 V as 10 x 20/120 / 3.3 of the ADC range (the default
// offset in cv_scaler.cc) and 1 V as 0.1, which gives STRENGTH its documented 3 dB/V over the
// accent table's 30 dB (lookup_tables.py).
constexpr float kVolt = .1f, kRackVolts = 5.f, kZeroVolt = 10.f * 20.f / 120.f / 3.3f;
constexpr float kNoiseGateThreshold = .0001f;   // elements.cc
// Notes play at their written pitch with COARSE at 12 o'clock: 30 semitones + 19 (cv_scaler.cc).
constexpr int kNoteOffset = 49;

float quadratic(float raw) { const float v = raw - .5f, v2 = v * v * 4.f * 3.3f; return v < 0 ? -v2 : v2; }
float quartic(float raw) { const float v = raw - .5f, v2 = v * v * 4.f, v4 = v2 * v2 * 3.3f; return v < 0 ? -v4 : v4; }
bool isAmount(int i) { return i == FmAmt || (i >= BowTimbreAmt && i <= SpaceAmt); }

class Aether final : public AudioModule {
public:
    explicit Aether(const NodeSpec& node) : definition(panel(node.type)) {
        for (size_t i = 0; i < definition.parameters.size(); ++i) controls->values[i].store(definition.parameters[i].initial);
        for (const auto& saved : node.parameters) {
            const auto& id = saved.first;
            const float value = saved.second;
            const auto it = std::find_if(definition.parameters.begin(), definition.parameters.end(), [&](const Parameter& p) { return p.id == id; });
            if (it == definition.parameters.end() || !std::isfinite(value) || value < it->minimum || value > it->maximum)
                throw std::invalid_argument("Invalid parameter: " + node.id + "." + id);
            controls->values[size_t(it - definition.parameters.begin())].store(value);
        }
        controls->values[Play].store(0.f);   // PLAY is a momentary button, never recalled as held
        reverb.assign(32768, 0);   // elements.cc: uint16_t reverb_buffer[32768]
        part = firmware::makeZeroed<elements::Part>();
        part->Init(reverb.data());
        // No Part::Seed: the hardware scrambles its serial number into five voicing details. Init's
        // values lie inside every range Seed can produce, so this behaves as one particular unit.
        bridge.reset();
        // Start the smoothers at their targets, as a module that has been powered on for a while.
        for (int i = 0; i < ParamCount; ++i) potLp[size_t(i)] = law(i, controls->values[size_t(i)].load());
        coarseRaw = 60.f * controls->values[Coarse].load();
        quantised = int(coarseRaw + .5f);
        bind(nullptr, true);
        applyModes(true);
    }

    void patched(const std::vector<int>& sources) override {
        for (int i = 0; i < InputCount && size_t(i) < sources.size(); ++i) wired[size_t(i)] = sources[size_t(i)] != 0;
    }

    void process(const AudioBlock& b) noexcept override {
        // A notes cable, or the rack keyboard when neither V/OCT nor GATE is patched, plays the role of a
        // MIDI-to-CV interface on V/OCT and GATE. A new note while one is held retriggers the gate. When
        // the newest note ends and an older one is still held, the rack sends that one without a trigger:
        // the pitch returns to it legato, with no new strike (request 169).
        const bool notesDrive = wired[Notes] || (!wired[VOct] && !wired[Gate]);
        if (notesDrive) {
            if (b.note.trigger && noteGate) retrigger = true;
            if (b.note.trigger || b.note.gate) noteValue = float(b.note.midi - kNoteOffset);
            noteGate = b.note.gate;
            noteBend = b.note.bend;
        } else noteGate = false;
        for (int i = 0; i < b.frames; ++i) {
            b.outputs[0][i] = heldL[size_t(position)];
            b.outputsRight[0][i] = heldR[size_t(position)];
            b.outputs[1][i] = heldL[size_t(position)];
            b.outputs[2][i] = heldR[size_t(position)];
            blowIn[size_t(position)] = b.inputs[BlowIn][i];
            strikeIn[size_t(position)] = b.inputs[StrikeIn][i];
            gateSeen |= wired[Gate] && b.inputs[Gate][i] > kGateThreshold;
            if (++position == kHostBlock) {
                for (int k = 0; k < InputCount; ++k) if (k != BlowIn && k != StrikeIn && k != Notes) lastCv[size_t(k)] = b.inputs[k][i];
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
    // cv_scaler.cc: LAW_LINEAR pots, LAW_QUADRATIC_BIPOLAR (FINE and the attenuverters), LAW_QUARTIC_BIPOLAR (FM).
    static float law(int i, float v) {
        if (i == FmAmt) return quartic((v + 1.f) * .5f);
        if (i == Fine || isAmount(i)) return quadratic((v + 1.f) * .5f);
        return v;
    }
    // Elements CV units: offset minus reading, 0.1 per volt.
    float cv(int k) const { return wired[size_t(k)] ? lastCv[size_t(k)] * kRackVolts * kVolt : 0.f; }

    // cv_scaler.cc BIND: pot + attenuverter x CV, constrained, then an optional one-pole.
    void bind(const float* effective, bool jump) {
        (void)effective;
        struct Route { float elements::Patch::*field; int pot, amount, input; float lp, hi; };
        static constexpr Route routes[] = {
            {&elements::Patch::exciter_bow_timbre, BowTimbre, BowTimbreAmt, BowTimbreCv, 1.f, .9995f},
            {&elements::Patch::exciter_blow_meta, Flow, FlowAmt, FlowCv, .05f, .9995f},
            {&elements::Patch::exciter_blow_timbre, BlowTimbre, BlowTimbreAmt, BlowTimbreCv, 1.f, .9995f},
            {&elements::Patch::exciter_strike_meta, Mallet, MalletAmt, MalletCv, .05f, .9995f},
            {&elements::Patch::exciter_strike_timbre, StrikeTimbre, StrikeTimbreAmt, StrikeTimbreCv, 1.f, .995f},
            {&elements::Patch::resonator_geometry, Geometry, GeometryAmt, GeometryCv, .05f, .9995f},
            {&elements::Patch::resonator_brightness, Brightness, BrightnessAmt, BrightnessCv, 1.f, .9995f},
            {&elements::Patch::resonator_damping, Damping, DampingAmt, DampingCv, 1.f, .9995f},
            {&elements::Patch::resonator_position, Position, PositionAmt, PositionCv, .01f, .9995f},
            {&elements::Patch::space, Space, SpaceAmt, SpaceCv, .01f, 2.f}};
        auto* patch = part->mutable_patch();
        patch->exciter_envelope_shape = potLp[Contour];
        patch->exciter_bow_level = potLp[Bow];
        patch->exciter_blow_level = potLp[Blow];
        patch->exciter_strike_level = potLp[Strike];
        for (const auto& r : routes) {
            const float value = std::clamp(potLp[size_t(r.pot)] + potLp[size_t(r.amount)] * cv(r.input), 0.f, r.hi);
            float& destination = patch->*r.field;
            destination = jump || r.lp == 1.f ? value : destination + (value - destination) * r.lp;
        }
    }

    // ui.cc and cv_scaler.cc keep the resonator model and the easter egg across power cycles.
    void applyModes(bool force) noexcept {
        const int model = std::clamp(int(std::lround(controls->values[Model].load(std::memory_order_relaxed))), 0, 2);
        const bool ominous = controls->values[Ominous].load(std::memory_order_relaxed) >= .5f;
        if (force || model != currentModel) { part->set_resonator_model(elements::ResonatorModel(model)); currentModel = model; }
        if (force || ominous != currentOminous) { part->set_easter_egg(ominous); currentOminous = ominous; }
    }

    void block(const float* effective) noexcept {
        // ReadPanelPots: each pot through its law, then a one-pole of 0.01 per call on all of them.
        for (int i = Contour; i <= SpaceAmt; ++i) potLp[size_t(i)] += .01f * (law(i, parameter(effective, i)) - potLp[size_t(i)]);
        // LAW_QUANTIZED_NOTE: five octaves in semitones, smoothed by half, then rounded with hysteresis.
        coarseRaw += .5f * (60.f * parameter(effective, Coarse) - coarseRaw);
        const float hysteresis = coarseRaw - float(quantised) > 0 ? -.3f : .3f;
        quantised = int(coarseRaw + hysteresis + .5f);
        bind(effective, false);
        applyModes(false);

        elements::PerformanceState state;
        // V/OCT: 12 semitones per volt, slewed unless it jumps by more than a quarter tone.
        const bool notesDrive = wired[Notes] || (!wired[VOct] && !wired[Gate]);
        const float note = (notesDrive ? noteValue + noteBend : 0.f) + (wired[VOct] ? lastCv[VOct] * 60.f : 0.f);
        const float interval = note - noteSlew;
        noteSlew = interval < -.4f || interval > .4f ? note : noteSlew + .1f * interval;
        const float modulation = potLp[FmAmt] * 49.5f * cv(Fm);
        modulationSlew += .5f * (modulation - modulationSlew);
        state.modulation = std::clamp(modulationSlew, -60.f, 60.f);
        state.note = noteSlew + float(quantised) + 19.f + potLp[Fine] * (2.f / 3.3f);
        state.strength = std::clamp(1.f - (kZeroVolt - cv(Strength)), 0.f, 1.f);
        // The gate is read one block after the CVs and used one block later still ("1 ms", cv_scaler.cc).
        // A retriggered note holds the gate low for one read so the exciter sees a new edge.
        const bool gateRead = retrigger ? false : gateSeen || (notesDrive && noteGate);
        retrigger = false;
        gateSeen = false;
        state.gate = previousGate;
        previousGate = gateLatest;
        gateLatest = gateRead;
        state.gate |= parameter(effective, Play) >= .5f;   // elements.cc: s.gate |= ui.gate()

        // Codec: 48 kHz to 32 kHz; IN L is STRIKE, IN R is BLOW. Each has the firmware's noise gate.
        float codecStrike[kCodecBlock], codecBlow[kCodecBlock], main[kCodecBlock], aux[kCodecBlock];
        const float* hostIn[2] = {strikeIn.data(), blowIn.data()};
        float* codecIn[2] = {codecStrike, codecBlow};
        bridge.down(hostIn, codecIn);
        auto gate = [](float sample, float& level) {
            sample = float(stmlib::Clip16(int32_t(sample * 32768.f))) / 32768.f;
            const float error = sample * sample - level;
            level += error * (error > 0 ? .1f : .0001f);
            return (level <= kNoiseGateThreshold ? (1.f / kNoiseGateThreshold) * level : 1.f) * sample;
        };
        for (int i = 0; i < kCodecBlock; ++i) { codecStrike[i] = gate(codecStrike[i], strikeLevel); codecBlow[i] = gate(codecBlow[i], blowLevel); }
        part->Process(state, codecBlow, codecStrike, main, aux, size_t(kCodecBlock));
        // OUT R carries main and OUT L aux (elements.cc). SoftConvert halves the signal before its soft
        // clip; the output stage restores it, as Cumulus assumes for the same converter.
        for (int i = 0; i < kCodecBlock; ++i) {
            aux[i] = float(stmlib::SoftConvert(aux[i])) / 16384.f;
            main[i] = float(stmlib::SoftConvert(main[i])) / 16384.f;
        }
        const float* codecOut[2] = {aux, main};
        float* hostOut[2] = {heldL.data(), heldR.data()};
        bridge.up(codecOut, hostOut);

        // ui.cc: the PLAY light shows the gate, the two section lights the levels through lut_db_led_brightness.
        auto led = [](float level) { return float(elements::lut_db_led_brightness[std::clamp(int(level * 512.f), 0, 512)]) / 256.f; };
        controls->meters[kAetherGate].store(part->gate() ? 1.f : 0.f, std::memory_order_relaxed);
        controls->meters[kAetherExciter].store(led(part->exciter_level()), std::memory_order_relaxed);
        controls->meters[kAetherResonator].store(led(part->resonator_level()), std::memory_order_relaxed);
    }

    Panel definition;
    firmware::Zeroed<elements::Part> part;
    std::vector<uint16_t> reverb;
    firmware::Bridge32k<kHostBlock> bridge;
    std::array<float, ParamCount> potLp{};
    std::array<float, InputCount> lastCv{};
    std::array<bool, InputCount> wired{};
    std::array<float, kHostBlock> blowIn{}, strikeIn{}, heldL{}, heldR{};
    float coarseRaw = 0, noteValue = 0, noteBend = 0, noteSlew = 0, modulationSlew = 0, strikeLevel = 0, blowLevel = 0;
    int quantised = 0, position = 0, currentModel = -1;
    bool currentOminous = false, noteGate = false, retrigger = false, gateSeen = false, gateLatest = false, previousGate = false;
};
}  // namespace

int modalSynthCoarse(float knob) { return int(60.f * std::clamp(knob, 0.f, 1.f) + .5f); }
float modalSynthFine(float knob) { return quadratic((std::clamp(knob, -1.f, 1.f) + 1.f) * .5f) * (2.f / 3.3f); }
float modalSynthAmount(float knob, bool fm) {
    const float raw = (std::clamp(knob, -1.f, 1.f) + 1.f) * .5f;
    return fm ? quartic(raw) : quadratic(raw);
}
float modalSynthNote(float coarse, float fine) { return float(modalSynthCoarse(coarse)) + 19.f + modalSynthFine(fine); }

Panel modalSynthPanel() {
    // Initial values are Part::Init's patch: a struck plate with a little room.
    return {"resonator.modal_synth", "Modal synthesizer", "Modal synthesis voice: bowed, blown and struck exciters into a modal or string resonator, from the open Elements design", "resonator", {
        {"contour", "Contour", "", 0, 1, 1},
        {"bow", "Bow", "", 0, 1, 0},
        {"blow", "Blow", "", 0, 1, 0},
        {"strike", "Strike", "", 0, 1, .8f},
        {"flow", "Flow", "", 0, 1, .5f},
        {"mallet", "Mallet", "", 0, 1, .5f},
        {"bow_timbre", "Bow timbre", "", 0, 1, .5f},
        {"blow_timbre", "Blow timbre", "", 0, 1, .5f},
        {"strike_timbre", "Strike timbre", "", 0, 1, .5f},
        {"coarse", "Coarse", "", 0, 1, .5f},
        {"fine", "Fine", "", -1, 1, 0},
        {"fm_amt", "FM amount", "", -1, 1, 0},
        {"geometry", "Geometry", "", 0, 1, .2f},
        {"brightness", "Brightness", "", 0, 1, .5f},
        {"damping", "Damping", "", 0, 1, .25f},
        {"position", "Position", "", 0, 1, .3f},
        {"space", "Space", "", 0, 1, .5f},
        {"bow_timbre_amt", "Bow timbre amount", "", -1, 1, 0},
        {"flow_amt", "Flow amount", "", -1, 1, 0},
        {"blow_timbre_amt", "Blow timbre amount", "", -1, 1, 0},
        {"mallet_amt", "Mallet amount", "", -1, 1, 0},
        {"strike_timbre_amt", "Strike timbre amount", "", -1, 1, 0},
        {"geometry_amt", "Geometry amount", "", -1, 1, 0},
        {"brightness_amt", "Brightness amount", "", -1, 1, 0},
        {"damping_amt", "Damping amount", "", -1, 1, 0},
        {"position_amt", "Position amount", "", -1, 1, 0},
        {"space_amt", "Space amount", "", -1, 1, 0},
        {"play", "Play", "", 0, 1, 0, false, 1},
        {"model", "Resonator", "", 0, 2, 0, false, 1, {"Modal", "String", "Sympathetic strings"}},
        {"ominous", "FM drone voice", "", 0, 1, 0, false, 1}}};
}

void modalSynthPorts(ModuleType& type) {
    // Short socket names: the jack legend has room for about six letters.
    type.inputs = {{"v_oct", SignalType::Control}, {"fm", SignalType::Control}, {"gate", SignalType::Control},
                   {"strength", SignalType::Control}, {"blow_in", SignalType::Audio}, {"strk_in", SignalType::Audio},
                   {"bow_tim", SignalType::Control}, {"flow", SignalType::Control}, {"blow_tim", SignalType::Control},
                   {"mallet", SignalType::Control}, {"strk_tim", SignalType::Control},
                   {"geom", SignalType::Control}, {"bright", SignalType::Control}, {"damp", SignalType::Control},
                   {"pos", SignalType::Control}, {"space", SignalType::Control}};
    type.outputs = {{"out", SignalType::Audio, false, 2}, {"out_l", SignalType::Audio}, {"out_r", SignalType::Audio}};
}

std::unique_ptr<AudioModule> makeModalSynth(const NodeSpec& node) { return std::make_unique<Aether>(node); }
}  // namespace optisynth
