#include "resample.h"
#include <algorithm>
#include <cmath>

namespace piper_sapi {

namespace {
constexpr int kOutRate = 22050;

// Rounds to the nearest sample value and clips to the int16 range (so -2.0 reaches -32768); NaN is silence.
int16_t clip16(float v) {
    if (v >= 32767.0f) return 32767;
    if (v <= -32768.0f) return -32768;
    if (std::isnan(v)) return 0;
    return static_cast<int16_t>(std::lrintf(v));
}

int16_t to_pcm(float x) { return clip16(x * 32767.0f); }
} // namespace

std::vector<int16_t> to_pcm16_22050(const float* samples, size_t count, int in_rate) {
    std::vector<int16_t> out;
    if (!samples || count == 0 || in_rate <= 0) return out;
    if (in_rate == kOutRate) {
        out.resize(count);
        for (size_t i = 0; i < count; ++i) out[i] = to_pcm(samples[i]);
    } else if (in_rate == 2 * kOutRate) {
        out.resize(count / 2);
        for (size_t i = 0; i < out.size(); ++i) out[i] = to_pcm(0.5f * (samples[2 * i] + samples[2 * i + 1]));
    } else {
        const size_t n = static_cast<size_t>(std::llround(static_cast<double>(count) * kOutRate / in_rate));
        const double step = static_cast<double>(in_rate) / kOutRate;
        out.resize(n);
        for (size_t i = 0; i < n; ++i) {
            const double src = static_cast<double>(i) * step;
            const size_t i0 = std::min(static_cast<size_t>(src), count - 1);
            const size_t i1 = std::min(i0 + 1, count - 1);
            const float frac = static_cast<float>(src - static_cast<double>(i0));
            out[i] = to_pcm(samples[i0] + (samples[i1] - samples[i0]) * frac);
        }
    }
    return out;
}

void apply_gain(std::vector<int16_t>& pcm, float gain) {
    for (int16_t& s : pcm) s = clip16(static_cast<float>(s) * gain);
}

void apply_gain_limited(std::vector<int16_t>& pcm, float gain) {
    constexpr float kKnee = 0.8f, kRoom = 1.0f - kKnee;
    for (int16_t& s : pcm) {
        float y = static_cast<float>(s) / 32768.0f * gain;
        const float a = std::fabs(y);
        if (a > kKnee) y = std::copysign(kKnee + kRoom * std::tanh((a - kKnee) / kRoom), y);
        s = clip16(y * 32768.0f);   // 1.0 lands on 32767; NaN is silence
    }
}

} // namespace piper_sapi
