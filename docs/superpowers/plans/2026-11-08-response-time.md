# Response time (1.5) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Speech starts sooner and an interrupted sentence costs nothing: ONNX Runtime uses several threads inside an
inference, a cancel ends the inference that is running, and a Speak's long first sentence is cut at its first clause.

**Architecture:** A small patch to the pinned libpiper (session options in `piper_create_options`, a cancel call
built on `Ort::RunOptions::SetTerminate`) is applied by `build.py libpiper`, which from now on builds the `piper.dll`
the product ships. The host chooses the thread count and wires its existing cancel paths to the new call. The engine
cuts the first piece of a Speak early and notices an abort sooner. A benchmark decides the numbers.

**Tech Stack:** C++20, MSVC (Visual Studio 2026), CMake + Ninja driven by `build.py` (Python 3.10), libpiper
(piper1-gpl v1.8.0) on ONNX Runtime 1.22.0, doctest.

Spec: `docs/superpowers/specs/2026-10-25-piper-sapi5-voice-design.md` §3.4b (and the amended §3.2, §3.7, §4, §5).
Evidence and outside facts: `docs/research/latency/2026-11-08-assessment.md`. Branch `v1.5-response-time` from
`master` (= tag v1.4.0 plus HANDOFF commits). Tasks are numbered on from the earlier plans (the last was Task 17).

## Global Constraints

- **The user's screen reader is live on the installed product.** NVDA speaks through `C:\Program Files\Piper TTS`
  while you work, and the user is blind. Never run `tools\test_installer.ps1`, `python build.py test --sapi`,
  `python build.py installer` (Task 22 alone builds it), `register-dev`, or `PiperSapiHost.exe --shutdown-all`.
  Never start `PiperSapiHost.exe` or `PiperVoiceSettings.exe` without a private pipe (`--pipe`, or
  `HostLocation::pipe_override` in tests). Never stop a process you did not start (nothing named `nvda`, no
  `PiperSapiHost.exe` of the installed product). Never write under `C:\Program Files\Piper TTS`,
  `C:\ProgramData\Piper TTS` or `HKCU\Software\Piper TTS\SAPI`; tests use `Software\Piper TTS Test\SAPI`. Reading
  `C:\ProgramData\Piper TTS\voices` is allowed (the benchmark loads the user's voice from there).
- `<local piper build>` belongs to another project: read-only.
- C++20, `/W4 /permissive-`, zero warnings on x64 and x86, static CRT for our binaries, no new third-party
  dependency. Follow the style of the file you are in (4 spaces, lines to about 120 columns, comments that say why).
- piper1-gpl stays at v1.8.0, commit `639388b6317fc4731e91d53da42aea68fd4166ff`; the patch in `patches/libpiper` is
  the only change to it.
- No new control in the settings window. The two new settings are hidden registry values under
  `HKCU\Software\Piper TTS\SAPI`: `Threads` (REG_DWORD, 0 or absent = automatic, 1..64) and `QuickStart`
  (REG_DWORD, default 1). Nothing in the product writes them.
- Numbers from the spec: early cut for a first piece heavier than **60**, at least **20** of weight on each side;
  automatic threads = performance cores, at most **4** (`kAutoThreadCap`; section 4 of the research note may change
  it after Task 19); the abort poll is **10 ms**; a cancel frees libpiper within **100 ms** and the host within
  **150 ms**.
- Build and test with `python build.py build` and `python build.py test` from the repository root; both must end
  clean (`ALL TESTS PASSED`) before each commit. A full build takes a few minutes: run it in the background and wait.
- Commit on `v1.5-response-time` only; never push, merge, tag or switch branches. End every commit message with
  the co-author trailer your own instructions give you (it names the model that wrote the commit). Subjects follow
  the repository's style: what changed, in plain words (see `git log --oneline`).
- TDD: the failing test (or the failing build, for a new API) comes first and you say what you saw fail.

## File Structure

| File | Task | Responsibility |
|---|---|---|
| `patches/libpiper/0001-session-options-and-cancel.patch` (new) | 18 | The change to libpiper: session options, the cancel call |
| `.gitattributes` (new) | 18 | `*.patch -text`: patches keep their line ends |
| `build.py` | 18, 19 | Applies the patches before the libpiper build; a failed copy keeps the old libpiper; runs the libpiper test; `bench` |
| `tests/libpiper_test/libpiper_test.cpp` (new) | 18 | The patched API on the bundled voice |
| `tests/bench/piper_bench.cpp` (new) | 19 | One synthesizer configuration, timed over a fixed set of texts |
| `docs/research/latency/2026-11-08-benchmark.md` (new) | 19 | The measured tables and what the spec's rules yield |
| `src/common/synth_tuning.h/.cpp` (new) | 20 | The thread choice and the adopted session options, in one place |
| `src/common/settings.h/.cpp` | 20, 21 | `Threads`, `QuickStart` |
| `src/host/synth.h/.cpp` | 20 | Creates the synthesizer with the tuning; `cancel`, `reset_cancel` |
| `src/host/server.cpp` | 20 | The worker resets, `cancel_jobs_of` cancels |
| `src/host/main.cpp` | 20 | `--threads`, the log line, the priority (if adopted) |
| `src/common/host_client.h/.cpp` | 20 | `HostLocation::threads` (tests) |
| `tests/host_test/host_test.cpp` | 20 | Cancel timing, a client that leaves, `--threads` |
| `src/common/text_split.h/.cpp` | 21 | `early_cut` |
| `src/common/speak_plan.h/.cpp` | 21 | `build_steps` cuts the first piece early |
| `src/engine/speak.cpp`, `src/common/pipe_io.cpp` | 21 | The engine asks for the early cut; the 10 ms poll |
| `tests/unit/*.cpp`, `tests/CMakeLists.txt` | 18-21 | Unit tests; the two new x64 programs |
| `VERSION`, `README.md`, `HANDOFF.md`, `LICENSES/README.txt` | 18, 22 | 1.5.0, the notes, the modified-libpiper notice |

---

### Task 18: The libpiper patch, its reproducible build and the API test (Opus)

**Files:**
- Create: `patches/libpiper/0001-session-options-and-cancel.patch`, `.gitattributes`,
  `tests/libpiper_test/libpiper_test.cpp`.
- Modify: `build.py`, `tests/CMakeLists.txt`, `.gitignore`, `LICENSES/README.txt`, `README.md` (build step 2 only).
- Changed outside git: `third_party/piper1-gpl` (the patch applied), `third_party/libpiper` (the new build).
- Not yours: `src/`, `VERSION`, `HANDOFF.md`, the spec, this plan.

**Interfaces:**
- Consumes: the pinned checkout `third_party/piper1-gpl` (pristine v1.8.0), `downloads/onnxruntime/onnxruntime-win-x64-1.22.0.zip`.
- Produces (in `third_party/libpiper/include/piper.h`, used by Tasks 19 and 20):
  - `#define PIPER_CANCELLED (2)`
  - `piper_create_options` with four appended fields: `int intra_op_num_threads; int graph_optimization_level;
    int enable_cpu_mem_arena; const char *const *session_config;` (each 0 / NULL = v1.8.0's behaviour)
  - `void piper_synthesize_cancel(piper_synthesizer *synth);`
  - `void piper_synthesize_reset_cancel(piper_synthesizer *synth);`
  - `python build.py libpiper` builds it; `build/x64/tests/libpiper_test.exe` proves it.

**Background you need.** `third_party/libpiper` (git-ignored) holds a `piper.dll` built on 2026-09-27 by another
project from the same commit and copied here; `python build.py libpiper` without `--from` has never run in this
repository (there is no `build/libpiper`). Its CMake build clones espeak-ng from GitHub at a pinned commit and takes
several minutes. `copy_libpiper_install` deletes `third_party/libpiper` before it knows the new tree is good: you fix
that first, and you keep a copy of today's `third_party/libpiper` in `build/libpiper-1.4` until the task is done.
`core.autocrlf` is `true` here: without an attribute git would rewrite a patch file's line ends.

- [ ] **Step 1: Keep the libpiper that works.** Copy `third_party/libpiper` to `build/libpiper-1.4` (both are
  git-ignored). If anything later leaves `third_party/libpiper` broken, `python build.py libpiper --from
  build/libpiper-1.4` will not bring it back once Step 6's header check exists, so restore it by copying the folder.

- [ ] **Step 2: Write the failing test.** Create `tests/libpiper_test/libpiper_test.cpp`:

```cpp
// The patched libpiper's own API (spec 3.4b): the session options piper_create_options gained and the cancel call.
// Usage: libpiper_test --voice <voice.onnx> --espeak-data <dir>
// A process holds one synthesizer (freeing it ends espeak-ng), so a check that needs another configuration runs in a
// child process of this same exe: --child length|old-struct [--threads N] prints "samples <n> ms <t> rc <code>".
#include <windows.h>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <thread>
#include <piper.h>

static_assert(PIPER_CANCELLED == 2, "the host maps this value to DONE 1");

static int g_failures = 0;
#define CHECK(cond, what) do { if (cond) std::printf("  ok   %s\n", what); else { std::printf("  FAIL %s\n", what); ++g_failures; } } while (0)

static const char kShort[] = "The quick brown fox jumps over the lazy dog.";
// One sentence without a clause mark: libpiper runs it as one inference, long enough to cancel in its middle.
static const char kLong[] =
    "this single sentence goes on and on without any comma or full stop so that the voice model has to "
    "render every word of it in one long inference that takes many times longer than the moment the test "
    "waits before it asks the synthesizer to stop and then measures how quickly the call returns to it "
    "and whether the next sentence still works after that";

static std::wstring arg(int argc, wchar_t** argv, const wchar_t* name) {
    for (int i = 1; i + 1 < argc; ++i) if (!wcscmp(argv[i], name)) return argv[i + 1];
    return L"";
}

static std::string narrow(const std::wstring& w) {   // ANSI: libpiper opens its files through the ANSI code page
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

static double now_ms() {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return 1000.0 * static_cast<double>(c.QuadPart) / static_cast<double>(f.QuadPart);
}

struct Result { int rc = PIPER_ERR_GENERIC; size_t samples = 0; double ms = 0; };

// One text to its end, or to the first return code that is neither PIPER_OK nor PIPER_DONE. Both noise scales are 0,
// which makes the audio's length repeatable.
static Result synthesize(piper_synthesizer* synth, const char* text) {
    Result r;
    piper_synthesize_options opts = piper_default_synthesize_options(synth);
    opts.noise_scale = 0.0f;
    opts.noise_w_scale = 0.0f;
    const double t0 = now_ms();
    r.rc = piper_synthesize_start(synth, text, &opts);
    while (r.rc == PIPER_OK) {
        piper_audio_chunk chunk{};
        r.rc = piper_synthesize_next(synth, &chunk);
        if (r.rc == PIPER_OK || r.rc == PIPER_DONE) r.samples += chunk.num_samples;
    }
    r.ms = now_ms() - t0;
    return r;
}

static piper_synthesizer* create(const std::string& model, const std::string& espeak, int threads, bool old_struct) {
    piper_create_options o;
    piper_init_create_options(&o);
    o.model_path = model.c_str();
    o.espeak_data_path = espeak.c_str();
    o.intra_op_num_threads = threads;
    if (old_struct) o.struct_size = offsetof(piper_create_options, intra_op_num_threads);   // what a v1.8.0 caller passes
    try { return piper_create_with_options(&o); } catch (...) { return nullptr; }
}

static int child(const std::wstring& what, const std::string& model, const std::string& espeak, int threads) {
    piper_synthesizer* synth = create(model, espeak, threads, what == L"old-struct");
    if (!synth) { std::printf("create failed\n"); return 2; }
    synthesize(synth, kShort);   // the first run of a session is slower
    const Result r = synthesize(synth, kShort);
    std::printf("samples %zu ms %.0f rc %d\n", r.samples, r.ms, r.rc);
    piper_free(synth);
    return r.rc == PIPER_DONE && r.samples > 0 ? 0 : 1;
}

// Runs this exe again as a child and returns the sample count it printed (0: it failed).
static size_t run_child(const std::wstring& exe, const std::wstring& what, int threads, const std::wstring& voice,
                        const std::wstring& espeak) {
    // cmd /c strips one pair of quotes around the whole command: hence the pair around it.
    const std::wstring command = L"\"\"" + exe + L"\" --child " + what + L" --threads " + std::to_wstring(threads) +
                                 L" --voice \"" + voice + L"\" --espeak-data \"" + espeak + L"\"\"";
    FILE* pipe = _wpopen(command.c_str(), L"r");
    if (!pipe) return 0;
    char line[256] = "";
    size_t samples = 0;
    while (std::fgets(line, sizeof line, pipe)) {
        std::printf("  child: %s", line);
        unsigned long long n = 0;
        if (std::sscanf(line, "samples %llu", &n) == 1) samples = static_cast<size_t>(n);
    }
    return _pclose(pipe) == 0 ? samples : 0;
}

int wmain(int argc, wchar_t** argv) {
    const std::wstring voice = arg(argc, argv, L"--voice"), espeak = arg(argc, argv, L"--espeak-data");
    const std::wstring what = arg(argc, argv, L"--child"), threads_text = arg(argc, argv, L"--threads");
    if (voice.empty() || espeak.empty()) { std::printf("usage: see the file header\n"); return 3; }
    const int threads = threads_text.empty() ? 4 : _wtoi(threads_text.c_str());
    if (!what.empty()) return child(what, narrow(voice), narrow(espeak), threads);

    std::printf("1. thread counts and a v1.8.0 caller's struct\n");
    const size_t one = run_child(argv[0], L"length", 1, voice, espeak);
    const size_t four = run_child(argv[0], L"length", 4, voice, espeak);
    const size_t old = run_child(argv[0], L"old-struct", 4, voice, espeak);
    CHECK(one > 0 && four > 0, "1 thread and 4 threads both synthesize");
    const size_t diff = one > four ? one - four : four - one;
    CHECK(one > 0 && diff * 100 <= one, "their audio has the same length within 1 %");
    CHECK(old > 0, "a struct of v1.8.0's size still creates a synthesizer that speaks");

    std::printf("2. this process: 4 threads\n");
    piper_synthesizer* synth = create(narrow(voice), narrow(espeak), 4, false);
    CHECK(synth != nullptr, "piper_create_with_options with intra_op_num_threads = 4");
    if (!synth) { std::printf("LIBPIPER TEST FAIL (%d)\n", g_failures); return 1; }
    const Result first = synthesize(synth, kShort);
    CHECK(first.rc == PIPER_DONE && first.samples > 0, "a short sentence");

    std::printf("3. a cancel from another thread ends a long inference\n");
    const Result full = synthesize(synth, kLong);   // the reference time, and the session warmed up for this length
    std::printf("  uncancelled: %zu samples in %.0f ms (rc %d)\n", full.samples, full.ms, full.rc);
    CHECK(full.rc == PIPER_DONE && full.samples > 0, "the long sentence synthesizes");
    if (full.ms < 150.0) {
        std::printf("  this machine renders it in under 150 ms: the timing check is skipped\n");
    } else {
        piper_synthesize_reset_cancel(synth);
        std::atomic<double> cancelled_at{0.0};
        std::thread canceller([&] { Sleep(50); cancelled_at = now_ms(); piper_synthesize_cancel(synth); });
        const Result cut = synthesize(synth, kLong);
        const double returned_at = now_ms();
        canceller.join();
        const double lag = returned_at - cancelled_at.load();
        std::printf("  cancelled: rc %d, %.0f ms after the cancel, %.0f ms into a %.0f ms run\n", cut.rc, lag, cut.ms, full.ms);
        CHECK(cut.rc == PIPER_CANCELLED, "piper_synthesize_next returns PIPER_CANCELLED");
        CHECK(lag <= 100.0, "within 100 ms of the cancel");
        CHECK(cut.samples == 0, "no audio from the cancelled sentence");
    }

    std::printf("4. the cancel stays until it is reset\n");
    piper_synthesize_cancel(synth);   // also the case of a cancel that arrives while nothing runs
    const double t4 = now_ms();
    const Result still = synthesize(synth, kShort);
    CHECK(still.rc == PIPER_CANCELLED && still.samples == 0, "the next synthesis is cancelled");
    CHECK(now_ms() - t4 < 50.0, "at once, without running the model");
    piper_synthesize_reset_cancel(synth);
    const Result after = synthesize(synth, kShort);
    CHECK(after.rc == PIPER_DONE && after.samples == first.samples, "after piper_synthesize_reset_cancel the same sentence gives the same audio length");

    std::printf("5. five more cancels in a row leave the synthesizer usable\n");
    bool all_cancelled = true;
    for (int i = 0; i < 5 && full.ms >= 150.0; ++i) {
        piper_synthesize_reset_cancel(synth);
        std::thread canceller([&] { Sleep(20 + 15 * i); piper_synthesize_cancel(synth); });
        const Result cut = synthesize(synth, kLong);
        canceller.join();
        all_cancelled = all_cancelled && cut.rc == PIPER_CANCELLED;
    }
    CHECK(all_cancelled, "each one returned PIPER_CANCELLED");
    piper_synthesize_reset_cancel(synth);
    const Result last = synthesize(synth, kShort);
    CHECK(last.rc == PIPER_DONE && last.samples == first.samples, "and the short sentence still gives the same audio length");

    piper_free(synth);
    std::printf(g_failures ? "LIBPIPER TEST FAIL (%d)\n" : "LIBPIPER TEST PASS\n", g_failures);
    return g_failures ? 1 : 0;
}
```

  In `tests/CMakeLists.txt`, inside `if(PIPER_X64)` after the `host_test` lines:

```cmake
  # The patched libpiper's own API (spec 3.4b). It links piper.dll directly, so the DLLs go beside it as for the host.
  add_executable(libpiper_test libpiper_test/libpiper_test.cpp)
  target_include_directories(libpiper_test PRIVATE "${PIPER_LIBPIPER_DIR}/include")
  target_link_libraries(libpiper_test PRIVATE "${PIPER_LIBPIPER_DIR}/lib/piper.lib")
  add_custom_command(TARGET libpiper_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${PIPER_LIBPIPER_DIR}/bin/piper.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime_providers_shared.dll"
      "$<TARGET_FILE_DIR:libpiper_test>")
```

- [ ] **Step 3: See it fail.** Run `python build.py build`. Expected: the x64 build stops in `libpiper_test.cpp`
  with `PIPER_CANCELLED` undeclared (and the other new names). Note the first error line for your report.

- [ ] **Step 4: Change libpiper.** In `third_party/piper1-gpl/libpiper`:

  `include/piper.h`: after `#define PIPER_ERR_GENERIC (-1)` add

```c
/* Piper TTS SAPI 5 edition: piper_synthesize_next was cancelled (see piper_synthesize_cancel). */
#define PIPER_CANCELLED (2)
```

  At the end of `struct piper_create_options`, after `const char *data_dir;`:

```c
  /* The four fields below were added by the Piper TTS SAPI 5 edition (patches/libpiper in its
   * source). They are not in upstream piper1-gpl v1.8.0. Each is read only when struct_size
   * covers it, and 0 or NULL keeps v1.8.0's behaviour. */

  /**
   * \brief Threads ONNX Runtime may use inside one inference; the calling thread is one of
   * them. 0 means 1.
   */
  int intra_op_num_threads;

  /**
   * \brief Graph optimization level: 0 = the library's choice (basic), 1 = none, 2 = basic,
   * 3 = extended, 4 = all.
   */
  int graph_optimization_level;

  /**
   * \brief 1 turns ONNX Runtime's CPU memory arena on; 0 leaves it off.
   */
  int enable_cpu_mem_arena;

  /**
   * \brief Extra ONNX Runtime session configuration: NULL, or key, value, key, value, ...,
   * NULL.
   */
  const char *const *session_config;
```

  In `piper_init_create_options`, after `opts->data_dir = NULL;`:

```c
    opts->intra_op_num_threads = 0;
    opts->graph_optimization_level = 0;
    opts->enable_cpu_mem_arena = 0;
    opts->session_config = NULL;
```

  Before the `piper_version` declaration:

```c
/**
 * \brief Ask the synthesis on this synthesizer to stop as soon as possible.
 *
 * Added by the Piper TTS SAPI 5 edition. May be called from any thread while another thread
 * is inside piper_synthesize_next. That call, or the next one, returns PIPER_CANCELLED and
 * the rest of the text is dropped. The request stays in effect until
 * piper_synthesize_reset_cancel; piper_synthesize_start does not clear it.
 *
 * \param synth Piper synthesizer.
 */
EXPORT_SYMBOL
void piper_synthesize_cancel(piper_synthesizer *synth);

/**
 * \brief Clear a cancel request, so the next synthesis runs.
 *
 * \param synth Piper synthesizer.
 */
EXPORT_SYMBOL
void piper_synthesize_reset_cancel(piper_synthesizer *synth);
```

  `include/piper_impl.hpp`: add `#include <atomic>` with the other standard headers, and in
  `struct piper_synthesizer` after `Ort::Env session_env;`:

```cpp
  // Piper TTS SAPI 5 edition: every Run uses these options, so that
  // piper_synthesize_cancel can end one from another thread
  Ort::RunOptions run_options;
  std::atomic<bool> cancel_requested{false};
```

  `src/piper.cpp`, in `piper_create_with_options` after the block that reads `data_dir_opt`:

```cpp
  // Piper TTS SAPI 5 edition: session options; 0 / NULL keep v1.8.0's behaviour
  int intra_op_num_threads = 0;
  int graph_optimization_level = 0;
  int enable_cpu_mem_arena = 0;
  const char *const *session_config = nullptr;
  if (options->struct_size >=
      offsetof(piper_create_options, intra_op_num_threads) +
          sizeof(options->intra_op_num_threads)) {
    intra_op_num_threads = options->intra_op_num_threads;
  }
  if (options->struct_size >=
      offsetof(piper_create_options, graph_optimization_level) +
          sizeof(options->graph_optimization_level)) {
    graph_optimization_level = options->graph_optimization_level;
  }
  if (options->struct_size >=
      offsetof(piper_create_options, enable_cpu_mem_arena) +
          sizeof(options->enable_cpu_mem_arena)) {
    enable_cpu_mem_arena = options->enable_cpu_mem_arena;
  }
  if (options->struct_size >= offsetof(piper_create_options, session_config) +
                                  sizeof(options->session_config)) {
    session_config = options->session_config;
  }
```

  Replace the session-option lines (`// Load onnx model` down to `SetExecutionMode`) with:

```cpp
  // Load onnx model
  if (enable_cpu_mem_arena == 1) {
    synth->session_options.EnableCpuMemArena();
  } else {
    synth->session_options.DisableCpuMemArena();
  }
  synth->session_options.DisableMemPattern();
  synth->session_options.DisableProfiling();
  synth->session_options.SetIntraOpNumThreads(
      intra_op_num_threads > 0 ? intra_op_num_threads : 1);
  synth->session_options.SetInterOpNumThreads(1);
  auto optimization_level = GraphOptimizationLevel::ORT_ENABLE_BASIC;
  if (graph_optimization_level == 1) {
    optimization_level = GraphOptimizationLevel::ORT_DISABLE_ALL;
  } else if (graph_optimization_level == 3) {
    optimization_level = GraphOptimizationLevel::ORT_ENABLE_EXTENDED;
  } else if (graph_optimization_level == 4) {
    optimization_level = GraphOptimizationLevel::ORT_ENABLE_ALL;
  }
  synth->session_options.SetGraphOptimizationLevel(optimization_level);
  synth->session_options.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
  for (auto entry = session_config;
       entry != nullptr && entry[0] != nullptr && entry[1] != nullptr;
       entry += 2) {
    synth->session_options.AddConfigEntry(entry[0], entry[1]);
  }
```

  In `piper_synthesize_next`, directly before `if (synth->phoneme_id_queue.empty()) {`:

```cpp
  // Piper TTS SAPI 5 edition: a cancel that was asked for before this call
  if (synth->cancel_requested.load()) {
    while (!synth->phoneme_id_queue.empty()) {
      synth->phoneme_id_queue.pop();
    }
    return PIPER_CANCELLED;
  }
```

  and replace `auto output_tensors = synth->session->Run(Ort::RunOptions{nullptr}, ...);` with:

```cpp
  std::vector<Ort::Value> output_tensors;
  try {
    output_tensors = synth->session->Run(
        synth->run_options, input_names.data(), input_tensors.data(),
        input_tensors.size(), output_names.data(), output_names.size());
  } catch (const Ort::Exception &) {
    if (!synth->cancel_requested.load()) {
      throw; // an error nobody asked for: as in v1.8.0
    }
    // The run ended on the terminate flag that piper_synthesize_cancel set
    while (!synth->phoneme_id_queue.empty()) {
      synth->phoneme_id_queue.pop();
    }
    return PIPER_CANCELLED;
  }
```

  Before `piper_version`'s definition:

```cpp
void piper_synthesize_cancel(struct piper_synthesizer *synth) {
  if (synth == nullptr) {
    return;
  }
  synth->cancel_requested.store(true);
  synth->run_options.SetTerminate();
}

void piper_synthesize_reset_cancel(struct piper_synthesizer *synth) {
  if (synth == nullptr) {
    return;
  }
  synth->run_options.UnsetTerminate();
  synth->cancel_requested.store(false);
}
```

- [ ] **Step 5: Make the patch file.** Create `.gitattributes` with the one line `*.patch -text` and the folder
  `patches/libpiper`, then

```
git -C third_party/piper1-gpl diff --output=../../patches/libpiper/0001-session-options-and-cancel.patch
```

  (`--output` makes git write the file itself: UTF-8 with LF, which a PowerShell `>` would not). Check that it
  holds exactly the three files. Then prove it applies to a pristine tree: `git -C third_party/piper1-gpl checkout -- .`
  (your edits now live in the patch file alone) and
  `git -C third_party/piper1-gpl apply --check ../../patches/libpiper/0001-session-options-and-cancel.patch`.
  Leave the tree pristine: Step 7's build applies the patch through Step 6's function. If `apply --check` fails on
  line ends, find out why and fix the cause (the attribute, or how the file was written); do not paper over it with
  `--ignore-whitespace` unless nothing else works, and say so in your report.

- [ ] **Step 6: Teach `build.py`.** Add beside the other path constants `PATCHES = ROOT / "patches" / "libpiper"`, and:

```python
def apply_libpiper_patches():
    """Applies patches/libpiper/*.patch to the pinned piper1-gpl checkout, each one once: a patch that reverses
    cleanly is already in the tree."""
    for patch in sorted(PATCHES.glob("*.patch")):
        git = ["git", "-C", str(PIPER_SRC), "apply", "--whitespace=nowarn"]
        if subprocess.call(git + ["--reverse", "--check", str(patch)],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) == 0:
            print(f"  {patch.name}: already applied")
            continue
        run(git + ["--check", patch])   # stops with git's own message when the checkout is not the pinned one
        run(git + [patch])
        print(f"  {patch.name}: applied")
```

  Call it in `cmd_libpiper` right after `cmd_fetch(args)`. Rewrite `copy_libpiper_install` so that it builds the new
  tree in `third_party/libpiper.new`, checks `LIBPIPER_FILES` there and that its `include/piper.h` contains
  `piper_synthesize_cancel` (otherwise: remove `libpiper.new` and `sys.exit` with "…holds an unpatched libpiper (its
  piper.h lacks piper_synthesize_cancel): build it with `python build.py libpiper`"), and only then removes
  `third_party/libpiper` and renames the new tree into place. Add `third_party/libpiper.new/` to `.gitignore`.
  In `cmd_test`, after the host test:

```python
    libpiper_test = BUILD / "x64" / "tests" / "libpiper_test.exe"
    if libpiper_test.exists():
        run([libpiper_test, "--voice", VOICES / f"{BUNDLED_VOICE}.onnx", "--espeak-data", LIBPIPER / "espeak-ng-data"],
            cwd=ROOT)
```

  Update the module docstring's `libpiper` and `test` lines.

- [ ] **Step 7: Build libpiper.** `python build.py libpiper` (background, allow 20 minutes). It clones espeak-ng
  from GitHub. If GitHub cannot be reached, point git at the clone the other project already has, for this command
  only (environment variables, nothing written anywhere):
  `GIT_CONFIG_COUNT=1`, `GIT_CONFIG_KEY_0=url.file:///<local piper build>/native/build/libpiper/espeak_ng/src/espeak_ng_external.insteadOf`,
  `GIT_CONFIG_VALUE_0=https://github.com/espeak-ng/espeak-ng.git`. Expected at the end: the SHA-256 lines for the new
  `piper.dll` and `onnxruntime.dll` (the latter must still be `579b6364…`, the release's own file). If the build
  fails for a reason outside the patch (the toolchain, espeak-ng under this compiler), stop and report what you saw:
  do not change libpiper's CMakeLists or the pinned commits on your own.

- [ ] **Step 8: Green.** `python build.py build`, then `python build.py test`. Expected: `LIBPIPER TEST PASS` with
  every line `ok`, the host test still `HOST TEST PASS` on the new DLL (its `piper 1.8.0` check included), the unit
  tests and both self-tests as before, `ALL TESTS PASSED`. Record the cancel lag the test printed and the
  uncancelled time.

- [ ] **Step 9: The notices.** `LICENSES/README.txt`, the Piper bullet: add that libpiper is built "with the changes
  in `patches/libpiper` of this source (session options and a call that cancels a running synthesis, November 2026),
  which build.py applies before it builds piper.dll". `README.md`, build step 2: say that `libpiper` applies
  `patches/libpiper` first and that `--from` needs a patched build's install tree.

- [ ] **Step 10: Commit.** `git add .gitattributes .gitignore patches build.py tests/CMakeLists.txt
  tests/libpiper_test LICENSES/README.txt README.md` and commit: "libpiper patch: session options and a cancel call
  (piper_synthesize_cancel); build.py applies it and builds piper.dll; libpiper test". Then delete
  `build/libpiper-1.4`.

**Report:** the first failing line of Step 3; the patch's size and that it applied to the pristine tree; how long the
libpiper build took and whether it used GitHub; the new `piper.dll` size and SHA-256; the cancel lag and the long
sentence's uncancelled time; the full test tallies; anything you had to do differently.

---

### Task 19: The benchmark and its measurements (Opus)

**Files:**
- Create: `tests/bench/piper_bench.cpp`, `docs/research/latency/2026-11-08-benchmark.md`.
- Modify: `tests/CMakeLists.txt`, `build.py` (`bench`), `README.md` (one line in the build list).
- Not yours: `src/`, section 4 of `docs/research/latency/2026-11-08-assessment.md` (the controller writes the
  decisions), the spec.

**Interfaces:**
- Consumes: Task 18's `piper.h` (`piper_create_options` fields, `piper_create_with_options`).
- Produces: `build/x64/tests/piper_bench.exe`; `python build.py bench` writing `build/bench/bench-<stamp>.csv` and
  printing a summary; the results document. Nothing in `src/` depends on it.

**`piper_bench.exe`** (x64, a CMake target like `libpiper_test`: the same include directory, `piper.lib`, the same
POST_BUILD copy of the three DLLs; link `psapi` if `GetProcessMemoryInfo` needs it). One configuration per process:

```
piper_bench --voice <voice.onnx> --espeak-data <dir> [--threads N] [--opt N] [--arena 0|1] [--config key=value]...
            [--length-scale F] [--repeat N] [--affinity HEXMASK] [--priority normal|above] [--label TEXT]
```

Defaults: threads 1, opt 0, arena 0, no config entries, length scale 1.0, repeat 5, no affinity change, normal
priority. Order of work: set the affinity mask (`SetProcessAffinityMask`) and the priority class
(`ABOVE_NORMAL_PRIORITY_CLASS` for `above`) first; create the synthesizer through `piper_create_with_options`
(`--config` entries become the `session_config` array) and time it; synthesize the pangram once to warm up; then
for each text, `repeat` times, time `piper_synthesize_start` plus every `piper_synthesize_next`, with
`noise_scale = 0`, `noise_w_scale = 0` and the given length scale, counting the samples. Print to stdout, one
record per line, fields separated by tabs (the driver parses them):

```
config	<label>	threads=<n>	opt=<n>	arena=<n>	config=<k=v;k=v or ->	length_scale=<f>	affinity=<hex or ->	priority=<normal|above>
load_ms	<ms>
text	<id>	<bytes>	<median ms>	<min ms>	<audio ms>	<median ms / audio ms>
...
memory_mb	<peak working set>	<working set at the end>
cpu_ms	<user + kernel time of the process>	<wall ms from start to end>
```

Exit code 0, or 2 with one line on stderr when the synthesizer cannot be created or a text fails. The texts, by id
(ASCII; the engine's text rules do not run here, so numbers are written both ways):

| id | text |
|---|---|
| `ok` | `OK.` |
| `item` | `Desktop, list, twelve items.` |
| `pangram` | `The quick brown fox jumps over the lazy dog.` |
| `medium` | `Piper reads this sentence at the speed you chose in the settings window.` |
| `long` | `When the download has finished, open the folder, run the installer, and wait until it says that the voice is ready to use.` |
| `full` | `This last sentence is as long as a piece can get in the engine, about two hundred characters, with a few commas in it, so that the time it takes here is the longest wait a listener can meet before speech starts.` |
| `words` | `four two nine four nine six seven two nine four, twelve forty five, the eighth of November twenty twenty six.` |
| `digits` | `4294967294, 12:45, 2026-11-08.` |
| `letters` | `A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z.` |
| `code` | `x86_64-pc-windows-msvc build 0x7FFE12AB failed with error C2143 at line 1182.` |

**`python build.py bench [--quick]`** (`cmd_bench`; not part of `test` or `all`). Voices: the bundled voice from
`voices/`, and the user's active voice when `HKCU\Software\Piper TTS\SAPI\ActiveVoice` (read with `winreg`, read
only) names a `.onnx` in `C:\ProgramData\Piper TTS\voices` other than the bundled one. A run's **score** is the sum
of its texts' median times. The matrix, each line one process of `piper_bench.exe`:

1. Threads: 1, 2, 3, 4, 6, 8 for the bundled voice at length scale 1.0 and for the user's voice at 1.25. `T*` is
   the smallest of 2, 3, 4, 6, 8 whose score on the user's voice (the bundled one when there is no other) is within
   10 % of the best score.
2. Session options at `T*`, both voices, one change at a time: `--opt 3`; `--opt 4`; `--arena 1`;
   `--config session.intra_op.allow_spinning=0`; `--config session.set_denormal_as_zero=1`.
3. Small CPUs, bundled voice: the process confined to 2 cores (the mask of the first 4 logical processors on a CPU
   with two threads per core, the first 2 otherwise) and to 4 cores (the first 8, or 4): threads 1, 2, 4 in each.
4. Priority, bundled voice at `T*`: with the benchmark confined to the upper half of the logical processors, once
   at normal and once at above-normal priority without load; then the same two runs while one busy Python process
   per logical processor of that upper half runs at normal priority, each confined to the same half
   (`subprocess.Popen([sys.executable, "-c", "while True: pass"])`, then
   `ctypes.windll.kernel32.SetProcessAffinityMask(int(p._handle), mask)`). The load is started just before the two
   runs and killed in a `finally` just after: the lower half of the machine stays free for the user, whose screen
   reader must stay responsive. Skip parts 3 and 4 on a machine with fewer than 8 logical processors.

`--quick` runs part 1 for the bundled voice with threads 1 and 4 only (a smoke test of the tool, under a minute).
The driver writes every `text` record with its configuration to `build/bench/bench-<YYYYMMDD-HHMMSS>.csv` and
prints, per part, a table of scores, the speed-up against the 1-thread run, and the score's ratio to the audio length.

- [ ] **Step 1:** Write `piper_bench.cpp` and its CMake target; `python build.py build`; run it by hand once:
  `build\x64\tests\piper_bench.exe --voice voices\en_GB-northern_english_male-medium.onnx --espeak-data third_party\libpiper\espeak-ng-data --threads 1`
  and again with `--threads 4`. Expected: the records above, exit code 0, and a smaller score with 4 threads (if it
  is not smaller, that is a finding: report it, do not tune the tool until it is).
- [ ] **Step 2:** Add `cmd_bench` and the `bench` sub-command (`--quick`), the docstring line and the README line.
  `python build.py bench --quick` prints its table.
- [ ] **Step 3:** `python build.py bench` in full (background; about ten minutes). If the machine is busy with
  other work (check the CPU load first), say so in the document: the numbers are medians, but a loaded machine
  still shifts them.
- [ ] **Step 4:** Write `docs/research/latency/2026-11-08-benchmark.md`: the machine and the date; for each part the
  table the driver printed (scores in ms, speed-up, the per-text medians for threads 1 and `T*`, time against audio
  length for every text so that slow inference can be told from long audio); the load time, the peak working set
  and the CPU time against wall time per thread count; and a last section "What the spec's rules yield" that applies
  the three rules of spec 3.4b to the numbers (the thread cap; each session option with its gain, its audio length
  check and, for the arena, its working set; the priority with and without load). State what the rules yield and
  anything surprising. The decision itself is the controller's.
- [ ] **Step 5:** `python build.py test` (still `ALL TESTS PASSED`), then commit `tests/bench`, `tests/CMakeLists.txt`,
  `build.py`, `README.md` and the document: "Benchmark: piper_bench and build.py bench; the measurements of
  2026-11-08".

**Report:** `T*` and the scores behind it; each option's gain; what the confined runs showed; the priority result;
where the CSV is; anything that looks wrong in the tool or the numbers.

---

### Task 20: The host: thread choice and a cancel that ends the inference (Opus)

Before you start, read section 4 of `docs/research/latency/2026-11-08-assessment.md`. It gives `kAutoThreadCap`,
the session options the host passes (none unless it lists some) and whether the host raises its priority. Where it
differs from the values below, it wins.

**Files:**
- Create: `src/common/synth_tuning.h`, `src/common/synth_tuning.cpp`, `tests/unit/test_synth_tuning.cpp`.
- Modify: `src/common/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/common/settings.h/.cpp`,
  `tests/unit/test_settings.cpp`, `src/host/synth.h/.cpp`, `src/host/server.cpp`, `src/host/main.cpp`,
  `src/common/host_client.h/.cpp`, `tests/host_test/host_test.cpp`.
- Not yours: the engine, `text_split`, `speak_plan`, `pipe_io`, the settings window, `VERSION`, the docs.

**Interfaces:**
- Consumes: Task 18's `piper_create_with_options` fields, `piper_synthesize_cancel`,
  `piper_synthesize_reset_cancel`, `PIPER_CANCELLED`.
- Produces: `UserSettings::threads`; `choose_synth_threads`, `performance_core_count`, `SynthTuning`;
  `PiperSynth::load(..., const SynthTuning&, std::string&)`, `PiperSynth::cancel()`, `PiperSynth::reset_cancel()`;
  the host's `--threads N`; `HostLocation::threads`.

`src/common/synth_tuning.h`:

```cpp
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace piper_sapi {

// How the voice host sets up ONNX Runtime (spec 3.4b A): the thread count and the session options the benchmark of
// 2026-11-08 led to (docs/research/latency). One place, so the next benchmark changes one file.
constexpr int kAutoThreadCap = 4;       // automatic: the performance cores, at most this many
constexpr int kMaxSynthThreads = 64;    // the most --threads and the Threads setting may ask for
constexpr bool kHostAboveNormalPriority = true;   // 38.5 % less time when the machine is busy, nothing lost when idle

struct SynthThreads {
    int count = 1;
    const char* source = "automatic";   // "automatic", "Threads setting" or "--threads"
};

// The first that applies: command_line (--threads N; 0 = not given), setting (HKCU Threads; 0 = automatic), then
// performance_cores, at most kAutoThreadCap. A value outside 1..kMaxSynthThreads counts as not given. At least 1.
SynthThreads choose_synth_threads(int command_line, int setting, int performance_cores);

// How many of the cores (one efficiency class per core) belong to the highest class: all of them on a CPU whose
// cores are alike, the performance cores on a hybrid one. At least 1.
int count_performance_cores(const std::vector<int>& efficiency_classes);
// The same for this machine (GetLogicalProcessorInformationEx, RelationProcessorCore); 1 when Windows will not say.
int performance_core_count();

// What PiperSynth::load passes to libpiper besides the paths.
struct SynthTuning {
    int threads = 1;
    int graph_optimization_level = 0;                               // 0 = libpiper's own (basic)
    bool cpu_mem_arena = false;
    std::vector<std::pair<std::string, std::string>> session_config;   // ONNX Runtime session configuration entries
    std::vector<std::pair<std::string, std::string>> run_config;       // run configuration entries, for every inference
};
// The adopted options with `threads` threads: the CPU memory arena on (about 1.8 times faster: ONNX Runtime keeps
// and reuses the memory of an inference's intermediate tensors), its shrinkage after each run (the host rests at
// about 175 MB instead of the arena's peak) and thread spinning off (the same speed for less CPU time).
SynthTuning synth_tuning(int threads);

} // namespace piper_sapi
```

`src/common/synth_tuning.cpp`:

```cpp
#include "synth_tuning.h"
#include <windows.h>
#include <algorithm>

namespace piper_sapi {

SynthThreads choose_synth_threads(int command_line, int setting, int performance_cores) {
    const auto given = [](int n) { return n >= 1 && n <= kMaxSynthThreads; };
    if (given(command_line)) return {command_line, "--threads"};
    if (given(setting)) return {setting, "Threads setting"};
    return {std::clamp(performance_cores, 1, kAutoThreadCap), "automatic"};
}

int count_performance_cores(const std::vector<int>& efficiency_classes) {
    if (efficiency_classes.empty()) return 1;
    const int best = *std::max_element(efficiency_classes.begin(), efficiency_classes.end());
    return static_cast<int>(std::count(efficiency_classes.begin(), efficiency_classes.end(), best));
}

int performance_core_count() {
    DWORD bytes = 0;
    if (GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr, &bytes) || GetLastError() != ERROR_INSUFFICIENT_BUFFER)
        return 1;
    std::vector<BYTE> buffer(bytes);
    if (!GetLogicalProcessorInformationEx(RelationProcessorCore,
                                          reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()), &bytes))
        return 1;
    std::vector<int> classes;
    for (DWORD offset = 0; offset < bytes;) {
        const auto* info = reinterpret_cast<const SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX*>(buffer.data() + offset);
        if (info->Relationship == RelationProcessorCore) classes.push_back(info->Processor.EfficiencyClass);
        if (info->Size == 0) break;
        offset += info->Size;
    }
    return count_performance_cores(classes);
}

SynthTuning synth_tuning(int threads) {
    SynthTuning t;
    t.threads = std::max(threads, 1);
    t.cpu_mem_arena = true;
    t.session_config = {{"session.intra_op.allow_spinning", "0"}};
    t.run_config = {{"memory.enable_memory_arena_shrinkage", "cpu:0"}};   // needs the arena on
    return t;
}

} // namespace piper_sapi
```

`UserSettings` (settings.h) gains `int threads = 0;   // Threads: 0 = automatic, else 1..64; hidden, read by the
voice host when it starts (spec 3.4b)`. `load_user_settings` reads it:
`if (auto v = read_dword(key.h, L"Threads")) s.threads = *v <= 64 ? static_cast<int>(*v) : 0;`.
`save_user_settings` does **not** write it (a hidden value the product never writes; say so in the comment above
the struct's field). The header comment on clamping gains "threads to 0 when over 64".

`PiperSynth` (synth.h/.cpp): `synth_` becomes `std::atomic<piper_synthesizer*> synth_{nullptr};` (another thread
calls `cancel` while the loader thread may still be loading). `load` takes `const SynthTuning& tuning` before
`error` and creates the synthesizer with:

```cpp
        piper_create_options options;
        piper_init_create_options(&options);
        const std::string model = path_for_libpiper(model_path), config = path_for_libpiper(config_path),
                          espeak = path_for_libpiper(espeak_data_dir);
        options.model_path = model.c_str();
        options.config_path = config.c_str();
        options.espeak_data_path = espeak.c_str();
        options.intra_op_num_threads = tuning.threads;
        options.graph_optimization_level = tuning.graph_optimization_level;
        options.enable_cpu_mem_arena = tuning.cpu_mem_arena ? 1 : 0;
        std::vector<const char*> entries;
        for (const auto& [key, value] : tuning.session_config) { entries.push_back(key.c_str()); entries.push_back(value.c_str()); }
        entries.push_back(nullptr);
        options.session_config = tuning.session_config.empty() ? nullptr : entries.data();
        std::vector<const char*> run_entries;
        for (const auto& [key, value] : tuning.run_config) { run_entries.push_back(key.c_str()); run_entries.push_back(value.c_str()); }
        run_entries.push_back(nullptr);
        options.run_config = tuning.run_config.empty() ? nullptr : run_entries.data();
        synth = piper_create_with_options(&options);
```

  inside the existing `try` (keep its comment about `/EHsc`), storing into `synth_` only on success. New members:

```cpp
    // Any thread: ends the inference that is running, or the next one, until reset_cancel. Nothing before the load.
    void cancel() { if (piper_synthesizer* s = synth_.load()) piper_synthesize_cancel(s); }
    // The worker, before each job.
    void reset_cancel() { if (piper_synthesizer* s = synth_.load()) piper_synthesize_reset_cancel(s); }
```

  (in `synth.cpp`, since `piper.h` is included there). In `synthesize`: `if (rc == PIPER_CANCELLED) return
  proto::kDoneCancelled;` right after `piper_synthesize_next`, before the `rc < 0` check; and in both `catch`
  blocks `if (cancelled()) return proto::kDoneCancelled;` first, so an error while the job is cancelled answers as a
  cancel (spec 3.4b B).

`Server` (server.cpp): in `worker()`, inside the lock where the job is taken and `current_*` are set, call
`synth_.reset_cancel();` first. In `cancel_jobs_of`, where the running job is flagged:

```cpp
        if (current_cancel_ && current_conn_ == conn && (request_id == 0 || current_id_ == request_id)) {
            *current_cancel_ = true;
            synth_.cancel();   // under the queue lock, like the worker's reset: it meets this job, never the next
        }
```

  Every way a job ends early already comes through `cancel_jobs_of` (a `CANCEL`, the end of `serve` when the pipe
  closes or `stop_all` abandons the connection): check that this is so and say what you found. Update the comment in
  `server.h` on `worker()`/`cancel_jobs_of` and the spec-facing comment in `synth.h`.

`main.cpp`: `Args::threads = 0`; `--threads N` accepts 1..`kMaxSynthThreads`, anything else is a usage error; the
usage text names it. In `serve_voice`, before the loader thread:

```cpp
    const int cores = performance_core_count();
    const SynthThreads threads = choose_synth_threads(a.threads, load_user_settings().threads, cores);
    log.log("synthesis threads: %d (%s; %d performance cores)", threads.count, threads.source, cores);
    const SynthTuning tuning = synth_tuning(threads.count);
```

  and pass `tuning` to `synth.load`. If `kHostAboveNormalPriority` is true (section 4 of the research note),
  `SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS)` at the start of `serve_voice`, with a log line
  when it fails.

`HostLocation` gains `int threads = 0;   // tests only: passed as --threads when > 0`; `spawn_host` appends it like
`--idle-seconds`.

**Tests.**

`tests/unit/test_synth_tuning.cpp` (add to `unit_tests` in `tests/CMakeLists.txt`; `synth_tuning.cpp` to
`piper_common`):

```cpp
#include <doctest.h>
#include "synth_tuning.h"

using namespace piper_sapi;

TEST_CASE("choose_synth_threads: automatic is the performance cores, at most the cap") {
    CHECK(choose_synth_threads(0, 0, 1).count == 1);
    CHECK(choose_synth_threads(0, 0, 2).count == 2);
    CHECK(choose_synth_threads(0, 0, kAutoThreadCap).count == kAutoThreadCap);
    CHECK(choose_synth_threads(0, 0, 16).count == kAutoThreadCap);
    CHECK(choose_synth_threads(0, 0, 0).count == 1);     // Windows would not say
    CHECK(choose_synth_threads(0, 0, -3).count == 1);
    CHECK(std::string(choose_synth_threads(0, 0, 16).source) == "automatic");
}

TEST_CASE("choose_synth_threads: the command line, then the setting, then automatic") {
    const SynthThreads cl = choose_synth_threads(8, 2, 16);
    CHECK(cl.count == 8); CHECK(std::string(cl.source) == "--threads");
    const SynthThreads st = choose_synth_threads(0, 2, 16);
    CHECK(st.count == 2); CHECK(std::string(st.source) == "Threads setting");
    CHECK(choose_synth_threads(0, 1, 16).count == 1);                      // 1 is a choice, not "not given"
    CHECK(choose_synth_threads(kMaxSynthThreads, 0, 4).count == kMaxSynthThreads);
    CHECK(choose_synth_threads(kMaxSynthThreads + 1, 3, 16).count == 3);   // out of range: the next source
    CHECK(choose_synth_threads(-1, kMaxSynthThreads + 1, 16).count == kAutoThreadCap);
}

TEST_CASE("count_performance_cores: the cores of the highest efficiency class") {
    CHECK(count_performance_cores({}) == 1);
    CHECK(count_performance_cores({0}) == 1);
    CHECK(count_performance_cores({0, 0, 0, 0}) == 4);                     // cores that are alike
    CHECK(count_performance_cores({1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0}) == 6);   // 6 P cores, 8 E cores
    CHECK(count_performance_cores({0, 0, 1, 1}) == 2);
    CHECK(performance_core_count() >= 1);
}

TEST_CASE("synth_tuning carries the thread count and the adopted options") {
    const SynthTuning t = synth_tuning(3);
    CHECK(t.threads == 3);
    CHECK(synth_tuning(0).threads == 1);
    CHECK(t.cpu_mem_arena);
    CHECK(t.graph_optimization_level == 0);
    REQUIRE(t.session_config.size() == 1);
    CHECK(t.session_config[0].first == "session.intra_op.allow_spinning"); CHECK(t.session_config[0].second == "0");
    REQUIRE(t.run_config.size() == 1);   // shrinkage only works with the arena on
    CHECK(t.run_config[0].first == "memory.enable_memory_arena_shrinkage"); CHECK(t.run_config[0].second == "cpu:0");
}
```

`tests/unit/test_settings.cpp`: the defaults case gains `CHECK(s.threads == 0);`; a new case writes `Threads`
itself with `RegSetKeyValueW(HKEY_CURRENT_USER, kTestKey, L"Threads", REG_DWORD, &v, sizeof v)` and checks 8 reads
as 8, 64 as 64, 65 as 0, and that `save_user_settings` leaves the stored 8 alone (save, then read 8 again).

`tests/host_test/host_test.cpp`, new sections before the final shutdown section (renumber that one), with the long
one-sentence text of `tests/libpiper_test/libpiper_test.cpp` (`kLong`, copied: the two programs share no header):

- "a CANCEL ends the inference that is running": measure `long_ms` (a full `synth_and_collect` of the long text)
  and `short_ms` (of "Hello again."). If `long_ms < 400`, print that the timing checks are skipped. Otherwise:
  send the long request, `Sleep(30)`, send the short request (it waits behind the long one), send `CANCEL` for the
  long one and note the time; read frames until both `DONE`s have come. CHECK: the long one's `DONE` has status
  `kDoneCancelled` and came within 150 ms of the `CANCEL`; the short one's `DONE` is `kDoneOk` with audio and came
  within `150 + short_ms + 100` ms of the `CANCEL`.
- "a client that leaves ends its inference too": a second client connects, sends the long request, `Sleep(30)`,
  closes; the first client then synthesizes "Hello again." and its `DONE` comes within `150 + short_ms + 100` ms of
  the close (same skip rule).
- "--threads": before connecting the very first client, note the size of the host's log file
  (`%LOCALAPPDATA%\Piper TTS\logs\host-<voice>.log`, built with `local_app_data_dir`, `join_path` and
  `sanitize_voice_id` from `paths.h`); after the first connect CHECK that the bytes appended since then contain
  `synthesis threads: ` and `(automatic`. Then start a second host on its own pipe (`loc.pipe_override + L".t1"`,
  `threads = 1`) with `HostClient::spawn_host`, keeping the process handle it returns; connect to it; CHECK it
  synthesizes "Hello again.", that the log's new bytes contain `synthesis threads: 1 (--threads`, and that
  `GetPriorityClass` of its process is `ABOVE_NORMAL_PRIORITY_CLASS`. Before its `SHUTDOWN`, "the arena gives its
  memory back": have this second host synthesize the long one-sentence text in full, then "Hello again.", then read
  its working set (`GetProcessMemoryInfo` on the handle `spawn_host` returned; link `psapi` if needed) and print
  it. CHECK that it is below 240 MB: with the bundled voice the host rests near 175 MB when the arena shrinks after
  each inference and near 300 MB when it does not. Then send `SHUTDOWN` and close the handle.

- [ ] **Step 1:** Write `test_synth_tuning.cpp` and the two settings checks; add the files to CMake;
  `python build.py build` fails (no `synth_tuning.h`). Note the first error.
- [ ] **Step 2:** `synth_tuning.h/.cpp`, the `Threads` setting. `python build.py build`; run
  `build\x64\tests\unit_tests.exe` and `build\x86\tests\unit_tests.exe`: green.
- [ ] **Step 3:** Write the three host test sections. Build and run the host test alone (the command is in
  `cmd_test`): the cancel check fails with a lag near the long sentence's own time, the `--threads` checks fail (no
  log line). Note the lag you saw: it is the "before" number.
- [ ] **Step 4:** `PiperSynth`, `Server`, `main.cpp`, `HostLocation`. Build; host test green; note the lag now.
- [ ] **Step 5:** `python build.py test`: `ALL TESTS PASSED`. Commit: "Host: several synthesis threads
  (automatic, --threads, the Threads setting) and a CANCEL that ends the running inference".

**Report:** the cancel lag before and after; the thread count this machine chose and the log line; the full test
tallies; what you found about the paths into `cancel_jobs_of`; anything section 4 changed.

---

### Task 21: The engine: an early first piece, `QuickStart`, the 10 ms abort poll (Opus)

**Files:**
- Modify: `src/common/text_split.h/.cpp`, `src/common/speak_plan.h/.cpp`, `src/common/settings.h/.cpp`,
  `src/engine/speak.cpp`, `src/common/pipe_io.cpp`, `src/common/host_client.h` (one comment),
  `tests/unit/test_text_split.cpp`, `tests/unit/test_speak_plan.cpp`, `tests/unit/test_settings.cpp`.
- Not yours: the host, `synth_tuning`, the settings window, `VERSION`, the docs.

**Interfaces:**
- Consumes: `text_weight`, `char_weight`, `is_text_space`, the file-local `is_clause_mark` and `skip_spaces` of
  `text_split.cpp`; `StepBuilder` of `speak_plan.cpp`.
- Produces: `size_t early_cut(std::wstring_view piece, size_t over, size_t min_side);`
  `build_steps(const std::vector<PlanItem>& plan, size_t max_weight = 200, size_t early_over = 0, size_t early_min_side = 20);`
  `UserSettings::quick_start`.

`text_split.h`, after `split_sentences`:

```cpp
// The early cut of a Speak's first piece (spec 3.4b C). For a piece that weighs more than `over`: the offset just
// after the first clause mark (, ; : - U+2013 U+2014) that is not the piece's first character, that whitespace
// follows, and that leaves at least `min_side` of weight before the cut (the mark included) and after it (from the
// next non-space on). 0 when the piece is not heavier than `over` or has no such mark.
size_t early_cut(std::wstring_view piece, size_t over, size_t min_side);
```

`text_split.cpp`, after `split_sentences` (it uses the file's `is_clause_mark` and `skip_spaces`):

```cpp
size_t early_cut(std::wstring_view piece, size_t over, size_t min_side) {
    if (text_weight(piece) <= over) return 0;
    size_t left = 0;
    for (size_t i = 0; i < piece.size(); ++i) {
        left += static_cast<size_t>(char_weight(piece[i], i + 1 < piece.size() ? piece[i + 1] : 0));
        if (i == 0 || !is_clause_mark(piece[i]) || i + 1 >= piece.size() || !is_text_space(piece[i + 1])) continue;
        if (left < min_side) continue;                                   // too little to start with: the next mark
        if (text_weight(piece.substr(skip_spaces(piece, i + 1))) < min_side) return 0;   // later marks leave less still
        return i + 1;
    }
    return 0;
}
```

`speak_plan.h`: the new `build_steps` signature above, and in its comment a paragraph: "With `early_over` > 0 the
plan's first piece (no Piece step before it, spell-out pieces included) is cut at `early_cut(text, early_over,
early_min_side)` when that is not 0: the first part has `sentence_end` false, the rest follows as the next piece
with the sentence end the whole piece had (spec 3.4b C)."

`speak_plan.cpp`: `StepBuilder` takes and keeps `early_over` and `early_min_side`
(`StepBuilder(size_t max_weight, size_t early_over, size_t early_min_side)`), `build_steps` passes them, and
`flush` gains, directly after `std::vector<TextSpan> spans = split_sentences(text_, max_weight_);`:

```cpp
    // The early cut (spec 3.4b C): only the Speak's first piece, the one the listener waits for.
    const bool no_piece_yet = std::none_of(steps_.begin(), steps_.end(),
                                           [](const SpeakStep& s) { return s.kind == SpeakStep::Kind::Piece; });
    if (early_over_ > 0 && !spans.empty() && no_piece_yet) {
        const TextSpan first = spans.front();
        const std::wstring_view piece = std::wstring_view(text_).substr(first.offset, first.length);
        if (const size_t cut = early_cut(piece, early_over_, early_min_side_)) {
            size_t next = cut;
            while (next < piece.size() && is_text_space(piece[next])) ++next;
            spans.front() = {first.offset, cut, false};
            spans.insert(spans.begin() + 1, {first.offset + next, first.length - next, first.sentence_end});
        }
    }
```

  The `more_follows` line after it keeps working on `spans.back()`. The loop that follows gives each span its
  sources and the bookmark loop places bookmarks by offset: check both with the tests below rather than by reading.

`UserSettings` gains `bool quick_start = true;   // QuickStart: 0 turns the early cut of a Speak's first piece off;
hidden (spec 3.4b)`, read with `if (auto v = read_dword(key.h, L"QuickStart")) s.quick_start = *v != 0;` and, like
`threads`, not written by `save_user_settings`.

`speak.cpp`: beside `kMaxPieceWeight`,

```cpp
constexpr size_t kEarlyCutOver = 60;         // a Speak's first piece heavier than this is cut at its first clause
constexpr size_t kEarlyCutMinSide = 20;      // when that leaves at least this much weight on each side (spec 3.4b C)
```

  and in `run`: `steps_ = build_steps(plan, kMaxPieceWeight, settings_.quick_start ? kEarlyCutOver : 0, kEarlyCutMinSide);`.
  The file's header comment gains a clause about the early first piece.

`pipe_io.cpp`: `constexpr DWORD kPollMs = 10;   // how often a waiting read asks should_abort: an abort during the
wait for a piece ends the Speak within this (50 until 1.4)`. `host_client.h`'s "should_abort is polled every 50 ms"
becomes 10 ms. Check `tests/unit/test_pipe_io.cpp` for an expectation tied to 50 ms.

**Tests** (`tests/unit/test_text_split.cpp`; every character below weighs 1 except digits, which weigh 6):

```cpp
TEST_CASE("early_cut: after the first clause of a long first piece") {
    const std::wstring s = L"When the download has finished, open the folder and run the installer.";
    REQUIRE(text_weight(s) == 70);
    CHECK(early_cut(s, 60, 20) == 31);                      // right after "finished,"
    CHECK(s.substr(0, early_cut(s, 60, 20)) == L"When the download has finished,");
    CHECK(early_cut(s, 70, 20) == 0);                       // not heavier than `over`
    CHECK(early_cut(s, 69, 20) == 31);
    CHECK(early_cut(s, 60, 31) == 31);                      // the first part weighs exactly 31
    CHECK(early_cut(s, 60, 32) == 0);
    const std::wstring t = L"When the download has finished, open the folder now.";   // 52: 31, a space, 20
    REQUIRE(text_weight(t) == 52);
    CHECK(early_cut(t, 50, 20) == 31);                      // the rest weighs exactly 20
    CHECK(early_cut(t, 50, 21) == 0);
}

TEST_CASE("early_cut: which marks count") {
    // The first comma comes too early, the second one is the cut.
    const std::wstring two = L"Well, when the download has finished, open the folder and run the installer now.";
    CHECK(two.substr(0, early_cut(two, 60, 20)) == L"Well, when the download has finished,");
    // A mark near the end leaves too little after it, and no earlier mark exists: no cut.
    CHECK(early_cut(L"Open the folder and run the installer when the download has finished, then stop.", 60, 20) == 0);
    // No clause mark at all.
    CHECK(early_cut(L"This sentence has no clause mark anywhere in it although it is certainly long enough.", 60, 20) == 0);
    // Marks inside a number or a time are not followed by whitespace.
    const std::wstring date = L"On 2026-11-08, the installer test passed with all of its checks.";
    CHECK(date.substr(0, early_cut(date, 60, 20)) == L"On 2026-11-08,");
    CHECK(early_cut(L"The meeting at 10:30 was moved to the afternoon without anybody being told about it.", 60, 20) == 0);
    // A leading dash is no cut; a later semicolon is.
    const std::wstring dash = L"- the first item of the list is long; the second one follows it without any pause.";
    CHECK(dash.substr(0, early_cut(dash, 60, 20)) == L"- the first item of the list is long;");
    // An em dash with whitespace after it.
    const std::wstring em = L"The installer finished its work \u2014 and then the voice said that everything was ready.";
    CHECK(em.substr(0, early_cut(em, 60, 20)) == L"The installer finished its work \u2014");
    // A mark at the very end has nothing after it.
    CHECK(early_cut(L"This sentence is long enough to be cut but its only clause mark is the last character,", 60, 20) == 0);
    CHECK(early_cut(L"", 60, 20) == 0);
}
```

`tests/unit/test_speak_plan.cpp`:

```cpp
TEST_CASE("build_steps: the early cut applies to a Speak's first piece only") {
    const std::wstring a = L"When the download has finished, open the folder and run the installer.";   // 70; cut at 31
    const std::wstring text = a + L" " + a;
    const auto steps = build_steps({text_item(text.c_str(), 0)}, 200, 60, 20);
    REQUIRE(steps.size() == 3);
    CHECK(steps[0].text == L"When the download has finished,"); CHECK_FALSE(steps[0].sentence_end);
    CHECK(steps[0].src_offset == 0); CHECK(steps[0].src_length == 31); CHECK_FALSE(steps[0].last_in_plan);
    CHECK(steps[1].text == L"open the folder and run the installer."); CHECK(steps[1].sentence_end);
    CHECK(steps[1].src_offset == 32); CHECK(steps[1].src_length == 38);
    CHECK(steps[2].text == a); CHECK(steps[2].sentence_end); CHECK(steps[2].last_in_plan);   // the second sentence stays whole
    CHECK(steps[2].src_offset == 71);
    const auto whole = build_steps({text_item(text.c_str(), 0)}, 200, 0, 20);                 // QuickStart off
    REQUIRE(whole.size() == 2); CHECK(whole[0].text == a); CHECK(whole[0].sentence_end);
    CHECK(build_steps({text_item(text.c_str(), 0)}, 200).size() == 2);                        // the default is off
}

TEST_CASE("build_steps: the early cut and what comes before the first text") {
    const std::wstring a = L"When the download has finished, open the folder and run the installer.";
    // A silence is no piece: the text after it is still the first piece.
    const auto after_silence = build_steps({silence_item(200), text_item(a.c_str(), 0)}, 200, 60, 20);
    REQUIRE(after_silence.size() == 3);
    CHECK(after_silence[0].kind == Kind::Silence); CHECK(after_silence[1].text == L"When the download has finished,");
    // A spell-out piece is a piece: the text after it is not cut.
    const auto after_spell = build_steps({spell_item(L"a, b", 0, 2), text_item(a.c_str(), 10)}, 200, 60, 20);
    REQUIRE(after_spell.size() == 2);
    CHECK(after_spell[1].text == a);
    // The last piece of a run that more follows keeps its rule: a cut run's second part ends no sentence when the
    // run did not.
    const std::wstring open = L"When the download has finished, open the folder and run the installer and then";
    const auto run = build_steps({text_item(open.c_str(), 0), spell_item(L"x", 100, 1)}, 200, 60, 20);
    REQUIRE(run.size() == 3);
    CHECK_FALSE(run[0].sentence_end); CHECK_FALSE(run[1].sentence_end);
}

TEST_CASE("build_steps: bookmarks around the early cut") {
    // "When the download has finished," <bookmark a> "open the folder and run the installer." <bookmark b>
    const auto steps = build_steps({text_item(L"When the download has finished,", 0), bookmark_item(L"a"),
                                    text_item(L"open the folder and run the installer.", 50), bookmark_item(L"b")}, 200, 60, 20);
    REQUIRE(steps.size() == 2);
    CHECK(steps[0].text == L"When the download has finished,");
    REQUIRE(steps[0].bookmarks.size() == 1);
    CHECK(steps[0].bookmarks[0].name == L"a"); CHECK(steps[0].bookmarks[0].char_offset == 31);   // at the cut: the end of the first part
    CHECK(steps[1].src_offset == 50);
    REQUIRE(steps[1].bookmarks.size() == 1);
    CHECK(steps[1].bookmarks[0].name == L"b"); CHECK(steps[1].bookmarks[0].char_offset == steps[1].text.size());
}
```

  (The two fragments of the last case meet without whitespace, so `build_steps` puts a space between them: the
  run is the 70-character sentence again. If a count in these tests is off by one against what the code truly
  does, work out by hand which is right before changing either.) `test_settings.cpp`: the defaults case gains
  `CHECK(s.quick_start);`; a case that writes `QuickStart` 0 with `RegSetKeyValueW` reads `quick_start == false`.

- [ ] **Step 1:** The tests above. `python build.py build` fails (`early_cut` undeclared, `build_steps` with four
  arguments). Note the first error.
- [ ] **Step 2:** `early_cut`. Build; `test_text_split` cases green on x64 and x86 (`unit_tests.exe -tc="early_cut*"`).
- [ ] **Step 3:** `build_steps`, `QuickStart`. All unit tests green on both architectures.
- [ ] **Step 4:** `speak.cpp`, `pipe_io.cpp`, the comment in `host_client.h`. `python build.py build` (both DLLs
  build without warnings) and `python build.py test`: `ALL TESTS PASSED`.
- [ ] **Step 5:** Commit: "Engine: a Speak's long first sentence is cut at its first clause (QuickStart), and an
  abort is noticed within 10 ms".

**Report:** the unit tallies on x64 and x86 before and after; any test count you had to correct and why; what
`test_pipe_io` expected about the poll.

---

### Task 22: Release 1.5.0: version, documents, package (Opus)

**Files:**
- Modify: `VERSION` (`1.5.0`), `README.md`, `HANDOFF.md`.
- Build: `dist/PiperTTS-Setup-1.5.0.exe`, `dist/PiperTTS-Source-1.5.0.zip`.
- Not yours: `src/`, `tests/`, the spec, the research notes; installing anything.

**Interfaces:**
- Consumes: Tasks 18-21, merged on this branch, and the decisions in section 4 of the research note.
- Produces: the installer and the source zip, built and not installed.

- [ ] **Step 1:** `VERSION` → `1.5.0`. `README.md`: wherever the installer's name or the version appears; a short
  "Response time" paragraph in the user part (speech starts sooner; an interrupted sentence no longer delays the
  next one; nothing to set); in the advanced or troubleshooting part the two hidden values (`Threads`,
  `QuickStart` under `HKCU\Software\Piper TTS\SAPI`, what each does, that `Threads` is read when the voice host next
  starts, which is when the program that speaks is restarted or ten minutes after it last spoke); the build list
  (`libpiper` applies the patches, `bench`); the credits line for Piper says the library is built with this
  project's small patch.
- [ ] **Step 2:** `HANDOFF.md`: the title and the "Updated" paragraph (1.5.0, what it changes, the branch, the
  plan and spec section); the State table (libpiper row: built here from v1.8.0 plus `patches/libpiper`, its size;
  host: threads and cancel; engine: early first piece, 10 ms poll; unit, host, libpiper and self-test tallies from
  your Step 4 run; the benchmark's headline numbers from `docs/research/latency/2026-11-08-benchmark.md`); "This
  machine" stays what it is (1.4.0 installed: you install nothing) with a line that 1.5.0 is built and waits for the
  installer test, which needs NVDA restarted on another synthesizer first (the NVDA section says how, and to check
  that `nvda.exe` runs afterwards); the manual checklist gains "1.5 items" (numbers continue after 26): arrowing
  quickly through a long list feels no slower after a long item was interrupted; a long sentence with a comma
  starts speaking sooner and its first comma sounds acceptable, and `QuickStart` 0 brings the old behaviour back;
  the before/after numbers with `python tools/analyze_host_log.py` on a day of use; say-all on a long page sounds as
  before; Known gaps gains the accepted limits of spec 3.4b C and "not in 1.5". Resume commands gain `bench`.
- [ ] **Step 3:** Commit the three files: "Version 1.5.0: README and HANDOFF for the response-time release".
  (`source-zip` archives `HEAD`, so the commit comes before the package.)
- [ ] **Step 4:** `python build.py build`, `python build.py test`, `python build.py stage`,
  `python build.py installer`. Expected: zero warnings, `ALL TESTS PASSED`, the installer and the source zip in
  `dist/` with their sizes printed. Check that the source zip holds `patches/libpiper/0001-session-options-and-cancel.patch`
  and that `dist/stage/bin/piper.dll` is the new build (its size and SHA-256 against `third_party/libpiper/bin`).
  Do **not** run the installer, the installer test or `test --sapi`.
- [ ] **Step 5:** If Step 4 changed a number you wrote in Step 2 (a size, a tally), correct `HANDOFF.md` and commit
  that, then rebuild only the source zip and the installer so the package holds the corrected file
  (`python build.py installer`).

**Report:** the installer's and the source zip's size and SHA-256; the test tallies; the warnings count; what is in
the checklist's 1.5 items; what you did not do (install, installer test, SAPI smoke) and why.

---

## After the tasks (controller)

1. After Task 19: read the benchmark document, decide by the spec's three rules, write section 4 of the research
   note and the spec's decision lines, and change `kAutoThreadCap`, `synth_tuning` and `kHostAboveNormalPriority`
   in this plan's Task 20 when the decisions differ from its text.
2. After Task 22: a review of the whole branch against spec 3.4b, a fix round if it finds anything, then the
   release steps that need the user: NVDA restarted on another synthesizer, `tools\test_installer.ps1 -Force`, the
   install of 1.5.0, the SAPI smoke, the merge to `master` and the tag.
