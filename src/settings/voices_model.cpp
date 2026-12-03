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

// Takes FILE_ATTRIBUTE_READONLY off `path`; true when it was set and is now gone.
bool clear_read_only(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_READONLY)) return false;
    return SetFileAttributesW(path.c_str(), attributes & ~static_cast<DWORD>(FILE_ATTRIBUTE_READONLY)) != FALSE;
}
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
        clear_read_only(c.to);   // CopyFileW copies the attribute: Remove voice could not delete a read-only copy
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
        DWORD code = GetLastError();
        // A read-only file is deleted all the same (Add voice files used to copy the attribute along).
        if (code == ERROR_ACCESS_DENIED && clear_read_only(path)) {
            if (DeleteFileW(path.c_str())) continue;
            code = GetLastError();
        }
        if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND) continue;
        error = L"Deleting " + id + suffix + L" failed: " + win32_message(code);
        return false;
    }
    return true;
}

namespace {
// tar's stderr as text: UTF-8 when it is valid UTF-8, else the ANSI code page.
std::wstring decode_output(const std::string& bytes) {
    if (bytes.empty()) return {};
    const int size = static_cast<int>(std::min<size_t>(bytes.size(), 1 << 16));
    for (const UINT page : {static_cast<UINT>(CP_UTF8), static_cast<UINT>(CP_ACP)}) {
        const DWORD flags = page == CP_UTF8 ? MB_ERR_INVALID_CHARS : 0;
        const int n = MultiByteToWideChar(page, flags, bytes.data(), size, nullptr, 0);
        if (n <= 0) continue;
        std::wstring text(static_cast<size_t>(n), L'\0');
        MultiByteToWideChar(page, flags, bytes.data(), size, text.data(), n);
        return text;
    }
    return {};
}

// The first line of `text` that holds more than whitespace, trimmed; empty when there is none.
std::wstring first_line(const std::wstring& text) {
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find_first_of(L"\r\n", start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = text.substr(start, end - start);
        const size_t first = line.find_first_not_of(L" \t");
        if (first != std::wstring::npos) {
            line = line.substr(first, line.find_last_not_of(L" \t") - first + 1);
            return line;
        }
        start = end + 1;
    }
    return {};
}

std::string read_file_bytes(const std::wstring& path) {
    std::string bytes;
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return bytes;
    char buffer[4096];
    DWORD got = 0;
    while (bytes.size() < (1u << 16) && ReadFile(file, buffer, sizeof buffer, &got, nullptr) && got > 0) bytes.append(buffer, got);
    CloseHandle(file);
    return bytes;
}

// The unpack folder and tar's stderr file go on every path out.
// Clears read-only, hidden and system from `root` and everything below it (links and junctions are left alone and not
// followed): bsdtar gives a folder stored with mode 0555 the read-only attribute, which can make deleting it fail.
void make_deletable(const fs::path& root) {
    constexpr DWORD kStrip = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
    const auto clear = [](const fs::path& path) {
        const DWORD attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT) || !(attributes & kStrip)) return;
        SetFileAttributesW(path.c_str(), attributes & ~kStrip);
    };
    clear(root);
    std::error_code ec;
    for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec))
        clear(it->path());
}

struct UnpackPlace {
    fs::path folder, log;
    ~UnpackPlace() {
        std::error_code ec;
        if (!folder.empty()) {
            make_deletable(folder);
            fs::remove_all(folder, ec);
        }
        if (!log.empty()) fs::remove(log, ec);
    }
};

// Runs `tar.exe -x -f -` with `place.folder` as its current directory, the zip on its stdin and its stdout and stderr
// in `place.log`. No path stands in tar's argv: bsdtar converts its arguments through the ANSI code page, so a zip (or
// a %TEMP%) whose path holds other characters could not be opened (probed with bsdtar 3.5.2). Only the zip and the log
// are inherited (PROC_THREAD_ATTRIBUTE_HANDLE_LIST), never another inheritable handle of this process. Empty when it
// unpacked, else the reason.
std::wstring run_tar(const std::wstring& tar, const std::wstring& zip_path, const UnpackPlace& place, const ProcessWait& wait) {
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    const HANDLE zip = CreateFileW(zip_path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, &inherit, OPEN_EXISTING,
                                   FILE_ATTRIBUTE_NORMAL, nullptr);
    if (zip == INVALID_HANDLE_VALUE) return win32_message(GetLastError());
    const HANDLE log = CreateFileW(place.log.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &inherit,
                                   CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (log == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        CloseHandle(zip);
        return L"its error output could not be captured: " + win32_message(code);
    }
    HANDLE inherited[2] = {zip, log};
    SIZE_T list_size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &list_size);
    std::vector<unsigned char> list_memory(list_size);
    auto* list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list_memory.data());
    const bool initialized = list_size && InitializeProcThreadAttributeList(list, 1, 0, &list_size);
    const bool listed = initialized && UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof inherited, nullptr, nullptr);
    if (!listed) {   // never run with every inheritable handle of this process
        const DWORD code = GetLastError();
        if (initialized) DeleteProcThreadAttributeList(list);
        CloseHandle(log);
        CloseHandle(zip);
        return L"tar.exe could not be started: " + win32_message(code);
    }
    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = zip;
    si.StartupInfo.hStdOutput = log;
    si.StartupInfo.hStdError = log;
    si.lpAttributeList = list;
    std::wstring command = L"\"" + tar + L"\" -x -f -";
    PROCESS_INFORMATION pi{};
    const BOOL started = CreateProcessW(tar.c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
                                        nullptr, place.folder.c_str(), &si.StartupInfo, &pi);
    const DWORD start_error = started ? 0 : GetLastError();
    CloseHandle(log);   // the child holds its own copies
    CloseHandle(zip);
    DeleteProcThreadAttributeList(list);
    if (!started) return L"tar.exe could not be started: " + win32_message(start_error);
    CloseHandle(pi.hThread);
    const bool exited = wait ? wait(pi.hProcess) : WaitForSingleObject(pi.hProcess, INFINITE) == WAIT_OBJECT_0;
    DWORD code = 1;
    if (!exited) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
    } else {
        GetExitCodeProcess(pi.hProcess, &code);
    }
    CloseHandle(pi.hProcess);
    if (!exited) return L"tar.exe did not finish";
    if (code == 0) return {};
    const std::wstring line = first_line(decode_output(read_file_bytes(place.log.native())));
    return line.empty() ? L"exit code " + std::to_wstring(code) : line;
}

// Every <stem>.onnx with <stem>.onnx.json beside it, at most three folders below `root`, shallowest first. Links and
// junctions are not followed, and a voice any of whose files (.onnx, .onnx.json, <stem>.MODEL_CARD, MODEL_CARD) is a
// reparse point is no voice. The files lose a read-only attribute the zip gave them (the copies would keep it, and
// Remove voice could not delete them).
std::vector<fs::path> find_voices(const fs::path& root) {
    std::vector<fs::path> found;
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::none, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        std::error_code entry_ec;
        if (it->is_symlink(entry_ec)) {
            it.disable_recursion_pending();
            continue;
        }
        if (it->is_directory(entry_ec)) {
            if (it.depth() >= 3) it.disable_recursion_pending();   // a fourth level folder: nothing in it is looked at
            continue;
        }
        const fs::path& path = it->path();
        if (!it->is_regular_file(entry_ec) || !iequals(path.extension().native(), L".onnx")) continue;
        if (!file_exists(path.native() + L".json")) continue;
        found.push_back(path);
    }
    // Shallower first, then by path: a voice at the top of the zip comes before ones in its subfolders.
    std::sort(found.begin(), found.end(), [](const fs::path& a, const fs::path& b) {
        const auto depth_a = std::distance(a.begin(), a.end()), depth_b = std::distance(b.begin(), b.end());
        return depth_a != depth_b ? depth_a < depth_b : a < b;
    });
    std::vector<fs::path> voices;
    for (const fs::path& onnx : found) {
        const fs::path dir = onnx.parent_path();
        const std::wstring stem = onnx.stem().native();
        const fs::path files[] = {onnx, fs::path(onnx.native() + L".json"), dir / (stem + L".MODEL_CARD"), dir / L"MODEL_CARD"};
        bool linked = false;
        for (const fs::path& f : files) {
            const DWORD attributes = GetFileAttributesW(f.c_str());
            linked = linked || (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT));
        }
        if (linked) continue;
        for (const fs::path& f : files) {
            const DWORD attributes = GetFileAttributesW(f.c_str());
            if (attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_READONLY))
                SetFileAttributesW(f.c_str(), attributes & ~static_cast<DWORD>(FILE_ATTRIBUTE_READONLY));
        }
        voices.push_back(onnx);
    }
    return voices;
}
} // namespace

bool add_voices_from_zip(const std::wstring& zip_path, const std::wstring& voices_dir, const ProcessWait& wait,
                         std::vector<std::wstring>& added, std::wstring& error) {
    added.clear();
    error.clear();
    wchar_t system[MAX_PATH] = {};
    const UINT length = GetSystemDirectoryW(system, MAX_PATH);
    const std::wstring tar = length > 0 && length < MAX_PATH ? join_path(system, L"tar.exe") : std::wstring();
    if (tar.empty() || !file_exists(tar)) {
        error = L"This Windows has no tar.exe to unpack zip files. Unpack the zip yourself and use Add voice files...";
        return false;
    }
    UnpackPlace place;
    std::error_code ec;
    const fs::path temp = fs::temp_directory_path(ec);
    if (ec) {
        error = L"The zip file could not be unpacked: there is no folder for temporary files.";
        return false;
    }
    const std::wstring base = L"PiperTTS-unzip-" + std::to_wstring(GetCurrentProcessId()) + L"-";
    const ULONGLONG tick = GetTickCount64();
    for (ULONGLONG n = 0; n < 100 && place.folder.empty(); ++n) {
        const fs::path candidate = temp / (base + std::to_wstring(tick + n));
        if (fs::create_directory(candidate, ec) && !ec) place.folder = candidate;
    }
    if (place.folder.empty()) {
        error = L"The zip file could not be unpacked: no temporary folder could be created.";
        return false;
    }
    place.log = fs::path(place.folder.native() + L".log");
    if (const std::wstring failure = run_tar(tar, zip_path, place, wait); !failure.empty()) {
        error = L"The zip file could not be unpacked: " + failure + L".";
        return false;
    }
    const std::vector<fs::path> voices = find_voices(place.folder);
    if (voices.empty()) {
        error = L"The zip file holds no voice: no .onnx file with its .onnx.json beside it.";
        return false;
    }
    std::wstring first_refusal;
    for (const fs::path& onnx : voices) {
        std::wstring id, message;
        if (add_voice_from_file(onnx.native(), voices_dir, id, message) == AddResult::Ok) added.push_back(id);
        else if (first_refusal.empty()) first_refusal = message;
    }
    error = first_refusal;   // also on success: a voice of the zip that was refused is said, not hidden
    return !added.empty();
}

} // namespace piper_sapi::settings
