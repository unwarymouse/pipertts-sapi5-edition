# Roman Numerals Implementation Plan (release 1.6)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** "Diablo IV" is read "Diablo four": the voice never says the word "roman", and rulers, heading words,
single letters after listed titles, numerals above 49 and the intravenous "IV" are read the way people say them.

**Architecture:** Two layers (spec §3.4c). Layer 1: the English eSpeak NG dictionary that ships is compiled from the
pinned `dictsource` with `patches/espeak-ng` applied (no `_roman`, no `VI` abbreviation). Layer 2: a pure function
`rewrite_roman_numerals` in the speech text rules, driven by word lists generated from `data/roman/lists.json`.

**Tech Stack:** C++20 (MSVC, CMake + Ninja through `build.py`), doctest unit tests, the libpiper test, Python for
the build and the list generator, eSpeak NG's own `espeak-ng.exe` from the libpiper build tree.

## Global Constraints

- The user's screen reader is live on the installed product (1.5.0). Never run `tools\test_installer.ps1`,
  `tools\nvda_switch.ps1`, `python build.py test --sapi`, `python build.py installer` (Task 25 alone builds it),
  `register-dev`, or `PiperSapiHost.exe --shutdown-all`. Never start `PiperSapiHost.exe` or `PiperVoiceSettings.exe`
  without a private pipe. Never stop a process you did not start. Never write under `C:\Program Files\Piper TTS`,
  `C:\ProgramData\Piper TTS`, `%LOCALAPPDATA%\Piper TTS` or `HKCU\Software\Piper TTS\SAPI`.
- `dist\PiperTTS-Setup-1.5.0.exe` is the released package and its only copy: nothing may overwrite or delete it.
- C++20, `/W4 /permissive-`, zero warnings on x64 and x86, static CRT, no new third-party dependency.
- piper1-gpl stays at v1.8.0 (`639388b6317fc4731e91d53da42aea68fd4166ff`) with `patches/libpiper` as the only change;
  eSpeak NG stays at `212928b394a96e8fd2096616bfd54e17845c48f6` with `patches/espeak-ng` as the only change, and
  that change is to the English dictionary source alone.
- No new control in the settings window; the switch is `"roman_numerals"` in `lexicon.json`, default true.
- `python build.py build` and `python build.py test` end clean (`ALL TESTS PASSED`, three runs) before each commit.
- Commit on `v1.6-roman-numerals` only; never push, merge, tag or switch branches; stage your own files by name.
- TDD: the failing test first, and the report says what failed.

The full text agents work under is `.superpowers/sdd/constraints-1.6.md`.

---

### Task 23: The English dictionary without the word "roman"

**Files:**
- Create: `patches/espeak-ng/0001-english-roman-numerals.patch`
- Modify: `build.py` (the libpiper step compiles the dictionary; `libpiper_state` knows a tree without it)
- Modify: `tests/libpiper_test/libpiper_test.cpp` (phoneme checks)
- Modify: `LICENSES/README.txt` (what is changed in eSpeak NG's data)

**Interfaces:**
- Consumes: the libpiper build tree's `build/libpiper/espeak_ng/src/espeak_ng_external` (eSpeak NG's source at the
  pinned commit, with `dictsource/en_list`, `en_rules`, `en_emoji`) and
  `build/libpiper/espeak_ng/src/espeak_ng_external-build/src/espeak-ng.exe`.
- Produces: `third_party/libpiper/espeak-ng-data/en_dict` compiled with the patch, and a manifest beside the data
  that `libpiper_state()` checks, so that `python build.py build` refuses a tree made without the patch.

- [ ] **Step 1: The failing test.** Add a section to the libpiper test that synthesizes with the bundled voice and
  compares the chunks' phoneme arrays: "Diablo IV." equals "Diablo 4."; "World War II." equals "World War 2.";
  "Civilization VI." equals "Civilization 6."; the phonemes of "roman" (stress and length marks removed) occur in
  "a roman road." (the control: the search works) and in none of "Rocky III, Chapter IV and Part II.". Build, run
  `python build.py test`: the three equalities and the absence check fail, the control passes. Note what failed.
- [ ] **Step 2: The patch.** In the clone, delete from `dictsource/en_list` the line `_roman	roUm@n_` and the line
  `VI      $abbrev`; write `git diff` to `patches/espeak-ng/0001-english-roman-numerals.patch`; restore the clone
  (`git checkout -- dictsource/en_list`). The patch must apply to the pinned commit with `git apply --check`.
- [ ] **Step 3: The build step.** `python build.py libpiper`, after the install tree is in `third_party/libpiper`:
  copy the pinned `dictsource/en_*` files and the install tree's `espeak-ng-data` to a work folder under `build/`;
  compile `en` there UNPATCHED with the build tree's `espeak-ng.exe` (`--path=<folder holding espeak-ng-data>
  --compile=en`, run in the folder with the sources) and stop with a clear message unless the result is byte for
  byte the `en_dict` that the libpiper build installed (the proof that this procedure reproduces upstream's file);
  apply every `patches/espeak-ng/*.patch` to the copied sources (`git apply`), compile again, check that `en_dict`
  is the only data file that changed, and put it into `third_party/libpiper/espeak-ng-data`. Write a manifest
  beside the data (your choice of name and format) holding the SHA-256 of each patch and of the resulting
  `en_dict`. The clone's working tree is never left modified. The step runs again cleanly on a tree that already
  has the patched dictionary (it must not compare a patched file with upstream's: keep upstream's `en_dict` where
  the step can find it, or take it from `build/libpiper-install`).
- [ ] **Step 4: The state check.** `libpiper_state()` returns a new state (name it) when the manifest is missing, a
  patch's hash differs from `patches/espeak-ng`, or `en_dict`'s hash differs from the manifest; `build`, `test` and
  `stage` refuse such a tree with a message that names `python build.py libpiper`. `libpiper --from <dir>` copies
  the manifest with the tree and refuses a tree without a matching one.
- [ ] **Step 5: Run it.** `python build.py libpiper` (about a minute; it reuses the clone), `python build.py build`,
  `python build.py test` three times: `ALL TESTS PASSED`, the new checks `ok`. Record the size and SHA-256 of
  upstream's `en_dict` (168,204 bytes, `1053f74a...`) and of the patched one.
- [ ] **Step 6: Licences.** `LICENSES/README.txt` says, where it speaks of what is changed in third-party code, that
  the English eSpeak NG dictionary is compiled from eSpeak NG's sources with `patches/espeak-ng` applied.
- [ ] **Step 7: Commit** ("eSpeak NG's English dictionary is compiled without its word for roman numerals").

### Task 24: The rule `rewrite_roman_numerals`

**Files:**
- Create: `tools/gen_roman_lists.py` (reads `data/roman/lists.json`, writes `src/common/roman_lists.inc`; `--check`
  exits 1 when the committed file is not what it would write)
- Create: `src/common/roman_lists.inc` (generated, committed), `src/common/roman_numerals.h`, `roman_numerals.cpp`
- Modify: `src/common/text_rules.h`, `text_rules.cpp` (`TextRules::roman_numerals`, the call in `apply_text_rules`,
  the order comment), `src/common/lexicon.cpp` (`"roman_numerals"`), `src/common/CMakeLists.txt`
- Modify: `build.py` (`cmd_test` runs `tools/gen_roman_lists.py --check` first)
- Test: `tests/unit/test_roman_numerals.cpp` (+ `tests/unit/CMakeLists.txt`), `tests/unit/test_lexicon.cpp` or the
  file that tests lexicon round trips

**Interfaces:**
- Consumes: `data/roman/lists.json` (keys `heading`, `titles_single_letter` [{`title`, `numerals`}], `regnal`,
  `regnal_single_letter` [{`name`, `numerals`}], `royal_titles`, `iv_before`, `iv_before_weak`,
  `iv_after_clear`, `iv_after_generic`, `iv_not_after`; all lower
  case), the research note
  `docs/research/roman/2026-11-13-roman-numerals.md` (its "Sentences for testing"), `number_to_words`.
- Produces: `std::wstring rewrite_roman_numerals(std::wstring_view text);` and
  `std::wstring ordinal_words(int n);` (1..99: "first", "twenty third", "ninety ninth"; anything else: empty) in
  namespace `piper_sapi`; `TextRules::roman_numerals` (bool, default true).

The behaviour is spec §3.4c, with these details:

- A numeral is a maximal run of the capital ASCII letters I V X L C D M that is a Roman numeral in strict modern
  form (`M{0,3}(CM|CD|D?C{0,3})(XC|XL|L?X{0,3})(IX|IV|V?I{0,3})`, not empty). Before it: the start of the text,
  whitespace, or an opening bracket or quote. After it: the end of the text, whitespace, one of `. , ; : ! ? ) ] "`
  or a closing quote, or a possessive (`'s` or `’s` followed by none of a letter or digit), which is kept. A hyphen
  or a letter or digit on either side: not a numeral for this rule. A single C, D, L or M: never.
- "The words before": words separated from the numeral and from each other by one or more spaces (U+0020, U+00A0)
  and nothing else; a word may end in one full stop ("Vol. IV": the lists hold such entries with the stop). A
  phrase from a list matches when the text before the numeral, lower-cased and with single spaces, ends with it at
  a word boundary. Contexts are judged on the text as it came in, never on what the rule has already written.
- Order: heading, ruler, intravenous, title; the first that applies wins; otherwise the text stays as written.
- Heading: digits. A single I or X only if the first letter of the matched heading phrase in the text is a
  capital ("Part I", "Title X", "WORLD WAR I"; not "in part I agree", not "reach level X").
- Ruler: the name is a `regnal` entry (one or two words, the longest that matches) whose first letter in the text
  is a capital. Output: "the " and `ordinal_words`, for values 2 to 99. A single V or X counts when
  `regnal_single_letter` lists that letter for the name; any single letter (I, V, X) counts when the word before
  the name is one of `royal_titles` or a possessive follows the numeral; otherwise a single letter stays. When "the" already stands between the name and the
  numeral ("Henry the VIII"), only the ordinal is written. A numeral above 99 after a name stays as written. A
  single V or X that is followed by a full stop, whitespace and a capital letter is an initial and stays ("James
  V. Forrestal"); the heading rule has no such exception ("Chapter V. The Journey" is chapter 5).
- Intravenous: the token "IV" or "iv". "I V" when (a) the word before it is in `iv_before` and the word after it
  neither begins with a capital letter nor is in `iv_not_after`; or (b) the word after it is in `iv_after_clear`;
  or (c) the word after it is in `iv_after_generic` and either the token is the first word of the text (nothing
  but whitespace and opening brackets or quotes before it) or the word before it is in `iv_before_weak`. Words are
  compared in lower case. "The word after": separated by spaces only; a word that punctuation follows still counts.
- Title: the text before ends with a `titles_single_letter` title and the numeral is a single V or X listed for
  it: "5" or "10".
- Linear in the length of the text; no recursion; safe for any length and for text that is not English.
- `apply_text_rules`: `if (english_voice && rules.roman_numerals) said = rewrite_roman_numerals(said);` right
  before the number rule. `lexicon.cpp` reads and writes `"roman_numerals"`; a file without it means on. Show in
  the report how the settings window keeps a `false` it finds in the file when it saves (read the save path; if
  it does not keep it, make it keep it, without adding a control).

- [ ] **Step 1: The generator** and its `--check`; generate `roman_lists.inc`; `cmd_test` runs the check.
- [ ] **Step 2: Failing tests**: a table of at least 120 cases in `test_roman_numerals.cpp`: every rule, every
  detail above, every trap of the research note (each of its sentences), `ordinal_words` at 1, 2, 3, 11, 12, 13,
  20, 21, 99 and outside, and through `apply_text_rules` with the number rule on ("Super Bowl LVIII" → "Super Bowl
  fifty eight"), off, with the switch off, and with a voice that is not English. See them fail to build or fail.
- [ ] **Step 3: The rule**, until the tests pass; zero warnings.
- [ ] **Step 4: The switch** in `TextRules` and `lexicon.cpp`, with a round-trip test.
- [ ] **Step 5:** `python build.py build`, `python build.py test` three times: `ALL TESTS PASSED`.
- [ ] **Step 6: Commit** ("Speech text rule for Roman numerals: heading words, rulers, the intravenous IV, titles").

### Task 25: Version 1.6.0, the documents, the package

**Files:** `VERSION`, `README.md`, `HANDOFF.md`, the spec's §3.7 and §4 (one sentence each on the dictionary step
and the new tests), `dist/` (built, not committed).

- [ ] **Step 1:** `VERSION` = 1.6.0.
- [ ] **Step 2: README**: the feature list and the Speech text section say what the voice does with Roman
  numerals, with the examples of spec §3.4c, and how to turn the rule off (`"roman_numerals": false` in
  `%LOCALAPPDATA%\Piper TTS\lexicon.json`, which the settings window keeps); the build section says that
  `python build.py libpiper` also compiles the English dictionary with `patches/espeak-ng`; the layout table lists
  `patches/espeak-ng`, `data/roman` and `tools/gen_roman_lists.py`.
- [ ] **Step 3: HANDOFF**: title and opening paragraph for 1.6.0 "built, not yet released" (the wording 1.5.0 had
  before its release is in `git show 0bb65e8:HANDOFF.md`); **Next** = the Releasing section's steps for 1.6.0,
  which need the user's yes for the NVDA switch; State rows (engine, libpiper/eSpeak data with the patched
  dictionary's size and hash, unit tests, libpiper test, installer "not built yet / built from HEAD, not run");
  checklist items 32 onwards for the user's ear: "Diablo IV", "World War II", "Henry VIII", "Chapter IV", "Grand
  Theft Auto V", "Super Bowl LVIII", "an IV drip", and one trap ("Mega Man X" stays X); Known gaps: what §3.4c
  lists under "Not in 1.6". Remove the Roman numeral entry from the 1.6 candidates if one is there.
- [ ] **Step 4:** `python build.py build`, `python build.py test` three times, `python build.py stage`,
  `python build.py installer`; check that the source zip is `git archive HEAD`'s content and holds
  `patches/espeak-ng/0001-english-roman-numerals.patch` and `data/roman/lists.json`, that staged binaries are the
  built ones, that `dist\stage\espeak-ng-data\en_dict` is the patched dictionary, and that
  `dist\PiperTTS-Setup-1.5.0.exe` is untouched (72,078,605 bytes, SHA-256 `e006aa62...`). Do not run the installer.
- [ ] **Step 5: Commit** the documents (the package is rebuilt by the controller from the final commit).
