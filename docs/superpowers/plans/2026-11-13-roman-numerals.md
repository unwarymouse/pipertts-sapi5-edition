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

---

The tasks above were followed by two fix rounds (A after the task reviews, B after the final whole-branch
review); what they changed is in spec section 3.4c and in the research note's last sections. Task 26 was added
on 2026-11-13 at the user's request, for the same release.

### Task 26: A repeated symbol is said once, with a check box on the Speech text tab

The requirement is spec section 3.4d (`.superpowers/sdd/spec-3.4d.md` holds its text; your first step puts it
into the spec). The user's words: "Add a new toggle to the settings, avoid excessive symbols repeats like ** is
said as asterisk asterisk when the user only needs to hear just one asterisk."

**Files:**
- Modify: `docs/superpowers/specs/2026-10-25-piper-sapi5-voice-design.md` (insert section 3.4d right after 3.4c
  and before "### 3.5"; the order sentence of 3.4a gains "symbol repeats (1.6, §3.4d)" before the symbol runs)
- Modify: `src/common/text_rules.h`, `text_rules.cpp` (`collapse_symbol_repeats`, `TextRules::symbol_repeats`,
  `RunState`, the call and the order comment in `apply_text_rules`), `src/common/lexicon.cpp` and its header
  comment (`"symbol_repeats"`)
- Modify: `src/settings/settings.rc`, `resource.h`, `text_page.cpp` (the check box), `main_dialog.cpp` (the
  self-test: the Tab-order and access-key lists, a check of the new box)
- Modify: `src/common/roman_numerals.cpp` and its header comment (emphasis marks, see below)
- Test: `tests/unit/test_text_rules.cpp` (or the file that holds the symbol-run tests), `tests/unit/test_lexicon.cpp`,
  `tests/unit/test_roman_numerals.cpp`
- Modify: `README.md`, `HANDOFF.md` (what the voice does, the new box, the test tallies, checklist items)

**Interfaces:**
- Produces: `std::wstring collapse_symbol_repeats(std::wstring_view text, RunState* run = nullptr);` in namespace
  `piper_sapi`; `TextRules::symbol_repeats` (bool, default true); `"symbol_repeats"` in `lexicon.json` (absent =
  on); the control `IDC_SYMBOL_REPEATS`.
- Consumes: the notions of `trim_symbol_runs` (what a character is, what a symbol is, a sign glued to a number):
  reuse its helpers, do not copy them.

The behaviour, exactly:

- A run of two or more of the same symbol character becomes one character (the first, as written).
- Never collapsed: `.` `,` `;` `:` `!` `?` `-` `'` `"` `(` `)` `[` `]` `{` `}` and `…` `–` `—` `‘` `’` `“` `”` `«`
  `»`; and a run of `+` whose first `+` directly follows a letter or a digit ("C++", "i++", "Notepad++", "A++").
  "++i" and "a ++ b" collapse.
- Two characters are the same when all their code points are equal (an emoji sequence is compared whole).
- A sign glued to a number is no symbol, as in `trim_symbol_runs`: say in the report what "$$5" and "##1" give,
  and pin it with rows.
- `run`: the rule reads from it the symbol character the text goes on with and leaves there the one the text
  ends in (nothing when it ends in anything else), so a run cut by the splitter is said once. Choose the field's
  type so that `RunState` stays cheap to copy; if only the first code point is kept, say so in a comment.
- `apply_text_rules`: links → symbol repeats → symbol runs → repeated letters → replacements → Roman numerals →
  bias → censor → long words → numbers. The rule runs for every voice. When `rules.symbol_repeats` is false the
  rule's part of `run` is cleared, as the other shortening rules do.
- Linear in the length of the text; safe for any text.

Emphasis marks and the Roman numeral rule (`src/common/roman_numerals.cpp`, section 3.4c): Markdown wraps words in
`*`, `_`, `~` and backticks ("**World War I**", "_Henry VIII_"), and after this task's rule one mark of each run is
left. The Roman numeral rule must see through them: one or more of `*` `_` `~` and the backtick directly before a
word, or directly after a word or a numeral, are not part of that word when the rule compares context words with
its lists, and they count as a boundary before and after a numeral. They stay in the text as they are. Examples
through `apply_text_rules`: "**World War I** began" → "*World War 1* began"; "_Henry VIII_ ruled" → "_Henry the
eighth_ ruled"; "**Grand Theft Auto V**" → "*Grand Theft Auto 5*"; "an *IV* drip" → "an *I V* drip"; "**Category
ID**" stays "*Category ID*" (and is spelled by the bias). Add these rows to `tests/unit/test_roman_numerals.cpp`,
with the same texts at function level (two marks, since the collapse has not run there), and add one sentence to
spec 3.4c saying that emphasis marks around a word or numeral are looked through.

The check box:

- `AUTOCHECKBOX "Say a re&peated symbol once (** is one asterisk)", IDC_SYMBOL_REPEATS` on the row of
  `IDC_SYMBOLS` (y = 167), to its right; `IDC_SYMBOLS` gets narrower to make room. Both labels must have room at
  this machine's scaling (the self-test's label-room check decides; if the long label does not fit, use "Say a
  re&peated symbol once" and say so). The dialog's size does not change.
- In the resource it follows `IDC_SYMBOLS`, so it is next in the Tab order. Alt+P must be free (the self-test's
  access-key check decides).
- `text_page.cpp`: read, apply and the "something changed" handler, exactly as `IDC_SYMBOLS` is handled.
- The self-test (`main_dialog.cpp`): add the control to the Tab-order and access-key lists, and add one check in
  the manner of the existing symbol-box check: a lexicon file with `"symbol_repeats": false` opens with the box
  unticked and Apply disabled; ticking it enables Apply; a save writes `true`.

- [ ] **Step 1:** the spec section and the order sentence.
- [ ] **Step 2: failing unit tests** (at least 40 rows): "this is **bold** text" → "this is *bold* text"; "***" →
  "*"; "a == b" → "a = b"; "a === b" → "a = b"; "### Title" → "# Title"; "a && b || c" → "a & b | c"; "// x" →
  "/ x"; "100%% sure" → "100% sure"; "~~gone~~" → "~gone~"; "__init__" → "_init_"; three of the same emoji → one,
  two different emoji stay; "C++ and i++" stays; "++i" → "+i"; "a ++ b" → "a + b"; "Wait... what?!" stays;
  "well--maybe" stays; "really??" stays; `""` and "((x))" stay; "!!!!!!" stays here and is "!!!" through
  `apply_text_rules`; "a * b" stays; "* * *" stays; a run carried over a cut ("ab**" then "**cd" with the state →
  "ab*" and "cd"); the switch off; an empty text; a text of 100,000 asterisks → one. Through `apply_text_rules`:
  "see https://example.com/a//b **now**" (the link rule first), "**Chapter IV**" (→ "*Chapter 4*" with the
  Roman numeral rule), a voice that is not English still collapses.
- [ ] **Step 3:** the rule, the switch, the lexicon key, the round-trip test.
- [ ] **Step 4:** the check box and the self-test check; `python build.py build` (zero warnings).
- [ ] **Step 5:** `python build.py test` three times: `ALL TESTS PASSED`; note the new tallies (unit cases and
  assertions on x64 and x86, the self-test's check count).
- [ ] **Step 6: README and HANDOFF.** README: the feature list of 1.6.0 gains the line; the Speech text tab
  section describes the box with the examples and the two exceptions; Limitations gains what the spec lists
  under "Not in it". HANDOFF: the opening paragraph, the State rows (Engine, Settings window, Unit tests, the
  self-test row) and checklist items after the Roman numeral ones: "this is **bold** text" is "this is asterisk
  bold asterisk text"; "C++" is still "C plus plus"; with the box unticked "**" is "asterisk asterisk" again.
- [ ] **Step 7: Commit** (two commits: code, documents).
