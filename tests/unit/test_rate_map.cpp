#include <doctest.h>
#include "rate_map.h"

using namespace piper_sapi;

TEST_CASE("rate 0 and speed 0 keep the voice's own length scale") {
    CHECK(length_scale_for(1.0f, 0, 0) == doctest::Approx(1.0f));
    CHECK(length_scale_for(1.2f, 0, 0) == doctest::Approx(1.2f));
}

TEST_CASE("SAPI rate +10 is three times faster, -10 three times slower") {
    CHECK(length_scale_for(1.0f, 0, 10) == doctest::Approx(1.0f / 3.0f));
    CHECK(length_scale_for(1.0f, 0, -10) == doctest::Approx(3.0f));
    CHECK(rate_factor(10) == doctest::Approx(3.0f));
    CHECK(rate_factor(-10) == doctest::Approx(1.0f / 3.0f));
}

TEST_CASE("Speed moves in even steps of 0.1x, +-20 is three times faster or slower") {
    CHECK(speed_factor(1) == doctest::Approx(1.1f));
    CHECK(speed_factor(2) == doctest::Approx(1.2f));
    CHECK(speed_factor(3) == doctest::Approx(1.3f));
    CHECK(speed_factor(4) == doctest::Approx(1.4f));
    CHECK(speed_factor(20) == doctest::Approx(3.0f));
    CHECK(speed_factor(-3) == doctest::Approx(1.0f / 1.3f));
    CHECK(speed_factor(-20) == doctest::Approx(1.0f / 3.0f));
    CHECK(length_scale_for(1.0f, 20, 0) == doctest::Approx(1.0f / 3.0f));
    CHECK(length_scale_for(1.0f, -5, 0) == doctest::Approx(1.5f));
}

TEST_CASE("speed setting and SAPI rate multiply") {
    CHECK(length_scale_for(1.0f, 10, 5) == doctest::Approx(1.0f / (2.0f * rate_factor(5))));
    CHECK(length_scale_for(1.0f, -20, 10) == doctest::Approx(1.0f));
}

TEST_CASE("inputs are clamped (speed +-20, rate +-10) and the result to 0.25..4") {
    CHECK(length_scale_for(1.0f, 0, 99) == doctest::Approx(length_scale_for(1.0f, 0, 10)));
    CHECK(length_scale_for(1.0f, 35, -10) == doctest::Approx(1.0f));
    CHECK(length_scale_for(1.0f, 20, 10) == doctest::Approx(0.25f));
    CHECK(length_scale_for(1.4f, -20, -10) == doctest::Approx(4.0f));
}

TEST_CASE("legacy -10..10 Speed converts to the nearest 0.1x step and back") {
    CHECK(speed_from_legacy_rate(0) == 0);
    CHECK(speed_from_legacy_rate(2) == 2);     // 1.246x -> 1.2x
    CHECK(speed_from_legacy_rate(3) == 4);     // 1.390x -> 1.4x
    CHECK(speed_from_legacy_rate(-2) == -2);
    CHECK(speed_from_legacy_rate(10) == 20);
    CHECK(speed_from_legacy_rate(-10) == -20);
    CHECK(speed_from_legacy_rate(99) == 20);
    for (int r = -10; r <= 10; ++r) CHECK(legacy_rate_from_speed(speed_from_legacy_rate(r)) == r);
    CHECK(legacy_rate_from_speed(20) == 10);
    CHECK(legacy_rate_from_speed(-20) == -10);
}
