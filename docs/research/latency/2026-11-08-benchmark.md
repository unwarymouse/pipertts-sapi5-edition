# Synthesis benchmark: the measurements of 2026-11-08

What the ONNX Runtime session options of the patched libpiper (spec 3.4b, Task 18) buy, measured with
`tests/bench/piper_bench.cpp` driven by `python build.py bench`; part 5 (Task 19b, `python build.py bench --part 5`)
measures the arena's shrinkage and the thread curve with the arena on; part 6 (`--part 6`) the configuration 1.5
ships against 1.4.0's. This note holds the numbers and what the spec's
three rules yield from them; the decisions are written in section 4 of `2026-11-08-assessment.md`.

## The machine, the method and the runs

- AMD Ryzen 9 9950X3D, 16 cores, 32 logical processors (two CCDs: logical processors 0-15 are the first CCD, the
  one with the 3D V-cache; 16-31 the second), Windows 10 Pro 19045. libpiper = piper1-gpl v1.8.0 plus
  `patches/libpiper`, ONNX Runtime 1.22.0, x64 Release.
- Voices: the bundled `en_GB-northern_english_male-medium` at length scale 1.0 and the user's active voice
  `en_US-deckard_cain_2h-medium` (from `C:\ProgramData\Piper TTS\voices`, read only) at length scale 1.25, about
  the user's `Speed` (the assessment saw -2, a length scale of 1.246; the registry reads -3 tonight).
- One `piper_bench.exe` process per configuration: load the voice, synthesize the pangram once to warm up, then each
  of ten texts five times with both noise scales 0; the median of the five is the text's time. A run's **score** is
  the sum of its ten medians. "/audio" is time divided by the length of the audio produced: it tells slow inference
  from long audio. With noise scales 0 every configuration of a voice produced exactly the same audio length for every
  text (0.00 % difference in every option run).
- The texts (`ok`, `item`, `pangram`, `medium`, `long`, `full`, `words`, `digits`, `letters`, `code`) are listed in
  `piper_bench.cpp`; the audio they produce totals 49.3 s with the bundled voice and 68.4 s with the user's.
- "Speed-up" in the tables is the score of the table's reference run divided by the run's score (above 1 = faster).
- The order of the configurations within a part is fixed and never interleaved: a drift in the machine's load during
  a part shows up as a difference between configurations. That is why each part carries its own baseline, run just
  before the configurations it is compared with.
- "CPU / wall" is the process's user + kernel time over its wall time from start to end: the whole process, the
  voice's load and the warm-up included, which dilutes it about equally for every configuration of a voice.

### Load on the machine

Before the first run, the total CPU load was 5-13 % (Braina, Defender, AIMP, Spotify, Process Lasso running; nothing
heavy). During the day another session on this machine was running UZDoom gate tests (`pytest -n 9`, up to ten
headless engines at once, about a third of the machine, unconfined), in bursts of one to two minutes. I ran the full
matrix three times and logged, every five seconds, the total CPU load, the number of `uzdoom.exe` processes and the
configuration running:

| CSV in `build/bench/` | started | disturbance | used for |
|---|---|---|---|
| `bench-20261108-203030.csv` (run 1) | 20:30 | the load rose from ~21 % to ~38 % from about 20:35 on: part 1 looks clean, part 2 for the user's voice onward was disturbed (its baseline came out 18 % slower than the same configuration in part 1) | cross-check of part 1 and part 4 |
| `bench-20261108-203957.csv` (run 2) | 20:40 | ten UZDoom engines during part 1 of the user's voice, part 2 of the user's voice and the 2-core part 3 | not used: its user-voice thread curve is distorted (it gives T* = 6) |
| `bench-20261108-205039.csv` (run 3) | 20:50 | one UZDoom engine (about one core) for the whole run; the load matched the benchmark's own threads plus 3-5 % | **the numbers below** |

Every number in parts 1-4 and in the last section's first part comes from run 3 unless it says otherwise; part 5
names its own CSVs. The medians absorb
short spikes, but a busy machine still shifts them: run-to-run differences of 5-10 % in a score are within what these
three runs show for the same configuration (bundled voice, 3 threads, runs 1, 2, 3: 1909, 2074, 2032 ms in part 1,
an undisturbed stretch of each run; runs 1 and 3: 1996, 1948 ms in part 2), so a gain under 10 % cannot be told from noise here.

## Part 1: threads (everything else as in 1.8.0)

Bundled voice, length scale 1.0 (reference: 1 thread):

| run | score ms | speed-up | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| p1 bundled t1 | 3123 | 1.00 | 0.063 | 724 | 256 | 106 | 1.00 |
| p1 bundled t2 | 2184 | 1.43 | 0.044 | 782 | 256 | 107 | 1.89 |
| p1 bundled t3 | 2032 | 1.54 | 0.041 | 684 | 255 | 106 | 2.77 |
| p1 bundled t4 | 1777 | 1.76 | 0.036 | 731 | 256 | 106 | 3.64 |
| p1 bundled t6 | 1782 | 1.75 | 0.036 | 694 | 256 | 107 | 5.36 |
| p1 bundled t8 | 1808 | 1.73 | 0.037 | 686 | 257 | 106 | 7.17 |

User's voice, length scale 1.25 (reference: 1 thread):

| run | score ms | speed-up | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| p1 user t1 | 4043 | 1.00 | 0.059 | 904 | 313 | 112 | 1.00 |
| p1 user t2 | 2973 | 1.36 | 0.043 | 884 | 312 | 111 | 1.88 |
| p1 user t3 | 2687 | 1.50 | 0.039 | 910 | 313 | 112 | 2.73 |
| p1 user t4 | 2586 | 1.56 | 0.038 | 952 | 313 | 112 | 3.59 |
| p1 user t6 | 2556 | 1.58 | 0.037 | 907 | 313 | 113 | 5.29 |
| p1 user t8 | 2476 | 1.63 | 0.036 | 923 | 313 | 113 | 6.95 |

Run 1 (part 1 undisturbed) agrees: bundled 2969 / 2180 / 1909 / 1875 / 1866 / 1759 ms, user 4067 / 2829 / 2490 /
2445 / 2413 / 2366 ms for 1 / 2 / 3 / 4 / 6 / 8 threads.

- The gain flattens after 3 threads: 1 to 3 threads cuts the score by a third, 3 to 8 by another 8-12 %. Piper's
  VITS model has many small operators that do not split well; the sherpa-onnx Raspberry Pi figures in the assessment
  show the same shape.
- Load time (0.7 s bundled, 0.9 s user) and memory (peak 256 / 313 MB, 106 / 112 MB at the end) do not depend on
  the thread count.
- CPU / wall is close to the thread count even where the threads no longer help: ONNX Runtime's pool threads spin
  while they wait (see `allow_spinning=0` in part 2).

Per text, threads 1 and T* = 3, bundled voice:

| text | bytes | audio ms | t1 median ms | t1 ms/audio | t3 median ms | t3 ms/audio |
|---|---|---|---|---|---|---|
| `ok` | 3 | 650 | 40.3 | 0.062 | 23.2 | 0.036 |
| `item` | 28 | 1672 | 99.0 | 0.059 | 55.6 | 0.033 |
| `pangram` | 44 | 2403 | 132.7 | 0.055 | 77.5 | 0.032 |
| `medium` | 72 | 3262 | 186.4 | 0.057 | 133.3 | 0.041 |
| `long` | 122 | 5584 | 323.3 | 0.058 | 189.8 | 0.034 |
| `full` | 211 | 9276 | 636.4 | 0.069 | 404.3 | 0.044 |
| `words` | 109 | 5108 | 303.0 | 0.059 | 216.4 | 0.042 |
| `digits` | 30 | 6478 | 420.8 | 0.065 | 288.7 | 0.045 |
| `letters` | 77 | 5968 | 380.8 | 0.064 | 241.3 | 0.040 |
| `code` | 77 | 8928 | 600.0 | 0.067 | 402.1 | 0.045 |

Per text, threads 1 and T* = 3, user's voice:

| text | bytes | audio ms | t1 median ms | t1 ms/audio | t3 median ms | t3 ms/audio |
|---|---|---|---|---|---|---|
| `ok` | 3 | 1324 | 71.6 | 0.054 | 49.1 | 0.037 |
| `item` | 28 | 2403 | 129.8 | 0.054 | 99.2 | 0.041 |
| `pangram` | 44 | 2949 | 156.4 | 0.053 | 106.7 | 0.036 |
| `medium` | 72 | 3901 | 230.2 | 0.059 | 151.1 | 0.039 |
| `long` | 122 | 7546 | 428.4 | 0.057 | 298.9 | 0.040 |
| `full` | 211 | 10612 | 657.8 | 0.062 | 453.7 | 0.043 |
| `words` | 109 | 6862 | 393.6 | 0.057 | 227.7 | 0.033 |
| `digits` | 30 | 9450 | 585.2 | 0.062 | 364.8 | 0.039 |
| `letters` | 77 | 12469 | 727.7 | 0.058 | 453.7 | 0.036 |
| `code` | 77 | 10913 | 662.2 | 0.061 | 482.5 | 0.044 |

Time against audio is nearly flat across texts (0.053-0.069 with one thread): no text is slow to infer. The short
texts that take long (`digits`, 30 bytes, 421 / 585 ms; `code`, 77 bytes, 600 / 662 ms) produce long audio: espeak-ng
reads `4294967294` as "four billion, two hundred and ninety-four million, ..." and spells codes out. That explains the
70-byte requests of 1.4-2.1 s in the host log (assessment 1.2): long audio, not slow inference. The `ok` text costs
40 ms with one thread and 23 ms with three: a fixed cost per inference of roughly 20-30 ms.

## Part 2: session options at T* = 3, one change at a time

Each against a baseline run of the same configuration made just before it (reference: the baseline).

Bundled voice:

| run | score ms | speed-up | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| p2 bundled t3 baseline | 1948 | 1.00 | 0.039 | 731 | 256 | 106 | 2.77 |
| p2 bundled t3 opt 3 | 1938 | 1.01 | 0.039 | 756 | 256 | 106 | 2.75 |
| p2 bundled t3 opt 4 | 1905 | 1.02 | 0.039 | 763 | 256 | 105 | 2.77 |
| p2 bundled t3 arena 1 | 1096 | 1.78 | 0.022 | 700 | 301 | 301 | 2.71 |
| p2 bundled t3 allow_spinning=0 | 1922 | 1.01 | 0.039 | 743 | 256 | 106 | 1.86 |
| p2 bundled t3 set_denormal_as_zero=1 | 1901 | 1.03 | 0.039 | 697 | 255 | 105 | 2.77 |

User's voice:

| run | score ms | speed-up | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| p2 user t3 baseline | 2657 | 1.00 | 0.039 | 863 | 312 | 112 | 2.75 |
| p2 user t3 opt 3 | 2650 | 1.00 | 0.039 | 967 | 314 | 111 | 2.74 |
| p2 user t3 opt 4 | 2760 | 0.96 | 0.040 | 908 | 313 | 113 | 2.73 |
| p2 user t3 arena 1 | 1498 | 1.77 | 0.022 | 972 | 386 | 386 | 2.62 |
| p2 user t3 allow_spinning=0 | 2779 | 0.96 | 0.041 | 925 | 314 | 113 | 1.81 |
| p2 user t3 set_denormal_as_zero=1 | 2632 | 1.01 | 0.038 | 902 | 312 | 109 | 2.74 |

The audio length of every text is identical to the baseline's in all ten option runs.

The arena, per text (baseline / arena, median ms and ms/audio):

| text | bundled baseline | bundled arena | user baseline | user arena |
|---|---|---|---|---|
| `ok` | 24.0 (0.037) | 16.6 (0.025) | 49.2 (0.037) | 27.6 (0.021) |
| `item` | 57.0 (0.034) | 36.6 (0.022) | 74.6 (0.031) | 46.8 (0.019) |
| `pangram` | 87.1 (0.036) | 51.9 (0.022) | 102.0 (0.035) | 59.3 (0.020) |
| `medium` | 130.2 (0.040) | 68.7 (0.021) | 163.0 (0.042) | 79.7 (0.020) |
| `long` | 184.6 (0.033) | 119.6 (0.021) | 259.0 (0.034) | 154.6 (0.020) |
| `full` | 390.4 (0.042) | 206.9 (0.022) | 451.9 (0.043) | 250.7 (0.024) |
| `words` | 192.4 (0.038) | 113.7 (0.022) | 236.8 (0.035) | 151.1 (0.022) |
| `digits` | 288.5 (0.045) | 144.9 (0.022) | 372.2 (0.039) | 212.6 (0.022) |
| `letters` | 239.7 (0.040) | 132.4 (0.022) | 472.7 (0.038) | 271.2 (0.022) |
| `code` | 354.3 (0.040) | 205.2 (0.023) | 475.3 (0.044) | 244.8 (0.022) |

- **The memory arena is the surprise**: a 1.77-1.78x speed-up on both voices, on every text (short ones included),
  with identical audio. It held in all three runs: 1.87x / 1.86x in run 1 (3 threads) and 1.95x / 1.65x in run 2
  (6 threads). Its cost is memory that stays: the working set at the end equals the peak, 301 MB for the bundled voice
  and 386 MB for the user's (against 106 / 112 MB without it; the peaks without it are 256 / 313 MB). Without the
  arena (1.8.0 also disables the memory pattern) ONNX Runtime allocates and frees every intermediate tensor on each
  inference; these tensors are large for VITS, and on Windows fresh large allocations cost page faults and zeroing,
  which would fit both the gain and the memory. I did not profile it further.
- Optimization levels 3 and 4 change the score by -4 % to +2 % in run 3. Run 1 had more: bundled +10 % (level 3) and
  +14 % (level 4), user +6 % and +10 %, the user's part in a disturbed stretch; the bundled part of run 1 ran at a
  load of about 28-35 %, my own threads included. Run 2 (6 threads): bundled +1 % / +6 %, user 0 % / -19 % (disturbed).
  So the levels' gain is somewhere between nothing and about 10 %, not repeatable here. `set_denormal_as_zero` by +1 to +3 %.
- `allow_spinning=0` leaves the speed where it was (+1 % / -4 %) but cuts the CPU time by a third (CPU / wall 2.77 to
  1.86, 2.75 to 1.81): the spinning threads burn a core and a half for nothing at 3 threads. Run 2 at 6 threads:
  CPU / wall 5.38 to 2.58, speed +3 % / -12 % (the latter in a disturbed stretch).

## Part 3: small CPUs (bundled voice, the process confined to the first logical processors)

2 cores = mask `f` (logical processors 0-3, two threads per core); 4 cores = mask `ff` (0-7). Reference: 1 thread in
the same mask.

| run | score ms | speed-up | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| p3 2 cores (mask f) t1 | 2704 | 1.00 | 0.055 | 678 | 256 | 105 | 1.00 |
| p3 2 cores (mask f) t2 | 1909 | 1.42 | 0.039 | 664 | 256 | 107 | 1.91 |
| p3 2 cores (mask f) t4 | 1868 | 1.45 | 0.038 | 663 | 257 | 107 | 3.68 |
| p3 4 cores (mask ff) t1 | 2380 | 1.00 | 0.048 | 679 | 256 | 106 | 1.00 |
| p3 4 cores (mask ff) t2 | 1603 | 1.48 | 0.032 | 656 | 256 | 105 | 1.90 |
| p3 4 cores (mask ff) t4 | 1476 | 1.61 | 0.030 | 694 | 256 | 105 | 3.63 |

- On 2 cores, 4 threads (one per logical processor, two per core) gain only 2 % over 2 threads: SMT siblings add
  almost nothing. On 4 cores, 4 threads gain 9 % over 2. Threads up to the number of physical cores help; beyond it
  they do not, and nothing got slower.
- Surprising: one thread confined to the first CCD (2380-2704 ms) is faster than one thread left free (3123 ms; run 1:
  2777 / 3068 confined against 2969 free). The free thread can wander to the second CCD, which lacks the V-cache (see
  part 4: the upper half is slower). Process Lasso runs on this machine and may also move threads. Comparisons across
  parts are therefore only rough; each part's comparison is within one mask.

## Part 4: priority (bundled voice, T* = 3, benchmark confined to the upper half, mask `ffff0000`)

Idle, then with 16 busy Python processes at normal priority, one per logical processor of the upper half, each
confined to that half (started just before the two load runs, killed in a `finally` right after them; the lower half
of the machine stayed free). Reference: normal priority, idle.

| run | score ms | speed-up | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| p4 upper half t3 normal, idle | 2358 | 1.00 | 0.048 | 748 | 257 | 106 | 2.79 |
| p4 upper half t3 above, idle | 2345 | 1.01 | 0.048 | 869 | 256 | 104 | 2.77 |
| p4 upper half t3 normal, load | 4677 | 0.50 | 0.095 | 2238 | 255 | 104 | 1.94 |
| p4 upper half t3 above, load | 2876 | 0.82 | 0.058 | 1183 | 255 | 105 | 2.72 |

Per text (median ms, and ms/audio):

| text | audio ms | normal idle | above idle | normal load | above load |
|---|---|---|---|---|---|
| `ok` | 650 | 28.5 (0.044) | 35.7 (0.055) | 79.6 (0.122) | 39.5 (0.061) |
| `item` | 1672 | 56.2 (0.034) | 83.2 (0.050) | 208.6 (0.125) | 84.3 (0.050) |
| `pangram` | 2403 | 82.2 (0.034) | 96.1 (0.040) | 302.3 (0.126) | 122.3 (0.051) |
| `medium` | 3262 | 156.5 (0.048) | 157.1 (0.048) | 340.7 (0.104) | 182.9 (0.056) |
| `long` | 5584 | 236.7 (0.042) | 250.1 (0.045) | 441.9 (0.079) | 291.3 (0.052) |
| `full` | 9276 | 455.1 (0.049) | 459.7 (0.050) | 877.3 (0.095) | 558.1 (0.060) |
| `words` | 5108 | 233.8 (0.046) | 226.0 (0.044) | 449.5 (0.088) | 276.5 (0.054) |
| `digits` | 6478 | 336.5 (0.052) | 290.4 (0.045) | 650.8 (0.100) | 403.7 (0.062) |
| `letters` | 5968 | 296.0 (0.050) | 267.5 (0.045) | 554.1 (0.093) | 364.9 (0.062) |
| `code` | 8928 | 476.5 (0.053) | 479.3 (0.054) | 772.5 (0.087) | 553.0 (0.062) |

- Under load, normal priority doubles the score (and the load time, 0.75 to 2.2 s); above-normal brings it back to
  1.22x the idle score: a 38.5 % cut against normal under load. Run 1: 6224 to 2936 ms under load (53 % cut), idle
  2506 / 2401 (4 %). Run 2 (6 threads, disturbed): 5504 to 2455 (55 %), idle 1929 / 1759 (9 %).
- Idle, the scores differ by 0.6 % (run 3), but single texts move by up to ±30 % between the two idle runs (`item`
  56 / 83 ms), in both directions: the per-text noise of short runs, not an effect of priority.
- The upper half (second CCD) is slower than the lower: 2358 ms idle against 1948 ms for the same configuration
  unconfined in part 2.

## Load time, memory and CPU per thread count (part 1)

| threads | load ms bundled / user | peak MB bundled / user | end MB bundled / user | CPU / wall bundled / user |
|---|---|---|---|---|
| 1 | 724 / 904 | 256 / 313 | 106 / 112 | 1.00 / 1.00 |
| 2 | 782 / 884 | 256 / 312 | 107 / 111 | 1.89 / 1.88 |
| 3 | 684 / 910 | 255 / 313 | 106 / 112 | 2.77 / 2.73 |
| 4 | 731 / 952 | 256 / 313 | 106 / 112 | 3.64 / 3.59 |
| 6 | 694 / 907 | 256 / 313 | 107 / 113 | 5.36 / 5.29 |
| 8 | 686 / 923 | 257 / 313 | 106 / 113 | 7.17 / 6.95 |

## Part 5: the arena, shrinkage and the thread curve with the arena on (Task 19b)

`python build.py bench --part 5`, after libpiper gained a fifth create option, `run_config` (ONNX Runtime run
configuration entries applied to every inference). "Shrink" is the run option
`memory.enable_memory_arena_shrinkage=cpu:0`: after each `Run` the CPU arena gives back the memory it does not hold
for the session. "no_spin" is `session.intra_op.allow_spinning=0`. Order per voice: at 3 threads baseline (arena off),
arena, arena + shrink, arena + shrink + no_spin, arena + no_spin; then threads 1, 2, 3, 4, 6, 8 with arena + shrink;
then threads 3 and 4 with the arena and no shrink (a cross-check). Both noise scales 0: the audio of every text was
identical in every configuration (0.00 % difference) in all four passes.

**The user's voice changed between Task 19 and this part.** `HKCU\Software\Piper TTS\SAPI` `ActiveVoice` read
`en_US-lorath-medium` from about 21:00 on (installed in `C:\ProgramData\Piper TTS\voices` at 20:23; the same file size
as `en_US-deckard_cain_2h-medium`, 63,516,051 bytes, so the same medium architecture). Part 5's "user" is therefore
lorath at length scale 1.25 (73.8 s of audio for the ten texts, against deckard's 68.4 s); its baseline runs at the
same time per second of audio as deckard's in part 2 (0.038-0.042 against 0.039).

### The passes and their disturbance

The other session's UZDoom gates went on (bursts of up to ten engines). I ran part 5 four times, logging the load and
the `uzdoom.exe` count every ~5 s:

| CSV in `build/bench/` | disturbance (UZDoom engines beyond the usual one) | used for |
|---|---|---|
| `bench-20261108-210807.csv` (pass 1) | only during the user's 8-thread run (4 engines) | **the main numbers** |
| `bench-20261108-211217.csv` (pass 2) | 2-6 engines over the bundled arena runs and most of the user's part | spread only |
| `bench-20261108-211638.csv` (pass 3) | 2 engines over the bundled part, 10 over the user's curve | spread only |
| `bench-20261108-212119.csv` (pass 4) | none over the bundled voice and the user's 3-thread sequence; 2-5 engines over the user's curve from 4 threads on and the cross-check | **the second pass** (bundled voice whole; user voice up to its 3-thread runs) |

### Scores

Pass 1, bundled voice (vs baseline = the baseline's score / the run's score):

| run | score ms | vs baseline | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| t3 baseline | 2107 | 1.00 | 0.043 | 741 | 257 | 107 | 2.75 |
| t3 arena | 1052 | 2.00 | 0.021 | 682 | 298 | 298 | 2.68 |
| t3 arena+shrink | 1115 | 1.89 | 0.023 | 703 | 298 | 173 | 2.70 |
| t3 arena+shrink+no_spin | 1110 | 1.90 | 0.023 | 700 | 297 | 169 | 2.01 |
| t3 arena+no_spin | 1068 | 1.97 | 0.022 | 692 | 303 | 303 | 2.13 |
| t1 arena+shrink | 2073 | 1.02 | 0.042 | 666 | 298 | 174 | 1.00 |
| t2 arena+shrink | 1332 | 1.58 | 0.027 | 715 | 297 | 169 | 1.87 |
| t3 arena+shrink (curve) | 1153 | 1.83 | 0.023 | 692 | 299 | 175 | 2.71 |
| t4 arena+shrink | 1002 | 2.10 | 0.020 | 742 | 298 | 170 | 3.52 |
| t6 arena+shrink | 1003 | 2.10 | 0.020 | 699 | 299 | 175 | 5.18 |
| t8 arena+shrink | 964 | 2.19 | 0.020 | 725 | 298 | 170 | 6.75 |
| t3 arena (cross-check) | 1077 | 1.96 | 0.022 | 728 | 297 | 297 | 2.71 |
| t4 arena (cross-check) | 942 | 2.24 | 0.019 | 716 | 297 | 297 | 3.44 |

Pass 1, user's voice (lorath):

| run | score ms | vs baseline | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| t3 baseline | 2817 | 1.00 | 0.038 | 851 | 316 | 111 | 2.73 |
| t3 arena | 1578 | 1.78 | 0.021 | 869 | 389 | 388 | 2.64 |
| t3 arena+shrink | 1644 | 1.71 | 0.022 | 906 | 399 | 178 | 2.64 |
| t3 arena+shrink+no_spin | 1657 | 1.70 | 0.022 | 848 | 399 | 178 | 2.07 |
| t3 arena+no_spin | 1619 | 1.74 | 0.022 | 880 | 387 | 386 | 2.09 |
| t1 arena+shrink | 3035 | 0.93 | 0.041 | 939 | 398 | 177 | 1.00 |
| t2 arena+shrink | 1990 | 1.42 | 0.027 | 877 | 400 | 179 | 1.86 |
| t3 arena+shrink (curve) | 1767 | 1.59 | 0.024 | 914 | 400 | 179 | 2.66 |
| t4 arena+shrink | 1556 | 1.81 | 0.021 | 937 | 400 | 179 | 3.41 |
| t6 arena+shrink | 1528 | 1.84 | 0.021 | 850 | 400 | 179 | 5.00 |
| t8 arena+shrink (4 engines) | 1487 | 1.90 | 0.020 | 959 | 400 | 179 | 6.44 |
| t3 arena (cross-check) | 1588 | 1.77 | 0.022 | 902 | 386 | 385 | 2.62 |
| t4 arena (cross-check) | 1477 | 1.91 | 0.020 | 899 | 386 | 385 | 3.38 |

Pass 4, bundled voice (undisturbed):

| run | score ms | vs baseline | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| t3 baseline | 2233 | 1.00 | 0.045 | 830 | 256 | 106 | 2.78 |
| t3 arena | 1140 | 1.96 | 0.023 | 758 | 298 | 298 | 2.69 |
| t3 arena+shrink | 1220 | 1.83 | 0.025 | 743 | 297 | 170 | 2.71 |
| t3 arena+shrink+no_spin | 1247 | 1.79 | 0.025 | 785 | 297 | 173 | 1.99 |
| t3 arena+no_spin | 1152 | 1.94 | 0.023 | 794 | 298 | 298 | 1.97 |
| t1 arena+shrink | 2298 | 0.97 | 0.047 | 738 | 293 | 110 | 1.00 |
| t2 arena+shrink | 1399 | 1.60 | 0.028 | 711 | 297 | 170 | 1.88 |
| t3 arena+shrink (curve) | 1208 | 1.85 | 0.024 | 754 | 297 | 169 | 2.69 |
| t4 arena+shrink | 1068 | 2.09 | 0.022 | 739 | 298 | 173 | 3.49 |
| t6 arena+shrink | 1071 | 2.09 | 0.022 | 721 | 298 | 170 | 5.12 |
| t8 arena+shrink | 1035 | 2.16 | 0.021 | 717 | 297 | 170 | 6.80 |
| t3 arena (cross-check) | 1155 | 1.93 | 0.023 | 732 | 298 | 298 | 2.69 |
| t4 arena (cross-check) | 1030 | 2.17 | 0.021 | 768 | 297 | 297 | 3.48 |

Pass 4, user's voice (the rows marked * ran with 2-5 extra UZDoom engines):

| run | score ms | vs baseline | score / audio | load ms | peak MB | end MB | CPU / wall |
|---|---|---|---|---|---|---|---|
| t3 baseline | 3065 | 1.00 | 0.042 | 983 | 314 | 112 | 2.73 |
| t3 arena | 1606 | 1.91 | 0.022 | 864 | 386 | 385 | 2.65 |
| t3 arena+shrink | 1831 | 1.67 | 0.025 | 966 | 401 | 180 | 2.62 |
| t3 arena+shrink+no_spin | 1804 | 1.70 | 0.024 | 881 | 399 | 178 | 2.01 |
| t3 arena+no_spin | 1584 | 1.93 | 0.021 | 1115 | 386 | 385 | 2.03 |
| t1 arena+shrink | 3198 | 0.96 | 0.043 | 872 | 398 | 177 | 1.00 |
| t2 arena+shrink | 2143 | 1.43 | 0.029 | 1022 | 399 | 178 | 1.85 |
| t3 arena+shrink (curve) | 1686 | 1.82 | 0.023 | 928 | 400 | 178 | 2.64 |
| t4 arena+shrink * | 1905 | 1.61 | 0.026 | 933 | 398 | 178 | 3.45 |
| t6 arena+shrink * | 1748 | 1.75 | 0.024 | 1127 | 399 | 178 | 4.91 |
| t8 arena+shrink * | 1706 | 1.80 | 0.023 | 1077 | 400 | 178 | 6.33 |
| t3 arena (cross-check) * | 2040 | 1.50 | 0.028 | 1178 | 386 | 385 | 2.63 |
| t4 arena (cross-check) * | 1828 | 1.68 | 0.025 | 1173 | 387 | 386 | 3.39 |

The disturbed passes, for the spread (scores in ms; arena / arena+shrink at 3 threads, and the arena+shrink curve for
1/2/3/4/6/8 threads): pass 2 bundled 1146 / 1240, curve 2348 / 1483 / 1230 / 1113 / 1053 / 1124; user 1774 / 1854,
curve 3204 / 2057 / 1712 / 1707 / 1568 / 1475. Pass 3 bundled 1130 / 1278, curve 2179 / 1476 / 1229 / 1326 / 1270 /
1182; user 1932 / 1730, curve 3476 / 2524 / 2115 / 1937 / 1773 / 1692.

The four CSVs named here were written before the driver gave these runs labels of their own: they label the curve's
3-thread arena+shrink run and the cross-check's 3-thread arena run like the sequence's runs of the same
configuration (`p5 <voice> t3 arena+shrink`, `p5 <voice> t3 arena`), and the first of the two in the file is the
sequence's. The tables above call the second "(curve)" and "(cross-check)"; the driver now writes
`p5 <voice> t3 arena+shrink (curve)` and `p5 <voice> t<n> arena (cross-check)`.

### Per text at 3 threads (pass 1, median ms)

Bundled voice:

| text | audio ms | baseline | arena | arena+shrink | arena+shrink+no_spin | arena+no_spin |
|---|---|---|---|---|---|---|
| `ok` | 650 | 28.6 | 16.6 | 16.5 | 17.3 | 17.8 |
| `item` | 1672 | 68.4 | 36.2 | 35.0 | 36.2 | 35.8 |
| `pangram` | 2403 | 94.1 | 52.7 | 50.3 | 51.1 | 50.9 |
| `medium` | 3262 | 151.7 | 70.4 | 72.1 | 69.0 | 67.9 |
| `long` | 5584 | 219.7 | 119.7 | 125.4 | 118.6 | 116.1 |
| `full` | 9276 | 437.6 | 200.2 | 207.6 | 213.3 | 207.9 |
| `words` | 5108 | 232.6 | 104.8 | 106.4 | 112.5 | 108.3 |
| `digits` | 6478 | 289.0 | 135.9 | 146.5 | 147.9 | 143.2 |
| `letters` | 5968 | 253.4 | 122.9 | 140.4 | 132.7 | 126.6 |
| `code` | 8928 | 331.9 | 192.1 | 214.9 | 211.4 | 194.0 |

User's voice (lorath):

| text | audio ms | baseline | arena | arena+shrink | arena+shrink+no_spin | arena+no_spin |
|---|---|---|---|---|---|---|
| `ok` | 1382 | 45.2 | 28.0 | 28.4 | 30.0 | 33.7 |
| `item` | 2914 | 102.8 | 58.3 | 56.9 | 57.4 | 61.8 |
| `pangram` | 3437 | 109.7 | 73.3 | 70.8 | 73.8 | 71.9 |
| `medium` | 4110 | 164.7 | 88.8 | 86.5 | 88.9 | 87.3 |
| `long` | 7663 | 282.7 | 158.8 | 175.3 | 165.5 | 166.4 |
| `full` | 11854 | 490.2 | 254.2 | 288.1 | 266.2 | 279.0 |
| `words` | 7802 | 290.2 | 172.1 | 173.2 | 167.4 | 170.1 |
| `digits` | 10902 | 402.4 | 237.2 | 241.5 | 243.0 | 238.5 |
| `letters` | 12690 | 497.8 | 260.8 | 275.1 | 285.5 | 263.5 |
| `code` | 11030 | 431.6 | 247.0 | 248.5 | 279.8 | 246.8 |

Pass 4's per-text medians are in its CSV.

### What I see

- **Shrinkage works as the header says**: no error from ONNX Runtime, and the working set at the end falls from
  297-303 MB to 169-175 MB (bundled) and from 385-388 MB to 177-180 MB (lorath) in every run with it. It does not go
  all the way back to the no-arena figure (105-112 MB): about 65 MB stay. In a few runs it ended at 110-112 MB (pass 4
  bundled 1 thread; pass 2 bundled 1 and 8 threads and arena+shrink+no_spin; pass 3 bundled arena+shrink): the
  figure depends on what the arena held when the last text ended. The peak does not fall: 291-299 MB bundled,
  398-401 MB lorath (the arena alone peaks at 386-389 MB, the baseline at 314-316 MB).
- **Shrinkage costs a little speed**: arena -> arena + shrink at 3 threads, +6.0 % (bundled) and +4.2 % (lorath) in
  pass 1, +7.0 % (bundled) and +14.0 % (lorath, 1831 against 1606 ms) in pass 4, all four in undisturbed stretches:
  the cost is 4 to 14 %. Passes 2-3 (disturbed) give +8 % to +13 % or a gain. Per text the cost sits in the longer texts (`long`, `full`, `letters`, `code`: +1 % to +14 %); the short
  ones (`ok`, `item`, `pangram`, `medium`) stay within -5 % to +3 %. Against the baseline, arena + shrink is still
  1.89x / 1.71x faster (pass 1) and 1.83x faster on the bundled voice in pass 4.
- **The thread curve with the arena on** has the shape of part 1's but lower, and in the curve 4 threads gain over 3:
  arena + shrink, 3 -> 4 threads: -13 % / -12 % (bundled, passes 1 and 4), -12 % (lorath, pass 1); the cross-check
  without shrink agrees: -12.5 % / -11 % (bundled), -7 % (lorath, pass 1). Beyond 4 threads the score moves by 0-5 %.
  With the allocation cost gone, the 4th thread seems to pay more than it did without the arena (part 1: 3 -> 4
  threads -2 % to -13 % on the bundled voice, -2 % to -4 % on deckard). But the curve's 3-thread run is the second
  run of a configuration the sequence ran minutes before (arena + shrink, 3 threads), and the two differ: pass 1
  bundled 1115 against 1153 ms (+3.4 %), lorath 1644 against 1767 ms (+7.4 %); pass 4 bundled 1220 against 1208 ms
  (-1.0 %), lorath 1831 against 1686 ms (-7.9 %; the load log shows no extra UZDoom engine and 16-26 % total load over both
  runs, so this is the spread between two undisturbed runs). The cross-check's 3-thread arena run against
  the sequence's: 1077 against 1052 ms and 1588 against 1578 ms (pass 1), 1155 against 1140 ms (pass 4 bundled).
  Measured against the sequence's run instead of the curve's, lorath's gain from 3 to 4 threads in pass 1 is 5 %, not
  12 % (bundled: 10 % and 12.5 %). The 3 -> 4 step is therefore of the same size as the spread between two runs of one
  configuration on this machine tonight.
- **allow_spinning=0 under the arena** changes the speed by -1.3 % to +2.6 % in the undisturbed runs (arena vs
  arena + no_spin; arena + shrink vs arena + shrink + no_spin -1.5 % to +2.2 %) and cuts CPU / wall from 2.64-2.71 to
  1.97-2.13, a quarter less CPU at 3 threads. Per text it costs the shortest text a few ms (`ok`: 16.6 -> 17.8 ms
  bundled, 28.0 -> 33.7 ms lorath in pass 1): waking parked threads instead of spinning ones.
- Load time is unchanged by any of these (0.7-0.8 s bundled, 0.85-1.0 s lorath when undisturbed).

## Part 6: the configuration that ships against 1.4.0's

`python build.py bench --part 6`: the configuration the controller chose for 1.5 (assessment section 4: 4 threads,
the arena on, shrinkage on, thread spinning off) against 1.4.0's (one thread, everything else as in libpiper
v1.8.0), with two neighbours: the same without `allow_spinning=0`, and 3 threads. Voices: the bundled one at length
scale 1.0 and every other model in `C:\ProgramData\Piper TTS\voices` at 1.25 (tonight `en_US-deckard_cain_2h-medium`
and `en_US-lorath-medium`). Two passes interleaved: every configuration of every voice once, then all again, so a
drift in the machine's load falls on all configurations alike. The scores are the means of the two passes;
"speed-up" is 1.4.0's mean score over the configuration's.

I ran it twice. Run A, `build/bench/bench-20261108-215050.csv` (21:50-21:56): its first pass was undisturbed but
for one moment of 6 UZDoom engines during deckard's `t4 arena+shrink`; over its second pass 2-3 engines ran during
deckard's and lorath's runs. Run B, `build/bench/bench-20261108-215614.csv` (21:56-22:01): 2-3 engines all the way
through, the total load steady at 17-38 %, so they weighed on every configuration about equally. Both are given;
neither is a quiet-machine measurement.

| voice | configuration | run A score ms (pass 1 / 2) | speed-up | run B score ms (pass 1 / 2) | speed-up | end MB (A / B) | peak MB (A / B) | CPU / wall (A / B) |
|---|---|---|---|---|---|---|---|---|
| bundled | 1.4.0: t1 | 3424 (3458 / 3390) | 1.00 | 3211 (3223 / 3199) | 1.00 | 104 / 106 | 255 / 256 | 1.00 / 1.00 |
| bundled | **1.5: t4 arena+shrink+no_spin** | **1279** (1382 / 1176) | **2.68** | **1147** (1177 / 1117) | **2.80** | 141 / 143 | 296 / 296 | 2.25 / 2.31 |
| bundled | t4 arena+shrink | 1261 (1370 / 1151) | 2.72 | 1122 (1094 / 1149) | 2.86 | 169 / 170 | 297 / 298 | 3.50 / 3.52 |
| bundled | t3 arena+shrink+no_spin | 1297 (1370 / 1224) | 2.64 | 1181 (1172 / 1191) | 2.72 | 170 / 172 | 298 / 298 | 1.97 / 2.01 |
| deckard_cain | 1.4.0: t1 | 4486 (4916 / 4056) | 1.00 | 4162 (4206 / 4119) | 1.00 | 111 / 111 | 313 / 312 | 1.00 / 1.00 |
| deckard_cain | **1.5: t4 arena+shrink+no_spin** | **1638** (1802 / 1475) | **2.74** | **1515** (1487 / 1544) | **2.75** | 178 / 180 | 396 / 397 | 2.37 / 2.32 |
| deckard_cain | t4 arena+shrink | 1674 (1885 / 1463) | 2.68 | 1580 (1612 / 1549) | 2.63 | 180 / 146 | 398 / 392 | 3.41 / 3.39 |
| deckard_cain | t3 arena+shrink+no_spin | 1780 (1948 / 1612) | 2.52 | 1647 (1622 / 1671) | 2.53 | 180 / 179 | 397 / 397 | 2.00 / 1.99 |
| lorath | 1.4.0: t1 | 5015 (5111 / 4919) | 1.00 | 4591 (4756 / 4427) | 1.00 | 111 / 111 | 316 / 316 | 1.00 / 1.00 |
| lorath | **1.5: t4 arena+shrink+no_spin** | **1894** (2007 / 1781) | **2.65** | **1631** (1738 / 1524) | **2.81** | 147 / 177 | 397 / 398 | 2.35 / 2.36 |
| lorath | t4 arena+shrink | 1778 (1950 / 1607) | 2.82 | 1648 (1671 / 1625) | 2.79 | 178 / 178 | 399 / 399 | 3.40 / 3.40 |
| lorath | t3 arena+shrink+no_spin | 1987 (2142 / 1832) | 2.52 | 1817 (1819 / 1814) | 2.53 | 178 / 178 | 399 / 399 | 2.00 / 2.05 |

Per text, 1.4.0 against 1.5 (median ms, mean of the two passes; run A, then run B):

| text | bundled audio ms | bundled 1.4.0 | bundled 1.5 | deckard audio ms | deckard 1.4.0 | deckard 1.5 | lorath audio ms | lorath 1.4.0 | lorath 1.5 |
|---|---|---|---|---|---|---|---|---|---|
| `ok` | 650 | 43.0 / 40.5 | 20.2 / 18.7 | 1324 | 79.1 / 72.9 | 32.2 / 27.1 | 1382 | 82.2 / 82.7 | 35.8 / 28.2 |
| `item` | 1672 | 107.1 / 103.9 | 43.1 / 36.6 | 2403 | 140.4 / 138.1 | 52.7 / 46.0 | 2914 | 175.4 / 171.6 | 70.9 / 53.1 |
| `pangram` | 2403 | 159.2 / 152.4 | 57.2 / 53.8 | 2949 | 178.2 / 174.2 | 71.4 / 57.9 | 3437 | 235.9 / 207.7 | 79.4 / 66.1 |
| `medium` | 3262 | 243.1 / 192.6 | 83.5 / 74.1 | 3901 | 247.8 / 232.9 | 88.6 / 79.8 | 4110 | 254.6 / 265.4 | 99.0 / 81.4 |
| `long` | 5584 | 363.0 / 339.0 | 137.1 / 122.1 | 7546 | 496.5 / 447.4 | 171.8 / 168.8 | 7663 | 493.5 / 470.1 | 208.9 / 167.2 |
| `full` | 9276 | 728.9 / 643.5 | 240.7 / 215.5 | 10612 | 758.5 / 677.6 | 264.1 / 249.1 | 11854 | 814.5 / 786.7 | 323.2 / 282.0 |
| `words` | 5108 | 331.1 / 307.6 | 131.7 / 123.6 | 6862 | 463.2 / 404.3 | 159.7 / 155.8 | 7802 | 525.9 / 473.8 | 200.2 / 164.1 |
| `digits` | 6478 | 460.4 / 455.2 | 175.4 / 161.6 | 9450 | 634.1 / 579.6 | 226.8 / 216.6 | 10902 | 781.7 / 663.2 | 279.8 / 246.6 |
| `letters` | 5968 | 389.7 / 389.8 | 156.3 / 135.4 | 12469 | 786.0 / 745.8 | 302.5 / 274.6 | 12690 | 855.8 / 750.4 | 313.6 / 276.2 |
| `code` | 8928 | 598.2 / 586.1 | 233.9 / 205.9 | 10913 | 702.0 / 689.8 | 268.6 / 239.6 | 11030 | 795.4 / 720.0 | 283.1 / 266.1 |

What it shows: the configuration that ships cuts the score 2.65x to 2.81x against 1.4.0 on all three voices in both
runs, with the same audio. Per text the gain runs from 2.1x for the shortest text (`ok`: 43 against 20 ms on the
bundled voice) to 3.2x. `long`, `full` and `code` are typical: 0.34-0.81 s with 1.4.0, 0.12-0.32 s with 1.5. The
working set at the end is 141-180 MB against 104-111 MB, and the peak is 296-398 MB against 255-316 MB.
`allow_spinning=0` costs no measurable speed against the same configuration with spinning (-4 % to +7 % across
voices and runs, in both directions) and cuts CPU / wall from 3.4-3.5 to 2.3-2.4. 3 threads are 1-11 % slower than
4 (9-11 % on the two 1.25 voices in run B, 9 % on deckard in run A).

The controller's hand run at about 21:35 (means of two passes: bundled 3547 against 1323 ms, deckard 4889 against
1858 ms, lorath 5519 against 1936 ms; speed-ups 2.68 / 2.63 / 2.85) agrees on the speed-ups within 0.2. Its absolute
scores are higher than mine, for 1.4.0 and 1.5 alike: by 2-13 % against run A, which is within tonight's spread, and
by 10-23 % against run B, which is beyond the largest spread seen tonight (18 %, Task 19 run 1). Run B is the
fastest of the three, although 2-3 UZDoom engines ran throughout. The machine's speed drifted by about a fifth over
the evening; the ratio between configurations held.

## What the spec's rules yield

1. **The thread cap** (the smallest of 2, 3, 4, 6, 8 whose score on the user's voice is within 10 % of the best;
   never more threads than cores). Best: 8 threads, 2476 ms; 10 % above it is 2724 ms. 2 threads: 2973 ms (no);
   **3 threads: 2687 ms (yes)**. The rule yields **T* = 3** (16 cores here, so the cores limit does not bind). Run 1
   yields 3 as well (2490 against 2366 x 1.1 = 2603). On the bundled voice alone the rule would give 4 in run 3
   (3 threads 2032 > 1955) and 3 in run 1; 3 and 4 differ by 2-14 % there. On small CPUs (part 3) threads up to the
   number of physical cores help and more do no harm, which fits "performance cores, at most T*". The spec's current
   `kAutoThreadCap` is 4.
2. **Session options** (adopted only when the score falls by 10 % or more, audio within 1 %, and for the arena a
   working set under 350 MB after the long texts):
   - optimization level 3: +1 % / 0 % (bundled / user): not adopted.
   - optimization level 4: +2 % / -4 %: not adopted (run 1 gave +14 % / +10 %, partly in a disturbed stretch; run 2
     +6 % / -19 %: the 10 % is not repeatable).
   - **arena on: 44 % / 44 % less time (1.78x / 1.77x), audio identical, but the working set at the end is 301 MB with
     the bundled voice and 386 MB with the user's voice.** The bundled voice passes all three conditions; the user's
     voice fails the 350 MB condition by 36 MB. Read literally, the rule rejects the arena for the user's voice (and
     with it for medium voices of that size). This is the one result that may deserve a second look at the rule
     rather than a mechanical reading: it is the largest gain measured, on every text, in all three runs.
   - `session.intra_op.allow_spinning=0`: +1 % / -4 %: not adopted by this rule, although it cuts the CPU time by a
     third at the same speed (a benefit the rule does not measure).
   - `session.set_denormal_as_zero=1`: +3 % / +1 %: not adopted.
3. **Priority** (above-normal adopted when it cuts the score under load by 25 % or more and changes nothing
   measurable without load). Under load: 4677 to 2876 ms, **a 38.5 % cut** (run 1: 53 %). Without load: 2358 against
   2345 ms, 0.6 % (run 1: 4 %, within the run-to-run noise). The rule yields **above-normal priority for the host**.

Surprises, in short: the arena's near-doubling (and its memory); one free thread slower than one thread pinned to the
V-cache CCD; ONNX Runtime's spinning threads costing a core or more of CPU for no speed. The decisions are the
controller's (assessment section 4).

### With the arena on (part 5)

1. **The thread cap again, from the arena + shrink curve on the user's voice** (lorath, length scale 1.25):
   - pass 1: best 8 threads, 1487 ms (that run had 4 extra UZDoom engines; see below for what a faster true score
     would change); 10 % above it is 1636 ms. 2 threads 1990 (no), 3 threads 1767 (no), **4 threads
     1556 ms (yes): T* = 4**.
   - pass 4: best 3 threads, 1686 ms, so **T* = 3**; but its 4-, 6- and 8-thread runs ran with 2-5 extra UZDoom
     engines (1905 / 1748 / 1706 ms, all slower than its 3-thread run, against 12 % faster in pass 1), so this pass
     does not settle the cap. Passes 2 and 3 (disturbed throughout the user's part) give 6 and 6.
   - On the bundled voice, both undisturbed passes give 4 (pass 1: limit 1060, 4 threads 1002; pass 4: limit 1139,
     3 threads 1208 no, 4 threads 1068 yes).
   - How firm that is, in both directions. Downwards: the sequence ran the same configuration (arena + shrink,
     3 threads) a few minutes before the curve, at 1644 ms on lorath in pass 1 against the curve's 1767 ms (1115
     against 1153 ms bundled; pass 4 bundled 1220 against 1208 ms). Had the curve measured 1644 ms, 3 threads would
     still have failed, but by 9 ms (1644.3 against the limit of 1635.4 from the CSV's unrounded scores), and lorath's
     gain from 3 to 4 threads would be 5 %. Upwards: the best run (8 threads, 1487 ms) was disturbed; a true best under
     about 1415 ms (4 threads' 1556 ms / 1.1) would fail 4 threads and yield 6. On the bundled voice the margins are
     a little wider: 4 threads pass by 58 ms in pass 1 (1002 against 1060) and 71 ms in pass 4 (1068 against 1139),
     and 3 threads fail in both whichever of the two 3-thread runs is taken.
   - So the rule yields **4** on the bundled voice in both clean passes and on the user's voice in the one clean pass,
     by a margin smaller than the spread between two runs of the same configuration (1 % to 7.9 %, the latter between two
     undisturbed runs). Part 1 (no arena)
     yielded 3. On this machine tonight 3 and 4 cannot be told apart firmly, and 6 is not excluded; a quiet machine
     would settle it.
2. **Session options under the arena**:
   - arena + shrink at 3 threads against the baseline: 47 % / 42 % less time (pass 1, bundled / lorath; pass 4 bundled
     45 %), audio identical, working set after the long texts 173 / 178 MB (pass 4: 170 / 180 MB), under 350 MB: the
     rule's three conditions hold for both voices, where the arena alone failed the memory condition on the user's
     voice (388 MB with lorath, 386 MB with deckard in part 2).
   - what shrinkage costs and gives back: 4 % to 14 % more time than the arena alone (pass 1: +6.0 % / +4.2 %;
     pass 4: +7.0 % / +14.0 %, bundled / lorath, all undisturbed), for 125-130 MB (bundled) and 205-210 MB (lorath) less working set between texts. The
     peak stays (299 / 400 MB).
   - `allow_spinning=0` under the arena: speed -1.5 % to +2.6 % (nothing measurable, so not adopted by the 10 % rule),
     CPU / wall about 2.7 -> 2.0 at 3 threads: a quarter less CPU time for the same speed, which the rule does not
     count.
3. Priority was not re-measured under the arena (part 4 stands).
