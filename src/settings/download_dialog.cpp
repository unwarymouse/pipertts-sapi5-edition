// The Get more voices dialog (spec 3.3): the Piper voice catalogue (cached for a day), a language filter, the chosen
// voice's details and model card, and the download of its MODEL_CARD, .onnx.json and .onnx with progress and cancel.
// Every network call runs on a worker thread; results come back as posted messages, and all UI changes happen on the
// dialog's own thread, so the window never waits for the network.
#include "download_dialog.h"
#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>
#include "catalog.h"
#include "downloader.h"
#include "main_dialog.h"
#include "paths.h"
#include "resource.h"
#include "theme.h"
#include "utf.h"
#include "voice_config.h"
#include "voices_model.h"

namespace piper_sapi::settings {

namespace {
constexpr wchar_t kTitle[] = L"Piper TTS";
constexpr UINT kCatalogLoaded = WM_APP + 1;   // lParam: CatalogMessage*
constexpr UINT kProgress = WM_APP + 2;        // wParam: bytes received so far, lParam: bytes of the whole voice
constexpr UINT kDownloadDone = WM_APP + 3;    // lParam: DoneMessage*
constexpr UINT kCardLoaded = WM_APP + 4;      // lParam: CardMessage*
constexpr UINT_PTR kCardTimer = 1;            // a model card is fetched once the selection has rested this long, so
constexpr UINT kCardDelayMs = 300;            // arrowing through the list does not start a fetch for every row
constexpr ULONGLONG kCacheLifetime = 24ull * 60 * 60 * 10'000'000;   // a day, in FILETIME units (100 ns)

// What the dialog shares with its worker threads. A worker holds it until it ends, which can be after the dialog has
// closed (a catalogue or model card fetch cannot be interrupted): once hwnd is null nothing reaches the dialog.
struct Shared {
    std::atomic<HWND> hwnd{nullptr};
    std::mutex post_mutex;   // held from reading hwnd until a message with a pointer is posted, and while hwnd is cleared
    std::atomic<bool> cancel{false};   // the running download stops at its next piece
    Canceller canceller;               // ...or at once, when it waits on a stalled connection
};

struct CatalogMessage {
    std::vector<CatalogVoice> voices;   // empty: `error` says why
    std::wstring error;
    bool offline = false;               // the cached list, after a failed download
};

struct CardMessage {
    uint64_t request = 0;
    std::string key;
    std::wstring text;   // the model card, lines ending in CRLF
    bool ok = false;
};

enum class Outcome { Downloaded, Cancelled, Damaged, Unsupported, Failed };
struct DoneMessage {
    Outcome outcome = Outcome::Failed;
    std::wstring detail;   // why, for Unsupported and Failed
};

// Hands `message` to the dialog; when the dialog is gone, it is freed here.
template <typename T>
void post(Shared& shared, UINT id, std::unique_ptr<T> message) {
    // Under the lock: destroy() frees what was posted before it cleared hwnd, so nothing may be posted after its sweep.
    std::lock_guard<std::mutex> lock(shared.post_mutex);
    const HWND hwnd = shared.hwnd.load();
    if (hwnd && PostMessageW(hwnd, id, 0, reinterpret_cast<LPARAM>(message.get()))) message.release();
}

std::wstring sentence(const std::wstring& text) {
    return text.empty() || text.back() == L'.' ? text : text + L".";
}

std::wstring trim(const std::wstring& text) {
    const size_t first = text.find_first_not_of(L" \t\r\n");
    return first == std::wstring::npos ? std::wstring() : text.substr(first, text.find_last_not_of(L" \t\r\n") - first + 1);
}

// "Amy (Low)": names repeat across qualities.
std::wstring display_name(const CatalogVoice& v) { return pretty_voice_name(to_utf16(v.key)) + L" (" + quality_label(v.quality) + L")"; }

// "English (Great Britain)"
std::wstring language_of(const CatalogVoice& v) {
    const std::wstring language = to_utf16(v.language_name_english.empty() ? v.language_code : v.language_name_english);
    return v.country_english.empty() ? language : language + L" (" + to_utf16(v.country_english) + L")";
}

// The text after "License:" in a model card ("* License: CC BY 4.0" in the Piper cards); empty when there is none.
std::wstring licence_of(const std::wstring& card) {
    std::wistringstream lines(card);
    for (std::wstring line; std::getline(lines, line);) {
        const size_t colon = line.find(L':'), start = line.find_first_not_of(L" \t*-#");
        if (colon == std::wstring::npos || start >= colon) continue;
        const std::wstring label = trim(line.substr(start, colon - start));
        for (const wchar_t* word : {L"License", L"Licence"})
            if (CompareStringOrdinal(label.c_str(), -1, word, -1, TRUE) == CSTR_EQUAL) return trim(line.substr(colon + 1));
    }
    return {};
}

// The family code ("en") of the Windows display language, as the catalogue writes it.
std::string ui_language_family() {
    wchar_t name[LOCALE_NAME_MAX_LENGTH] = {};
    if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), name, LOCALE_NAME_MAX_LENGTH, 0) <= 0) return {};
    std::string family;   // the language part of the tag: "en" of "en-US", "fil" of "fil-PH"
    for (const wchar_t* c = name; *c && *c != L'-'; ++c) family += static_cast<char>(*c >= L'A' && *c <= L'Z' ? *c - L'A' + L'a' : *c);
    return family == "nb" || family == "nn" ? "no" : family;   // Windows' two Norwegians are the catalogue's one
}

// ---- worker threads ----

bool read_file(const std::wstring& path, std::string& text) {
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    if (!in) return false;
    std::ostringstream content;
    content << in.rdbuf();
    text = content.str();
    return true;
}

// Written less than a day ago (a time in the future counts as old: the clock was changed).
bool fresh(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) return false;
    FILETIME now_time;
    GetSystemTimeAsFileTime(&now_time);
    const auto ticks = [](const FILETIME& t) { return (static_cast<ULONGLONG>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
    const ULONGLONG now = ticks(now_time), written = ticks(data.ftLastWriteTime);
    return written <= now && now - written < kCacheLifetime;
}

// Through a .tmp file and a rename, so the cache is never half a list. A failure only costs the cache.
void write_cache(const std::wstring& path, const std::string& text) {
    if (!ensure_directory(parent_directory(path))) return;
    const std::wstring tmp = path + L".tmp";
    const HANDLE file = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    bool ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size();
    ok = CloseHandle(file) && ok;
    if (!ok || !MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) DeleteFileW(tmp.c_str());
}

// The cached catalogue while it is less than a day old, else a fresh one (cached in turn); when that cannot be had,
// the cached one of any age, marked offline.
void load_catalog(std::shared_ptr<Shared> shared) {
    auto message = std::make_unique<CatalogMessage>();
    try {
        const std::wstring cache = join_path(join_path(local_app_data_dir(), L"Piper TTS"), L"voices.json");
        std::string cached, parse_error;
        const bool have_cache = read_file(cache, cached);
        if (!have_cache || !fresh(cache) || !parse_catalog(cached, message->voices, parse_error)) {
            std::string body;
            std::wstring error;
            if (Downloader().fetch_to_memory(kCatalogUrl, body, error) == Downloader::Result::Ok) {
                if (parse_catalog(body, message->voices, parse_error)) write_cache(cache, body);
                else error = L"the list that arrived could not be read (" + to_utf16(parse_error) + L")";
            }
            if (message->voices.empty() && have_cache && parse_catalog(cached, message->voices, parse_error)) message->offline = true;
            if (message->voices.empty()) message->error = error;
        }
    } catch (const std::exception&) {   // out of memory
        message->voices.clear();
        message->error = L"not enough memory";
    }
    post(*shared, kCatalogLoaded, std::move(message));
}

// A model card as the Details box shows it: CRLF line ends, no blank lines at the end.
std::wstring card_text(const std::string& body) {
    std::wstring text;
    for (const wchar_t c : to_utf16(body)) {
        if (c == L'\n') text += L"\r\n";
        else if (c != L'\r') text += c;
    }
    return trim(text);
}

void fetch_card(std::shared_ptr<Shared> shared, uint64_t request, std::string key, std::wstring url) {
    auto message = std::make_unique<CardMessage>();
    message->request = request;
    message->key = std::move(key);
    try {
        std::string body;
        std::wstring error;
        message->ok = Downloader().fetch_to_memory(url, body, error, 10000) == Downloader::Result::Ok;
        if (message->ok) message->text = card_text(body);
    } catch (const std::exception&) {
        message->ok = false;
    }
    post(*shared, kCardLoaded, std::move(message));
}

// The files of one voice that are written to the voices folder; all of them are deleted again unless the whole
// voice arrived (cancel, a failure, an exception).
struct WrittenFiles {
    std::vector<std::wstring> paths;
    bool keep = false;
    ~WrittenFiles() {
        if (!keep)
            for (const std::wstring& path : paths) DeleteFileW(path.c_str());
    }
};

// The order of a voice's files: the model card, the config, the model. scan_voices lists a voice only once its model,
// the last and largest file, is in place.
int fetch_order(const std::wstring& local_name) {
    if (local_name.ends_with(L".MODEL_CARD")) return 0;
    if (local_name.ends_with(L".onnx.json")) return 1;
    return 2;
}

Outcome download_files(const Shared& shared, const CatalogVoice& voice, const std::wstring& voices_dir, std::wstring& detail) {
    if (!ensure_directory(voices_dir)) {
        detail = L"The voices folder " + voices_dir + L" could not be created.";
        return Outcome::Failed;
    }
    struct Item {
        const CatalogFile* file;
        std::wstring path;
    };
    std::vector<Item> items;
    for (const CatalogFile& f : voice.files)
        if (const std::wstring name = local_name_for(voice, f); !name.empty()) items.push_back({&f, join_path(voices_dir, name)});
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return fetch_order(a.path) < fetch_order(b.path); });
    Downloader downloader;
    WrittenFiles written;
    uint64_t done = 0;   // bytes of the files already in place
    int posted = -1;     // the percentage last posted: at most a hundred progress messages per voice
    for (size_t i = 0; i < items.size(); ++i) {
        const Item& item = items[i];
        const auto progress = [&](uint64_t received, uint64_t) {
            const uint64_t now = std::min(done + received, voice.total_bytes);
            const int percent = voice.total_bytes ? static_cast<int>(now * 100 / voice.total_bytes) : 0;
            if (percent != posted) {
                posted = percent;
                if (const HWND hwnd = shared.hwnd.load())
                    PostMessageW(hwnd, kProgress, static_cast<WPARAM>(now), static_cast<LPARAM>(voice.total_bytes));
            }
            return !shared.cancel.load();
        };
        std::wstring error;
        const Downloader::Result result = downloader.fetch_to_file(catalog_file_url(item.file->path), item.path, item.file->md5, progress, error, &shared.canceller);
        if (result == Downloader::Result::Cancelled) return Outcome::Cancelled;
        if (result == Downloader::Result::ChecksumMismatch) return Outcome::Damaged;
        if (result != Downloader::Result::Ok) {
            detail = error;
            return Outcome::Failed;
        }
        written.paths.push_back(item.path);
        done += item.file->size_bytes;
        if (fetch_order(item.path) == 1) {   // the config decides before the model is fetched: the engine must speak it
            VoiceConfig config;
            std::string config_error;
            if (!load_voice_config(item.path, config, config_error)) {
                detail = L"Its settings file could not be read (" + to_utf16(config_error) + L").";
                return Outcome::Failed;
            }
            if (!phoneme_type_supported(config.phoneme_type)) {
                detail = L"That voice needs a phonemizer Piper TTS does not include (phoneme type: " + to_utf16(config.phoneme_type) +
                         L"), so it was not installed.";
                return Outcome::Unsupported;
            }
        }
        if (shared.cancel.load() && i + 1 < items.size()) return Outcome::Cancelled;
    }
    written.keep = true;
    return Outcome::Downloaded;
}

void download_voice(std::shared_ptr<Shared> shared, CatalogVoice voice, std::wstring voices_dir) {
    auto message = std::make_unique<DoneMessage>();
    try {
        message->outcome = download_files(*shared, voice, voices_dir, message->detail);
    } catch (const std::exception&) {   // out of memory; the files written are gone again
        message->outcome = Outcome::Failed;
        message->detail = L"Not enough memory for the download.";
    }
    post(*shared, kDownloadDone, std::move(message));
}

// ---- the dialog ----

class DownloadDialog {
public:
    explicit DownloadDialog(std::wstring voices_dir) : voices_dir_(std::move(voices_dir)) {}
    BOOL init(HWND hwnd);
    INT_PTR handle(UINT message, WPARAM wparam, LPARAM lparam);
    const std::wstring& downloaded_id() const { return downloaded_id_; }

private:
    void on_catalog(std::unique_ptr<CatalogMessage> message);
    void on_card(std::unique_ptr<CardMessage> message);
    void on_progress(uint64_t received, uint64_t total);
    void on_done(std::unique_ptr<DoneMessage> message);
    void on_selection();
    void fill_filter();
    void fill_list(const std::string& select_key);
    void show_details();
    void fetch_selected_card();
    void start_download();
    void cancel_download();
    void close();
    void update_controls();
    void set_status(const std::wstring& text, bool announce);
    void warn(const std::wstring& text);
    void destroy();
    int selected_index() const;   // into voices_, or -1
    std::wstring row_name(size_t index) const;
    HWND item(int id) const { return GetDlgItem(hwnd_, id); }

    HWND hwnd_ = nullptr;
    std::wstring voices_dir_;
    std::shared_ptr<Shared> shared_ = std::make_shared<Shared>();
    std::vector<CatalogVoice> voices_;            // the supported voices, in catalogue order
    std::vector<bool> installed_;                 // voices_[i]'s model is in voices_dir_
    std::vector<std::string> families_;           // the filter's languages after "All languages"
    std::vector<size_t> rows_;                    // list row -> index into voices_
    std::map<std::string, std::wstring> cards_;   // the model cards fetched so far, by key
    std::string card_failed_;                     // the voice whose model card could not be fetched last
    uint64_t card_request_ = 0;                   // the latest card fetch: only its answer reaches the Details box
    size_t download_ = 0;                         // voices_ index of the running download
    bool loaded_ = false, downloading_ = false, filling_ = false;
    bool closing_ = false;                        // Close was confirmed: the dialog ends once the download has stopped
    std::wstring downloaded_id_;
};

BOOL DownloadDialog::init(HWND hwnd) {
    hwnd_ = hwnd;
    shared_->hwnd = hwnd;
    const HWND list = item(IDC_CATALOG_LIST);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP);
    add_list_column(list, 0, L"Voice", 220);   // room for "Northern English Male (installed)"
    add_list_column(list, 1, L"Language", 180);
    add_list_column(list, 2, L"Quality", 70);
    add_list_column(list, 3, L"Speakers", 70);
    add_list_column(list, 4, L"Size", 80);
    SendDlgItemMessageW(hwnd, IDC_PROGRESS, PBM_SETRANGE32, 0, 100);
    set_accessible_name(item(IDC_PROGRESS), L"Download progress");   // no static label stands before it
    make_live_region(item(IDC_DL_STATUS));
    update_controls();
    set_status(L"Loading the voice list...", true);
    try {
        std::thread(load_catalog, shared_).detach();
    } catch (const std::system_error&) {
        auto failed = std::make_unique<CatalogMessage>();
        failed->error = L"the download could not be started";
        post(*shared_, kCatalogLoaded, std::move(failed));
    }
    theme::apply(hwnd);
    SetFocus(list);
    return FALSE;   // the focus is set
}

INT_PTR DownloadDialog::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    INT_PTR themed = 0;
    switch (message) {   // the dark theme's colours and custom drawing (theme.h); light mode keeps the defaults
        case WM_CTLCOLORDLG:
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: return theme::on_ctlcolor(hwnd_, message, wparam, lparam, &themed) ? themed : FALSE;
        case WM_NOTIFY:
            if (!theme::on_notify(hwnd_, lparam, &themed)) break;
            SetWindowLongPtrW(hwnd_, DWLP_MSGRESULT, themed);
            return TRUE;
        case WM_SETTINGCHANGE: theme::on_setting_change(hwnd_, lparam); return FALSE;
        case WM_SYSCOLORCHANGE: theme::on_syscolor_change(hwnd_); return FALSE;   // passed on to the controls
        default: break;
    }
    switch (message) {
        case WM_COMMAND:
            switch (LOWORD(wparam)) {
                case IDC_LANG_FILTER:
                    if (HIWORD(wparam) == CBN_SELCHANGE) {
                        const int index = selected_index();
                        fill_list(index >= 0 ? voices_[static_cast<size_t>(index)].key : std::string());
                    } else if (HIWORD(wparam) == CBN_SETFOCUS) {   // Enter on the language list closes, it never downloads
                        SendMessageW(hwnd_, DM_SETDEFID, IDCANCEL, 0);
                    } else if (HIWORD(wparam) == CBN_KILLFOCUS) {
                        SendMessageW(hwnd_, DM_SETDEFID, IDC_DOWNLOAD, 0);
                    }
                    return TRUE;
                case IDC_DETAILS:   // Enter in the read-only details box closes too: it must not start a download
                    if (HIWORD(wparam) == EN_SETFOCUS) SendMessageW(hwnd_, DM_SETDEFID, IDCANCEL, 0);
                    else if (HIWORD(wparam) == EN_KILLFOCUS) SendMessageW(hwnd_, DM_SETDEFID, IDC_DOWNLOAD, 0);
                    return TRUE;
                case IDC_DOWNLOAD: start_download(); return TRUE;
                case IDC_DL_CANCEL: cancel_download(); return TRUE;
                case IDCANCEL: close(); return TRUE;   // Close, Escape, Alt+F4
                default: return FALSE;
            }
        case WM_NOTIFY: {
            const auto* change = reinterpret_cast<const NMLISTVIEW*>(lparam);
            if (change->hdr.idFrom != IDC_CATALOG_LIST || change->hdr.code != LVN_ITEMCHANGED) return FALSE;
            if ((change->uChanged & LVIF_STATE) && ((change->uNewState ^ change->uOldState) & LVIS_SELECTED)) on_selection();
            return TRUE;
        }
        case WM_TIMER:
            if (wparam != kCardTimer) return FALSE;
            KillTimer(hwnd_, kCardTimer);
            fetch_selected_card();
            return TRUE;
        case kCatalogLoaded: on_catalog(std::unique_ptr<CatalogMessage>(reinterpret_cast<CatalogMessage*>(lparam))); return TRUE;
        case kCardLoaded: on_card(std::unique_ptr<CardMessage>(reinterpret_cast<CardMessage*>(lparam))); return TRUE;
        case kProgress: on_progress(static_cast<uint64_t>(wparam), static_cast<uint64_t>(lparam)); return TRUE;
        case kDownloadDone: on_done(std::unique_ptr<DoneMessage>(reinterpret_cast<DoneMessage*>(lparam))); return TRUE;
        case WM_DESTROY: destroy(); return FALSE;
        default: return FALSE;
    }
}

void DownloadDialog::on_catalog(std::unique_ptr<CatalogMessage> message) {
    if (loaded_) return;
    if (message->voices.empty()) {   // the Download button stays disabled
        warn(L"The voice list could not be downloaded: " + sentence(message->error));
        return;
    }
    for (CatalogVoice& v : message->voices) {
        if (!catalog_voice_supported(v)) continue;
        installed_.push_back(file_exists(join_path(voices_dir_, v.slug + L".onnx")));
        voices_.push_back(std::move(v));
    }
    families_ = language_families(voices_);
    loaded_ = true;
    fill_filter();
    fill_list({});
    set_status(message->offline ? std::wstring(L"Showing the last downloaded list (offline).")
                                : std::to_wstring(voices_.size()) + L" voices in " + std::to_wstring(families_.size()) +
                                      L" languages. Choose one and press Download.",
               true);
}

// The languages the catalogue has voices in; at first the Windows display language's, when it has any, else all.
void DownloadDialog::fill_filter() {
    const HWND combo = item(IDC_LANG_FILTER);
    ComboBox_ResetContent(combo);
    ComboBox_AddString(combo, L"All languages");
    for (const std::string& family : families_) ComboBox_AddString(combo, to_utf16(family).c_str());
    int select = 0;
    const std::string ui = ui_language_family();
    const auto voice = std::find_if(voices_.begin(), voices_.end(), [&](const CatalogVoice& v) { return !ui.empty() && v.language_family == ui; });
    if (voice != voices_.end()) {
        const auto family = std::find(families_.begin(), families_.end(), voice->language_name_english);
        if (family != families_.end()) select = static_cast<int>(family - families_.begin()) + 1;
    }
    ComboBox_SetCurSel(combo, select);
}

// The voices of the language chosen in the filter; `select_key` stays selected when it is among them, else the first.
void DownloadDialog::fill_list(const std::string& select_key) {
    const HWND list = item(IDC_CATALOG_LIST);
    const int filter = ComboBox_GetCurSel(item(IDC_LANG_FILTER));
    const std::string* family = filter > 0 && static_cast<size_t>(filter) <= families_.size() ? &families_[static_cast<size_t>(filter) - 1] : nullptr;
    filling_ = true;
    ListView_DeleteAllItems(list);
    rows_.clear();
    int select = -1;
    for (size_t i = 0; i < voices_.size(); ++i) {
        const CatalogVoice& v = voices_[i];
        if (family && v.language_name_english != *family) continue;
        const std::wstring name = row_name(i), language = language_of(v), quality = quality_label(v.quality),
                           speakers = std::to_wstring(v.num_speakers), size = format_size(v.total_bytes);
        LVITEMW row{};
        row.mask = LVIF_TEXT;
        row.iItem = static_cast<int>(rows_.size());
        row.pszText = const_cast<LPWSTR>(name.c_str());
        const int index = ListView_InsertItem(list, &row);
        ListView_SetItemText(list, index, 1, const_cast<LPWSTR>(language.c_str()));
        ListView_SetItemText(list, index, 2, const_cast<LPWSTR>(quality.c_str()));
        ListView_SetItemText(list, index, 3, const_cast<LPWSTR>(speakers.c_str()));
        ListView_SetItemText(list, index, 4, const_cast<LPWSTR>(size.c_str()));
        rows_.push_back(i);
        if (v.key == select_key) select = index;
    }
    if (select < 0 && !rows_.empty()) select = 0;
    if (select >= 0) {
        ListView_SetItemState(list, select, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, select, FALSE);
    }
    filling_ = false;
    on_selection();
}

std::wstring DownloadDialog::row_name(size_t index) const {
    const std::wstring name = pretty_voice_name(to_utf16(voices_[index].key));
    return installed_[index] ? name + L" (installed)" : name;
}

void DownloadDialog::on_selection() {
    if (filling_) return;
    KillTimer(hwnd_, kCardTimer);
    show_details();
    update_controls();
    const int index = selected_index();
    if (index >= 0 && !cards_.count(voices_[static_cast<size_t>(index)].key)) SetTimer(hwnd_, kCardTimer, kCardDelayMs, nullptr);
}

void DownloadDialog::show_details() {
    const int index = selected_index();
    std::wstring text;
    if (index >= 0) {
        const CatalogVoice& v = voices_[static_cast<size_t>(index)];
        text = pretty_voice_name(to_utf16(v.key)) + L", " + language_of(v) + L"\r\nKey: " + to_utf16(v.key) + L"\r\nQuality: " +
               quality_label(v.quality) + L"\r\nSpeakers: " + std::to_wstring(v.num_speakers) + L"\r\nDownload size: " +
               format_size(v.total_bytes) + L"\r\n";
        if (const auto card = cards_.find(v.key); card != cards_.end()) {
            if (const std::wstring licence = licence_of(card->second); !licence.empty()) text += L"Licence: " + licence + L"\r\n";
            text += L"\r\n" + card->second;
        } else {
            text += card_failed_ == v.key ? L"\r\nLicence information unavailable offline." : L"\r\nLoading the model card...";
        }
    }
    SetDlgItemTextW(hwnd_, IDC_DETAILS, text.c_str());
}

void DownloadDialog::fetch_selected_card() {
    const int index = selected_index();
    if (index < 0 || cards_.count(voices_[static_cast<size_t>(index)].key)) return;
    const CatalogVoice& v = voices_[static_cast<size_t>(index)];
    const auto card = std::find_if(v.files.begin(), v.files.end(), [&](const CatalogFile& f) { return local_name_for(v, f).ends_with(L".MODEL_CARD"); });
    if (card == v.files.end()) {
        cards_[v.key] = L"The catalogue has no model card for this voice.";
        show_details();
        return;
    }
    try {
        const uint64_t request = card_request_ + 1;
        std::thread(fetch_card, shared_, request, v.key, catalog_file_url(card->path)).detach();
        card_request_ = request;
    } catch (const std::system_error&) {
        card_failed_ = v.key;
        show_details();
    }
}

void DownloadDialog::on_card(std::unique_ptr<CardMessage> message) {
    if (message->ok) cards_[message->key] = std::move(message->text);   // any answer is kept for later
    if (message->request != card_request_) return;                      // only the latest selection's answer is shown
    if (!message->ok) card_failed_ = message->key;
    show_details();
}

void DownloadDialog::start_download() {
    const int index = selected_index();
    if (!loaded_ || downloading_ || index < 0 || installed_[static_cast<size_t>(index)]) return;
    const CatalogVoice& v = voices_[static_cast<size_t>(index)];
    shared_->cancel = false;
    shared_->canceller.reset();
    try {
        std::thread(download_voice, shared_, v, voices_dir_).detach();
    } catch (const std::system_error&) {
        warn(L"The download could not be started.");
        return;
    }
    downloading_ = true;
    download_ = static_cast<size_t>(index);
    SendDlgItemMessageW(hwnd_, IDC_PROGRESS, PBM_SETPOS, 0, 0);
    set_status(L"Downloading " + display_name(v) + L", " + format_size(v.total_bytes) + L"...", true);
    // The focus goes to Cancel download before the list and the Download button are disabled under it.
    enable_control(item(IDC_DL_CANCEL), true);
    SendMessageW(hwnd_, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(item(IDC_DL_CANCEL)), TRUE);
    update_controls();
}

void DownloadDialog::on_progress(uint64_t received, uint64_t total) {
    if (!downloading_) return;
    const int percent = total ? static_cast<int>(std::min(received, total) * 100 / total) : 0;
    SendDlgItemMessageW(hwnd_, IDC_PROGRESS, PBM_SETPOS, static_cast<WPARAM>(percent), 0);
    if (shared_->cancel.load()) return;   // "Stopping the download..." stays
    // Not announced: a screen reader follows the progress bar itself, and a line per percent would drown everything.
    set_status(L"Downloading " + display_name(voices_[download_]) + L": " + format_size(received) + L" of " + format_size(total) + L" (" +
                   std::to_wstring(percent) + L"%).",
               false);
}

void DownloadDialog::on_done(std::unique_ptr<DoneMessage> message) {
    if (!downloading_) return;
    downloading_ = false;
    const CatalogVoice& v = voices_[download_];
    const bool downloaded = message->outcome == Outcome::Downloaded;
    SendDlgItemMessageW(hwnd_, IDC_PROGRESS, PBM_SETPOS, downloaded ? 100 : 0, 0);
    if (downloaded) {
        installed_[download_] = true;
        downloaded_id_ = v.slug;
        const auto row = std::find(rows_.begin(), rows_.end(), download_);
        if (row != rows_.end()) {
            const std::wstring name = row_name(download_);
            ListView_SetItemText(item(IDC_CATALOG_LIST), static_cast<int>(row - rows_.begin()), 0, const_cast<LPWSTR>(name.c_str()));
        }
    }
    if (closing_) {
        EndDialog(hwnd_, IDOK);
        return;
    }
    // Back to the list for the next voice, unless the user moved on to Details meanwhile.
    const HWND focus = GetFocus();
    if (!focus || focus == item(IDC_DL_CANCEL) || focus == item(IDCANCEL)) {
        enable_control(item(IDC_CATALOG_LIST), true);
        SendMessageW(hwnd_, WM_NEXTDLGCTL, reinterpret_cast<WPARAM>(item(IDC_CATALOG_LIST)), TRUE);
    }
    update_controls();
    switch (message->outcome) {
        case Outcome::Downloaded: set_status(L"Downloaded " + display_name(v) + L". It is ready to use.", true); break;
        case Outcome::Cancelled: set_status(L"The download was cancelled.", true); break;
        case Outcome::Damaged: warn(L"The download was damaged; please try again."); break;
        case Outcome::Unsupported: warn(message->detail); break;
        case Outcome::Failed: warn(display_name(v) + L" could not be downloaded: " + sentence(message->detail)); break;
    }
}

void DownloadDialog::cancel_download() {
    if (!downloading_ || shared_->cancel.load()) return;
    shared_->cancel = true;
    shared_->canceller.cancel();
    set_status(L"Stopping the download...", true);
    update_controls();
}

// Close, Escape or Alt+F4. During a download: asks, then stops it and closes once it has stopped (its files gone).
void DownloadDialog::close() {
    if (closing_) return;
    if (downloading_ && !shared_->cancel.load() &&
        MessageBoxW(hwnd_, L"A voice is still downloading. Stop the download and close?", kTitle, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return;
    if (!downloading_) {   // also when the download ended while the question was open
        EndDialog(hwnd_, IDOK);
        return;
    }
    closing_ = true;
    shared_->cancel = true;
    shared_->canceller.cancel();
    set_status(L"Stopping the download...", true);
    update_controls();
}

void DownloadDialog::update_controls() {
    const int index = selected_index();
    const bool idle = loaded_ && !downloading_;
    enable_control(item(IDC_DL_CANCEL), downloading_ && !shared_->cancel.load());
    // Each label with its control: the access key of a label whose control is disabled would lead to the next one.
    enable_control(item(IDC_LANG_FILTER_LABEL), idle);
    enable_control(item(IDC_LANG_FILTER), idle);
    enable_control(item(IDC_CATALOG_LABEL), !downloading_);
    enable_control(item(IDC_CATALOG_LIST), !downloading_);
    enable_control(item(IDC_DOWNLOAD), idle && index >= 0 && !installed_[static_cast<size_t>(index)]);
}

void DownloadDialog::set_status(const std::wstring& text, bool announce) {
    const HWND status = item(IDC_DL_STATUS);
    SetWindowTextW(status, text.c_str());
    if (announce && !text.empty()) NotifyWinEvent(EVENT_OBJECT_LIVEREGIONCHANGED, status, OBJID_CLIENT, CHILDID_SELF);
}

// A problem: in the status line and in a message box, which screen readers always read (the live region would repeat it).
// Offline, the voice list fails before the dialog manager has shown the dialog (it does so once the queue is empty):
// the dialog is shown first, so the box never stands alone.
void DownloadDialog::warn(const std::wstring& text) {
    set_status(text, false);
    if (!IsWindowVisible(hwnd_)) ShowWindow(hwnd_, SW_SHOW);
    MessageBoxW(hwnd_, text.c_str(), kTitle, MB_OK | MB_ICONWARNING);
}

void DownloadDialog::destroy() {
    KillTimer(hwnd_, kCardTimer);
    {
        std::lock_guard<std::mutex> lock(shared_->post_mutex);
        shared_->hwnd = nullptr;   // the workers still running post nowhere from now on
    }
    MSG m;                     // what they posted before: free what it carries
    while (PeekMessageW(&m, hwnd_, kCatalogLoaded, kCardLoaded, PM_REMOVE)) {
        if (m.message == kCatalogLoaded) delete reinterpret_cast<CatalogMessage*>(m.lParam);
        else if (m.message == kDownloadDone) delete reinterpret_cast<DoneMessage*>(m.lParam);
        else if (m.message == kCardLoaded) delete reinterpret_cast<CardMessage*>(m.lParam);
    }
}

int DownloadDialog::selected_index() const {
    const int row = ListView_GetNextItem(item(IDC_CATALOG_LIST), -1, LVNI_SELECTED);
    return row >= 0 && static_cast<size_t>(row) < rows_.size() ? static_cast<int>(rows_[static_cast<size_t>(row)]) : -1;
}

INT_PTR CALLBACK download_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    try {
        if (message == WM_INITDIALOG) {
            SetWindowLongPtrW(hwnd, DWLP_USER, lparam);
            return reinterpret_cast<DownloadDialog*>(lparam)->init(hwnd);
        }
        auto* dialog = reinterpret_cast<DownloadDialog*>(GetWindowLongPtrW(hwnd, DWLP_USER));
        return dialog ? dialog->handle(message, wparam, lparam) : FALSE;
    } catch (...) {   // nothing may unwind into the dialog manager
        return FALSE;
    }
}
} // namespace

bool show_download_dialog(HWND parent, const std::wstring& voices_dir, std::wstring& downloaded_id) {
    DownloadDialog dialog(voices_dir);
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_DOWNLOAD), parent, download_proc, reinterpret_cast<LPARAM>(&dialog)) == -1) {
        MessageBoxW(parent, L"The Get more voices window could not be opened.", kTitle, MB_OK | MB_ICONERROR);
        return false;
    }
    if (dialog.downloaded_id().empty()) return false;
    downloaded_id = dialog.downloaded_id();
    return true;
}

} // namespace piper_sapi::settings
