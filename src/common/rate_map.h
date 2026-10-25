#pragma once
#include <algorithm>
#include <cmath>

namespace piper_sapi {

// SAPI rates run -10..10; the de-facto convention (RHVoice, Outloud, NaturalVoiceSAPIAdapter) is that
// +10 speaks about three times as fast and -10 a third as fast: factor = 3^(rate/10).
inline int clamp_rate(int rate) { return std::clamp(rate, -10, 10); }
inline float rate_factor(int rate) { return std::pow(3.0f, static_cast<float>(rate) / 10.0f); }

// Piper's length_scale stretches time (2.0 = twice as slow). The user's Speed setting and the program's
// own SAPI rate add up, each clamped to +-10 first; the result stays inside what the model tolerates.
inline float length_scale_for(float voice_default_length_scale, int speed_setting, int sapi_rate) {
    const int combined = clamp_rate(speed_setting) + clamp_rate(sapi_rate);
    const float scale = voice_default_length_scale / rate_factor(combined);
    return std::clamp(scale, 0.25f, 4.0f);
}

} // namespace piper_sapi
