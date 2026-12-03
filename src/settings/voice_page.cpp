// The Voice tab of the settings window (spec 3.3, 3.3b): installed voices, speaker, speed, volume boost, advanced
// values; Test voice, Refresh, Add voice from zip.
#include "voice_page.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <filesystem>
#include <iterator>
#include <optional>
#include <utility>
#include "download_dialog.h"
#include "main_dialog.h"
#include "paths.h"
#include "rate_map.h"
#include "resource.h"
#include "text_split.h"
#include "theme.h"
#include "utf.h"

namespace piper_sapi::settings {

namespace {
constexpr wchar_t kTitle[] = L"Piper TTS";
constexpr int kMaxPauseMs = 5000;
constexpr UINT kTestDone = WM_APP + 3;   // posted by Test voice's thread as its last act (wParam: the test's generation)
constexpr wchar_t kNoVoices[] = L"No voices found. Use Get more voices... or Add voice files... to install one.";   // Open voices folder shows where
constexpr wchar_t kVoiceMissing[] = L"The selected voice is missing; pick one and press Use selected voice.";

bool same_id(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}

int trackbar_pos(HWND trackbar) { return static_cast<int>(SendMessageW(trackbar, TBM_GETPOS, 0, 0)); }
void set_trackbar_pos(HWND trackbar, int pos) { SendMessageW(trackbar, TBM_SETPOS, TRUE, pos); }
void set_trackbar_range(HWND trackbar, int low, int high, int tick, int page) {
    SendMessageW(trackbar, TBM_SETRANGEMIN, FALSE, low);
    SendMessageW(trackbar, TBM_SETRANGEMAX, TRUE, high);
    if (tick) SendMessageW(trackbar, TBM_SETTICFREQ, tick, 0);
    SendMessageW(trackbar, TBM_SETPAGESIZE, 0, page);
}

// The noise trackbars run 0..100 (value x 100). A position that still shows the stored value, or the voice's own one,
// gives that exact value back, so untouched controls never count as a change.
float noise_value(int pos, const std::optional<float>& stored, float voice_value) {
    if (stored && std::lround(*stored * 100.0f) == pos) return *stored;
    if (std::lround(voice_value * 100.0f) == pos) return voice_value;
    return static_cast<float>(pos) / 100.0f;
}
int noise_pos(float value) { return std::clamp(static_cast<int>(std::lround(value * 100.0f)), 0, 100); }

// "Normal", "1.6× faster", "1.6× slower": the factor against the voice's own pace (rate_map.h). `times` stands
// between the number and the word: "×" on screen, " times" for screen readers.
std::wstring speed_text(int speed, const wchar_t* times) {
    if (speed == 0) return L"Normal";
    const float factor = speed_factor(speed);
    wchar_t number[16];
    std::swprintf(number, std::size(number), L"%.1f", static_cast<double>(speed > 0 ? factor : 1.0f / factor));
    return number + std::wstring(times) + (speed > 0 ? L" faster" : L" slower");
}

std::wstring boost_text(int percent) { return percent == 0 ? std::wstring(L"Off") : std::to_wstring(percent) + L"%"; }

// Waits at most `timeout_ms` for `handle` (none: simply that long) while the window stays responsive: sent messages,
// posted messages, timers and painting are handled, so it repaints and answers screen readers. Keyboard and mouse
// input stays queued until the wait is over, so nothing is pressed half way through; a press that arrives as a posted
// message (a screen reader's default action on a button can post BM_CLICK) is dropped for the same reason, and so are
// posted commands and closes. True when `handle` signalled.
bool wait_responsive(HANDLE handle, DWORD timeout_ms) {
    constexpr DWORD kHandled = QS_SENDMESSAGE | QS_POSTMESSAGE | QS_TIMER | QS_HOTKEY | QS_PAINT;
    const ULONGLONG deadline = GetTickCount64() + timeout_ms;
    for (;;) {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE | PM_QS_SENDMESSAGE | PM_QS_POSTMESSAGE | PM_QS_PAINT)) {
            if (message.message == WM_QUIT) {   // left for the message loop it belongs to
                PostQuitMessage(static_cast<int>(message.wParam));
                return false;
            }
            if (message.message == BM_CLICK || message.message == WM_COMMAND || message.message == WM_SYSCOMMAND ||
                message.message == WM_CLOSE)
                continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        const ULONGLONG now = GetTickCount64();
        if (now >= deadline) return handle && WaitForSingleObject(handle, 0) == WAIT_OBJECT_0;
        // Slices of at most 100 ms: the thread reads its queue often enough that Windows never takes the window for hung.
        const DWORD slice = static_cast<DWORD>(std::min<ULONGLONG>(deadline - now, 100));
        const DWORD woke = MsgWaitForMultipleObjectsEx(handle ? 1 : 0, handle ? &handle : nullptr, slice, kHandled, 0);
        if (handle && woke == WAIT_OBJECT_0) return true;
        if (woke == WAIT_FAILED) return false;
    }
}

// Stops the host serving `voice_id`, if one runs, so that its model file is free: PiperSapiHost.exe --shutdown,
// hidden, waited for at most 5 s (responsively).
void stop_host(const std::wstring& install_dir, const std::wstring& voice_id) {
    const std::wstring exe = join_path(join_path(install_dir, L"bin"), L"PiperSapiHost.exe");
    if (!file_exists(exe)) return;
    std::wstring command = L"\"" + exe + L"\" --shutdown --voice \"" + voice_id + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return;
    wait_responsive(pi.hProcess, 5000);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
}
} // namespace

HWND VoicePage::create(HINSTANCE instance, HWND parent, const DialogContext& ctx, Events events) {
    ctx_ = &ctx;
    events_ = std::move(events);
    return CreateDialogParamW(instance, MAKEINTRESOURCEW(IDD_PAGE_VOICE), parent, proc, reinterpret_cast<LPARAM>(this));
}

INT_PTR CALLBACK VoicePage::proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    try {
        if (message == WM_INITDIALOG) {
            auto* page = reinterpret_cast<VoicePage*>(lparam);
            SetWindowLongPtrW(hwnd, DWLP_USER, lparam);
            page->hwnd_ = hwnd;
            page->init_controls();
            return FALSE;   // the main dialog decides where the focus goes (and applies the theme to the page)
        }
        INT_PTR themed = 0;
        switch (message) {   // the dark theme paints the page's controls (theme.h); light mode keeps the defaults
            case WM_CTLCOLORDLG:
            case WM_CTLCOLORSTATIC:
            case WM_CTLCOLORBTN:
            case WM_CTLCOLOREDIT:
            case WM_CTLCOLORLISTBOX: return theme::on_ctlcolor(hwnd, message, wparam, lparam, &themed) ? themed : FALSE;
            case WM_NOTIFY:   // custom draw: the trackbars, the check box and the voices list's rows
                if (theme::on_notify(hwnd, lparam, &themed)) {
                    SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, themed);
                    return TRUE;
                }
                break;
            default: break;
        }
        auto* page = reinterpret_cast<VoicePage*>(GetWindowLongPtrW(hwnd, DWLP_USER));
        if (!page) return FALSE;
        switch (message) {
            case WM_COMMAND: return page->on_command(LOWORD(wparam), HIWORD(wparam));
            case WM_NOTIFY:   // one the page does not answer is left to DefDlgProc (0), whatever a custom draw left in
                              // DWLP_MSGRESULT; the ones it handles answer 0, set after the handler, which may paint
                if (!page->on_notify(reinterpret_cast<const NMHDR*>(lparam))) return FALSE;
                SetWindowLongPtrW(hwnd, DWLP_MSGRESULT, 0);
                return TRUE;
            case WM_HSCROLL: page->on_scroll(reinterpret_cast<HWND>(lparam)); return TRUE;
            case kTestDone: page->on_test_done(wparam); return TRUE;
            case WM_DESTROY: page->tester_.stop(); return FALSE;   // quietly: no status line while the window goes
            default: break;
        }
    } catch (...) {   // nothing may unwind into the dialog manager
    }
    return FALSE;
}

void VoicePage::init_controls() {
    const HWND list = item(IDC_VOICE_LIST);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP);
    add_list_column(list, 0, L"Voice", 210);   // room for "Northern English Male (active)"
    add_list_column(list, 1, L"Language", 150);
    add_list_column(list, 2, L"Quality", 60);
    add_list_column(list, 3, L"Speakers", 60);
    add_list_column(list, 4, L"Size", 70);
    set_trackbar_range(item(IDC_SPEED), -kSpeedMax, kSpeedMax, 5, 5);   // arrows 0.1x, Page Up/Down 0.5x
    set_trackbar_range(item(IDC_BOOST), 0, 200, 25, 10);
    set_trackbar_range(item(IDC_NOISE_SCALE), 0, 100, 0, 10);
    set_trackbar_range(item(IDC_NOISE_W), 0, 100, 0, 10);
    SendMessageW(item(IDC_PAUSE_SPIN), UDM_SETRANGE32, 0, kMaxPauseMs);
    Edit_LimitText(item(IDC_PAUSE), 4);
}

void VoicePage::load(std::vector<std::wstring>& problems) {
    voices_ = scan_voices(ctx_->voices_dir);
    const UserSettings stored = load_user_settings(ctx_->settings_key.c_str());
    active_id_ = stored.active_voice.empty() ? ctx_->default_voice : stored.active_voice;
    saved_ = stored;
    saved_.active_voice = active_id_;   // empty means the token's default voice: the same voice, so nothing to apply
    if (voices_.empty()) {
        problems.push_back(kNoVoices);
    } else if (!find(active_id_)) {
        problems.push_back(kVoiceMissing);
        // The voice the engine speaks with then (speak.cpp, prepare): the token's default voice, else the first voice
        // in the folder by file name; the list's own order (by language) is only the last resort.
        if (find(ctx_->default_voice)) {
            active_id_ = ctx_->default_voice;
        } else if (const std::wstring first = first_voice_id(ctx_->voices_dir); !first.empty() && find(first)) {
            active_id_ = first;
        } else {
            active_id_ = voices_.front().id;
        }
    }
    set_trackbar_pos(item(IDC_SPEED), stored.speed);
    set_trackbar_pos(item(IDC_BOOST), stored.volume_boost);
    CheckDlgButton(hwnd_, IDC_NOISE_DEFAULT, !stored.noise_scale && !stored.noise_w ? BST_CHECKED : BST_UNCHECKED);
    const VoiceConfig& config = active_config();
    set_trackbar_pos(item(IDC_NOISE_SCALE), noise_pos(stored.noise_scale.value_or(config.noise_scale)));
    set_trackbar_pos(item(IDC_NOISE_W), noise_pos(stored.noise_w.value_or(config.noise_w)));
    SetDlgItemInt(hwnd_, IDC_PAUSE, static_cast<UINT>(stored.sentence_pause_ms), FALSE);
    fill_list(active_id_);
    show_active(stored.speaker_id);
    show_speed();
    show_boost();
    update_noise_controls();
}

std::wstring VoicePage::files_problem() const {
    const std::wstring base = join_path(ctx_->voices_dir, active_id_);
    if (!active_id_.empty() && file_exists(base + L".onnx") && file_exists(base + L".onnx.json")) return {};
    return voices_.empty() ? kNoVoices : kVoiceMissing;
}

UserSettings VoicePage::read() const {
    UserSettings s = saved_;   // what the page does not edit (Debug) stays as stored
    s.active_voice = active_id_;
    s.speaker_id = current_speaker();
    s.speed = trackbar_pos(item(IDC_SPEED));
    s.volume_boost = trackbar_pos(item(IDC_BOOST));
    if (IsDlgButtonChecked(hwnd_, IDC_NOISE_DEFAULT) == BST_CHECKED) {
        s.noise_scale.reset();
        s.noise_w.reset();
    } else {
        const VoiceConfig& config = active_config();
        s.noise_scale = noise_value(trackbar_pos(item(IDC_NOISE_SCALE)), saved_.noise_scale, config.noise_scale);
        s.noise_w = noise_value(trackbar_pos(item(IDC_NOISE_W)), saved_.noise_w, config.noise_w);
    }
    BOOL ok = FALSE;
    const UINT pause = GetDlgItemInt(hwnd_, IDC_PAUSE, &ok, FALSE);
    if (ok) s.sentence_pause_ms = static_cast<int>(std::min<UINT>(pause, kMaxPauseMs));   // blank: as stored
    return s;
}

bool VoicePage::apply(std::wstring& error) {
    const UserSettings s = read();
    if (s == saved_) return true;
    if (!save_user_settings(s, ctx_->settings_key.c_str())) {
        error = L"The voice settings could not be saved (HKEY_CURRENT_USER\\" + ctx_->settings_key + L").";
        return false;
    }
    saved_ = s;
    update_buttons();   // the voice that was the saved one until now may be removed
    return true;
}

INT_PTR VoicePage::on_command(int id, int code) {
    switch (id) {
        case IDC_USE_VOICE: use_selected(); break;
        case IDC_GET_VOICES: get_voices(); break;
        case IDC_ADD_VOICE: add_voice(); break;
        case IDC_ADD_ZIP: add_zip(); break;
        case IDC_REMOVE_VOICE: remove_selected(); break;
        case IDC_TEST_VOICE: test_selected(); break;
        case IDC_REFRESH: refresh(); break;
        case IDC_OPEN_FOLDER: open_folder(); break;
        case IDC_SPEAKER:
            if (code == CBN_SELCHANGE) events_.changed();
            break;
        case IDC_SPEED_RESET:
            set_trackbar_pos(item(IDC_SPEED), 0);
            show_speed();
            events_.changed();
            break;
        case IDC_BOOST_RESET:
            set_trackbar_pos(item(IDC_BOOST), 100);
            show_boost();
            events_.changed();
            break;
        case IDC_NOISE_DEFAULT:
            if (IsDlgButtonChecked(hwnd_, IDC_NOISE_DEFAULT) == BST_CHECKED) show_voice_noise();
            update_noise_controls();
            events_.changed();
            break;
        case IDC_PAUSE:
            if (code == EN_CHANGE) {
                events_.changed();
            } else if (code == EN_KILLFOCUS) {   // show what will be stored: blank or too large text becomes the value
                BOOL ok = FALSE;
                const UINT shown = GetDlgItemInt(hwnd_, IDC_PAUSE, &ok, FALSE);
                const int value = read().sentence_pause_ms;
                if (!ok || shown != static_cast<UINT>(value)) SetDlgItemInt(hwnd_, IDC_PAUSE, static_cast<UINT>(value), FALSE);
            }
            break;
        default: return FALSE;
    }
    return TRUE;
}

// TRUE for the notifications handled here (their answer is ignored); any other is not answered.
INT_PTR VoicePage::on_notify(const NMHDR* header) {
    if (header->idFrom != IDC_VOICE_LIST) return FALSE;
    if (header->code == LVN_ITEMCHANGED) {
        if (reinterpret_cast<const NMLISTVIEW*>(header)->uChanged & LVIF_STATE) update_buttons();
        return TRUE;
    }
    if (header->code == NM_DBLCLK) {
        if (reinterpret_cast<const NMITEMACTIVATE*>(header)->iItem >= 0) use_selected();
        return TRUE;
    }
    return FALSE;
}

void VoicePage::on_scroll(HWND control) {
    const int id = GetDlgCtrlID(control);
    if (id == IDC_SPEED) show_speed();
    else if (id == IDC_BOOST) show_boost();
    else if (id != IDC_NOISE_SCALE && id != IDC_NOISE_W) return;
    events_.changed();
}

std::wstring VoicePage::list_name(const InstalledVoice& voice) const {
    return same_id(voice.id, active_id_) ? voice.display_name + L" (active)" : voice.display_name;
}

void VoicePage::fill_list(const std::wstring& select_id) {
    const HWND list = item(IDC_VOICE_LIST);
    ListView_DeleteAllItems(list);
    int select = -1, active = -1;
    for (size_t i = 0; i < voices_.size(); ++i) {
        const InstalledVoice& v = voices_[i];
        const std::wstring name = list_name(v), speakers = std::to_wstring(v.config.num_speakers), size = format_size(v.size_bytes);
        LVITEMW row{};
        row.mask = LVIF_TEXT;
        row.iItem = static_cast<int>(i);
        row.pszText = const_cast<LPWSTR>(name.c_str());
        const int index = ListView_InsertItem(list, &row);
        ListView_SetItemText(list, index, 1, const_cast<LPWSTR>(v.language_label.c_str()));
        ListView_SetItemText(list, index, 2, const_cast<LPWSTR>(v.quality_label.c_str()));
        ListView_SetItemText(list, index, 3, const_cast<LPWSTR>(speakers.c_str()));
        ListView_SetItemText(list, index, 4, const_cast<LPWSTR>(size.c_str()));
        if (same_id(v.id, select_id)) select = index;
        if (same_id(v.id, active_id_)) active = index;
    }
    if (select < 0) select = active;   // the voice to select is gone: the active voice, else the first row
    if (select < 0 && !voices_.empty()) select = 0;
    if (select >= 0) {
        ListView_SetItemState(list, select, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(list, select, FALSE);
    }
    update_buttons();
}

void VoicePage::reload_voices(const std::wstring& select_id) {
    voices_ = scan_voices(ctx_->voices_dir);
    fill_list(select_id);
}

// The "(active)" marker follows active_id_ without rebuilding the list (a screen reader keeps its place).
void VoicePage::mark_active() {
    const HWND list = item(IDC_VOICE_LIST);
    for (size_t i = 0; i < voices_.size(); ++i) {
        const std::wstring name = list_name(voices_[i]);
        ListView_SetItemText(list, static_cast<int>(i), 0, const_cast<LPWSTR>(name.c_str()));
    }
}

// The status line names the active voice (spec 3.3b); here its speakers and, while its own values are used, its noise.
void VoicePage::show_active(int speaker_id) {
    const InstalledVoice* v = find(active_id_);
    fill_speakers(v, speaker_id);
    if (IsDlgButtonChecked(hwnd_, IDC_NOISE_DEFAULT) == BST_CHECKED) show_voice_noise();
}

// Names from speaker_id_map in id order ("Speaker 1".."Speaker N" when a multi-speaker voice has no names); enabled
// only for multi-speaker voices, with its label, so that Alt+P does not lead on to the Speed slider.
void VoicePage::fill_speakers(const InstalledVoice* voice, int speaker_id) {
    const HWND combo = item(IDC_SPEAKER);
    ComboBox_ResetContent(combo);
    const bool multi = voice && voice->config.num_speakers > 1;
    if (multi) {
        std::vector<std::pair<int, std::wstring>> speakers;
        for (const auto& [name, id] : voice->config.speaker_id_map) speakers.emplace_back(id, to_utf16(name));
        if (speakers.empty())
            for (int id = 0; id < voice->config.num_speakers; ++id) speakers.emplace_back(id, L"Speaker " + std::to_wstring(id + 1));
        std::sort(speakers.begin(), speakers.end());
        int select = 0;
        for (const auto& [id, name] : speakers) {
            const int index = ComboBox_AddString(combo, name.c_str());
            ComboBox_SetItemData(combo, index, id);
            if (id == speaker_id) select = index;
        }
        ComboBox_SetCurSel(combo, select);
    }
    enable_control(item(IDC_SPEAKER_LABEL), multi);
    enable_control(combo, multi);
}

void VoicePage::show_voice_noise() {
    const VoiceConfig& config = active_config();
    set_trackbar_pos(item(IDC_NOISE_SCALE), noise_pos(config.noise_scale));
    set_trackbar_pos(item(IDC_NOISE_W), noise_pos(config.noise_w));
}

void VoicePage::update_noise_controls() {
    const bool own = IsDlgButtonChecked(hwnd_, IDC_NOISE_DEFAULT) == BST_CHECKED;
    for (const int id : {IDC_NOISE_SCALE_LABEL, IDC_NOISE_SCALE, IDC_NOISE_W_LABEL, IDC_NOISE_W}) enable_control(item(id), !own);
}

// The value label beside each trackbar, and the same words as the trackbar's accessible value: on its own a trackbar
// reports its position as a percentage of its range ("50" for Normal speed and for a 100 % boost).
void VoicePage::show_speed() {
    const int speed = trackbar_pos(item(IDC_SPEED));
    SetDlgItemTextW(hwnd_, IDC_SPEED_VALUE, speed_text(speed, L"×").c_str());
    set_accessible_value(item(IDC_SPEED), speed_text(speed, L" times").c_str());
}

void VoicePage::show_boost() {
    const std::wstring text = boost_text(trackbar_pos(item(IDC_BOOST)));
    SetDlgItemTextW(hwnd_, IDC_BOOST_VALUE, text.c_str());
    set_accessible_value(item(IDC_BOOST), text.c_str());
}

void VoicePage::update_buttons() {
    const int selected = selected_index();
    enable_control(item(IDC_USE_VOICE), selected >= 0);
    enable_control(item(IDC_REMOVE_VOICE), selected >= 0 && removable(voices_[static_cast<size_t>(selected)].id));
    enable_control(item(IDC_TEST_VOICE), selected >= 0);
}

void VoicePage::use_selected() {
    const int selected = selected_index();
    if (selected < 0) return;
    const int speaker = current_speaker();
    active_id_ = voices_[static_cast<size_t>(selected)].id;
    mark_active();
    show_active(speaker);
    update_buttons();
    events_.changed();
    events_.status(L"Active voice: " + active_name() + L". OK or Apply saves it.");
}

std::wstring VoicePage::active_name() const {
    const InstalledVoice* v = find(active_id_);
    return v ? v->display_name : active_id_;
}

// Test voice (spec 3.3b): the Test group's sentence, spoken as typed with the selected voice and the page's values as
// they stand, straight through that voice's host. The main dialog ends a Speak first (events_.test_sentence).
void VoicePage::test_selected() {
    const int selected = selected_index();
    if (selected < 0) return;
    const std::wstring sentence = events_.test_sentence ? events_.test_sentence() : std::wstring();
    if (std::all_of(sentence.begin(), sentence.end(), [](wchar_t c) { return is_text_space(c); })) {   // empty, or only spaces
        events_.status(L"Type a sentence to speak first.");
        return;
    }
    const InstalledVoice& v = voices_[static_cast<size_t>(selected)];
    const UserSettings s = read();
    VoiceTestRequest request;
    request.where.host_exe = join_path(join_path(ctx_->install_dir, L"bin"), L"PiperSapiHost.exe");
    request.where.voices_dir = ctx_->voices_dir;
    request.where.espeak_data = join_path(ctx_->install_dir, L"espeak-ng-data");
    request.where.voice_id = v.id;
    request.where.pipe_override = ctx_->test_pipe;
    request.where.idle_seconds = ctx_->test_idle_seconds;
    request.text = sentence;
    request.speaker_id = same_id(v.id, active_id_) ? s.speaker_id : 0;
    request.length_scale = length_scale_for(v.config.length_scale, s.speed, 0);
    request.noise_scale = s.noise_scale.value_or(v.config.noise_scale);
    request.noise_w = s.noise_w.value_or(v.config.noise_w);
    request.gain = static_cast<float>(s.volume_boost) / 100.0f;
    request.sentence_pause_ms = s.sentence_pause_ms;
    request.play = !ctx_->selftest;
    testing_name_ = v.display_name;
    if (!tester_.start(request, hwnd_, kTestDone)) {
        events_.status(L"The test of " + testing_name_ + L" failed: the test could not be started.");
        return;
    }
    events_.status(L"Testing " + testing_name_ + L"...");
}

void VoicePage::on_test_done(WPARAM generation) {
    if (!tester_.running() || generation != tester_.generation()) return;   // a test stopped meanwhile
    const VoiceTester::Result r = tester_.finish();
    last_test_samples_ = r.samples;
    switch (r.outcome) {
        case VoiceTester::Outcome::Finished: events_.status(L"Test of " + testing_name_ + L" finished."); break;
        case VoiceTester::Outcome::Stopped: events_.status(L"Test stopped."); break;
        case VoiceTester::Outcome::StartFailed:
            events_.status(L"The voice " + testing_name_ + L" could not start: " + r.error + L". Check the logs in %LOCALAPPDATA%\\Piper TTS\\logs.");
            break;
        case VoiceTester::Outcome::PlayFailed: events_.status(L"The test could not play: " + r.error + L"."); break;
        case VoiceTester::Outcome::Failed: events_.status(L"The test of " + testing_name_ + L" failed: " + r.error + L"."); break;
    }
}

void VoicePage::stop_test() {
    if (!tester_.running()) return;
    tester_.stop();
    events_.status(L"Test stopped.");
}

// Refresh (spec 3.3b): the voices folder scanned again, the selection kept on the same voice when it is still there
// (else the active voice, else the first row); the active voice itself does not change.
void VoicePage::refresh() {
    const int selected = selected_index();
    const std::wstring keep = selected >= 0 ? voices_[static_cast<size_t>(selected)].id : active_id_;
    reload_voices(keep);
    show_active(current_speaker());   // the speaker combo (and the voice's own noise values) as the voice's config reads now
    events_.changed();   // a speaker list that changed on disk may have moved the speaker: Apply follows what read() says
    std::wstring line = voices_.empty() ? std::wstring(kNoVoices)
                        : voices_.size() == 1 ? std::wstring(L"1 voice installed.")
                                              : std::to_wstring(voices_.size()) + L" voices installed.";
    if (!voices_.empty() && !find(active_id_)) line += L" " + std::wstring(kVoiceMissing);
    events_.status(line);
}

// The Get more voices dialog; a voice it downloaded is listed and selected, and can become the active voice at once.
void VoicePage::get_voices() {
    const HWND root = GetAncestor(hwnd_, GA_ROOT);
    std::wstring id;
    if (!show_download_dialog(root, ctx_->voices_dir, id)) return;
    reload_voices(id);
    const InstalledVoice* downloaded = find(id);
    if (!downloaded) return;   // the folder no longer lists it (removed from outside meanwhile)
    const std::wstring question = L"Use " + downloaded->display_name + L" now?";
    if (MessageBoxW(root, question.c_str(), kTitle, MB_YESNO | MB_ICONQUESTION) == IDYES) use_selected();
}

void VoicePage::add_voice() {
    const HWND root = GetAncestor(hwnd_, GA_ROOT);
    std::wstring file(32768, L'\0');
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = root;
    ofn.lpstrFilter = L"Piper voice (*.onnx)\0*.onnx\0";
    ofn.lpstrFile = file.data();
    ofn.nMaxFile = static_cast<DWORD>(file.size());
    ofn.lpstrTitle = L"Add voice files";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;
    file.resize(wcslen(file.c_str()));
    std::wstring id, error;
    if (add_voice_from_file(file, ctx_->voices_dir, id, error) != AddResult::Ok) {
        MessageBoxW(root, error.c_str(), kTitle, MB_OK | MB_ICONWARNING);
        return;
    }
    reload_voices(id);
    const InstalledVoice* added = find(id);
    const std::wstring question = L"The voice " + (added ? added->display_name : id) + L" was added. Use this voice now?";
    if (MessageBoxW(root, question.c_str(), kTitle, MB_YESNO | MB_ICONQUESTION) == IDYES) use_selected();
}

// Add voice from zip (spec 3.3b): tar.exe unpacks it, every voice in it is added as Add voice files adds one. The
// window stays responsive meanwhile (wait_responsive: painting, sent messages, screen readers).
void VoicePage::add_zip() {
    const HWND root = GetAncestor(hwnd_, GA_ROOT);
    std::wstring file(32768, L'\0');
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = root;
    ofn.lpstrFilter = L"Zip file (*.zip)\0*.zip\0";
    ofn.lpstrFile = file.data();
    ofn.nMaxFile = static_cast<DWORD>(file.size());
    ofn.lpstrTitle = L"Add voice from zip";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;
    file.resize(wcslen(file.c_str()));
    events_.status(L"Unpacking " + std::filesystem::path(file).filename().native() + L"...");
    const HCURSOR cursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    std::vector<std::wstring> added;
    std::wstring error;
    const bool ok = add_voices_from_zip(file, ctx_->voices_dir, [](HANDLE process) { return wait_responsive(process, 120000); }, added, error);
    SetCursor(cursor ? cursor : LoadCursorW(nullptr, IDC_ARROW));
    if (!ok) {
        MessageBoxW(root, error.c_str(), kTitle, MB_OK | MB_ICONWARNING);
        events_.status(L"Nothing was added.");
        return;
    }
    reload_voices(added.front());
    const std::wstring refused = error.empty() ? std::wstring() : L" " + error;   // a voice of the zip that was refused
    if (added.size() > 1) {
        events_.status(std::to_wstring(added.size()) + L" voices were added." + refused);
        return;
    }
    const InstalledVoice* voice = find(added.front());
    const std::wstring name = voice ? voice->display_name : added.front();
    events_.status(L"The voice " + name + L" was added." + refused);
    const std::wstring question = L"The voice " + name + L" was added. Use this voice now?";
    if (MessageBoxW(root, question.c_str(), kTitle, MB_YESNO | MB_ICONQUESTION) == IDYES) use_selected();
}

void VoicePage::remove_selected() {
    const HWND root = GetAncestor(hwnd_, GA_ROOT);
    const int selected = selected_index();
    if (selected < 0) return;
    const InstalledVoice voice = voices_[static_cast<size_t>(selected)];
    // The stored voice is read again: another settings window may have made this voice the one programs use.
    const std::wstring stored = load_user_settings(ctx_->settings_key.c_str()).active_voice;
    if (!removable(voice.id) || same_id(voice.id, stored.empty() ? ctx_->default_voice : stored)) {
        MessageBoxW(root, L"The active voice cannot be removed. Use another voice first.", kTitle, MB_OK | MB_ICONINFORMATION);
        return;
    }
    const std::wstring question = L"Remove the voice " + voice.display_name + L" (" + voice.language_label + L", " +
                                  voice.quality_label + L")? Its files are deleted from the voices folder.";
    if (MessageBoxW(root, question.c_str(), kTitle, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;
    // Stopping the host can take up to 5 s, and the files a moment longer: a wait cursor and a status line meanwhile,
    // and the window keeps painting and answering screen readers (wait_responsive).
    stop_test();   // a test may be speaking with it: its pipe closes first
    events_.status(L"Stopping the voice and removing its files...");
    const HCURSOR cursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    stop_host(ctx_->install_dir, voice.id);
    std::wstring error;
    bool removed = remove_voice(ctx_->voices_dir, voice.id, error);
    for (int attempt = 1; !removed && attempt < 10; ++attempt) {   // a host just told to stop may hold the model a moment
        wait_responsive(nullptr, 200);
        removed = remove_voice(ctx_->voices_dir, voice.id, error);
    }
    SetCursor(cursor ? cursor : LoadCursorW(nullptr, IDC_ARROW));
    reload_voices(removed ? active_id_ : voice.id);   // a voice that stays stays selected, for another try
    events_.status(L"The voice " + voice.display_name + (removed ? L" was removed." : L" could not be removed."));
    if (!removed) MessageBoxW(root, error.c_str(), kTitle, MB_OK | MB_ICONWARNING);
}

void VoicePage::open_folder() {
    const HWND root = GetAncestor(hwnd_, GA_ROOT);
    const bool opened = directory_exists(ctx_->voices_dir) &&
        reinterpret_cast<INT_PTR>(ShellExecuteW(root, L"open", ctx_->voices_dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
    if (!opened) MessageBoxW(root, (L"The voices folder " + ctx_->voices_dir + L" could not be opened.").c_str(), kTitle, MB_OK | MB_ICONWARNING);
}

int VoicePage::selected_index() const {
    const int row = ListView_GetNextItem(item(IDC_VOICE_LIST), -1, LVNI_SELECTED);
    return row >= 0 && static_cast<size_t>(row) < voices_.size() ? row : -1;
}

// The speaker the combo shows; as stored while it is disabled (single-speaker voices; the host clamps the id).
int VoicePage::current_speaker() const {
    const HWND combo = item(IDC_SPEAKER);
    const int selected = ComboBox_GetCurSel(combo);
    return IsWindowEnabled(combo) && selected >= 0 ? static_cast<int>(ComboBox_GetItemData(combo, selected)) : saved_.speaker_id;
}

// Neither the voice the window will apply nor the one programs use now.
bool VoicePage::removable(const std::wstring& id) const { return !same_id(id, active_id_) && !same_id(id, saved_.active_voice); }

const InstalledVoice* VoicePage::find(const std::wstring& id) const {
    const auto it = std::find_if(voices_.begin(), voices_.end(), [&](const InstalledVoice& v) { return same_id(v.id, id); });
    return it == voices_.end() ? nullptr : &*it;
}

const VoiceConfig& VoicePage::active_config() const {
    static const VoiceConfig defaults;
    const InstalledVoice* v = find(active_id_);
    return v ? v->config : defaults;
}

} // namespace piper_sapi::settings
