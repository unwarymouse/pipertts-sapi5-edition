#include "engine.h"
#include "class_factory.h"
#include "version.h"
#include <new>
#include <olectl.h>
using namespace piper_sapi::engine;

static const CLSID kEngineClsid = {0xD845E8A9, 0x1AB1, 0x43D1, {0x91, 0x1B, 0x81, 0xB8, 0x1F, 0x7B, 0xCD, 0x0F}};

// REG_SZ value under `key`; name nullptr = the key's default value.
static bool set_string(HKEY key, const wchar_t* name, const wchar_t* value) {
    return RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value),
                          static_cast<DWORD>((wcslen(value) + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_module = inst; DisableThreadLibraryCalls(inst); }
    return TRUE;
}

STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void** ppv) {
    try {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (clsid != kEngineClsid) return CLASS_E_CLASSNOTAVAILABLE;
        auto* f = new (std::nothrow) ClassFactory();
        if (!f) return E_OUTOFMEMORY;
        const HRESULT hr = f->QueryInterface(riid, ppv);
        f->Release();
        return hr;
    } catch (...) { return E_FAIL; }
}

STDAPI DllCanUnloadNow() { return g_object_count.load() == 0 ? S_OK : S_FALSE; }

// Writes only the CLSID keys; the voice token is the installer's (or register-dev's) job. HKEY_CLASSES_ROOT lands in
// the registry view of the regsvr32 that loaded us, so the x86 DLL registers under WOW6432Node by itself.
STDAPI DllRegisterServer() {
    try {
        wchar_t path[MAX_PATH * 2];
        const DWORD n = GetModuleFileNameW(g_module, path, MAX_PATH * 2);
        if (n == 0 || n >= MAX_PATH * 2) return SELFREG_E_CLASS;
        const std::wstring key = std::wstring(L"CLSID\\") + PIPER_SAPI_ENGINE_CLSID_STRING;
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_CLASSES_ROOT, key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS) return SELFREG_E_CLASS;
        HKEY ips = nullptr;
        const bool ok = set_string(k, nullptr, L"Piper TTS Engine")
            && RegCreateKeyExW(k, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &ips, nullptr) == ERROR_SUCCESS
            && set_string(ips, nullptr, path)
            && set_string(ips, L"ThreadingModel", L"Both");
        if (ips) RegCloseKey(ips);
        RegCloseKey(k);
        return ok ? S_OK : SELFREG_E_CLASS;
    } catch (...) { return SELFREG_E_CLASS; }
}

STDAPI DllUnregisterServer() {
    try {
        const std::wstring key = std::wstring(L"CLSID\\") + PIPER_SAPI_ENGINE_CLSID_STRING;
        const LSTATUS st = RegDeleteTreeW(HKEY_CLASSES_ROOT, key.c_str());
        return (st == ERROR_SUCCESS || st == ERROR_FILE_NOT_FOUND) ? S_OK : SELFREG_E_CLASS;
    } catch (...) { return SELFREG_E_CLASS; }
}
