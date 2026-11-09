# Synthesis benchmark: the measurements of 2026-11-08

What the ONNX Runtime session options of the patched libpiper (spec 3.4b, Task 18) buy, measured with
`tests/bench/piper_bench.cpp` driven by `python build.py bench`. This note holds the numbers and what the spec's three
rules yield from them; the decisions are written in section 4 of `2026-11-08-assessment.md`.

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

Every number in the tables and in the last section comes from run 3 unless it says otherwise. The medians absorb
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
