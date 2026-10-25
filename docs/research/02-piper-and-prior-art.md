# 02 - Piper in late 2026, prior art for "Piper as a SAPI 5 voice", voice catalogue, sherpa-onnx fallback

Research date: 2026-10-25 (every "current" statement is as of this date).
Machine used for measurements: Windows 10 Pro 19045, AMD Ryzen 9 9950X3D (16C/32T) - a very fast CPU; real users will be slower.
No project code was written. Throwaway probe scripts (ctypes against the local libpiper build, JSON/PE census scripts) lived in the agent scratchpad, not in this repo.

Evidence tags used below:

- **[V]** verified first-hand this session (downloaded, read, hashed, measured).
- **[V-run]** measured by loading the local libpiper v1.8.0 MSVC x64 build from a scratch ctypes probe.
- **[V-src]** read in source code (piper1-gpl v1.8.0 checkout at `<local piper build>\native\piper1-gpl`, espeak-ng checkout at `research\refs\espeak-ng`, commit ba90c8e of 2026-09-22).
- **[2nd]** taken from a web page / README / issue I read but could not test.
- **UNVERIFIED** = inference, or something I could not confirm.

---

## 0. Decision-relevant summary

1. **There is no official prebuilt libpiper for Windows.** The GitHub Releases of OHF-Voice/piper1-gpl contain only Python wheels (`piper_tts-1.8.0-cp39-abi3-win_amd64.whl`, 34.1 MB) and an sdist. The Windows wheel holds `espeakbridge.pyd` + `espeak-ng-data` + Python sources; it has **no `piper.dll`, no `onnxruntime.dll`, no CLI exe** (onnxruntime is a pip dependency). libpiper must be built from source (CMake + MSVC). Our local build `<local piper build>\native\install` (v1.8.0 tag, ONNX Runtime 1.22.0) is the reference. Upstream request #221 (June 2026) for Windows binaries has no reply. [V]
2. **Current version: piper1-gpl v1.8.0 (2026-09-04).** `main` is ahead (unreleased): multi-threaded ORT, optional streaming decoder, Japanese phonemizer (adds `openjtalk_dict_dir` to `piper_create_options`), fixed Windows install layout. `piper.h` on `main` differs from v1.8.0 only by that one appended field (ABI-compatible through `struct_size`). [V]
3. **No 32-bit build of anything Piper exists.** Wheels are `win_amd64` only, libpiper's CMake hard-codes the win-x64 ONNX Runtime, the legacy 2023 zip is x64 (PE headers checked). Microsoft's ORT 1.22.0 still has a `win-x86` zip (71.9 MB) but ORT 1.28.3-1.31.0 releases do not. **sherpa-onnx v2.0.0 does ship real x86 and x64 C-API DLLs** (PE machine types checked). [V]
4. **libpiper behaviour traps, all reproduced locally [V-run]:** (a) the final audio chunk is returned *together with* `PIPER_DONE` - the README example loop drops the last sentence (single sentence -> 0 samples); (b) `piper_create` throws a C++ exception (0xE06D7363) on a missing config or corrupt model instead of returning NULL; (c) `piper_free` calls `espeak_Terminate()`, after which any other live synthesizer crashes with an access violation; (d) unsynchronised concurrent use of 4 *different* synthesizers from 4 threads crashes within milliseconds (3/3 runs), but with `create`/`piper_synthesize_start` serialised by one mutex the same load (4 threads x 4 synthesizers x 40 sentences, 160 syntheses per run) ran cleanly in 4/4 runs; (e) input is plain text only - SSML tags are read aloud; (f) output is raw float32 mono, peak 0.58-0.84. Also [V-src]: bad espeak data path -> `exit(1)` of the host process.
5. **Cost of a loaded medium voice [V-run]:** create 0.63-0.83 s, +94.5 MB private bytes (+101 MB working set), real-time factor ~0.06 on one ORT thread (0.14 s to synthesize a 2.5 s sentence; 0.70 s for one 11 s sentence).
6. **Prior art:** exactly one live project exposes Piper voices as SAPI 5 voices today: `mflow888/piper-chromium-sapi5` (C++, Apache-2.0, 4 weeks old, 0 stars, built with Cursor per its README, Chromium-focused, via sherpa-onnx). Its *architecture* (x64 in-proc DLL + x86 stub -> named pipe -> x64 host exe, per-language Inno Setup installers) is the same one we are converging on, but it is too young and too coupled to its origins (Polish pipe name, 1 GB installers, no settings UI) to fork. Everything else is stalled (Lej77), generic and heavy (VoiceGarden-SAPI), x64-only prototype (willwade), or not Piper. **Conclusion: write our own; borrow ideas from mflow888, NaturalVoiceSAPIAdapter and OpenEvv-sapi5.**
7. **No found project implements `ISpTokenUI` (the "Settings..." button).** All use a separate config exe or none. [V-src for mflow888 and NaturalVoiceSAPIAdapter; 2nd for the others]
8. **Voice catalogue:** `voices.json` (282,988 bytes, HF repo commit 5041a7a, 2026-10-20) lists **178 voices, 53 language families, 58 locales** (quality: 14 x_low, 26 low, 124 medium, 14 high; 11.75 GB of .onnx in total). Structure confirmed (section 3). No auth, anonymous limit 3000 resolver requests / 5 min, Range supported, large files 302-redirect to a signed Xet CDN URL valid 1 hour. A sample mp3 exists for every voice and every speaker (2,714 files, `samples/speaker_<N>.mp3`) but none is listed in `voices.json`. 20 voices carry non-commercial licences (incl. `ryan`, `hfc_*`).
9. **Voice-config facts that affect the engine [V]:** sample rate is per voice (16 000 Hz for 39 voices = all 26 low + 13 of 14 x_low, 22 050 Hz for 138, 44 100 Hz for `fr_FR-tom-medium`); `en_US-libritts_r-medium` is 904 speakers in the model/MODEL_CARD but 2306 in `voices.json`; `pt_PT-tugão-medium` has a non-ASCII path; 5 voices (he, ja, 2x lt, th) need phonemizers that libpiper 1.8.0 lacks.
10. **sherpa-onnx v2.0.0** (2026-10-23): x86 + x64 + arm64 prebuilt C API zips, Apache-2.0, but Piper `.onnx` files from Hugging Face must first be converted (ONNX metadata + `tokens.txt`), and the DLL embeds espeak-ng. Fallback only.
11. **Licensing:** libpiper/piper1-gpl is GPL-3.0 (espeak-ng statically linked into `piper.dll`). Anything that links it is GPL-3.0-or-later. Voice models carry their own licences (20 of 178 non-commercial).
12. **Recommendation (detail in section 6):** libpiper v1.8.0 x64 inside a separate helper process, thin x86+x64 SAPI COM DLLs, named-pipe PCM streaming.
13. **Surprises versus the brief:** (i) no libpiper release asset exists; (ii) Inno Setup **7.1.0** (2026-08-12) is now the headline release - Inno Setup 6.7.3 (2026-05-26) is the last 6.x; (iii) Hugging Face now redirects to a Xet CDN (`us.aws.cdn.hf.co/xet-bridge-us/...`), not `cdn-lfs...`; (iv) **NVDA 2026.1+ supports 64-bit SAPI 5 voices** (so "NVDA is 32-bit" is true only for NVDA <= 2025.x); (v) multiple libpiper synthesizers *can* coexist if `create/start/free` are serialised and nothing is freed early.

---

## 1. State of Piper in late 2026

### 1.1 The two repositories

| | `rhasspy/piper` (legacy) | `OHF-Voice/piper1-gpl` (current) |
|---|---|---|
| URL | https://github.com/rhasspy/piper | https://github.com/OHF-Voice/piper1-gpl |
| Status [V] | **Archived / read-only** (GitHub API `archived: true`; Discussion banner says read-only since 2025-10-06). Last push 2025-08-26. README is a one-line pointer to the new repository. | Active. Created 2025-03-28; last push 2026-10-25; 6,002 stars, 588 forks, 154 open issues+PRs. The README carries a banner asking for new maintainers (Open Home Foundation, contact voice@openhomefoundation.org) - a bus-factor warning. |
| Last release | **2023.11.14-2** (2023-11-14) | **v1.8.0** (2026-09-04), tag commit `639388b6` |
| Licence | MIT (but its Windows zip bundles `espeak-ng.dll`, GPL-3.0) | **GPL-3.0** (wheel METADATA: GPL-3.0-or-later) |
| What it is | C++ `piper.exe` + `piper_phonemize` | Python package + `libpiper/` (C API in C++ + `piper_exe` CLI + tests) |

### 1.2 piper1-gpl release history and cadence [V, GitHub API]

| Tag | Date | Assets | Win x64 wheel | Notes (CHANGELOG) |
|---|---|---|---|---|
| v1.3.0 | 2025-07-10 | none | - | GPLv3 relicense, espeak-ng embedded, C++ code dropped for the time being (libpiper announced as planned) |
| v1.4.0 | 2026-01-30 | Linux x86_64 wheel + sdist only | - | Chinese g2pW phonemizer |
| v1.4.1 | 2026-02-05 | 6 (all platforms) | 13.83 MB | missing wheels added |
| v1.4.2 | 2026-04-02 | 6 | 13.83 MB | |
| v1.5.0 | 2026-07-17 | 6 | 14.27 MB | libpiper C++ CLI ported, MSVC fixes |
| v1.6.0 | 2026-07-23 | 6 | **34.10 MB** | Hebrew (Nakdimon 21 MB model baked into the wheel) |
| v1.6.1 | 2026-08-13 | 6 | 34.11 MB | torch-free g2pW |
| v1.7.0 | 2026-08-15 | 6 | 34.11 MB | Japanese (OpenJTalk); `piper_create_options` / `piper_create_with_options` |
| **v1.8.0** | **2026-09-04** | 6 | **34.12 MB** | Thai |

Cadence: 9 releases; 5 of them between 2026-07-17 and 2026-09-04. Nothing released in the 7 weeks since, but `main` is busy (commits through 2026-10-23). Win x64 wheel download counts: v1.8.0 1,939; v1.4.2 3,240.

### 1.3 What the Releases actually ship (v1.8.0) [V]

| Asset | Bytes |
|---|---|
| `piper_tts-1.8.0-cp39-abi3-win_amd64.whl` | 34,119,688 |
| `piper_tts-1.8.0-cp39-abi3-macosx_10_9_x86_64.whl` | 34,111,822 |
| `piper_tts-1.8.0-cp39-abi3-macosx_11_0_arm64.whl` | 34,119,781 |
| `piper_tts-1.8.0-cp39-abi3-manylinux_2_17_x86_64.manylinux2014_x86_64.manylinux_2_28_x86_64.whl` | 34,131,442 |
| `piper_tts-1.8.0-cp39-abi3-manylinux_2_17_aarch64.manylinux2014_aarch64.manylinux_2_28_aarch64.whl` | 34,131,751 |
| `piper_tts-1.8.0.tar.gz` (sdist) | 24,276,117 |

**There is no `libpiper_windows_amd64.zip`, no `piper.exe` zip, no installer.** Evidence: the asset lists of all 9 releases; the Binary Releases section of `docs/CLI.md` still links the *legacy* rhasspy v1.2.0 Linux tarballs; open issue #221 (a user asking for pre-compiled standalone Windows binaries; opened 2026-06-05, no comments, no maintainer reply); PR #324 (merged 2026-10-11) explicitly leaves publishing a standalone ZIP, and signing it, to later decisions; CI workflow `build-libpiper.yml` only does `actions/upload-artifact` (`libpiper-windows-latest`, on PRs/manual dispatch), which needs a GitHub login to download and is not a Release.

Third-party redistribution exists but is unvetted: `uriba107/HoundTTS` v0.2.5 ships `HoundTTS-piper-engine-windows.zip` (14.3 MB: `piper.dll` 757,760 B, `onnxruntime.dll` 12.4 MB, `espeak-ng-data/`, GPL `COPYING`; its README says `piper.dll` is built from OHF-Voice/piper1-gpl). Not used here. Alpine Linux packages `libpiper` 1.4.2 (Linux only). No vcpkg/Conan/NuGet/winget package found.

**The Windows wheel (downloaded, extracted, see section 5)**: 433 files, 46,160,402 bytes uncompressed.

| Item | Size | Comment |
|---|---|---|
| `piper/espeakbridge.pyd` | 500,224 | CPython stable-ABI extension with espeak-ng embedded (x64; **not** libpiper) |
| `piper/espeak-ng-data/` | 373 files, 19,088,498 | same data libpiper needs (125 top-level entries) |
| `piper/hebrew/nakdimon.onnx` | 21,312,753 | why the wheel grew 14 -> 34 MB at 1.6.0 |
| `piper/tashkeel/model.onnx` | 4,788,213 | Arabic diacritiser |
| `piper/*.py`, `piper/train/**` | small | Python API, CLI (`piper = piper.__main__:main`), http_server, training code |
| `onnxruntime.dll` | **absent** | `Requires-Dist: onnxruntime<2,>=1` (pip) |
| `piper.dll` / `piper.lib` / `piper.h` / CLI exe | **absent** | |

So the wheel is useless as a libpiper source; its only reusable payload is `espeak-ng-data` and the licence texts.

### 1.4 `main` versus v1.8.0 (unreleased, relevant to a pinning decision) [V]

- **#341 (merged 2026-10-23)** adds streaming output for "split" voices plus multi-threaded inference: ORT intra-op threads = half of the hardware threads, max 4 (v1.8.0: 1 thread); optional encoder/decoder split voices (`python -m piper.split_voice_for_streaming model.onnx` writes `model.encoder.onnx` + `model.decoder.onnx`; `piper_create` auto-detects them) so `piper_synthesize_next` returns several chunks per sentence, first sound after ~0.2 s regardless of sentence length. The PR's motivation is screen-reader latency (macOS VoiceOver with a `high` voice: 1.3 s before the first sound for a two-word utterance, 0.18 s after). The PR states `piper.h` is untouched.
- **#325 (2026-10-17)** Japanese via OpenJTalk: appends `const char *openjtalk_dict_dir` to `piper_create_options` (dictionary ~107 MB, downloaded on demand). `piper.h` diff v1.8.0 -> main is exactly this field. [V: diffed]
- **#324 (2026-10-11)** Windows install layout: runtime DLLs go next to the CLI in `bin/` (v1.8.0 put `piper.dll`/`onnxruntime.dll` in `lib/`), extra copy of `espeak-ng-data` beside the CLI (+18.45 MB). **#306** builds sources as UTF-8 with MSVC.
- Open and relevant: **#254** (a report that the `PIPER_DONE` semantics broke between 1.5 and 1.6, see 1.6 item 4); **#342** (README example drops the final chunk; maintainer agreed the README is wrong, API question left open); **#256** (DLL exports more than needed - confirmed: 89 exports); **#200** link error on Windows; **#281/#272** espeak data dir truncated / compiled-in build path wins (macOS).
- Practical: pin a tag (v1.8.0) and revisit when 1.9.x ships; the return-code semantics already changed once (1.5.0 -> 1.6.0) and may change again.

### 1.5 Is there any 32-bit / x86 Windows build? Evidence

| Artifact | Finding | Evidence |
|---|---|---|
| piper1-gpl Windows wheels | `win_amd64` only | asset lists of 9 releases; `wheels.yml` uses `CIBW_ARCHS: auto64` on `windows-latest` [V] |
| libpiper CMake | Windows branch downloads `onnxruntime-win-x64-<ver>` only (comment "Windows x86-64"); `ONNXRUNTIME_DIR` can override | `libpiper/CMakeLists.txt` [V-src] |
| Legacy `piper_windows_amd64.zip` | all binaries x64 (PE machine 0x8664) | PE headers of `piper.exe`, `piper_phonemize.dll`, `espeak-ng.dll`, `onnxruntime.dll` [V] |
| Local libpiper build, wheel `espeakbridge.pyd` | x64 | PE headers [V] |
| Microsoft ONNX Runtime releases | `onnxruntime-win-x86-1.22.0.zip` (71,917,632 B) exists (1.22.0 is the version libpiper pins); releases **1.28.3, 1.29.1, 1.30.0, 1.31.0 (2026-10-09) have only arm64/arm64x/x64 (+GPU) zips** | GitHub API asset lists [V] |
| sherpa-onnx v2.0.0 | real **x86 (0x014c) and x64 (0x8664)** `sherpa-onnx-c-api.dll` + `onnxruntime.dll` (ORT 1.28.2 x86 built by `csukuangfj/onnxruntime-libs`) | PE headers of extracted DLLs; `cmake/onnxruntime-win-x86.cmake` [V] |
| Upstream statements | none about 32-bit; no issue mentions Win32 | issue searches "32-bit OR x86 OR win32" -> 21 hits, none relevant |

A 32-bit libpiper would need: MSVC x86 build of libpiper + espeak-ng, and ORT 1.22.0 x86 (Microsoft zip) - plausible but **never attempted by anyone I could find; UNVERIFIED**.

### 1.6 libpiper C API (piper.h, v1.8.0) and measured behaviour

**Exported functions** (89 exports total in the local `piper.dll`: 7 `piper_*`, 50 `espeak_*` re-exports, 32 C++/helper symbols) [V]:

| Function | Notes |
|---|---|
| `piper_synthesizer *piper_create(const char *model_path, const char *config_path /*NULL => model+".json"*/, const char *espeak_data_path)` | wrapper over the next one |
| `piper_synthesizer *piper_create_with_options(const piper_create_options *)` | since 1.7.0; fields: `size_t struct_size` (set via the header-only `piper_init_create_options`), `model_path`, `config_path`, `espeak_data_path`, `g2pw_model_dir` (Chinese dicts), `data_dir` (looks for `espeak-ng-data/` and `g2pw/`); `main` adds `openjtalk_dict_dir` |
| `void piper_free(piper_synthesizer *)` | **calls `espeak_Terminate()` for espeak voices** |
| `piper_synthesize_options piper_default_synthesize_options(piper_synthesizer *)` | returns the voice config's `inference.noise_scale / length_scale / noise_w` |
| `int piper_synthesize_start(synth, const char *utf8_text, const piper_synthesize_options *opts /*NULL ok*/)` | phonemizes the **whole** text up front; resets any previous synthesis |
| `int piper_synthesize_next(synth, piper_audio_chunk *)` | one ONNX inference per sentence |
| `const char *piper_version(void)` | `"1.8.0"` |

`piper_synthesize_options`: `int speaker_id`, `float length_scale` (speed; >1 slower), `float noise_scale`, `float noise_w_scale` (config key is `noise_w`).
`piper_audio_chunk`: `const float *samples`, `size_t num_samples`, `int sample_rate`, `bool is_last`, `const char32_t *phonemes` + `num_phonemes`, `const int *phoneme_ids` + `num_phoneme_ids`, `const int *alignments` + `num_alignments` (alignments only when the voice was patched; HF voices are not).
Return codes: `PIPER_OK 0`, `PIPER_DONE 1`, `PIPER_ERR_GENERIC -1`.

**Behaviour, with evidence:**

1. **Text input.** UTF-8 `const char*`, plain text. Phonemization is `espeak_TextToPhonemesWithTerminator(&ptr, espeakCHARS_AUTO, espeakPHONEMES_IPA, &terminator)` in a loop - the text-mode argument has no SSML bit, so **markup is not interpreted**: `<speak>Hello <break time="500ms"/> world</speak>` produced 4.74 s of audio (tags spoken) [V-run]. Inline espeak phoneme blocks `[[ ... ]]` work [V-run]. Empty, whitespace-only and punctuation-only text -> one call, rc=`PIPER_DONE`, 0 samples [V-run]. The SAPI engine must therefore flatten `SPVTEXTFRAG` lists itself and implement silence/bookmark/prosody on its own.
2. **Sentence splitting** is espeak's clause logic: terminators `.` `?` `!` end a sentence (new chunk); `,` `:` `;` stay inside the sentence and are appended to the phoneme string (they shape prosody) [V-src]. "Line one\nLine two\n\nLine three" -> 2 chunks; "Dr. Smith lives at 5 St. James St. in the U.S." -> 3 chunks [V-run]. Voices with `phoneme_type: "text"` are lowercased+NFD and treated as **one** sentence (no splitting) [V-src].
3. **Chunk = one sentence = one ORT inference** (v1.8.0). Latency to first audio = phonemize (0-29 ms; the first call after create is the slowest) + inference of the first sentence: 0.14 s for a 2.5 s sentence; 0.70 s for one 40-word sentence (11.3 s of audio); steady RTF ~0.06 [V-run, 1 ORT thread, Ryzen 9 9950X3D]. `length_scale` is linear: 0.5 -> 3.00 s, 1.0 -> 4.83 s, 2.0 -> 8.01 s for the same text [V-run], so SAPI rate maps cleanly to `length_scale` (relative to the voice's own default, which ranges 0.8-1.4 across voices).
4. **Return codes - the trap.** The last chunk comes back with `rc == PIPER_DONE` **and valid samples** (`is_last == true`). Verified: README-style `while (next() != PIPER_DONE) { use(chunk); }` yields **0 samples** for a one-sentence text and loses the last sentence of a 3-sentence text [V-run]. This changed in 1.6.0 (PR #234); issue #254 and PR #342 are open. Correct consumer loop (same as the upstream CLI's `textToWavFile`): `do { rc = next(); if (rc < 0) fail; if (chunk.num_samples > 0) consume(chunk); } while (!chunk.is_last && rc != PIPER_DONE);` - and always consume the chunk of the call that returned DONE. Chunk memory is owned by the synthesizer and invalidated by the next call.
5. **Audio format.** `float32` mono at `chunk.sample_rate` (= the voice config's `audio.sample_rate`: 16 000, 22 050 or 44 100 Hz). Raw model output, **not normalised**: peaks 0.58-0.84, RMS 0.07-0.11 in my four test texts [V-run]. The engine must convert to 16-bit PCM and apply its own gain/limiter. Output is non-deterministic (VITS noise): identical text gives different lengths between runs.
6. **What it cannot do:** no pitch control, no volume, no SSML, no word timings (word/sentence boundary events must be estimated from text; sentence boundaries are exact because chunks are sentences), no streaming inside a sentence on v1.8.0.
7. **Errors.** `piper_create*` returns NULL only for bad arguments. A missing config JSON or a corrupt `.onnx` **throws a C++ exception through the C API** (SEH code 0xE06D7363) [V-run]. If espeak cannot find its data, `espeak_Initialize(..., options=0)` takes the `exit(1)` path - **the host process dies** [V-src: `espeak_api.c` `if ((options & espeakINITIALIZE_DONT_EXIT) == 0) exit(1)`]; on the build machine this is masked because espeak falls back to the compiled-in build-tree path (confirmed: a bogus data path still worked) [V-run], and PR #324 notes the same trap. `espeak_ng_InitializePath` accepts either the parent of `espeak-ng-data` or the data dir itself, then `ESPEAK_DATA_PATH`, then `HKLM\Software\eSpeak NG\Path`, then the compiled-in default [V-src]; on Windows the path buffer is `_MAX_PATH` (260) [V-src].
8. **Threads and several synthesizers.** Not thread-safe by design: espeak-ng keeps global state (voice, phoneme tables, voice list) and `piper_create` calls `espeak_Initialize`, `piper_free` calls `espeak_Terminate`, `piper_synthesize_start` calls `espeak_SetVoiceByName` + the phonemizer [V-src]. Measured [V-run]:
   - two/three/four synthesizers created in one process and used one after another: works, identical results;
   - **free one, keep using another -> access violation** in `piper_synthesize_start` of the survivor;
   - create -> free -> create again -> use: works (0.65 s);
   - 4 threads x 4 synthesizers, no locking: access violation on the first calls (within 10 ms), 3/3 runs;
   - 2 threads x 2 synthesizers, no locking: 3 runs x 50 syntheses finished without an error, but espeak printed `maximum number 349 of (N_VOICES_LIST = 350 - 1) reached` in every run (a state-corruption symptom) - absence of a crash here proves little because the unsafe window (`start`, ~1-20 ms) is short compared with the inference (~250 ms);
   - 4 threads x 4 synthesizers with `piper_synthesize_start` (and create) behind **one process-wide mutex**, `piper_synthesize_next` unlocked: 160 syntheses per run, 4/4 runs, no error, no espeak warnings, ~3.5x faster than serial;
   - one synthesizer used from two threads at once (misuse): access violation in 1 of 3 runs, process abort after espeak printed `Bad data ... en_dict` in another, clean in the third.
   Conclusion: several voices per process are possible if (i) create/start/free are serialised, (ii) no synthesizer is freed while any other lives (free everything only at exit), (iii) each synthesizer is used by one thread at a time. A one-voice-per-process helper avoids all three rules.
9. **Windows specifics.** `model_path` is converted with `MultiByteToWideChar(CP_ACP, ...)` and the JSON is opened with a narrow-path `ifstream` [V-src]: **keep install and voice paths ASCII** (or inside the ANSI code page); one catalogue voice (`pt_PT-tugão-medium`) has a non-ASCII name - store voices under ASCII slugs. `piper.dll` imports the dynamic CRT (`MSVCP140`, `VCRUNTIME140`, `VCRUNTIME140_1`, UCRT) [V: import scan] -> ship the VC++ 2015-2022 x64 redistributable or rebuild with `/MT`. `onnxruntime.dll` must be loaded from beside `piper.dll`: Windows ships an older `System32\onnxruntime.dll` (Windows ML), and the Godot addon's own build notes record a 0xC000007B failure when System32 wins the DLL search [V-src: `native\build.py` comment]; a host process that already has a different `onnxruntime.dll` loaded would likewise capture the module name (inference, not tested) - a helper exe controls its own DLL search order, an in-proc SAPI DLL does not.
10. **Memory and load [V-run]:** `piper_create` 0.63-0.83 s (medium voice); working set 16 -> 117 MB (+101 MB), private bytes +94.5 MB; after `piper_free` back to 36 MB WS / 21 MB private. This matches the "60-100 MB per voice" figure from the brief.

### 1.7 The local libpiper build (reference artifact) [V]

`<local piper build>\native\install` (built by `native\build.py`, MSVC x64, Ninja, from tag v1.8.0 = commit `639388b6317fc4731e91d53da42aea68fd4166ff`):

| File | Bytes | SHA256 |
|---|---|---|
| `lib\piper.dll` | 879,616 | 0F8C9FC4F4C96719FACC81A6C56C26DB29D0E95F7EDA8847B9D44C62BC79B999 |
| `lib\piper.lib` (import lib) | 36,696 | 5F89EE77EF53A02326F9A895FFA86324167FE30641355719D4D05856B0A22BF7 |
| `lib\onnxruntime.dll` (ORT **1.22.0**, FileVersion 1.22.20250508.2.f217402) | 12,418,080 | 579B636403983254346A5C1D80BD28F1519CD1E284CD204F8D4FF41F8D711559 |
| `lib\onnxruntime_providers_shared.dll` | 22,064 | - |
| `lib\onnxruntime.pdb` (do not ship) | 357,683,200 | - |
| `bin\piper_exe.exe` (upstream libpiper CLI) | 157,696 | 05263FB77BD4D2F6AC58236BB72245010A86AB1BC94848AD1FB66710748C6103 |
| `include\piper.h` | 8,788 | - |
| `share\espeak-ng-data\` | 365 files, 18,452,155 | (the Godot addon trims it to English) |

Build recipe (from `build.py` / `libpiper/CMakeLists.txt`): VS 2022 C++ x64 tools, CMake >= 3.26, Ninja; CMake `ExternalProject` clones espeak-ng at pinned commit `212928b394a96e8fd2096616bfd54e17845c48f6` (2025-03-22) and links it **statically** into `piper.dll`; ORT 1.22.0 win-x64 zip from Microsoft unless `-DONNXRUNTIME_DIR=` is given. Needs network + git on first build. Minimum runtime set for a helper exe: `piper.dll` (0.88 MB) + `onnxruntime.dll` (12.4 MB) + `espeak-ng-data` (18.5 MB, trimmable) + VC++ runtime.

### 1.8 Licensing implications [V + not legal advice]

- piper1-gpl is **GPL-3.0** (wheel METADATA: `GPL-3.0-or-later`); `piper.dll` contains espeak-ng (GPL-3.0-or-later) statically and re-exports its API. Any binary that links `piper.dll` (statically or via `LoadLibrary`) should be treated as a combined work: **ship it under GPL-3.0-or-later, include `COPYING`, and provide corresponding source** (including build scripts). That is acceptable for this project (stated), but the installer must carry the notices.
- A process boundary (thin COM DLL <-> helper exe over a pipe) is the usual way to keep the *thin* parts under a different licence; whether that is enough is a legal question (UNVERIFIED) - simplest is to GPL everything we write.
- ONNX Runtime: MIT. Microsoft VC++ redistributable: separate licence. Inno Setup: its own permissive licence.
- Voice models are separately licensed (section 3.6: 20 of 178 are non-commercial; `lessac`, `amy`, `alan`, `arctic` point to external licence pages). Piper's own voice docs describe the project as meant for personal use and TTS research, add no restrictions of their own on voices, and tell users to read each voice's `MODEL_CARD`. The installer should show each voice's `MODEL_CARD` before download and should not bundle voices.
- The mflow888 project ships Apache-2.0 engine source next to GPL-3.0 espeak-ng data and a sherpa-onnx DLL that contains espeak-ng strings - a possible licence inconsistency on their side (UNVERIFIED).

### 1.9 Legacy `piper_windows_amd64.zip` (2023.11.14-2) for the subprocess option [V]

Release 2023.11.14-2 assets: `piper_windows_amd64.zip` 22,477,236 B (375,126 downloads), `piper_linux_x86_64.tar.gz` 26.5 MB, `piper_linux_aarch64.tar.gz` 26.0 MB, `piper_linux_armv7l.tar.gz` 25.4 MB, `piper_macos_aarch64.tar.gz` 19.1 MB, `piper_macos_x64.tar.gz` 19.1 MB.

Contents (361 files, 38,846,222 B uncompressed; every PE is x64):

| File | Bytes |
|---|---|
| `piper/piper.exe` | 509,952 |
| `piper/piper_phonemize.dll` | 407,040 |
| `piper/espeak-ng.dll` | 380,928 |
| `piper/onnxruntime.dll` (ORT **1.14.x**, 2023-02-24) | 9,271,704 |
| `piper/onnxruntime_providers_shared.dll` | 22,424 |
| `piper/libtashkeel_model.ort` (Arabic) | 10,261,536 |
| `piper/espeak-ng-data/` | 355 files, 17,992,638 |

Modes (flags confirmed in the binary and in `src/cpp/main.cpp` of the tag): `--model/-m`, `--config/-c`, `--output_file/-f` (`-` = WAV on stdout), `--output_dir/-d`, **`--output-raw`** (raw 16-bit mono PCM to stdout as each sentence completes), **`--json-input`** (one JSON object per stdin line: `text`, optional `speaker_id` / `speaker` / `output_file`), `--speaker`, `--noise_scale`, `--length_scale`, `--noise_w`, `--sentence_silence`, `--phoneme_silence`, `--espeak_data`, `--tashkeel_model` (hyphen and underscore spellings are both accepted). Speed (`length_scale`) is fixed at process start - no per-request value in `--json-input`.

| | legacy `piper.exe` | upstream `piper_exe` (libpiper CLI, v1.8.0) | libpiper API |
|---|---|---|---|
| Maintained | no (archived) | yes | yes |
| ORT | 1.14 | 1.22.0 (our build) | same |
| Per-request speed / speaker | no / yes (JSON) | no / yes (JSON `speaker_id`) | yes / yes |
| Raw PCM streaming | yes (`--output-raw`) | **no** (WAV to file/dir/stdout only; 32-bit float WAV) | yes (chunks) |
| Persistent model across requests | yes with `--json-input` + stdin | yes with `--json-input` | yes |
| Sentence/phoneme metadata | no | no | yes |
| Official Windows binary | yes (zip) | **no** (build it) | **no** (build it) |

A subprocess design (long-running legacy `piper.exe --json-input --output-raw`) would work without writing any C++ synthesis code, but it is frozen at ORT 1.14 / old phonemizer, cannot change speed per request, and gives no sentence boundaries. Not recommended.

---

## 2. Prior art: Piper (or neural ONNX TTS) as a Windows SAPI 5 voice

Search method: web searches (about 15 queries incl. "piper sapi5", "piper sapi", "sherpa-onnx sapi", "sonata sapi", "open source SAPI5 neural"), GitHub topic pages (`sapi5`, `sapi5-voices`, `piper-tts`), GitHub repo search pages, the rhasspy discussion #577, Microsoft Q&A threads, issue searches in piper1-gpl ("sapi" -> 0 results), then repo metadata via the GitHub API / atom feeds, READMEs and, for two projects, source code. Stars/commits as of 2026-10-25.

### 2.1 Projects that expose Piper (or Piper-format) voices

| Project | Lang / licence | Stars; last commit; releases | How it runs the model | Process model | 32/64-bit | Settings UI (`ISpTokenUI`?) | Installer | Maturity |
|---|---|---|---|---|---|---|---|---|
| **mflow888/piper-chromium-sapi5** https://github.com/mflow888/piper-chromium-sapi5 | C++ (+Python/PS build scripts); engine **Apache-2.0**, bundles sherpa-onnx (Apache-2.0), ORT (MIT), espeak-ng data (GPL-3.0) | 0 stars, 0 forks, 9 commits; created 2026-09-27, last commit 2026-09-29; v1.4.1 (2026-09-28), 60 assets, 0-9 downloads each | **sherpa-onnx C API**; voices pre-converted by `prepare_voice.py` (`model.onnx` + `tokens.txt` + `voice.txt`) - not libpiper, not piper.exe | `PiperBassHighSAPI.dll` (x64) loads the model **in the client process** (kept until the client exits); `PiperBassHighSAPI32.dll` (x86 stub) sends text over the pipe `\\.\pipe\PiperPolishVoices` to `MFPiperHost.exe` (x64, hidden, auto-started; **single-threaded: one request at a time machine-wide, one voice loaded at a time - a voice switch reloads the model**; pipe created with default security, one global pipe name, no per-user separation [V-src]); whole-piece PCM replies | x64 + x86 stub; **OS must be 64-bit**, Win10/11 | **none** (no `ISpTokenUI` in source [V-src]); tokens written to both `Speech\Voices\Tokens` and `Speech_OneCore\Voices\Tokens`; Start-menu "Test" shortcut only | one **Inno Setup** installer per language (72 MB - 953 MB; US English split in two), all into `C:\Program Files\Piper SAPI5`, ref-counted shared engine, own entry in Apps & features | 4 weeks old, README says it was built with Cursor; no issues, CI workflow or unit tests visible in the repo (only a `TestSynth.cpp` harness); hard-coded Polish-era names (COM identity `PiperBassHigh`, pipe `PiperPolishVoices`); targets Chromium browsers, also TextAloud and Open WebUI; README says Narrator may keep using its own voices. Word + sentence events, Stop drops queued audio, per-piece rate/volume |
| **Lej77/windows-text-to-speech** https://github.com/Lej77/windows-text-to-speech | Rust; MIT OR Apache-2.0 | 18 stars, 6 forks, 52 commits; last commit 2025-11-24; v0.2.7 (2025-03-30): `windows_tts_engine_piper.dll` 21.2 MB (+ `_lingua` 116 MB), installer exe 0.86 MB | `piper-rs` crate (in-process) | single in-proc engine DLL; models dropped in `piper_models\` beside the DLL (+ optional `.voice.txt` speaker id); needs VC++ runtime + espeak data files | **no 32-bit** (issue #6 open) | none | `windows_tts_engine_installer.exe` (just registers) or `regsvr32`; uninstall leaves files | 7 open issues: #4 large RAM use, #5 misbehaves as a Narrator voice, #6 no 32-bit clients, #7 no rate/volume support; stalled 11 months; the author calls it bare-bones in rhasspy discussion #577 |
| **AACTools/VoiceGarden-SAPI** https://github.com/AACTools/VoiceGarden-SAPI | C++ adapter (fork of NaturalVoiceSAPIAdapter) + Rust `rust_tts_wrapper.dll` (22 MB) + Avalonia/.NET 8 UI; MIT | 5 stars, 4 forks; created 2026-04-24, last push 2026-10-24 (default branch `feature-installer-policy-and-setup`); v0.6.0 2026-08-19 (MSI 84 MB, setup.exe 72 MB, x86 zip 8.8 MB, x64 zip 10.1 MB) | Rust wrapper -> **sherpa-onnx** for Piper/Kokoro/MMS/VITS (+ 20 cloud engines) | in-process | x86 + x64 DLLs (README: 32-bit works with limitations) | separate Avalonia UI app (model download, promote-to-SAPI, preview, cloud keys), no `ISpTokenUI`; opt-in PostHog analytics | WiX MSI + setup.exe | 7 open issues; broad AAC-oriented (Grid 3, Mind Express) scope; heavy; per-process model |
| **willwade/SherpaOnnxAzureSAPI-installer** https://github.com/willwade/SherpaOnnxAzureSAPI-installer | C++; Apache-2.0 | 2 stars, 140 commits; last commit 2026-02-10; v1.0.0-1.0.2 (MSI 6.2 MB, zip 5.6 MB; deps tarball 179 MB) | sherpa-onnx C API, in-proc `NativeTTSWrapper.dll`; example `vits-piper-en_US-amy-low` | in-process | **x64 only** | `ConfigApp` exe; settings in `engines_config.json`; no `ISpTokenUI` | MSI (build scripts) | README marks it as working but lists known issues (voice plays too fast / sounds robotic - typical sample-rate and format handling bugs); SSML, streaming and installer TODOs unchecked; the Azure engine is a stub |
| **ManveerAnand/VoiceLink** (Kokoro, not Piper) https://github.com/ManveerAnand/VoiceLink | Python + COM DLL; MIT | 31 stars; last push 2026-05-15 ("dual-arch SAPI for 32-bit apps"); v0.1.0 2026-03-03 | local Kokoro server | COM DLL -> local server | 32-bit + 64-bit | desktop app dashboard | one-click installer | self-described prototype with bugs; same *pattern* (thin COM DLL + local synth process) |

### 2.2 Piper-for-screen-reader projects that are **not** SAPI 5 (relevant as patterns)

| Project | Notes |
|---|---|
| **Community-Access/piper-nvda** https://github.com/Community-Access/piper-nvda | NVDA add-on (Python) + **64-bit Rust helper `piper-helper.exe`** (ort crate + espeak-ng); the README's stated rationale is keeping heavy inference out of the screen reader so a model fault cannot take it down; Windows 11+, NVDA 2026.1+; v1.0.0 2026-09-07; 2 stars; licence unstated. Same out-of-process conclusion as ours. |
| mush42/sonata-nvda https://github.com/mush42/sonata-nvda | NVDA synth driver using Rust `sonata` (Piper models); 74 stars; v3.1.0 2025-06-23; GPL-2.0. |
| rmcpantoja/piper-nvda | fork of the above, last push 2024-09-03, GPL-2.0. |
| piper-tts-apps/piper-app-apple https://github.com/piper-tts-apps/piper-app-apple | Piper as an **AVSpeechSynthesizer / VoiceOver system voice** on macOS/iOS using libpiper (Swift, GPL-3.0, 67 stars, active daily). Its author contributed the upstream streaming PR #341 because screen-reader latency was unacceptable (1.3 s -> 0.18 s). Proof that libpiper works as an OS-level voice and that first-sound latency is the pain point. |
| uriba107/HoundTTS https://github.com/uriba107/HoundTTS | C++ DCS-World extension calling `piper.dll` in-process; its config documents a global cap on concurrent piper synthesizers (default 4). How it copes with espeak's global state is UNVERIFIED (section 1.6 shows that unsynchronised concurrency crashes). |

### 2.3 Non-Piper SAPI 5 engines worth reading as architecture references

| Project | Why it matters |
|---|---|
| **gexgd0419/NaturalVoiceSAPIAdapter** https://github.com/gexgd0419/NaturalVoiceSAPIAdapter - C++, MIT, 990 stars, 89 forks, v0.2.10 (2026-10-14; `..._x86_x64.zip` 23.0 MB, ARM64 zip 33.9 MB) | Mature (3 years), the de-facto reference for a C++ SAPI engine with **separate x86 + x64 DLLs**, a GUI `Installer.exe` that shows 32/64-bit install status, **dynamic voice enumeration through `ISpObjectTokenEnumBuilder`** (no static tokens), wiki on SAPI XML->SSML translation. No `ISpTokenUI` (0 hits in source). 59 open issues/PRs, e.g.: antivirus false positives (5 separate reports - unsigned installer lesson), heap corruption under concurrent access (#117), host-app crashes (#116). |
| **joshknnd1982/OpenEvv-sapi5** (+ BstSpeech-sapi, softvoice-sapi5, echogppc-sapi5) https://github.com/joshknnd1982/OpenEvv-sapi5 - C, MIT, v1.4.0 2026-10-12 | **x86 and x64 SAPI DLLs -> pipes -> a host EXE per bitness** (reasons given: CET shadow-stack compatibility and fault isolation; hosts run in a Job Object, crash dialog suppressed), no static tokens (enumerator), **Inno Setup 6** installer, separate accessible `OpenEvvConfig.exe` (not `ISpTokenUI`), MSAA-tested UI. Closest structural match to our target design (non-neural). |
| Hananel-Hazan/VibeSuperTonic (C#, .NET 10 COM host, 10 neural voices) | Its README documents the 32-bit pain: most SAPI clients are still 32-bit, the .NET and VC++ runtimes must match the client's bitness, and a mismatch shows up as missing voices or silent voices. Control-panel exe; ZIP distribution with a repair/register button. |
| AssistiveAILab/SAPI_SuperTonic3 (C#, .NET 8 comhost, Inno Setup script) | ONNX neural SAPI 5 engine; 1 star, 9 commits. |
| gozaltech/espeak-ng-sapi (C++, GPL-3.0, 20 stars, v1.2.1 2026-01-05) | eSpeak-NG SAPI wrapper with x86+x64 builds, `configurator` + `installer` folders. |
| howardLHY/zotero-minimax-tts (C#, MIT) | cloud/local TTS exposed as SAPI 5 voices; 3 stars. |
| microsoft/Windows-classic-samples `TtsApplication` / sample engines | Official reference engines (also cloned in `research/refs`). |

Microsoft's position (docs quoted in Lej77's README, plus two Microsoft Q&A threads asking how to add Piper/Coqui voices that received no documented answer): the modern Windows.Media.SpeechSynthesis API only uses Microsoft-signed voices, so SAPI 5 (`ISpTTSEngine`) is the only avenue for third-party voices.

### 2.4 Verdict on prior art

- **Is any of it good enough to use or fork? No.**
  - `mflow888/piper-chromium-sapi5` is the only real Piper-on-SAPI5 product, and it validates the x64-host + x86-stub design, but it is four weeks old with zero adoption, built around sherpa-onnx (needs a per-voice conversion step and drags in an embedded espeak-ng), hard-wires a Polish-era pipe/COM identity, ships ~1 GB installers, has a single-threaded one-voice-at-a-time host, no settings UI and no visible tests. Reuse candidates (Apache-2.0): the `SPVTEXTFRAG`/event/silence/bookmark handling in `src\TtsEngine.cpp`, the registry layout in `Register.cpp` (both `Speech` and `Speech_OneCore` token trees), and the per-language ref-counted installer idea.
  - `Lej77/windows-text-to-speech` is a stalled proof of concept (no rate/volume, no 32-bit, reported Narrator problems, high RAM use).
  - `VoiceGarden-SAPI` and `willwade/...` are sherpa-onnx wrappers - heavier or less finished, and not Piper-native.
  - NVDA add-ons are not SAPI.
- **Write our own**, with libpiper as the synthesis core. Mine these for design: NaturalVoiceSAPIAdapter (x86/x64 packaging, dynamic token enumerator, installer UI, SAPI XML translation notes), OpenEvv-sapi5 (pipe + host per bitness, job object, Inno Setup), Community-Access/piper-nvda (why a 64-bit helper), mflow888 (event timing, Inno multi-package layout).
- **Nobody implements `ISpTokenUI`**; a "Settings..." button in the Control Panel dialog would be new ground (config exe launched from the installer / Start menu is the proven alternative).
- Adoption of every Piper-SAPI project found is tiny (<= 18 stars, most <= 5), so there are no mature issue trackers to learn from; the bug classes seen in the larger NaturalVoiceSAPIAdapter tracker (AV false positives, concurrency crashes inside hosts) are the realistic risks.

---

## 3. Voice catalogue (Hugging Face `rhasspy/piper-voices`)

### 3.1 Repository facts [V, HF API]

- URL https://huggingface.co/rhasspy/piper-voices - public (`gated: false`, `private: false`), created 2023-06-22, last modified **2026-10-20**, HEAD commit `5041a7a49ae5b3a0f30e6837769eb03fdbb231bd`, 821 likes, repo licence tag `mit` (per-voice licences are in each `MODEL_CARD`).
- 3,305 files: 178 `.onnx`, 178 `.onnx.json`, 178 `MODEL_CARD`, 51 `ALIASES`, **2,714 `samples/*.mp3`**, plus `README.md`, `.gitattributes`, `voices.json` at the root. Docs in the Piper repo (`VOICES.md`) list only ~44 languages - `voices.json` is the authority.
- `voices.json` downloaded to `downloads\voices.json`: 282,988 bytes, SHA256 `97ECF06E9F4D7AE7AA06B7B34EF5E1377A36869DD9BF9C1682A5CD695FBEA331`.

### 3.2 `voices.json` structure (confirmed)

Top level: a single JSON **object keyed by voice key** (178 keys; no wrapper, no version field). Key format `<lang>_<REGION>-<name>-<quality>`; `<name>` may contain underscores; quality is one of `x_low | low | medium | high`. Every value has exactly these fields (census: 178/178): `key`, `name`, `language{code, family, region, name_native, name_english, country_english}`, `quality`, `num_speakers`, `speaker_id_map`, `files`, `aliases`.

Real excerpt (verbatim, the local test voice):

```json
"en_GB-northern_english_male-medium": {
  "key": "en_GB-northern_english_male-medium",
  "name": "northern_english_male",
  "language": {
    "code": "en_GB",
    "family": "en",
    "region": "GB",
    "name_native": "English",
    "name_english": "English",
    "country_english": "Great Britain"
  },
  "quality": "medium",
  "num_speakers": 1,
  "speaker_id_map": {},
  "files": {
    "en/en_GB/northern_english_male/medium/en_GB-northern_english_male-medium.onnx": {
      "size_bytes": 63201294,
      "md5_digest": "4c9a9735bfb76ad67c8b31b23d6840a0"
    },
    "en/en_GB/northern_english_male/medium/en_GB-northern_english_male-medium.onnx.json": {
      "size_bytes": 4847,
      "md5_digest": "0ce3f61a9604616ed475c921fdeedb1a"
    },
    "en/en_GB/northern_english_male/medium/MODEL_CARD": {
      "size_bytes": 305,
      "md5_digest": "8d1b725154c658ead4f068389c319c82"
    }
  },
  "aliases": []
}
```

- `files` keys are repo-relative paths (append to `https://huggingface.co/rhasspy/piper-voices/resolve/main/`); exactly 3 files per voice. `md5_digest` is the MD5 of the file content: **checked against the local copy of this voice** (onnx and json both match) [V]. SHA-256 of the large files is available from the download response header (`X-Linked-ETag`; local file matches `57a219ae...0d0689`) [V].
- `speaker_id_map` maps **speaker name -> numeric id**, empty for single-speaker voices. Examples: `en_GB-semaine-medium` -> `{"prudence":0,"spike":1,"obadiah":2,"poppy":3}`; `en_GB-vctk-medium` -> `p239:0, p236:1, ...` (109); `en_US-arctic-medium` -> `awb:0, rms:1, slt:2, ...` (18).
- `aliases` holds pre-1.0 names (51 voices), e.g. `en_US-lessac-medium` -> `["en-us-lessac-medium"]`; `piper.download_voices` resolves them.

### 3.3 Counts and sizes [V, computed from the downloaded file]

- **178 voices, 53 language families, 58 locales.** Quality: 14 `x_low`, 26 `low`, 124 `medium`, 14 `high`. 26 multi-speaker voices. English: 38 voices (27 `en_US`, 11 `en_GB`). Total `.onnx` volume 11.75 GB.
- Other large families: de 10, nl 10, es 9, fr 7, fa 5, pl 5, pt 5, uk 5.

| Quality | n | `.onnx` size min / median / max | Sample rate |
|---|---|---|---|
| x_low | 14 | 20.6 / 24.3 / 28.1 MB | 16 000 Hz (13), 22 050 Hz (`es_MX-ald-x_low`) |
| low | 26 | 28.1 / 63.1 / 69.8 MB (most `low` voices are about as big as medium ones, i.e. only the sample rate is lower; genuinely small ones exist, e.g. `fr_FR-siwis-low` 28.1 MB) | 16 000 Hz (26) |
| medium | 124 | 63.0 / 63.2 / 81.5 MB (`en_US-libritts_r-medium` 81.5 MB) | 22 050 Hz (123), **44 100 Hz (`fr_FR-tom-medium`)** |
| high | 14 | 63.1 / 114.2 / 136.7 MB (`en_US-libritts-high` 136.7 MB) | 22 050 Hz (14) |

(Rates come from the per-voice `.onnx.json` `audio.sample_rate`, fetched for all 178 voices. Overall: 16 000 Hz x 39, 22 050 Hz x 138, 44 100 Hz x 1.) 45 voices are exactly 63,201,294 bytes (identical network shape, only the weights differ).

### 3.4 Download mechanics [V, headers captured 2026-10-25]

| Resource | URL | Behaviour |
|---|---|---|
| Index | `https://huggingface.co/rhasspy/piper-voices/resolve/main/voices.json` (or `/raw/main/voices.json`, which returns 200 directly) | `resolve/` answers **307** to `/api/resolve-cache/models/rhasspy/piper-voices/<commit>/voices.json?...` (same host, relative `Location`) |
| Small files (`.onnx.json`, `MODEL_CARD`) | `.../resolve/main/<path>` | 307, same host |
| Models (`.onnx`) | `https://huggingface.co/rhasspy/piper-voices/resolve/main/<path>` | **302** to a signed URL on the **Xet CDN**: `https://us.aws.cdn.hf.co/xet-bridge-us/<id>/<xet-hash>?...&Expires=<now+3600>&Signature=...` (not `cdn-lfs...`). A WinHTTP client must follow the cross-host HTTPS redirect (per Microsoft's docs the default redirect policy only blocks HTTPS->HTTP; not tested here) and must not hard-code the CDN host. The signed URL lives 1 hour: re-resolve before resuming a stale transfer. |
| Samples | `.../resolve/main/<voice dir>/samples/speaker_<N>.mp3` | 302 to CDN, 60-88 KB; one per speaker: the HF file listing has 2,714 sample files and the count equals `num_speakers` for 177 of 178 voices (the exception is `libritts_r`: 904 samples, again showing that the 2306 in `voices.json` is wrong); HEAD-checked for `northern_english_male`, `lessac`, and `vctk` speakers 0 and 108; **not listed in `voices.json`** |
| Pinning | `.../resolve/<commit-sha>/<path>` or a tag (`v1.0.0` = commit `375a0fe6...`, used by the Piper docs) | both work (200 after 1 redirect). Pin the commit (`5041a7a4...`) for reproducibility. |

- **No token or login needed** (repo not gated). Responses carry an `X-HF-Warning` header that merely recommends setting an `HF_TOKEN` for higher limits (optional; never embed one in an installer).
- **Rate limit** (anonymous): `RateLimit-Policy: "fixed window";"resolvers";q=3000;w=300` -> 3000 `resolve/` requests per 300 s window; only ~3 requests per voice install, so irrelevant for an installer.
- `Accept-Ranges: bytes` and the CDN answers `206 Partial Content` with `Content-Range: bytes 0-99/63201294` [V] -> resumable downloads work.
- Verify with the catalogue `md5_digest` (and optionally the SHA-256 from `X-Linked-ETag`).
- Corporate allow-listing: `huggingface.co` plus the CDN hosts (`*.hf.co`; exact set UNVERIFIED and subject to change).

### 3.5 Per-voice config facts that matter to the engine [V, all 178 `.onnx.json` fetched]

- `phoneme_type`: absent in 47 (older voices; libpiper defaults to espeak), `"espeak"` in 123, plus `"text"` (1: `uk_UA-ukrainian_tts-medium`), `"pinyin"` (2: `zh_CN-chaowen-medium`, `zh_CN-xiao_ya-medium`), `"hebrew"` (`he_IL-saspeech-medium`), `"japanese"` (`ja_JP-hi_fi_captain-medium`), `"lithuanian"` (2: `lt_LT-reginute1-medium`, `lt_LT-ingute-medium`), `"thai"` (`th_TH-tsync2-medium`).
- **libpiper 1.8.0 support matrix [V-src]:** 170 espeak-type voices fine; 1 `text` voice fine; 2 `pinyin` voices only via the "Phase 1 monophonic" fallback (needs the g2pW dictionary dir, no BERT disambiguation); **5 voices (he, ja, 2x lt, th) need phonemizers libpiper 1.8.0 does not have** - an unknown `phoneme_type` string falls through nlohmann's `NLOHMANN_JSON_SERIALIZE_ENUM` default (first table entry = `Text`), i.e. silently wrong output rather than an error (inferred from the code, not run). Japanese is on `main` (needs a ~107 MB OpenJTalk dictionary).
- `inference` defaults vary (noise_scale 0.333-0.8, length_scale 0.8-1.4, noise_w 0.333-0.8; about 160 voices use 0.667 / 1 / 0.8). Always start from `piper_default_synthesize_options`.
- espeak voices used by the English models: `en-us`, `en-gb-x-rp`, `en`.
- `num_speakers` in `.onnx.json` disagrees with `voices.json` for one voice: **`en_US-libritts_r-medium` = 904 in the config and MODEL_CARD, 2306 in `voices.json`**. Trust the model's config (libpiper adds the `sid` input only when `num_speakers > 1`).
- **Non-ASCII path:** `pt_PT-tugão-medium` (`pt/pt_PT/tugão/medium/...`, URL needs UTF-8 percent-encoding `tug%C3%A3o`). Use ASCII slugs locally.

### 3.6 Licences across the 178 MODEL_CARDs [V, all fetched]

CC0 52; CC BY 33; "See URL" (indirect) 24; public domain 9; CC BY-SA 10; Apache-2.0 6; **non-commercial (CC BY-NC-SA 3.0/4.0, CC BY-NC 4.0, "non-commercial use") 20**; Blizzard-2013 licence URL 3 (`lessac` low/medium/high); other/unclear 21 (no licence line x8, "Unknown" x4, "See LICENSE file" x2 incl. `en_US-arctic-medium`, IITM licence PDF x2, AGPLv3 `fr_FR-tom-medium`, GPL 2.0 `hy_AM-gor-medium`, Open RAIL-D `lt_LT-ingute-medium`, Unlicense `es_MX-ald-medium`, "see dataset URL" `he_IL-saspeech-medium`).
Non-commercial voices include: all `ryan` (low/medium/high), `hfc_female`, `hfc_male`, `en_GB-semaine-medium`, `en_US-l2arctic-medium`, `de_DE-pavoque-low`, `ko_KR-kss`, `ru_RU-ruslan`, `tr_TR-dfki`, `zh_CN-xiao_ya`, `th_TH-tsync2`, `ja_JP-hi_fi_captain`, `hi_IN-pratham/priyamvada`, `lb_LU-marylux`, `el_GR-joy`, `sr_RS-serbski_institut`, `vi_VN-vivos-x_low`.

### 3.7 Ten recommended English voices

All single-speaker, 22 050 Hz, espeak phonemization. Sizes from `voices.json`. Gender: from the MODEL_CARD where stated ("female"), otherwise from the voice name or general knowledge - marked (?) = UNVERIFIED because the catalogue has no gender field.

| # | Key | .onnx size | Gender | Licence (MODEL_CARD) | Note |
|---|---|---|---|---|---|
| 1 | `en_US-lessac-medium` | 63.2 MB | F (?) | Blizzard 2013 licence URL | reference voice; many others are fine-tuned from it |
| 2 | `en_US-amy-medium` | 63.2 MB | F (?) | "See URL" (Mycroft mimic3-voices) | popular default |
| 3 | `en_US-kristin-medium` | 63.5 MB | F (card) | public domain (LibriVox) | |
| 4 | `en_US-ljspeech-high` | 114.2 MB | F (card) | public domain | best quality US female, large |
| 5 | `en_US-joe-medium` | 63.2 MB | M (?) | **CC0** | |
| 6 | `en_US-ryan-high` | 120.8 MB | M (?) | **CC BY-NC-SA 4.0 (non-commercial)** | popular; flag NC in the UI |
| 7 | `en_GB-alba-medium` | 63.2 MB | F (?) | CC BY 4.0 | Scottish-accented |
| 8 | `en_GB-cori-high` | 114.2 MB | F (card) | public domain | |
| 9 | `en_GB-alan-medium` | 63.2 MB | M (?) | "See URL" (mimic3 `apope`) | |
| 10 | `en_GB-northern_english_male-medium` | 63.2 MB | M (name) | CC BY-SA 4.0 | the voice already in `voices\` (md5 verified) |

Other useful: `en_US-hfc_female-medium` / `en_US-hfc_male-medium` (63.2 MB, NC), `en_GB-jenny_dioco-medium` (63.2 MB), `en_GB-southern_english_female-low` (16 kHz, CC BY-SA 4.0), `en_US-ryan-medium` (NC). Quality `low` (16 kHz) voices are audibly thinner; prefer medium/high.

**Multi-speaker English voices (7):** `en_GB-vctk-medium` (109 speakers, 77.0 MB, defaults noise 0.333 / length 1.4), `en_GB-aru-medium` (12, 76.8 MB), `en_GB-semaine-medium` (4: prudence, spike, obadiah, poppy; 76.7 MB; NC), `en_US-arctic-medium` (18, 76.8 MB), `en_US-l2arctic-medium` (24, 76.8 MB; NC), `en_US-libritts-high` (904, 136.7 MB), `en_US-libritts_r-medium` (904 per config; 81.5 MB). Outside English the biggest are `de_DE-mls-medium` (236), `fr_FR-mls-medium` (125), `vi_VN-vivos-x_low` (65), `nl_NL-mls-medium` (52). A multi-speaker voice should appear as N SAPI voices (or a speaker picker) - design decision for the engine.

---

## 4. Alternative runtime: sherpa-onnx (fallback only)

- Latest release **v2.0.0 (2026-10-23)**, 293 assets (previous: v1.13.8 2026-09-10, v1.13.7 2026-09-01). Licence **Apache-2.0** (LICENSE file checked). [V]
- Windows C-API zips exist for **x86 (32-bit), x64 and arm64**, in `shared|static` x `MD|MT` (dynamic vs static CRT) x `Debug|MinSizeRel|Release|RelWithDebInfo` x `with|-no-tts` x `-lib` (libs only) variants. Examples (bytes): `sherpa-onnx-v2.0.0-win-x86-shared-MD-Release-lib.tar.bz2` 6,250,071; `...-win-x64-shared-MD-Release-lib.tar.bz2` 7,270,549; MT (static-CRT build of sherpa's own DLLs; whether the bundled ORT still needs the VC++ redistributable is UNVERIFIED - the MD package's ORT does import `MSVCP140`) `...win-x86-shared-MT-Release-lib.tar.bz2` 6,808,979; full packages with example exes ~19-27 MB; static builds 66-250 MB. [V]
- DLL sizes in the `shared-MD-Release-lib` packages (extracted, PE machine type verified) [V]:

| | x86 (0x014c) | x64 (0x8664) |
|---|---|---|
| `sherpa-onnx-c-api.dll` | 3,259,392 | 3,879,424 |
| `sherpa-onnx-cxx-api.dll` | 117,248 | 134,144 |
| `onnxruntime.dll` | 14,898,688 | 17,136,128 |
| `onnxruntime_providers_shared.dll` | 10,240 | 10,752 |
| import libs | `sherpa-onnx-c-api.lib` 60,254 | 59,356 |

  Dynamic CRT imports (`MSVCP140`, `VCRUNTIME140`, ...). The x86 ORT (1.28.2) is built by `csukuangfj/onnxruntime-libs`, not by Microsoft.
- **Piper voices do not run directly from the Hugging Face files.** [2nd: k2-fsa docs "piper.html"] Each `.onnx` needs a conversion step that (a) writes `tokens.txt` from the config's `phoneme_id_map` and (b) adds ONNX metadata (`model_type="vits"`, `comment="piper"`, `language`, `voice`, `has_espeak`, `n_speakers`, `sample_rate`) to the model file in place (script uses the `onnx` package; docs pin `onnx==1.17.0 onnxruntime==1.17.1`); runtime flags `--vits-model --vits-tokens --vits-data-dir=<espeak-ng-data>`. Pre-converted `vits-piper-*` models are published in the `tts-models` release; mflow888's `prepare_voice.py` does the conversion at build time. For our installer this means shipping/hosting converted voices or running a protobuf patcher at install time - a clear cost versus libpiper, which reads the HF `.onnx` + `.onnx.json` as-is.
- `sherpa-onnx-c-api.dll` contains 35 "espeak" strings (libpiper's `piper.dll`: 66), consistent with a statically linked espeak-ng (GPL-3.0) for the Piper path; whether that makes the prebuilt DLL effectively GPL is UNVERIFIED.
- When it would make sense: only if a *32-bit in-process* inference engine ever becomes mandatory. It is the sole ready-made 32-bit ORT source today.

---

## 5. Downloads (into `downloads\`)

| File | Source | Bytes | SHA256 | Checks |
|---|---|---|---|---|
| `piper_tts-1.8.0-win_amd64-wheel\piper_tts-1.8.0-cp39-abi3-win_amd64.whl` | https://github.com/OHF-Voice/piper1-gpl/releases/download/v1.8.0/piper_tts-1.8.0-cp39-abi3-win_amd64.whl | 34,119,688 | 5DA9BFDB05DFE15DA3536859D422E605483FFA6D2B3EC2C5B9593BAE6B5AA6A4 | size = API size; extracted to `piper_tts-1.8.0-win_amd64-wheel\extracted\` (433 files, 46,160,402 B); `espeakbridge.pyd` SHA256 29631A68CF69727DF76071561C9D839DFD05AE326E7F4ED01AE4A69D03F63429 |
| `innosetup\innosetup-6.7.3.exe` | https://github.com/jrsoftware/issrc/releases/download/is-6_7_3/innosetup-6.7.3.exe (the official link on https://jrsoftware.org/isdl.php) | 10,592,232 | 9C73C3BAE7ED48D44112A0F48E66742C00090BDB5BEF71D9D3C056C66E97B732 | Authenticode **Valid**, signer CN=Pyrsys B.V. (thumbprint E0AB19C8D38CBF9C44709925122A7A02F8C70CB7); not run |
| `innosetup\innosetup-7.1.0-x64.exe` (extra, see below) | https://github.com/jrsoftware/issrc/releases/download/is-7_1_0/innosetup-7.1.0-x64.exe | 14,304,168 | 0362A383ED217D4C4239B5933866DD96D3EB2102737DA92F80F6057A4B40DF2F | Authenticode **Valid**, same signer; not run |
| `voices.json` | https://huggingface.co/rhasspy/piper-voices/resolve/main/voices.json (repo commit 5041a7a49ae5b3a0f30e6837769eb03fdbb231bd) | 282,988 | 97ECF06E9F4D7AE7AA06B7B34EF5E1377A36869DD9BF9C1682A5CD695FBEA331 | size = `Content-Length`; md5s cross-checked against the local voice files |

Deviations from the brief:

- **No `libpiper-win-x64\` folder.** The requested "libpiper Windows x64 release zip" does not exist (section 1.3). The nearest official artifact (the Windows wheel) is in `piper_tts-1.8.0-win_amd64-wheel\` and is *not* libpiper. The usable libpiper is the local build (section 1.7, SHA256s given there); I did not copy it. Its bundled ORT is 1.22.0; the wheel bundles none.
- **Inno Setup:** the brief asked for Inno Setup 6; that is `innosetup-6.7.3.exe` (2026-05-26, the last 6.x). Inno Setup **7.1.0** (2026-08-12; 7.0.2 2026-07-13; the page now presents 7.x as current, with x64 and x86 installers) was added because it is now the headline release - delete it if not wanted. Official site links go to GitHub only (no other mirrors listed on isdl.php); file sizes/hashes are not published on the page, only the Pyrsys B.V. signature.
- Not downloaded (by instruction or not needed): voice models, sherpa-onnx packages, the legacy Piper zip (inspected in the scratchpad only; hashes not recorded because it is not a project dependency).

---

## 6. Recommendation: which synthesis backend should the SAPI engine use?

**Use libpiper v1.8.0 (x64, self-built, pinned) in a separate x64 helper process, with thin x86 and x64 SAPI COM DLLs that stream PCM from it over a named pipe.**

1. **32-bit hosts need an out-of-process synthesizer.** No x86 libpiper exists (section 1.5); a thin x86 COM DLL + x64 host needs zero 32-bit inference code. Still needed: Balabolka (a 32-bit application; its FAQ tells users to install both bitnesses of NaturalVoiceSAPIAdapter [V]), NVDA <= 2025.x, assorted legacy readers. NVDA 2026.1+ accepts 64-bit SAPI 5 voices ([V] its changes.md; the 2026.1 betas also kept a 32-bit synth host for 32-bit SAPI 5 voices [2nd]), so the x86 DLL matters less over time but is cheap once the helper exists. (mflow888 and OpenEvv-sapi5 independently use this same split.)
2. **Crash isolation is not optional with libpiper:** it throws C++ exceptions through its C API, `exit(1)`s the host on missing espeak data, crashes if a synthesizer is freed while another lives, and is not thread-safe. In-process, every one of those kills NVDA, the browser or Narrator; in a helper they are a restart.
3. **ORT name clash:** in-proc loading must coexist with whatever `onnxruntime.dll` the host already has (Windows ML in System32); a helper exe controls its DLL search order.
4. **Memory/load:** each loaded voice costs ~95 MB private and 0.65-0.8 s; in-proc every client process pays that separately at every launch; a helper that stays warm (idle timeout, e.g. 10 min) pays once and survives client restarts.
5. **One helper process per active voice** is the simplest correct topology: each process owns exactly one synthesizer, so espeak-ng's global state, the free-order hazard and locking all disappear; two apps using two voices run in parallel; idle voices are evicted by letting the process exit. The alternative - one multi-voice host - is viable only with the rules in section 1.6 item 8 (global mutex around create/start/free, never free) and makes eviction impossible without a restart.
6. **Streaming shape:** libpiper yields one sentence per call; stream each sentence's int16 PCM over the pipe as soon as it is ready (first audio ~0.15 s on a fast CPU, longer on slow ones), check abort between chunks, split long SAPI fragments into paragraph-sized texts before `piper_synthesize_start`. Do rate via `length_scale` (relative to the voice default), volume/limiting in the engine, silence/bookmarks in the engine, word events estimated.
7. **Defensive wrapper in the helper:** validate voice files and espeak data before calling libpiper (avoid `exit(1)`), wrap `piper_create` in try/catch (0xE06D7363), use the do/while chunk loop (section 1.6 item 4), keep paths ASCII, ship the VC++ runtime, pin libpiper and re-run the probes on every upgrade (the `PIPER_DONE` semantics have already changed once).
8. **Rejected:** persistent legacy `piper.exe` (archived, ORT 1.14, no per-request speed, no sentence metadata); fully in-process libpiper (items 1-4); sherpa-onnx (x86 available, but per-voice conversion, still embeds espeak-ng, and the voices would no longer be "just the Hugging Face files") - keep as the fallback if 32-bit in-proc inference is ever forced; forking mflow888/VoiceGarden/Lej77 (section 2.4).
9. **Licence consequence:** everything linking libpiper is GPL-3.0-or-later; ship `COPYING`, source offer, and per-voice MODEL_CARD display (20 NC voices flagged). Code-sign the installer and binaries - NaturalVoiceSAPIAdapter's tracker shows repeated antivirus false positives against unsigned SAPI installers.
10. **Revisit later:** main's streaming decoder (sub-0.3 s first sound regardless of sentence length) and multi-threaded ORT need split voices produced by a Python tool at install time; evaluate after the next tagged release.

---

## 7. Open questions / unverified

- Whether libpiper + espeak-ng + ORT 1.22.0 x86 builds and runs on 32-bit Windows (never attempted by anyone found); whether NuGet `Microsoft.ML.OnnxRuntime` still ships `win-x86` natives.
- The `exit(1)` path on a clean machine (code-read; masked here by espeak's compiled-in fallback to the build tree).
- Behaviour of `piper_create` with a model path containing characters outside the ANSI code page (code-read only).
- Whether the upstream `libpiper-windows-latest` Actions artifacts are retained/downloadable; whether upstream will publish Windows binaries (issue #221 unanswered).
- How HoundTTS runs "4 concurrent synthesizers" safely (patched libpiper? its own lock?) - not inspected.
- Gender of voices not stated in MODEL_CARDs; the licence terms behind the "See URL" cards (amy, alan, ...) and the Blizzard `lessac` licence were not read.
- sherpa-onnx's effective licence for the Piper path (espeak-ng embedded) and whether mflow888's Apache-2.0 + bundled GPL data is consistent.
- The exact set of CDN hostnames Hugging Face may redirect to in other regions.
- Real-world speed on typical user hardware is unmeasured: my RTF 0.06 comes from a 16-core Zen 5 with one ORT thread; slower CPUs will be proportionally slower (several times slower is a guess, UNVERIFIED). The unreleased multi-thread/streaming work in `main` targets exactly this.
- mflow888 and the other SAPI engines were *not* installed or executed (instruction: nothing installed or run), so their runtime claims are [2nd].
- Whether any Piper-capable SAPI engine works in Narrator: mflow888 says it may not; Lej77 issue #5 reports misbehaviour; the OneCore-token registration needed for Narrator is a topic for the SAPI research doc.

---

## 8. Sources

Piper / libpiper
- https://github.com/OHF-Voice/piper1-gpl (README, CHANGELOG.md, docs/CLI.md, docs/VOICES.md, docs/BUILDING.md, docs/STREAMING.md, libpiper/README.md, libpiper/include/piper.h, libpiper/CMakeLists.txt, .github/workflows/build-libpiper.yml, wheels.yml)
- https://github.com/OHF-Voice/piper1-gpl/releases ; API https://api.github.com/repos/OHF-Voice/piper1-gpl/releases
- https://github.com/OHF-Voice/piper1-gpl/pull/341 , /pull/342 , /pull/324 , /issues/221 , /issues/254 , /issues/272
- https://github.com/rhasspy/piper ; https://github.com/rhasspy/piper/releases/tag/2023.11.14-2 ; https://github.com/rhasspy/piper/discussions/577
- https://github.com/piper-tts-apps (piper-app-apple, piper1-gpl-spm)
- https://github.com/uriba107/HoundTTS (README, release v0.2.5)
- https://github.com/thewh1teagle/piper-rs
- Local: `<local piper build>\native\{build.py,install\,piper1-gpl\}`; espeak-ng checkout `research\refs\espeak-ng` (src/libespeak-ng/speech.c, espeak_api.c, src/include/espeak-ng/speak_lib.h)

Voice catalogue
- https://huggingface.co/rhasspy/piper-voices ; https://huggingface.co/rhasspy/piper-voices/resolve/main/voices.json ; https://huggingface.co/api/models/rhasspy/piper-voices ; https://rhasspy.github.io/piper-samples/

Prior art
- https://github.com/mflow888/piper-chromium-sapi5 (README, docs/ARCHITECTURE.md, BUILDING.md, INSTALL.md, src/*.cpp)
- https://github.com/Lej77/windows-text-to-speech (README, issues)
- https://github.com/AACTools/VoiceGarden-SAPI ; https://github.com/willwade/SherpaOnnxAzureSAPI-installer ; https://github.com/ManveerAnand/VoiceLink (+ https://github.com/open-webui/open-webui/discussions/22172)
- https://github.com/gexgd0419/NaturalVoiceSAPIAdapter (README, issues, local clone)
- https://github.com/joshknnd1982/OpenEvv-sapi5 ; https://github.com/joshknnd1982/BstSpeech-sapi
- https://github.com/Hananel-Hazan/VibeSuperTonic ; https://github.com/AssistiveAILab/SAPI_SuperTonic3 ; https://github.com/gozaltech/espeak-ng-sapi ; https://github.com/howardLHY/zotero-minimax-tts
- https://github.com/Community-Access/piper-nvda ; https://github.com/mush42/sonata-nvda ; https://github.com/rmcpantoja/piper-nvda
- GitHub topic pages: https://github.com/topics/sapi5 , /sapi5-voices , /piper-tts
- Microsoft Q&A: https://learn.microsoft.com/en-us/answers/questions/1444682/add-new-tts-technology-project-(coqui-piper-tts)-t ; https://learn.microsoft.com/en-us/answers/questions/4080521/sapi-add-support-for-piper-tts-and-coqui-tts
- Balabolka FAQ (32-bit app, install both bitnesses): https://www.cross-plus-a.com/bfaq.htm
- NVDA 2026.1: https://www.nvaccess.org/?p=32763 ; https://github.com/nvaccess/nvda/blob/master/user_docs/en/changes.md

Runtimes / tools
- https://github.com/k2-fsa/sherpa-onnx (releases/tag/v2.0.0, cmake/onnxruntime-win-x86.cmake, LICENSE) ; https://k2-fsa.github.io/sherpa/onnx/tts/piper.html ; https://k2-fsa.github.io/sherpa/onnx/tts/pretrained_models/vits.html
- https://github.com/microsoft/onnxruntime/releases (v1.22.0, v1.28.3, v1.29.1, v1.30.0, v1.31.0)
- https://jrsoftware.org/isdl.php ; https://github.com/jrsoftware/issrc/releases
