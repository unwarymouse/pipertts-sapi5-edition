#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace piper_sapi {

// SAPI rates run -10..10; the de-facto convention (RHVoice, Outloud, NaturalVoiceSAPIAdapter) is that
// +10 speaks about three times as fast and -10 a third as fast: factor = 3^(rate/10).
inline int clamp_rate(int rate) { return std::clamp(rate, -10, 10); }
inline float rate_factor(int rate) { return std::pow(3.0f, static_cast<float>(rate) / 10.0f); }

// The user's Speed setting runs -20..20 in even steps of 0.1x: +n speaks (1 + n/10) times as fast and -n
// (1 + n/10) times as slow, so +-20 is three times faster or slower, the same ends as SAPI's +-10.
constexpr int kSpeedMax = 20;
inline int clamp_speed(int speed) { return std::clamp(speed, -kSpeedMax, kSpeedMax); }
inline float speed_factor(int speed) {
    const int s = clamp_speed(speed);
    const float f = 1.0f + static_cast<float>(std::abs(s)) / 10.0f;
    return s >= 0 ? f : 1.0f / f;
}

// Up to 1.7.1 the Speed setting was a SAPI-style rate (-10..10, 3^(n/10)). These convert between the two,
// to the nearest step: the old value is read when no new one is stored, and is still written for a rollback.
inline int speed_from_legacy_rate(int rate) {
    const int r = clamp_rate(rate);
    const int steps = static_cast<int>(std::lround((rate_factor(std::abs(r)) - 1.0f) * 10.0f));
    return r >= 0 ? steps : -steps;
}
inline int legacy_rate_from_speed(int speed) {
    const int s = clamp_speed(speed);
    const float f = 1.0f + static_cast<float>(std::abs(s)) / 10.0f;
    const int rate = static_cast<int>(std::lround(10.0f * std::log(f) / std::log(3.0f)));
    return s >= 0 ? rate : -rate;
}

// Piper's length_scale stretches time (2.0 = twice as slow). The user's Speed setting and the program's
// own SAPI rate multiply, each clamped first; the result stays inside what the model tolerates.
inline float length_scale_for(float voice_default_length_scale, int speed_setting, int sapi_rate) {
    const float factor = speed_factor(speed_setting) * rate_factor(clamp_rate(sapi_rate));
    const float scale = voice_default_length_scale / factor;
    return std::clamp(scale, 0.25f, 4.0f);
}

} // namespace piper_sapi
