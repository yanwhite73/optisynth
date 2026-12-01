#include "drum_files.h"
#include <cstring>
#include <fstream>

namespace optisynth::drum {
namespace {
uint32_t u32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint16_t u16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
bool fail(std::string* error, const std::string& text) { if (error) *error = text; return false; }
} // namespace

SamplePtr loadWav(const std::string& path, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) { fail(error, "cannot open " + path); return nullptr; }
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 44 || std::memcmp(bytes.data(), "RIFF", 4) || std::memcmp(bytes.data() + 8, "WAVE", 4)) {
        fail(error, "not a RIFF WAVE file: " + path); return nullptr;
    }
    int format = 0, channels = 0, bits = 0; uint32_t rate = 0;
    const uint8_t* data = nullptr; size_t dataSize = 0;
    size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const uint32_t size = u32(&bytes[pos + 4]);
        const uint8_t* body = &bytes[pos + 8];
        const size_t available = std::min<size_t>(size, bytes.size() - pos - 8);
        if (!std::memcmp(&bytes[pos], "fmt ", 4) && available >= 16) {
            format = u16(body); channels = u16(body + 2); rate = u32(body + 4); bits = u16(body + 14);
            if (format == 0xFFFE && available >= 26) format = u16(body + 24); // WAVE_FORMAT_EXTENSIBLE
        } else if (!std::memcmp(&bytes[pos], "data", 4)) {
            data = body; dataSize = available;
        }
        pos += 8 + size + (size & 1);
    }
    if (!data || channels < 1 || rate < 8000 || !(format == 1 || format == 3)) {
        fail(error, "unsupported WAV layout: " + path); return nullptr;
    }
    const int width = bits / 8;
    if (!(format == 1 && (bits == 16 || bits == 24 || bits == 32)) && !(format == 3 && bits == 32)) {
        fail(error, "unsupported sample format: " + path); return nullptr;
    }
    const size_t frames = dataSize / size_t(width * channels);
    if (frames < 8 || frames > size_t(48000) * 120) { fail(error, "length out of range: " + path); return nullptr; }
    auto b = std::make_shared<SampleBuffer>();
    b->rate = rate;
    const size_t slash = path.find_last_of('/');
    b->name = slash == std::string::npos ? path : path.substr(slash + 1);
    const int kept = std::min(channels, 2);
    b->left.resize(frames);
    if (kept == 2) b->right.resize(frames);
    for (size_t f = 0; f < frames; ++f)
        for (int c = 0; c < kept; ++c) {
            const uint8_t* p = data + (f * size_t(channels) + size_t(c)) * size_t(width);
            float v = 0;
            if (format == 3) { std::memcpy(&v, p, 4); }
            else if (bits == 16) v = float(int16_t(u16(p))) / 32768.f;
            else if (bits == 24) v = float(int32_t(uint32_t(p[0]) << 8 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 24) >> 8) / 8388608.f;
            else v = float(int32_t(u32(p))) / 2147483648.f;
            (c == 0 ? b->left : b->right)[f] = std::isfinite(v) ? v : 0.f;
        }
    float peak = 0;
    for (size_t f = 0; f < frames; ++f)
        peak = std::max(peak, std::max(std::abs(b->left[f]), kept == 2 ? std::abs(b->right[f]) : 0.f));
    size_t onset = 0;
    const float threshold = peak * .03f;
    while (onset < frames && std::max(std::abs(b->left[onset]), kept == 2 ? std::abs(b->right[onset]) : 0.f) < threshold) ++onset;
    // Keep half a millisecond before the strike so its leading edge survives.
    const size_t lead = size_t(double(rate) * .0005);
    b->onset = onset > lead + 1 ? onset - lead : 1;
    b->peak = std::max(peak, 1e-6f);
    return b;
}

bool writeWav(const std::string& path, const std::vector<float>& left, const std::vector<float>& right) {
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    const uint32_t frames = uint32_t(std::min(left.size(), right.size()));
    const uint32_t dataSize = frames * 6;
    auto put32 = [&](uint32_t v) { const char b[4] = {char(v), char(v >> 8), char(v >> 16), char(v >> 24)}; out.write(b, 4); };
    auto put16 = [&](uint16_t v) { const char b[2] = {char(v), char(v >> 8)}; out.write(b, 2); };
    out.write("RIFF", 4); put32(36 + dataSize); out.write("WAVEfmt ", 8);
    put32(16); put16(1); put16(2); put32(48000); put32(48000 * 6); put16(6); put16(24);
    out.write("data", 4); put32(dataSize);
    std::vector<char> buffer(static_cast<size_t>(dataSize));
    for (uint32_t f = 0; f < frames; ++f)
        for (int c = 0; c < 2; ++c) {
            const float v = std::clamp(c ? right[f] : left[f], -1.f, 1.f);
            const int32_t s = int32_t(std::lround(double(v) * 8388607.0));
            char* p = &buffer[size_t(f) * 6 + size_t(c) * 3];
            p[0] = char(s); p[1] = char(s >> 8); p[2] = char(s >> 16);
        }
    out.write(buffer.data(), std::streamsize(buffer.size()));
    return bool(out);
}

SampleSet sampleSet(const SampleLoader& load, const std::vector<std::string>& names, int velocityLayers) {
    SampleSet set;
    for (const auto& n : names) if (auto s = load(n)) set.files.push_back(std::move(s));
    set.velocityLayers = std::max(1, velocityLayers);
    if (set.files.size() % size_t(set.velocityLayers)) set.velocityLayers = 1;
    return set;
}
} // namespace optisynth::drum
