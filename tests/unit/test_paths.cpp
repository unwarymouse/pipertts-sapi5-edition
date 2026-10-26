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

TEST_CASE("the ProgramData folder comes from Windows") {
    const std::wstring dir = program_data_dir();
    CHECK(directory_exists(dir));
    CHECK(dir.back() != L'\\');
}
