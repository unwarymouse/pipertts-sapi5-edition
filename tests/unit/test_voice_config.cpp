#include <doctest.h>
#include <fstream>
#include "voice_config.h"

using namespace piper_sapi;

TEST_CASE("the bundled voice's config") {
    VoiceConfig c; std::string err;
    REQUIRE_MESSAGE(load_voice_config(std::filesystem::path(TEST_REPO_ROOT) / L"voices" / L"en_GB-northern_english_male-medium.onnx.json", c, err), err);
    CHECK(c.sample_rate == 22050);
    CHECK(c.num_speakers == 1);
    CHECK(c.speaker_id_map.empty());
    CHECK(c.language_code == "en_GB");
    CHECK(c.language_family == "en");
    CHECK(c.phoneme_type == "espeak");
    CHECK(c.espeak_voice == "en-gb-x-rp");
    CHECK(c.quality == "medium");
    CHECK(c.length_scale == doctest::Approx(1.0f));
    CHECK(c.noise_scale == doctest::Approx(0.667f));
    CHECK(c.noise_w == doctest::Approx(0.8f));
}

TEST_CASE("minimal and broken configs") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests";
    std::filesystem::create_directories(dir);
    { std::ofstream(dir / L"min.json") << R"({"audio":{"sample_rate":16000},"num_speakers":2,"speaker_id_map":{"a":0,"b":1}})"; }
    VoiceConfig c; std::string err;
    REQUIRE(load_voice_config(dir / L"min.json", c, err));
    CHECK(c.sample_rate == 16000); CHECK(c.num_speakers == 2); CHECK(c.speaker_id_map.at("b") == 1);
    CHECK(c.phoneme_type.empty()); CHECK(c.language_code.empty());
    { std::ofstream(dir / L"many.json") << R"({"audio":{"sample_rate":16000},"num_speakers":2000000000})"; }
    REQUIRE(load_voice_config(dir / L"many.json", c, err));
    CHECK(c.num_speakers == 1);   // a number no voice has: the default, not a list of two thousand million speakers
    { std::ofstream(dir / L"bad.json") << "{not json"; }
    CHECK_FALSE(load_voice_config(dir / L"bad.json", c, err)); CHECK_FALSE(err.empty());
    { std::ofstream(dir / L"norate.json") << R"({"num_speakers":1})"; }
    CHECK_FALSE(load_voice_config(dir / L"norate.json", c, err));
    CHECK_FALSE(load_voice_config(dir / L"missing.json", c, err));
}

TEST_CASE("phoneme types libpiper 1.8.0 can use") {
    CHECK(phoneme_type_supported("")); CHECK(phoneme_type_supported("espeak")); CHECK(phoneme_type_supported("text"));
    CHECK_FALSE(phoneme_type_supported("pinyin")); CHECK_FALSE(phoneme_type_supported("japanese"));
}
