#include <doctest.h>
#include <filesystem>
#include <fstream>
#include "paths.h"

using namespace piper_sapi;

TEST_CASE("join, parent, module directory") {
    CHECK(join_path(L"C:\\a", L"b") == L"C:\\a\\b");
    CHECK(join_path(L"C:\\a\\", L"b") == L"C:\\a\\b");
    CHECK(parent_directory(L"C:\\a\\b\\c.dll") == L"C:\\a\\b");
    const std::wstring dir = module_directory(nullptr);   // the test exe's folder
    CHECK(directory_exists(dir));
    CHECK(dir.back() != L'\\');
}

TEST_CASE("ASCII paths pass through path_for_libpiper unchanged") {
    CHECK(path_for_libpiper(L"C:\\Program Files\\Piper TTS\\voices\\a.onnx") == "C:\\Program Files\\Piper TTS\\voices\\a.onnx");
}

TEST_CASE("a path with characters outside the ANSI code page becomes its short form") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"\u65e5\u672c\u8a9e";
    std::filesystem::create_directories(dir);
    const auto file = dir / L"\u0e2a\u0e27\u0e31\u0e2a\u0e14\u0e35.onnx";
    { std::ofstream(file) << "x"; }
    const std::string p = path_for_libpiper(file.wstring());
    bool all_ascii = true;
    for (unsigned char ch : p) all_ascii = all_ascii && ch < 128;
    CHECK(all_ascii);
    CHECK(std::filesystem::exists(std::filesystem::path(p)));   // the short path opens the same file
}

TEST_CASE("pipe names are per session and per user, and sanitized") {
    const std::wstring n = pipe_name_for_voice(L"pt_PT-tug\u00e3o-medium");
    DWORD session = 0;
    REQUIRE(ProcessIdToSessionId(GetCurrentProcessId(), &session));
    const std::wstring session_part = L"\\\\.\\pipe\\PiperTTS.SAPI." + std::to_wstring(session) + L".";
    CHECK(n.rfind(session_part, 0) == 0);                                  // the session id first
    CHECK(n.compare(session_part.size(), 4, L"S-1-") == 0);                // then this user's SID
    CHECK(current_user_sid().rfind(L"S-1-", 0) == 0);
    CHECK(n == session_part + current_user_sid() + L".pt_PT-tug_o-medium");
    CHECK(sanitize_voice_id(L"a b/c") == L"a_b_c");
}

TEST_CASE("two voice ids with one slug have alternate pipe names of their own") {
    CHECK(pipe_name_for_voice(L"my voice") == pipe_name_for_voice(L"my_voice"));
    const std::wstring a = alternate_pipe_name(L"my voice"), b = alternate_pipe_name(L"my_voice");
    CHECK(a != b);
    CHECK(a == pipe_name_for_voice(L"my voice") + L"." + voice_id_tag(L"my voice"));
    CHECK(voice_id_tag(L"my voice").size() == 8);
    CHECK(voice_id_tag(L"") == L"811c9dc5");   // FNV-1a's offset basis: nothing hashed
    CHECK(voice_id_tag(L"my voice") == voice_id_tag(L"my voice"));
}

TEST_CASE("the ProgramData folder comes from Windows") {
    const std::wstring dir = program_data_dir();
    CHECK(directory_exists(dir));
    CHECK(dir.back() != L'\\');
}

TEST_CASE("the first voice of a folder: by name without regard to case, only a model with its json, no folders") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"first_voice";
    std::filesystem::remove_all(dir);
    CHECK(first_voice_id(dir.wstring()).empty());                      // no such folder
    std::filesystem::create_directories(dir);
    CHECK(first_voice_id(dir.wstring()).empty());                      // an empty folder
    const auto touch = [&](const wchar_t* name) { std::ofstream(dir / name) << "x"; };
    touch(L"en_US-zed-medium.onnx");
    CHECK(first_voice_id(dir.wstring()).empty());                      // a model without its json is no voice
    touch(L"en_US-zed-medium.onnx.json");
    CHECK(first_voice_id(dir.wstring()) == L"en_US-zed-medium");
    touch(L"en_GB-alba-medium.ONNX");
    touch(L"en_GB-alba-medium.onnx.json");
    touch(L"De_DE-thorsten-low.onnx");
    touch(L"De_DE-thorsten-low.onnx.json");
    touch(L"aaa.onnx_old");
    touch(L"aaa.onnx_old.json");
    touch(L"aab.onnx");                                                // no json
    std::filesystem::create_directories(dir / L"aac.onnx");
    touch(L"aac.onnx.json");
    CHECK(first_voice_id(dir.wstring()) == L"De_DE-thorsten-low");    // "De" before "en" without regard to case
    std::filesystem::remove_all(dir);
}
