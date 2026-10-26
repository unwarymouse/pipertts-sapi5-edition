// The installed voices: what the settings window lists, adds and removes (spec 3.3).
#include "voices_model.h"
#include <windows.h>
#include <algorithm>
#include <cwchar>
#include <filesystem>
#include <iterator>
#include <set>
#include <system_error>
#include "paths.h"
#include "utf.h"

namespace piper_sapi::settings {

namespace {
namespace fs = std::filesystem;

bool iequals(std::wstring_view a, std::wstring_view b) {
    return CompareStringOrdinal(a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), TRUE) == CSTR_EQUAL;
}

std::wstring ascii_lower(std::wstring s) {
    for (wchar_t& c : s)
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    return s;
}

BOOL CALLBACK collect_locale(LPWSTR name, DWORD, LPARAM param) {
    reinterpret_cast<std::set<std::wstring>*>(param)->insert(ascii_lower(name));
    return TRUE;
}

// Every locale name Windows knows, lower case. GetLocaleInfoEx answers any well-formed tag ("Unknown Locale (xx-YY)"),
// so this list is what tells a real language from an unknown code.
const std::set<std::wstring>& known_locales() {
    static const std::set<std::wstring> names = [] {
        std::set<std::wstring> out;
        EnumSystemLocalesEx(collect_locale, LOCALE_ALL, reinterpret_cast<LPARAM>(&out), nullptr);
        return out;
    }();
    return names;
}

// "Access is denied. (error 5)"
std::wstring win32_message(DWORD code) {
    wchar_t* text = nullptr;
    const DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                                   nullptr, code, 0, reinterpret_cast<wchar_t*>(&text), 0, nullptr);
    std::wstring message = n && text ? std::wstring(text, n) : std::wstring();
    LocalFree(text);
    while (!message.empty() && (message.back() == L'\n' || message.back() == L'\r' || message.back() == L' ')) message.pop_back();
    return (message.empty() ? L"" : message + L" ") + L"(error " + std::to_wstring(code) + L")";
}

int compare_text(const std::wstring& a, const std::wstring& b) {
    return CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE, a.c_str(), -1, b.c_str(), -1, nullptr, nullptr, 0);
}

// The parts of a Piper id: "en_GB-northern_english_male-medium" -> "en_GB" and "medium".
std::wstring id_prefix(const std::wstring& id) { return id.substr(0, id.find(L'-')); }
std::wstring id_suffix(const std::wstring& id) {
    const size_t dash = id.rfind(L'-');
    return dash == std::wstring::npos ? std::wstring() : id.substr(dash + 1);
}
} // namespace

std::vector<InstalledVoice> scan_voices(const std::wstring& voices_dir) {
    std::vector<InstalledVoice> voices;
    std::error_code ec;
    for (fs::directory_iterator it(fs::path(voices_dir), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code entry_ec;
        if (!it->is_regular_file(entry_ec) || !iequals(it->path().extension().native(), L".onnx")) continue;
        InstalledVoice v;
        v.id = it->path().stem().native();
        v.onnx_path = it->path().native();
        v.config_path = v.onnx_path + L".json";
        std::string error;
        if (!load_voice_config(v.config_path, v.config, error)) continue;   // a model without a readable config is no voice
        v.size_bytes = it->file_size(entry_ec);
        if (entry_ec) v.size_bytes = 0;
        const std::wstring card = join_path(voices_dir, v.id + L".MODEL_CARD");
        if (file_exists(card)) v.model_card_path = card;
        v.display_name = pretty_voice_name(v.id);
        v.language_label = language_label(!v.config.language_code.empty() ? v.config.language_code : to_utf8(id_prefix(v.id)));
        v.quality_label = quality_label(!v.config.quality.empty() ? v.config.quality : to_utf8(id_suffix(v.id)));
        voices.push_back(std::move(v));
    }
    if (voices.size() == 1 && voices.front().model_card_path.empty()) {   // a folder holding one voice may name its card plainly
        const std::wstring card = join_path(voices_dir, L"MODEL_CARD");
        if (file_exists(card)) voices.front().model_card_path = card;
    }
    std::sort(voices.begin(), voices.end(), [](const InstalledVoice& a, const InstalledVoice& b) {
        if (const int c = compare_text(a.language_label, b.language_label); c != CSTR_EQUAL) return c == CSTR_LESS_THAN;
        if (const int c = compare_text(a.display_name, b.display_name); c != CSTR_EQUAL) return c == CSTR_LESS_THAN;
        return a.id < b.id;
    });
    return voices;
}

std::wstring pretty_voice_name(const std::wstring& id) {
    const size_t first = id.find(L'-'), last = id.rfind(L'-');
    if (first == std::wstring::npos || first == last || last == first + 1) return id;
    std::wstring name = id.substr(first + 1, last - first - 1);
    std::replace(name.begin(), name.end(), L'_', L' ');
    bool word_start = true;
    for (wchar_t& c : name) {
        if (c == L' ') { word_start = true; continue; }
        if (word_start) CharUpperBuffW(&c, 1);
        word_start = false;
    }
    return name;
}

std::wstring language_label(const std::string& code) {
    const std::wstring raw = to_utf16(code);
    std::wstring tag = raw;
    std::replace(tag.begin(), tag.end(), L'_', L'-');
    if (tag.empty() || !known_locales().count(ascii_lower(tag))) return raw;
    const int size = GetLocaleInfoEx(tag.c_str(), LOCALE_SLOCALIZEDDISPLAYNAME, nullptr, 0);
    if (size <= 1) return raw;
    std::wstring label(static_cast<size_t>(size), L'\0');
    if (GetLocaleInfoEx(tag.c_str(), LOCALE_SLOCALIZEDDISPLAYNAME, label.data(), size) <= 1) return raw;
    label.resize(static_cast<size_t>(size - 1));
    return iequals(label, raw) || iequals(label, tag) ? raw : label;
}

std::wstring quality_label(const std::string& quality) {
    if (quality == "x_low") return L"Very low";
    if (quality == "low") return L"Low";
    if (quality == "medium") return L"Medium";
    if (quality == "high") return L"High";
    return to_utf16(quality);
}

// Decimal units, as the Piper voice catalogue shows sizes: 63,201,294 bytes is "63.2 MB".
std::wstring format_size(uint64_t bytes) {
    wchar_t text[48];
    const double b = static_cast<double>(bytes);
    if (bytes < 1024) std::swprintf(text, std::size(text), L"%llu bytes", static_cast<unsigned long long>(bytes));
    else if (bytes < 1'000'000) std::swprintf(text, std::size(text), L"%.0f KB", b / 1e3);
    else if (bytes < 1'000'000'000) std::swprintf(text, std::size(text), L"%.1f MB", b / 1e6);
    else std::swprintf(text, std::size(text), L"%.1f GB", b / 1e9);
    return text;
}

AddResult add_voice_from_file(const std::wstring& onnx_path, const std::wstring& voices_dir, std::wstring& new_id, std::wstring& error) {
    const fs::path source(onnx_path);
    const std::wstring stem = source.stem().native();
    const std::wstring source_dir = source.parent_path().native();
    const std::wstring config_path = onnx_path + L".json";
    if (!file_exists(config_path)) {
        error = L"The .onnx.json file was not found beside the model.";
        return AddResult::NoConfig;
    }
    VoiceConfig config;
    std::string config_error;
    if (!load_voice_config(config_path, config, config_error)) {
        error = L"The voice's .onnx.json file could not be read: " + to_utf16(config_error);
        return AddResult::NoConfig;
    }
    if (!phoneme_type_supported(config.phoneme_type)) {
        error = L"That voice needs a phonemizer Piper TTS does not include (phoneme type: " + to_utf16(config.phoneme_type) + L").";
        return AddResult::Unsupported;
    }
    const std::wstring target = join_path(voices_dir, stem + L".onnx");
    if (file_exists(target)) {
        error = L"A voice called " + stem + L" is already installed.";
        return AddResult::Exists;
    }
    ensure_directory(voices_dir);
    std::wstring card = join_path(source_dir, stem + L".MODEL_CARD");
    if (!file_exists(card)) card = join_path(source_dir, L"MODEL_CARD");
    struct Copy { std::wstring from, to; };
    std::vector<Copy> copies{{config_path, target + L".json"}};
    if (file_exists(card)) copies.push_back({card, join_path(voices_dir, stem + L".MODEL_CARD")});
    copies.push_back({onnx_path, target});   // the model last: the voice is listed only once its config is in place
    std::vector<std::wstring> copied;
    for (const Copy& c : copies) {
        if (!CopyFileW(c.from.c_str(), c.to.c_str(), FALSE)) {
            const DWORD code = GetLastError();
            for (const std::wstring& path : copied) DeleteFileW(path.c_str());
            error = L"Copying " + fs::path(c.from).filename().native() + L" failed: " + win32_message(code);
            return AddResult::CopyFailed;
        }
        copied.push_back(c.to);
    }
    new_id = stem;
    return AddResult::Ok;
}

bool remove_voice(const std::wstring& voices_dir, const std::wstring& id, std::wstring& error) {
    if (id.empty() || id.find_first_of(L"\\/:") != std::wstring::npos) {
        error = L"Not a voice name: " + id;
        return false;
    }
    // The model first: when it is locked nothing else is touched, and the voice stays whole.
    for (const wchar_t* suffix : {L".onnx", L".onnx.json", L".MODEL_CARD"}) {
        const std::wstring path = join_path(voices_dir, id + suffix);
        if (DeleteFileW(path.c_str())) continue;
        const DWORD code = GetLastError();
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) continue;
        error = L"Deleting " + id + suffix + L" failed: " + win32_message(code);
        return false;
    }
    return true;
}

} // namespace piper_sapi::settings
