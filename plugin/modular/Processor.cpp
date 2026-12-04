#include <JuceHeader.h>
#include "../../src/drum/drum_kits.h"
#include "../../app/PatchIO.h"
#include "../../src/modular/player.h"

namespace {
using namespace juce;
using namespace optisynth;
constexpr int maxPatchBytes = 2 * 1024 * 1024;

class ModularInstrument final : public AudioProcessor, private Timer {
public:
    ModularInstrument() : AudioProcessor(BusesProperties().withOutput("Main", AudioChannelSet::stereo(), true)) {
        const auto resources = File::getSpecialLocation(File::currentApplicationFile).getChildFile("Contents/Resources/Optidrummer");
        setDrumSampleFolder(resources.getFullPathName().toStdString());
        install(factoryDocument(0, RackDocument{}.gain));
        startTimerHz(20);
    }

    ~ModularInstrument() override { stopTimer(); }
    const String getName() const override { return "Optisynth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }
    bool isBusesLayoutSupported(const BusesLayout& b) const override {
        return b.getMainOutputChannelSet() == AudioChannelSet::stereo() && b.getMainInputChannelSet().isDisabled();
    }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor* createEditor() override;

    void prepareToPlay(double rate, int) override {
        converter.prepare(rate);
        hostRate = rate;
        setLatencySamples(roundToInt(15 * rate / 48000.0));
        reset();
    }
    void reset() override {
        clearKeys();
        player.bend = player.wheel = 0;
        expectedBeat.reset();
        wasPlaying = false;
    }
    void releaseResources() override { reset(); }
    void processBlock(AudioBuffer<float>& audio, MidiBuffer& midi) override {
        ScopedNoDenormals quiet;
        const int frames = audio.getNumSamples();
        updateTransport(frames);
        int cursor = 0;
        auto renderTo = [&](int end) {
            if (end <= cursor) return;
            converter.render(player, audio.getWritePointer(0, cursor), audio.getWritePointer(1, cursor), end - cursor, true);
            cursor = end;
        };
        for (auto event : midi) {
            if (event.numBytes < 1 || event.numBytes > 3) continue;
            renderTo(std::clamp(event.samplePosition, 0, frames));
            handle(event.getMessage());
        }
        renderTo(frames);
        midi.clear();
    }
    void getStateInformation(MemoryBlock& out) override {
        const ScopedLock guard(stateLock);
        out.replaceAll(saved.toRawUTF8(), saved.getNumBytesAsUTF8());
    }
    void setStateInformation(const void* bytes, int size) override {
        try {
            if (bytes == nullptr || size <= 0 || size > maxPatchBytes) throw std::invalid_argument("Invalid patch state size");
            auto text = String::fromUTF8(static_cast<const char*>(bytes), size);
            auto doc = readRack(JSON::parse(text));
            try {
                install(std::move(doc));
            } catch (const std::exception& e) {
                // Preserve a valid session document even if its external WAV is offline.
                const ScopedLock guard(stateLock);
                player.clearLayer(0);
                saved = std::move(text);
                statusText = "Patch unavailable: " + String(e.what());
            }
        } catch (const std::exception& e) { showError(e.what()); }
    }
    void loadFile(const File& file) {
        try {
            if (!file.existsAsFile() || file.getSize() > maxPatchBytes) throw std::invalid_argument("Cannot read this patch file");
            auto doc = readRack(JSON::parse(file));
            if (doc.info.name.empty()) doc.info.name = file.getFileNameWithoutExtension().toStdString();
            install(std::move(doc));
            updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
        } catch (const std::exception& e) { showError(e.what()); }
    }
    String status() const {
        const ScopedLock guard(stateLock);
        return statusText;
    }
private:
    void timerCallback() override { player.collect(); }
    void install(RackDocument doc) {
        prepareSamples(doc);
        auto runtime = std::make_unique<Runtime>(doc.graph, sampleBank(doc), doc.spectral);
        auto text = JSON::toString(rackJSON(doc), true);
        if (text.getNumBytesAsUTF8() > maxPatchBytes) throw std::invalid_argument("Patch exceeds host state limit");
        const ScopedLock guard(stateLock);
        player.publish(std::move(runtime));
        player.gain = doc.gain;
        patchTempo = doc.tempo;
        saved = std::move(text);
        statusText = String(doc.info.name.empty() ? "Untitled patch" : doc.info.name);
    }
    void showError(const String& message) {
        const ScopedLock guard(stateLock);
        statusText = "Patch load failed: " + message;
    }
    void updateTransport(int frames) {
        auto* head = getPlayHead();
        const auto position = head != nullptr ? head->getPosition() : Optional<AudioPlayHead::PositionInfo>{};
        bool running = position && position->getIsPlaying();
        double bpm = patchTempo.load();
        int beats = 4, unit = 4;
        std::optional<double> seek;
        if (position) {
            if (auto t = position->getBpm(); t && std::isfinite(*t) && *t >= 1 && *t <= 1000) bpm = *t;
            if (auto sig = position->getTimeSignature()) { beats = sig->numerator; unit = sig->denominator; }
            if (auto beat = position->getPpqPosition(); beat && std::isfinite(*beat)) {
                const double beatPerSample = bpm / (60 * hostRate);
                if (!expectedBeat || running != wasPlaying || std::abs(*beat - *expectedBeat) > 2 * beatPerSample)
                    seek = *beat;
                expectedBeat = *beat + (running ? frames * beatPerSample : 0);
            } else expectedBeat.reset();
        } else expectedBeat.reset();
        player.hostTransport(running, bpm, beats, unit, seek);
        wasPlaying = running;
    }
    void clearKeys() {
        order.fill(0);
        deferred.fill(false);
        sustain = false;
        player.releaseAll();
        player.note(0, false);
    }
    void releaseKey(int note) {
        if (!order[note]) return;
        order[note] = 0;
        player.noteEvent(note, 0, false);
        if (note == lastNote) {
            lastNote = int(std::max_element(order.begin(), order.end()) - order.begin());
            player.note(lastNote, order[lastNote] != 0);
        }
    }
    void handle(const MidiMessage& m) {
        if (m.isNoteOn()) {
            lastNote = m.getNoteNumber();
            deferred[lastNote] = false;
            order[lastNote] = ++serial;
            player.note(lastNote, true);
            player.noteEvent(lastNote, m.getFloatVelocity(), true);
        } else if (m.isNoteOff()) {
            if (sustain) deferred[m.getNoteNumber()] = true;
            else releaseKey(m.getNoteNumber());
        } else if (m.isSustainPedalOn()) sustain = true;
        else if (m.isSustainPedalOff()) {
            sustain = false;
            for (int i=0; i<128; ++i) if (deferred[i]) { releaseKey(i); deferred[i]=false; }
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) clearKeys();
        else if (m.isPitchWheel()) player.bend = (m.getPitchWheelValue()-8192) / 4096.f;
        else if (m.isController() && m.getControllerNumber()==1) player.wheel = m.getControllerValue()/127.f;
    }
    Player player;
    OutputConverter converter;
    CriticalSection stateLock;
    String saved, statusText;
    std::atomic<float> patchTempo{120};
    double hostRate = 48000;
    std::optional<double> expectedBeat;
    std::array<uint64_t,128> order{};
    std::array<bool,128> deferred{};
    uint64_t serial = 0;
    int lastNote = 0;
    bool wasPlaying = false, sustain = false;
};

class RackLoader final : public AudioProcessorEditor, private Timer {
public:
    explicit RackLoader(ModularInstrument& p) : AudioProcessorEditor(p), instrument(p) {
        addAndMakeVisible(label);
        addAndMakeVisible(open);
        open.onClick = [this] {
            chooser = std::make_unique<FileChooser>("Open an Optisynth rack", File::getSpecialLocation(File::userMusicDirectory).getChildFile("Optisynth/Presets"), "*.optisynth");
            chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                [safe=Component::SafePointer<RackLoader>(this)](const FileChooser& picker) {
                    if (safe && picker.getResult() != File{}) safe->instrument.loadFile(picker.getResult());
                });
        };
        setSize(450, 90);
        timerCallback();
        startTimerHz(4);
    }
    void resized() override {
        auto area=getLocalBounds().reduced(12);
        open.setBounds(area.removeFromRight(110).withSizeKeepingCentre(110,32));
        label.setBounds(area);
    }
private:
    void timerCallback() override { label.setText(instrument.status(), dontSendNotification); }
    ModularInstrument& instrument;
    Label label;
    TextButton open{"Open patch…"};
    std::unique_ptr<FileChooser> chooser;
};
AudioProcessorEditor* ModularInstrument::createEditor() { return new RackLoader(*this); }
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ModularInstrument(); }
