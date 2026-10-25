# Piper TTS SAPI 5 Voice Implementation Plan (part 3 of 3: settings window, downloader, installer, release)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Read part 1 (`2026-10-25-piper-sapi5-voice.md`) for the goal, global constraints and file map; everything there applies here.

---

### Task 7: Settings window: voices, speaker, speed, volume boost, advanced, speech text tab, test, default voice

(Amended 2026-10-25: two tabs, the volume boost slider and the Speech text tab editing `lexicon.json` from Task 6b, spec §3.3 and §3.4a.)

**Files:**
- Create: `src/settings/CMakeLists.txt`, `src/settings/main.cpp`, `src/settings/voices_model.h`, `src/settings/voices_model.cpp`, `src/settings/main_dialog.h`, `src/settings/main_dialog.cpp`, `src/settings/voice_page.h`, `src/settings/voice_page.cpp` (the Voice tab's controls), `src/settings/text_page.h`, `src/settings/text_page.cpp` (the Speech text tab: replacements list, swear filter, links, numbers; the Add/Edit replacement dialog and the word-list dialog), `src/settings/speak_test.h`, `src/settings/speak_test.cpp`, `src/settings/resource.h`, `src/settings/settings.rc`, `src/settings/app.manifest`, `tests/unit/test_voices_model.cpp`
- Modify: `CMakeLists.txt` (drop the `EXISTS` guards), `tests/CMakeLists.txt` (x64 unit tests link `voices_model.cpp` directly: list it as a source of `unit_tests` under `if(PIPER_X64)`), `build.py` (`cmd_test` runs the self-test)

**Interfaces:**
- Consumes: `VoiceConfig`/`load_voice_config`/`phoneme_type_supported`, `UserSettings` (incl. `volume_boost`) + `load/save_user_settings`, `load_machine_settings`, `default_voice_is_piper`/`set_default_voice_to_piper`, `TextRules`/`default_censor_words`/`LinkMode` and `load_lexicon`/`save_lexicon`/`lexicon_path` (Task 6b), `HostClient::send_shutdown` path via `PiperSapiHost.exe --shutdown`, `rate_factor`, paths helpers.
- Produces: `PiperVoiceSettings.exe` command line: `[--parent <hwnd>] [--voices-dir <dir>] [--install-dir <dir>] [--settings-key <HKCU subkey>] [--selftest] [--set-default]`; Task 8 adds the "Get more voices..." button handler (`IDC_GET_VOICES`) which this task leaves showing a message box "Coming in the next step".

`src/settings/voices_model.h`:
```cpp
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "voice_config.h"

namespace piper_sapi::settings {

struct InstalledVoice {
    std::wstring id;                 // file stem, e.g. en_GB-northern_english_male-medium
    std::wstring onnx_path, config_path, model_card_path;   // model_card_path may be empty
    VoiceConfig config;
    uint64_t size_bytes = 0;         // of the .onnx
    std::wstring display_name;       // "Northern English Male"
    std::wstring language_label;     // "English (United Kingdom)" or the raw code
    std::wstring quality_label;      // "Medium"
};

// Every <id>.onnx in voices_dir that has a readable <id>.onnx.json beside it, sorted by language label then name.
std::vector<InstalledVoice> scan_voices(const std::wstring& voices_dir);
// "en_GB-northern_english_male-medium" -> "Northern English Male"; ids without two dashes -> the id itself.
std::wstring pretty_voice_name(const std::wstring& id);
// "en_GB" -> "English (United Kingdom)" through GetLocaleInfoEx(LOCALE_SLOCALIZEDDISPLAYNAME); unknown -> the code.
std::wstring language_label(const std::string& code);
std::wstring quality_label(const std::string& quality);     // "x_low"->"Very low", "low"->"Low", "medium"->"Medium", "high"->"High"
std::wstring format_size(uint64_t bytes);                   // "63.2 MB"

enum class AddResult { Ok, NoConfig, Unsupported, Exists, CopyFailed };
// Copies <stem>.onnx, <stem>.onnx.json (and MODEL_CARD / <stem>.MODEL_CARD if present) into voices_dir.
AddResult add_voice_from_file(const std::wstring& onnx_path, const std::wstring& voices_dir, std::wstring& new_id, std::wstring& error);
bool remove_voice(const std::wstring& voices_dir, const std::wstring& id, std::wstring& error);   // deletes the files of that id

} // namespace piper_sapi::settings
```

`src/settings/speak_test.h`:
```cpp
#pragma once
#include <string>
struct ISpVoice;
namespace piper_sapi::settings {
// Speaks through SAPI with the Piper TTS token, so the test exercises the installed engine, the host and
// the settings just written. One instance per dialog; create on the UI thread (STA).
class SpeakTester {
public:
    ~SpeakTester();
    bool speak(const std::wstring& text, std::wstring& error);   // async; error when the token is missing
    void stop();
    bool speaking() const;
private:
    ISpVoice* voice_ = nullptr;
    bool ensure_voice(std::wstring& error);
};
}
```

- [ ] **Step 1: Write the failing unit tests for the model**

`tests/unit/test_voices_model.cpp`:
```cpp
#include <doctest.h>
#include <filesystem>
#include <fstream>
#include "voices_model.h"

using namespace piper_sapi::settings;

TEST_CASE("the repo's voices folder lists the bundled voice") {
    const auto voices = scan_voices((std::filesystem::path(TEST_REPO_ROOT) / L"voices").wstring());
    REQUIRE(voices.size() >= 1);
    const auto it = std::find_if(voices.begin(), voices.end(), [](const InstalledVoice& v) { return v.id == L"en_GB-northern_english_male-medium"; });
    REQUIRE(it != voices.end());
    CHECK(it->display_name == L"Northern English Male");
    CHECK(it->language_label.find(L"English") != std::wstring::npos);
    CHECK(it->quality_label == L"Medium");
    CHECK(it->config.sample_rate == 22050);
    CHECK(it->size_bytes > 50'000'000);
    CHECK(!it->model_card_path.empty());
}

TEST_CASE("names, labels, sizes") {
    CHECK(pretty_voice_name(L"en_US-lessac-high") == L"Lessac");
    CHECK(pretty_voice_name(L"de_DE-thorsten_emotional-medium") == L"Thorsten Emotional");
    CHECK(pretty_voice_name(L"weird") == L"weird");
    CHECK(language_label("en_GB").find(L"English") != std::wstring::npos);
    CHECK(language_label("xx_YY") == L"xx_YY");
    CHECK(quality_label("x_low") == L"Very low");
    CHECK(format_size(63'201'294) == L"63.2 MB");
    CHECK(format_size(900) == L"900 bytes");
}

TEST_CASE("adding and removing voice files") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_model";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / L"src");
    std::filesystem::create_directories(dir / L"dst");
    { std::ofstream(dir / L"src" / L"zz_ZZ-test-low.onnx") << "model"; }
    { std::ofstream(dir / L"src" / L"zz_ZZ-test-low.onnx.json") << R"({"audio":{"sample_rate":16000},"num_speakers":1,"phoneme_type":"espeak"})"; }
    { std::ofstream(dir / L"src" / L"MODEL_CARD") << "card"; }
    std::wstring id, err;
    CHECK(add_voice_from_file((dir / L"src" / L"zz_ZZ-test-low.onnx").wstring(), (dir / L"dst").wstring(), id, err) == AddResult::Ok);
    CHECK(id == L"zz_ZZ-test-low");
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-test-low.onnx.json"));
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-test-low.MODEL_CARD"));
    CHECK(add_voice_from_file((dir / L"src" / L"zz_ZZ-test-low.onnx").wstring(), (dir / L"dst").wstring(), id, err) == AddResult::Exists);
    { std::ofstream(dir / L"src" / L"zh_CN-x-medium.onnx") << "model"; }
    { std::ofstream(dir / L"src" / L"zh_CN-x-medium.onnx.json") << R"({"audio":{"sample_rate":22050},"phoneme_type":"pinyin"})"; }
    CHECK(add_voice_from_file((dir / L"src" / L"zh_CN-x-medium.onnx").wstring(), (dir / L"dst").wstring(), id, err) == AddResult::Unsupported);
    { std::ofstream(dir / L"src" / L"lonely.onnx") << "model"; }
    CHECK(add_voice_from_file((dir / L"src" / L"lonely.onnx").wstring(), (dir / L"dst").wstring(), id, err) == AddResult::NoConfig);
    CHECK(scan_voices((dir / L"dst").wstring()).size() == 1);
    CHECK(remove_voice((dir / L"dst").wstring(), L"zz_ZZ-test-low", err));
    CHECK(scan_voices((dir / L"dst").wstring()).empty());
}
```

- [ ] **Step 2: Build to see them fail, implement voices_model.cpp**

Implementation notes: `scan_voices` uses `std::filesystem::directory_iterator`; for each `.onnx` whose stem's `.onnx.json` loads, fill the struct (`MODEL_CARD` lookup: `<id>.MODEL_CARD`, then `MODEL_CARD` in the same folder only if exactly one voice lives there). `pretty_voice_name`: take the text between the first and the last `-`, replace `_` with spaces, capitalize each word. `language_label`: `code` with `_` → `-`, `GetLocaleInfoEx(name, LOCALE_SLOCALIZEDDISPLAYNAME, buf, n)`; if it fails (unknown locale), return the code; also guard against Windows returning the code itself for unknown names (compare case-insensitively). `format_size`: `< 1024` → "N bytes", `< 1 MB` → "%.0f KB", else "%.1f MB" (GB when ≥ 1024 MB). `add_voice_from_file`: derive stem; config must exist; `load_voice_config` must succeed and `phoneme_type_supported`; destination must not already have the `.onnx` (Exists); `CopyFileW` for the three files (MODEL_CARD: prefer `<stem>.MODEL_CARD`, else `MODEL_CARD` beside the source), destination card named `<stem>.MODEL_CARD`; on a failed copy, delete what was copied and report CopyFailed with the Win32 error.

Run `python build.py build && python build.py test` → 33 cases pass on x64 (the x86 run excludes this file), `ALL TESTS PASSED`.

- [ ] **Step 3: Resources, manifest, main**

`src/settings/resource.h` (ids; the tab pages are child dialogs `IDD_PAGE_VOICE` and `IDD_PAGE_TEXT` hosted in the main dialog's tab control `IDC_TABS`):
```c
#define IDD_MAIN 100
#define IDD_DOWNLOAD 101
#define IDD_PAGE_VOICE 102
#define IDD_PAGE_TEXT 103
#define IDD_REPLACEMENT 104
#define IDD_WORDLIST 105
#define IDC_TABS 1200
#define IDC_BOOST_LABEL 1210
#define IDC_BOOST 1211
#define IDC_BOOST_VALUE 1212
#define IDC_BOOST_RESET 1213
#define IDC_REPL_LIST 1220
#define IDC_REPL_ADD 1221
#define IDC_REPL_EDIT 1222
#define IDC_REPL_REMOVE 1223
#define IDC_CENSOR_ENABLE 1230
#define IDC_CENSOR_WORD 1231
#define IDC_CENSOR_EDITLIST 1232
#define IDC_LINKS_LABEL 1240
#define IDC_LINKS 1241
#define IDC_NUMBERS 1250
#define IDC_REPL_FROM_LABEL 1260
#define IDC_REPL_FROM 1261
#define IDC_REPL_TO_LABEL 1262
#define IDC_REPL_TO 1263
#define IDC_REPL_WHOLE 1264
#define IDC_WORDS 1270
#define IDC_WORDS_RESTORE 1271
#define IDI_APP 1
#define IDC_VOICE_LIST 1001
#define IDC_USE_VOICE 1002
#define IDC_GET_VOICES 1003
#define IDC_ADD_VOICE 1004
#define IDC_REMOVE_VOICE 1005
#define IDC_OPEN_FOLDER 1006
#define IDC_ACTIVE_LABEL 1007
#define IDC_SPEAKER_LABEL 1010
#define IDC_SPEAKER 1011
#define IDC_SPEED_LABEL 1020
#define IDC_SPEED 1021
#define IDC_SPEED_VALUE 1022
#define IDC_SPEED_RESET 1023
#define IDC_ADV_GROUP 1030
#define IDC_NOISE_DEFAULT 1031
#define IDC_NOISE_SCALE_LABEL 1032
#define IDC_NOISE_SCALE 1033
#define IDC_NOISE_W_LABEL 1034
#define IDC_NOISE_W 1035
#define IDC_PAUSE_LABEL 1036
#define IDC_PAUSE 1037
#define IDC_PAUSE_SPIN 1038
#define IDC_TEST_GROUP 1040
#define IDC_TEST_TEXT 1041
#define IDC_SPEAK 1042
#define IDC_STOP 1043
#define IDC_DEFAULT_VOICE 1050
#define IDC_STATUS 1060
#define IDC_APPLY 1070
#define IDC_LANG_FILTER_LABEL 1101
#define IDC_LANG_FILTER 1102
#define IDC_CATALOG_LIST 1103
#define IDC_DETAILS 1104
#define IDC_DOWNLOAD 1105
#define IDC_PROGRESS 1106
#define IDC_DL_STATUS 1107
#define IDC_DL_CANCEL 1108
```
`src/settings/settings.rc`: `#include <windows.h>`, `#include <commctrl.h>`, `#include "resource.h"`, `#include "version.h"`; `IDI_APP ICON "piper.ico"` (the icon file is created in Task 9; until then use a copy of any `.ico`, e.g. generate it first with the Task 9 script `tools/make_icon.py`, which has no dependencies — do that now); a `VS_VERSION_INFO` block like the engine's with `FileDescription "Piper TTS Voice Settings"`; and the dialogs. `IDD_MAIN` as `DIALOGEX 0, 0, 420, 400` with `STYLE DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU`, `CAPTION "Piper TTS Voice Settings"`, `FONT 9, "Segoe UI"`, and in tab order:
```
LTEXT "&Installed voices:", -1, 8, 8, 200, 10
CONTROL "", IDC_VOICE_LIST, WC_LISTVIEW, LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER | WS_TABSTOP, 8, 20, 404, 90
PUSHBUTTON "&Use selected voice", IDC_USE_VOICE, 8, 114, 90, 14
PUSHBUTTON "&Get more voices...", IDC_GET_VOICES, 102, 114, 90, 14
PUSHBUTTON "&Add voice files...", IDC_ADD_VOICE, 196, 114, 80, 14
PUSHBUTTON "&Remove voice", IDC_REMOVE_VOICE, 280, 114, 64, 14
PUSHBUTTON "Open &folder", IDC_OPEN_FOLDER, 348, 114, 64, 14
LTEXT "Active voice: (none)", IDC_ACTIVE_LABEL, 8, 134, 404, 10
LTEXT "S&peaker:", IDC_SPEAKER_LABEL, 8, 152, 60, 10
COMBOBOX IDC_SPEAKER, 70, 150, 200, 120, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP
LTEXT "&Speed:", IDC_SPEED_LABEL, 8, 172, 60, 10
CONTROL "", IDC_SPEED, TRACKBAR_CLASS, TBS_HORZ | TBS_AUTOTICKS | TBS_TOOLTIPS | WS_TABSTOP, 70, 168, 200, 20
LTEXT "Normal", IDC_SPEED_VALUE, 276, 172, 70, 10
PUSHBUTTON "R&eset", IDC_SPEED_RESET, 348, 170, 64, 14
GROUPBOX "Advanced", IDC_ADV_GROUP, 8, 194, 404, 86
AUTOCHECKBOX "Use the &voice's own expressiveness settings", IDC_NOISE_DEFAULT, 16, 208, 300, 10
LTEXT "Expressiveness (&noise scale):", IDC_NOISE_SCALE_LABEL, 16, 226, 120, 10
CONTROL "", IDC_NOISE_SCALE, TRACKBAR_CLASS, TBS_HORZ | TBS_TOOLTIPS | WS_TABSTOP, 140, 222, 200, 20
LTEXT "Timing variation (noise &w):", IDC_NOISE_W_LABEL, 16, 246, 120, 10
CONTROL "", IDC_NOISE_W, TRACKBAR_CLASS, TBS_HORZ | TBS_TOOLTIPS | WS_TABSTOP, 140, 242, 200, 20
LTEXT "Pause between sentences (&ms):", IDC_PAUSE_LABEL, 16, 266, 120, 10
EDITTEXT IDC_PAUSE, 140, 263, 50, 13, ES_NUMBER
CONTROL "", IDC_PAUSE_SPIN, UPDOWN_CLASS, UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_AUTOBUDDY, 0, 0, 10, 13
GROUPBOX "Test", IDC_TEST_GROUP, 8, 286, 404, 44
EDITTEXT IDC_TEST_TEXT, 16, 300, 300, 13, ES_AUTOHSCROLL
PUSHBUTTON "Spea&k", IDC_SPEAK, 320, 299, 42, 14
PUSHBUTTON "S&top", IDC_STOP, 366, 299, 42, 14
AUTOCHECKBOX "Use Piper TTS as the &default Windows voice", IDC_DEFAULT_VOICE, 8, 338, 300, 10
LTEXT "", IDC_STATUS, 8, 354, 404, 20
DEFPUSHBUTTON "OK", IDOK, 258, 380, 50, 14
PUSHBUTTON "Cancel", IDCANCEL, 312, 380, 50, 14
PUSHBUTTON "A&pply", IDC_APPLY, 366, 380, 50, 14
```
(`IDD_DOWNLOAD` is added in Task 8.) The static before each control carries the accessible name for screen readers; keep that order.

**Tabs (amendment).** The main dialog hosts a tab control `IDC_TABS` (`WC_TABCONTROL`, `WS_TABSTOP`) above the Test group; items 1–4 above move into the child dialog `IDD_PAGE_VOICE` (`WS_CHILD | DS_CONTROL`, created with `CreateDialogParamW` and positioned in the tab's display area) with one addition after Speed:
```
LTEXT "Volume &boost:", IDC_BOOST_LABEL, 8, 192, 60, 10
CONTROL "", IDC_BOOST, TRACKBAR_CLASS, TBS_HORZ | TBS_AUTOTICKS | TBS_TOOLTIPS | WS_TABSTOP, 70, 188, 200, 20
LTEXT "100%", IDC_BOOST_VALUE, 276, 192, 70, 10
PUSHBUTTON "Rese&t", IDC_BOOST_RESET, 348, 190, 64, 14
```
(range 0..200, tick every 25, page size 10; the value label shows "<n>%", "Off" at 0). The second page `IDD_PAGE_TEXT` ("Speech text"):
```
LTEXT "&Replacements (say the second instead of the first):", -1, 8, 8, 300, 10
CONTROL "", IDC_REPL_LIST, WC_LISTVIEW, LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER | WS_TABSTOP, 8, 20, 404, 70
PUSHBUTTON "&Add...", IDC_REPL_ADD, 8, 94, 50, 14
PUSHBUTTON "&Edit...", IDC_REPL_EDIT, 62, 94, 50, 14
PUSHBUTTON "Re&move", IDC_REPL_REMOVE, 116, 94, 50, 14
AUTOCHECKBOX "Replace s&wear words with:", IDC_CENSOR_ENABLE, 8, 116, 120, 10
EDITTEXT IDC_CENSOR_WORD, 132, 114, 80, 13, ES_AUTOHSCROLL
PUSHBUTTON "Edit word &list...", IDC_CENSOR_EDITLIST, 220, 113, 80, 14
LTEXT "Web lin&ks:", IDC_LINKS_LABEL, 8, 136, 60, 10
COMBOBOX IDC_LINKS, 70, 134, 160, 80, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP
AUTOCHECKBOX "Speak &numbers the Piper TTS way: 0 to 99 as words, three digits split (934 = nine thirty four), four or more digit by digit. English voices only.", IDC_NUMBERS, 8, 154, 404, 20, BS_MULTILINE
```
Columns of `IDC_REPL_LIST`: Instead of (150), Say (200), Whole word (50). `IDD_REPLACEMENT` ("Replacement"): `LTEXT "&Instead of:"`/`EDITTEXT IDC_REPL_FROM`, `LTEXT "&Say:"`/`EDITTEXT IDC_REPL_TO`, `AUTOCHECKBOX "&Whole word only" IDC_REPL_WHOLE`, OK (disabled while either edit is empty), Cancel. `IDD_WORDLIST` ("Swear words"): `LTEXT "One word per line:"`, `EDITTEXT IDC_WORDS` multi-line with `ES_MULTILINE | ES_WANTRETURN | WS_VSCROLL`, `PUSHBUTTON "&Restore default list" IDC_WORDS_RESTORE`, OK, Cancel. Links combo entries in order: "Say the site name", "Say 'link'", "Skip links", "Read in full" (= `LinkMode::Site/Link/Skip/Full`). The Speech text page loads `load_lexicon(lexicon_path())` on init (defaults on a missing file; a malformed file shows its error in the status line and starts from defaults) and `apply()` writes it with `save_lexicon` only when the rules changed (`TextRules::operator==`); an empty censor word falls back to "bleep". Keyboard: Ctrl+Tab / Ctrl+Shift+Tab switch pages (handle `WM_NOTIFY` `TCN_SELCHANGE` and translate the accelerators in the message loop or via `IsDialogMessage` on the page); every control on both pages is reachable by Tab.

Self-test additions: on the Voice page set the boost trackbar to 150 and after Apply read `volume_boost == 150` from `--settings-key`; on the Speech text page, with `--lexicon <path>` pointing into `%TEMP%\piper_sapi_tests\`, add a replacement through the model function the Add dialog calls, Apply, and `load_lexicon` must return it; delete both test artefacts at the end. (`--lexicon <path>` is a new command-line override, default `lexicon_path()`.)

`src/settings/app.manifest`:
```xml
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <assemblyIdentity version="1.0.0.0" processorArchitecture="amd64" name="PiperTTS.VoiceSettings" type="win32"/>
  <description>Piper TTS Voice Settings</description>
  <dependency><dependentAssembly><assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls" version="6.0.0.0" processorArchitecture="*" publicKeyToken="6595b64144ccf1df" language="*"/></dependentAssembly></dependency>
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges><requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges></security></trustInfo>
  <application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings>
    <dpiAwareness xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">PerMonitorV2</dpiAwareness>
    <dpiAware xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">true</dpiAware>
  </windowsSettings></application>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1"><application>
    <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>
  </application></compatibility>
</assembly>
```
`src/settings/CMakeLists.txt`:
```cmake
add_executable(PiperVoiceSettings WIN32 main.cpp voices_model.cpp main_dialog.cpp speak_test.cpp settings.rc app.manifest)
target_include_directories(PiperVoiceSettings PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(PiperVoiceSettings PRIVATE piper_common sapi ole32 oleaut32 comctl32 shell32 shlwapi user32 gdi32 comdlg32)
target_link_options(PiperVoiceSettings PRIVATE /ENTRY:wWinMainCRTStartup)
```
(CMake merges a `.manifest` listed as a source into the executable with the MSVC toolchain.)

`main.cpp`: `wWinMain`: `CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)`; `InitCommonControlsEx` with `ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES | ICC_UPDOWN_CLASS | ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES`; parse the command line (`CommandLineToArgvW`); build a `DialogContext { std::wstring voices_dir, install_dir, settings_key = kUserSettingsKey; HWND parent; bool selftest; }` where `voices_dir`/`install_dir` default from `load_machine_settings()` and, when that is missing (dev run without a token), from the exe's grandparent folder (`<root>\voices` does not exist there, so the dialog shows "No voices found" rather than failing); `--set-default` → `set_default_voice_to_piper(true)` and exit 0; otherwise `DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_MAIN), ctx.parent, MainDialogProc, (LPARAM)&ctx)`; return the self-test result or 0.

- [ ] **Step 4: Implement main_dialog.cpp**

State: `struct MainDialog { DialogContext ctx; HWND hwnd; std::vector<InstalledVoice> voices; UserSettings settings, saved; std::wstring active_id; SpeakTester tester; bool default_checked_at_start; }`.

`WM_INITDIALOG`: set the icon (`IDI_APP`); list view columns (Voice 150, Language 110, Quality 55, Speakers 55, Size 60) with `LVS_EX_FULLROWSELECT | LVS_EX_LABELTIP`; `reload_voices()`; `settings = load_user_settings(ctx.settings_key)`; `active_id = settings.active_voice.empty() ? machine.default_voice : settings.active_voice`; if the active voice is not installed and the list is not empty → status "The selected voice is missing; pick one and press Use selected voice." and `active_id` = first voice; `apply_settings_to_controls()`: speed trackbar `TBM_SETRANGE(-10, 10)`, `TBM_SETPOS`, `TBM_SETTICFREQ 5`; speed text via `rate_factor` ("Normal" at 0, otherwise "%.1fx faster"/"slower"); speaker combo filled from the active voice's `speaker_id_map` (sorted by id; "Speaker N" when the map is empty but `num_speakers > 1`), enabled only when `num_speakers > 1`; noise trackbars range 0..100 (value × 100), enabled when `IDC_NOISE_DEFAULT` is unchecked; `IDC_NOISE_DEFAULT` checked when both optionals are empty; pause edit + spin range 0..5000; test text "Hello, I am Piper TTS, a free neural voice for Windows."; default-voice check box from `default_voice_is_piper()`; `IDC_REMOVE_VOICE` disabled while the selection is the active voice; `update_dirty()` enables Apply only when something differs from `saved`.

Commands:
- `IDC_USE_VOICE` / `NM_DBLCLK` on the list: `active_id = selected id`, refresh the active label, speaker combo, noise defaults from the new voice (when "voice's own" is checked), mark dirty.
- `IDC_GET_VOICES`: `MessageBoxW(hwnd, L"Coming in the next step.", ...)` (Task 8 replaces this).
- `IDC_ADD_VOICE`: `GetOpenFileNameW` filter "Piper voice (*.onnx)"; `add_voice_from_file`; messages per `AddResult` ("That voice needs a phonemizer Piper TTS does not include (phoneme type: X)."; "The .onnx.json file was not found beside the model."); on Ok reload and select it, ask "Use this voice now?" (`MB_YESNO`).
- `IDC_REMOVE_VOICE`: confirm; `PiperSapiHost.exe --shutdown --voice <id>` (run hidden, wait up to 5 s) so the model file is not locked; `remove_voice`; reload.
- `IDC_OPEN_FOLDER`: `ShellExecuteW(hwnd, L"open", voices_dir, ...)`.
- `IDC_SPEED` (`WM_HSCROLL` from it): update the value text, mark dirty; `IDC_SPEED_RESET`: position 0.
- `IDC_NOISE_DEFAULT`: enable/disable the two trackbars; when checked, set them to the active voice's config values; mark dirty.
- `IDC_SPEAK`: `apply()` first (so the engine reads what the user sees), then `tester.speak(text, err)`; on error show it in `IDC_STATUS`. `IDC_STOP`: `tester.stop()`.
- `IDC_APPLY`: `apply()`; `IDOK`: `apply()` then `EndDialog(IDOK)`; `IDCANCEL`: `EndDialog(IDCANCEL)` (nothing written).
- `apply()`: read controls into `settings` (`active_voice = active_id`, speaker, speed, optionals when the check box is unchecked, pause, debug unchanged), `save_user_settings(settings, ctx.settings_key)`; default-voice checkbox → `set_default_voice_to_piper(checked)` only when it changed; `saved = settings`; status "Settings saved. Programs pick up the new voice with their next sentence."; `update_dirty()`.
- `WM_CLOSE` → `IDCANCEL`.

`speak_test.cpp`: `ensure_voice`: `CoCreateInstance(CLSID_SpVoice)`; `SpEnumTokens(SPCAT_VOICES, L"Name=Piper TTS", nullptr, &en)`, `en->Next(1, &tok, nullptr)`; `voice_->SetVoice(tok)`; error "Piper TTS is not registered as a Windows voice. Run the installer again." when not found. `speak`: `voice_->Speak(text, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr)`. `stop`: `voice_->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr)`. `speaking`: `GetStatus` → `dwRunningState == SPRS_IS_SPEAKING`.

Self-test (`--selftest`, used by `build.py test`): instead of `DialogBoxParamW`, `CreateDialogParamW` the same dialog (hidden), then: assert the list row count equals `scan_voices(ctx.voices_dir).size()`; assert a row is selected and the active label is not "(none)"; set the speed trackbar to 4 and the pause edit to 123, send `IDC_APPLY`, then `load_user_settings(ctx.settings_key)` must read `speed == 4`, `sentence_pause_ms == 123`, `active_voice == active_id`; `delete_user_settings(ctx.settings_key)`; destroy the dialog; exit code 0 on success, 1 otherwise (messages via `OutputDebugStringW` and a `MessageBox`-free path). `build.py cmd_test` addition (after the host test):
```python
    settings_exe = BUILD / "x64" / "src" / "settings" / "PiperVoiceSettings.exe"
    if settings_exe.exists():
        rc = subprocess.call([str(settings_exe), "--selftest", "--voices-dir", str(ROOT / "voices"), "--install-dir", str(STAGE),
                              "--settings-key", r"Software\Piper TTS Test\SAPI"], timeout=120)
        if rc != 0:
            sys.exit(f"PiperVoiceSettings --selftest failed with {rc}")
        print("settings self-test passed")
```

- [ ] **Step 5: Build, run the self-test, open the window by hand**

Run: `python build.py build && python build.py test` → `settings self-test passed`, `ALL TESTS PASSED`.
Then `python build.py stage` and open the real thing: `dist\stage\bin\PiperVoiceSettings.exe` (dev registration from Task 5 is still active, so Speak works). Walk the checklist: Tab reaches every control in the listed order; the list shows the bundled voice as active; Speed moves and the label changes; Speak talks, Stop stops; OK writes `HKCU\Software\Piper TTS\SAPI`; the Speech control panel (`control /name Microsoft.TextToSpeech`) shows Piper TTS with an enabled Settings... button that opens this window modally and Preview Voice speaks. Fix what fails before committing.

- [ ] **Step 6: Commit**

```bash
git add CMakeLists.txt build.py src/settings tests
git commit -m "Settings window: voices list, speaker, speed, advanced, test, default voice; self-test"
```

---

### Task 8: Get more voices: catalogue, downloader, download dialog

**Files:**
- Create: `src/settings/catalog.h`, `src/settings/catalog.cpp`, `src/settings/downloader.h`, `src/settings/downloader.cpp`, `src/settings/download_dialog.h`, `src/settings/download_dialog.cpp`, `tests/unit/test_catalog.cpp`, `tests/data/voices.json` (copy of `downloads/voices.json`, 283 KB, committed)
- Modify: `src/settings/CMakeLists.txt`, `src/settings/settings.rc` (IDD_DOWNLOAD), `src/settings/main_dialog.cpp` (`IDC_GET_VOICES` opens the dialog), `tests/CMakeLists.txt` (x64: add `catalog.cpp`, `downloader.cpp` sources and `winhttp bcrypt` libs to `unit_tests`)

**Interfaces:**

`src/settings/catalog.h`:
```cpp
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace piper_sapi::settings {

constexpr wchar_t kCatalogUrl[] = L"https://huggingface.co/rhasspy/piper-voices/resolve/main/voices.json";
constexpr wchar_t kCatalogBaseUrl[] = L"https://huggingface.co/rhasspy/piper-voices/resolve/main/";

struct CatalogFile { std::string path; uint64_t size_bytes = 0; std::string md5; };
struct CatalogVoice {
    std::string key;                 // "en_GB-northern_english_male-medium"
    std::string name;                // "northern_english_male"
    std::string language_code, language_family, language_name_english, country_english;
    std::string quality;             // x_low, low, medium, high
    int num_speakers = 1;
    std::vector<CatalogFile> files;  // the .onnx, .onnx.json and MODEL_CARD entries
    uint64_t total_bytes = 0;
    std::wstring slug;               // ASCII-safe local id (see slug_for_key)
};

bool parse_catalog(const std::string& json_text, std::vector<CatalogVoice>& out, std::string& error);  // sorted by language_name_english, country_english, name, quality rank
// Local id for a catalogue key: Unicode NFD, combining marks dropped, every remaining character outside
// [A-Za-z0-9._-] replaced by '_'. "pt_PT-tugão-medium" -> "pt_PT-tugao-medium".
std::wstring slug_for_key(const std::string& key);
// Voices whose phonemizer libpiper 1.8.0 lacks (he_IL-saspeech, ja_JP-hi_fi_captain, lt_LT-reginute1,
// lt_LT-ingute, th_TH-tsync2, zh_CN-chaowen, zh_CN-xiao_ya) are hidden.
bool catalog_voice_supported(const CatalogVoice& v);
std::wstring catalog_file_url(const std::string& path);   // kCatalogBaseUrl + path percent-encoded (UTF-8 bytes; A-Z a-z 0-9 - . _ ~ / kept)
// "<slug>.onnx", "<slug>.onnx.json" or "<slug>.MODEL_CARD" by the file's name; other files -> empty.
std::wstring local_name_for(const CatalogVoice& v, const CatalogFile& f);
std::vector<std::string> language_families(const std::vector<CatalogVoice>&);   // sorted unique "name_english" of families, for the filter

} // namespace piper_sapi::settings
```

`src/settings/downloader.h`:
```cpp
#pragma once
#include <windows.h>
#include <functional>
#include <string>

namespace piper_sapi::settings {

std::string md5_hex(const void* data, size_t size);   // lowercase hex, via BCrypt

class Downloader {
public:
    enum class Result { Ok, Cancelled, HttpError, NetworkError, WriteError, ChecksumMismatch };
    // Called from the download thread; return false to cancel. total is 0 when unknown.
    using Progress = std::function<bool(uint64_t received, uint64_t total)>;
    Result fetch_to_memory(const std::wstring& url, std::string& body, std::wstring& error, DWORD timeout_ms = 20000);
    // Streams to dest_path + ".part", verifies the MD5 when expected_md5 is non-empty, then renames over dest_path.
    Result fetch_to_file(const std::wstring& url, const std::wstring& dest_path, const std::string& expected_md5, const Progress& progress, std::wstring& error);
};

} // namespace piper_sapi::settings
```

- [ ] **Step 1: Write the failing tests**

Copy `downloads/voices.json` to `tests/data/voices.json`. `tests/unit/test_catalog.cpp`:
```cpp
#include <doctest.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "catalog.h"
#include "downloader.h"

using namespace piper_sapi::settings;

static std::vector<CatalogVoice> load_catalog() {
    std::ifstream in(std::filesystem::path(TEST_REPO_ROOT) / L"tests" / L"data" / L"voices.json", std::ios::binary);
    std::stringstream ss; ss << in.rdbuf();
    std::vector<CatalogVoice> v; std::string err;
    REQUIRE_MESSAGE(parse_catalog(ss.str(), v, err), err);
    return v;
}

TEST_CASE("the catalogue parses and the bundled voice is in it") {
    const auto v = load_catalog();
    CHECK(v.size() >= 150);
    const auto it = std::find_if(v.begin(), v.end(), [](const CatalogVoice& c) { return c.key == "en_GB-northern_english_male-medium"; });
    REQUIRE(it != v.end());
    CHECK(it->name == "northern_english_male"); CHECK(it->language_code == "en_GB"); CHECK(it->language_family == "en");
    CHECK(it->language_name_english == "English"); CHECK(it->country_english == "Great Britain");
    CHECK(it->quality == "medium"); CHECK(it->num_speakers == 1);
    CHECK(it->files.size() == 3);
    const auto onnx = std::find_if(it->files.begin(), it->files.end(), [](const CatalogFile& f) { return f.path.ends_with(".onnx"); });
    REQUIRE(onnx != it->files.end());
    CHECK(onnx->size_bytes == 63201294); CHECK(onnx->md5.size() == 32);
    CHECK(it->total_bytes > onnx->size_bytes);
    CHECK(it->slug == L"en_GB-northern_english_male-medium");
    CHECK(local_name_for(*it, *onnx) == L"en_GB-northern_english_male-medium.onnx");
    CHECK(catalog_file_url(onnx->path) == L"https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_GB/northern_english_male/medium/en_GB-northern_english_male-medium.onnx");
    CHECK(language_families(v).size() >= 30);
    CHECK(std::is_sorted(v.begin(), v.end(), [](const CatalogVoice& a, const CatalogVoice& b) { return a.language_name_english < b.language_name_english; }));
}

TEST_CASE("slugs, deny list, url encoding") {
    CHECK(slug_for_key("pt_PT-tug\xC3\xA3o-medium") == L"pt_PT-tugao-medium");
    CHECK(slug_for_key("a b/c") == L"a_b_c");
    CatalogVoice ok; ok.key = "en_US-amy-medium"; CHECK(catalog_voice_supported(ok));
    CatalogVoice ja; ja.key = "ja_JP-hi_fi_captain-medium"; CHECK_FALSE(catalog_voice_supported(ja));
    CatalogVoice zh; zh.key = "zh_CN-xiao_ya-medium"; CHECK_FALSE(catalog_voice_supported(zh));
    CHECK(catalog_file_url("pt/pt_PT/tug\xC3\xA3o/medium/x.onnx") == L"https://huggingface.co/rhasspy/piper-voices/resolve/main/pt/pt_PT/tug%C3%A3o/medium/x.onnx");
    std::vector<CatalogVoice> bad; std::string err;
    CHECK_FALSE(parse_catalog("{", bad, err));
    CHECK_FALSE(err.empty());
}

TEST_CASE("md5") {
    CHECK(md5_hex("abc", 3) == "900150983cd24fb0d6963f7d28e17f72");
    CHECK(md5_hex("", 0) == "d41d8cd98f00b204e9800998ecf8427e");
}
```
- [ ] **Step 2: Build to see them fail, implement catalog.cpp and downloader.cpp**

`parse_catalog`: `nlohmann::json::parse(text, nullptr, false)`; iterate the top-level object; per voice read `key`, `name`, `language.{code,family,name_english,country_english}`, `quality`, `num_speakers`, `files` (object: path → `{size_bytes, md5_digest}`); `total_bytes` = sum; `slug = slug_for_key(key)`; skip entries missing `key` or `files`; sort with quality rank x_low < low < medium < high. `slug_for_key`: `to_utf16`, `NormalizeString(NormalizationD, ...)` (link `normaliz.lib`), drop U+0300–U+036F, map others. `catalog_file_url`: percent-encode the UTF-8 bytes. `language_families`: unique `language_name_english` sorted.

`md5_hex`: `BCryptOpenAlgorithmProvider(&alg, BCRYPT_MD5_ALGORITHM, nullptr, 0)`, `BCryptGetProperty(BCRYPT_OBJECT_LENGTH)`, `BCryptCreateHash`, `BCryptHashData`, `BCryptFinishHash` (16 bytes), hex. `Downloader`: `WinHttpOpen(L"PiperTTS/" PIPER_SAPI_VERSION_WSTRING, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)` (fall back to `WINHTTP_ACCESS_TYPE_DEFAULT_PROXY` if that fails); `WinHttpSetTimeouts(session, 10000, 20000, 20000, 60000)`; `WinHttpCrackUrl`; `WinHttpConnect`; `WinHttpOpenRequest(conn, L"GET", path+extra, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)`; the default redirect policy follows the HTTPS→HTTPS cross-host 302 to the CDN; `WinHttpSendRequest`, `WinHttpReceiveResponse`; status via `WinHttpQueryHeaders(WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER)` (non-200 → HttpError with the code in `error`); `Content-Length` when present; loop `WinHttpQueryDataAvailable` + `WinHttpReadData` (64 KB buffer), hashing and writing as it goes; `progress(received, total)` after each chunk → false → Cancelled (delete the `.part`); at the end compare the MD5, `MoveFileExW(part, dest, MOVEFILE_REPLACE_EXISTING)`. Network failures map `GetLastError()` to a short text (`WINHTTP_ERROR_*` → "No internet connection or the server is unreachable (error N)").

Run `python build.py build && python build.py test` → the catalog tests pass (36 cases on x64).

- [ ] **Step 3: The download dialog**

`IDD_DOWNLOAD` (`DIALOGEX 0, 0, 440, 330`, caption "Get more voices"):
```
LTEXT "&Language:", IDC_LANG_FILTER_LABEL, 8, 10, 50, 10
COMBOBOX IDC_LANG_FILTER, 60, 8, 180, 200, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP
LTEXT "&Voices:", -1, 8, 28, 50, 10
CONTROL "", IDC_CATALOG_LIST, WC_LISTVIEW, LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER | WS_TABSTOP, 8, 40, 424, 150
LTEXT "&Details:", -1, 8, 196, 50, 10
EDITTEXT IDC_DETAILS, 8, 208, 424, 56, ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL
CONTROL "", IDC_PROGRESS, PROGRESS_CLASS, WS_BORDER, 8, 270, 424, 10
LTEXT "", IDC_DL_STATUS, 8, 284, 424, 20
DEFPUSHBUTTON "&Download", IDC_DOWNLOAD, 270, 308, 70, 14
PUSHBUTTON "&Cancel download", IDC_DL_CANCEL, 344, 308, 88, 14
PUSHBUTTON "Close", IDCANCEL, 8, 308, 50, 14
```
`download_dialog.h`: `bool show_download_dialog(HWND parent, const std::wstring& voices_dir, std::wstring& downloaded_id);` (true when a voice was downloaded; `downloaded_id` = its slug).

Behaviour:
- On init: status "Loading the voice list..."; a worker thread fetches the catalogue (`fetch_to_memory`) unless `%LOCALAPPDATA%\Piper TTS\voices.json` is younger than 24 h; on success it is cached there; on failure with a cache present, the cache is used and the status says "Showing the last downloaded list (offline)."; on failure with no cache: status "The voice list could not be downloaded: <error>" and the Download button stays disabled. The worker posts `WM_APP + 1` with the result; all UI changes happen on the dialog thread.
- Filter combo: "All languages" + `language_families`; initial selection = the Windows UI language's family name when present (`GetUserDefaultUILanguage` → `LCIDToLocaleName` → first two letters → the catalogue entry with that `language_family`), else "All languages". The list shows supported voices only, columns Voice (pretty name), Language ("English (Great Britain)"), Quality, Speakers, Size; already-installed slugs get " (installed)" appended and Download disabled for them.
- Selecting a row fills Details: key, quality, speakers, size, and the MODEL_CARD text fetched on a worker thread (small file, 10 s timeout; "Licence information unavailable offline." on failure), so the licence line is visible before downloading.
- Download: disable the controls except Cancel download; a worker thread downloads the three files in the order MODEL_CARD, `.onnx.json`, `.onnx` into `voices_dir` via `fetch_to_file` with `local_name_for` names and the catalogue MD5s; progress posts `WM_APP + 2` (received, total of the whole voice); completion posts `WM_APP + 3` with the result. Cancel sets an atomic flag read by the progress callback; partial files are deleted. On success: status "Downloaded <name>. It is ready to use.", `downloaded_id` set, the row marked installed. On ChecksumMismatch: "The download was damaged; please try again." (files deleted).
- Close while downloading asks for confirmation and cancels.

`main_dialog.cpp` change: `IDC_GET_VOICES` → `show_download_dialog(hwnd, ctx.voices_dir, id)`; on true: `reload_voices()`, select `id`, ask "Use <name> now?" → set active and mark dirty.

- [ ] **Step 4: Build, run the tests, try it by hand**

`python build.py build && python build.py test` → all pass. `python build.py stage`, open `dist\stage\bin\PiperVoiceSettings.exe` → Get more voices... → the list loads (network required), the filter defaults to English, pick `en_US-amy-low` (small, ~20 MB), Download, watch the progress bar, accept "Use now?", Speak → Amy speaks; Cancel a download midway → the `.part` file is gone from `voices\`. Pull the network cable (or block the exe in the firewall) once: the dialog explains and nothing crashes.

- [ ] **Step 5: Commit**

```bash
git add src/settings tests
git commit -m "Get more voices: Hugging Face catalogue, WinHTTP downloader with MD5, download dialog"
```

---

### Task 9: Installer, licences, icon, installer test

**Files:**
- Create: `installer/PiperTTS.iss`, `installer/info-before.txt`, `installer/piper.ico` (generated), `tools/make_icon.py`, `tools/test_installer.ps1`, `LICENSES/README.txt`, `LICENSES/GPL-3.0.txt`, `LICENSES/piper1-gpl-LICENSE.txt`, `LICENSES/espeak-ng-COPYING.txt`, `LICENSES/onnxruntime-LICENSE.txt`, `LICENSES/nlohmann-json-LICENSE.txt`, `LICENSES/voice-en_GB-northern_english_male-medium-MODEL_CARD.txt`
- Modify: `src/settings/settings.rc` only if the icon path differs; `build.py` (nothing: `stage` already copies `LICENSES/`)

- [ ] **Step 1: Licences and icon**

`LICENSES/README.txt`:
```
Piper TTS, SAPI 5 edition - third-party components

This product is distributed under the GNU General Public License v3 (GPL-3.0.txt) because it links
libpiper from OHF-Voice/piper1-gpl (piper1-gpl-LICENSE.txt), which embeds eSpeak NG (espeak-ng-COPYING.txt).
It ships Microsoft's ONNX Runtime (onnxruntime-LICENSE.txt, MIT) and uses nlohmann/json
(nlohmann-json-LICENSE.txt, MIT). Source code: see README.md in the repository.

The bundled voice "Northern English Male" (en_GB-northern_english_male-medium) is distributed with its
model card (voice-en_GB-northern_english_male-medium-MODEL_CARD.txt); its training data is licensed
CC-BY-SA 4.0. Voices downloaded through "Get more voices" each carry their own MODEL_CARD; some are
licensed for non-commercial use only - read the card shown in the download window.
```
Sources: `GPL-3.0.txt` = `LICENSE`; `piper1-gpl-LICENSE.txt` = `third_party/piper1-gpl/LICENSE.md` (or `COPYING`; whichever the clone has); `espeak-ng-COPYING.txt` = `research/refs/espeak-ng/COPYING`; `onnxruntime-LICENSE.txt` = the `LICENSE` file inside `downloads/onnxruntime/onnxruntime-win-x64-1.22.0.zip`; `nlohmann-json-LICENSE.txt` = the MIT block at the top of `vendor/json.hpp` (copy the text); the model card = `voices/en_GB-northern_english_male-medium.MODEL_CARD`.

`tools/make_icon.py` (standard library only; writes a PNG-compressed ICO with 256, 48, 32 and 16 px images of a rounded blue square carrying three white sound bars):
```python
"""Writes installer/piper.ico (PNG-in-ICO, sizes 256/48/32/16) with no third-party modules."""
import struct, zlib
from pathlib import Path

def png(size):
    rows = []
    r = size // 6                      # corner radius
    bars = [(0.30, 0.45), (0.46, 0.75), (0.62, 1.00)]   # (x center, height fraction)
    for y in range(size):
        row = bytearray([0])            # filter byte
        for x in range(size):
            # rounded square mask
            dx = max(r - x, x - (size - 1 - r), 0); dy = max(r - y, y - (size - 1 - r), 0)
            inside = dx * dx + dy * dy <= r * r
            if not inside:
                row += bytes((0, 0, 0, 0)); continue
            px, py = x / size, y / size
            bar = False
            for cx, h in bars:
                if abs(px - cx) < 0.07 and abs(py - 0.5) < h * 0.35:
                    bar = True
            row += bytes((255, 255, 255, 255)) if bar else bytes((31, 90, 166, 255))
        rows.append(bytes(row))
    raw = b"".join(rows)
    def chunk(tag, data): return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")

sizes = (256, 48, 32, 16)
images = [png(s) for s in sizes]
out = struct.pack("<HHH", 0, 1, len(sizes))
offset = 6 + 16 * len(sizes)
for s, img in zip(sizes, images):
    out += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(img), offset)
    offset += len(img)
out += b"".join(images)
dest = Path(__file__).resolve().parent.parent / "installer" / "piper.ico"
dest.parent.mkdir(exist_ok=True)
dest.write_bytes(out)
print(f"wrote {dest} ({len(out)} bytes)")
```
Run `python tools\make_icon.py`; reference `..\installer\piper.ico` from `settings.rc` (`IDI_APP ICON "../../installer/piper.ico"` relative to `src/settings`).

- [ ] **Step 2: The Inno Setup script**

`installer/info-before.txt`:
```
Piper TTS adds a free, natural-sounding voice to Windows.

After installation, "Piper TTS" appears in the voice list of every program that uses Windows
text to speech (SAPI 5): the Speech control panel, screen readers such as NVDA, reading tools
such as Balabolka, and many games.

The installer includes one British English voice ("Northern English Male"). Open
Piper TTS Voice Settings (Start menu, or the Settings... button in the Speech control panel)
to choose the voice, the speed and the speaker, or to download voices in other languages.

Piper TTS is free software under the GNU GPL v3. The bundled voice's training data is licensed
CC-BY-SA 4.0; see the LICENSES folder after installation.
```

`installer/PiperTTS.iss`:
```iss
; Piper TTS - SAPI 5 edition. Compiled by `python build.py installer`:
;   ISCC /DMyAppVersion=<ver> /DStageDir=<dist\stage> /DOutputDir=<dist> installer\PiperTTS.iss
#ifndef MyAppVersion
  #define MyAppVersion "0.0.0"
#endif
#ifndef StageDir
  #define StageDir "..\dist\stage"
#endif
#ifndef OutputDir
  #define OutputDir "..\dist"
#endif
#define MyAppName "Piper TTS"
#define EngineClsid "{{D845E8A9-1AB1-43D1-911B-81B81F7BCD0F}"
#define BundledVoice "en_GB-northern_english_male-medium"
#define TokenKey "SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS"

[Setup]
AppId={{44A89756-09F7-42AD-8D7F-9EB08FBB32F2}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher=Piper TTS SAPI 5 edition
AppComments=Piper neural text to speech as a Windows SAPI 5 voice
DefaultDirName={autopf}\Piper TTS
DefaultGroupName=Piper TTS
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir={#OutputDir}
OutputBaseFilename=PiperTTS-Setup-{#MyAppVersion}
Compression=lzma2/ultra64
SolidCompression=yes
LZMAUseSeparateProcess=yes
WizardStyle=modern
LicenseFile={#StageDir}\LICENSES\GPL-3.0.txt
InfoBeforeFile=info-before.txt
SetupIconFile=piper.ico
UninstallDisplayIcon={app}\bin\PiperVoiceSettings.exe
UninstallDisplayName={#MyAppName}
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "defaultvoice"; Description: "Make Piper TTS my default Windows voice"; Flags: unchecked

[Dirs]
Name: "{commonappdata}\Piper TTS"; Permissions: users-modify
Name: "{commonappdata}\Piper TTS\voices"; Permissions: users-modify

[Files]
Source: "{#StageDir}\bin\x64\PiperSapi.dll"; DestDir: "{app}\bin\x64"; Flags: ignoreversion regserver 64bit restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\x86\PiperSapi.dll"; DestDir: "{app}\bin\x86"; Flags: ignoreversion regserver 32bit restartreplace uninsrestartdelete
Source: "{#StageDir}\bin\PiperSapiHost.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\PiperVoiceSettings.exe"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\piper.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\onnxruntime.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\onnxruntime_providers_shared.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\msvcp140.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\msvcp140_1.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\vcruntime140.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\bin\vcruntime140_1.dll"; DestDir: "{app}\bin"; Flags: ignoreversion
Source: "{#StageDir}\espeak-ng-data\*"; DestDir: "{app}\espeak-ng-data"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\LICENSES\*"; DestDir: "{app}\LICENSES"; Flags: ignoreversion
Source: "{#StageDir}\voices\{#BundledVoice}.onnx"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion
Source: "{#StageDir}\voices\{#BundledVoice}.onnx.json"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion
Source: "{#StageDir}\voices\{#BundledVoice}.MODEL_CARD"; DestDir: "{commonappdata}\Piper TTS\voices"; Flags: ignoreversion

[Registry]
Root: HKLM64; Subkey: "{#TokenKey}"; Flags: uninsdeletekey
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: ""; ValueData: "Piper TTS"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "809"; ValueData: "Piper TTS"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "CLSID"; ValueData: "{#EngineClsid}"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "InstallDir"; ValueData: "{app}"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "VoicesDir"; ValueData: "{commonappdata}\Piper TTS\voices"
Root: HKLM64; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "DefaultVoice"; ValueData: "{#BundledVoice}"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Name"; ValueData: "Piper TTS"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Vendor"; ValueData: "Piper (OHF-Voice)"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Language"; ValueData: "809;409"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Gender"; ValueData: "Male"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Age"; ValueData: "Adult"
Root: HKLM64; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Version"; ValueData: "{#MyAppVersion}"
Root: HKLM64; Subkey: "{#TokenKey}\UI\EngineProperties"; ValueType: string; ValueName: "CLSID"; ValueData: "{#EngineClsid}"
Root: HKLM32; Subkey: "{#TokenKey}"; Flags: uninsdeletekey
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: ""; ValueData: "Piper TTS"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "809"; ValueData: "Piper TTS"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "CLSID"; ValueData: "{#EngineClsid}"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "InstallDir"; ValueData: "{app}"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "VoicesDir"; ValueData: "{commonappdata}\Piper TTS\voices"
Root: HKLM32; Subkey: "{#TokenKey}"; ValueType: string; ValueName: "DefaultVoice"; ValueData: "{#BundledVoice}"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Name"; ValueData: "Piper TTS"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Vendor"; ValueData: "Piper (OHF-Voice)"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Language"; ValueData: "809;409"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Gender"; ValueData: "Male"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Age"; ValueData: "Adult"
Root: HKLM32; Subkey: "{#TokenKey}\Attributes"; ValueType: string; ValueName: "Version"; ValueData: "{#MyAppVersion}"
Root: HKLM32; Subkey: "{#TokenKey}\UI\EngineProperties"; ValueType: string; ValueName: "CLSID"; ValueData: "{#EngineClsid}"

[Icons]
Name: "{group}\Piper TTS Voice Settings"; Filename: "{app}\bin\PiperVoiceSettings.exe"
Name: "{group}\Uninstall Piper TTS"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\bin\PiperVoiceSettings.exe"; Parameters: "--set-default"; Flags: runhidden runasoriginaluser waituntilterminated; Tasks: defaultvoice
Filename: "{app}\bin\PiperVoiceSettings.exe"; Description: "Open Piper TTS Voice Settings"; Flags: postinstall nowait skipifsilent runasoriginaluser

[UninstallRun]
Filename: "{app}\bin\PiperSapiHost.exe"; Parameters: "--shutdown-all --voices-dir ""{commonappdata}\Piper TTS\voices"""; Flags: runhidden waituntilterminated; RunOnceId: "StopPiperHosts"

[UninstallDelete]
Type: dirifempty; Name: "{commonappdata}\Piper TTS\voices"
Type: dirifempty; Name: "{commonappdata}\Piper TTS"

[Code]
var
  ResultCode: Integer;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  { On an upgrade, stop the running hosts so piper.dll and the host exe can be replaced. }
  if (CurStep = ssInstall) and FileExists(ExpandConstant('{app}\bin\PiperSapiHost.exe')) then
    Exec(ExpandConstant('{app}\bin\PiperSapiHost.exe'),
         '--shutdown-all --voices-dir "' + ExpandConstant('{commonappdata}\Piper TTS\voices') + '"',
         '', SW_HIDE, ewWaitUntilTerminated, ResultCode);
end;
```
`{{` in the two GUID defines yields a literal `{`. The uninstaller removes the files it installed (including the bundled voice), leaves voices the user added, and removes the ProgramData folders only when empty.

- [ ] **Step 3: The installer test script**

`tools/test_installer.ps1` (run from an elevated PowerShell; `python build.py stage installer` first):
```powershell
#Requires -RunAsAdministrator
param([string]$Setup = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$version = (Get-Content "$root\VERSION" -Raw).Trim()
if (-not $Setup) { $Setup = "$root\dist\PiperTTS-Setup-$version.exe" }
if (-not (Test-Path $Setup)) { throw "installer not found: $Setup" }
$fail = 0
function Check($ok, $what) { if ($ok) { Write-Host "  ok   $what" } else { Write-Host "  FAIL $what"; $script:fail++ } }
$token64 = 'HKLM:\SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS'
$token32 = 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Speech\Voices\Tokens\PiperTTS'
$clsid = '{D845E8A9-1AB1-43D1-911B-81B81F7BCD0F}'
$app = "C:\Program Files\Piper TTS"
$voices = "C:\ProgramData\Piper TTS\voices"
$ps32 = "$env:WINDIR\SysWOW64\WindowsPowerShell\v1.0\powershell.exe"
$ps64 = "$env:WINDIR\System32\WindowsPowerShell\v1.0\powershell.exe"
$speak = { param($wav) Add-Type -AssemblyName System.Speech; $s = New-Object System.Speech.Synthesis.SpeechSynthesizer; $names = $s.GetInstalledVoices() | % { $_.VoiceInfo.Name }; if ($names -notcontains 'Piper TTS') { Write-Output 'MISSING'; exit 0 }; $s.SelectVoice('Piper TTS'); $s.SetOutputToWaveFile($wav); $s.Speak('The installer test is speaking through Piper TTS.'); $s.Dispose(); Write-Output 'SPOKE' }
$speakSrc = $speak.ToString()

# a dev registration would shadow the installer's token: remove it first
if ((Test-Path $token64) -and ((Get-ItemProperty $token64).InstallDir -like "*dist\stage*")) {
    Write-Host "removing the dev registration"; & python "$root\build.py" unregister-dev | Out-Null
}

Write-Host "1. silent install"
$p = Start-Process -FilePath $Setup -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',"/LOG=$env:TEMP\piper-install.log" -Wait -PassThru
Check ($p.ExitCode -eq 0) "setup exit code 0 (got $($p.ExitCode))"
foreach ($f in 'bin\x64\PiperSapi.dll','bin\x86\PiperSapi.dll','bin\PiperSapiHost.exe','bin\PiperVoiceSettings.exe','bin\piper.dll','bin\onnxruntime.dll','bin\msvcp140.dll','bin\vcruntime140_1.dll','espeak-ng-data\phontab','LICENSES\GPL-3.0.txt') { Check (Test-Path "$app\$f") "installed $f" }
Check (Test-Path "$voices\en_GB-northern_english_male-medium.onnx") "bundled voice in ProgramData"
Check ((Get-ItemProperty $token64).CLSID -eq $clsid) "64-bit token"
Check ((Get-ItemProperty $token32).CLSID -eq $clsid) "32-bit token"
Check ((Get-ItemProperty "$token64\UI\EngineProperties").CLSID -eq $clsid) "Settings button key (64)"
Check ((Get-ItemProperty "$token64\Attributes").Language -eq '809;409') "Language attribute"
Check (Test-Path "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid\InprocServer32") "COM class (64)"
Check (Test-Path "Registry::HKEY_CLASSES_ROOT\WOW6432Node\CLSID\$clsid\InprocServer32") "COM class (32)"
$acl = (Get-Acl $voices).Access | Where-Object { $_.IdentityReference -like '*\Users' -and $_.FileSystemRights -match 'Modify' }
Check ($acl -ne $null) "Users may modify the voices folder"

Write-Host "2. speak from 64-bit and 32-bit hosts"
$w64 = "$env:TEMP\piper-install-64.wav"; $w32 = "$env:TEMP\piper-install-32.wav"
Remove-Item $w64, $w32 -ErrorAction SilentlyContinue
$r64 = & $ps64 -NoProfile -Command "& { $speakSrc } '$w64'"
$r32 = & $ps32 -NoProfile -Command "& { $speakSrc } '$w32'"
Check (($r64 -join '') -match 'SPOKE' -and (Test-Path $w64) -and (Get-Item $w64).Length -gt 100000) "64-bit host spoke ($r64)"
Check (($r32 -join '') -match 'SPOKE' -and (Test-Path $w32) -and (Get-Item $w32).Length -gt 100000) "32-bit host spoke ($r32)"
Check ((Get-Process PiperSapiHost -ErrorAction SilentlyContinue) -ne $null) "a host process is running"

Write-Host "3. silent uninstall"
$unins = Get-ChildItem "$app\unins*.exe" | Select-Object -First 1
$p = Start-Process -FilePath $unins.FullName -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART' -Wait -PassThru
Check ($p.ExitCode -eq 0) "uninstaller exit code 0 (got $($p.ExitCode))"
Start-Sleep -Seconds 2
Check (-not (Test-Path $token64)) "64-bit token removed"
Check (-not (Test-Path $token32)) "32-bit token removed"
Check (-not (Test-Path "Registry::HKEY_CLASSES_ROOT\CLSID\$clsid")) "COM class (64) removed"
Check (-not (Test-Path "Registry::HKEY_CLASSES_ROOT\WOW6432Node\CLSID\$clsid")) "COM class (32) removed"
Check (-not (Test-Path "$app\bin\PiperSapiHost.exe")) "program files removed"
Check (-not (Test-Path "$voices\en_GB-northern_english_male-medium.onnx")) "bundled voice removed"
Check ((Get-Process PiperSapiHost -ErrorAction SilentlyContinue) -eq $null) "no host process left"
Write-Host ($(if ($fail) { "INSTALLER TEST FAIL ($fail)" } else { "INSTALLER TEST PASS" }))
exit $(if ($fail) { 1 } else { 0 })
```
(32-bit PowerShell's `System.Speech` lists the 32-bit view and loads `bin\x86\PiperSapi.dll`: a MISSING or an empty WAV there means the x86 registration is broken.)

- [ ] **Step 4: Build the installer and run the test**

Run:
```bash
python build.py stage && python build.py installer
```
Expected: `dist\PiperTTS-Setup-1.0.0.exe`, roughly 70–80 MB. Then, elevated:
```powershell
powershell -ExecutionPolicy Bypass -File tools\test_installer.ps1
```
Expected: `INSTALLER TEST PASS`. If `register-dev` was active, the script removed it; re-run `python build.py register-dev` afterwards only if more engine work follows.

Also install interactively once (double-click the setup): Welcome → License → Information → folder → Ready → progress → Finish with the settings window opening; Control Panel → Speech → Text to Speech lists Piper TTS, Preview Voice speaks, Settings... opens the window; Apps & Features shows "Piper TTS 1.0.0" with the icon; uninstall from there works. Leave it installed for the user at the end of the plan (Task 10).

- [ ] **Step 5: Commit**

```bash
git add installer tools LICENSES src/settings/settings.rc
git commit -m "Inno Setup installer, licences, icon, silent install/uninstall test"
```

---

### Task 10: README, final verification, release 1.0.0

**Files:**
- Create: `README.md`
- Modify: `vendor/README.md` (hashes filled in), memory/handoff notes as the repo's `HANDOFF.md`

- [ ] **Step 1: README.md**

Sections, in this order, plain language first:
1. **What it is** (two sentences; "Piper TTS" voice in every SAPI 5 program; free, GPL v3, offline).
2. **Install**: download `PiperTTS-Setup-1.0.0.exe`, run it, Next through; SmartScreen note ("Windows protected your PC → More info → Run anyway", because the installer is not code-signed); Windows 11 Smart App Control note (may block unsigned programs entirely; the only fix is to turn it off or wait for a signed release); needs Windows 10 or 11, 64-bit; about 100 MB of disk space plus 20–120 MB per extra voice.
3. **Use it**: Control Panel → Speech → Text to Speech (or `control /name Microsoft.TextToSpeech`) → pick Piper TTS → Preview; NVDA: Preferences → Settings → Speech → Synthesizer "Microsoft Speech API version 5" → Voice "Piper TTS"; Balabolka and other SAPI programs: pick the voice in their voice menu; Narrator may list it too.
4. **Piper TTS Voice Settings**: how to open it (Start menu; Settings... button; installer's last page); what each control does; Get more voices (needs internet; files land in `C:\ProgramData\Piper TTS\voices`; licences shown per voice); Add voice files for voices downloaded by hand from https://huggingface.co/rhasspy/piper-voices (the `.onnx` and `.onnx.json` must sit together); default-voice check box.
5. **Uninstall**: Apps & Features → Piper TTS; voices you downloaded stay in `C:\ProgramData\Piper TTS\voices` so a reinstall finds them; delete that folder to remove them.
6. **Troubleshooting**: voice not listed in a program → that program may be 32-bit (both halves are installed; re-run the installer); no sound → logs in `%LOCALAPPDATA%\Piper TTS\logs` (host and sapi logs; enable `Debug` = 1 under `HKCU\Software\Piper TTS\SAPI` for engine detail); first sentence after a pause takes a second (the voice host starts on demand and exits after 10 idle minutes); antivirus false positives on unsigned executables.
7. **Limitations**: one SAPI voice entry whose Piper model you pick in Settings; no pitch control; SSML prosody other than rate and volume ignored; word highlighting positions are estimated; voices needing Japanese, Thai, Hebrew, Lithuanian or Chinese phonemizers are not offered.
8. **Build from source**: Visual Studio 2026 with C++ (x64 and x86 tools), Python 3.10+, Git; `python build.py fetch`, `python build.py libpiper` (builds libpiper from the pinned piper1-gpl v1.8.0 and onnxruntime 1.22.0; needs network), `python build.py build`, `python build.py test`, `python build.py stage`, `python build.py register-dev` (elevated) + `python build.py test --sapi`, `python build.py installer`, `tools\test_installer.ps1` (elevated). Layout of the repo (one line per folder).
9. **Licence and credits**: GPL v3; Piper (OHF-Voice/piper1-gpl), eSpeak NG, ONNX Runtime, nlohmann/json, doctest; voices by their respective dataset authors (see each MODEL_CARD).

- [ ] **Step 2: Full verification from a clean tree**

```bash
git status --short            # clean except untracked build output
python build.py build && python build.py test
python build.py stage && python build.py register-dev && python build.py test --sapi && python build.py unregister-dev
python build.py installer
powershell -ExecutionPolicy Bypass -File tools\test_installer.ps1
```
All four must pass (`ALL TESTS PASSED` twice, `INSTALLER TEST PASS`). Then install the product for the user and leave it installed:
```bash
dist\PiperTTS-Setup-1.0.0.exe /VERYSILENT /SUPPRESSMSGBOXES /NORESTART
```
and confirm with 64-bit and 32-bit PowerShell that "Piper TTS" is listed, and that the Speech control panel's Settings... button opens the window.

- [ ] **Step 3: Handoff note, tag, commit**

`HANDOFF.md` (short): state table (what is built, test counts, installer size), the commands above, the manual checklist for the user (Control Panel preview, Settings..., NVDA, Narrator, download a voice), known gaps (unsigned binaries; what `sapi.cpl` passes to `DisplayUI` was confirmed on this machine or not; per-voice SAPI tokens as the next feature), and where the logs are.

```bash
git add README.md HANDOFF.md vendor/README.md
git commit -m "Release 1.0.0: README, handoff"
git tag -a v1.0.0 -m "Piper TTS SAPI 5 edition 1.0.0"
```

---

## Self-review notes (plan author)

- Spec coverage: §1.1 (one file, Next-Next-Finish, bundled voice, plain language, downloads, uninstall) → Tasks 7–9; §3.1 engine → Tasks 5–6; §3.2 host and protocol → Tasks 2 and 4; §3.3 settings → Tasks 7–8; §3.4 Speak → Task 6; §3.5 registry → Tasks 1 (`register-dev`) and 9; §3.6 installer → Task 9; §3.7 build → Task 1; §4 tests → every task; §5 licensing → Task 9.
- Names used across tasks: `HostClient::{connect,send_synth,send_cancel,send_shutdown,send_ping,read,close,next_request_id,info,connected,pipe_name,spawn_host}`, `HostLocation{host_exe,voices_dir,espeak_data,voice_id,pipe_override,idle_seconds}`, `PipeStream::{write_frame,read_frame,close,valid,ReadStatus}`, `proto::{encode_*,decode_*,MsgType,HelloOk,SynthRequest,AudioFrame,DoneMsg,ErrorMsg,kDone*,kErr*}`, `UserSettings{active_voice,speaker_id,speed,noise_scale,noise_w,sentence_pause_ms,debug}`, `load_user_settings/save_user_settings/delete_user_settings/load_machine_settings/default_voice_is_piper/set_default_voice_to_piper`, `VoiceConfig{sample_rate,num_speakers,speaker_id_map,language_code,language_family,phoneme_type,espeak_voice,dataset,quality,length_scale,noise_scale,noise_w}`, `split_sentences/split_words/place_word_offsets/char_weight/text_weight`, `length_scale_for/rate_factor`, `to_pcm16_22050/apply_gain`, `path_for_libpiper/pipe_name_for_voice/sanitize_voice_id/join_path/parent_directory/module_directory/local_app_data_dir/ensure_directory/file_exists/directory_exists`, `plan_fragments/plan_has_speech/PlanItem`, `CPiperEngine::{paths,client,client_voice}`, `read_token_paths/run_settings_ui`, settings-side `scan_voices/pretty_voice_name/language_label/quality_label/format_size/add_voice_from_file/remove_voice/SpeakTester/parse_catalog/slug_for_key/catalog_voice_supported/catalog_file_url/local_name_for/language_families/Downloader/md5_hex/show_download_dialog`.
- Known soft spots an implementer must handle rather than skip: the `PipeStream` move operations (Task 4 needs them, Task 2 should already add them), `SPVES_SKIP` (Task 6 describes the behaviour; keep it simple but call `CompleteSkip`), and the self-test of the settings window (Task 7), which exists so the window has at least one automated check.
