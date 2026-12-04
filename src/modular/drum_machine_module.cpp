#include "drum_machine_module.h"
#include "../drum/drum_kits.h"
#include <mutex>
#include <climits>
#include <cstdlib>
#include <dirent.h>
#include <sys/stat.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace optisynth {
namespace {
std::mutex libraryMutex;
std::string folderOverride;
bool indexed = false;
std::map<std::string, std::string> fileIndex;
std::map<std::string, drum::SamplePtr> sampleCache;

// POSIX rather than std::filesystem: the app targets macOS releases without it.
bool isDirectory(const std::string& path) { struct stat s{}; return stat(path.c_str(), &s) == 0 && S_ISDIR(s.st_mode); }
std::string parentOf(const std::string& path) { const auto slash = path.find_last_of('/'); return slash == std::string::npos ? std::string() : path.substr(0, slash); }
std::string bundleFolder() {
#if defined(__APPLE__)
    char path[4096];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) == 0) {
        char resolved[PATH_MAX];
        if (realpath(path, resolved)) {
            const auto resources = parentOf(parentOf(resolved)) + "/Resources/Optidrummer"; // Contents/MacOS/app -> Contents/Resources
            if (isDirectory(resources)) return resources;
        }
    }
#endif
    return {};
}
void scanFolder(const std::string& folder, std::map<std::string, std::string>& index, int depth = 0) {
    if (depth > 8) return;
    DIR* dir = opendir(folder.c_str());
    if (!dir) return;
    while (const dirent* entry = readdir(dir)) {
        const std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        const auto path = folder + "/" + name;
        if (isDirectory(path)) scanFolder(path, index, depth + 1);
        else if (name.size() > 4 && name.compare(name.size() - 4, 4, ".wav") == 0) index[name] = path;
    }
    closedir(dir);
}
std::string currentFolder() { return folderOverride.empty() ? bundleFolder() : folderOverride; }

const char* laneFields[DrumLaneControlCount] = {"mute", "level", "tune", "decay", "tone", "snap", "blend", "drive"};

class DrumMachine final : public AudioModule {
public:
    DrumMachine(const NodeSpec& node, const SampleBank& assets) : spec_(panel(node.type)) {
        for (size_t i = 0; i < spec_.parameters.size(); ++i) controls->values[i] = spec_.parameters[i].initial;
        for (const auto& saved : node.parameters) {
            const auto p = std::find_if(spec_.parameters.begin(), spec_.parameters.end(), [&](const Parameter& x) { return x.id == saved.first; });
            if (p == spec_.parameters.end() || !std::isfinite(saved.second) || saved.second < p->minimum || saved.second > p->maximum)
                throw std::invalid_argument("Invalid Optidrummer parameter: " + saved.first);
            controls->values[size_t(p - spec_.parameters.begin())] = saved.second;
        }
        kitIndex_ = std::clamp(int(std::lround(controls->values[DrumKit].load())), 0, int(drum::factoryKitNames().size()) - 1);
        drum::Kit kit = drumKit(kitIndex_);
        std::map<SamplePtr, drum::SamplePtr> converted;
        for (size_t lane = 0; lane < kit.lanes.size(); ++lane) {
            for (int stroke = 0; stroke < 4; ++stroke) {
                drum::SampleSet set;
                for (int strength = 0; strength < 2; ++strength) {
                    auto found = assets.find(drumStrokeKey(node.id, int(lane), stroke, strength));
                    if (found == assets.end() || !found->second) continue;
                    const auto& source = found->second;
                    auto& buffer = converted[source];
                    if (!buffer) {
                        auto sample = std::make_shared<drum::SampleBuffer>();
                        sample->rate = source->rate;
                        sample->sharedLeft = {source, source->left.empty() ? &source->mono : &source->left};
                        if (!source->right.empty()) sample->sharedRight = {source, &source->right};
                        sample->onset = source->strikeStart;
                        sample->peak = source->strikePeak;
                        if (sample->stereo()) {
                            // Out-of-phase stereo hits can disappear in the mono analysis.
                            const auto& left = sample->leftChannel();
                            const auto& right = sample->rightChannel();
                            sample->peak = .001f;
                            for (size_t i=0;i<left.size();++i)
                                sample->peak=std::max({sample->peak,std::abs(left[i]),std::abs(right[i])});
                            sample->onset=0;
                            while(sample->onset+1<left.size() &&
                                  std::max(std::abs(left[sample->onset]),std::abs(right[sample->onset]))<sample->peak*.012f)
                                ++sample->onset;
                        }
                        buffer = std::move(sample);
                    }
                    set.files.push_back(buffer);
                }
                if (set.empty()) continue;
                set.velocityLayers = int(set.files.size());
                auto& voice = kit.lanes[lane].voices[size_t(stroke)];
                const auto gain = voice.level;
                voice = drum::VoiceSpec{};
                voice.level = gain;
                auto& body = voice.layers[drum::kBody];
                body.source = drum::Source::Sample;
                body.sample.set = std::move(set);
            }
        }
        lanes_ = std::min<int>(int(kit.lanes.size()), drumLanes);
        for (int l = 0; l < lanes_; ++l) { baseLevel_[size_t(l)] = kit.lanes[size_t(l)].level; baseMacros_[size_t(l)] = kit.lanes[size_t(l)].macros; }
        baseMaster_ = kit.master;
        const drum::Arrangement arrangement = node.drum ? *node.drum : drum::factoryArrangement(kit);
        controls->drum = std::make_shared<drum::Exchange>(arrangement);
        controls->drum->lanes = lanes_;
        machine_ = std::make_unique<drum::Machine>(std::move(kit));
    }
    void process(const AudioBlock& b) noexcept override {
        std::array<float, size_t(DrumGlobalCount + drumLanes * DrumLaneControlCount)> p{};
        for (size_t i = 0; i < p.size() && i < spec_.parameters.size(); ++i) {
            const auto& d = spec_.parameters[i];
            float x = b.parameters ? b.parameters[i] : controls->values[i].load(std::memory_order_relaxed);
            p[i] = std::isfinite(x) ? std::clamp(x, d.minimum, d.maximum) : d.initial;
        }
        auto& exchange = *controls->drum;
        machine_->setArrangement(&exchange.consume());
        for (int l = 0; l < lanes_; ++l) {
            drum::Macros m = baseMacros_[size_t(l)];
            m.tune += p[size_t(drumIndex(l, DrumTune))]; m.decay += p[size_t(drumIndex(l, DrumDecay))];
            m.tone += p[size_t(drumIndex(l, DrumTone))]; m.snap += p[size_t(drumIndex(l, DrumSnap))];
            m.blend += p[size_t(drumIndex(l, DrumBlend))]; m.drive += p[size_t(drumIndex(l, DrumDrive))];
            machine_->setLane(l, baseLevel_[size_t(l)] * p[size_t(drumIndex(l, DrumLaneLevel))],
                              p[size_t(drumIndex(l, DrumMute))] > .5f, m);
        }
        machine_->setMaster(baseMaster_ * p[DrumLevel]);
        machine_->fill = p[DrumFill] > .5f;
        // Keys and a patched sequencer play lanes: every octave covers the 12 lanes from C.
        if (b.incomingNotes && !b.incomingNotes->failed())
            for (const auto& e : *b.incomingNotes)
                if (e.kind == NoteEventKind::On && e.velocity > 0) {
                    const int lane = ((e.pitch - 36) % 12 + 12) % 12;
                    if (lane < lanes_) machine_->queueHit(lane, e.velocity, int(e.offset));
                }
        // Pads in the editor.
        for (size_t i = 0; i < exchange.pads.size(); ++i) {
            const uint32_t v = exchange.pads[i].load(std::memory_order_relaxed);
            if (v != 0 && v != seenPads_[i]) {
                seenPads_[i] = v;
                const int lane = int(v & 0xffu) - 1;
                if (lane >= 0 && lane < lanes_) machine_->queueHit(lane, float((v >> 8) & 0xffu) / 255.f, 0);
            }
        }
        drum::Transport t;
        if (b.clock) {
            t.playing = b.clock[0].playing && p[DrumRun] > .5f;
            t.beat = b.clock[0].beat; t.tempo = b.clock[0].tempo;
        }
        t.part = int(std::lround(p[DrumPart])) - 1;
        float* right = b.outputsRight ? b.outputsRight[0] : scratch_.data();
        machine_->render(b.outputs[0], right, std::min(b.frames, int(scratch_.size())), t);
        exchange.playing.store(t.playing, std::memory_order_relaxed);
        exchange.part.store(t.playing ? machine_->playingPart() : -1, std::memory_order_relaxed);
        for (int l = 0; l < lanes_; ++l) {
            exchange.steps[size_t(l)].store(t.playing ? machine_->laneStep(l) : -1, std::memory_order_relaxed);
            exchange.hits[size_t(l)].store(machine_->laneHits(l), std::memory_order_relaxed);
        }
        float peak = 0;
        for (int i = 0; i < b.frames; ++i) peak = std::max(peak, std::max(std::abs(b.outputs[0][i]), std::abs(right[i])));
        controls->meters[0].store(peak, std::memory_order_relaxed);
    }
private:
    const Panel& spec_;
    int kitIndex_ = 0, lanes_ = 0;
    std::array<float, drumLanes> baseLevel_{};
    std::array<drum::Macros, drumLanes> baseMacros_{};
    float baseMaster_ = 1;
    std::unique_ptr<drum::Machine> machine_;
    std::array<uint32_t, 8> seenPads_{};
    std::array<float, quantum> scratch_{};
};
} // namespace

std::string drumLaneKey(int lane, const char* field) { return "lane" + std::to_string(lane + 1) + "_" + field; }

Panel drumMachinePanel() {
    std::vector<std::string> kits = drum::factoryKitNames();
    std::vector<std::string> parts{"Song"};
    for (int i = 0; i < drum::kMaxParts; ++i) parts.push_back(std::string("Part ") + drum::partLetter(i));
    Panel p{"drum.machine", "Optidrummer", "Drum machine: 12 lanes of sampled, synthesised and modelled drums, evolving polyrhythms and returns", "engine", {
        {"kit", "Kit", "", 0, float(kits.size() - 1), 0, false, 1, kits},
        {"part", "Plays", "", 0, float(drum::kMaxParts), 0, false, 1, parts},
        {"fill", "Fill", "", 0, 1, 0, false, 1},
        {"level", "Level", "", 0, 2, 1},
        {"run", "Run with transport", "", 0, 1, 1, false, 1}}};
    for (int l = 0; l < drumLanes; ++l) {
        const auto lane = "Lane " + std::to_string(l + 1) + " ";
        p.parameters.push_back({drumLaneKey(l, "mute"), lane + "mute", "", 0, 1, 0, false, 1});
        p.parameters.push_back({drumLaneKey(l, "level"), lane + "level", "", 0, 2, 1});
        p.parameters.push_back({drumLaneKey(l, "tune"), lane + "tune", "st", -24, 24, 0});
        for (int f = DrumDecay; f <= DrumBlend; ++f)
            p.parameters.push_back({drumLaneKey(l, laneFields[f]), lane + laneFields[f], "", -1, 1, 0});
        p.parameters.push_back({drumLaneKey(l, "drive"), lane + "drive", "", 0, 1, 0});
    }
    return p;
}

std::unique_ptr<AudioModule> makeDrumMachine(const NodeSpec& n, const SampleBank& assets) { return std::make_unique<DrumMachine>(n, assets); }
std::string drumStrokeKey(const std::string& node, int lane, int stroke, int strength) {
    return node + "__drum_" + std::to_string(lane * 8 + stroke * 2 + strength);
}

void setDrumSampleFolder(const std::string& folder) {
    std::lock_guard<std::mutex> lock(libraryMutex);
    if (folder == folderOverride) return;
    folderOverride = folder; indexed = false; fileIndex.clear(); sampleCache.clear();
}
std::string drumSampleFolder() { std::lock_guard<std::mutex> lock(libraryMutex); return currentFolder(); }

namespace {
std::string indexedPath(const std::string& name) {
    if (!indexed) {
        indexed = true;
        const auto folder = currentFolder();
        if (!folder.empty()) scanFolder(folder, fileIndex);
    }
    const auto found=fileIndex.find(name);
    return found==fileIndex.end()?std::string{}:found->second;
}
} // namespace

std::string drumRecordingPath(const std::string& name) {
    std::lock_guard<std::mutex> lock(libraryMutex);
    return indexedPath(name);
}
drum::SamplePtr drumSample(const std::string& name) {
    std::lock_guard<std::mutex> lock(libraryMutex);
    if (auto c = sampleCache.find(name); c != sampleCache.end()) return c->second;
    drum::SamplePtr s;
    const auto path=indexedPath(name);
    if (!path.empty()) s = drum::loadWav(path);
    sampleCache[name] = s;
    return s;
}

drum::Kit drumKit(int index) {
    const auto names = drum::factoryKitNames();
    return drum::factoryKit(names[size_t(std::clamp(index, 0, int(names.size()) - 1))], [](const std::string& n) { return drumSample(n); });
}

std::shared_ptr<const drum::Arrangement> drumFactoryArrangement(int kit) {
    const auto names = drum::factoryKitNames();
    const auto k = drum::factoryKit(names[size_t(std::clamp(kit, 0, int(names.size()) - 1))], [](const std::string&) { return drum::SamplePtr{}; });
    return std::make_shared<const drum::Arrangement>(drum::factoryArrangement(k));
}

std::vector<std::string> drumLaneNames(int kit) {
    const auto names = drum::factoryKitNames();
    const auto k = drum::factoryKit(names[size_t(std::clamp(kit, 0, int(names.size()) - 1))], [](const std::string&) { return drum::SamplePtr{}; });
    std::vector<std::string> out;
    for (const auto& l : k.lanes) out.push_back(l.name);
    return out;
}
} // namespace optisynth
