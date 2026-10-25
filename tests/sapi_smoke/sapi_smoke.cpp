// End-to-end through SAPI. Needs `python build.py register-dev` (elevated) first.
// Runs as x64 and x86; each loads its own bitness of PiperSapi.dll.
#include <windows.h>
#include <sapi.h>
#pragma warning(push)
#pragma warning(disable : 4996)   // the SDK's sphelper.h calls the deprecated GetVersionExW
#include <sphelper.h>
#pragma warning(pop)
#include <atlbase.h>
#include <cstdio>
#include <string>
#include <vector>

static int g_failures = 0;
#define CHECK(cond, what) do { if (cond) std::printf("  ok   %s\n", what); else { std::printf("  FAIL %s\n", what); ++g_failures; } } while (0)

static CComPtr<ISpObjectToken> find_piper_token(const wchar_t* attributes) {
    CComPtr<IEnumSpObjectTokens> en;
    if (FAILED(SpEnumTokens(SPCAT_VOICES, attributes, nullptr, &en))) return nullptr;
    CComPtr<ISpObjectToken> tok;
    if (en->Next(1, &tok, nullptr) != S_OK) return nullptr;
    return tok;
}

// The token's Attributes\Name value; empty when it has none.
static std::wstring token_name(ISpObjectToken* tok) {
    CComPtr<ISpDataKey> attrs;
    CSpDynamicString name;
    if (!tok || FAILED(tok->OpenKey(L"Attributes", &attrs)) || FAILED(attrs->GetStringValue(L"Name", &name)) || !name.m_psz) return {};
    return name.m_psz;
}

int part1() {
    std::printf("part 1: token, UI support, engine instantiation (%zu-bit)\n", sizeof(void*) * 8);
    CComPtr<ISpObjectToken> tok = find_piper_token(L"Name=Piper TTS");
    CHECK(tok != nullptr, "token with Name=Piper TTS enumerated");
    if (!tok) return 1;
    { CSpDynamicString id; tok->GetId(&id); std::printf("  token id %ls\n", id.m_psz ? id.m_psz : L"?"); }
    // Name in the query too: Language alone would also match other vendors' English voices.
    CComPtr<ISpObjectToken> by409 = find_piper_token(L"Name=Piper TTS;Language=409");
    CHECK(by409 != nullptr && token_name(by409) == L"Piper TTS", "Name=Piper TTS;Language=409 finds the token named exactly Piper TTS");
    CComPtr<ISpObjectToken> by809 = find_piper_token(L"Name=Piper TTS;Language=809");
    CHECK(by809 != nullptr && token_name(by809) == L"Piper TTS", "Name=Piper TTS;Language=809 finds the token named exactly Piper TTS");
    BOOL ui = FALSE;
    CHECK(SUCCEEDED(tok->IsUISupported(SPDUI_EngineProperties, nullptr, 0, nullptr, &ui)) && ui, "IsUISupported(EngineProperties) TRUE");
    CComPtr<ISpVoice> voice;
    CHECK(SUCCEEDED(voice.CoCreateInstance(CLSID_SpVoice)), "SpVoice created");
    const ULONGLONG t0 = GetTickCount64();
    CHECK(SUCCEEDED(voice->SetVoice(tok)), "SetVoice(Piper TTS) succeeded (engine instantiated)");
    std::printf("  SetVoice took %llu ms\n", GetTickCount64() - t0);
    const ULONGLONG t1 = GetTickCount64();
    CHECK(SUCCEEDED(voice->Speak(L"", SPF_PURGEBEFORESPEAK, nullptr)), "empty purge Speak returns S_OK");
    CHECK(GetTickCount64() - t1 < 500, "empty Speak returned within 500 ms");
    return 0;
}

int part2() {   // Task 6
    std::printf("part 2: not yet implemented\n");
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) { std::printf("CoInitializeEx failed\n"); return 2; }
    int rc = part1();
    if (rc == 0 && !(argc > 1 && !wcscmp(argv[1], L"--part1"))) rc = part2();
    CoUninitialize();
    std::printf(g_failures ? "SMOKE FAIL (%d)\n" : "SMOKE PASS\n", g_failures);
    return g_failures ? 1 : rc;
}
