# Plan: 1.4 Voice tab buttons (Test voice, Refresh, Open voices folder, Add voice from zip)

Spec: `docs/superpowers/specs/2026-10-25-piper-sapi5-voice-design.md` §3.3 item 1 and §3.3b (user requests
2026-11-07: "in the settings window, add an Open Voices folder button, a Refresh button that refreshes the list of
voices, and a test button to test the currently selected voice in the dropdown list"; "an install voice from zip
button: I put the 3 voice files in it and the settings app puts them in the right place without admin access";
design approved the same day). Branch `v1.4-voice-buttons` from `master` (= tag v1.3.0). One task, then the release.

Global constraints (from the earlier plans): C++20, /W4 zero warnings on both architectures, static CRT, no new
dependencies (winmm and the `tar.exe` Windows ships are not dependencies of the build), doctest TDD (failing test
first), standard Win32 controls only, screen-reader names and unique access keys verified by the settings self-test,
light mode unchanged for existing controls, the dark theme covers new controls by itself (`theme::apply` themes every
push button). Build and test with `python build.py build` and `python build.py test`; never run `stage` by hand,
`installer`, `test --sapi`, or start a product exe with `--install-dir dist\stage` during the task (the product 1.3.0
is installed on this machine; `build.py test` may stage, see below, and the self-test's hosts use a private pipe).

### Task 17: Two button rows on the Voice tab (Opus)

**Files:**
- Create: `src/settings/voice_test.h`, `src/settings/voice_test.cpp` (the Test voice worker).
- Modify: `src/settings/CMakeLists.txt` (`voice_test.cpp`; link `winmm`), `src/settings/resource.h` (`IDC_TEST_VOICE
  1008`, `IDC_REFRESH 1009`, `IDC_ADD_ZIP 1012`; `IDC_ACTIVE_LABEL` removed), `src/settings/settings.rc`
  (`IDD_PAGE_VOICE`, layout below), `src/settings/voice_page.h/.cpp` (the four buttons, the status lines, the test),
  `src/settings/main_dialog.h/.cpp` (`DialogContext::test_pipe` / `test_idle_seconds`, Stop and Speak end the test,
  "Voice ready: <name>.", the self-test), `src/settings/voices_model.h/.cpp` (`add_voices_from_zip`),
  `tests/unit/test_voices_model.cpp` (the zip function), `build.py` (`cmd_test` stages when needed).
- Not yours: `VERSION`, `README.md`, `HANDOFF.md`, the spec, the plans, `theme.*`, the engine, the host, the installer.

**Layout** (`settings.rc`, `IDD_PAGE_VOICE`, 400 x 205 DLU; widths measured for Segoe UI 9 pt with 10 DLU to spare):

```
    LTEXT "&Installed voices:", -1, 6, 4, 200, 9
    CONTROL "", IDC_VOICE_LIST, WC_LISTVIEW, LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER | WS_TABSTOP, 6, 14, 388, 44
    PUSHBUTTON "&Use selected voice", IDC_USE_VOICE, 6, 62, 76, 14
    PUSHBUTTON "&Get more voices...", IDC_GET_VOICES, 86, 62, 74, 14
    PUSHBUTTON "&Add voice files...", IDC_ADD_VOICE, 164, 62, 70, 14
    PUSHBUTTON "Add voice from &zip...", IDC_ADD_ZIP, 238, 62, 82, 14
    PUSHBUTTON "&Remove voice", IDC_REMOVE_VOICE, 324, 62, 70, 14
    PUSHBUTTON "&Test voice", IDC_TEST_VOICE, 6, 80, 76, 14
    PUSHBUTTON "Refres&h", IDC_REFRESH, 86, 80, 74, 14
    PUSHBUTTON "Open voices &folder", IDC_OPEN_FOLDER, 164, 80, 74, 14
    LTEXT "S&peaker:", IDC_SPEAKER_LABEL, 6, 100, 60, 9
    COMBOBOX IDC_SPEAKER, 68, 98, 200, 120, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP
    LTEXT "&Speed:", IDC_SPEED_LABEL, 6, 116, 60, 9
    CONTROL "", IDC_SPEED, TRACKBAR_CLASS, TBS_HORZ | TBS_AUTOTICKS | TBS_TOOLTIPS | WS_TABSTOP, 68, 113, 200, 15
    LTEXT "Normal", IDC_SPEED_VALUE, 272, 116, 70, 9
    PUSHBUTTON "R&eset", IDC_SPEED_RESET, 344, 114, 50, 14
    LTEXT "Volume &boost:", IDC_BOOST_LABEL, 6, 133, 60, 9
    CONTROL "", IDC_BOOST, TRACKBAR_CLASS, TBS_HORZ | TBS_AUTOTICKS | TBS_TOOLTIPS | WS_TABSTOP, 68, 130, 200, 15
    LTEXT "100%", IDC_BOOST_VALUE, 272, 133, 70, 9
    PUSHBUTTON "Reset", IDC_BOOST_RESET, 344, 131, 50, 14
    GROUPBOX "Advanced", IDC_ADV_GROUP, 6, 149, 388, 53
    AUTOCHECKBOX "Use the &voice's own expressiveness settings", IDC_NOISE_DEFAULT, 12, 159, 300, 10
    LTEXT "Expressiveness (&noise scale):", IDC_NOISE_SCALE_LABEL, 12, 174, 102, 9
    CONTROL "", IDC_NOISE_SCALE, TRACKBAR_CLASS, TBS_HORZ | TBS_TOOLTIPS | WS_TABSTOP, 114, 171, 82, 15
    LTEXT "Timing variation (noise &w):", IDC_NOISE_W_LABEL, 202, 174, 98, 9
    CONTROL "", IDC_NOISE_W, TRACKBAR_CLASS, TBS_HORZ | TBS_TOOLTIPS | WS_TABSTOP, 300, 171, 88, 15
    LTEXT "Pause between sentences (&ms):", IDC_PAUSE_LABEL, 12, 190, 104, 9
    EDITTEXT IDC_PAUSE, 116, 188, 44, 12, ES_NUMBER
    CONTROL "", IDC_PAUSE_SPIN, UPDOWN_CLASS, UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_AUTOBUDDY | UDS_NOTHOUSANDS, 0, 0, 10, 12
```

The "Active voice: (none)" static is gone. The Volume boost's Reset has no access key any more (T is Test voice's);
it keeps its Tab stop and its label. Access keys on the page afterwards: I U G A Z R T H F P S E B V N W M; main
window X K O D Y. The template order is the Tab order: list, row 1 left to right, row 2 left to right, Speaker...

**Interfaces.**

`src/settings/voice_test.h`:

```cpp
#pragma once
#include <windows.h>
#include <cstddef>
#include <string>
#include "host_client.h"

namespace piper_sapi::settings {

// Test voice (spec 3.3b): one sentence spoken with one installed voice straight through that voice's host, played on
// the default output device as it arrives. The UI thread calls start(), stop() and finish(); the work runs on a thread
// of its own, which posts `done_message` (wParam: the test's generation) to `notify` as its last act; the UI thread
// then calls finish(). A done_message whose wParam is not generation() belongs to an earlier, stopped test: ignore it.
struct VoiceTestRequest {
    HostLocation where;            // host exe, voices folder, espeak data, voice id (pipe_override / idle_seconds: self-test)
    std::wstring text;             // spoken as typed, split into sentences with split_sentences()
    int speaker_id = 0;
    float length_scale = 1.0f;     // length_scale_for(config.length_scale, speed, 0)
    float noise_scale = 0.667f;
    float noise_w = 0.8f;
    float gain = 1.0f;             // volume boost / 100, applied with apply_gain_limited (the engine's limiter)
    int sentence_pause_ms = 200;   // silence between sentences
    bool play = true;              // false: the audio is counted, not played (the self-test's machine may have no sound device)
};

class VoiceTester {
public:
    // Finished: every sentence played to the end. Stopped: stop() or the window closing. StartFailed: the host could
    // not be connected to (error: HostClient's message, or "the voice host did not answer within 30 s"). PlayFailed:
    // the output device could not be opened or written (error: waveOutGetErrorTextW's text). Failed: the host was
    // lost, did not finish a sentence within 90 s (the engine's kPieceTimeoutMs) or answered DONE with an error.
    enum class Outcome { Finished, Stopped, StartFailed, PlayFailed, Failed };
    struct Result { Outcome outcome = Outcome::Failed; std::wstring error; size_t samples = 0; };
    ~VoiceTester();   // stop()
    // Starts a test, ending one that still runs. False (nothing posted) when the thread cannot be started.
    bool start(const VoiceTestRequest& request, HWND notify, UINT done_message);
    // Ends the test at once: playback reset, the request in flight cancelled, the pipe closed; joins the thread.
    void stop();
    bool running() const;
    unsigned generation() const;   // of the test started last
    Result finish();   // on done_message: joins the thread and gives the outcome; running() is false afterwards
    ...
};

} // namespace piper_sapi::settings
```

Worker: `HostClient::connect(where, kHostConnectTimeoutMs, abort, error)` (Aborted → Stopped, Timeout → StartFailed
"the voice host did not answer within 30 s", HostFailed → StartFailed with `error`); `split_sentences(text)` (default
weight) → for each piece: `send_synth` (`request_id = client.next_request_id()`), then `read` frames as the engine's
`collect()` does until the piece's DONE (Audio frames of the request → gain (`apply_gain_limited` when gain != 1) →
play; DONE ok → next piece; DONE cancelled → Stopped; DONE error → Failed "the voice host could not synthesize the
sentence"; Closed → Failed "the voice host was lost"; no DONE within 90 s → Failed "the voice host did not finish a
sentence within 90 s"); between pieces whose predecessor has `sentence_end`, `sentence_pause_ms` of zeros. Playback:
`waveOutOpen(WAVE_MAPPER, 16-bit mono at the first Audio frame's sample_rate, CALLBACK_EVENT)`, opened at the first
frame (so a missing device is PlayFailed only when there is something to play), each frame a `WAVEHDR` of its own
(`waveOutPrepareHeader`, `waveOutWrite`), done headers unprepared as they finish, at the end wait until every header
is `WHDR_DONE` (the event, 100 ms slices, `abort` polled). `stop()`: `abort` = true, `waveOutReset` (every header
comes back at once), the worker sends `send_cancel(request in flight)` and closes the pipe (the host stays for the
engine and exits idle); join. The worker never sends a message to the UI thread (PostMessage only), so the join cannot
deadlock. `play == false`: no waveOut call at all, `samples` counted. Nothing may leave the thread (catch everything →
Failed "the test failed unexpectedly").

`src/settings/voices_model.h` addition:

```cpp
// Add voice from zip (spec 3.3b). Unpacks `zip_path` with Windows' own tar.exe (%SystemRoot%\System32\tar.exe:
// bsdtar, which reads zip files, in Windows 10 since 1803; CREATE_NO_WINDOW; it refuses ".." paths and strips
// absolute ones) into a fresh folder under %TEMP% (PiperTTS-unzip-<pid>-<tick>), waits for it through `wait` (true
// when it exited; false: give up, the process is terminated), adds every <stem>.onnx that has <stem>.onnx.json beside
// it, at most three folders deep, with add_voice_from_file (MODEL_CARD or <stem>.MODEL_CARD beside it comes along, as
// there), and deletes the folder. `added`: the ids added, in the order found. True when at least one voice was added.
// False with `error`: "This Windows has no tar.exe to unpack zip files. Unpack the zip yourself and use Add voice
// files...", "The zip file could not be unpacked: <tar's first stderr line, or 'exit code N'>.", "The zip file holds
// no voice: no .onnx file with its .onnx.json beside it.", or the first refusal's message (phoneme type, already
// installed, copy failed) when every voice found was refused.
using ProcessWait = std::function<bool(HANDLE process)>;
bool add_voices_from_zip(const std::wstring& zip_path, const std::wstring& voices_dir, const ProcessWait& wait,
                         std::vector<std::wstring>& added, std::wstring& error);
```

Command line: `"<System32>\tar.exe" -x -f "<zip>" -C "<folder>"` (`GetSystemDirectoryW`); stderr to a pipe or a
temp file (the first non-empty line, trimmed, for the message; tar prefixes "tar: ", keep it as is); exit code 0 =
unpacked. The folder is removed with `std::filesystem::remove_all` (error_code) on every path out.

`src/settings/main_dialog.h`, `DialogContext` additions:

```cpp
    // Self-test only: every host a window starts (the voice check, Test voice) listens on this pipe name instead of the
    // voice's own (the host's --pipe) and exits after test_idle_seconds idle: a host of the self-test's own, never the
    // installed voice's (which the engine, NVDA included, is using meanwhile).
    std::wstring test_pipe;
    int test_idle_seconds = 0;
```

`start_check()` fills `where.pipe_override = ctx_.test_pipe; where.idle_seconds = ctx_.test_idle_seconds;` and so does
the page's test request.

`src/settings/voice_page.h` additions: `Events` gets `std::function<std::wstring()> test_sentence;   // Test voice
pressed: the main dialog ends a Speak still running and gives the Test group's sentence`; public `std::wstring
active_name() const;` (the active voice's display name, its id when it is not installed), `void stop_test();`,
`size_t last_test_samples() const;` (the self-test); private `VoiceTester tester_;`, `std::wstring testing_name_;`,
`size_t last_test_samples_ = 0;`, handlers `test_selected()`, `refresh()`, `add_zip()`, `on_test_done(WPARAM)`;
`show_active` keeps its name but only refreshes the speaker combo and the noise sliders (no label).

**Behaviour** (`voice_page.cpp`):

- `IDC_TEST_VOICE` → `test_selected()`: no row → return; `const std::wstring sentence = events_.test_sentence();`
  empty → `events_.status(L"Type a sentence to speak first.")`, return. Else build the request from the selected
  voice `v` and `read()`: `where` as `start_check` builds it (host exe `install_dir\bin\PiperSapiHost.exe`, voices
  dir, `install_dir\espeak-ng-data`, `v.id`, the test pipe fields), `speaker_id = same_id(v.id, active_id_) ?
  s.speaker_id : 0`, `length_scale = length_scale_for(v.config.length_scale, s.speed, 0)`, `noise_scale =
  s.noise_scale.value_or(v.config.noise_scale)` (same for `noise_w`), `gain = s.volume_boost / 100.0f`,
  `sentence_pause_ms = s.sentence_pause_ms`, `play = !ctx_->selftest`; `tester_.start(request, hwnd_, kTestDone)`
  (`kTestDone = WM_APP + 3`, handled in `proc`); status "Testing <display name>...". `on_test_done(wParam)`: ignore
  when `!tester_.running()` or `wParam != tester_.generation()`; `Result r = tester_.finish()`; `last_test_samples_ =
  r.samples`; status by outcome: Finished "Test of <name> finished.", Stopped "Test stopped.", StartFailed "The voice
  <name> could not start: <error>. Check the logs in %LOCALAPPDATA%\Piper TTS\logs.", PlayFailed "The test could not
  play: <error>.", Failed "The test of <name> failed: <error>.". `stop_test()`: when running, `tester_.stop()` and
  status "Test stopped." (so Stop, Speak and Remove voice say it; a stopped test's done message is then ignored).
  `WM_DESTROY` in `proc` → `page->stop_test()` (quietly: no status while the window goes).
- `IDC_REFRESH` → `refresh()`: `const int selected = selected_index(); const std::wstring keep = selected >= 0 ?
  voices_[selected].id : active_id_;` `reload_voices(keep)` (fill_list already falls back to row 0; make it fall back
  to the active voice before row 0 when `keep` is gone); status `N voices installed.` / `1 voice installed.` /
  `kNoVoices`, plus `L" " + kVoiceMissing` when `!voices_.empty() && !find(active_id_)`.
- `IDC_OPEN_FOLDER`: unchanged.
- `IDC_ADD_ZIP` → `add_zip()`: `GetOpenFileNameW` as `add_voice()` with filter `L"Zip file (*.zip)\0*.zip\0"`, title
  "Add voice from zip"; then status "Unpacking <file name>...", wait cursor, `add_voices_from_zip(file,
  ctx_->voices_dir, [](HANDLE p) { return wait_responsive(p, 120000); }, added, error)`; cursor back. Failure →
  `MessageBoxW(root, error, kTitle, MB_OK | MB_ICONWARNING)`, status "Nothing was added.". One added →
  `reload_voices(added[0])`, status "The voice <name> was added.", then the Add voice files question "The voice <name>
  was added. Use this voice now?" → `use_selected()` on Yes. Several → `reload_voices(added[0])`, status "N voices were
  added.", no question.
- `use_selected()`: after `events_.changed()`, `events_.status(L"Active voice: " + name + L". OK or Apply saves it.")`.
- `remove_selected()`: `stop_test()` before `stop_host`.
- `update_buttons()`: `IDC_TEST_VOICE` enabled when a row is selected.

`main_dialog.cpp`: `voice.create(..., {changed, status, test_sentence})` with `test_sentence = [this] {
speak_after_check_ = false; tester_.stop(); return window_text(item(IDC_TEST_TEXT)); }`; `IDC_STOP` also calls
`voice.stop_test()`; `speak()` calls `voice.stop_test()` first; `check_done()` reports `L"Voice ready: " +
voice.active_name() + L"."`; `start_check()` sets the test pipe fields. Nothing else in the main window changes.

**Self-test** (`main_dialog.cpp`):

- The main sequence: the `IDC_ACTIVE_LABEL` check becomes "the active voice is marked": the row of
  `d->voice.active_id()` has text ending in " (active)" and `d->voice.active_name()` is that voice's display name.
  The Voice page Tab order list becomes `IDC_TABS, IDC_VOICE_LIST, IDC_USE_VOICE, IDC_GET_VOICES, IDC_ADD_VOICE,
  IDC_ADD_ZIP, IDC_REMOVE_VOICE, IDC_TEST_VOICE, IDC_REFRESH, IDC_OPEN_FOLDER, IDC_SPEAKER, ...` (the rest as now).
  A new check on the hidden window: the eight buttons of the two rows are inside the page (`GetWindowRect` within the
  page's rect), their labels fit (`room_left(button, 0) >= 0`; two lines of the check text name the failures with
  `failed_parts`), the access keys T, H, F and Z each belong to exactly one control of the page and the window
  (`controls_with_key(dlg, page, key) == 1`), the boost Reset has none (`access_key(...) == 0`) and the speed Reset
  keeps E.
- A new function `check_voice_tab(instance, ctx, t)` after `check_missing_voice`: `DialogContext live = ctx;
  live.check_voice = true; live.test_pipe = L"\\\\.\\pipe\\PiperTTS.selftest." + std::to_wstring(GetCurrentProcessId());
  live.test_idle_seconds = 20;` (`live.selftest` stays true: the test's audio is counted, not played). It needs the
  host: `join_path(join_path(ctx.install_dir, L"bin"), L"PiperSapiHost.exe")` and `install_dir\espeak-ng-data` must
  exist, else one FAIL line "the voice tab checks need the staged host at <path> (python build.py stage)". Create the
  window (hidden); pump until the status line starts with "Voice ready" or "The voice could not start" (40 s at most);
  check status `== L"Voice ready: " + name + L"."` with `name` the display name of the voice `scan_voices(ctx.voices_dir)`
  lists for `d->voice.active_id()`. Then `SetDlgItemTextW(dlg, IDC_TEST_TEXT, L"Hello.")`, `click(voice_page,
  IDC_TEST_VOICE)` (the page's own WM_COMMAND), check status "Testing <name>...", pump until the status changes (40 s
  at most), check status `== L"Test of " + name + L" finished."` and `d->voice.last_test_samples() > 0`. Then
  `click(voice_page, IDC_REFRESH)`: status `"1 voice installed."` for one voice (`N` from `scan_voices`), the same row
  selected, the "(active)" marker still there. Then `SetDlgItemTextW(dlg, IDC_TEST_TEXT, L"")`, Test voice: status
  "Type a sentence to speak first.", `d->checks_started()` unchanged by it. Then the private host is shut down:
  `CreateProcessW` of `PiperSapiHost.exe --shutdown --voice <id> --pipe <test_pipe>` (hidden, waited for up to 5 s,
  the `stop_host` way) and `!pipe_exists(live.test_pipe)` checked after up to 2 s of pumping. `DestroyWindow`. The
  function must leave no host behind even when a check fails (shut down on every path).
- `check_missing_voice` and the rest stay as they are. Expected count afterwards: 60 + the new checks, the same in the
  dark and the light run.

**build.py** (`cmd_test`): before the self-test loop, when `settings_exe` exists: `built_host = BUILD / "x64" / "src"
/ "host" / "PiperSapiHost.exe"`, `staged_host = STAGE / "bin" / "PiperSapiHost.exe"`; when `staged_host` is missing or
older than `built_host` (`st_mtime`), call `cmd_stage(args)` first with a line "staging for the settings self-test".
Nothing else in `build.py` changes.

**Unit tests** (`tests/unit/test_voices_model.cpp`, x64; write them first, see them fail):

```cpp
TEST_CASE("adding voices from a zip") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"voices_zip";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / L"src" / L"inner");
    std::filesystem::create_directories(dir / L"dst");
    { std::ofstream(dir / L"src" / L"inner" / L"zz_ZZ-zipped-low.onnx") << "model"; }
    { std::ofstream(dir / L"src" / L"inner" / L"zz_ZZ-zipped-low.onnx.json") << R"({"audio":{"sample_rate":16000},"num_speakers":1,"phoneme_type":"espeak"})"; }
    { std::ofstream(dir / L"src" / L"inner" / L"MODEL_CARD") << "card"; }
    const auto wait = [](HANDLE p) { return WaitForSingleObject(p, 60000) == WAIT_OBJECT_0; };
    std::vector<std::wstring> added; std::wstring err;
    // make_zip: "<System32>\tar.exe" -a -c -f <zip> -C <folder> .  (bsdtar writes a zip for a .zip name); the helper
    // returns false when tar.exe is missing: then only the no-tar message is checked and the case ends.
    if (!make_zip(dir / L"voice.zip", dir / L"src")) {
        CHECK_FALSE(add_voices_from_zip((dir / L"voice.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));
        CHECK(err.starts_with(L"This Windows has no tar.exe"));
        return;
    }
    REQUIRE_MESSAGE(add_voices_from_zip((dir / L"voice.zip").wstring(), (dir / L"dst").wstring(), wait, added, err), to_utf8(err));
    REQUIRE(added.size() == 1); CHECK(added[0] == L"zz_ZZ-zipped-low");
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-zipped-low.onnx"));
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-zipped-low.onnx.json"));
    CHECK(std::filesystem::exists(dir / L"dst" / L"zz_ZZ-zipped-low.MODEL_CARD"));
    CHECK_FALSE(add_voices_from_zip((dir / L"voice.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));   // already installed
    CHECK(err.find(L"already installed") != std::wstring::npos);
    { std::ofstream(dir / L"src" / L"inner" / L"zz_ZZ-zipped-low.onnx.json", std::ios::trunc) << R"({"audio":{"sample_rate":16000},"phoneme_type":"pinyin"})"; }
    std::filesystem::remove_all(dir / L"dst"); std::filesystem::create_directories(dir / L"dst");
    REQUIRE(make_zip(dir / L"pinyin.zip", dir / L"src"));
    CHECK_FALSE(add_voices_from_zip((dir / L"pinyin.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));
    CHECK(err.find(L"phonemizer") != std::wstring::npos);
    std::filesystem::remove(dir / L"src" / L"inner" / L"zz_ZZ-zipped-low.onnx.json");
    REQUIRE(make_zip(dir / L"lonely.zip", dir / L"src"));
    CHECK_FALSE(add_voices_from_zip((dir / L"lonely.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));
    CHECK(err == L"The zip file holds no voice: no .onnx file with its .onnx.json beside it.");
    { std::ofstream(dir / L"not.zip") << "this is no zip file"; }
    CHECK_FALSE(add_voices_from_zip((dir / L"not.zip").wstring(), (dir / L"dst").wstring(), wait, added, err));
    CHECK(err.starts_with(L"The zip file could not be unpacked: "));
    CHECK(scan_voices((dir / L"dst").wstring()).empty());
    // no leftovers under %TEMP%: every PiperTTS-unzip-* folder of this process is gone
}
```

Also: a case that `add_voices_from_zip` finds a voice at the top level of the zip (no inner folder) and a case with two
voices in one zip (`added.size() == 2`, both installed).

**Done when:** both architectures build with zero warnings; `python build.py test` passes (unit x64 + x86, host test,
self-test dark + light with the new checks, the self-test leaves no `PiperTTS.selftest.*` host or pipe behind: check
with `tasklist` / the pipe name after the run); the light window shows the two rows with no clipped label; in the dark
window the new buttons are dark (nothing to add: `theme::apply` themes push buttons; verify by eye in a
`--theme dark` run of the built exe with `--voices-dir voices --settings-key "Software\Piper TTS Test\SAPI"` and an
`--install-dir` that is NOT `dist\stage`, e.g. a scratch folder: the window opens, the check fails harmlessly, the
layout is what matters; close it); no file outside the list above changed.

**Report** (`.superpowers/sdd/task-17-report.md`): status, commits, the numbers (unit cases/assertions x64 and x86,
host test, self-test count dark and light), TDD red-before-green evidence, deviations from this brief and why, open
concerns (anything in the spec or brief that looks wrong, anything untested: waveOut playback itself is heard by the
controller after the install, not by the suite).

### Release 1.4.0 (controller)

After the review and the fix round: `VERSION` 1.4.0; README (What's new 1.4.0, the Voice tab bullets: Test voice,
Refresh, Open voices folder, Add voice from zip, the status line naming the voice, Reset's access key); HANDOFF (state
table, checklist items 22-26: Test voice with the selected non-active voice, Stop during a test, Refresh after dropping
files into the folder, Add voice from zip with the Deckard Cain zip, the status line's "Voice ready: <name>.");
`python build.py build`, `test`, `stage`, `installer`, `source-zip`; elevated `tools\test_installer.ps1 -Force`; the
final silent install; `test --sapi`; the installed window opened once and its status line read (UI Automation);
merge fast-forward into `master`, tag `v1.4.0`, delete the branch; memory and ledger.
