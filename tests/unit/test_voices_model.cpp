#include <doctest.h>
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include "utf.h"
#include "voices_model.h"

using namespace piper_sapi::settings;
using piper_sapi::to_utf8;

namespace {
// "<System32>\tar.exe" -a -c -f <zip> -C <folder> . (bsdtar writes a zip for a .zip name). False when this Windows has
// no tar.exe or it failed.
bool make_zip(const std::filesystem::path& zip, const std::filesystem::path& folder) {
    wchar_t system[MAX_PATH] = {};
    const UINT n = GetSystemDirectoryW(system, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    const std::filesystem::path tar = std::filesystem::path(system) / L"tar.exe";
    if (!std::filesystem::exists(tar)) return false;
    std::error_code ec;
    std::filesystem::remove(zip, ec);
    std::wstring command = L"\"" + tar.wstring() + L"\" -a -c -f \"" + zip.wstring() + L"\" -C \"" + folder.wstring() + L"\" .";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(tar.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    DWORD code = 1;
    if (WaitForSingleObject(pi.hProcess, 60000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return code == 0 && std::filesystem::exists(zip);
}

// The folders add_voices_from_zip unpacks into, of this process, still under %TEMP%.
int unzip_leftovers() {
    const std::wstring prefix = L"PiperTTS-unzip-" + std::to_wstring(GetCurrentProcessId()) + L"-";
    int found = 0;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(std::filesystem::temp_directory_path(), ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename().wstring().starts_with(prefix)) ++found;
    return found;
}

bool wait_for(HANDLE p) { return WaitForSingleObject(p, 60000) == WAIT_OBJECT_0; }
constexpr char kVoiceJson[] = R"({"audio":{"sample_rate":16000},"num_speakers":1,"phoneme_type":"espeak"})";
} // namespace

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

TEST_CASE("adding voices from a zip") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / L"src" / L"inner");
    std::filesystem::create_directories(dir / L"dst");
    { std::ofstream(dir / L"src" / L"inner" / L"zz_ZZ-zipped-low.onnx") << "model"; }
    { std::ofstream(dir / L"src" / L"inner" / L"zz_ZZ-zipped-low.onnx.json") << kVoiceJson; }
    { std::ofstream(dir / L"src" / L"inner" / L"MODEL_CARD") << "card"; }
    const auto wait = wait_for;
    std::vector<std::wstring> added; std::wstring err;
    // make_zip returns false when tar.exe is missing: then only the no-tar message is checked and the case ends.
    if (!make_zip(dir / L"voice.zip", dir / L"src")) {
        CHECK_FALSE(add_voices_from_zip((dir / L"voice.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));
        CHECK(err.starts_with(L"This Windows has no tar.exe"));
        return;
    }
    REQUIRE_MESSAGE(add_voices_from_zip((dir / L"voice.zip").wstring(), (dir / L"dst").wstring(), wait, added, err), to_utf8(err));
    REQUIRE(added.size() == 1); CHECK(added[0] == L"zz_ZZ-zipped-low");
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-zipped-low.onnx"));
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-zipped-low.onnx.json"));
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-zipped-low.MODEL_CARD"));
    CHECK_FALSE(add_voices_from_zip((dir / L"voice.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));   // already installed
    CHECK(err.find(L"already installed") != std::wstring::npos);
    { std::ofstream(dir / L"src" / L"inner" / L"zz_ZZ-zipped-low.onnx.json", std::ios::trunc) << R"({"audio":{"sample_rate":16000},"phoneme_type":"pinyin"})"; }
    std::filesystem::remove_all(dir / L"dst"); std::filesystem::create_directories(dir / L"dst");
    REQUIRE(make_zip(dir / L"pinyin.zip", dir / L"src"));
    CHECK_FALSE(add_voices_from_zip((dir / L"pinyin.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));
    CHECK(err.find(L"phonemizer") != std::wstring::npos);
    std::filesystem::remove(dir / L"src" / L"inner" / L"zz_ZZ-zipped-low.onnx.json");
    REQUIRE(make_zip(dir / L"lonely.zip", dir / L"src"));
    CHECK_FALSE(add_voices_from_zip((dir / L"lonely.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));
    CHECK(err == L"The zip file holds no voice: no .onnx file with its .onnx.json beside it.");
    { std::ofstream(dir / L"not.zip") << "this is no zip file"; }
    CHECK_FALSE(add_voices_from_zip((dir / L"not.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));
    CHECK(err.starts_with(L"The zip file could not be unpacked: "));
    CHECK(scan_voices((dir / L"dst").wstring()).empty());
    CHECK(unzip_leftovers() == 0);   // no leftovers under %TEMP%: every PiperTTS-unzip-* folder of this process is gone
    std::filesystem::remove_all(dir);
}

TEST_CASE("a voice at the top level of a zip, and two voices in one zip") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip2";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / L"top");
    std::filesystem::create_directories(dir / L"two" / L"a" / L"b");
    std::filesystem::create_directories(dir / L"dst");
    { std::ofstream(dir / L"top" / L"zz_ZZ-top-medium.onnx") << "model"; }
    { std::ofstream(dir / L"top" / L"zz_ZZ-top-medium.onnx.json") << kVoiceJson; }
    { std::ofstream(dir / L"two" / L"a" / L"zz_ZZ-first-low.onnx") << "model"; }
    { std::ofstream(dir / L"two" / L"a" / L"zz_ZZ-first-low.onnx.json") << kVoiceJson; }
    { std::ofstream(dir / L"two" / L"a" / L"b" / L"zz_ZZ-second-low.onnx") << "model"; }
    { std::ofstream(dir / L"two" / L"a" / L"b" / L"zz_ZZ-second-low.onnx.json") << kVoiceJson; }
    { std::ofstream(dir / L"two" / L"a" / L"b" / L"zz_ZZ-second-low.MODEL_CARD") << "card"; }
    std::vector<std::wstring> added; std::wstring err;
    if (!make_zip(dir / L"top.zip", dir / L"top")) return;   // no tar.exe: the case above checks the message
    REQUIRE_MESSAGE(add_voices_from_zip((dir / L"top.zip").wstring(), (dir / L"dst").wstring(), wait_for, added, err), to_utf8(err));
    REQUIRE(added.size() == 1);
    CHECK(added[0] == L"zz_ZZ-top-medium");
    REQUIRE(make_zip(dir / L"two.zip", dir / L"two"));
    REQUIRE_MESSAGE(add_voices_from_zip((dir / L"two.zip").wstring(), (dir / L"dst").wstring(), wait_for, added, err), to_utf8(err));
    REQUIRE(added.size() == 2);
    CHECK(added[0] == L"zz_ZZ-first-low");
    CHECK(added[1] == L"zz_ZZ-second-low");
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-first-low.onnx"));
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-second-low.MODEL_CARD"));
    CHECK(scan_voices((dir / L"dst").wstring()).size() == 3);
    CHECK(unzip_leftovers() == 0);
    std::filesystem::remove_all(dir);
}

TEST_CASE("a zip whose voice lies more than three folders deep holds no voice") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip3";
    std::filesystem::remove_all(dir);
    const auto deep = dir / L"src" / L"1" / L"2" / L"3" / L"4";
    std::filesystem::create_directories(deep);
    std::filesystem::create_directories(dir / L"dst");
    { std::ofstream(deep / L"zz_ZZ-deep-low.onnx") << "model"; }
    { std::ofstream(deep / L"zz_ZZ-deep-low.onnx.json") << kVoiceJson; }
    std::vector<std::wstring> added; std::wstring err;
    if (!make_zip(dir / L"deep.zip", dir / L"src")) return;
    CHECK_FALSE(add_voices_from_zip((dir / L"deep.zip").wstring(), (dir / L"dst").wstring(), wait_for, added, err));
    CHECK(err == L"The zip file holds no voice: no .onnx file with its .onnx.json beside it.");
    CHECK(added.empty());
    CHECK(unzip_leftovers() == 0);
    std::filesystem::remove_all(dir);
}
