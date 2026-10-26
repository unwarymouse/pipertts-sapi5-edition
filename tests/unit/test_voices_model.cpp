#include <doctest.h>
#include <filesystem>
#include <fstream>
#include "voices_model.h"

using namespace piper_sapi::settings;

TEST_CASE("the repo's voices folder lists the bundled voice") {
    const auto voices = scan_voices((std::filesystem::path(TEST_REPO_ROOT) / L"voices").wstring());
    REQUIRE(voices.size() >= 1);
    const auto it = std::find_if(voices.begin(), voices.end(), [](const InstalledVoice& v) { return v.id == L"en_GB-northern_english_male-medium"; });
    REQUIRE(it != voices.end());
    CHECK(it->display_name == L"Northern English Male");
    CHECK(it->language_label.find(L"English") != std::wstring::npos);
    CHECK(it->quality_label == L"Medium");
    CHECK(it->config.sample_rate == 22050);
    CHECK(it->size_bytes > 50'000'000);
    CHECK(!it->model_card_path.empty());
}

TEST_CASE("names, labels, sizes") {
    CHECK(pretty_voice_name(L"en_US-lessac-high") == L"Lessac");
    CHECK(pretty_voice_name(L"de_DE-thorsten_emotional-medium") == L"Thorsten Emotional");
    CHECK(pretty_voice_name(L"weird") == L"weird");
    CHECK(language_label("en_GB").find(L"English") != std::wstring::npos);
    CHECK(language_label("xx_YY") == L"xx_YY");
    CHECK(quality_label("x_low") == L"Very low");
    CHECK(format_size(63'201'294) == L"63.2 MB");
    CHECK(format_size(900) == L"900 bytes");
}

TEST_CASE("adding and removing voice files") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_model";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / L"src");
    std::filesystem::create_directories(dir / L"dst");
    { std::ofstream(dir / L"src" / L"zz_ZZ-test-low.onnx") << "model"; }
    { std::ofstream(dir / L"src" / L"zz_ZZ-test-low.onnx.json") << R"({"audio":{"sample_rate":16000},"num_speakers":1,"phoneme_type":"espeak"})"; }
    { std::ofstream(dir / L"src" / L"MODEL_CARD") << "card"; }
    std::wstring id, err;
    CHECK(add_voice_from_file((dir / L"src" / L"zz_ZZ-test-low.onnx").wstring(), (dir / L"dst").wstring(), id, err) == AddResult::Ok);
    CHECK(id == L"zz_ZZ-test-low");
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-test-low.onnx.json"));
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-test-low.MODEL_CARD"));
    CHECK(add_voice_from_file((dir / L"src" / L"zz_ZZ-test-low.onnx").wstring(), (dir / L"dst").wstring(), id, err) == AddResult::Exists);
    { std::ofstream(dir / L"src" / L"zh_CN-x-medium.onnx") << "model"; }
    { std::ofstream(dir / L"src" / L"zh_CN-x-medium.onnx.json") << R"({"audio":{"sample_rate":22050},"phoneme_type":"pinyin"})"; }
    CHECK(add_voice_from_file((dir / L"src" / L"zh_CN-x-medium.onnx").wstring(), (dir / L"dst").wstring(), id, err) == AddResult::Unsupported);
    { std::ofstream(dir / L"src" / L"lonely.onnx") << "model"; }
    CHECK(add_voice_from_file((dir / L"src" / L"lonely.onnx").wstring(), (dir / L"dst").wstring(), id, err) == AddResult::NoConfig);
    CHECK(scan_voices((dir / L"dst").wstring()).size() == 1);
    CHECK(remove_voice((dir / L"dst").wstring(), L"zz_ZZ-test-low", err));
    CHECK(scan_voices((dir / L"dst").wstring()).empty());
}
