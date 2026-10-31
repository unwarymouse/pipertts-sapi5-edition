#pragma once
#include <windows.h>
#include <sapi.h>
#include <sapiddk.h>
#include <atomic>
#include <mutex>
#include <string>
#include "bias.h"
#include "host_client.h"
#include "lexicon.h"
#include "settings.h"

namespace piper_sapi::engine {

extern std::atomic<long> g_object_count;       // live engine objects + class factories, for DllCanUnloadNow
extern HMODULE g_module;                        // set in DllMain

struct TokenPaths { std::wstring install_dir, voices_dir, default_voice; };
// InstallDir / VoicesDir / DefaultVoice from the token (NULL allowed). Each value the token lacks (or holds empty)
// falls back on its own: the DLL's grandparent folder (bin\x64\PiperSapi.dll -> install dir), Piper TTS\voices in the
// ProgramData known folder (program_data_dir()), and kDefaultVoiceId.
TokenPaths read_token_paths(ISpObjectToken* token);
std::wstring dll_directory();

class CPiperEngine final : public ISpTTSEngine, public ISpObjectWithToken, public ISpTokenUI {
public:
    CPiperEngine();
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;
    STDMETHODIMP SetObjectToken(ISpObjectToken* token) override;
    STDMETHODIMP GetObjectToken(ISpObjectToken** token) override;
    STDMETHODIMP Speak(DWORD flags, REFGUID format_id, const WAVEFORMATEX* wfx, const SPVTEXTFRAG* frags, ISpTTSEngineSite* site) override;
    STDMETHODIMP GetOutputFormat(const GUID* target_id, const WAVEFORMATEX* target_wfx, GUID* out_id, WAVEFORMATEX** out_wfx) override;
    STDMETHODIMP IsUISupported(LPCWSTR type, void* extra, ULONG extra_size, IUnknown* obj, BOOL* supported) override;
    STDMETHODIMP DisplayUI(HWND parent, LPCWSTR title, LPCWSTR type, void* extra, ULONG extra_size, ISpObjectToken* token, IUnknown* obj) override;

    // Used by Speak. paths() copies under mutex_; client_, client_voice_, lexicon_ and bias_ are Speak's alone.
    TokenPaths paths();
    HostClient& client() { return client_; }
    std::wstring& client_voice() { return client_voice_; }
    LexiconCache& lexicon() { return lexicon_; }
    BiasCache& bias() { return bias_; }
private:
    ~CPiperEngine();
    std::atomic<long> ref_{1};
    std::mutex mutex_;
    ISpObjectToken* token_ = nullptr;
    TokenPaths paths_;
    HostClient client_;              // only Speak touches it (SAPI serializes Speak per instance)
    std::wstring client_voice_;      // the voice client_ is connected to
    LexiconCache lexicon_;           // the speech text rules (spec 3.4a), re-read when the file changes; Speak's alone
    BiasCache bias_;                 // the normalization bias the rules name (<install>\bias, Common under the field), the same way
};

HRESULT run_settings_ui(HWND parent, const std::wstring& install_dir);

} // namespace piper_sapi::engine
