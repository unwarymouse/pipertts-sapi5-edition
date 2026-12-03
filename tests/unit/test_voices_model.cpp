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

// The folders (and .log files) add_voices_from_zip unpacks into, of this process, still under `temp` (%TEMP%).
int unzip_leftovers(const std::filesystem::path& temp = std::filesystem::temp_directory_path()) {
    const std::wstring prefix = L"PiperTTS-unzip-" + std::to_wstring(GetCurrentProcessId()) + L"-";
    int found = 0;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(temp, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename().wstring().starts_with(prefix)) ++found;
    return found;
}

// `prefix` followed by two characters outside any Western ANSI code page (Cyrillic zhe, CJK zhong), built at run time.
std::wstring outside_code_page(const wchar_t* prefix) {
    std::wstring name = prefix;
    name += wchar_t(0x0436);
    name += wchar_t(0x4E2D);
    return name;
}

// One voice (zz_ZZ-<name>-low) written into `folder`.
void write_voice(const std::filesystem::path& folder, const std::wstring& name, const char* json) {
    std::filesystem::create_directories(folder);
    { std::ofstream(folder / (L"zz_ZZ-" + name + L"-low.onnx")) << "model"; }
    { std::ofstream(folder / (L"zz_ZZ-" + name + L"-low.onnx.json")) << json; }
}

// TEMP and TMP point at `folder` while it lives; they come back as they were also when the scope is left by a throw.
class TempOverride {
public:
    explicit TempOverride(const std::wstring& folder) {
        for (int i = 0; i < 2; ++i) {
            wchar_t value[32768] = {};
            const DWORD n = GetEnvironmentVariableW(kNames[i], value, 32768);
            had_[i] = n > 0 && n < 32768;
            old_[i] = had_[i] ? value : L"";
            SetEnvironmentVariableW(kNames[i], folder.c_str());
        }
    }
    TempOverride(const TempOverride&) = delete;
    TempOverride& operator=(const TempOverride&) = delete;
    ~TempOverride() {
        for (int i = 0; i < 2; ++i) SetEnvironmentVariableW(kNames[i], had_[i] ? old_[i].c_str() : nullptr);
    }

private:
    static constexpr const wchar_t* kNames[2] = {L"TEMP", L"TMP"};
    bool had_[2] = {};
    std::wstring old_[2];
};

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

TEST_CASE("a voice added from read-only files can be removed") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_read_only";
    const auto read_only = [](const std::filesystem::path& p) {
        const DWORD a = GetFileAttributesW(p.c_str());
        return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY) != 0;
    };
    const auto set_read_only = [](const std::filesystem::path& p, bool on) {
        SetFileAttributesW(p.c_str(), on ? FILE_ATTRIBUTE_READONLY : FILE_ATTRIBUTE_NORMAL);
    };
    const std::filesystem::path src[] = {dir / L"src" / L"zz_ZZ-ro-low.onnx", dir / L"src" / L"zz_ZZ-ro-low.onnx.json",
                                         dir / L"src" / L"zz_ZZ-ro-low.MODEL_CARD"};
    for (const auto& p : src) set_read_only(p, false);   // a run that failed half-way left them so
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / L"src");
    std::filesystem::create_directories(dir / L"dst");
    { std::ofstream(src[0]) << "model"; }
    { std::ofstream(src[1]) << R"({"audio":{"sample_rate":16000},"num_speakers":1,"phoneme_type":"espeak"})"; }
    { std::ofstream(src[2]) << "card"; }
    for (const auto& p : src) set_read_only(p, true);   // as 7-Zip or tar unpack a 0444 archive, or a CD holds them
    std::wstring id, err;
    CHECK(add_voice_from_file(src[0].wstring(), (dir / L"dst").wstring(), id, err) == AddResult::Ok);
    CHECK_FALSE(read_only(dir / L"dst" / L"zz_ZZ-ro-low.onnx"));
    CHECK_FALSE(read_only(dir / L"dst" / L"zz_ZZ-ro-low.onnx.json"));
    CHECK_FALSE(read_only(dir / L"dst" / L"zz_ZZ-ro-low.MODEL_CARD"));
    // A copy that kept the attribute (an older version's) is removed all the same.
    set_read_only(dir / L"dst" / L"zz_ZZ-ro-low.onnx", true);
    CHECK(remove_voice((dir / L"dst").wstring(), L"zz_ZZ-ro-low", err));
    CHECK(scan_voices((dir / L"dst").wstring()).empty());
    CHECK_FALSE(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-ro-low.onnx"));
    for (const auto& p : src) set_read_only(p, false);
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

TEST_CASE("a zip whose path holds characters outside the ANSI code page") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip_names";
    std::filesystem::remove_all(dir);
    write_voice(dir / L"src", L"named", kVoiceJson);
    std::filesystem::create_directories(dir / L"dst");
    if (!make_zip(dir / L"plain.zip", dir / L"src")) return;   // no tar.exe
    // (a) the zip's own name: made under a plain name (make_zip passes it in tar's argv), then renamed
    const auto odd_zip = dir / (outside_code_page(L"zz_") + L".zip");
    std::filesystem::rename(dir / L"plain.zip", odd_zip);
    std::vector<std::wstring> added; std::wstring err;
    REQUIRE_MESSAGE(add_voices_from_zip(odd_zip.wstring(), (dir / L"dst").wstring(), wait_for, added, err), to_utf8(err));
    REQUIRE(added.size() == 1);
    CHECK(added[0] == L"zz_ZZ-named-low");
    // (b) the unpack folder: %TEMP% itself holds a space and those characters
    const auto odd_temp = dir / outside_code_page(L"temp dir ");
    std::filesystem::create_directories(odd_temp);
    std::filesystem::remove_all(dir / L"dst");
    std::filesystem::create_directories(dir / L"dst");
    bool ok = false;
    {
        const TempOverride temp(odd_temp.wstring());
        ok = add_voices_from_zip(odd_zip.wstring(), (dir / L"dst").wstring(), wait_for, added, err);
    }
    REQUIRE_MESSAGE(ok, to_utf8(err));
    CHECK(added.size() == 1);
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-named-low.onnx"));
    CHECK(unzip_leftovers(odd_temp) == 0);
    std::filesystem::remove_all(dir);
}

TEST_CASE("a zip with an inner folder whose name holds characters outside the ANSI code page") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip_inner";
    std::filesystem::remove_all(dir);
    write_voice(dir / L"src" / outside_code_page(L"voice "), L"inner", kVoiceJson);
    std::filesystem::create_directories(dir / L"dst");
    if (!make_zip(dir / L"inner.zip", dir / L"src")) return;
    std::vector<std::wstring> added; std::wstring err;
    REQUIRE_MESSAGE(add_voices_from_zip((dir / L"inner.zip").wstring(), (dir / L"dst").wstring(), wait_for, added, err), to_utf8(err));
    REQUIRE(added.size() == 1);
    CHECK(added[0] == L"zz_ZZ-inner-low");
    CHECK(unzip_leftovers() == 0);
    std::filesystem::remove_all(dir);
}

TEST_CASE("a refused voice beside an added one is reported, not hidden") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip_refused";
    std::filesystem::remove_all(dir);
    write_voice(dir / L"src", L"good", kVoiceJson);
    write_voice(dir / L"src" / L"sub", L"pinyin", R"({"audio":{"sample_rate":16000},"phoneme_type":"pinyin"})");
    std::filesystem::create_directories(dir / L"dst");
    if (!make_zip(dir / L"mixed.zip", dir / L"src")) return;
    std::vector<std::wstring> added; std::wstring err;
    REQUIRE_MESSAGE(add_voices_from_zip((dir / L"mixed.zip").wstring(), (dir / L"dst").wstring(), wait_for, added, err), to_utf8(err));
    REQUIRE(added.size() == 1);
    CHECK(added[0] == L"zz_ZZ-good-low");
    CHECK(err.find(L"phonemizer") != std::wstring::npos);
    // every voice added: no message
    std::filesystem::remove_all(dir / L"src" / L"sub");
    std::filesystem::remove_all(dir / L"dst");
    std::filesystem::create_directories(dir / L"dst");
    REQUIRE(make_zip(dir / L"good.zip", dir / L"src"));
    err = L"stale";
    REQUIRE(add_voices_from_zip((dir / L"good.zip").wstring(), (dir / L"dst").wstring(), wait_for, added, err));
    CHECK(err.empty());
    std::filesystem::remove_all(dir);
}

TEST_CASE("a zip of read-only folders and files leaves nothing behind") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip_readonly";
    std::filesystem::remove_all(dir);
    const auto sub = dir / L"src" / L"locked";
    write_voice(sub, L"locked", kVoiceJson);
    std::filesystem::create_directories(dir / L"dst");
    const auto file = sub / L"zz_ZZ-locked-low.onnx.json";
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_READONLY);
    SetFileAttributesW(sub.c_str(), FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_DIRECTORY);
    const bool zipped = make_zip(dir / L"locked.zip", dir / L"src");
    SetFileAttributesW(sub.c_str(), FILE_ATTRIBUTE_DIRECTORY);
    SetFileAttributesW(file.c_str(), FILE_ATTRIBUTE_NORMAL);
    if (!zipped) return;
    std::vector<std::wstring> added; std::wstring err;
    REQUIRE_MESSAGE(add_voices_from_zip((dir / L"locked.zip").wstring(), (dir / L"dst").wstring(), wait_for, added, err), to_utf8(err));
    REQUIRE(added.size() == 1);
    CHECK(unzip_leftovers() == 0);
    const DWORD copied = GetFileAttributesW((dir / L"dst" / L"zz_ZZ-locked-low.onnx.json").c_str());
    CHECK((copied != INVALID_FILE_ATTRIBUTES && !(copied & FILE_ATTRIBUTE_READONLY)));
    std::filesystem::remove_all(dir);
}

TEST_CASE("a tar.exe that is given up on leaves no folder and no log") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip_giveup";
    std::filesystem::remove_all(dir);
    write_voice(dir / L"src", L"slow", kVoiceJson);
    std::filesystem::create_directories(dir / L"dst");
    if (!make_zip(dir / L"slow.zip", dir / L"src")) return;
    std::vector<std::wstring> added; std::wstring err;
    CHECK_FALSE(add_voices_from_zip((dir / L"slow.zip").wstring(), (dir / L"dst").wstring(), [](HANDLE) { return false; }, added, err));
    CHECK(err == L"The zip file could not be unpacked: tar.exe did not finish.");
    CHECK(added.empty());
    CHECK(unzip_leftovers() == 0);
    CHECK(scan_voices((dir / L"dst").wstring()).empty());
    std::filesystem::remove_all(dir);
}
