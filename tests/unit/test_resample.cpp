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

TEST_CASE("apply_gain_limited: transparent below the knee, loud peaks bend under full scale") {
    std::vector<int16_t> unity = {1000, -1000};
    apply_gain_limited(unity, 1.0f);
    CHECK(unity[0] == 1000); CHECK(unity[1] == -1000);
    std::vector<int16_t> mild = {16000};
    apply_gain_limited(mild, 1.25f);   // 0.61 of full scale: below the knee, plain gain
    CHECK(mild[0] == 20000);
    std::vector<int16_t> a = {20000};
    apply_gain_limited(a, 2.0f);
    CHECK(a[0] > 26214); CHECK(a[0] <= 32767);
    std::vector<int16_t> loud = {30000, -30000};
    apply_gain_limited(loud, 4.0f);
    CHECK(loud[0] > 32000); CHECK(loud[0] <= 32767); CHECK(loud[1] < -32000);
    std::vector<int16_t> b = {25000};
    apply_gain_limited(b, 2.0f);
    CHECK(a[0] < b[0]);   // monotonic
    std::vector<int16_t> zero = {12345, -32768};
    apply_gain_limited(zero, 0.0f);
    CHECK(zero[0] == 0); CHECK(zero[1] == 0);
}
