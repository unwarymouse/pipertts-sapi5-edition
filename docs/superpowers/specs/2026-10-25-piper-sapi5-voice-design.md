# Piper TTS for Windows: SAPI 5 voice with an installer — design

Date: 2026-10-25. Status: FINAL for 1.0 (research 01 and 02 of 2026-10-25 folded in; every item of
section 6 is closed).

## 1. Goal

An average Windows user downloads one installer, clicks Next a few times, and has a new voice called
**Piper TTS** in every program that lists Windows SAPI 5 voices (the Speech control panel, NVDA, Balabolka,
games, `System.Speech`, the `SAPI.SpVoice` automation object). The voice speaks through Piper neural TTS.

Which Piper voice model the SAPI voice actually uses is chosen in a **Piper TTS Voice Settings** window.
That window opens from the Speech control panel's **Settings...** button (the same place IVONA 2 Brian
shows its own settings dialog), from the Start menu, and from the installer's last page. It also lets the
user add more Piper voices (download from the public Piper voice catalogue, or import files), pick the
speaker of multi-speaker voices, and adjust speed.

Out of scope for 1.0: per-voice SAPI tokens (one SAPI entry per Piper voice), pitch control (Piper has
none), SSML prosody beyond rate and volume, `Speech_OneCore` registration (Microsoft-signed voices
only; Narrator reads the classic SAPI 5 voice list and loads the 64-bit DLL, so Piper TTS is expected
to appear there with no extra work — confirmed by hand in acceptance, not promised), code signing,
ARM64 native builds, non-Windows.

### 1.1 The one rule: an average user can install and use it

Existing ways of getting Piper into SAPI are convoluted (Python environments, command lines, manual
registry edits, separate downloads of piper, espeak data and voices). This product must not be. Every
decision below is checked against:

- **One file.** A single `PiperTTS-Setup-<version>.exe` contains the engine, the runtime, espeak data
  and one ready English voice. No prerequisites to install first, no Python, no Visual C++ redistributable
  step the user sees, no internet needed for the first voice.
- **Next, Next, Finish, it talks.** Defaults are right for most people; the only choice is the install
  folder. The Finish page opens the settings window with a **Speak** button so the user hears the voice
  within a minute of downloading.
- **Found where Windows users look.** "Piper TTS" appears in the Speech control panel's voice list and
  in every SAPI program, and its **Settings...** button works like IVONA's.
- **Plain language in the settings window.** "Voice", "Speed", "Speaker", "Get more voices", "Test".
  No scales, noise parameters or file paths on the first screen (those sit under Advanced).
- **More voices without leaving the window.** Downloading another language or voice is a list and a
  button, not a visit to a website and a copy into a folder.
- **Nothing to repair by hand.** When something is wrong (voice files missing, host cannot start) the
  settings window says what and offers the fix it can do (pick another voice, download again).
- **Uninstall cleanly** from Apps & Features.

## 2. Facts the design rests on

- SAPI 5 loads TTS engines **in-process** as COM objects. A 32-bit program (NVDA, many games and older
  tools) needs a 32-bit engine DLL, a 64-bit program a 64-bit one. Both register the same CLSID in their
  registry view. IVONA does exactly this on this machine (`i686-pc-win32\ivona-sapi.dll` and
  `x86_64-pc-win64\ivona-sapi.dll`, `ThreadingModel=both`).
- The voice token lives under `HKLM\SOFTWARE\Microsoft\Speech\Voices\Tokens\<id>` and its 32-bit mirror
  under `HKLM\SOFTWARE\WOW6432Node\...`. **SAPI does not enumerate per-user tokens**: measured on this
  machine on 2026-10-25 by cloning the Hazel token into `HKCU\...\Voices\Tokens` — neither
  `System.Speech` nor `SpVoice.GetVoices()` listed it; research 01 adds that SAPI also refuses to
  instantiate an HKCU token's engine unless its CLSID is whitelisted under `HKLM\...\Speech\UserTokens`.
  So the token needs an elevated installer; user preferences cannot live in the token.
- From research 01 (`docs/research/01-sapi5-engine.md`, measured with a throwaway COM engine on this
  machine, x86 and x64):
  - `ThreadingModel=Both` is the only value that works in STA and MTA clients alike.
  - The engine is created, `SetObjectToken` and `GetOutputFormat` are called on the **client thread**
    the moment a program selects the voice (or creates `SpVoice` while Piper TTS is the default voice);
    `Speak` runs on a SAPI worker thread; `GetOutputFormat` can overlap a running `Speak`. One program
    `Speak` can reach the engine as several engine `Speak` calls; NVDA's cancel arrives as a `Speak`
    with one empty fragment. `ullAudioStreamOffset` restarts at 0 in every engine `Speak` call.
  - SAPI applies neither volume nor rate itself: volume = `GetVolume()/100 × State.Volume/100`. A
    single 5 s `Write` delayed a Stop by 3.5 s, so audio goes out in ≤ 100 ms slices with a
    `GetActions` poll before each; `pcbWritten` is not reliable after a Stop.
  - Word and sentence events carry the **length in `wParam` and the character offset in `lParam`**
    (Microsoft's porting guide has the two reversed); bookmark events pass the string with
    `SPET_LPARAM_IS_STRING` and SAPI copies it; SAPI itself sends the start- and end-of-stream events.
  - An exception or access violation escaping any COM method **kills the host program**; every entry
    point is wrapped in `try/catch(...)`.
  - The Settings button: SAPI creates a **new instance of the UI class for every** `IsUISupported` and
    `DisplayUI` call, never calls `SetObjectToken` on it, passes the voice token as `pToken`, and
    `DisplayUI` must block until the window closes. The Control Panel item is the 64-bit `sapi.cpl`
    inside a non-elevated `rundll32`, so the 64-bit DLL serves it; a 32-bit `sapi.cpl` exists in
    SysWOW64 for the rare 32-bit configuration path.
  - `HKCU\Software\Microsoft\Speech\Voices` is not WOW64-redirected: one `DefaultTokenId` write serves
    both bitnesses, provided the HKLM token key name is identical in both views.
  - Windows 11 Smart App Control may block unsigned executables outright; SmartScreen warns on every
    new unsigned version.
- The **Settings...** button of the Speech control panel is enabled when the token has a subkey
  `UI\EngineProperties` whose `CLSID` value names a COM class implementing `ISpTokenUI`. IVONA uses the
  engine's own CLSID for it (one class implements `ISpTTSEngine`, `ISpObjectWithToken` and
  `ISpTokenUI`). The control panel is not elevated, so the dialog cannot write HKLM.
- Piper's current library is **libpiper** from OHF-Voice/piper1-gpl (v1.8.0 here; GPL v3 because of
  espeak-ng). Its C API (`piper.h`): `piper_create(model, config, espeak_data)`,
  `piper_synthesize_start(synth, utf8_text, options)`, `piper_synthesize_next(synth, &chunk)` yielding
  one chunk per sentence with float samples, `sample_rate`, `is_last`, and phoneme alignments
  (`phonemes`, `phoneme_ids`, `alignments` = sample counts per phoneme id). Options: `speaker_id`,
  `length_scale` (0.5 = twice as fast), `noise_scale`, `noise_w_scale`. Hard rule learned in the Godot
  Piper project: **one live voice per process** (`piper_create`/`piper_free` toggle espeak-ng's global
  state), and synthesis is not thread-safe. An x64 MSVC build of libpiper already exists on this machine
  (`<local piper build>\native\install`: `piper.dll` 0.9 MB, `onnxruntime.dll` 12 MB,
  `espeak-ng-data` 19 MB, 121 files). There is no 32-bit libpiper build.
- Measured here (Godot project): voice load about 0.7 s, 2.2 s of audio synthesized in 120–130 ms, a
  medium voice is 63 MB on disk and roughly as much in RAM.
- From research 02 (`docs/research/02-piper-and-prior-art.md`, 2026-10-25):
  - OHF-Voice/piper1-gpl publishes **no Windows binaries of libpiper** (only Python wheels), so the
    build compiles libpiper from the pinned tag v1.8.0 with Microsoft's `onnxruntime-win-x64-1.22.0`
    zip, exactly as the Godot project does; the Godot install is a valid, hash-recorded shortcut for dev.
  - Hugging Face voices carry **no alignment data**, so libpiper gives no word timings; sentence chunks
    are exact, word positions must be estimated from the text.
  - libpiper traps: the **last chunk arrives together with `PIPER_DONE` and must be consumed**;
    `piper_create` **throws a C++ exception** on a bad model or config; a missing espeak data folder
    makes espeak call `exit(1)` and kill the process; `piper_free` terminates espeak for every other
    synthesizer in the process; model paths go through `CP_ACP`, so paths must be ANSI-safe (use 8.3
    short names when they are not); Windows ships an old `System32\onnxruntime.dll`, so the host must
    load its own copy from its own folder; `piper.dll` and `onnxruntime.dll` import the dynamic VC++
    runtime (`msvcp140`, `vcruntime140`, `vcruntime140_1`).
  - `length_scale` is linear in measured duration (0.5 → 3.0 s, 1.0 → 4.8 s, 2.0 → 8.0 s), voice
    defaults range 0.8–1.4, so SAPI rate maps onto it relative to the voice default.
  - Catalogue: 178 voices, sample rates 16 000 / 22 050 / 44 100 Hz, 7 voices need phonemizers
    libpiper 1.8.0 lacks (`he_IL-saspeech`, `ja_JP-hi_fi_captain`, `lt_LT-reginute1`, `lt_LT-ingute`,
    `th_TH-tsync2`; `zh_CN-chaowen` and `zh_CN-xiao_ya` only partially), one key is non-ASCII
    (`pt_PT-tugão`), 20 voices are licensed non-commercial, `voices.json` overstates
    `en_US-libritts_r-medium`'s speakers (trust the model's own config). Model downloads 302-redirect to
    a signed CDN URL valid for an hour; no token needed; MD5 digests in `voices.json`.
  - Prior art: the only Piper-on-SAPI product (`mflow888/piper-chromium-sapi5`, four weeks old) uses
    the same x64-host-plus-x86-stub shape but has no settings window, one voice at a time machine-wide
    and sherpa-onnx-converted models; nothing is worth forking, and **nobody implements the Settings...
    button** (`ISpTokenUI`). NVDA 2026.1+ also accepts 64-bit SAPI voices; older NVDA and many other
    programs still need the 32-bit DLL.
- The SAPI headers (`sapi.h`, `sapiddk.h`, `sphelper.h`) of Windows SDK 10.0.26100 compile with the
  installed MSVC 14.51 for both x64 and x86 (probe compiled 2026-10-25). ATL is installed but not needed.

## 3. Architecture

Three programs plus data, all under `C:\Program Files\Piper TTS\`:

```
Piper TTS\
  bin\x64\PiperSapi.dll        SAPI engine, 64-bit (COM in-proc; also the ISpTokenUI class)
  bin\x86\PiperSapi.dll        SAPI engine, 32-bit (same source)
  bin\PiperSapiHost.exe        64-bit synthesis host: libpiper + onnxruntime, named-pipe server
  bin\PiperVoiceSettings.exe   64-bit Win32 settings window
  bin\piper.dll, onnxruntime.dll, onnxruntime_providers_shared.dll
  bin\msvcp140.dll, msvcp140_1.dll, vcruntime140.dll, vcruntime140_1.dll
                               (app-local VC runtime: piper.dll and onnxruntime.dll import exactly these
                               four, checked with dumpbin 2026-10-25; copied from VS's Redist\MSVC\<ver>\x64\Microsoft.VC145.CRT)
  espeak-ng-data\              full espeak-ng data (all languages, 19 MB)
  LICENSES\                    GPLv3 (project, piper1-gpl, espeak-ng), onnxruntime (MIT), voice model cards
C:\ProgramData\Piper TTS\voices\      *.onnx + *.onnx.json (+ MODEL_CARD); Users have Modify rights
```

Why a separate host process instead of running libpiper inside the SAPI DLL:

1. 32-bit hosts. NVDA and many SAPI programs are 32-bit; there is no 32-bit libpiper/onnxruntime build
   here, and building one is a toolchain project of its own. A thin DLL has no dependencies and builds
   for x86 in seconds.
2. Memory and load time. Every SAPI client would otherwise load its own 63 MB model for 0.7 s. One host
   per voice serves every client on the desktop.
3. Crash isolation. An onnxruntime fault kills the host, not NVDA or the game.
4. The one-voice-per-process rule maps naturally onto one host process per voice model.

### 3.1 PiperSapi.dll — the engine

One COM class, CLSID `{D845E8A9-1AB1-43D1-911B-81B81F7BCD0F}` (generated 2026-10-25, fixed for the
life of the product; the Inno Setup AppId is `{44A89756-09F7-42AD-8D7F-9EB08FBB32F2}`),
`ThreadingModel=Both`, implementing:

- `ISpObjectWithToken`: `SetObjectToken` stores the token and reads from it the string values
  `InstallDir`, `VoicesDir`, `DefaultVoice` (written by the installer or the dev registration script).
  Nothing else happens there or in the constructor: no host start, no file I/O (the call sits inside
  every program's `SetVoice`).
- `ISpTTSEngine::GetOutputFormat`: always answers `SPDFID_WaveFormatEx` with PCM, 16-bit, mono,
  **22050 Hz**, whatever the active model's native rate (the host resamples 16 kHz low-quality voices;
  medium and high Piper voices are 22050 Hz natively). SAPI converts to the device format itself. The
  method touches no mutable state (it can run concurrently with `Speak`).
- `ISpTTSEngine::Speak`: described in 3.4.
- `ISpTokenUI`: `IsUISupported` returns TRUE only for `SPDUI_EngineProperties` (NULL extra data and
  NULL `punkObject` accepted). `DisplayUI` works from `pToken` alone (SAPI hands a fresh instance of
  the class, without `SetObjectToken`): it reads `InstallDir` from the token (falling back to the DLL's
  own folder, two levels up, when `pToken` is NULL), launches `bin\PiperVoiceSettings.exe --parent
  <hwnd>` with `AllowSetForegroundWindow`, disables `hwndParent` when it is not NULL, pumps messages in
  a `MsgWaitForMultipleObjects(QS_ALLINPUT)` loop until the process exits, re-enables the parent and
  returns `S_OK` (also after Cancel). Launching an exe instead of hosting a dialog in the DLL keeps the
  DLL tiny and lets the same window open from the Start menu.
- Every exported method body is wrapped in `try/catch(...)` returning `E_FAIL` (or `E_OUTOFMEMORY`);
  `DllMain` does nothing but `DisableThreadLibraryCalls`; `DllCanUnloadNow` counts live objects.

Dependencies: Win32 only (kernel32, ole32, oleaut32, advapi32, user32, shell32), static CRT (`/MT`).
No ATL; a hand-written class factory and `DllRegisterServer`/`DllUnregisterServer` that write only the
CLSID keys (the voice token is the installer's job, so a dev build can register against a dev token).

Settings read on every `Speak` (cheap registry reads, so changes made in the settings window apply to the
next utterance without restarting anything): `HKCU\Software\Piper TTS\SAPI` values `ActiveVoice`
(string, voice id), `SpeakerId` (dword), `Speed` (dword as signed −10..10, the settings window's
slider; 0 = the voice's own pace), `NoiseScale` and `NoiseW` (strings such as `0.667`; empty or absent =
the voice config's value), `SentencePauseMs` (dword, default 200), `VolumeBoost` (dword percent
0..200, default 100, §3.4a), `Debug` (dword, 1 = log to `%LOCALAPPDATA%\Piper TTS\logs\sapi.log`); a
missing `ActiveVoice` falls back to the token's `DefaultVoice`. Text rules come from
`%LOCALAPPDATA%\Piper TTS\lexicon.json` (§3.4a).

### 3.2 PiperSapiHost.exe — synthesis host

`PiperSapiHost.exe --voice <voice-id>` loads `<VoicesDir>\<voice-id>.onnx` (+ `.onnx.json`) with
`<InstallDir>\espeak-ng-data` and serves the named pipe
`\\.\pipe\PiperTTS.SAPI.<session-id>.<voice-id>` (session id = the Windows terminal-services session, so
two logged-in users do not collide; the voice id is the file stem, sanitised to `[A-Za-z0-9_.-]`). Changed
2026-10-26: `PiperTTS.SAPI.<session-id>.<user-sid>.<voice-id>` with an explicit DACL (SYSTEM, Administrators, the
user) and a client-side check that the server is `PiperSapiHost.exe` (research 01, section 4.9).
Changed 2026-12-02: the sanitised id is not one-to-one ("my voice" and "my_voice"), so a client that finds
another voice's host on its pipe (HELLO_OK names that voice) moves, once, to `<that name>.<tag>`, `<tag>` the 8
hex digits of the voice id's FNV-1a, and starts its host with `--pipe` there; `--shutdown-all` stops those too.
`--voice-dir` and `--espeak-data` override the paths (dev and tests).

Lifecycle:

- Started on demand by the DLL (`CreateProcess`, no window, detached). The host creates the pipe with
  `FILE_FLAG_FIRST_PIPE_INSTANCE` **before** loading the model; a second host racing for the same voice
  fails to create the pipe and exits at once. Clients connect immediately and wait for `HELLO` (sent
  after the model is loaded, about a second).
- Multi-instance pipe: every connection gets a reader thread; synthesis requests go to one worker
  thread in FIFO order (libpiper is single-threaded). `CANCEL` removes a queued request or sets a flag the
  worker checks between `piper_synthesize_next` calls. Changed in 1.5 (3.4b): the worker is still one thread,
  but ONNX Runtime uses several threads inside an inference, and a `CANCEL`, the client's pipe closing or the
  host stopping also ends the inference that is running.
- Exits after 10 minutes with no connected client (`--idle-seconds` to change), on `SHUTDOWN` (sent by
  the settings window after removing a voice and by the uninstaller), or if the model fails to load (it
  then answers `ERROR` to connected clients first).
- Log: `%LOCALAPPDATA%\Piper TTS\logs\host-<voice-id>.log`, 1 MB rotation, one line per request.

Protocol (little-endian, every frame `u32 payload_length, u32 type, payload`):

| Direction | Frame | Payload |
|---|---|---|
| client → host | `HELLO` | `u32 protocol_version` (1) |
| host → client | `HELLO_OK` | `u32 protocol_version, u32 sample_rate_native, u32 num_speakers, utf8 piper_version, utf8 voice_id` |
| host → client | `ERROR` | `u32 request_id (0 = connection-level), i32 code, utf8 message` |
| client → host | `SYNTH` | `u32 request_id, i32 speaker_id, f32 length_scale, f32 noise_scale, f32 noise_w, u32 flags, utf8 text` |
| host → client | `AUDIO` | `u32 request_id, u32 chunk_index, u32 sample_rate (22050), i16 pcm[...]` |
| host → client | `DONE` | `u32 request_id, u32 status` (0 ok, 1 cancelled, 2 error) |
| client → host | `CANCEL` | `u32 request_id` |
| client → host | `PING` / host → client `PONG` | empty |
| client → host | `SHUTDOWN` | empty (host exits after answering `DONE 0`) |

`SYNTH` text is one *piece* (see 3.4), normally one sentence; the host streams one `AUDIO` frame per
libpiper chunk (espeak may still cut a piece at abbreviations, hence `chunk_index`), resampled to
22050 Hz if the model differs (linear interpolation; 44.1 kHz is averaged pairwise first), converted to
int16 with clipping, no extra gain. Host rules from research 02: the chunk returned together with
`PIPER_DONE` is consumed like any other; samples are copied before the next `piper_synthesize_next`;
`piper_create` runs inside `try/catch(...)` and the espeak data folder (`phontab` present) and the
voice files are checked **before** the call, because a missing folder would terminate the process; model
and espeak paths are passed as 8.3 short names whenever they contain characters outside the ANSI code
page; one synthesizer per process, freed only at exit; one worker thread touches libpiper.

### 3.3 PiperVoiceSettings.exe — the settings window

A plain Win32 dialog (standard controls, fully keyboard- and screen-reader-accessible; this matters
because many SAPI users are blind). Title: **Piper TTS Voice Settings**. Two tabs (a standard tab
control, Ctrl+Tab switches): **Voice** (items 1–4 below plus the volume boost) and **Speech text**
(the lexicon editor, §3.4a); the Test group, the default-voice check box and OK/Cancel/Apply sit
below the tabs and apply to both.

**Voice** tab, layout (top to bottom):

1. **Voice** group: a list view of installed voices (columns Name, Language, Quality, Speakers, Size),
   scanned from `VoicesDir` (`*.onnx` with a readable `.onnx.json`); the active voice is selected and
   marked "(active)". Buttons in two rows (1.4, §3.3b): **Use selected voice**, **Get more voices...**,
   **Add voice files...**, **Add voice from zip...**, **Remove voice**; **Test voice**, **Refresh**,
   **Open voices folder**.
2. **Speaker**: combo box, enabled only for multi-speaker voices, names from `speaker_id_map`.
3. **Speed**: trackbar −10..+10 (the `Speed` setting; a program's own SAPI rate adds to it, so
   +10 here ≈ 3× the voice's own pace); label shows the resulting factor ("1.6× faster"); **Reset**.
3a. **Volume boost**: trackbar 0–200 % (default 100 %), label shows the percentage; "Reset".
4. **Advanced** group: Noise scale and Noise W sliders (initialised from the voice config; "Voice
   default" check box returns to it), Pause between sentences (ms, default 200).

**Speech text** tab (edits `lexicon.json`, §3.4a):
- **Replacements**: list (Instead of / Say / Whole word) with **Add...**, **Edit...**, **Remove**; the
  add/edit dialog has two edit boxes and a "Whole word only" check box.
- **Swear words**: check box "Replace swear words with:" + edit box (default "bleep"); **Edit word list...**
  opens a dialog with a multi-line edit box, one word per line, and a **Restore default list** button.
- **Web links**: combo box "Say the site name" (default) / "Say 'link'" / "Skip links" / "Read in full".
- **Numbers**: check box "Speak numbers the Piper TTS way: 0 to 99 as words, three digits split (934 →
  nine thirty four), four or more digit by digit" (English voices only; the label says so).

Below the tabs:
5. **Test**: edit box with a sample sentence and a **Speak** button that speaks through SAPI using the
   Piper TTS token (so the test exercises the real engine, host and current settings). **Stop**.
6. Check box **Use Piper TTS as the default Windows voice** (writes `DefaultTokenId` under
   `HKCU\Software\Microsoft\Speech\Voices`; that key is not WOW64-redirected, so one write serves
   32- and 64-bit programs).
7. **OK**, **Cancel**, **Apply**.

**Get more voices...** opens a second dialog: it downloads `voices.json` from the Piper voice catalogue
on Hugging Face (`https://huggingface.co/rhasspy/piper-voices/resolve/main/voices.json`, WinHTTP,
cross-host HTTPS redirects followed, 20 s timeout, cached for a day under `%LOCALAPPDATA%\Piper TTS\`),
lists voices with Language, Name, Quality, Speakers, Download size, filterable by language (default:
the Windows UI language family, then "All"), and downloads the selected voice's `MODEL_CARD` (shown in a
details box, licence line included), `.onnx.json` and `.onnx` into `VoicesDir` with a progress bar, MD5
check against `voices.json`, cancel, and an atomic rename at the end (`.part` files). Files are stored
under ASCII slugs of the catalogue key (`pt_PT-tugão-medium` → `pt_PT-tugao-medium`). The seven voices
whose phonemizer libpiper 1.8.0 lacks (section 2) are not listed; **Add voice files...** refuses a
config whose `phoneme_type` is not absent, `espeak` or `text`, with a plain message. Offline or on error
the dialog says so in a message box and nothing else changes.

Writes: `HKCU\Software\Piper TTS\SAPI` (the engine's settings); files in `VoicesDir` (Users have Modify
rights there, granted by the installer). It never needs elevation. Removing the active voice is refused;
removing a voice sends `SHUTDOWN` to that voice's host first.

Command line: `--parent <hwnd>` (owner window; modal behaviour for `DisplayUI`), `--voices-dir`,
`--install-dir` (dev overrides; otherwise read from the token through SAPI).

### 3.3a Dark theme for the settings window (1.1, user request 2026-10-26)

The settings window (every dialog of `PiperVoiceSettings.exe`: main, both pages, Get more voices,
Replacement, Swear words) follows the Windows app mode with no setting of its own:

- **Decision**: dark when `HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize`
  `AppsUseLightTheme` is 0; light otherwise; **never** when a High Contrast theme is active
  (`SystemParametersInfo(SPI_GETHIGHCONTRAST)`), because the user's high-contrast colours must win.
  Live switching: `WM_SETTINGCHANGE` with `ImmersiveColorSet` re-evaluates and repaints. A command-line
  override `--theme light|dark|auto` (default auto) exists for tests and for users who want to force one.
- **Title bar**: `DwmSetWindowAttribute(DWMWA_USE_IMMERSIVE_DARK_MODE)` (attribute 20, falling back to 19
  on builds before 19041).
- **Dark mode plumbing**: the uxtheme functions Windows uses for its own apps, resolved by ordinal at run
  time and guarded by a build check (≥ 18362) and null checks: `SetPreferredAppMode(AllowDark)` (135),
  `AllowDarkModeForWindow` (133), `RefreshImmersiveColorPolicyState` (104), `FlushMenuThemes` (136). When
  any is missing the window still paints dark through the messages below but some control chrome stays
  light; nothing fails.
- **Painting** (one module, `theme.*`, used by every dialog procedure; as built in 1.1 after probing
  Windows 10 19045): `WM_CTLCOLORDLG`, `WM_CTLCOLORSTATIC`, `WM_CTLCOLORBTN`, `WM_CTLCOLOREDIT`,
  `WM_CTLCOLORLISTBOX` return the palette's brushes and set text colours; `SetWindowTheme` per control
  class where a dark class exists: push buttons, scroll bars and tooltips `DarkMode_Explorer`, single-line
  edit boxes and drop-down combo boxes `DarkMode_CFD`, multi-line edit boxes `DarkMode_Explorer` with
  their client edge painted in `WM_NCPAINT`, list views `DarkMode_Explorer` with
  `LVM_SETBKCOLOR`/`LVM_SETTEXTCOLOR`/`LVM_SETTEXTBKCOLOR` and rows custom-drawn for the selection colours,
  their header `DarkMode_ItemsView` with the text colour answered by a list-view subclass; progress bars
  switch theming off and use `PBM_SETBKCOLOR`/`PBM_SETBARCOLOR`; trackbars are painted through
  `NM_CUSTOMDRAW` (channel and thumb in palette colours, tics and focus rectangle kept). Windows 10 has no
  dark class for check boxes, group boxes, tab controls or spin buttons, and themed check-box labels,
  disabled labels and header text ignore the `WM_CTLCOLOR*` colours, so the module paints those itself
  (check boxes through `NM_CUSTOMDRAW`; group boxes, spin buttons, disabled labels, the pages' background
  and the tab strip through a window subclass; tab items through `WM_DRAWITEM`, the `TCS_OWNERDRAWFIXED`
  style being set at run time in dark mode only, because in the template it would make the light window
  classic). Every control stays the standard control with its text, state and keyboard handling. A window
  that was never dark is never touched, so light mode is the 1.0 window pixel for pixel; a window that
  was dark gets everything restored (styles, themes, subclasses, `CLR_DEFAULT` list colours) when the
  decision changes to light, and the top-level dialogs forward `WM_SYSCOLORCHANGE` to their controls so
  that a High Contrast switch while the window is open takes effect. Message boxes keep the system look.
- **Palette** (fixed): window `#202020`, controls `#2B2B2B`, borders `#3C3C3C`, text `#F0F0F0`, disabled
  text `#9A9A9A`, selection `#0A5BBF` on white text, slider channel `#3C3C3C`, thumb `#C8C8C8`.
- **Accessibility unchanged**: every control stays a standard control with the same names, roles, values
  and keyboard behaviour; contrast of text on its background ≥ 7:1 for ordinary text and ≥ 4.5:1 for
  selection highlights (white on `#0A5BBF` is 6.4:1; decided 2026-10-26).

### 3.3b Voice tab buttons: Test voice, Refresh, Open voices folder, Add voice from zip (1.4, user request 2026-11-07)

The Voice tab's buttons become two rows under the list, and the "Active voice:" label of 1.0-1.3 goes:
the status line names the voice instead (below). Row 1: Use selected voice, Get more voices..., Add voice
files..., **Add voice from zip...** (new), Remove voice. Row 2 (new): **Test voice**, **Refresh**, **Open
voices folder** (the 1.0 "Open folder" under its full name). Access keys: T Test voice (the Volume boost's
Reset gives up its Alt+T and keeps its label and Tab stop), H Refresh, F Open voices folder, Z Add voice
from zip; every other control keeps its key. The list gives up 2 DLU of height and the Advanced group 3 DLU
to make room; the page stays 205 DLU high and nothing moves outside it.

- **Test voice** speaks the Test group's sentence with the voice *selected* in the list, which need not be
  the active one, straight through that voice's host (`HostClient`: the host the engine uses too, started
  when none runs), with the page's values as they stand at that moment, saved or not: Speed (as
  `length_scale_for(voice length_scale, speed, 0)`), Volume boost (the engine's limiter gain), the
  expressiveness sliders when "Use the voice's own expressiveness settings" is unticked (else the selected
  voice's own values), Speaker (the combo's choice when the selected voice is the active one, else the first
  speaker) and Pause between sentences (silence between the sentences `split_sentences` finds). The sentence
  is spoken as typed: the speech text rules (§3.4a) belong to the Speak button, which goes through SAPI and
  the installed engine. The audio plays on the default output device through waveOut (16-bit mono at the
  host's rate), streamed as it arrives; one SYNTH request is in flight at a time (the next sentence is sent
  when the previous one's DONE arrives, so it is synthesised while its predecessor plays). The work runs on a
  thread of its own and the window stays responsive. **Stop** (the Test group's button) ends the test at
  once (playback reset, the request cancelled, the pipe closed); Speak ends a running test first, Test voice
  ends a running Speak and a running test first, Remove voice ends the test before stopping the host, and
  closing the window ends it. Status line: "Testing <name>...", then "Test of <name> finished.", "Test
  stopped.", "The voice <name> could not start: <error>. Check the logs in %LOCALAPPDATA%\Piper TTS\logs.",
  "The test of <name> failed: <error>." (the host lost, or a sentence not finished within 90 s, the engine's
  limit) or "The test could not play: <sound device error>."; an empty sentence gives "Type a sentence to
  speak first." (as Speak does) and starts nothing. The button is enabled while a row is selected.
- **Refresh** scans the voices folder again (as the window does after Add and Remove) and fills the list,
  keeping the selection on the same voice when it is still there (else the active voice, else the first
  row); the "(active)" marker follows; the active voice itself is not changed. Status line: "N voices
  installed." ("1 voice installed."; none: the no-voices line), followed by the missing-voice line when the
  active voice is no longer in the folder.
- **Open voices folder**: the 1.0 button under its full name; same behaviour.
- **Add voice from zip...** opens a zip file (Open dialog, `*.zip`) holding a voice's `.onnx`, `.onnx.json`
  and, when there is one, `MODEL_CARD`, at any folder depth inside the zip (three at most), and installs it
  as Add voice files... does: the zip is unpacked by Windows' own `tar.exe` (bsdtar, in System32 since
  Windows 10 1803; no window; it refuses `..` paths and strips absolute ones) into a fresh folder under
  %TEMP%, every `<stem>.onnx` with its `.onnx.json` beside it goes through `add_voice_from_file` (the same
  checks and messages: phoneme type, already installed) and the folder is deleted. No elevation: Users have
  Modify on the voices folder (§3.6). One voice added: "The voice <name> was added. Use this voice now?" as
  Add voice files; several: all added, the first selected, status "N voices were added."; none found: "The
  zip file holds no voice: no .onnx file with its .onnx.json beside it."; no `tar.exe`: "This Windows has
  no tar.exe to unpack zip files. Unpack the zip yourself and use Add voice files..."; unpack failure: "The
  zip file could not be unpacked: <tar's first error line>."; a voice refused: its message, as from Add
  voice files. While it runs: wait cursor and "Unpacking <file name>..." in the status line, the window
  responsive (sent messages, painting, screen readers).
- **Status line instead of the label**: the voice check's "Voice ready." becomes "Voice ready: <name>.";
  Use selected voice says "Active voice: <name>. OK or Apply saves it."
- **Self-test**: the hosts a self-test window starts listen on a private pipe (`DialogContext::test_pipe`,
  the host's `--pipe`, 20 s idle) so that they never take the installed voice's pipe; with it the self-test
  drives the voice check ("Voice ready: <name>."), Test voice ("Hello." spoken to the end, samples counted
  instead of played: the machine running the suite may have no sound device), Refresh ("1 voice
  installed."), the empty-sentence refusal, the two rows' Tab order, access keys and label room, and shuts
  the private host down. `build.py test` stages the host first when the stage is missing or older than the
  build.

### 3.4 Speak: from SAPI fragments to audio

```
Speak(flags, formatId, pwfx, pFragList, pSite):
  flags &= SPF_NLP_SPEAK_PUNC (ignored); bytes_written = 0 (offsets restart in every engine Speak)
  if no fragment has speakable text: queue any bookmark events at offset 0, return S_OK
      (NVDA's cancel is a Speak with one empty fragment; bookmark-only requests exist)
  settings = read HKCU (+ token defaults)
  conn = connection to host(settings.ActiveVoice)   // start host if needed; wait ≤ 20 s for HELLO_OK,
                                                   // polling GetActions every 50 ms: ABORT -> return S_OK
  for each fragment in pFragList:
    SPVA_Bookmark  -> queue SPEI_TTS_BOOKMARK at the current audio byte offset (lParam = bookmark text)
    SPVA_Silence   -> write SilenceMSecs of zero samples (checking actions as below)
    SPVA_Speak, SPVA_Pronounce, SPVA_SpellOut, SPVA_Section ->
        text = fragment text (SpellOut: characters separated by spaces; Pronounce: the text, phoneme ids ignored)
        pieces = sentences(text), long ones cut at clause punctuation or spaces to ≤ 200 weighted chars
        keep up to 2 SYNTH requests in flight (the host synthesizes the next sentence while this one plays)
        for each piece, in order:
          rate   = fragment RateAdj + pSite->GetRate() live value
          length_scale = voice_default_length_scale × 3^(−(settings.Speed + rate)/10), clamped 0.25..4
          send SYNTH(piece, speaker, length_scale, noise...) when the window allows
          collect the piece's AUDIO frames until its DONE (a piece is one sentence, so this is the
            same latency libpiper has anyway), checking GetActions while waiting
          emit SPEI_SENTENCE_BOUNDARY (lParam = piece offset in the original text, wParam = piece length)
          word events: split the piece into whitespace-separated words and place one
            SPEI_WORD_BOUNDARY per word, offsets distributed over the piece's audio in proportion to the
            words' weighted lengths (lParam = char offset in the original text, wParam = word length)
          write the audio in ≤ 100 ms slices; before each slice:
            actions = pSite->GetActions()
            SPVES_ABORT  -> CANCEL every in-flight request, drain, return S_OK
            SPVES_SKIP   -> GetSkipInfo; drop the rest of this piece and that many further pieces, CompleteSkip(n)
                            (from 1.5 sentences are counted, not pieces: see 3.4b C)
            SPVES_RATE   -> re-read rate; it applies to pieces not yet sent
            SPVES_VOLUME -> re-read volume now
            scale samples by (GetVolume()/100) × (fragment State.Volume/100)
          after each piece that is followed by more speech: write SentencePauseMs of silence
  return S_OK
```

Events are sent only if `pSite->GetEventInterest()` includes them (tested with `SPFEI(...)` bits),
queued with `AddEvents` **before** the `Write` that carries their audio, offsets non-decreasing.
`ullAudioStreamOffset` is the byte offset into this `Speak` call's output (22050 Hz × 2 bytes).
Bookmark events use `SPET_LPARAM_IS_STRING` with `wParam = _wtol(name)`. The engine never sends
start- or end-of-stream events. Pitch (`PitchAdj`), emphasis, `SPF_NLP_SPEAK_PUNC` and unknown XML
tags are ignored. `pcbWritten` from `Write` is ignored; the engine counts bytes itself. Text goes to
libpiper as UTF-8; espeak-ng does number and abbreviation expansion. No `pOutputSite` or fragment
pointer survives the call; the only state kept between calls is the host connection and the settings
cache, both behind a lock (one engine instance per `ISpVoice`; a program may hold several).

Error handling: host unreachable after the start-up timeout, or host crashes mid-utterance → one
respawn attempt for the same utterance; if that fails too, `Speak` returns `E_FAIL` with the reason in
the log, and the settings window shows the problem on its next launch (it runs the same health check on
start: voice files present, host starts, HELLO_OK). A missing active voice
(deleted files) falls back to the token's `DefaultVoice`; if that is missing too, `Speak` fails as above.

The sentence splitter is our own: a sentence ends at `.`, `!`, `?`, `…` (and the CJK `。！？`)
followed by whitespace or the end of text, or at a line break; a terminator after a single letter or a
common title (Mr, Mrs, Ms, Dr, St, vs, etc, e.g, i.e, No) does not end a sentence. Long sentences are cut
at `,` `;` `:` or a dash, else at a space, so no piece weighs more than 200 characters, using the
character weights of the Godot Piper project's `text_pieces.cpp` (this user's own code; its
`godot_cpp/char_utils` dependency is replaced by a small Unicode category table). Each piece keeps its
offset into the fragment's text for the events.

### 3.4a Speech text processing and volume boost (added 2026-10-25 at the user's request)

Between the sentence splitter and the host, the engine rewrites what each piece *says* without
touching the original text that events refer to (word and sentence events keep their original-text
offsets; the spoken text may be longer or shorter). Order: web links → symbol repeats (1.6, §3.4d) →
symbol runs (1.1) → repeated letters (1.2) → lexicon replacements → Roman numerals (1.6, §3.4c) →
normalization bias (1.3: terms, units, patterns) → swear filter → long words (1.2) → numbers. Rules live in a
per-user JSON file,
`%LOCALAPPDATA%\Piper TTS\lexicon.json`, written by the settings window and re-read by the engine when its
modification time changes:

```json
{ "version": 1,
  "replacements": [ { "from": "NVDA", "to": "N V D A", "whole_word": true } ],
  "censor": { "enabled": true, "replacement": "bleep", "words": ["..."] },
  "links": "site",
  "numbers": true,
  "symbols": true,
  "repeated_letters": true,
  "long_words": true,
  "long_word_limit": 20,
  "bias": "common" }
```

- **Replacements**: case-insensitive; `whole_word` (default true) matches at word boundaries, else
  anywhere; `from` may be a phrase; applied left to right, longest `from` first, each source span
  replaced once.
- **Swear filter**: whole-word, case-insensitive match against the list (a default list of common
  English swear words and slurs ships with the product and is editable); each match is replaced by the
  replacement word ("bleep" by default). Off/on per user, on by default.
- **Web links** (`http(s)://…`, `www.…`, `name.tld/path`, e-mail addresses): mode `site` (default) speaks
  "link to <second-level domain> dot <tld>" ("link to github dot com"), `link` speaks "link", `skip`
  removes it, `full` leaves the text to espeak-ng.
- **Numbers** (English voices only, i.e. the active voice's `language_family` is `en`; on by default): a
  standalone digit run, optionally with a leading minus, thousands separators and a decimal point, is
  rewritten: 0–99 → number words ("ninety nine", "zero"), a leading minus → "minus"; exactly three
  digits → hundreds digit as a word plus the last two digits: `934` → "nine thirty four", `105` → "one oh
  five", `900` → "nine hundred"; four or more digits → digit by digit (`4435` → "four four three five",
  `1,000` → "one zero zero zero"); a decimal part is always digit by digit after "point" (`3.14` → "three
  point one four"). Digit runs glued to letters (`x86`, `MP3`), times (`10:30`), ordinals (`1st`) and
  dates with slashes are left to espeak-ng.
- **Symbol runs** (1.1, user request 2026-10-26; on by default, `"symbols": true` in `lexicon.json`,
  check box "Shorten runs of symbols to three characters" on the Speech text tab): a run of consecutive
  characters that are neither letters, digits nor whitespace and that is longer than three characters is
  cut to its first three: `!@$@$!@!@%$` → `!@$`, `Wow!!!!!! Really???` → `Wow!!! Really???`, `........` →
  `...`, `<<<<>>>>` → `<<<`; runs of three or fewer are untouched; whitespace ends a run. One character is
  one code point together with what extends it (combining marks, variation selectors, skin tones,
  zero-width joiners, flag pairs), so a single emoji sequence (🏳️‍🌈, 👨‍👩‍👧‍👦) or a letter with stacked
  diacritics is never cut; beyond U+FFFF only the emoji and pictograph blocks (U+1F000–U+1FAFF) count as
  symbols, so words in supplementary scripts are left alone. Meaningful runs are shortened too (★★★★☆
  → ★★★); the check box (access key Alt+S; Alt+Y is Apply's) turns the rule off. Applied right after
  the web-link step, before replacements, so a replacement can still target the shortened text.
  Language-neutral. Decided 2026-10-26: the label carries no example such as "(!!!!!! becomes !!!)",
  which a screen reader at a low punctuation level voices as noise.
  Details settled by the Task 13 review (2026-10-26): a run continues across the splitter's hard cuts
  (pieces that start exactly where the previous one ended), so a 100-emoji line still yields three; a sign
  or currency glued to a digit (`-`, `+`, `$`, `#`, `£`, `€`, `¥`) ends the run before it and is never
  dropped, so `Coffee.........$2.50` keeps its price; letters that Windows' character table does not know
  (Georgian Mtavruli, Javanese, newer Han) count as letters, not symbols. Known and accepted: a replacement
  or swear-list entry written with four or more symbols in a row cannot match while the rule is on (write
  the shortened form, or untick the box); links read in full are shortened like any other text; some
  Indic spacing marks and invisible format characters still count as symbols of their own (ledger).
- **Repeated letters** (1.2, user request 2026-10-26, approved design; on by default, `"repeated_letters": true`,
  check box "Shorten runs of the same letter to three" on the Speech text tab): a run of more than three of
  the same letter, compared case-insensitively, each letter with its extenders as in the symbol rule, is cut
  to its first three: `wwww` → `www`, `aaaaaaaaaaaaaaaaaaaaaaaaa` → `aaa`, `soooooo` → `sooo`, `AAAAAaaaa` →
  `AAA`, `Hellooooo!!!!!` → `Hellooo!!!` (the symbol rule cuts the `!`s). Runs of three or fewer are untouched
  (`Schifffahrt`), as are digits (place value), symbols (their own rule) and any word that contains a digit
  (`0xFFFFFFFF`, `FFFF0000`: hex numbers and codes keep their value; decided 2026-10-26 after the Task 14
  review). Letters are what the symbol
  rule calls letters. Language-neutral. Applied right after the symbol rule, before replacements.
- **Long words** (1.2, user request 2026-10-26, approved design; on by default, `"long_words": true` with
  `"long_word_limit": 20`, 10 to 100; check box "Skip long words" and the number box "longer than … characters"
  on the Speech text tab, the number box enabled only while the box is ticked): a word, i.e. a maximal run
  of letters and digits (each with its extenders; no whitespace or other character inside), of more
  characters than the limit is removed; the whitespace around it stays, since two spaces are nothing to the
  voice and removing one could glue neighbours (`call +… now` must not become `call +now`): `my key is
  laksjdhasd090a980sadasda ok` → `my key is  ok`. Exactly the limit stays; hyphens, apostrophes and underscores split words, so `state-of-the-art`
  is untouched; `antidisestablishmentarianism` (28) is skipped at 20, so users of languages with long
  compounds raise the limit or untick the box. Applied after the replacements and the swear filter, so a
  replacement whose "Instead of" is a long word still rescues it (its "Say" text is spoken), and before
  the number rule (a digit run longer than the limit is skipped, not read digit by digit). A piece left
  empty is silent, as with skipped links. Scripts that write no spaces between words (Han, Hiragana,
  Katakana, Bopomofo, Thai, Lao, Khmer, Myanmar, Tibetan) never form a long word: each of their characters
  is a word of its own, so a Chinese clause is left whole (decided 2026-10-26 after Task 14 found a
  22-character clause skipped); Hangul writes spaces and stays a normal letter script. Both 1.2 rules
  continue across the splitter's hard cuts like the symbol rule: the carried state holds the symbol run, the
  current letter with its run, and the current word's length, so a 300-letter run gives three letters once
  and a token cut in two stays skipped. Known and accepted: a replacement or swear word written with four
  or more of the same letter in a row cannot match while the letter rule is on; a replacement whose "Say"
  text is one word over the limit is skipped like any other; a word that the splitter cuts in two with its
  first part within the limit has that part spoken (rare: only tokens over 200 characters are cut);
  letters are compared by their first code point, so an `e` with a separate combining accent joins a run
  of plain `e`s; German compounds and long camelCase identifiers over the limit are skipped by design (raise
  the limit, untick the box, or add a replacement). The limit box is named "longer than (characters):" for
  screen readers. In "Say the site name" link mode a site label longer than the limit would be skipped
  ("link to dot com"), so such an address is spoken as "link" instead (the link rule gets the limit).
- **Normalization bias** (1.3, user request 2026-10-31, approved design): a drop-down "Normalization bias" on
  the Speech text tab, above the Numbers box: None, Common (default), Computers, Medical, Engineering,
  Financial, Military; `"bias": "common"` in `lexicon.json` (a missing or unknown name reads as common,
  "none" turns the bias off). Each bias is a dictionary shipped as `{app}\bias\<name>.json` (format and
  conventions: `data/bias/README.md`; researched per field). Common is the base of every other bias: the
  engine merges the field's file over `common.json` (the field's entries win where a `from` or a unit key
  is the same; the patterns are the field's only), so a Medical user still hears "by the way" for btw. The
  three parts are applied in the order units → terms → patterns, for English voices only (the dictionaries
  are English; a French voice keeps "5 km" as it is, like the number rule), right after the user's
  replacements, so the user's own rules win:
  - **terms**: how the field says an acronym or shorthand aloud, spelled ("CPU" → "C P U"), as a word ("SQL" →
    "sequel") or expanded ("BP" → "blood pressure", "btw" → "by the way"); whole-word matches (neighbours
    neither letters nor digits), longest `from` first, each source span once; a `from` with an uppercase letter
    matches that exact casing only ("IT" never touches "it"), an all-lowercase `from` matches any casing. The
    same letters read differently per bias ("ER", "AC", "CO", "IR", "PT"), which is the point. In a spoken
    form a standalone capital "A" means the letter: the loader turns it into "eh", which the voices read as
    the letter name (espeak-ng reads a bare "A" as the article "uh").
  - **units** written after a number, glued or with one space (`5mg`, `5 mg`, `0.5mL`, `16GB`): the number is
    kept for the number rule and the unit becomes its words, singular for exactly 1 ("1 mg" → "1 milligram",
    "5mg" → "5 milligrams"); keys are matched exactly ("mL" and "ml" are two keys), longest key first
    ("mg/dL" before "mg"); units run before terms, so "yr" can be both a unit after a number and a
    standalone term. A one-letter unit key (V, W, N, J, x, y) matches only glued to its number and never
    before an apostrophe ("65W", "15x"; "Figure 5 W" and "the 5 W's" are labels); a dot right after a unit
    with a lowercase letter following is swallowed ("5 min. later"), and a unit followed by an apostrophe
    is left alone; a number glued to a letter ("x5mg") or to a currency sign ("$5mm") takes no unit.
  - **patterns** in code, switched on by the file: `military_time` (Military): a standalone four-digit `hhmm`
    with hh 00-23 and mm 00-59 is read as the military says it when it starts with 0 (0000-0959) or, for
    1000-2359, when a suffix `Z`, `hrs`, `hours` or `h` follows (glued or after one space) or a cue word
    precedes it (at, by, until, till, from, to, NLT, NET, before, after, between, around, approx,
    approximately, @), so "2000 troops" and "1500 rounds" stay numbers while "at 2000" and "1430hrs" are
    times; a range "a-b" is a time when its first number qualifies and both are valid; never after "UTC-"
    or "GMT+", and a suffix is not taken when a dot and a letter follow it ("0600 H.Q."): "0600" → "zero six hundred", "1430" → "fourteen thirty", "0605" → "zero six zero five", "0015" →
    "zero zero fifteen", "2359" → "twenty three fifty nine", "0600Z" → "zero six hundred zulu", "0600 hrs" →
    "zero six hundred hours"; "2400", "1260", three- or five-digit runs are untouched; a year such as 2026 stays with the
    number rule unless a cue precedes it ("by 2026" → "by twenty twenty six"). `money_magnitudes` (Financial): a number with a
    magnitude letter (K/k thousand, M/m/MM/mm/mn million, B/b/bn/bln billion, T/tn trillion), with an integer part of up
    to three digits and an optional decimal part, or a decimal part alone after a point that no letter or digit
    precedes, is read as an ordinary number plus the magnitude ("250K" → "two hundred fifty thousand", "1.5M" → "one
    point five million", ".5M" → "point five million"); with a currency sign before it ($ € £ ¥)
    the currency follows ("$1.5M" → "one point five million dollars", "$.5M" → "point five million dollars", "£10k" → "ten thousand pounds"; the currency is
    always plural, since an amount with a magnitude is never one); amounts without a magnitude ("$2.50") stay as they are (the voice reads them).
  The engine loads the chosen file from the install folder when the lexicon names it and re-reads it when its
  modification time changes; a missing or malformed file is logged once and the other file still applies
  (the bias is off only when neither Common nor the field loads). The drop-down lists the
  seven fixed entries. Known and accepted: the dictionaries are English-centric; a term whose `from` is a word
  in another language is still replaced (choose None or another bias); redundant entries (a reading the voice
  already gets right) are allowed; the researcher's exclusion rules (`data/bias/README.md`: no ordinary English
  words, no single letters, no profanity) and a checker script (`tools/check_bias.py`) guard the files.
  Loader limits (decided after the Task 16 review): a file over 1 MB, an entry with a control character, a
  `from` over 40 characters or without a letter or digit, is an error; error messages never echo nested
  JSON; a file that exists but fails to read keeps its last good dictionary. The sentence splitter knows two
  kinds of dotted abbreviations from 1.3: titles that stand before a name or number (Mr., Dr., Sgt., Lt.,
  Col., Capt., Gov., Rep., Fig., Vol., …) never end a sentence; abbreviations that stand after a word
  (Corp., Bros., Co., Inc., Ltd., Rd., Ave., Esq., Jr., Sr., etc., approx., the months, a.m., p.m.) end one
  when a capital letter follows ("Acme Corp. Then he left." splits, "Acme Corp. is big" does not); a dotted
  term that ends a piece keeps its full stop in the spoken text ("Acme corporation."), so the voice still
  hears the sentence end (decided 2026-10-31 after the fix-round review). Installed dictionaries are
  replaced by updates (a per-user copy is a later release).
- **Volume boost**: HKCU `VolumeBoost` (REG_DWORD percent 0..200, default 100) multiplies the engine's
  gain (`site volume × fragment volume × boost`); above full scale a soft-knee limiter (linear up to 80 %
  of full scale, `tanh` compression above) keeps peaks from hard clipping. 0 % is silence.

### 3.4b Response time: synthesis threads, a cancel that stops at once, an early first piece (1.5, user request 2026-11-08)

The user noticed "a slight increased delay sometimes when reading stuff" and asked whether NVDA or the text rules
cause it. Measured on the installed 1.4.0 with the 3,949 requests NVDA made on 2026-11-08
(`docs/research/latency/2026-11-08-assessment.md`):

- The engine's text work costs 0.25 ms for a normal utterance and 0.12 ms per further 1,000 characters. It is
  not the delay.
- Speech starts when the whole first piece is synthesized: 55 ms + 4.6 ms per byte of text (median 110 ms,
  90th percentile 359 ms, 99th 937 ms; a piece of 200 characters about 1 s).
- libpiper 1.8.0 runs ONNX Runtime on one thread: the host used 1 core of 16. Upstream changed that after 1.8.0
  (half the hardware threads, at most 4), in no release yet.
- A cancelled request runs on until its sentence is done (the host reads the cancel flag between libpiper
  chunks, and a piece is one chunk): 313 requests were cancelled while running, 280 new requests started the
  instant one of those ended, 44 of them behind 300 ms or more of work nobody would hear.

Three changes follow, largest effect first, and one small one. None adds a control to the settings window. The
user approved them on 2026-11-08 ("Yes, speed it up") and was away while the details below were set; the thread
count and the early first piece each have a switch, so those two choices are undone without a rebuild.

**The libpiper patch.** `patches/libpiper/0001-session-options-and-cancel.patch` changes piper1-gpl v1.8.0's
`libpiper/include/piper.h`, `include/piper_impl.hpp` and `src/piper.cpp`; `build.py libpiper` applies it to the
pinned checkout before the CMake build, and from 1.5 the product ships that build of `piper.dll` (3.7). A caller
that passes the old struct size and never calls the new functions gets 1.8.0's behaviour.

- `piper_create_options` gets five fields at its end, each read only when `struct_size` covers it, each 0 for
  1.8.0's behaviour: `int intra_op_num_threads` (threads ONNX Runtime may use inside one inference; the calling
  thread is one of them); `int graph_optimization_level` (1 none, 2 basic as in 1.8.0, 3 extended, 4 all);
  `int enable_cpu_mem_arena` (1 turns the CPU memory arena on); `const char *const *session_config` (NULL, or
  `key, value, key, value, ..., NULL` for the session's `AddConfigEntry`); `const char *const *run_config` (the
  same form, for the run options every inference uses; added after the first benchmark, to measure the arena's
  shrinkage). `piper_init_create_options` zeroes them.
- `PIPER_CANCELLED` (2), a new return code of `piper_synthesize_next`.
- `void piper_synthesize_cancel(piper_synthesizer*)`, callable from any thread while another is inside
  `piper_synthesize_next`: it sets the synthesizer's cancel flag and the terminate flag of the run options that
  every `Run` uses from now on (`Ort::RunOptions::SetTerminate`). `piper_synthesize_next` then returns
  `PIPER_CANCELLED`: at once when the flag is set before it runs the model, or when ONNX Runtime ends the run
  with its terminate error. It drops the sentences still queued and leaves the synthesizer usable. An error of
  the run that no cancel asked for stays what it was in 1.8.0 (an exception through the C API, which the host
  catches).
- `void piper_synthesize_reset_cancel(piper_synthesizer*)` clears both flags. The caller calls it before the
  next synthesis; `piper_synthesize_start` does not clear them, so a cancel that arrives between the host
  taking a job and libpiper starting it is not lost.

ONNX Runtime reads the terminate flag between the nodes of the graph, not inside one, so a cancel takes effect
when the node that is running ends: milliseconds, at worst a few tens.

**A. Synthesis threads (host).** The host passes `intra_op_num_threads` = the number of physical cores, at most
`kAutoThreadCap` = 4 (upstream's cap; cores from `GetLogicalProcessorInformationEx(RelationProcessorCore)`,
on a CPU with cores of several efficiency classes only those of the highest class) and at most one less than
the logical processors, at least 1: on its own the host never takes every logical processor, because the
screen reader and the speaking program need one (4 cores without a second thread per core give 3 threads, 2
such cores give 1; added after the whole-branch review, which saw that the benchmark's machine could not show
this case). Two overrides, the first that applies and taken as given: `--threads N` on the host's command line
(1..64, for the tests and the benchmark), then HKCU `Software\Piper TTS\SAPI` `Threads` (REG_DWORD 1..64, read
when the host starts; absent or 0 = automatic). The host logs the number and where it came from. The worker
stays one thread and one request runs at a time.

**A2. The memory arena, thread spinning and the host's priority (host; decided by the benchmark, below).** The
host also passes `enable_cpu_mem_arena` = 1, the run option `memory.enable_memory_arena_shrinkage` = `cpu:0` and
the session option `session.intra_op.allow_spinning` = `0`, and it runs at above-normal priority
(`SetPriorityClass(ABOVE_NORMAL_PRIORITY_CLASS)` when it starts to serve a voice; a failure is logged and
otherwise ignored) whenever its synthesis threads leave a logical processor free: always with the automatic
count on a machine with more than one logical processor, and not when `Threads` asks for every one of them
(above-normal threads on every processor would hold up the screen reader for the length of each inference).
The arena makes ONNX Runtime keep and reuse the memory of an inference's intermediate tensors instead of
allocating and freeing each one: the largest single gain measured. Shrinkage gives that memory back after each
inference. With a medium voice the host then rests at about 140 to 195 MB (about 105 to 110 MB in 1.4). While
a piece is synthesized it needs more, in 1.4 as in 1.5, and how much follows the length of the piece's audio:
about 300 to 400 MB for a full piece at the usual speeds (255 to 315 MB in 1.4), about 720 to 830 MB at the
slowest `Speed` the model takes (length scale 4; 570 to 700 MB in 1.4). High-quality voices were not measured.
All of these live in one place, `src/common/synth_tuning.*`, with no setting of their own: `Threads` is the one
knob.

**B. A cancel that stops at once (host).** When the worker takes a job it calls `reset_cancel`; when
`cancel_jobs_of` flags the running job (a `CANCEL`, the client's pipe closing, the host stopping) it calls
`cancel`. Both happen under the queue lock, so a cancel always meets the job it was meant for and never the
next one. A `PIPER_CANCELLED` from libpiper, or an error while the job's flag is set, answers `DONE 1` as a
cancelled request did before. Audio frames already posted stay posted; the engine ignores frames of a request
it no longer waits for. Target: the worker is free within 100 ms of the cancel, whatever the sentence's length
(the host test measures it against a sentence that takes several times longer). The engine's cancel needs no
change. When it notices an abort while a piece's audio is being written, the `DONE`s now arrive inside its
250 ms drain and it keeps its connection; when it notices one while it waits for a piece, it closes the
connection as before, and the host, seeing the pipe close, ends the inference. Measured: libpiper returns 1 to
3 ms after the cancel, the host answers within one timer tick (the same sentence ran on for 1.4 s before). A
host of 1.5 beside a `piper.dll` that lacks the cancel call (Setup interrupted by a running host, until the
restart it asks for) still speaks: the host looks the two functions up when it loads the DLL, does without
them and logs a line, and Setup installs `piper.dll` before the host so that this pairing is the rare one.

**C. An early first piece (engine).** The first piece of a Speak is what the listener waits for; every later
piece is synthesized while an earlier one plays. So for the first piece of a Speak (no piece before it in the
plan, not a SpellOut piece) that weighs more than 60: it is cut after the first clause mark (`,` `;` `:`, a
hyphen-minus, an en dash or an em dash) that whitespace follows and that leaves at least 20 of weight on each
side; a piece without such a mark is not cut. The first part gets `sentence_end` false (no sentence pause after
it; events, bookmarks and source ranges as for any cut piece), the rest is the next piece. The cut is made on the
original text, before the text rules, like every other cut. HKCU `QuickStart` (REG_DWORD, default 1; 0 turns the
cut off) is read with the other user settings at each Speak. Accepted: the voice renders the two parts
separately, so the join after that first comma can sound slightly different from the uncut sentence (the same as
the cut of a sentence over 200 since 1.0); on a slow computer a pause can follow the first clause while the rest
is synthesized, and the sentence still ends no later than before. Why 20: the first part must play long enough
to cover most of the next piece's synthesis; audio is roughly 15 times longer than its synthesis on the user's
CPU with one thread (an estimate from the host log; the benchmark reports the ratio). With the first clause a
piece of its own, a skip has to count sentences, not pieces, as it did until 1.4 (where only a sentence over 200
was ever in several pieces): a client's "skip one sentence" while the first clause plays drops the rest of that
sentence too and resumes at the next one; a piece that does not end a sentence (a part of a cut sentence, a
SpellOut piece) goes with the sentence end that follows it; `CompleteSkip` reports sentences. The counting is a
function of its own in `speak_plan`, unit-tested.

**The small one.** `pipe_io` asks `should_abort` every 10 ms instead of every 50 while a read waits, so an abort
during the wait for the first piece ends the Speak up to 40 ms sooner.

**Benchmark.** `python build.py bench` runs `piper_bench.exe` (x64, links libpiper directly; one configuration
per process, since a process holds one synthesizer). For a configuration it loads a voice, synthesizes one text
to warm up, then synthesizes a fixed set of texts (short, medium, long, digits, spelled letters, code-like)
several times and reports for each the median and the minimum time, the audio length and the ratio of the two,
plus the load time, the peak working set and the CPU time. The driver in `build.py` runs the matrix and writes
`build/bench/` (a CSV and a summary): threads 1, 2, 3, 4, 6, 8 with everything else as in 1.8.0, for the bundled
voice and, when it is in `ProgramData\Piper TTS\voices`, the user's active voice, at length scales 1.0 and 1.25;
at the chosen thread count one change at a time (optimization level 3 and 4, the arena on,
`session.intra_op.allow_spinning=0`, `session.set_denormal_as_zero=1`); threads 1, 2 and 4 with the process
confined to 2 cores and to 4 cores, standing in for small CPUs; normal against above-normal priority while one
busy thread per logical processor of one half of the CPU competes (the load and the benchmark confined to that
half, so the rest of the machine, and the user's screen reader, stay responsive). A fifth part was added after
the first numbers (`--part 5`): at 3 threads the arena with and without shrinkage and with spinning off, then the
thread curve with the arena and shrinkage on. Decision rules, the numbers and the outcome go to the research
note's section 4:

1. `kAutoThreadCap`: the smallest of 2, 3, 4, 6, 8 whose median is within 10 % of the best. Never more threads
   than cores.
2. A session option other than the threads is adopted only when it cuts the median by 10 % or more with audio of
   the same length within 1 %, and for the arena only when the working set after the long texts stays under
   350 MB.
3. Above-normal priority for the host process is adopted when it cuts the median under load by 25 % or more and
   changes nothing measurable without load.

Decided 2026-11-08 (the research note's section 4 has the numbers and the reasons): `kAutoThreadCap` stays 4 (the
curve measured with the arena on yields 4, by a margin inside the noise of that evening's machine; 3 would cost up
to 11 %); the arena is adopted together with its shrinkage, which a fifth part of the benchmark measured after
the arena alone had failed rule 2's memory condition on the user's voice (386 MB at rest; 178 MB with shrinkage,
for 4 to 14 % of the arena's speed); thread spinning is turned off beside rule 2, because it leaves the speed
within noise and saves a quarter to a third of the CPU time; optimization levels 3 and 4 and
`session.set_denormal_as_zero` are not adopted (no repeatable gain); the host runs at above-normal priority
(38.5 % less time under load, 0.6 % without). Together (the benchmark's sixth part, `--part 6`): the ten
benchmark texts take 2.65 to 2.81 times less time than in 1.4.0's configuration on the bundled voice and on the
user's two voices.

**Tests.** The libpiper test and the benchmark synthesize with both noise scales 0, which makes the audio's
length repeatable. A libpiper test (x64, `build.py test`): the patched API on the bundled voice (threads 1 and 4
give audio of the same length within 1 %; a cancel from a second thread during a long sentence returns
`PIPER_CANCELLED` within 100 ms; the next synthesis after `reset_cancel` succeeds; a second cancel before any
synthesis makes the next `piper_synthesize_next` return `PIPER_CANCELLED` at once). Host test, on a host with
one thread: a `CANCEL` sent once that host has spent 20 ms of CPU time on a long sentence (so the inference is
running, not queued) gets `DONE 1` within 150 ms and a request right behind it finishes in its own time; the
same when the first client just closes its pipe; `--threads 1` and the automatic count both synthesize, and the
log names the count; a host the test starts runs at above-normal priority. Unit tests: the early cut (weights at the limits, marks too early or too late, no mark,
only the first piece, SpellOut first, offsets, `sentence_end`, bookmarks, `QuickStart` 0), the skip count
(sentences, with cut pieces and SpellOut pieces) and the thread choice (1, 2, 4, 16 cores, cores without a second
thread, a hybrid CPU, the overrides and their limits, when the priority is raised). The host test also compares
the thread counts of a one-thread and a three-thread host. Checked by hand once: a 1.5 host beside 1.4.0's
`piper.dll` speaks and logs that it cannot cancel. At the release gate the SAPI smoke speaks a sentence that is
cut early and counts its sentence and word events. No test may count on a text still being synthesized
after a fixed wait, because the host only gets faster: the settings self-test's Stop check speaks 400
sentences (about 30 s of synthesis on the developer's machine, stopped 0.3 s into them) and requires Stop to
return within 1 s, and the host test's cancel after the first chunk speaks 40 sentences.

**Not in 1.5.** Upstream's streaming for split voices (an encoder and a decoder file beside the model, the
decoder run in chunks, first audio after one chunk whatever the sentence's length): it needs every voice split
with a Python tool and an engine that writes chunks as they arrive, while word events are placed over a whole
piece today; a candidate for a later release once upstream has released it. Moving the pin from v1.8.0 to an
unreleased upstream commit. A second worker or a second synthesizer (espeak-ng allows one synthesizer in a
process). Trimming leading silence in the engine (NVDA has trimmed it itself since 2025.1).

### 3.4c Roman numerals (1.6, user report 2026-11-13)

**The report.** "Diablo IV" was read "diablo roman four"; it should be "Diablo four". The user then asked for the
other cases the assessment had listed as well: single letters after a title ("Grand Theft Auto V"), numerals
above 49 ("Super Bowl LVIII"), rulers ("Henry VIII") and the intravenous "IV".

**Cause.** eSpeak NG's English translator tries every word that is not in its dictionary, is written all in upper
or all in lower case and has two or more letters as a Roman numeral of value 2 to 49 (`numbers.c`,
`TranslateRoman`; `min_roman` 2, `max_roman` 49), and speaks the dictionary word `_roman` ("roman") before the
number. Its `en_list` also lists `VI` as an abbreviation, so a lone "VI" is spelled. The speech text rules of
3.4a knew no Roman numerals; a few bias terms did it by hand ("Basel II", "stage iv").

**Layer 1, the dictionary: the word "roman" is never spoken.** The English dictionary that ships
(`espeak-ng-data/en_dict`) is compiled from eSpeak NG's `dictsource` at the commit libpiper pins, with
`patches/espeak-ng/*.patch` applied. The patch deletes one line of `en_list`: `_roman`. Every numeral eSpeak NG
recognizes is then read as the bare number: "Diablo IV" has the phonemes of "Diablo 4", "World War II" those of
"World War 2", "(ii)" is "two". `VI $abbrev` stays, so a lone "VI" is spelled as in 1.5.0: it is also the
abbreviation for "visually impaired" ("blind and VI users"), and the user of this voice is blind; the titles rule
of layer 2 writes 6 where a listed title stands before it ("Civilization VI"). No other data file changes and the
library is not rebuilt for it: the dictionary is a data file, and compiling the unpatched sources with the build's
own `espeak-ng.exe` gives upstream's `en_dict` byte for byte (checked 2026-11-13), so the shipped file differs from
upstream's by exactly the patch. `max_roman` stays 49: above it lower-case words such as "mix", "mm", "cm" and "di"
would turn into numbers. `python build.py libpiper` applies the patch and compiles the dictionary; `build` refuses
an install tree whose dictionary was not made that way, and `installer` a stage whose `en_dict` is not that file.

**Layer 2, the rule `rewrite_roman_numerals`** (text_rules; English voices only, like the number rule;
`TextRules::roman_numerals`, on by default, `"roman_numerals"` in `lexicon.json`). It runs right after the user's
replacements and before the normalization bias: the bias spells acronyms as single capital letters ("ID" → "I D",
"VIP" → "V I P", medical "IV" → "I V", computers "VI" → "V I"), and the rule must never take those letters for
numerals. Running first, it judges the text as the program wrote it ("Phase IV trial" is "Phase four trial" under
Medical too); the price is the few contexts a bias term would have made (Common writes "w/ IV access" as "with IV
access" after the rule has passed, and eSpeak NG reads "with four access"). The number rule after the bias reads the digits it writes. There is no control for it
in the settings window: the Speech text tab has no room left at 175 % scaling (Known gaps), and the switch only
serves until a misreading is fixed in a release; the window keeps the value it finds in the file. The rule looks at
a numeral written in CAPITAL letters in strict modern form (the letters I, V, X, L, C, D, M; value 1 to 3999;
"IIII", "VX" and "IC" are no numerals) that stands as a whole word (a possessive `'s` may follow it), at the words
directly before it in the same piece and at the word after it. Those words are separated from the numeral and from
each other by exactly one space (U+0020 or U+00A0): two or more spaces, a tab or a line break end the context,
because NVDA joins separate screen elements with two spaces ("Title  I Am Legend", where "Title" is a column
header, stays as written). Emphasis marks around a word or numeral are looked through: one or more of `*`, `_`,
`~` and the backtick directly before a word, or directly after a word or a numeral, are no part of it when the
rule compares the words with its lists, and they count as a boundary before and after a numeral, so "*World War
I*" is read as "World War I" and "an *IV* drip" as "an IV drip" (the marks stay in the text; §3.4d leaves one mark
of each run). Inside an identifier the marks are no boundary (fix round D): a mark run after the numeral ends it
only when no letter or digit follows the marks, and one before it starts it only when no letter or digit stands
before the marks, so "an IV_drip line", "Final Fantasy X_Y" and "a*IV drip" stay as written while "_Henry VIII_
ruled" and "an *IV* drip" are read as before. A single C, D, L or M is never a numeral. One guard comes first,
for a single I, V or X:

- **A spelled word is not a numeral.** It stays as written when the word before it is a single capital letter, or
  the word after it is a single capital letter other than A and I ("Category I D", "Scene X Y"; "Part I A New
  Hope" and "Chapter V I describe" go on to the parts below). This keeps what a user's own replacement may have
  spelled. (No listed phrase ends in a one-letter word, so the half for the letter before only guards future
  list entries.)

Then the first of these that applies:

1. **Heading words.** The words before the numeral end in a heading word or phrase (compared without case:
   chapter, part, world war, super bowl, ...) and its value is at most 89 (no C, D or M): the numeral becomes its
   number in digits. "Chapter IV" → "Chapter 4", "World War I" → "World War 1", "Super Bowl LVIII" → "Super Bowl
   58", "Chapter XLII" → "Chapter 42", "Title IX" → "Title 9"; "Psalm CXIX", "Book CD" and "Section DC" stay as
   written. A single I, V or X only when the phrase's first letter in the text is a capital ("Part I", "Volume V",
   "Title X"; but "in part I agree" has the pronoun, "volume V and temperature T" a variable and "reach level X to
   unlock it" a placeholder).
   **The pronoun.** After a heading phrase of one word, a single I stays when the word after it, compared in lower
   case, is one of the words that usually follow the pronoun (`after_pronoun_i`: am, think, read, ever, never, and
   base-form verbs such as show, discuss, explain, describe, since a numeral as a subject takes "shows"): "The Best
   Book I Read This Year", "In this Part I argue that", "In this Chapter I show how it works". After a phrase of
   two or more words the numeral is near certain and the list holds words that follow a numeral as often (took,
   made, never, also), so there is no such check: "World War I took four years" → "World War 1 took four years",
   "Super Bowl I made history" → "Super Bowl 1 made history". The price after one word: a listed word keeps the
   letter where the number is meant ("Episode I made me cry", "Part I also covers"), and a verb that is not listed
   still converts ("In this Episode I sing" → "Episode one sing").
2. **Rulers.** The word or words before the numeral are a regnal name written with a capital letter (Henry,
   Louis, John Paul, ...; "innocent IV" and "urban II" in lower case are not names): the numeral becomes "the" and
   its ordinal in words, for values 2 to 99. "Henry VIII" → "Henry the eighth", "Louis XIV's court" → "Louis the
   fourteenth's court". A name may be one word written with a hyphen ("Hans-Adam II" → "Hans-Adam the second");
   another word with a hyphen is read by its part after the last hyphen, as any word before a numeral is. A single
   V or X only for the rulers listed with that letter ("Henry V", "Pius X", "Frederik X"; "Michael X" and "Mary V"
   stay as written), and a single I never by the name alone. Any single letter counts when a royal title (king,
   queen, pope, ...) stands right before the name or a possessive follows the numeral ("Queen Elizabeth I", "King
   Olav V", "Charles I's"), whatever word follows, since the pronoun has no place there: "Queen Elizabeth I never
   married" → "Queen Elizabeth the first never married", "Pope Leo I met Attila" → "Pope Leo the first met
   Attila". Without either, "I told Charles I was leaving" has the pronoun. A single V or X followed by a full stop
   and a word that begins with a capital letter is an initial and stays ("James V. Forrestal").
3. **Intravenous.** Nothing of this part applies when the word before "IV" makes it a number (`iv_not_before`:
   class, type, model, ...: "Class IV medications", "type IV therapy" stay). Otherwise "IV" (and "iv") becomes "I
   V" when the word before it is one of a short list (an, the, her, via, ...) and the word after it neither begins
   with a capital letter nor is one that means the number ("the IV Corps", "the IV chord", "the IV remake"); or the
   word after it is a clearly medical noun (drip, fluids, ...); or the word after it is a generic one (line,
   access, use, ...) and either "IV" is the first word of the piece or the word before it is one of a list of
   prepositions and clinical verbs ("IV access obtained", "placed IV line", "for IV use"). "Diablo IV access",
   "diablo IV team", "Diablo III, IV use the same engine" and "Diablo III and IV use the same engine" stay numbers.
4. **Titles.** A single V, a single X or "VI" after one of the listed titles (compared without case; each title
   says which of the three it takes): its number in digits. "Grand Theft Auto V" → "Grand Theft Auto 5", "final
   fantasy X" → "final fantasy 10", "Civilization VI" → "Civilization 6", "gta VI" → "gta 6"; "Diablo VI" stays
   as written and eSpeak NG spells it.

Anything else stays as written: layer 1 reads it ("Diablo IV", "Final Fantasy VII", "(iii)"), or it is a letter
("Mega Man X", "Malcolm X", "Vitamin D", "Susan V", and the pronoun), or eSpeak NG spells it (a lone "VI"). The
digits are read by the number rule, or by eSpeak NG when that rule is off, so a Roman numeral sounds like the same
number written in digits. Ordinals are written in words because eSpeak NG reads "8th" but not "8th's".

**The lists** (heading words, titles with their numerals, regnal names, royal titles, the words after the pronoun,
the words around "IV") are compiled into the engine, as the swear words are, from `data/roman/lists.json`; the
research note `docs/research/roman/2026-11-13-roman-numerals.md` has the sources, what was kept out and why, the
changes made on review, and the sentences the unit tests use.

**Not in 1.6.** Ordinals for generations ("John Smith III" is "three"); numerals before their noun ("the IV
Corps"); Roman years ("MCMXCIX" is spelled); numerals of 90 and more after a heading word ("Psalm CXIX"); a single
I after a title ("Final Fantasy I"); a lone "VI" after a title that is not listed ("Diablo VI" is spelled); "type"
and "category" as heading words ("Type I diabetes" and "Category V" keep the letter); lower-case numerals beyond
what layer 1 reads; other languages, whose eSpeak NG dictionaries keep their own word for "roman".

**Tests.** Unit tests for every rule and every trap (the pronoun, spelled words, one space, letters, titles in
lower case, possessives, punctuation after the numeral, the order of the rules, the switch off, a voice that is not
English) and the research note's sentences as a table; rows through the whole chain with the shipped bias
dictionaries (Common, Medical, Computers) loaded as the engine loads them. The libpiper test compares phonemes:
"Diablo IV" with "Diablo 4", "World War II" with "World War 2", "blind and VI users" with "blind and V I users"
(VI is spelled; compared without word gaps, since eSpeak NG says the letters as one word) and not with "blind and
6 users", and finds the phonemes of the word "roman" in none of the numerals.

### 3.4d A repeated symbol is said once (1.6, user request 2026-11-13)

**The request.** "Add a new toggle to the settings, avoid excessive symbols repeats like ** is said as asterisk
asterisk when the user only needs to hear just one asterisk."

**What happened.** eSpeak NG names some symbols when they reach it and passes over others in silence. Checked
with the user's voice on 2026-11-13: it says "asterisk" for `*`, "equals" for `=`, "plus" for `+`, "tilde" for
`~`, "and" for `&`, "slash" for `/`, "hash" for `#`, "percent" for `%`, "dollar" for `$` and "at" for `@`, once
for each character; it is silent for `-`, `_`, the backtick, `|`, `^`, `>`, quotes and brackets, and it uses `.`
`!` `?` for the tone of the sentence. Markdown and code double the named ones all the time: "this is **bold**
text" is "this is asterisk asterisk bold asterisk asterisk text", "a == b" is "a equals equals b", "// comment"
is "slash slash comment". The symbol-run rule of 1.1 only cuts runs of more than three characters.

**The rule `collapse_symbol_repeats`** (text_rules; every voice, as the symbol-run rule; the first of the
shortening rules: right after the links and before the symbol runs; `TextRules::symbol_repeats`, on by default,
`"symbol_repeats"` in `lexicon.json`). A run of two or more of the same symbol character becomes one: "**bold**"
→ "*bold*", "a == b" → "a = b", "### Title" → "# Title", "a && b" → "a & b", "100%%" → "100%", "~~gone~~" →
"~gone~". What a character is and what a symbol is are the symbol-run rule's (a code point with what extends it,
so an emoji sequence is one character; letters, digits and whitespace are no symbols; a sign glued to a number
is no symbol and ends a run). Two characters are the same when all their code points are: three of the same
emoji become one.

Left alone, repeated or not:

- the marks that shape a sentence and that eSpeak NG does not name: `.` `,` `;` `:` `!` `?` `-`, the quotes `'` `"`
  and the brackets `( ) [ ] { }`, with their typographic forms (`…` `–` `—` `‘` `’` `“` `”` `«` `»`). "Wait...
  what?!" and "well--maybe" keep their pauses; the symbol-run rule still cuts "!!!!!!" to three; and, as the rule
  runs for every voice, the fullwidth and ideographic marks `！` `？` `。` `，` `、` `；` `：` and the inverted `¡`
  `¿` (fix round D after the review);
- the symbols whose count is the information (fix round D): the rating stars U+2605 `★`, U+2606 `☆`, U+2729 to
  U+2730, U+2B50 `⭐` and U+1F31F `🌟`, and the currency signs `$`, `¢` `£` `¤` `¥` (U+00A2 to U+00A5) and
  Unicode's currency block U+20A0 to U+20CF (`€` among them): "★★★★☆" and "$$$" stay as written, and the
  symbol-run rule after it treats them as it always did;
- a run of `+` right after a letter, a digit, `)` or `]`: "C++", "i++", "Notepad++", "arr[i]++" and "(*p)++" are
  names and operators that are said whole (the brackets since fix round D).

A run that a piece cut hard by the splitter goes on with is still said once (the run state carries the last
symbol character, as it carries the other shortening rules' runs).

**The check box.** On the Speech text tab, on the row of "Shorten runs of symbols to three characters" and to its
right, so the window does not grow: "Say a re&peated symbol once (two asterisks as one)" (Alt+P is free on the
tab and in the window). The example is in words since fix round D: the first label's own "**" was said once by
the rule it named when a screen reader read the label through this voice. It follows the symbol-run box in the
Tab order, enables Apply like its neighbours, and is
saved in `lexicon.json` with them. A file without the key means on.

**Not in it.** Repeats with spaces between them ("* * *"); knowing code from prose ("2 ** 10" is "2 * 10": the
user who wants operators whole unticks the box; with it ticked "a == b" sounds like "a = b", "##" like "#" and
"**kwargs" like "*kwargs"); a doubled slash in an address the link rule does not take ("file:///C:/x" is
"file:/C:/x"); symbols that a screen reader has already turned into words before the text reaches the voice
(NVDA does that at its higher punctuation levels).

**Tests.** Unit tests for the examples, each exception, emoji, a sign glued to a number, a run carried over a
cut, the switch off, the order in `apply_text_rules` (a link's "//" is gone before the rule runs) and the
lexicon round trip. The settings self-test checks the box: it is there, in the Tab order after the symbol-run
box, with a free access key and room for its label, it enables Apply, and its value is read from and written to
the file.

### 3.4e Letters of another script are named once (1.7, user report 2026-11-15)

**The report.** A file name, "01 - Valis III(ヴァリスⅢ)-Grames(グラメス).ogg": "I just hear japanese letter
japanese letter japanese letter, the tts reader should just say japanese letters so it's not so spammy."

**What happened.** An English eSpeak NG voice cannot read a script it has no rules for and says something for
every character instead. Measured on 2026-11-15 with the shipped data and the `en-us` voice (phoneme output of
the build's own `espeak-ng.exe`):

- kana: "Japanese letter" for each character ("ヴァリス" four times);
- Han: "Chinese letter" for each, also inside Japanese text ("日本語のテキスト" is three "Chinese letter" and
  five "Japanese letter");
- Thai: "Thai letter E zero four four", the name and then the character's code, for each;
- halfwidth katakana and the Roman numeral characters ("Ⅲ", U+2162): "letter two one six two", the code alone;
- Hebrew and Arabic: the script and the letter's name for each ("Hebrew shin", "Arabic mim");
- Cyrillic and Greek: the letters' names one by one ("Привет" is "pe er i ve ye te");
- Hangul, Devanagari, Georgian and Armenian: eSpeak NG switches to that language and reads the words. These
  are not spelled, so the rule leaves them alone.

**The rule `name_foreign_scripts`** (`src/common/foreign_scripts.*`; English voices only, as the words it
writes are English; right after the user's replacements, so a replacement can still give a foreign word a
reading of the user's own, and before the Roman numerals; `TextRules::foreign_scripts`, on by default,
`"foreign_scripts"` in `lexicon.json`, which no control writes: the window writes back what it read, as for
`"roman_numerals"`). A run of letters of one listed script becomes the script's name and "letters":
"ヴァリス" is "Japanese letters".

- **A run** is a maximal stretch of characters (those of the shortening rules: a letter with its marks is one)
  that starts and ends with a letter of the script and holds, between its letters, nothing but letters of the
  script, whitespace, symbols and digits. So "グラメス ヴァリス", "グラメス・ヴァリス" and "第3章" are one run
  each, and the punctuation inside a run is not spoken; what stands before the first letter and after the last
  one stays ("(グラメス)" is "(Japanese letters)", "こんにちは。" is "Japanese letters。"). A Latin letter ends
  a run, as does a letter of another script.
- **Japanese and Chinese.** Kana and Han in one run are one script: the run is "Japanese letters" when it holds
  a kana, "Chinese letters" when it is Han alone (eSpeak NG's own names; kanji without kana cannot be told from
  Chinese).
- **One letter.** A run of a single letter is "Japanese letter", in the singular, for the scripts whose
  characters eSpeak NG cannot name (the table's `single: "name"`); for those whose letters it names (Greek,
  Cyrillic, Hebrew, Arabic: "π" is "pi") a single letter stays as written, and only two or more become
  "Greek letters".
- **Spacing.** The words are set off by one space from a letter or digit that touches the run on either side:
  "Valisヴァリス2" is "Valis Japanese letters 2".
- **The scripts** are a table in the source (name, code ranges, what a single letter becomes), filled from
  the phoneme output of every candidate script, which the research note
  `docs/research/scripts/2026-11-15-foreign-scripts.md` records: at least Japanese (Hiragana, Katakana and its
  phonetic extensions, halfwidth katakana, the kana supplements), Chinese (the ideograph ranges of
  `kUnspacedScripts`), Thai, Hebrew, Arabic, Cyrillic and Greek; Lao, Tibetan, Myanmar, Khmer, Ethiopic and
  Syriac go in when the measurement shows them spelled; a script eSpeak NG reads as words stays out.
- **Roman numeral characters.** U+2160 to U+217F (Ⅰ to Ⅿ and the small forms) are numerals by definition, so
  the rule writes their value in digits, set off by spaces as above, and the number rule reads it: "ヴァリスⅢ"
  is "Japanese letters 3". With the number rule off the digit is eSpeak NG's to read.

The user's file name becomes "01 - Valis III(Japanese letters 3)-Grames(Japanese letters).ogg"; the Roman
numeral rule and the dictionary then read "III" as before.

**Not in it.** Voices that are not English (their eSpeak NG dictionaries have their own words, or none, for a
foreign script). A run is not carried from one piece to the next: a Japanese paragraph says "Japanese letters"
once for each sentence piece the splitter makes of it. Fullwidth Latin letters and digits ("Ｖａｌｉｓ"), which
eSpeak NG may also read as codes. Telling Japanese kanji from Chinese without a kana in the run. A check box:
the Speech text tab has no room left at 175 % scaling.

**Tests.** Unit tests as a table of rows: the report's file name through the whole chain, each listed script,
one letter and two, kana with Han, Han alone, whitespace, symbols and digits inside a run, punctuation kept
around it, Latin and another script ending it, the spacing against letters and digits, the Roman numeral
characters, a letter with combining marks, characters beyond U+FFFF, the scripts left alone (Hangul,
Devanagari), the switch off, a voice that is not English, a user's replacement taking a foreign word first, the
order in `apply_text_rules`, the `"foreign_scripts"` key of `lexicon.json` and the settings window keeping a
`false` it read. What eSpeak NG says for each script is in the research note, measured, not tested.

### 3.5 Registry layout written by the installer

```
HKLM\SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS            (and the same under WOW6432Node)
  (default)   = "Piper TTS"
  809         = "Piper TTS"                      (language-specific display name, same text)
  CLSID       = "{engine CLSID}"
  InstallDir  = "C:\Program Files\Piper TTS"
  VoicesDir   = "C:\ProgramData\Piper TTS\voices"
  DefaultVoice= "en_GB-northern_english_male-medium"
  Attributes\
    Name      = "Piper TTS"
    Vendor    = "Piper (OHF-Voice)"
    Language  = "809;409"       (en-GB and en-US so language-filtered pickers find it; a query for
                                 either value matches a semicolon list, research 01 §4.3)
    Gender    = "Male"          (of the bundled voice)
    Age       = "Adult"
    Version   = "1.0"
  UI\EngineProperties\
    CLSID     = "{engine CLSID}"
HKCR\CLSID\{engine CLSID}\InprocServer32 = bin\x64\PiperSapi.dll, ThreadingModel=Both      (via DllRegisterServer)
HKCR\WOW6432Node\CLSID\{engine CLSID}\InprocServer32 = bin\x86\PiperSapi.dll                (via the x86 DLL's DllRegisterServer)
```

User settings (not touched by the installer): `HKCU\Software\Piper TTS\SAPI` as listed in 3.1.

### 3.6 Installer (Inno Setup 6)

- `PrivilegesRequired=admin`, 64-bit install mode, x64-compatible Windows 10/11 only, modern wizard,
  LZMA2 solid compression. Expected size about 75 MB (the bundled voice is 63 MB).
- Pages: Welcome → License (GPL v3) → Information (what gets installed, that the first voice is British
  English "Northern English Male", voice licence CC-BY-SA 4.0) → Destination folder → Ready → Progress →
  Finish with **Open Piper TTS Voice Settings** checked by default.
- Installs the layout of section 3, creates `C:\ProgramData\Piper TTS\voices` with Users: Modify, copies
  the bundled voice there (never overwrites a newer user copy), registers both DLLs (`regserver`, 32- and
  64-bit), writes the token keys of 3.5 in both registry views (`uninsdeletekey`), adds the Start menu
  shortcut "Piper TTS Voice Settings" and an "Uninstall" entry.
- The bundled voice is left out when the user has removed it and has other voices (1.7, user request
  2026-11-15: every install and repair had put it back): its three files are copied only when the voices
  folder holds no `.onnx` file of another voice, or already holds the bundled voice's `.onnx` (then they are
  updated as before). A `Check:` function on the three `[Files]` lines, logged in Setup's log either way. A
  fresh install and an install over an empty voices folder still get the voice; the token's `DefaultVoice`
  value is written as before. The engine so far falls back to that voice alone when `ActiveVoice` is empty
  or names a missing voice, which would leave another Windows user of such a machine (no `ActiveVoice` of
  their own) without speech: from 1.7, when the default voice's `.onnx` is missing too, it takes the first
  voice in the voices folder by file name (ordinal, case-insensitive) and logs that it did. The settings
  window already shows the first voice of its list then. An uninstall followed by a new install leaves the
  bundled voice out as well when other voices are there (the uninstall removes it). The installer test covers both cases: with another
  voice present and the bundled one deleted, an install and a repair leave it out; with the folder empty it is
  installed.
- Silent install and uninstall work (`/VERYSILENT /SUPPRESSMSGBOXES /NORESTART`), used by the tests.
- Uninstall: stops running hosts and the settings window, unregisters the DLLs, removes token keys and
  the install dir; leaves user-added voices in `ProgramData\Piper TTS\voices` and the HKCU settings
  (the bundled voice file is removed; an empty voices folder is removed).
- Upgrade: same AppId, in-use DLLs handled by Inno's restart-replace plus a message asking to close
  programs that are speaking.
- Not signed: the README tells the user about the SmartScreen "More info → Run anyway" step.

### 3.7 Build

- CMake + Ninja, MSVC from VS 2026, driven by `build.py` (Python 3.10) at the repo root:
  `build.py fetch` (pinned, sha256-checked: `onnxruntime-win-x64-1.22.0.zip`, piper1-gpl at tag v1.8.0
  via `git clone`, Inno Setup 6.7.3 unpacked portably with `/PORTABLE=1 /DIR=tools\innosetup`),
  `build.py libpiper` (CMake build of piper1-gpl's `libpiper` → `third_party/libpiper/` with
  `piper.dll`, `onnxruntime*.dll`, `piper.h`, `espeak-ng-data`; `--from <dir>` copies an existing
  install such as the Godot project's instead), `build.py build` (x64 and x86 configurations: DLL
  both; host, settings, tests x64 only, plus the x86 SAPI smoke test), `build.py test`,
  `build.py stage` (assembles `dist/stage/` in the install layout, VC runtime DLLs copied from the
  Visual Studio redist folder), `build.py installer` (ISCC → `dist/PiperTTS-Setup-<version>.exe`),
  `build.py register-dev` / `unregister-dev` (elevated: registers the staged DLLs and a token pointing
  at the stage and the repo `voices\` folder, for testing without the installer).
- From 1.5 (3.4b): `build.py libpiper` applies `patches/libpiper/*.patch` to the pinned piper1-gpl checkout
  before the CMake build, and the product ships that build of `piper.dll`. The host calls
  `piper_synthesize_cancel`, which an unpatched build lacks, so `--from <dir>` must name the install tree of a
  patched build. The libpiper build clones espeak-ng at the commit libpiper pins: its one step that needs the
  network. `build.py bench` runs the synthesis benchmark (not part of `build.py test`).
- From 1.6 (3.4c): after the libpiper build, `build.py libpiper` compiles eSpeak NG's English dictionary sources
  with the build's own `espeak-ng.exe`, first unpatched (they must give upstream's `en_dict` byte for byte) and
  then with `patches/espeak-ng/*.patch` applied, puts that `en_dict` into `third_party/libpiper/espeak-ng-data`
  with a manifest beside the folder (not staged), and `build` refuses a tree whose dictionary does not match it.
- Vendored single-header libraries: nlohmann/json (MIT, same as libpiper uses), doctest (MIT) for unit
  tests. No other third-party source.
- Version in one place (`VERSION` file) → resources, settings window title, installer, token Version.

## 4. Testing

| Level | What | How |
|---|---|---|
| Unit (doctest, x64) | protocol framing round trips; rate → length_scale mapping; sentence splitting and long-sentence cutting with offsets; proportional word-boundary placement; resampler (16 k and 44.1 k → 22.05 k, length and a sine's frequency preserved); voice config JSON parsing (sample rate, speakers, language, phoneme_type); settings reading against a redirected registry root (`HKCU\Software\Piper TTS Test`); catalogue parsing and slugs from the saved `voices.json` | `build.py test` |
| Host | start the host on the bundled voice with `--voice-dir voices`; HELLO_OK fields; a **one-sentence** text yields audio (the `PIPER_DONE` trap); a two-sentence text yields two chunks and ≥ 1 s of non-silent audio; CANCEL mid-request ends with DONE 1 quickly; second host for the same voice exits; idle exit with `--idle-seconds 2`; a missing voice answers ERROR and exits instead of crashing | a C++ test client |
| SAPI end to end (x64 **and** x86 builds of the same test) | with the dev registration in place: enumerate `Name=Piper TTS` and `Language=409`; `ISpObjectToken::IsUISupported(EngineProperties)` is TRUE; speak to a WAV stream and check duration and RMS; events (through an `ISpNotifySink` on the default device, since file streams deliver none): ≥ 1 sentence boundary, word boundaries equal to the word count and increasing, a `<bookmark mark="x"/>` reported as a string event; rate +5 is shorter than rate 0 and rate −5 longer; async speak stopped by `Speak(NULL, SPF_PURGEBEFORESPEAK)` within 300 ms; an empty `Speak` returns at once; volume 50 halves the RMS; two `ISpVoice` objects in one process both speak | `sapi_smoke.exe` |
| Settings window | launches with `--voices-dir`, lists the voice, writes HKCU on OK; the downloader parses a saved `voices.json` and resolves file URLs (unit-level, no network); a manual pass with NVDA or Narrator for accessibility | unit + manual checklist |
| Installer | build the setup; `/VERYSILENT` install; both registry views have the token; `System.Speech` in 64-bit and 32-bit PowerShell list "Piper TTS"; each speaks to a WAV; `/VERYSILENT` uninstall removes token, CLSIDs and files | `tools\test_installer.ps1` (elevated) |
| libpiper (1.5, x64) | the patched API on the bundled voice: thread counts, a cancel from a second thread, reuse after a cancel (3.4b) | `libpiper_test.exe`, in `build.py test` |
| Benchmark (1.5, not a test) | synthesis time by threads, session options, confined cores and priority (3.4b) | `build.py bench` |

From 1.6 (3.4c), `build.py test` first runs `tools/gen_roman_lists.py --check` (the compiled word lists match
`data/roman/lists.json`), the unit tests cover the Roman numeral rule and its traps, and the libpiper test
compares phonemes of numerals with those of digits and looks for the word "roman" in them.

Manual acceptance (the user): run the installer, open Control Panel → Speech → Text to Speech, pick
Piper TTS, press Preview Voice, press Settings..., switch voice or speed, Preview again; select Piper
TTS in NVDA's SAPI5 synthesizer and read a page; check whether Narrator lists it.

## 5. Licensing

The engine links nothing GPL itself, but the host links libpiper (GPL v3) and the product ships
espeak-ng data, so the whole product is distributed under **GPL v3** with the source in this repository.
onnxruntime is MIT. Each voice carries its own dataset licence (the bundled voice: CC-BY-SA 4.0,
MODEL_CARD shipped beside it). `LICENSES\` in the install folder holds all of them; the installer shows
GPL v3 as its licence page. From 1.5 libpiper is modified (session and run options and a cancel call:
`patches/libpiper/`, November 2026); from 1.6 the English eSpeak NG dictionary is compiled with
`patches/espeak-ng/` (the word "roman" removed, November 2026). `LICENSES\README.txt` says so and the source zip
holds both patches.

## 6. Decisions that were open, and how they closed

1. CLOSED (research 01 §4.3): `Language = "809;409"` is valid; a query for either LCID matches.
2. CLOSED (research 01 §1.8): Microsoft specifies only the range; `3^(rate/10)` is what RHVoice,
   Outloud and NaturalVoiceSAPIAdapter use. Kept.
3. CLOSED (research 02): no libpiper Windows release exists; build from source (piper1-gpl v1.8.0 +
   onnxruntime 1.22.0), see 3.7.
4. CLOSED (research 01 §4.8): `Speech_OneCore` is for Microsoft-signed voices and stays out; Narrator
   uses the classic voice list, so no extra work is planned for it.
5. CLOSED (research 02): no existing project is worth forking; build this design. Borrow ideas only:
   NaturalVoiceSAPIAdapter (x86/x64 packaging), OpenEvv-sapi5 (pipe host + Inno Setup),
   mflow888/piper-chromium-sapi5 (fragment and event handling), the Microsoft sample engine
   (`research/refs/Windows-classic-samples/.../samplettsengine`) and this repository's own probe
   (`research/sapi-probe/sapiprobe.cpp`, a raw-COM engine skeleton that already registers and speaks).

Still unverified until the real engine is registered: what `sapi.cpl` passes to `DisplayUI`
(`hwndParent`, title) and what Preview Voice sends to `Speak`. The engine copes with NULLs either way.
