#include <doctest.h>
#include "settings.h"

using namespace piper_sapi;
static const wchar_t* kTestKey = L"Software\\Piper TTS Test\\SAPI";

TEST_CASE("defaults when nothing is stored") {
    delete_user_settings(kTestKey);
    const UserSettings s = load_user_settings(kTestKey);
    CHECK(s.active_voice.empty()); CHECK(s.speaker_id == 0); CHECK(s.speed == 0);
    CHECK_FALSE(s.noise_scale.has_value()); CHECK_FALSE(s.noise_w.has_value());
    CHECK(s.sentence_pause_ms == 200); CHECK_FALSE(s.debug); CHECK(s.volume_boost == 100);
    CHECK(s.threads == 0);
    CHECK(s.quick_start);
}

TEST_CASE("QuickStart: 0 turns the early cut off, never written by save") {
    delete_user_settings(kTestKey);
    const auto store = [](DWORD v) {
        return RegSetKeyValueW(HKEY_CURRENT_USER, kTestKey, L"QuickStart", REG_DWORD, &v, sizeof v) == ERROR_SUCCESS;
    };
    REQUIRE(store(0));
    CHECK(load_user_settings(kTestKey).quick_start == false);
    REQUIRE(store(1));
    CHECK(load_user_settings(kTestKey).quick_start);
    REQUIRE(store(0));
    UserSettings s = load_user_settings(kTestKey);
    s.quick_start = true;   // whatever the struct holds, save leaves the stored value alone
    REQUIRE(save_user_settings(s, kTestKey));
    CHECK(load_user_settings(kTestKey).quick_start == false);
    delete_user_settings(kTestKey);
}

TEST_CASE("Threads: read when stored, 0 when over 64, never written by save") {
    delete_user_settings(kTestKey);
    const auto store = [](DWORD v) {
        return RegSetKeyValueW(HKEY_CURRENT_USER, kTestKey, L"Threads", REG_DWORD, &v, sizeof v) == ERROR_SUCCESS;
    };
    REQUIRE(store(8));
    CHECK(load_user_settings(kTestKey).threads == 8);
    REQUIRE(store(64));
    CHECK(load_user_settings(kTestKey).threads == 64);
    REQUIRE(store(65));
    CHECK(load_user_settings(kTestKey).threads == 0);
    REQUIRE(store(8));
    UserSettings s = load_user_settings(kTestKey);
    s.threads = 3;   // whatever the struct holds, save leaves the stored value alone
    REQUIRE(save_user_settings(s, kTestKey));
    CHECK(load_user_settings(kTestKey).threads == 8);
    delete_user_settings(kTestKey);
}

TEST_CASE("save and load round trip, including negative speed and optional floats") {
    UserSettings s; s.active_voice = L"en_US-amy-medium"; s.speaker_id = 4; s.speed = -7;
    s.noise_scale = 0.5f; s.sentence_pause_ms = 350; s.debug = true; s.volume_boost = 150;
    REQUIRE(save_user_settings(s, kTestKey));
    const UserSettings back = load_user_settings(kTestKey);
    CHECK(back == s);
    s.noise_scale.reset(); s.noise_w = 0.333f;
    REQUIRE(save_user_settings(s, kTestKey));
    CHECK(load_user_settings(kTestKey) == s);
    delete_user_settings(kTestKey);
}

TEST_CASE("out-of-range values are clamped on load") {
    UserSettings s; s.speed = 50; s.sentence_pause_ms = 99999; s.speaker_id = -3; s.volume_boost = 999;
    REQUIRE(save_user_settings(s, kTestKey));
    const UserSettings back = load_user_settings(kTestKey);
    CHECK(back.speed == 20); CHECK(back.sentence_pause_ms == 5000); CHECK(back.speaker_id == 0); CHECK(back.volume_boost == 200);
    delete_user_settings(kTestKey);
}

TEST_CASE("Speed: a 1.7.1 -10..10 value is converted when no SpeedStep is stored; save writes both") {
    delete_user_settings(kTestKey);
    const auto store = [](const wchar_t* name, int v) {
        const DWORD d = static_cast<DWORD>(v);
        return RegSetKeyValueW(HKEY_CURRENT_USER, kTestKey, name, REG_DWORD, &d, sizeof d) == ERROR_SUCCESS;
    };
    const auto read = [](const wchar_t* name) {
        DWORD d = 0, size = sizeof d;
        RegGetValueW(HKEY_CURRENT_USER, kTestKey, name, RRF_RT_REG_DWORD, nullptr, &d, &size);
        return static_cast<int>(d);
    };
    REQUIRE(store(L"Speed", -3));
    CHECK(load_user_settings(kTestKey).speed == -4);   // 1.39x slower -> 1.4x slower
    UserSettings s; s.speed = 7;
    REQUIRE(save_user_settings(s, kTestKey));
    CHECK(read(L"SpeedStep") == 7);
    CHECK(read(L"Speed") == 5);
    CHECK(load_user_settings(kTestKey).speed == 7);    // the pair save wrote: SpeedStep is the finer value
    REQUIRE(store(L"Speed", 2));                       // 1.7.1 changed the speed after a rollback
    CHECK(load_user_settings(kTestKey).speed == 2);    // the older version's value is the newer one
    s.speed = 20;
    REQUIRE(save_user_settings(s, kTestKey));
    CHECK(read(L"SpeedStep") == 20);
    CHECK(read(L"Speed") == 10);
    CHECK(load_user_settings(kTestKey).speed == 20);
    REQUIRE(RegDeleteKeyValueW(HKEY_CURRENT_USER, kTestKey, L"Speed") == ERROR_SUCCESS);
    CHECK(load_user_settings(kTestKey).speed == 20);   // SpeedStep alone
    delete_user_settings(kTestKey);
}
