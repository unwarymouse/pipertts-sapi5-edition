#include <doctest.h>
#include <cmath>
#include <optional>
#include <utility>
#include "theme.h"

using namespace piper_sapi::settings::theme;

TEST_CASE("dark only when Windows apps are dark, never under high contrast") {
    CHECK(should_use_dark(Mode::Auto, 0ul, false));
    CHECK_FALSE(should_use_dark(Mode::Auto, 1ul, false));
    CHECK_FALSE(should_use_dark(Mode::Auto, std::nullopt, false));   // value absent: Windows default is light
    CHECK_FALSE(should_use_dark(Mode::Auto, 0ul, true));             // high contrast wins
    CHECK(should_use_dark(Mode::Dark, 1ul, false));
    CHECK_FALSE(should_use_dark(Mode::Dark, 1ul, true));
    CHECK_FALSE(should_use_dark(Mode::Light, 0ul, false));
}

TEST_CASE("palette contrast: text on window and control backgrounds is at least 7:1") {
    auto luminance = [](COLORREF c) {
        auto lin = [](int v) { double s = v / 255.0; return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(GetRValue(c)) + 0.7152 * lin(GetGValue(c)) + 0.0722 * lin(GetBValue(c));
    };
    auto contrast = [&](COLORREF a, COLORREF b) { double la = luminance(a), lb = luminance(b); if (la < lb) std::swap(la, lb); return (la + 0.05) / (lb + 0.05); };
    const Palette& p = palette();
    CHECK(contrast(p.text, p.window) >= 7.0);
    CHECK(contrast(p.text, p.control) >= 7.0);
    CHECK(contrast(p.selection_text, p.selection) >= 4.5);
    CHECK(contrast(p.disabled_text, p.window) >= 3.0);
}

TEST_CASE("registry and high-contrast probes do not fail") {
    std::optional<unsigned long> v;
    read_apps_use_light_theme(v);     // either outcome is fine on a test machine
    (void)high_contrast_active();
}
