#include <doctest.h>
#include <cmath>
#include <numbers>
#include "resample.h"

using namespace piper_sapi;

static std::vector<float> sine(int rate, float hz, float seconds) {
    std::vector<float> v(static_cast<size_t>(rate * seconds));
    for (size_t i = 0; i < v.size(); ++i) v[i] = 0.5f * std::sin(2.0f * std::numbers::pi_v<float> * hz * static_cast<float>(i) / static_cast<float>(rate));
    return v;
}
static int zero_crossings(const std::vector<int16_t>& p) {
    int n = 0;
    for (size_t i = 1; i < p.size(); ++i) if ((p[i - 1] < 0) != (p[i] < 0)) ++n;
    return n;
}

TEST_CASE("22050 passes through, 16000 and 44100 land at 22050 and keep the pitch") {
    const auto s22 = sine(22050, 440.0f, 1.0f);
    const auto p22 = to_pcm16_22050(s22.data(), s22.size(), 22050);
    CHECK(p22.size() == 22050);
    CHECK(p22[0] == 0);
    const auto s16 = sine(16000, 440.0f, 1.0f);
    const auto p16 = to_pcm16_22050(s16.data(), s16.size(), 16000);
    CHECK(std::abs(static_cast<int>(p16.size()) - 22050) <= 2);
    CHECK(std::abs(zero_crossings(p16) - zero_crossings(p22)) <= 4);   // 880 crossings per second either way
    const auto s44 = sine(44100, 440.0f, 1.0f);
    const auto p44 = to_pcm16_22050(s44.data(), s44.size(), 44100);
    CHECK(p44.size() == 22050);
    CHECK(std::abs(zero_crossings(p44) - zero_crossings(p22)) <= 4);
}

TEST_CASE("conversion clips and gain scales") {
    const float loud[] = {2.0f, -2.0f, 0.5f};
    auto p = to_pcm16_22050(loud, 3, 22050);
    CHECK(p[0] == 32767); CHECK(p[1] == -32768); CHECK(p[2] == doctest::Approx(16383).epsilon(0.01));
    apply_gain(p, 0.5f);
    CHECK(p[0] == doctest::Approx(16383).epsilon(0.01));
    apply_gain(p, 4.0f);
    CHECK(p[0] == 32767);
}
