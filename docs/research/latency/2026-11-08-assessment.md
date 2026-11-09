# Response time: assessment, sources and decisions (2026-11-08)

The user's question: "there's a slight increased delay sometimes when reading stuff. I'm wondering if it's just nvda
or all that text normalization stuff is adding too much delay". This note holds what was measured, how, the outside
facts the 1.5 design rests on (spec 3.4b) and, at the end, the decisions the benchmark led to.

## 1. Measurements on the installed 1.4.0

Machine: Ryzen 9 9950X3D (16 cores, 32 threads), Windows 10 19045, NVDA 2026.2 through SAPI 5, active voice
`en_US-deckard_cain_2h-medium` (a medium voice, 63 MB), `Speed` -2 (length scale 1.246), default speech text rules
(no `lexicon.json`), `Normalization bias` Common.

### 1.1 The engine's text work

Method: `SAPI.SpVoice` in 64-bit PowerShell, the Piper TTS token, output to a memory stream, `Speak(text, 16)`
synchronous, timed with a `Stopwatch`; the text is made only of 28-letter random words, which the long-word rule
(limit 20) skips, so every piece is silent and the engine returns before it contacts the voice host. The time is
SAPI + settings + the voice's config + sentence split + every rule. Minimum of 15 runs (5 for the largest).

| Text | Time |
|---|---|
| nothing to say (one space) | 0.05 ms |
| 116 characters | 0.25 ms |
| 406 characters | 0.27 ms |
| 2,001 characters | 0.46 ms |
| 20,010 characters | 2.6 ms |
| 200,013 characters | 24.4 ms |

About 0.22 ms per Speak plus 0.12 ms per 1,000 characters. The text rules are not the delay. (The Task 16 review
had measured the bias terms pass alone at +365 ms for a 2 MB Speak, which agrees.)

### 1.2 Synthesis, from the host's log

Source: `%LOCALAPPDATA%\Piper TTS\logs\host-en_US-deckard_cain_2h-medium.log`, analysed with
`python tools/analyze_host_log.py <log> 2026-11-07 2026-11-08`. A line is written when a request ends; its time
starts when the worker takes the job.

| | 2026-11-07 (host 1.3.0) | 2026-11-08 (host 1.4.0) |
|---|---|---|
| requests | 2,102 | 3,949 |
| finished | 2,001 | 3,593 |
| fit: synthesis ms | 54 + 4.42 × bytes | 55 + 4.61 × bytes |
| median / p90 / p99 / max | 94 / 406 / 1,016 / 1,797 ms | 110 / 359 / 937 / 2,141 ms |
| cancelled while running | 84 | 313 |
| their run time, median / p90 / max | 78 / 480 / 718 ms | 109 / 606 / 1,000 ms |
| requests that started the instant a cancelled one ended | 68 | 280 |
| of those, behind 150 / 300 / 600 ms or more | 20 / 12 / 3 | 89 / 44 / 31 |

By text size on 2026-11-08 (median): 1-15 bytes 78 ms, 16-40 bytes 141 ms, 41-80 bytes 265 ms, 81-130 bytes 524 ms,
131-200 bytes 742 ms. The 1.4.0 update changed nothing here.

Other observations:

- The host process has 4 threads and used 245 CPU-seconds for 248 s of worker time: one core.
- The bundled voice at the same `Speed` -2 took about 1.4 times less for the same text size (16-40 bytes: 102 ms
  against 141 ms; 41-80 bytes: 187 ms against 265 ms; different texts, so only roughly comparable). `Speed` -2
  is a length scale of 1.246: a quarter more audio and work.
- A few short texts took 1.4 to 2.1 s (70 and 71 bytes at 20 to 30 ms per byte). The log does not hold the text;
  codes or digits read out one by one would fit. The benchmark reports time against audio length to tell long
  audio from slow inference.
- Median speed per byte moved between 3.9 and 6.8 ms from hour to hour: the text mix or other work on the
  machine, not separable from the log.
- NVDA's own share (key press to `Speak`) is not visible in these logs.

### 1.3 Where the wait comes from (code)

- `src/engine/speak.cpp`: a piece (a sentence, at most 200 weight) is sent whole; its audio is written when its
  `DONE` arrives. Two requests are in flight.
- `src/host/server.cpp`: one worker thread; `cancel_jobs_of` drops queued jobs and sets a flag for the running
  one; `PiperSynth::synthesize` reads that flag after each `piper_synthesize_next`, that is after each sentence.
- `third_party/piper1-gpl/libpiper/src/piper.cpp` (v1.8.0), lines 262-270: `DisableCpuMemArena`,
  `DisableMemPattern`, `SetIntraOpNumThreads(1)`, `SetInterOpNumThreads(1)`, `ORT_ENABLE_BASIC`,
  `ORT_SEQUENTIAL`; line 682: `session->Run(Ort::RunOptions{nullptr}, ...)`.
- `src/common/pipe_io.cpp`: `kPollMs = 50`, how often a waiting read asks whether the Speak was aborted.

## 2. Outside facts

ONNX Runtime 1.22.0, read in its headers (`include/onnxruntime_c_api.h`,
`onnxruntime_session_options_config_keys.h`, `onnxruntime_run_options_config_keys.h` of the release zip):

- `RunOptionsSetTerminate`: "If a currently executing session needs to be force terminated, this can be called
  from another thread to force it to fail with an error." `RunOptionsUnsetTerminate`: "Used so the OrtRunOptions
  instance can be used in a new OrtApi::Run call without it instantly terminating".
- `session.intra_op.allow_spinning`: "1": default, a thread spins a number of times before blocking.
  `session.force_spinning_stop` stops the spinning when the last `Run` returns.
- `session.intra_op_thread_affinities`: the number of affinities is the thread count minus one, "since ort does not
  set affinity on the main thread": the calling thread is one of the intra-op threads.
- `session.set_denormal_as_zero` exists (flush-to-zero and denormals-are-zero for the session's threads).
- `memory.enable_memory_arena_shrinkage` (a run option) shrinks the CPU arena after a run.

From a Sonnet research agent (2026-11-08), each with its source; not re-read by me unless marked:

- The terminate flag is a plain `bool` read between graph nodes in `RunSince`
  (`onnxruntime/core/framework/stream_execution_context.cc`, v1.22.0); a terminated `Run` fails with
  "Exiting due to terminate flag being set to true." and the C++ wrapper throws `Ort::Exception`. Whether a kernel
  reads the flag inside an operator, and whether the session stays usable afterwards, was not confirmed: the
  libpiper test of 1.5 measures both.
- With an explicit thread count ONNX Runtime sets no thread affinity on Windows client systems
  (https://onnxruntime.ai/docs/performance/tune-performance/threading.html).
- sherpa-onnx, Piper medium voices on a Raspberry Pi 4, real-time factor with 1 / 2 / 3 / 4 threads: lessac-medium
  0.774 / 0.482 / 0.390 / 0.357, glados 0.812 / 0.480 / 0.391 / 0.349
  (https://k2-fsa.github.io/sherpa/onnx/tts/pretrained_models/vits.html).
- The old rhasspy/piper code had the comment "Slows down performance by ~2x" on a commented-out
  `SetIntraOpNumThreads(1)`.
- NVDA trims leading silence of SAPI 5 voices itself since 2025.1 ("Trim leading silence in speech audio",
  Advanced settings, on by default; PR #17614), so the engine need not.
- piper1-gpl tags: v1.3.0 ... v1.8.0 (2026-09-04). No release after v1.8.0.

Upstream piper1-gpl `main`, `libpiper/src/piper.cpp`, fetched and read on 2026-11-08:

- `static const int MAX_INTRA_OP_THREADS = 4;` and `default_intra_op_threads()`: half of
  `std::thread::hardware_concurrency()` (performance cores on Apple), at least 1, at most 4;
  `SetIntraOpNumThreads(default_intra_op_threads())`. The other session options are as in v1.8.0. (Commit 99b0dd3,
  2026-10-22, per the agent: a screen reader had waited about 4 s for the first sound of a 6 s sentence.)
- No cancel call and no run options: every `Run` uses `Ort::RunOptions{nullptr}`.
- Streaming for split voices: when `<stem>.encoder.onnx` and `<stem>.decoder.onnx` stand beside the model, the
  encoder runs once per sentence and the decoder in chunks, one chunk per `piper_synthesize_next`
  (`python3 -m piper.split_voice_for_streaming` makes the two files).

## 3. Build facts (a Sonnet research agent, read-only, 2026-11-08)

- The `piper.dll` shipped up to 1.4.0 (879,616 bytes, SHA-256 `0F8C9FC4F4C96719...`, built 2026-09-27) was built
  by the Godot project's `native\build.py libpiper` from the same commit (`639388b`, v1.8.0) and copied with
  `python build.py libpiper --from`; this repository's own `build.py libpiper` (the same CMake call) had never run:
  there was no `build\libpiper`.
- `third_party\piper1-gpl` here is a pristine v1.8.0 checkout. The Godot tree differs only by an Android-only
  change to `libpiper\CMakeLists.txt`.
- The libpiper build clones espeak-ng (`212928b394a96e8fd2096616bfd54e17845c48f6`) through `ExternalProject_Add`:
  the one step that needs the network. A clone of that commit sits in the Godot tree
  (`native\build\libpiper\espeak_ng\src\espeak_ng_external`) and can stand in through git's `url.<local>.insteadOf`.
  ONNX Runtime comes prebuilt from `downloads\onnxruntime\onnxruntime-win-x64-1.22.0.zip`.
- Toolchain present: Visual Studio 2026 (MSVC 14.51.36231), CMake 4.3.1, Ninja 1.13.2, git 2.53, Python 3.10.11.

## 4. Decisions after the benchmark (2026-11-08)

The measurements are in `2026-11-08-benchmark.md` (Tasks 19 and 19b; a review recomputed every score from the CSVs
it names). The machine was not quiet: another session's UZDoom test gates ran in bursts all evening, so a difference
under about 10 % cannot be told from noise in those numbers.

**What the host passes to libpiper (Task 20):**

| Setting | Decision | Why |
|---|---|---|
| Threads | the performance cores, at most **4** (`kAutoThreadCap`) and at most one less than the logical processors | The last limit came from the whole-branch review, not from a measurement: on a CPU without a second thread per core the cores are every logical processor, and the host must leave one to the screen reader and the speaking program (4 such cores give 3 threads: 3 threads against 4 cost 13 to 15 % in part 5 and 1 to 11 % in part 6. 2 such cores give 1 thread, where 2 threads would be about 1.5 times faster by part 5's curve, 2073 against 1332 ms: on two cores without a second thread each, 1.5's gain is the arena and the cancel, roughly 1.3 to 1.5 times against 1.4.0, not the 2.7 times. All of these figures come from the 16-core machine, confined or not). Rule 1 on the curve measured under the configuration that ships (arena with shrinkage) yields 4 on the bundled voice in both clean passes and on the user's voice in the one clean pass. The margin between 3 and 4 is inside the spread of two runs of the same configuration (up to 7.9 % between two clean runs), and 8 threads are 3 to 5 % faster still for twice the cores. In part 6, 3 threads were 1 to 11 % slower than 4. 4 is also what upstream piper chose after v1.8.0. |
| CPU memory arena | **on** (`enable_cpu_mem_arena = 1`) | 1.7 to 2.0 times faster at 3 threads on both voices, on every text, with identical audio, in every pass. Without the arena ONNX Runtime allocates and frees each intermediate tensor on every inference. |
| Arena shrinkage | **on** (run option `memory.enable_memory_arena_shrinkage` = `cpu:0`) | The arena alone keeps the working set at its peak (about 300 MB with the bundled voice, 390 MB with the user's). With shrinkage after each run it falls back to 140 to 180 MB (104 to 112 MB without the arena) for 4 to 14 % of the arena's speed (4.2, 6.0, 7.0 and 14.0 % in the four clean comparisons of part 5). This is what makes the arena pass rule 2's memory condition on both voices. |
| Thread spinning | **off** (`session.intra_op.allow_spinning` = `0`) | The same speed within noise (-1.3 to +2.6 % at 3 threads in part 5; -4 to +7 % at 4 threads in part 6, in both directions) for a quarter to a third less CPU time (CPU / wall 3.4-3.5 to 2.3-2.4 at 4 threads). Rule 2 as written looks at speed only, so this is a decision beside the rule: an option that leaves the speed alone and saves that much CPU is taken. |
| Graph optimization level 3 or 4 | not adopted | -4 to +2 % in the clean run, +10 to +14 % in one disturbed run: not repeatable. |
| `session.set_denormal_as_zero` | not adopted | +1 to +3 %. |
| Host priority | **above normal** (`kHostAboveNormalPriority = true`) while the synthesis threads leave a logical processor free | Rule 3: under a load of one busy thread per logical processor it cuts the score by 38.5 % (53 % in another run); without load 0.6 %. The condition came from the whole-branch review: part 4 shows the host displacing normal-priority work, which is the point under load and a harm when the host's own threads fill every processor (only possible with a `Threads` value that asks for it, or on a machine with a single logical processor). |

**The configuration that ships against the one 1.4.0 shipped** is part 6 of the benchmark
(`python build.py bench --part 6`; two runs, `build/bench/bench-20261108-215050.csv` and
`bench-20261108-215614.csv`, each the mean of two interleaved passes; the score is the sum of the ten texts' median
times; the user's voices at length scale 1.25; UZDoom engines of another session ran during parts of both):

| Voice | 1.4.0: 1 thread, no arena (run A / B) | 1.5: 4 threads, arena, shrinkage, no spinning (run A / B) | Faster by | Working set at rest, 1.4.0 and 1.5 | Peak working set, 1.4.0 and 1.5 |
|---|---|---|---|---|---|
| bundled Northern English Male | 3424 / 3211 ms | 1279 / 1147 ms | 2.68 / 2.80 times | 104-106 and 141-143 MB | 255 and 296 MB |
| `en_US-deckard_cain_2h-medium` | 4486 / 4162 ms | 1638 / 1515 ms | 2.74 / 2.75 times | 111 and 178-180 MB | 313 and 396 MB |
| `en_US-lorath-medium` (the active voice since about 21:00) | 5015 / 4591 ms | 1894 / 1631 ms | 2.65 / 2.81 times | 111 and 147-177 MB | 316 and 398 MB |

Single texts with `deckard_cain` (median ms, 1.4.0's configuration against 1.5's, run A / run B): "OK." 79 / 73
against 32 / 27; a list item of 28 characters 140 / 138 against 53 / 46; a sentence of 72 characters 248 / 233
against 89 / 80; one of 122 characters 497 / 447 against 172 / 169; a full piece of 211 characters 759 / 678 against
264 / 249. The controller's own run of the same four configurations by hand at about 21:35 (not recorded in a CSV)
gave speed-ups of 2.68, 2.63 and 2.85: within 0.2 of part 6; its absolute times were higher, as the machine's speed
drifted by about a fifth over the evening while the ratios held.

**Memory at the slowest speed** (the controller, `piper_bench --length-scale 4.0 --repeat 2`, the longest setting
the model takes, about 23:30; peak and resting working set): bundled voice 567 and 105 MB in 1.4.0's configuration,
719 and 185 MB in 1.5's; `deckard_cain` 704 and 110 MB against 830 and 194 MB. The full piece of 211 characters is
then 29 s of audio and takes 1.9 to 2.2 s in 1.4.0's configuration, 0.76 to 0.78 s in 1.5's. So the peak follows
the length of the audio in both versions, 1.5 adds 125 to 150 MB to it at this extreme, and the host rests under
200 MB.

**What the numbers do not settle.** The cap could as well be 3 (one core less for up to 11 % more time), and a
quiet machine might show 6 just inside rule 1; `Threads` in the registry lets a user choose. Nothing here was
measured on a CPU without a second thread per core, on one with fewer than 16 cores (part 3 confines the process
to 2 and 4 cores of this one), or on a hybrid CPU: one with two performance cores gets 2 threads, where upstream's
rule would give 4. No high-quality voice was measured: its peak will be higher, which shrinkage gives back after
each run. The
slow short requests seen in the host log (assessment 1.2) are long audio, not slow inference: time against audio
length is flat (0.053 to 0.069 with one thread) across every text.
