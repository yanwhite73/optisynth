// Request 324: renders a rack patch, written as text, with the same note list as render_au, so a
// patch can be compared with a reference instrument and retuned without recompiling.
//
// patch_render <patch.txt> <out.wav> <seconds> <notes>
//   notes: pitch:velocity:on_s:off_s separated by commas (as render_au), e.g. 48:100:0:2.5,55:100:0:2.5
// Patch text, one item per line ('#' starts a comment):
//   node <id> <type> [param=value ...]
//   link <node>.<port> <node>.<port>
//   mod <node>.<port> <node>.<param> <amount>
//   out <node>.<port>
// Writes a 48 kHz stereo float WAV of the raw rack output (no patch gain).
#include "../../src/modular/analog.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
using namespace optisynth;

static void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r) {
    std::ofstream o(path, std::ios::binary);
    auto u16 = [&](uint16_t v) { o.put(char(v & 255)); o.put(char(v >> 8)); };
    auto u32 = [&](uint32_t v) { u16(uint16_t(v & 65535)); u16(uint16_t(v >> 16)); };
    const uint32_t bytes = uint32_t(l.size() * 8);
    o.write("RIFF", 4); u32(36 + bytes); o.write("WAVEfmt ", 8); u32(16); u16(3); u16(2); u32(48000); u32(48000 * 8); u16(8); u16(32);
    o.write("data", 4); u32(bytes);
    for (size_t i = 0; i < l.size(); ++i) { o.write(reinterpret_cast<const char*>(&l[i]), 4); o.write(reinterpret_cast<const char*>(&r[i]), 4); }
}
static Endpoint endpoint(const std::string& text) {
    const auto dot = text.find('.');
    if (dot == std::string::npos) throw std::runtime_error("expected node.port: " + text);
    return {text.substr(0, dot), text.substr(dot + 1)};
}
static GraphSpec readPatch(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot read " + path);
    GraphSpec g;
    std::string line;
    while (std::getline(in, line)) {
        if (const auto hash = line.find('#'); hash != std::string::npos) line.resize(hash);
        std::istringstream words(line);
        std::string kind;
        if (!(words >> kind)) continue;
        if (kind == "node") {
            NodeSpec n;
            words >> n.id >> n.type;
            for (std::string kv; words >> kv;) {
                const auto eq = kv.find('=');
                if (eq == std::string::npos) throw std::runtime_error("expected param=value: " + kv);
                n.parameters.push_back({kv.substr(0, eq), std::stof(kv.substr(eq + 1))});
            }
            g.nodes.push_back(n);
        } else if (kind == "link") {
            std::string a, b; words >> a >> b;
            g.connections.push_back({endpoint(a), endpoint(b)});
        } else if (kind == "mod") {
            std::string a, b; float amount = 0; words >> a >> b >> amount;
            g.modulations.push_back({endpoint(a), endpoint(b), amount});
        } else if (kind == "out") {
            std::string a; words >> a;
            g.outputs.push_back(endpoint(a));
        } else {
            throw std::runtime_error("unknown line: " + line);
        }
    }
    return g;
}
struct Key { int pitch; float velocity; double on, off; };
static std::vector<Key> readNotes(const std::string& text) {
    std::vector<Key> keys;
    std::istringstream items(text);
    for (std::string item; std::getline(items, item, ',');) {
        Key k{};
        if (std::sscanf(item.c_str(), "%d:%f:%lf:%lf", &k.pitch, &k.velocity, &k.on, &k.off) != 4) throw std::runtime_error("bad note: " + item);
        keys.push_back(k);
    }
    return keys;
}
int main(int argc, char** argv) {
    if (argc != 5) { std::fprintf(stderr, "usage: patch_render <patch.txt> <out.wav> <seconds> <notes>\n"); return 2; }
    try {
        const auto graph = readPatch(argv[1]);
        const auto keys = readNotes(argv[4]);
        const double seconds = std::stod(argv[3]);
        if (seconds <= 0 || seconds > 60) throw std::runtime_error("seconds must be in (0, 60]");
        Runtime r(graph);
        const int frames = int(seconds * 48000);
        const size_t count = static_cast<size_t>(frames);
        std::vector<float> l(count), rr(count);
        for (int i = 0; i < frames; i += quantum) {
            NoteEventBlock events; events.begin(quantum);
            const double t0 = double(i) / 48000, t1 = double(i + quantum) / 48000;
            for (const auto& k : keys) {
                if (k.on >= t0 && k.on < t1) events.push({uint32_t((k.on - t0) * 48000), 1, uint64_t(k.pitch) + 1, NoteEventKind::On, k.pitch, k.velocity / 127.f});
                if (k.off >= t0 && k.off < t1) events.push({uint32_t((k.off - t0) * 48000), 1, uint64_t(k.pitch) + 1, NoteEventKind::Off, k.pitch, 0});
            }
            r.render(l.data() + i, rr.data() + i, std::min(quantum, frames - i), Note{}, nullptr, &events);
        }
        writeWav(argv[2], l, rr);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
