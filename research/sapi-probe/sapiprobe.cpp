// sapiprobe.cpp -- THROWAWAY research probe, NOT project code.
// A raw-COM SAPI 5 TTS engine whose only job is to log everything SAPI passes to it
// (fragments, flags, formats, threads/apartments, action bits, UI calls).  Lives in the
// scratchpad; registered per-user (HKCU) only; removed after the experiments.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <sapi.h>
#include <sapiddk.h>
#include <sperror.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>

// {63816A5F-67E4-4C7A-9FC8-100117F5D386}
static const CLSID CLSID_Probe = { 0x63816a5f, 0x67e4, 0x4c7a, { 0x9f, 0xc8, 0x10, 0x01, 0x17, 0xf5, 0xd3, 0x86 } };

static volatile LONG g_objs = 0, g_nextId = 0;
static HMODULE g_hMod = nullptr;
static LARGE_INTEGER g_qpf, g_t0;
static wchar_t g_logPath[MAX_PATH];
static int g_amp = 500;   // tone amplitude; SAPIPROBE_AMP=0 makes every "speech" chunk silent

static double NowMs() {
    LARGE_INTEGER n; QueryPerformanceCounter(&n);
    return (double)(n.QuadPart - g_t0.QuadPart) * 1000.0 / (double)g_qpf.QuadPart;
}

static const wchar_t* AptName() {
    APTTYPE at; APTTYPEQUALIFIER aq;
    if (FAILED(CoGetApartmentType(&at, &aq))) return L"noCOM";
    switch (at) {
    case APTTYPE_STA: return L"STA";
    case APTTYPE_MTA: return L"MTA";
    case APTTYPE_NA: return L"NA";
    case APTTYPE_MAINSTA: return L"MainSTA";
    default: return L"apt?";
    }
}

static void AppendUtf8(const wchar_t* line) {
    char u8[8000];
    int m = WideCharToMultiByte(CP_UTF8, 0, line, -1, u8, sizeof(u8), nullptr, nullptr);
    if (m <= 1) return;
    HANDLE h = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) { DWORD w; WriteFile(h, u8, m - 1, &w, nullptr); CloseHandle(h); }
}

static void LogV(bool withApt, const wchar_t* fmt, va_list ap) {
    wchar_t body[3000];
    _vsnwprintf_s(body, _countof(body), _TRUNCATE, fmt, ap);
    wchar_t line[3300];
    _snwprintf_s(line, _countof(line), _TRUNCATE, L"[%9.2f ms][pid %lu tid %lu %s] %s\r\n",
                 NowMs(), GetCurrentProcessId(), GetCurrentThreadId(), withApt ? AptName() : L"-", body);
    AppendUtf8(line);
}
static void Log(const wchar_t* fmt, ...) { va_list ap; va_start(ap, fmt); LogV(true, fmt, ap); va_end(ap); }
static void LogRaw(const wchar_t* fmt, ...) { va_list ap; va_start(ap, fmt); LogV(false, fmt, ap); va_end(ap); }

static void GuidStr(REFGUID g, wchar_t* out, int n) { if (StringFromGUID2(g, out, n) == 0) out[0] = 0; }

static void Snip(wchar_t* out, int outN, LPCWSTR p, ULONG len) {
    int j = 0;
    if (p) for (ULONG i = 0; i < len && j < outN - 4; ++i) {
        wchar_t c = p[i];
        out[j++] = (c < 32) ? L'~' : c;
    }
    if (p && len > (ULONG)j && j < outN - 4) { out[j++] = L'.'; out[j++] = L'.'; out[j++] = L'.'; }
    out[j] = 0;
}

static const wchar_t* kActions[] = { L"Speak", L"Silence", L"Pronounce", L"Bookmark", L"SpellOut", L"Section", L"ParseUnknownTag" };

static void DumpWfx(const WAVEFORMATEX* w, wchar_t* out, int n) {
    if (!w) { wcscpy_s(out, n, L"NULL"); return; }
    _snwprintf_s(out, n, _TRUNCATE, L"{tag=%u ch=%u sps=%lu avg=%lu align=%u bits=%u cb=%u}",
                 w->wFormatTag, w->nChannels, w->nSamplesPerSec, w->nAvgBytesPerSec, w->nBlockAlign, w->wBitsPerSample, w->cbSize);
}

static void DumpFrags(const SPVTEXTFRAG* f) {
    int i = 0;
    for (; f; f = f->pNext, ++i) {
        const SPVSTATE& s = f->State;
        wchar_t txt[96]; Snip(txt, _countof(txt), f->pTextStart, f->ulTextLen);
        wchar_t ph[160] = L"NULL";
        if (s.pPhoneIds) { ph[0] = 0; for (int k = 0; k < 24 && s.pPhoneIds[k]; ++k) { wchar_t t[12]; _snwprintf_s(t, 12, _TRUNCATE, L"%u ", (unsigned)s.pPhoneIds[k]); wcscat_s(ph, 160, t); } }
        const wchar_t* an = (s.eAction >= 0 && s.eAction <= 6) ? kActions[s.eAction] : L"?";
        Log(L"  frag[%d] act=%d(%s) lang=0x%04x wRes=%u emph=%ld rateAdj=%ld vol=%lu pitchMid=%ld pitchRange=%ld silenceMs=%lu "
            L"phoneIds=\"%s\" pos=0x%x ctx=(%s|%s|%s) srcOff=%lu len=%lu text=\"%s\"",
            i, (int)s.eAction, an, s.LangID, s.wReserved, s.EmphAdj, s.RateAdj, s.Volume, s.PitchAdj.MiddleAdj, s.PitchAdj.RangeAdj,
            s.SilenceMSecs, ph, (unsigned)s.ePartOfSpeech,
            s.Context.pCategory ? s.Context.pCategory : L"NULL", s.Context.pBefore ? s.Context.pBefore : L"NULL",
            s.Context.pAfter ? s.Context.pAfter : L"NULL", f->ulTextSrcOffset, f->ulTextLen, txt);
    }
}

// ---------------------------------------------------------------------------------------------
class Probe : public ISpTTSEngine, public ISpObjectWithToken, public ISpTokenUI {
public:
    Probe() : m_ref(1), m_id(InterlockedIncrement(&g_nextId)), m_tok(nullptr) {
        InterlockedIncrement(&g_objs);
        Log(L"[inst %ld] CONSTRUCT", m_id);
    }
    ~Probe() {
        Log(L"[inst %ld] DESTRUCT", m_id);
        if (m_tok) m_tok->Release();
        InterlockedDecrement(&g_objs);
    }

    // IUnknown
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, __uuidof(ISpTTSEngine))) *ppv = static_cast<ISpTTSEngine*>(this);
        else if (IsEqualIID(riid, __uuidof(ISpObjectWithToken))) *ppv = static_cast<ISpObjectWithToken*>(this);
        else if (IsEqualIID(riid, __uuidof(ISpTokenUI))) *ppv = static_cast<ISpTokenUI*>(this);
        else {
            wchar_t g[64]; GuidStr(riid, g, 64);
            Log(L"[inst %ld] QueryInterface MISS iid=%s", m_id, g);
            return E_NOINTERFACE;
        }
        AddRef();
        return S_OK;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&m_ref); }
    STDMETHODIMP_(ULONG) Release() override { LONG r = InterlockedDecrement(&m_ref); if (r == 0) delete this; return r; }

    // ISpObjectWithToken
    STDMETHODIMP SetObjectToken(ISpObjectToken* pToken) override {
        LPWSTR id = nullptr;
        if (pToken) pToken->GetId(&id);
        Log(L"[inst %ld] SetObjectToken token=%p id=\"%s\"", m_id, pToken, id ? id : L"?");
        if (id) CoTaskMemFree(id);
        if (pToken) {
            LPWSTR v = nullptr;
            HRESULT hr = pToken->GetStringValue(L"ProbeData", &v);
            Log(L"[inst %ld]   token.GetStringValue(ProbeData) hr=0x%08lx val=\"%s\"", m_id, hr, (SUCCEEDED(hr) && v) ? v : L"");
            if (v) CoTaskMemFree(v);
            ISpDataKey* attr = nullptr;
            hr = pToken->OpenKey(L"Attributes", &attr);
            if (SUCCEEDED(hr) && attr) {
                LPWSTR nm = nullptr; attr->GetStringValue(L"Name", &nm);
                Log(L"[inst %ld]   Attributes\\Name=\"%s\"", m_id, nm ? nm : L"?");
                if (nm) CoTaskMemFree(nm);
                attr->Release();
            }
            pToken->AddRef();
        }
        if (m_tok) m_tok->Release();
        m_tok = pToken;
        return S_OK;
    }
    STDMETHODIMP GetObjectToken(ISpObjectToken** ppToken) override {
        Log(L"[inst %ld] GetObjectToken", m_id);
        if (!ppToken) return E_POINTER;
        *ppToken = m_tok;
        if (m_tok) { m_tok->AddRef(); return S_OK; }
        return S_FALSE;
    }

    // ISpTTSEngine
    STDMETHODIMP GetOutputFormat(const GUID* pTargetFmtId, const WAVEFORMATEX* pTargetWfx, GUID* pOutId, WAVEFORMATEX** ppWfx) override {
        wchar_t g[64] = L"NULL"; if (pTargetFmtId) GuidStr(*pTargetFmtId, g, 64);
        wchar_t w[200]; DumpWfx(pTargetWfx, w, 200);
        Log(L"[inst %ld] GetOutputFormat targetFmtId=%s targetWfx=%s", m_id, g, w);
        if (!pOutId || !ppWfx) return E_POINTER;
        WAVEFORMATEX* x = (WAVEFORMATEX*)CoTaskMemAlloc(sizeof(WAVEFORMATEX));
        if (!x) return E_OUTOFMEMORY;
        x->wFormatTag = WAVE_FORMAT_PCM; x->nChannels = 1; x->nSamplesPerSec = 22050; x->wBitsPerSample = 16;
        x->nBlockAlign = 2; x->nAvgBytesPerSec = 44100; x->cbSize = 0;
        *pOutId = SPDFID_WaveFormatEx; *ppWfx = x;
        return S_OK;
    }

    STDMETHODIMP Speak(DWORD flags, REFGUID fmtId, const WAVEFORMATEX* wfx, const SPVTEXTFRAG* frags, ISpTTSEngineSite* site) override {
        wchar_t g[64]; GuidStr(fmtId, g, 64);
        wchar_t w[200]; DumpWfx(wfx, w, 200);
        ULONGLONG interest = 0; HRESULT hrI = site->GetEventInterest(&interest);
        long rate = 0; USHORT vol = 0; site->GetRate(&rate); site->GetVolume(&vol);
        Log(L"[inst %ld] SPEAK BEGIN dwSpeakFlags=0x%lx fmtId=%s wfx=%s", m_id, flags, g, w);
        Log(L"[inst %ld]   GetEventInterest hr=0x%08lx value=0x%016I64x ; GetRate=%ld GetVolume=%u ; site=%p", m_id, hrI, interest, rate, vol, site);
        DumpFrags(frags);

        m_bytes = 0; m_site = site; m_writes = 0; m_maxWriteMs = 0; m_lastActions = 0;
        const double t0 = NowMs();
        HRESULT hr = S_OK;
        for (const SPVTEXTFRAG* f = frags; f && SUCCEEDED(hr); f = f->pNext) {
            if (Poll()) { Log(L"[inst %ld] ABORT seen before fragment; returning S_OK", m_id); goto done; }
            const SPVSTATE& s = f->State;
            switch (s.eAction) {
            case SPVA_Speak: case SPVA_SpellOut: case SPVA_Pronounce:
                hr = DoText(f); break;
            case SPVA_Silence:
                hr = WriteSilenceMs(s.SilenceMSecs); break;
            case SPVA_Bookmark: {
                wchar_t name[256]; Snip(name, _countof(name), f->pTextStart, f->ulTextLen);
                std_bookmark(f, name);
                break; }
            default:
                Log(L"[inst %ld]   (ignoring action %d)", m_id, (int)s.eAction);
            }
        }
    done:
        Log(L"[inst %ld] SPEAK END hr=0x%08lx bytesWritten=%I64u writes=%d maxWriteMs=%.2f wall=%.2f ms", m_id, hr, m_bytes, m_writes, m_maxWriteMs, NowMs() - t0);
        m_site = nullptr;
        return (hr == SP_AUDIO_STOPPED) ? S_OK : hr;
    }

    // ISpTokenUI
    STDMETHODIMP IsUISupported(LPCWSTR type, void* extra, ULONG cb, IUnknown* punk, BOOL* pf) override {
        Log(L"[inst %ld] ISpTokenUI::IsUISupported type=\"%s\" extra=%p cb=%lu punk=%p", m_id, type ? type : L"NULL", extra, cb, punk);
        if (!pf) return E_POINTER;
        *pf = (type && wcscmp(type, L"EngineProperties") == 0) ? TRUE : FALSE;
        return S_OK;
    }
    STDMETHODIMP DisplayUI(HWND hwnd, LPCWSTR title, LPCWSTR type, void* extra, ULONG cb, ISpObjectToken* tok, IUnknown* punk) override {
        LPWSTR id = nullptr; if (tok) tok->GetId(&id);
        Log(L"[inst %ld] ISpTokenUI::DisplayUI hwnd=%p title=\"%s\" type=\"%s\" extra=%p cb=%lu tok=%p tokId=\"%s\" punk=%p",
            m_id, hwnd, title ? title : L"NULL", type ? type : L"NULL", extra, cb, tok, id ? id : L"NULL", punk);
        if (id) CoTaskMemFree(id);
        wchar_t env[8];
        if (GetEnvironmentVariableW(L"SAPIPROBE_MSGBOX", env, 8)) {
            double a = NowMs();
            MessageBoxTimeoutW_(hwnd);
            Log(L"[inst %ld]   modal wait took %.1f ms (DisplayUI is synchronous)", m_id, NowMs() - a);
        }
        return S_OK;
    }

private:
    static void MessageBoxTimeoutW_(HWND hwnd) {
        // A modal dialog that closes itself after ~1.5 s (undocumented-free way: timer + EndDialog is overkill;
        // just sleep to emulate modality; we only need to prove DisplayUI blocks the caller).
        (void)hwnd; Sleep(1500);
    }

    void std_bookmark(const SPVTEXTFRAG* f, const wchar_t* name) {
        // copy to a heap string, emit event, free right after AddEvents (proves SAPI copies it)
        size_t n = f->ulTextLen;
        wchar_t* copy = (wchar_t*)malloc((n + 1) * sizeof(wchar_t));
        memcpy(copy, f->pTextStart, n * sizeof(wchar_t)); copy[n] = 0;
        SPEVENT ev = {};
        ev.eEventId = SPEI_TTS_BOOKMARK; ev.elParamType = SPET_LPARAM_IS_STRING;
        ev.ullAudioStreamOffset = m_bytes; ev.wParam = _wtol(copy); ev.lParam = (LPARAM)copy;
        HRESULT hr = m_site->AddEvents(&ev, 1);
        memset(copy, 0xDD, n * sizeof(wchar_t)); free(copy);
        Log(L"[inst %ld]   bookmark \"%s\" -> AddEvents hr=0x%08lx at byteOff=%I64u (buffer freed+poisoned right after)", m_id, name, hr, m_bytes);
    }

    // returns true if ABORT; logs any change in the action bits
    bool Poll() {
        DWORD a = m_site->GetActions();
        if (a != m_lastActions) { Log(L"[inst %ld]   GetActions changed: 0x%lx (abort=%d skip=%d rate=%d vol=%d)", m_id, a, !!(a & SPVES_ABORT), !!(a & SPVES_SKIP), !!(a & SPVES_RATE), !!(a & SPVES_VOLUME)); m_lastActions = a; }
        if (a & SPVES_RATE)   { long r = 0; HRESULT h = m_site->GetRate(&r);   Log(L"[inst %ld]   GetRate -> hr=0x%08lx %ld", m_id, h, r); }
        if (a & SPVES_VOLUME) { USHORT v = 0; HRESULT h = m_site->GetVolume(&v); Log(L"[inst %ld]   GetVolume -> hr=0x%08lx %u", m_id, h, v); }
        if (a & SPVES_SKIP)   { SPVSKIPTYPE t = (SPVSKIPTYPE)0; long n = 0; HRESULT h = m_site->GetSkipInfo(&t, &n); HRESULT h2 = m_site->CompleteSkip(0);
                                Log(L"[inst %ld]   GetSkipInfo hr=0x%08lx type=%d n=%ld ; CompleteSkip(0) hr=0x%08lx", m_id, h, (int)t, n, h2); return true; }
        return (a & SPVES_ABORT) != 0;
    }

    HRESULT WriteBlob(const void* p, ULONG cb, bool nullCb = false) {
        double a = NowMs();
        ULONG written = 0xFFFFFFFF;
        HRESULT hr = m_site->Write(p, cb, nullCb ? nullptr : &written);
        double d = NowMs() - a;
        if (d > m_maxWriteMs) m_maxWriteMs = d;
        ++m_writes;
        if (m_writes <= 12 || (m_writes % 25) == 0 || cb > 20000 || nullCb || d > 50.0)
            Log(L"[inst %ld]   Write #%d cb=%lu -> hr=0x%08lx written=%lu took %.2f ms", m_id, m_writes, cb, hr, nullCb ? 0xFFFFFFFFul : written, d);
        if (SUCCEEDED(hr)) m_bytes += cb;
        return hr;
    }

    HRESULT WriteTone(int ms) {
        const int chunkMs = 20, spc = 441; // samples per 20 ms @ 22050
        short buf[spc];
        for (int t = 0; t < ms; t += chunkMs) {
            if (Poll()) return SP_AUDIO_STOPPED; // abort -> treat like stop
            for (int i = 0; i < spc; ++i) buf[i] = (short)(sin((double)(m_phase++) * 6.283185307 * 440.0 / 22050.0) * (double)g_amp);
            HRESULT hr = WriteBlob(buf, sizeof(buf));
            if (hr == SP_AUDIO_STOPPED) { Log(L"[inst %ld]   Write returned SP_AUDIO_STOPPED (success code! SUCCEEDED=%d)", m_id, SUCCEEDED(hr)); return hr; }
            if (FAILED(hr)) return hr;
        }
        return S_OK;
    }
    HRESULT WriteSilenceMs(ULONG ms) {
        const int chunkMs = 20, spc = 441;
        short buf[spc] = {};
        Log(L"[inst %ld]   writing %lu ms of silence", m_id, ms);
        for (ULONG t = 0; t < ms; t += chunkMs) {
            if (Poll()) return SP_AUDIO_STOPPED;
            HRESULT hr = WriteBlob(buf, sizeof(buf));
            if (FAILED(hr) || hr == SP_AUDIO_STOPPED) return hr;
        }
        return S_OK;
    }

    HRESULT DoText(const SPVTEXTFRAG* f) {
        // sentence boundary for the fragment
        { SPEVENT ev = {}; ev.eEventId = SPEI_SENTENCE_BOUNDARY; ev.elParamType = SPET_LPARAM_IS_UNDEFINED;
          ev.ullAudioStreamOffset = m_bytes; ev.lParam = f->ulTextSrcOffset; ev.wParam = f->ulTextLen;
          HRESULT h = m_site->AddEvents(&ev, 1);
          Log(L"[inst %ld]   SENTENCE_BOUNDARY AddEvents hr=0x%08lx (lParam=srcOff %lu, wParam=len %lu)", m_id, h, f->ulTextSrcOffset, f->ulTextLen); }
        // words
        ULONG i = 0;
        const wchar_t* p = f->pTextStart; ULONG n = f->ulTextLen;
        while (i < n) {
            while (i < n && p[i] <= L' ') ++i;
            ULONG st = i;
            while (i < n && p[i] > L' ') ++i;
            if (i == st) break;
            ULONG wl = i - st;
            SPEVENT ev = {}; ev.eEventId = SPEI_WORD_BOUNDARY; ev.elParamType = SPET_LPARAM_IS_UNDEFINED;
            ev.ullAudioStreamOffset = m_bytes; ev.lParam = f->ulTextSrcOffset + st; ev.wParam = wl;
            m_site->AddEvents(&ev, 1);
            // special test words
            if (wl == 8 && wcsncmp(p + st, L"BIGWRITE", 8) == 0) {
                const ULONG cb = 5 * 44100; // 5 seconds of silence in ONE Write
                void* big = calloc(1, cb);
                Log(L"[inst %ld]   BIGWRITE: single Write of %lu bytes (5 s audio)", m_id, cb);
                HRESULT h = WriteBlob(big, cb); free(big);
                if (FAILED(h) || h == SP_AUDIO_STOPPED) return h;
                continue;
            }
            if (wl == 6 && wcsncmp(p + st, L"NULLCB", 6) == 0) {
                short z[441] = {};
                HRESULT h = WriteBlob(z, sizeof(z), true);
                Log(L"[inst %ld]   NULLCB: Write with pcbWritten==NULL hr=0x%08lx", m_id, h);
                continue;
            }
            if (wl == 6 && wcsncmp(p + st, L"FAILHR", 6) == 0) {
                Log(L"[inst %ld]   FAILHR: returning E_FAIL from Speak", m_id);
                return E_FAIL;
            }
            if (wl == 7 && wcsncmp(p + st, L"CRASHAV", 7) == 0) {
                Log(L"[inst %ld]   CRASHAV: raising an access violation inside Speak", m_id);
                *(volatile int*)nullptr = 1;
            }
            if (wl == 8 && wcsncmp(p + st, L"CPPTHROW", 8) == 0) {
                Log(L"[inst %ld]   CPPTHROW: throwing a C++ exception out of Speak", m_id);
                throw 42;
            }
            if (wl == 9 && wcsncmp(p + st, L"POLLBENCH", 9) == 0) {
                const int N = 200000; double a = NowMs(); DWORD x = 0;
                for (int k = 0; k < N; ++k) x |= m_site->GetActions();
                double d = NowMs() - a;
                Log(L"[inst %ld]   POLLBENCH: %d GetActions calls took %.2f ms (%.3f us each) lastbits=0x%lx", m_id, N, d, d * 1000.0 / N, x);
                continue;
            }
            HRESULT h = WriteTone(100);
            if (FAILED(h) || h == SP_AUDIO_STOPPED) return h;
        }
        return S_OK;
    }

    LONG m_ref;
    LONG m_id;
    ISpObjectToken* m_tok;
    ISpTTSEngineSite* m_site = nullptr;
    ULONGLONG m_bytes = 0;
    int m_writes = 0;
    double m_maxWriteMs = 0;
    DWORD m_lastActions = 0;
    ULONGLONG m_phase = 0;
};

// ---------------------------------------------------------------------------------------------
class Factory : public IClassFactory {
public:
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) { *ppv = static_cast<IClassFactory*>(this); return S_OK; }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override { return 2; }
    STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP CreateInstance(IUnknown* outer, REFIID riid, void** ppv) override {
        wchar_t g[64]; GuidStr(riid, g, 64);
        Log(L"Factory::CreateInstance riid=%s outer=%p", g, outer);
        if (outer) return CLASS_E_NOAGGREGATION;
        Probe* p = new Probe();
        HRESULT hr = p->QueryInterface(riid, ppv);
        p->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL) override { return S_OK; }
};
static Factory g_factory;

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hMod = h;
        DisableThreadLibraryCalls(h);
        QueryPerformanceFrequency(&g_qpf); QueryPerformanceCounter(&g_t0);
        if (!GetEnvironmentVariableW(L"SAPIPROBE_LOG", g_logPath, MAX_PATH)) {
            GetTempPathW(MAX_PATH, g_logPath); wcscat_s(g_logPath, L"sapiprobe.log");
        }
        { wchar_t amp[16]; if (GetEnvironmentVariableW(L"SAPIPROBE_AMP", amp, 16)) g_amp = _wtoi(amp); }
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        wchar_t me[MAX_PATH]; GetModuleFileNameW(h, me, MAX_PATH);
        LogRaw(L"DLL_PROCESS_ATTACH exe=%s dll=%s bits=%d", exe, me, (int)(sizeof(void*) * 8));
    }
    return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void** ppv) {
    wchar_t g[64], r[64]; GuidStr(rclsid, g, 64); GuidStr(riid, r, 64);
    Log(L"DllGetClassObject clsid=%s riid=%s", g, r);
    if (!IsEqualCLSID(rclsid, CLSID_Probe)) { *ppv = nullptr; return CLASS_E_CLASSNOTAVAILABLE; }
    return g_factory.QueryInterface(riid, ppv);
}
STDAPI DllCanUnloadNow() { return g_objs == 0 ? S_OK : S_FALSE; }
