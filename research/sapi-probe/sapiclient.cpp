// sapiclient.cpp -- THROWAWAY research client for sapiprobe.dll (NOT project code).
// Drives SAPI the way an application would and prints the events/results the APP sees.
#define WIN32_LEAN_AND_MEAN
#include <atlbase.h>
#include <sapi.h>
#include <sphelper.h>
#include <stdio.h>
#include <string>
#include <vector>

static LARGE_INTEGER g_qpf, g_t0;
static double NowMs() { LARGE_INTEGER n; QueryPerformanceCounter(&n); return (double)(n.QuadPart - g_t0.QuadPart) * 1000.0 / (double)g_qpf.QuadPart; }
#define P(...) do { printf("[client %8.1f ms tid %lu] ", NowMs(), GetCurrentThreadId()); printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)

static const char* EvName(int id) {
    switch (id) {
    case SPEI_START_INPUT_STREAM: return "START_INPUT_STREAM"; case SPEI_END_INPUT_STREAM: return "END_INPUT_STREAM";
    case SPEI_VOICE_CHANGE: return "VOICE_CHANGE"; case SPEI_TTS_BOOKMARK: return "TTS_BOOKMARK";
    case SPEI_WORD_BOUNDARY: return "WORD_BOUNDARY"; case SPEI_PHONEME: return "PHONEME";
    case SPEI_SENTENCE_BOUNDARY: return "SENTENCE_BOUNDARY"; case SPEI_VISEME: return "VISEME";
    case SPEI_TTS_AUDIO_LEVEL: return "TTS_AUDIO_LEVEL"; default: return "other";
    }
}

static void PrintEv(const SPEVENT& ev, const wchar_t* text) {
    if (ev.elParamType == SPET_LPARAM_IS_STRING)
        P("EVENT %-18s param=STRING stream=%lu byteOff=%I64u wParam=%Iu lParam=\"%ls\"", EvName(ev.eEventId), ev.ulStreamNum, ev.ullAudioStreamOffset, ev.wParam, (const wchar_t*)ev.lParam);
    else if (ev.eEventId == SPEI_WORD_BOUNDARY || ev.eEventId == SPEI_SENTENCE_BOUNDARY) {
        std::wstring seg;
        if (text) { size_t off = (size_t)ev.lParam, len = (size_t)ev.wParam; if (off <= wcslen(text)) seg = std::wstring(text + off, min(len, wcslen(text) - off)); }
        P("EVENT %-18s stream=%lu byteOff=%I64u wParam(len)=%Iu lParam(pos)=%Iu  -> src slice \"%ls\"", EvName(ev.eEventId), ev.ulStreamNum, ev.ullAudioStreamOffset, ev.wParam, ev.lParam, seg.c_str());
    } else if (ev.eEventId == SPEI_TTS_AUDIO_LEVEL) {
        // noisy, skip
    } else
        P("EVENT %-18s type=%d stream=%lu byteOff=%I64u wParam=%Iu lParam=%Iu", EvName(ev.eEventId), (int)ev.elParamType, ev.ulStreamNum, ev.ullAudioStreamOffset, ev.wParam, ev.lParam);
}

static bool Drain(ISpVoice* v, const wchar_t* text = nullptr) {
    CSpEvent ev;
    int n = 0; bool sawEnd = false;
    while (ev.GetFrom(v) == S_OK) {
        ++n; if (ev.eEventId == SPEI_END_INPUT_STREAM) sawEnd = true;
        PrintEv(ev, text);
        ev.Clear();
    }
    if (n) P("(%d events drained)", n);
    return sawEnd;
}

static void PumpUntilEnd(ISpVoice* v, const wchar_t* text, DWORD timeoutMs = 20000) {
    HANDLE h = v->GetNotifyEventHandle();
    DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < timeoutMs) {
        DWORD w = WaitForSingleObject(h, 500);
        if (Drain(v, text)) { P("saw END_INPUT_STREAM -> done"); return; }
        (void)w;
    }
    P("timeout waiting for END_INPUT_STREAM");
}

struct Opts {
    std::wstring text, wav; int flags = 0; int fmt = -1; bool mta = false; bool allEvents = true; std::wstring scenario = L"speak";
    int ms1 = 800, ms2 = 800; bool defaultDevice = false; bool sync = false;
};

static HRESULT PickProbeToken(ISpObjectToken** ppTok) {
    CComPtr<IEnumSpObjectTokens> en;
    HRESULT hr = SpEnumTokens(L"HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Speech\\Voices", nullptr, nullptr, &en);
    if (FAILED(hr)) return hr;
    ISpObjectToken* t = nullptr;
    while (en->Next(1, &t, nullptr) == S_OK) {
        LPWSTR id = nullptr; t->GetId(&id);
        bool match = id && wcsstr(id, L"ZZ_SapiProbe");
        if (id) CoTaskMemFree(id);
        if (match) { *ppTok = t; return S_OK; }
        t->Release();
    }
    return SPERR_NOT_FOUND;
}

// A token whose DATA lives in HKCU\...\Tokens\ZZ_SapiProbe but whose ID claims an HKLM TokenEnums location
// (the same trick token enumerators like RHVoice / NaturalVoiceSAPIAdapter use).  This lets us exercise the
// engine without admin rights, because SAPI refuses to instantiate non-whitelisted CLSIDs from HKCU tokens.
static HRESULT MakeInMemToken(ISpObjectToken** ppTok) {
    HKEY hk = nullptr;
    LONG r = RegOpenKeyExW(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens\\ZZ_SapiProbe", 0, KEY_READ, &hk);
    if (r) return HRESULT_FROM_WIN32(r);
    CComPtr<ISpRegDataKey> rk;
    HRESULT hr = rk.CoCreateInstance(CLSID_SpDataKey);
    if (FAILED(hr)) { RegCloseKey(hk); return hr; }
    hr = rk->SetKey(hk, TRUE);
    if (FAILED(hr)) return hr;
    CComPtr<ISpObjectTokenInit> ti;
    hr = ti.CoCreateInstance(CLSID_SpObjectToken);
    if (FAILED(hr)) return hr;
    hr = ti->InitFromDataKey(SPCAT_VOICES, L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices\\TokenEnums\\ZZProbe\\ZZ_SapiProbe", rk);
    if (FAILED(hr)) return hr;
    return ti->QueryInterface(IID_ISpObjectToken, (void**)ppTok);
}

static bool g_realHkcuToken = false;
static CComPtr<ISpStream> g_stream;
static int g_vol = -1, g_rate = -1000;
static bool g_noChange = false;
static bool g_pauseFirst = false;
static bool g_defVoice = false;

static HRESULT MakeVoice(const Opts& o, ISpVoice** ppV, ISpObjectToken** ppTok, bool useWav) {
    CComPtr<ISpVoice> v;
    HRESULT hr = v.CoCreateInstance(CLSID_SpVoice);
    if (FAILED(hr)) { P("CoCreate SpVoice failed 0x%08lx", hr); return hr; }
    CComPtr<ISpObjectToken> tok;
    if (g_defVoice) { P("token source: system DEFAULT voice (no SetVoice)"); hr = S_OK; }
    else {
    hr = g_realHkcuToken ? PickProbeToken(&tok) : MakeInMemToken(&tok);
    P("token source: %s hr=0x%08lx", g_realHkcuToken ? "real HKCU token" : "in-memory token with HKLM-style id", hr); }
    if (FAILED(hr)) { P("probe token not found 0x%08lx", hr); return hr; }
    if (!g_defVoice) {
    hr = v->SetVoice(tok);
    P("SetVoice(probe token) hr=0x%08lx", hr);
    if (FAILED(hr)) return hr; }
    if (useWav && !o.wav.empty()) {
        CSpStreamFormat fmt;
        if (o.fmt >= 0) fmt.AssignFormat((SPSTREAMFORMAT)o.fmt); else fmt.AssignFormat(SPSF_22kHz16BitMono);
        CComPtr<ISpStream> st;
        hr = SPBindToFile(o.wav.c_str(), SPFM_CREATE_ALWAYS, &st, &fmt.FormatId(), fmt.WaveFormatExPtr());
        P("SPBindToFile(%ls, fmt=%d) hr=0x%08lx", o.wav.c_str(), o.fmt, hr);
        if (FAILED(hr)) return hr;
        hr = v->SetOutput(st, TRUE);
        g_stream = st;
        P("SetOutput(file stream, fAllowFormatChanges=TRUE) hr=0x%08lx", hr);
        // keep the stream alive via the voice
    } else {
        if (g_noChange) { hr = v->SetOutput(nullptr, FALSE); P("SetOutput(NULL=default device, fAllowFormatChanges=FALSE) hr=0x%08lx", hr); }
        else P("output = default audio device (SetOutput not called; default allows format change)");
    }
    if (g_vol >= 0) { hr = v->SetVolume((USHORT)g_vol); P("SetVolume(%d) hr=0x%08lx", g_vol, hr); }
    if (g_rate > -1000) { hr = v->SetRate(g_rate); P("SetRate(%d) hr=0x%08lx", g_rate, hr); }
    if (o.allEvents) {
        hr = v->SetInterest(SPFEI_ALL_TTS_EVENTS, SPFEI_ALL_TTS_EVENTS); P("SetInterest(ALL_TTS) hr=0x%08lx", hr);
        hr = v->SetNotifyWin32Event(); P("SetNotifyWin32Event hr=0x%08lx (needed so SAPI queues events for GetEvents)", hr);
    }
    *ppV = v.Detach(); *ppTok = tok.Detach();
    return S_OK;
}

static std::vector<std::wstring> LoadArgsFile(const wchar_t* path) {
    std::vector<std::wstring> out;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return out;
    DWORD sz = GetFileSize(h, nullptr); std::string buf(sz, '\0'); DWORD rd = 0; ReadFile(h, &buf[0], sz, &rd, nullptr); CloseHandle(h);
    int n = MultiByteToWideChar(CP_UTF8, 0, buf.c_str(), (int)rd, nullptr, 0);
    std::wstring w(n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, buf.c_str(), (int)rd, &w[0], n);
    size_t pos = 0;
    while (pos < w.size()) {
        size_t e = w.find_first_of(L"\r\n", pos);
        if (e == std::wstring::npos) e = w.size();
        if (e > pos) out.push_back(w.substr(pos, e - pos));
        pos = e + 1;
    }
    if (!out.empty() && !out[0].empty() && out[0][0] == 0xFEFF) out[0].erase(0, 1);
    return out;
}

int wmain(int argc, wchar_t** argv) {
    QueryPerformanceFrequency(&g_qpf); QueryPerformanceCounter(&g_t0);
    Opts o;
    std::vector<std::wstring> args;
    if (argc == 2 && argv[1][0] == L'@') args = LoadArgsFile(argv[1] + 1);
    else for (int i = 1; i < argc; ++i) args.push_back(argv[i]);
    for (size_t i = 0; i < args.size(); ++i) {
        std::wstring a = args[i];
        auto val = [&](const wchar_t* k, std::wstring& out) { size_t n = wcslen(k); if (a.compare(0, n, k) == 0) { out = a.substr(n); return true; } return false; };
        std::wstring t;
        if (val(L"scenario=", o.scenario)) {}
        else if (val(L"text=", o.text)) {}
        else if (val(L"wav=", o.wav)) {}
        else if (val(L"flags=", t)) o.flags = _wtoi(t.c_str());
        else if (val(L"fmt=", t)) o.fmt = _wtoi(t.c_str());
        else if (val(L"ms1=", t)) o.ms1 = _wtoi(t.c_str());
        else if (val(L"ms2=", t)) o.ms2 = _wtoi(t.c_str());
        else if (a == L"mta") o.mta = true;
        else if (a == L"sta") o.mta = false;
        else if (a == L"noevents") o.allEvents = false;
        else if (a == L"realhkcu") g_realHkcuToken = true;
        else if (a == L"defvoice") g_defVoice = true;
        else if (a == L"sync") o.sync = true;
        else if (a == L"nochange") g_noChange = true;
        else if (a == L"pausefirst") g_pauseFirst = true;
        else if (val(L"vol=", t)) g_vol = _wtoi(t.c_str());
        else if (val(L"rate=", t)) g_rate = _wtoi(t.c_str());
        else if (a == L"device") o.defaultDevice = true;
    }
    HRESULT hr = CoInitializeEx(nullptr, o.mta ? COINIT_MULTITHREADED : COINIT_APARTMENTTHREADED);
    P("CoInitializeEx(%s) hr=0x%08lx  bits=%d scenario=%ls flags=%d", o.mta ? "MTA" : "STA", hr, (int)sizeof(void*) * 8, o.scenario.c_str(), o.flags);

    if (o.scenario == L"speak") {
        CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
        if (FAILED(MakeVoice(o, &v, &tok, !o.defaultDevice))) return 1;
        ULONG sn = 0;
        if (o.sync) {
            P("Speak(SYNC) flags=0x%x text=\"%ls\"", o.flags, o.text.c_str());
            hr = v->Speak(o.text.c_str(), o.flags, &sn);
            P("Speak returned hr=0x%08lx streamNum=%lu", hr, sn);
            hr = v->WaitUntilDone(10000);
            { SPVOICESTATUS st = {}; HRESULT h2 = v->GetStatus(&st, nullptr); P("WaitUntilDone hr=0x%08lx ; GetStatus hr=0x%08lx hrLastResult=0x%08lx runState=0x%lx", hr, h2, st.hrLastResult, st.dwRunningState); }
            if (g_stream) { hr = g_stream->Close(); P("stream Close hr=0x%08lx", hr); }
            Drain(v, o.text.c_str());
            return 0;
        }
        P("Speak(async) flags=0x%x text=\"%ls\"", o.flags, o.text.c_str());
        hr = v->Speak(o.text.c_str(), o.flags | SPF_ASYNC, &sn);
        P("Speak returned hr=0x%08lx streamNum=%lu", hr, sn);
        PumpUntilEnd(v, o.text.c_str());
        P("-- second Speak on the SAME voice object (is the engine instance reused?) --");
        hr = v->Speak(L"Second.", SPF_ASYNC, &sn);
        PumpUntilEnd(v, L"Second.");
    }
    else if (o.scenario == L"abort") {
        CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
        if (FAILED(MakeVoice(o, &v, &tok, false))) return 1;
        ULONG sn = 0;
        P("Speak(async) text=\"%ls\"", o.text.c_str());
        v->Speak(o.text.c_str(), SPF_ASYNC | o.flags, &sn);
        Sleep(o.ms1);
        if (g_pauseFirst) { P("-> Pause() then wait 400 ms before STOP"); v->Pause(); Sleep(400); }
        double a = NowMs();
        P("-> Speak(L\"\", SPF_PURGEBEFORESPEAK) now (STOP)");
        v->Speak(L"", SPF_PURGEBEFORESPEAK, nullptr);
        hr = v->WaitUntilDone(10000);
        P("after purge: WaitUntilDone hr=0x%08lx (S_OK=0 done, S_FALSE=1 timeout) stop took %.1f ms", hr, NowMs() - a);
        Drain(v, o.text.c_str());
    }
    else if (o.scenario == L"queue") {
        CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
        if (FAILED(MakeVoice(o, &v, &tok, false))) return 1;
        v->Speak(o.text.c_str(), SPF_ASYNC | o.flags, nullptr);
        Sleep(o.ms1);
        P("-> queue a SECOND async Speak while the first is still being synthesized");
        v->Speak(L"Second queued.", SPF_ASYNC, nullptr);
        P("second Speak call returned");
        v->WaitUntilDone(15000);
        P("done");
    }
    else if (o.scenario == L"skip") {
        CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
        if (FAILED(MakeVoice(o, &v, &tok, false))) return 1;
        v->Speak(o.text.c_str(), SPF_ASYNC | o.flags, nullptr);
        Sleep(o.ms1);
        ULONG skipped = 99;
        hr = v->Skip(L"SENTENCE", 1, &skipped);
        P("ISpVoice::Skip(SENTENCE, +1) hr=0x%08lx itemsSkipped=%lu", hr, skipped);
        skipped = 99;
        hr = v->Skip(L"SENTENCE", -1, &skipped);
        P("ISpVoice::Skip(SENTENCE, -1) hr=0x%08lx itemsSkipped=%lu", hr, skipped);
        v->WaitUntilDone(10000);
    }
    else if (o.scenario == L"ratevol") {
        CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
        if (FAILED(MakeVoice(o, &v, &tok, false))) return 1;
        v->Speak(o.text.c_str(), SPF_ASYNC | o.flags, nullptr);
        Sleep(o.ms1);
        P("-> SetRate(5), SetVolume(40)"); v->SetRate(5); v->SetVolume(40);
        Sleep(o.ms2);
        P("-> SetRate(-7)"); v->SetRate(-7);
        Sleep(o.ms2);
        hr = v->WaitUntilDone(15000);
        P("WaitUntilDone hr=0x%08lx", hr);
    }
    else if (o.scenario == L"pause") {
        CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
        if (FAILED(MakeVoice(o, &v, &tok, false))) return 1;
        v->Speak(o.text.c_str(), SPF_ASYNC | o.flags, nullptr);
        Sleep(o.ms1);
        P("-> Pause()"); v->Pause();
        Sleep(2000);
        P("-> Resume()"); v->Resume();
        hr = v->WaitUntilDone(20000);
        P("WaitUntilDone hr=0x%08lx", hr);
    }
    else if (o.scenario == L"multi") {
        CComPtr<ISpVoice> v1, v2; CComPtr<ISpObjectToken> t1, t2;
        if (FAILED(MakeVoice(o, &v1, &t1, false))) return 1;
        if (FAILED(MakeVoice(o, &v2, &t2, false))) return 1;
        v1->Speak(o.text.c_str(), SPF_ASYNC, nullptr);
        v2->Speak(o.text.c_str(), SPF_ASYNC, nullptr);
        v1->WaitUntilDone(15000); v2->WaitUntilDone(15000);
        P("both done");
    }
    else if (o.scenario == L"ui") {
        CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
        if (FAILED(MakeVoice(o, &v, &tok, false))) return 1;
        BOOL f = FALSE;
        hr = tok->IsUISupported(SPDUI_EngineProperties, nullptr, 0, nullptr, &f);
        P("ISpObjectToken::IsUISupported(EngineProperties) hr=0x%08lx supported=%d", hr, f);
        f = FALSE; hr = tok->IsUISupported(L"AddRemoveWord", nullptr, 0, nullptr, &f);
        P("ISpObjectToken::IsUISupported(AddRemoveWord) hr=0x%08lx supported=%d", hr, f);
        f = FALSE; hr = v->IsUISupported(SPDUI_EngineProperties, nullptr, 0, &f);
        P("ISpVoice::IsUISupported(EngineProperties) hr=0x%08lx supported=%d", hr, f);
        double a = NowMs();
        hr = tok->DisplayUI(nullptr, L"Probe Title", SPDUI_EngineProperties, nullptr, 0, nullptr);
        P("ISpObjectToken::DisplayUI(NULL hwnd, \"Probe Title\", EngineProperties) hr=0x%08lx took %.1f ms", hr, NowMs() - a);
        BYTE extra[4] = { 1,2,3,4 };
        CComPtr<IUnknown> unk = (IUnknown*)v;
        a = NowMs();
        hr = tok->DisplayUI((HWND)(INT_PTR)0x1234, nullptr, SPDUI_EngineProperties, extra, 4, unk);
        P("ISpObjectToken::DisplayUI(hwnd=0x1234, NULL title, extra[4], punkObject=voice) hr=0x%08lx took %.1f ms", hr, NowMs() - a);
        a = NowMs();
        hr = v->DisplayUI(nullptr, L"Voice Title", SPDUI_EngineProperties, nullptr, 0);
        P("ISpVoice::DisplayUI(NULL, \"Voice Title\", EngineProperties) hr=0x%08lx took %.1f ms", hr, NowMs() - a);
    }
    else if (o.scenario == L"lifetime") {
        {
            CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
            if (FAILED(MakeVoice(o, &v, &tok, false))) return 1;
            P("voice created+SetVoice; now Speak(sync) a short text"); v->Speak(L"Lifetime test.", 0, nullptr);
            P("releasing voice and token");
        }
        P("scope left (voice released)"); Sleep(500);
    }
    else if (o.scenario == L"getformat") {
        // Ask SAPI what format the voice reports: ISpVoice::GetOutputFormat
        CComPtr<ISpVoice> v; CComPtr<ISpObjectToken> tok;
        if (FAILED(MakeVoice(o, &v, &tok, !o.defaultDevice))) return 1;
        GUID g; WAVEFORMATEX* w = nullptr;
        CComPtr<ISpStreamFormat> sf;
        hr = v->GetOutputStream(&sf);
        if (SUCCEEDED(hr) && sf) hr = sf->GetFormat(&g, &w);
        if (SUCCEEDED(hr) && w) P("output stream format -> tag=%u ch=%u sps=%lu bits=%u", w->wFormatTag, w->nChannels, w->nSamplesPerSec, w->wBitsPerSample);
        else P("GetOutputStream/GetFormat hr=0x%08lx", hr);
        if (w) CoTaskMemFree(w);
    }
    CoUninitialize();
    return 0;
}
