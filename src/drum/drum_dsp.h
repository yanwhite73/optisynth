// Drum machine DSP primitives (request 229). Our own code. Everything runs at
// 48 kHz like the rest of Optisynth; nothing here allocates after construction.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace optisynth::drum {
constexpr float kRate = 48000.f;
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float midiHz(float note) { return 440.f * std::exp2((note - 69.f) / 12.f); }
inline float dbGain(float db) { return std::pow(10.f, db / 20.f); }
// Exponential smoothing coefficient for a time constant in seconds.
inline float timeCoef(float seconds) { return seconds <= 0 ? 0.f : std::exp(-1.f / (kRate * seconds)); }
// Rational tanh: accurate to about 1% below |x| = 3, exact limit 1.
inline float softClip(float x) {
    x = std::clamp(x, -3.f, 3.f);
    return x * (27.f + x * x) / (27.f + 9.f * x * x);
}

// Deterministic generator: identical seeds give identical kits and renders.
struct Rng {
    uint32_t state = 0x9e3779b9u;
    explicit Rng(uint32_t seed = 1) : state(seed * 2654435761u + 0x6d2b79f5u) {}
    uint32_t next() {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return state;
    }
    float uni() { return float(next() >> 8) * (1.f / 16777216.f); }
    float bi() { return uni() * 2.f - 1.f; }
};
// Stateless hash for per-step decisions (probability, variation) that must not
// depend on render block sizes.
inline float hashUnit(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return float(h >> 8) * (1.f / 16777216.f);
}

// Topology-preserving state variable filter (trapezoidal integration).
struct Svf {
    float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, k = 1.4f;
    void set(float hz, float q) {
        hz = std::clamp(hz, 8.f, kRate * .45f);
        const float g = std::tan(kPi * hz / kRate);
        k = 1.f / std::max(q, .05f);
        a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    struct Out { float low, band, high; };
    Out tick(float v0) {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return {v2, v1, v0 - k * v1 - v2};
    }
    void reset() { ic1 = ic2 = 0; }
};
enum class FilterMode : uint8_t { Low, Band, High };
inline float pick(const Svf::Out& o, FilterMode m) {
    return m == FilterMode::Low ? o.low : m == FilterMode::Band ? o.band : o.high;
}

struct OnePole {
    float z = 0, a = 0;
    void setHz(float hz) { a = std::exp(-kTwoPi * std::clamp(hz, 1.f, kRate * .45f) / kRate); }
    float low(float x) { z = x + a * (z - x); return z; }
    float high(float x) { return x - low(x); }
};

// Decaying sinusoid by exact rotation: amplitude is preserved when the
// frequency changes, so membranes can glide without clicks.
struct Mode {
    float x = 0, y = 0, c = 1, s = 0, drive = 0, radius = 0;
    void tune(float hz, float tau) {
        const float angle = kTwoPi * std::min(hz, 20500.f) / kRate;
        radius = std::exp(-1.f / (kRate * std::max(tau, .0015f)));
        c = radius * std::cos(angle); s = radius * std::sin(angle);
    }
    float advance(float force) {
        y += force * drive;
        const float nx = c * x + s * y;
        y = c * y - s * x; x = nx;
        return x;
    }
};

// Bessel function of the first kind (series; preparation only).
inline double besselJ(int m, double x) {
    double term = 1;
    for (int i = 1; i <= m; ++i) term *= x / (2.0 * i);
    double sum = term;
    for (int k = 1; k < 60; ++k) {
        term *= -(x * x / 4.0) / (double(k) * double(k + m));
        sum += term;
        if (std::abs(term) < 1e-12 * std::abs(sum)) break;
    }
    return sum;
}

// Fixed-capacity delay with a cubic (Hermite) fractional read.
class Delay {
public:
    void init(int capacity) { buffer_.assign(size_t(std::max(capacity, 8)), 0.f); write_ = 0; }
    void clear() { std::fill(buffer_.begin(), buffer_.end(), 0.f); }
    void push(float v) { buffer_[size_t(write_)] = v; if (++write_ == int(buffer_.size())) write_ = 0; }
    float tap(int samples) const {
        int i = write_ - 1 - std::clamp(samples, 0, int(buffer_.size()) - 1);
        if (i < 0) i += int(buffer_.size());
        return buffer_[size_t(i)];
    }
    float read(float samples) const {
        samples = std::clamp(samples, 1.f, float(buffer_.size()) - 4.f);
        const int whole = int(samples);
        const float f = samples - float(whole);
        const float xm1 = tap(whole - 1), x0 = tap(whole), x1 = tap(whole + 1), x2 = tap(whole + 2);
        const float c1 = .5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.f * x1 - .5f * x2;
        const float c3 = .5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    int capacity() const { return int(buffer_.size()); }
private:
    std::vector<float> buffer_;
    int write_ = 0;
};
} // namespace optisynth::drum
