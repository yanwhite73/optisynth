#include "drum_fx.h"

namespace optisynth::drum {

// ----- Delay -----

void StereoDelay::prepare() {
    left_.init(int(kRate * 4.5f));
    right_.init(int(kRate * 4.5f));
}

void StereoDelay::set(const DelaySpec& s, float bpm) {
    spec_ = s;
    spec_.feedback = std::clamp(s.feedback, 0.f, .95f);
    target_ = std::clamp(s.beats * 60.f / std::max(bpm, 20.f) * kRate, 48.f, float(left_.capacity()) - 64.f);
    if (time_ <= 0 || time_ > float(left_.capacity())) time_ = target_;
    lowL_.set(s.lowpass, .6f); lowR_.set(s.lowpass, .6f);
    highL_.setHz(s.highpass); highR_.setHz(s.highpass);
}

void StereoDelay::process(const float* inL, const float* inR, float* outL, float* outR, int n) noexcept {
    const float fb = spec_.feedback;
    const float lfoStep = kTwoPi * .31f / kRate;
    const float depth = spec_.wow * 18.f;
    for (int i = 0; i < n; ++i) {
        time_ += (target_ - time_) * .0004f;
        lfo_ += lfoStep; if (lfo_ > kTwoPi) lfo_ -= kTwoPi;
        const float mod = depth * std::sin(lfo_);
        const float yl = left_.read(time_ + mod);
        const float yr = right_.read(time_ - .7f * mod);
        const float toneL = highL_.high(lowL_.tick(yl).low);
        const float toneR = highR_.high(lowR_.tick(yr).low);
        if (spec_.pingPong) {
            left_.push(.5f * (inL[i] + inR[i]) + softClip(toneR * fb));
            right_.push(softClip(toneL * fb));
        } else {
            left_.push(inL[i] + softClip(toneL * fb));
            right_.push(inR[i] + softClip(toneR * fb));
        }
        outL[i] = yl * spec_.level;
        outR[i] = yr * spec_.level;
    }
}

// ----- Reverb -----

void Reverb::prepare() {
    for (auto& l : lines_) l.init(8192);
    for (auto& d : diffusers_) d.init(1024);
    predelayL_.init(int(kRate * .25f));
    predelayR_.init(int(kRate * .25f));
}

void Reverb::set(const ReverbSpec& s) {
    static constexpr float ms[kLines] = {29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.3f, 67.1f, 73.9f};
    static constexpr float diffuseMs[4] = {4.77f, 3.59f, 12.73f, 9.30f};
    const float scale = .45f + 1.1f * std::clamp(s.size, 0.f, 1.f);
    const float t60 = std::max(s.decay, .1f);
    for (int i = 0; i < kLines; ++i) {
        length_[size_t(i)] = ms[i] * scale * kRate / 1000.f;
        gain_[size_t(i)] = std::pow(10.f, -3.f * length_[size_t(i)] / (t60 * kRate));
    }
    for (int i = 0; i < 4; ++i) diffuseLength_[size_t(i)] = int(diffuseMs[i] * kRate / 1000.f);
    const float cutoff = 16000.f * std::pow(.06f, std::clamp(s.damping, 0.f, 1.f));
    lowCoef_ = std::exp(-kTwoPi * cutoff / kRate);
    predelay_ = std::clamp(s.predelay, .001f, .2f) * kRate;
    width_ = std::clamp(s.width, 0.f, 1.f);
}

void Reverb::process(const float* inL, const float* inR, float* outL, float* outR, int n) noexcept {
    auto allpass = [](Delay& d, int length, float x, float g) {
        const float delayed = d.tap(length - 1);
        const float w = x + g * delayed;
        d.push(w);
        return delayed - g * w;
    };
    static constexpr float rates[3] = {.53f, .71f, .89f};
    for (int i = 0; i < n; ++i) {
        predelayL_.push(inL[i]); predelayR_.push(inR[i]);
        float l = predelayL_.read(predelay_), r = predelayR_.read(predelay_);
        l = allpass(diffusers_[1], diffuseLength_[1], allpass(diffusers_[0], diffuseLength_[0], l, .7f), .7f);
        r = allpass(diffusers_[3], diffuseLength_[3], allpass(diffusers_[2], diffuseLength_[2], r, .7f), .7f);
        std::array<float, kLines> out{}, damped{};
        float sum = 0;
        for (int k = 0; k < kLines; ++k) {
            float mod = 0;
            if (k == 0 || k == 3 || k == 5) {
                const int m = k == 0 ? 0 : k == 3 ? 1 : 2;
                lfo_[size_t(m)] += kTwoPi * rates[m] / kRate;
                if (lfo_[size_t(m)] > kTwoPi) lfo_[size_t(m)] -= kTwoPi;
                mod = 6.f * std::sin(lfo_[size_t(m)]);
            }
            out[size_t(k)] = lines_[size_t(k)].read(length_[size_t(k)] + mod);
            auto& z = lowState_[size_t(k)];
            z = out[size_t(k)] + lowCoef_ * (z - out[size_t(k)]);
            damped[size_t(k)] = z * gain_[size_t(k)];
            sum += damped[size_t(k)];
        }
        const float house = sum * (2.f / float(kLines));
        for (int k = 0; k < kLines; ++k)
            lines_[size_t(k)].push(damped[size_t(k)] - house + (k % 2 ? r : l) * .35f);
        const float wl = (out[0] + out[2] - out[4] - out[6]) * .35f;
        const float wr = (out[1] + out[3] - out[5] - out[7]) * .35f;
        const float mid = .5f * (wl + wr), side = .5f * (wl - wr) * width_;
        outL[i] = mid + side;
        outR[i] = mid - side;
    }
}

// ----- Rumble -----

void Rumble::prepare() { verb_.prepare(); }

void Rumble::set(const RumbleSpec& s) {
    spec_ = s;
    ReverbSpec r;
    r.size = .85f; r.decay = s.decay; r.damping = .85f; r.predelay = .004f; r.width = 0;
    verb_.set(r);
    low1_.set(s.lowpass, .54f); low2_.set(s.lowpass, 1.31f);
    high_.setHz(28);
}

void Rumble::process(const float* in, float* outL, float* outR, const float* duck, int n) noexcept {
    if (!spec_.on) return;
    float wl[64], wr[64];
    for (int start = 0; start < n; start += 64) {
        const int m = std::min(64, n - start);
        verb_.process(in + start, in + start, wl, wr, m);
        const float k = 1.f + 3.f * spec_.drive;
        for (int i = 0; i < m; ++i) {
            float x = .5f * (wl[i] + wr[i]);
            x = high_.high(low2_.tick(low1_.tick(x).low).low);
            x = softClip(x * k) / k * 1.6f;
            x *= (1.f - spec_.duck * duck[start + i]) * spec_.level;
            outL[start + i] += x; outR[start + i] += x;
        }
    }
}

// ----- Dynamics -----

void Compressor::set(const CompSpec& s) {
    spec_ = s;
    attack_ = timeCoef(std::max(s.attack, .05f) * .001f);
    release_ = timeCoef(std::max(s.release, 1.f) * .001f);
    makeup_ = dbGain(s.makeup);
}

void Compressor::process(float* l, float* r, int n) noexcept {
    const float slope = 1.f - 1.f / std::max(spec_.ratio, 1.f);
    for (int i = 0; i < n; ++i) {
        const float peak = std::max(std::abs(l[i]), std::abs(r[i]));
        const float level = 20.f * std::log10(peak + 1e-9f);
        const float over = level - spec_.threshold;
        float gr = 0;
        if (over > 3.f) gr = over * slope;
        else if (over > -3.f) gr = slope * (over + 3.f) * (over + 3.f) / 12.f;
        env_ = gr > env_ ? gr + attack_ * (env_ - gr) : gr + release_ * (env_ - gr);
        const float g = dbGain(-env_) * makeup_;
        const float mix = spec_.mix;
        l[i] = l[i] * (1.f - mix) + l[i] * g * mix;
        r[i] = r[i] * (1.f - mix) + r[i] * g * mix;
    }
    reductionDb_ = env_;
}

void Limiter::set(float ceilingDb, float releaseMs) {
    ceiling_ = dbGain(ceilingDb);
    release_ = timeCoef(releaseMs * .001f);
}

void Limiter::process(float* l, float* r, int n) noexcept {
    for (int i = 0; i < n; ++i) {
        const float peak = std::max(std::abs(l[i]), std::abs(r[i]));
        const float target = peak > ceiling_ ? ceiling_ / peak : 1.f;
        gain_ = target < gain_ ? target : 1.f - (1.f - gain_) * release_;
        l[i] = std::clamp(l[i] * gain_, -ceiling_, ceiling_);
        r[i] = std::clamp(r[i] * gain_, -ceiling_, ceiling_);
    }
}
} // namespace optisynth::drum
