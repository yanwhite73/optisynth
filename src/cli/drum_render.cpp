// Offline renderer for the drum machine listening sketch (request 229).
//   drum-render --samples DIR --out DIR [--kit NAME] [--tour] [--stems] [--audit CSV]
// Samples are found by file name anywhere under DIR. Output: 24-bit 48 kHz WAV.
#include "../drum/drum_kits.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>

using namespace optisynth::drum;
namespace fs = std::filesystem;

namespace {
struct Stats { float peak = 0, rms = 0; double seconds = 0, renderSeconds = 0; bool finite = true; float firstSoundMs = -1; };

Stats render(Machine& m, double seconds, std::vector<float>* outL, std::vector<float>* outR) {
    const size_t frames = size_t(seconds * double(kRate));
    std::vector<float> l(frames), r(frames);
    const auto start = std::chrono::steady_clock::now();
    for (size_t pos = 0; pos < frames; pos += 512) {
        const int n = int(std::min<size_t>(512, frames - pos));
        m.render(l.data() + pos, r.data() + pos, n);
    }
    Stats s;
    s.renderSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    s.seconds = seconds;
    double sum = 0;
    for (size_t i = 0; i < frames; ++i) {
        if (!std::isfinite(l[i]) || !std::isfinite(r[i])) { s.finite = false; continue; }
        const float p = std::max(std::abs(l[i]), std::abs(r[i]));
        if (p > 1e-3f && s.firstSoundMs < 0) s.firstSoundMs = float(i) / kRate * 1000.f;
        s.peak = std::max(s.peak, p);
        sum += double(l[i]) * l[i] + double(r[i]) * r[i];
    }
    s.rms = float(std::sqrt(sum / std::max<double>(1, 2.0 * double(frames))));
    if (outL) *outL = std::move(l);
    if (outR) *outR = std::move(r);
    return s;
}
float db(float x) { return 20.f * std::log10(std::max(x, 1e-9f)); }
std::string safe(std::string s) { for (auto& c : s) if (c == '/' || c == ':') c = '-'; return s; }
} // namespace

int main(int argc, char** argv) {
    std::string samples, out = "build/auditions/drum-machine-p0", only, audit;
    bool tour = false, stems = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&]() { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--samples") samples = next();
        else if (a == "--out") out = next();
        else if (a == "--kit") only = next();
        else if (a == "--tour") tour = true;
        else if (a == "--stems") stems = true;
        else if (a == "--audit") audit = next();
        else { std::fprintf(stderr, "unknown argument %s\n", a.c_str()); return 2; }
    }
    std::map<std::string, std::string> index;
    if (!samples.empty() && fs::is_directory(samples))
        for (const auto& e : fs::recursive_directory_iterator(samples))
            if (e.is_regular_file() && e.path().extension() == ".wav") index[e.path().filename().string()] = e.path().string();
    std::map<std::string, SamplePtr> cache;
    std::vector<std::string> missing;
    SampleLoader load = [&](const std::string& name) -> SamplePtr {
        auto c = cache.find(name);
        if (c != cache.end()) return c->second;
        auto f = index.find(name);
        SamplePtr s;
        if (f != index.end()) {
            std::string error;
            s = loadWav(f->second, &error);
            if (!s) std::fprintf(stderr, "sample: %s\n", error.c_str());
        }
        if (!s) missing.push_back(name);
        cache[name] = s;
        return s;
    };
    fs::create_directories(out);
    std::ofstream report(out + "/renders.txt");
    auto line = [&](const std::string& text) { std::printf("%s\n", text.c_str()); report << text << "\n"; };
    line("Drum machine P0 renders (request 229). 48 kHz, 24-bit. Samples: " + std::to_string(index.size()) + " files indexed.");

    for (const auto& name : factoryKitNames()) {
        if (!only.empty() && name != only) continue;
        Kit kit = factoryKit(name, load);
        char text[512];
        {
            Machine m(kit);
            std::vector<float> l, r;
            const double seconds = kit.songBeats() * 60.0 / double(kit.bpm) + 3.5;
            const Stats s = render(m, seconds, &l, &r);
            writeWav(out + "/" + safe(name) + ".wav", l, r);
            std::snprintf(text, sizeof text, "%-16s %5.1f s  peak %6.1f dBFS (%+5.1f dB before the limiter)  rms %6.1f dBFS  %4.0fx real time  %s",
                          name.c_str(), s.seconds, double(db(s.peak)), double(db(m.masterPeak())), double(db(s.rms)),
                          s.seconds / std::max(s.renderSeconds, 1e-6), s.finite ? "finite" : "NON-FINITE");
            line(text);
        }
        if (tour) {
            Kit t = voiceTour(kit);
            Machine m(t);
            std::vector<float> l, r;
            const Stats s = render(m, t.songBeats() * 60.0 / double(t.bpm) + 2.0, &l, &r);
            writeWav(out + "/" + safe(name) + " voices.wav", l, r);
            std::string order;
            for (const auto& p : t.parts) order += (order.empty() ? "" : ", ") + p.name;
            std::snprintf(text, sizeof text, "  voices: %5.1f s, peak %6.1f dBFS; order: ", s.seconds, double(db(s.peak)));
            line(std::string(text) + order);
        }
        if (stems) {
            fs::create_directories(out + "/stems/" + safe(name));
            for (size_t l = 0; l < kit.lanes.size(); ++l) {
                Machine m(kit);
                m.setSolo(1u << l);
                std::vector<float> L, R;
                render(m, kit.songBeats() * 60.0 / double(kit.bpm) + 3.0, &L, &R);
                writeWav(out + "/stems/" + safe(name) + "/" + std::to_string(l + 1) + " " + safe(kit.lanes[l].name) + ".wav", L, R);
            }
        }
    }
    if (!audit.empty()) {
        // Lesson 187: anything that makes sound is audited at default and extreme settings.
        std::ofstream csv(audit);
        csv << "kit,setting,peak_dbfs,rms_dbfs,finite,first_sound_ms,realtime_factor\n";
        struct Setting { std::string name; Macros m; };
        std::vector<Setting> settings = {{"default", {}}};
        const char* names[6] = {"tune", "decay", "tone", "snap", "blend", "drive"};
        for (int k = 0; k < 6; ++k)
            for (float v : {-1.f, 1.f}) {
                Macros m;
                float* field[6] = {&m.tune, &m.decay, &m.tone, &m.snap, &m.blend, &m.drive};
                if (k == 5 && v < 0) continue;
                *field[k] = k == 0 ? 24.f * v : v;
                settings.push_back({std::string(names[k]) + (v < 0 ? " -" : " +"), m});
            }
        settings.push_back({"all +", {24, 1, 1, 1, 1, 1}});
        settings.push_back({"all -", {-24, -1, -1, -1, -1, 0}});
        int failures = 0;
        for (const auto& name : factoryKitNames()) {
            Kit base = factoryKit(name, load);
            for (const auto& setting : settings) {
                Kit k = base;
                for (auto& l : k.lanes) l.macros = setting.m;
                Machine m(k);
                const Stats s = render(m, std::min(20.0, k.songBeats() * 60.0 / double(k.bpm)), nullptr, nullptr);
                const bool ok = s.finite && s.peak > 1e-3f && s.peak <= 1.0f;
                failures += !ok;
                csv << name << "," << setting.name << "," << db(s.peak) << "," << db(s.rms) << ","
                    << (s.finite ? "yes" : "NO") << "," << s.firstSoundMs << "," << s.seconds / std::max(s.renderSeconds, 1e-6) << "\n";
            }
        }
        line("Macro audit: " + std::to_string(settings.size() * factoryKitNames().size()) + " renders, "
             + std::to_string(failures) + " failures -> " + audit);
    }
    if (!missing.empty()) {
        std::string list;
        for (const auto& n : missing) list += " " + n;
        line("Missing samples (their layers were silent):" + list);
    }
    return 0;
}
