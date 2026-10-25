#include <doctest.h>
#include "rate_map.h"

using namespace piper_sapi;

TEST_CASE("rate 0 and speed 0 keep the voice's own length scale") {
    CHECK(length_scale_for(1.0f, 0, 0) == doctest::Approx(1.0f));
    CHECK(length_scale_for(1.2f, 0, 0) == doctest::Approx(1.2f));
}

TEST_CASE("+10 is three times faster, -10 three times slower") {
    CHECK(length_scale_for(1.0f, 0, 10) == doctest::Approx(1.0f / 3.0f));
    CHECK(length_scale_for(1.0f, 0, -10) == doctest::Approx(3.0f));
    CHECK(length_scale_for(1.0f, 10, 0) == doctest::Approx(1.0f / 3.0f));
    CHECK(rate_factor(10) == doctest::Approx(3.0f));
    CHECK(rate_factor(-10) == doctest::Approx(1.0f / 3.0f));
}

TEST_CASE("speed setting and SAPI rate add up") {
    CHECK(length_scale_for(1.0f, 5, 5) == doctest::Approx(1.0f / 3.0f));
    CHECK(length_scale_for(1.0f, -5, 5) == doctest::Approx(1.0f));
}

TEST_CASE("inputs are clamped to +-10 each and the result to 0.25..4") {
    CHECK(length_scale_for(1.0f, 0, 99) == doctest::Approx(length_scale_for(1.0f, 0, 10)));
    CHECK(length_scale_for(1.0f, 15, -10) == doctest::Approx(1.0f));
    CHECK(length_scale_for(1.0f, 10, 10) == doctest::Approx(0.25f));
    CHECK(length_scale_for(1.4f, -10, -10) == doctest::Approx(4.0f));
}
