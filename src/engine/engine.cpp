#include "engine.h"
#include <cstdint>
#include <memory>
#include <utility>
#include "paths.h"

namespace piper_sapi::engine {

std::atomic<long> g_object_count{0};
HMODULE g_module = nullptr;

namespace {
struct CoTaskMemFreer { void operator()(void* p) const noexcept { CoTaskMemFree(p); } };

// The token's string value `name`; empty when there is no token or the value is missing.
std::wstring token_string(ISpObjectToken* token, const wchar_t* name) {
    if (!token) return {};
    LPWSTR raw = nullptr;
    const HRESULT hr = token->GetStringValue(name, &raw);
    const std::unique_ptr<wchar_t, CoTaskMemFreer> owned(raw);
    return SUCCEEDED(hr) && raw ? std::wstring(raw) : std::wstring();
}
} // namespace

std::wstring dll_directory() { return module_directory(g_module); }

TokenPaths read_token_paths(ISpObjectToken* token) {
    TokenPaths out;
    out.install_dir = token_string(token, L"InstallDir");
    out.voices_dir = token_string(token, L"VoicesDir");
    out.default_voice = token_string(token, L"DefaultVoice");
    if (out.install_dir.empty()) out.install_dir = parent_directory(parent_directory(dll_directory()));
    if (out.voices_dir.empty()) out.voices_dir = join_path(L"C:\\ProgramData\\Piper TTS", L"voices");
    if (out.default_voice.empty()) out.default_voice = kDefaultVoiceId;
    return out;
}

CPiperEngine::CPiperEngine() { ++g_object_count; }   // nothing else: SAPI also creates instances just for the UI calls

CPiperEngine::~CPiperEngine() {
    if (token_) token_->Release();
    --g_object_count;
}

STDMETHODIMP CPiperEngine::QueryInterface(REFIID riid, void** ppv) {
    try {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == __uuidof(IUnknown) || riid == __uuidof(ISpTTSEngine)) *ppv = static_cast<ISpTTSEngine*>(this);
        else if (riid == __uuidof(ISpObjectWithToken)) *ppv = static_cast<ISpObjectWithToken*>(this);
        else if (riid == __uuidof(ISpTokenUI)) *ppv = static_cast<ISpTokenUI*>(this);
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    } catch (...) { return E_FAIL; }
}

STDMETHODIMP_(ULONG) CPiperEngine::AddRef() { return static_cast<ULONG>(++ref_); }

STDMETHODIMP_(ULONG) CPiperEngine::Release() {
    const long left = --ref_;
    if (left == 0) delete this;
    return static_cast<ULONG>(left);
}

// Runs on the client's thread inside its SetVoice: three registry values through the token, no file I/O, no host.
STDMETHODIMP CPiperEngine::SetObjectToken(ISpObjectToken* token) {
    try {
        if (!token) return E_INVALIDARG;
        TokenPaths read = read_token_paths(token);   // before taking the lock, so a throw leaves the state untouched
        ISpObjectToken* old = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            token->AddRef();
            old = token_;
            token_ = token;
            paths_ = std::move(read);
        }
        if (old) old->Release();
        return S_OK;
    } catch (...) { return E_FAIL; }
}

STDMETHODIMP CPiperEngine::GetObjectToken(ISpObjectToken** token) {
    try {
        if (!token) return E_POINTER;
        *token = nullptr;
        std::lock_guard<std::mutex> lock(mutex_);
        *token = token_;
        if (!token_) return S_FALSE;
        token_->AddRef();
        return S_OK;
    } catch (...) { return E_FAIL; }
}

TokenPaths CPiperEngine::paths() {
    std::lock_guard<std::mutex> lock(mutex_);
    return paths_;
}

// Always 16-bit mono PCM at 22050 Hz; SAPI converts to the device format. Touches no state (it can run while Speak does).
STDMETHODIMP CPiperEngine::GetOutputFormat(const GUID*, const WAVEFORMATEX*, GUID* out_id, WAVEFORMATEX** out_wfx) {
    try {
        if (!out_id || !out_wfx) return E_POINTER;
        *out_wfx = nullptr;
        *out_id = SPDFID_WaveFormatEx;
        auto* w = static_cast<WAVEFORMATEX*>(CoTaskMemAlloc(sizeof(WAVEFORMATEX)));
        if (!w) return E_OUTOFMEMORY;
        w->wFormatTag = WAVE_FORMAT_PCM; w->nChannels = 1; w->nSamplesPerSec = 22050; w->wBitsPerSample = 16;
        w->nBlockAlign = 2; w->nAvgBytesPerSec = 44100; w->cbSize = 0;
        *out_wfx = w;
        return S_OK;
    } catch (...) { return E_FAIL; }
}

STDMETHODIMP CPiperEngine::IsUISupported(LPCWSTR type, void*, ULONG, IUnknown*, BOOL* supported) {
    try {
        if (!supported) return E_POINTER;
        *supported = (type && wcscmp(type, SPDUI_EngineProperties) == 0) ? TRUE : FALSE;
        return S_OK;
    } catch (...) { return E_FAIL; }
}

// SAPI calls this on a fresh instance without SetObjectToken, so everything comes from `token` (which may be NULL).
STDMETHODIMP CPiperEngine::DisplayUI(HWND parent, LPCWSTR, LPCWSTR type, void*, ULONG, ISpObjectToken* token, IUnknown*) {
    try {
        if (!type || wcscmp(type, SPDUI_EngineProperties) != 0) return E_INVALIDARG;
        const TokenPaths p = read_token_paths(token);
        return run_settings_ui(parent, p.install_dir);
    } catch (...) { return E_FAIL; }
}

// Starts <install>\bin\PiperVoiceSettings.exe --parent <hwnd> and blocks, pumping messages, until it exits.
// The parent window is disabled meanwhile, as a modal dialog would do. S_OK also when the window was cancelled.
HRESULT run_settings_ui(HWND parent, const std::wstring& install_dir) {
    try {
        const std::wstring exe = join_path(join_path(install_dir, L"bin"), L"PiperVoiceSettings.exe");
        if (!file_exists(exe)) { MessageBoxW(parent, L"Piper TTS Voice Settings was not found. Please reinstall Piper TTS.", L"Piper TTS", MB_OK | MB_ICONERROR); return S_OK; }
        std::wstring cmd = L"\"" + exe + L"\" --parent " + std::to_wstring(reinterpret_cast<uintptr_t>(parent));
        STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            MessageBoxW(parent, L"Piper TTS Voice Settings could not be started.", L"Piper TTS", MB_OK | MB_ICONERROR); return S_OK;
        }
        AllowSetForegroundWindow(pi.dwProcessId);
        const bool disable = parent && IsWindow(parent) && IsWindowEnabled(parent);
        if (disable) EnableWindow(parent, FALSE);
        for (;;) {
            const DWORD r = MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_ALLINPUT);
            if (r == WAIT_OBJECT_0 || r == WAIT_FAILED) break;
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        }
        if (disable) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return S_OK;
    } catch (...) { return E_FAIL; }
}

} // namespace piper_sapi::engine
