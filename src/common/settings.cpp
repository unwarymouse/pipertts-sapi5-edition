#include "settings.h"
#include <algorithm>
#include <cmath>
#include <cwchar>
#include <iterator>
#include "rate_map.h"
#include "synth_tuning.h"

namespace piper_sapi {

namespace {
constexpr wchar_t kSpeechVoicesKey[] = L"Software\\Microsoft\\Speech\\Voices";
constexpr wchar_t kDefaultTokenValue[] = L"DefaultTokenId";
constexpr wchar_t kPiperTokenId[] = L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens\\PiperTTS";

struct RegKey {
    HKEY h = nullptr;
    RegKey() = default;
    RegKey(const RegKey&) = delete;
    RegKey& operator=(const RegKey&) = delete;
    ~RegKey() { if (h) RegCloseKey(h); }
};

std::optional<std::wstring> read_sz(HKEY key, const wchar_t* name) {
    for (int attempt = 0; attempt < 3; ++attempt) {   // the value may grow between the size query and the read
        DWORD bytes = 0;
        if (RegGetValueW(key, nullptr, name, RRF_RT_REG_SZ, nullptr, nullptr, &bytes) != ERROR_SUCCESS) return std::nullopt;
        std::wstring s(bytes / sizeof(wchar_t) + 1, L'\0');
        DWORD size = static_cast<DWORD>(s.size() * sizeof(wchar_t));
        const LSTATUS st = RegGetValueW(key, nullptr, name, RRF_RT_REG_SZ, nullptr, s.data(), &size);
        if (st == ERROR_MORE_DATA) continue;
        if (st != ERROR_SUCCESS) return std::nullopt;
        s.resize(size / sizeof(wchar_t));
        while (!s.empty() && s.back() == L'\0') s.pop_back();
        return s;
    }
    return std::nullopt;
}

std::optional<DWORD> read_dword(HKEY key, const wchar_t* name) {
    DWORD value = 0, size = sizeof(value);
    if (RegGetValueW(key, nullptr, name, RRF_RT_REG_DWORD, nullptr, &value, &size) != ERROR_SUCCESS) return std::nullopt;
    return value;
}

bool write_sz(HKEY key, const wchar_t* name, const std::wstring& value) {
    return RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                          static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool write_dword(HKEY key, const wchar_t* name, DWORD value) {
    return RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value)) == ERROR_SUCCESS;
}

std::optional<float> parse_float(const std::wstring& text) {   // empty, unparsable, NaN or infinite: nullopt
    if (text.empty()) return std::nullopt;
    wchar_t* end = nullptr;
    const float v = std::wcstof(text.c_str(), &end);
    if (end == text.c_str() || !std::isfinite(v)) return std::nullopt;
    return v;
}

std::wstring format_float(const std::optional<float>& v) {
    if (!v) return {};
    wchar_t buf[32];
    std::swprintf(buf, std::size(buf), L"%.4g", static_cast<double>(*v));
    return buf;
}
} // namespace

UserSettings load_user_settings(const wchar_t* subkey, HKEY root) {
    UserSettings s;
    RegKey key;
    if (!subkey || RegOpenKeyExW(root, subkey, 0, KEY_QUERY_VALUE, &key.h) != ERROR_SUCCESS) return s;
    if (auto v = read_sz(key.h, L"ActiveVoice")) s.active_voice = *v;
    if (auto v = read_dword(key.h, L"SpeakerId")) s.speaker_id = std::max(0, static_cast<int>(*v));
    // SpeedStep (DWORD bit pattern of the int) is ours; Speed is the -10..10 value of 1.7.1 and older, which save
    // writes beside it. A Speed that is not the one saved with SpeedStep was set by an older version after a
    // rollback, so it is the newer of the two and wins.
    const auto step = read_dword(key.h, L"SpeedStep");
    const auto old = read_dword(key.h, L"Speed");
    if (step && (!old || legacy_rate_from_speed(static_cast<int>(*step)) == static_cast<int>(*old)))
        s.speed = clamp_speed(static_cast<int>(*step));
    else if (old)
        s.speed = speed_from_legacy_rate(static_cast<int>(*old));
    if (auto v = read_sz(key.h, L"NoiseScale")) s.noise_scale = parse_float(*v);
    if (auto v = read_sz(key.h, L"NoiseW")) s.noise_w = parse_float(*v);
    if (auto v = read_dword(key.h, L"SentencePauseMs")) s.sentence_pause_ms = std::clamp(static_cast<int>(*v), 0, 5000);
    if (auto v = read_dword(key.h, L"Debug")) s.debug = *v != 0;
    if (auto v = read_dword(key.h, L"VolumeBoost")) s.volume_boost = std::clamp(static_cast<int>(*v), 0, 200);
    if (auto v = read_dword(key.h, L"Threads")) s.threads = *v <= kMaxSynthThreads ? static_cast<int>(*v) : 0;
    if (auto v = read_dword(key.h, L"QuickStart")) s.quick_start = *v != 0;
    return s;
}

bool save_user_settings(const UserSettings& s, const wchar_t* subkey, HKEY root) {
    RegKey key;
    if (!subkey || RegCreateKeyExW(root, subkey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &key.h, nullptr) != ERROR_SUCCESS)
        return false;
    return write_sz(key.h, L"ActiveVoice", s.active_voice)
        && write_dword(key.h, L"SpeakerId", static_cast<DWORD>(s.speaker_id))
        && write_dword(key.h, L"SpeedStep", static_cast<DWORD>(s.speed))
        && write_dword(key.h, L"Speed", static_cast<DWORD>(legacy_rate_from_speed(s.speed)))   // for a rollback to 1.7.1
        && write_sz(key.h, L"NoiseScale", format_float(s.noise_scale))
        && write_sz(key.h, L"NoiseW", format_float(s.noise_w))
        && write_dword(key.h, L"SentencePauseMs", static_cast<DWORD>(s.sentence_pause_ms))
        && write_dword(key.h, L"Debug", s.debug ? 1u : 0u)
        && write_dword(key.h, L"VolumeBoost", static_cast<DWORD>(s.volume_boost));
}

bool delete_user_settings(const wchar_t* subkey, HKEY root) {
    if (!subkey || !*subkey) return false;   // RegDeleteTreeW with no subkey would empty the whole root
    const LSTATUS st = RegDeleteTreeW(root, subkey);
    return st == ERROR_SUCCESS || st == ERROR_FILE_NOT_FOUND;
}

std::optional<MachineSettings> load_machine_settings(HKEY root, const wchar_t* token_subkey) {
    RegKey key;
    if (!token_subkey || RegOpenKeyExW(root, token_subkey, 0, KEY_READ | KEY_WOW64_64KEY, &key.h) != ERROR_SUCCESS)
        return std::nullopt;
    auto install_dir = read_sz(key.h, L"InstallDir");
    if (!install_dir || install_dir->empty()) return std::nullopt;
    MachineSettings m;
    m.install_dir = std::move(*install_dir);
    m.voices_dir = read_sz(key.h, L"VoicesDir").value_or(L"");
    m.default_voice = read_sz(key.h, L"DefaultVoice").value_or(L"");
    if (m.default_voice.empty()) m.default_voice = kDefaultVoiceId;   // the engine falls back the same way
    return m;
}

bool default_voice_is_piper() {
    RegKey key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kSpeechVoicesKey, 0, KEY_QUERY_VALUE, &key.h) != ERROR_SUCCESS) return false;
    const auto id = read_sz(key.h, kDefaultTokenValue);
    return id && CompareStringOrdinal(id->c_str(), -1, kPiperTokenId, -1, TRUE) == CSTR_EQUAL;
}

bool set_default_voice_to_piper(bool enable) {
    if (enable) {
        RegKey key;
        if (RegCreateKeyExW(HKEY_CURRENT_USER, kSpeechVoicesKey, 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &key.h, nullptr) != ERROR_SUCCESS)
            return false;
        return write_sz(key.h, kDefaultTokenValue, kPiperTokenId);
    }
    if (!default_voice_is_piper()) return true;   // another voice (or none) is the default: leave it alone
    const LSTATUS st = RegDeleteKeyValueW(HKEY_CURRENT_USER, kSpeechVoicesKey, kDefaultTokenValue);
    return st == ERROR_SUCCESS || st == ERROR_FILE_NOT_FOUND;
}

} // namespace piper_sapi
