// End-to-end through SAPI. Needs `python build.py register-dev` (elevated) first.
// Runs as x64 and x86; each loads its own bitness of PiperSapi.dll.
#include <windows.h>
#include <sapi.h>
#pragma warning(push)
#pragma warning(disable : 4996)   // the SDK's sphelper.h calls the deprecated GetVersionExW
#include <sphelper.h>
#pragma warning(pop)
#include <atlbase.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

struct WavInfo { double seconds = 0; double rms = 0; };

static bool wav_info(const std::wstring& path, WavInfo& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{}; GetFileSizeEx(h, &size);
    std::vector<unsigned char> bytes(static_cast<size_t>(size.QuadPart));
    DWORD read = 0; ReadFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr); CloseHandle(h);
    if (read < 44) return false;
    // find the "data" chunk
    size_t pos = 12; size_t data_off = 0, data_len = 0; uint32_t rate = 22050; uint16_t bits = 16, channels = 1;
    while (pos + 8 <= read) {
        const uint32_t len = *reinterpret_cast<const uint32_t*>(&bytes[pos + 4]);
        if (!memcmp(&bytes[pos], "fmt ", 4)) { channels = *reinterpret_cast<const uint16_t*>(&bytes[pos + 10]); rate = *reinterpret_cast<const uint32_t*>(&bytes[pos + 12]); bits = *reinterpret_cast<const uint16_t*>(&bytes[pos + 22]); }
        if (!memcmp(&bytes[pos], "data", 4)) { data_off = pos + 8; data_len = std::min<size_t>(len, read - data_off); break; }
        pos += 8 + len + (len & 1);
    }
    if (!data_off || bits != 16) return false;
    const size_t n = data_len / 2; const auto* s = reinterpret_cast<const int16_t*>(&bytes[data_off]);
    double acc = 0; for (size_t i = 0; i < n; ++i) acc += double(s[i]) * s[i];
    out.seconds = double(n) / channels / rate; out.rms = n ? std::sqrt(acc / n) : 0;
    return true;
}

static bool speak_to_wav(ISpVoice* voice, const wchar_t* text, const std::wstring& path, WavInfo& info, DWORD flags = SPF_DEFAULT) {
    CComPtr<ISpStream> stream;
    CSpStreamFormat fmt; fmt.AssignFormat(SPSF_22kHz16BitMono);
    if (FAILED(SPBindToFile(path.c_str(), SPFM_CREATE_ALWAYS, &stream, &fmt.FormatId(), fmt.WaveFormatExPtr()))) return false;
    if (FAILED(voice->SetOutput(stream, TRUE))) return false;
    const HRESULT hr = voice->Speak(text, flags, nullptr);
    voice->SetOutput(nullptr, TRUE);
    stream->Close();
    return SUCCEEDED(hr) && wav_info(path, info);
}

int part2() {
    std::printf("part 2: audio, rate, volume, events, abort, two voices (%zu-bit)\n", sizeof(void*) * 8);
    CComPtr<ISpObjectToken> tok = find_piper_token(L"Name=Piper TTS");
    CComPtr<ISpVoice> voice; voice.CoCreateInstance(CLSID_SpVoice); voice->SetVoice(tok);
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    const std::wstring base = std::wstring(tmp) + L"piper_smoke_" + (sizeof(void*) == 8 ? L"x64" : L"x86");
    const wchar_t* text = L"Hello from Piper. This is a test of the Piper text to speech engine, speaking through SAPI five.";

    WavInfo a{};
    const ULONGLONG t0 = GetTickCount64();
    CHECK(speak_to_wav(voice, text, base + L"_a.wav", a), "spoke to a WAV file");
    std::printf("  %.2f s of audio, rms %.0f, in %llu ms\n", a.seconds, a.rms, GetTickCount64() - t0);
    CHECK(a.seconds > 3.0 && a.seconds < 12.0, "duration between 3 and 12 s");
    CHECK(a.rms > 300, "not silent");

    voice->SetRate(5); WavInfo fast{}; CHECK(speak_to_wav(voice, text, base + L"_fast.wav", fast), "rate +5 spoken");
    voice->SetRate(-5); WavInfo slow{}; CHECK(speak_to_wav(voice, text, base + L"_slow.wav", slow), "rate -5 spoken");
    voice->SetRate(0);
    std::printf("  fast %.2f s, normal %.2f s, slow %.2f s\n", fast.seconds, a.seconds, slow.seconds);
    CHECK(fast.seconds < a.seconds * 0.8, "rate +5 is clearly shorter");
    CHECK(slow.seconds > a.seconds * 1.25, "rate -5 is clearly longer");

    voice->SetVolume(50); WavInfo half{}; CHECK(speak_to_wav(voice, text, base + L"_half.wav", half), "volume 50 spoken");
    voice->SetVolume(100);
    std::printf("  rms full %.0f, half %.0f\n", a.rms, half.rms);
    CHECK(half.rms > a.rms * 0.3 && half.rms < a.rms * 0.7, "volume 50 roughly halves the level");

    std::printf("  events (plays on the default device)\n");
    voice->SetOutput(nullptr, TRUE);
    const ULONGLONG interest = SPFEI(SPEI_SENTENCE_BOUNDARY) | SPFEI(SPEI_WORD_BOUNDARY) | SPFEI(SPEI_TTS_BOOKMARK) | SPFEI(SPEI_END_INPUT_STREAM);
    voice->SetInterest(interest, interest);
    voice->SetNotifyWin32Event();
    CHECK(SUCCEEDED(voice->Speak(L"One two three. <bookmark mark=\"42\"/> Four five.", SPF_ASYNC | SPF_IS_XML, nullptr)), "async XML speak started");
    int sentences = 0, words = 0, bookmarks = 0; bool ended = false; ULONGLONG last_word_offset = 0; bool increasing = true; std::wstring mark;
    const ULONGLONG deadline = GetTickCount64() + 30000;
    while (!ended && GetTickCount64() < deadline) {
        voice->WaitForNotifyEvent(100);
        CSpEvent ev;
        while (ev.GetFrom(voice) == S_OK) {
            if (ev.eEventId == SPEI_SENTENCE_BOUNDARY) ++sentences;
            else if (ev.eEventId == SPEI_WORD_BOUNDARY) { ++words; if (ev.ullAudioStreamOffset < last_word_offset) increasing = false; last_word_offset = ev.ullAudioStreamOffset; }
            else if (ev.eEventId == SPEI_TTS_BOOKMARK) { ++bookmarks; mark = ev.String() ? ev.String() : L""; CHECK(ev.wParam == 42, "bookmark wParam is the number"); }
            else if (ev.eEventId == SPEI_END_INPUT_STREAM) ended = true;
        }
    }
    std::printf("  sentences %d, words %d, bookmarks %d (%ls), ended %d\n", sentences, words, bookmarks, mark.c_str(), ended);
    CHECK(ended, "end of stream arrived");
    CHECK(sentences >= 2, "at least two sentence events");
    CHECK(words == 5, "five word events");
    CHECK(increasing, "word offsets never decrease");
    CHECK(bookmarks == 1 && mark == L"42", "bookmark event with its string");

    // Fragments join into sentence runs: a bookmark adds no pause and no sentence of its own. The WAV half uses a
    // voice of its own, so it runs even when the default device did not let the events check finish. Piper's
    // durations vary from take to take (one text measured 4.70 to 5.40 s), so five takes of each are averaged.
    std::printf("  a bookmark inside a run\n");
    const wchar_t* marked = L"One two three four five six seven, eight nine ten eleven twelve. <bookmark mark=\"1\"/>Thirteen fourteen.";
    const wchar_t* unmarked = L"One two three four five six seven, eight nine ten eleven twelve. Thirteen fourteen.";
    {
        CComPtr<ISpVoice> wav_voice; wav_voice.CoCreateInstance(CLSID_SpVoice); wav_voice->SetVoice(tok);
        constexpr int kTakes = 5;
        double with_mark = 0, without_mark = 0;
        bool all_spoken = true;
        for (int i = 0; i < kTakes; ++i) {
            WavInfo m{}, u{};
            all_spoken = all_spoken && speak_to_wav(wav_voice, marked, base + L"_mark.wav", m, SPF_IS_XML) &&
                         speak_to_wav(wav_voice, unmarked, base + L"_nomark.wav", u, SPF_IS_XML);
            with_mark += m.seconds / kTakes;
            without_mark += u.seconds / kTakes;
        }
        std::printf("  with the bookmark %.2f s, without %.2f s (means of %d takes)\n", with_mark, without_mark, kTakes);
        CHECK(all_spoken && std::fabs(with_mark - without_mark) < 0.35, "the bookmark adds no pause (durations within 0.35 s)");
    }
    if (ended) {
        { CSpEvent stale; while (stale.GetFrom(voice) == S_OK) {} }
        CHECK(SUCCEEDED(voice->Speak(marked, SPF_ASYNC | SPF_IS_XML, nullptr)), "async XML speak with the bookmark started");
        int run_sentences = 0; bool run_ended = false;
        const ULONGLONG run_deadline = GetTickCount64() + 30000;
        while (!run_ended && GetTickCount64() < run_deadline) {
            voice->WaitForNotifyEvent(100);
            CSpEvent ev;
            while (ev.GetFrom(voice) == S_OK) {
                if (ev.eEventId == SPEI_SENTENCE_BOUNDARY) ++run_sentences;
                else if (ev.eEventId == SPEI_END_INPUT_STREAM) run_ended = true;
            }
        }
        std::printf("  sentences %d, ended %d\n", run_sentences, run_ended);
        CHECK(run_ended && run_sentences == 2, "two sentence events for the XML version on the default device");
    } else {
        std::printf("  note: the default device did not finish the events check: sentence count on the device skipped\n");
    }

    std::printf("  abort\n");
    std::wstring longtext; for (int i = 0; i < 12; ++i) longtext += L"This sentence is here to make the utterance long enough to interrupt. ";
    voice->Speak(longtext.c_str(), SPF_ASYNC, nullptr);
    Sleep(1500);
    const ULONGLONG ta = GetTickCount64();
    voice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
    voice->WaitUntilDone(5000);
    const ULONGLONG stop_ms = GetTickCount64() - ta;
    std::printf("  stop took %llu ms\n", stop_ms);
    CHECK(stop_ms < 500, "purge stopped speech within 500 ms");

    std::printf("  two voices in one process\n");
    CComPtr<ISpVoice> v2; v2.CoCreateInstance(CLSID_SpVoice); v2->SetVoice(tok);
    WavInfo b1{}, b2{};
    CHECK(speak_to_wav(voice, L"Voice one speaking.", base + L"_v1.wav", b1) && b1.seconds > 0.5, "first voice spoke");
    CHECK(speak_to_wav(v2, L"Voice two speaking.", base + L"_v2.wav", b2) && b2.seconds > 0.5, "second voice spoke");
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
