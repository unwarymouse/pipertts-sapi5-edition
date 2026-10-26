# Plan: 1.2 speech text filters (repeated letters, long words)

Spec: `docs/superpowers/specs/2026-10-25-piper-sapi5-voice-design.md` §3.4a, bullets "Repeated letters" and
"Long words" (user request 2026-10-26, design approved by the user the same evening). Branch `v1.2-filters`
from `master` (= tag v1.1.0). One task, then the release.

Global constraints (from the 1.0 and 1.1 plans): C++20, /W4 zero warnings on both architectures, static CRT,
no new dependencies, doctest TDD (failing test first), standard Win32 controls only, screen-reader names and
unique access keys verified by the settings self-test, light mode unchanged, the dark theme covers new
controls by itself (`theme::apply` walks every child). Build and test with `python build.py build` and
`python build.py test` from the repository root; never run `stage`/`installer`/`test --sapi` or start the
product exes with `--install-dir dist\stage` during the task (the product 1.1.0 is installed on this machine).

### Task 14: Repeated letters and long words (speech text rules, lexicon, settings page)

**Files:**
- Modify: `src/common/text_rules.h`, `src/common/text_rules.cpp` (two rules, the carried state, the order in
  `apply_text_rules`), `src/common/speak_plan.h`, `src/common/speak_plan.cpp` (`spoken_texts` carries the new
  state), `src/engine/speak.cpp` (comment only, if the call does not change), `src/common/lexicon.h`,
  `src/common/lexicon.cpp` (three keys), `src/settings/resource.h` (`IDC_LETTERS 1252`, `IDC_LONG_WORDS 1253`,
  `IDC_LONG_WORD_LABEL 1254`, `IDC_LONG_WORD_LIMIT 1255`, `IDC_LONG_WORD_SPIN 1256`, `IDC_LONG_WORD_UNIT 1257`),
  `src/settings/settings.rc` (Speech text page layout), `src/settings/text_page.cpp` and `text_page.h`
  (load/read/changed/apply, enable state of the number box), `src/settings/main_dialog.cpp` (self-test: Tab
  order and a new check), `tests/unit/test_text_rules.cpp`, `tests/unit/test_speak_plan.cpp`,
  `tests/unit/test_lexicon.cpp`.
- Not yours: `VERSION`, `README.md`, `HANDOFF.md`, the spec, this plan, `theme.*`.

**Interfaces** (`src/common/text_rules.h`; keep the existing comments' style and update them):

```cpp
struct TextRules {
    // ... as today ...
    bool symbols = true;               // trim_symbol_runs (1.1)
    bool repeated_letters = true;      // trim_letter_runs (1.2)
    bool long_words = true;            // skip_long_words (1.2)
    unsigned long_word_limit = 20;     // 10..100 (lexicon.cpp clamps on read; TextPage clamps on apply)
    bool operator==(const TextRules&) const = default;
};

// What a piece cut hard from the same text continues (spoken_texts passes it from piece to piece):
struct RunState {
    size_t symbols = 0;     // length of the symbol run the text goes on with / ends in
    char32_t letter = 0;    // the letter (case-folded) of the letter run the text goes on with / ends in, 0 = none
    size_t letters = 0;     // its length
    size_t word = 0;        // characters of the word the text goes on with / ends in (0 = none)
};

std::wstring trim_symbol_runs(std::wstring_view text, size_t keep = 3, RunState* run = nullptr);   // was size_t* run
// Spec §3.4a repeated letters: a run of more than `keep` of the same letter (case-insensitive: compare the
// first code point of each character after CharUpperW / simple folding; each character with its extenders as in
// trim_symbol_runs) keeps its first `keep` characters: "wwww" -> "www", "soooooo" -> "sooo", "AAAAAaaaa" -> "AAA".
// Digits, symbols and whitespace end a run and are never cut here.
std::wstring trim_letter_runs(std::wstring_view text, size_t keep = 3, RunState* run = nullptr);
// Spec §3.4a long words: a maximal run of letters and digits (characters as above) longer than `limit` is removed
// with one adjacent whitespace character (the one before it, else the one after; the same rule as Skip links).
std::wstring skip_long_words(std::wstring_view text, size_t limit, RunState* run = nullptr);
// links -> symbols -> repeated letters -> replacements -> censor -> long words -> numbers (each shortening rule only
// when its flag is on; censor only when rules.censor_enabled; numbers only when english_voice && rules.numbers).
std::wstring apply_text_rules(std::wstring_view text, const TextRules& rules, bool english_voice, RunState* run = nullptr);
```

`speak_plan.h`: `spoken_texts` keeps a `RunState` instead of a `size_t` between contiguous pieces (same
`continues()` rule; a Silence and every Speak start from a fresh state). Share the character walker (code point +
extenders, letter/digit/symbol classes) between the three rules inside `text_rules.cpp` (one `character_at` /
class function used by all; no second copy of the Unicode tables).

`lexicon.cpp`: `"repeated_letters"` (bool, default true), `"long_words"` (bool, default true),
`"long_word_limit"` (integer, default 20, clamped to 10..100; wrong type → 20), written after `"symbols"`; a 1.1
file without them reads as on / on / 20. Update the JSON example comment in `lexicon.h`.

**Settings page** (`settings.rc`, `IDD_PAGE_TEXT`, 400×205 DLU; today the Replacements list is 6,14,388,90 and
the rows below start at 108). New layout: list 6,14,388,64; Add/Edit/Remove at y 82; the censor row at 106
(check box 106, edit 104, button 103); the links row at 126 (label 126, combo 124); the Numbers box at
6,144,388,20; Symbols at 6,167,388,10; then:

```
AUTOCHECKBOX "Shorten runs of the same letter to &three", IDC_LETTERS, 6, 180, 388, 10
AUTOCHECKBOX "Skip lon&g words", IDC_LONG_WORDS, 6, 193, 66, 10
LTEXT "longer t&han:", IDC_LONG_WORD_LABEL, 76, 193, 46, 9
EDITTEXT IDC_LONG_WORD_LIMIT, 124, 191, 30, 13, ES_NUMBER | ES_RIGHT
CONTROL "", IDC_LONG_WORD_SPIN, UPDOWN_CLASS, UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_ALIGNRIGHT | UDS_NOTHOUSANDS, 154, 191, 10, 13
LTEXT "characters", IDC_LONG_WORD_UNIT, 160, 193, 60, 9
```

Access keys on the page after this: R A E M W L I N S T G H (T = same letter, G = Skip long words, H = the
label, which moves the focus to the number box); the main window's X K O D Y stay unique. The number box and
its spin are enabled only while "Skip long words" is ticked (like the Advanced sliders on the Voice page). The
spin's range is 10..100 (`UDM_SETRANGE32`), the buddy shows the lexicon value; on apply the typed value is
clamped to 10..100 and the box shows the clamped value. Screen-reader names: the check boxes by their text; the
number box must be named "longer than:" by the preceding static (verify in the self-test with the MSAA name as
the other checks do; if the heuristic names it wrongly, set the name explicitly with the `IAccPropServices`
helper the pages already use for their names). Light mode: the new rows look like the Numbers row; dark mode
needs no code (check boxes and spin buttons are painted by the theme module; confirm the spin is painted by
sampling it in `check_dark_painting` if cheap).

`text_page.cpp`: `load` sets the three controls from the lexicon, `read` reads them (the limit clamped), the
page is "changed" when any differs from the saved values (the defaulted `TextRules::operator==` covers it),
`BN_CLICKED` on the two boxes and `EN_CHANGE` on the limit mark the page changed; the enable state follows the
Skip long words box.

Self-test (`main_dialog.cpp`): the Tab-order check includes `IDC_LETTERS`, `IDC_LONG_WORDS`,
`IDC_LONG_WORD_LIMIT` (the label and unit are not tab stops); a new check `check_filter_boxes` after
`check_symbols_box`: a lexicon with `"repeated_letters": false, "long_words": false, "long_word_limit": 35`
shows both boxes unticked, the number box disabled and showing 35; the MSAA names of the three controls and
their access keys unique on the page and in the main window; ticking Skip long words enables the number box and
enables Apply; typing 500 and applying writes `"long_word_limit": 100` and shows 100; a lexicon without the keys
shows both ticked and 20.

- [ ] **Step 1: Failing unit tests**

`tests/unit/test_text_rules.cpp`:
```cpp
TEST_CASE("runs of the same letter longer than three are cut to three") {
    CHECK(trim_letter_runs(L"wwww") == L"www");
    CHECK(trim_letter_runs(L"aaaaaaaaaaaaaaaaaaaaaaaaa") == L"aaa");
    CHECK(trim_letter_runs(L"soooooo good") == L"sooo good");
    CHECK(trim_letter_runs(L"Hellooooo!!!!!") == L"Hellooo!!!!!");      // symbols are the other rule's
    CHECK(trim_letter_runs(L"AAAAAaaaa") == L"AAA");                     // case-insensitive, first three kept as written
    CHECK(trim_letter_runs(L"Schifffahrt") == L"Schifffahrt");          // three is fine
    CHECK(trim_letter_runs(L"1111111") == L"1111111");                  // digits keep their place value
    CHECK(trim_letter_runs(L"ééééé") == L"ééé");   // precomposed
    CHECK(trim_letter_runs(L"ééééé") == L"ééé");   // a letter with its mark is one character
    CHECK(trim_letter_runs(L"aaaa bbbb") == L"aaa bbb");
    CHECK(trim_letter_runs(L"").empty());
    RunState run; run.letter = U'a'; run.letters = 3;
    CHECK(trim_letter_runs(L"aab", 3, &run) == L"b");                   // continues the run: both a's are the 4th and 5th
    CHECK(run.letter == U'b'); CHECK(run.letters == 1);
    RunState end; CHECK(trim_letter_runs(L"xyzzzz", 3, &end) == L"xyzzz"); CHECK(end.letter == U'z'); CHECK(end.letters == 4);
}
TEST_CASE("words longer than the limit are skipped with one adjacent space") {
    CHECK(skip_long_words(L"my key is laksjdhasd090a980sadasda ok", 20) == L"my key is ok");
    CHECK(skip_long_words(L"laksjdhasd090a980sadasda", 20).empty());
    CHECK(skip_long_words(L"see laksjdhasd090a980sadasda.", 20) == L"see.");
    CHECK(skip_long_words(L"antidisestablishmentarianism is long", 20) == L"is long");
    CHECK(skip_long_words(L"antidisestablishmentarianism is long", 30) == L"antidisestablishmentarianism is long");
    CHECK(skip_long_words(L"abcdefghijklmnopqrst", 20) == L"abcdefghijklmnopqrst");       // exactly the limit stays
    CHECK(skip_long_words(L"abcdefghijklmnopqrstu", 20).empty());                          // one more goes
    CHECK(skip_long_words(L"a-b-c-d-e-f-g-h-i-j-k-l-m-n-o-p-q-r-s-t-u-v", 20) == L"a-b-c-d-e-f-g-h-i-j-k-l-m-n-o-p-q-r-s-t-u-v");   // hyphens split words
    CHECK(skip_long_words(L"1234567890123456789012345", 20).empty());                      // digits count
    const std::wstring ten(L"éééééééééé");   // ten characters of two code units each
    CHECK(skip_long_words(ten, 10) == ten);                                                   // extenders count once: ten stays
    CHECK(skip_long_words(ten + L"é", 10).empty());                                     // eleven goes
    RunState run; run.word = 200;
    CHECK(skip_long_words(L"abc def", 20, &run) == L"def"); CHECK(run.word == 3);
}
TEST_CASE("apply_text_rules: the 1.2 rules in order, their flags and defaults") {
    TextRules rules;                                                       // defaults: both on, limit 20
    CHECK(apply_text_rules(L"Hellooooo!!!!!! my key is laksjdhasd090a980sadasda ok", rules, true) == L"Hellooo!!! my key is ok");
    rules.replacements = {{L"antidisestablishmentarianism", L"the long word", true}};
    CHECK(apply_text_rules(L"antidisestablishmentarianism", rules, true) == L"the long word");   // replacements run first
    rules.repeated_letters = false; rules.long_words = false;
    CHECK(apply_text_rules(L"wwww laksjdhasd090a980sadasda", rules, true) == L"wwww laksjdhasd090a980sadasda");
    rules.long_words = true; rules.long_word_limit = 10;
    CHECK(apply_text_rules(L"extraordinary things", rules, true) == L"things");
}
```
`tests/unit/test_speak_plan.cpp` (next to the symbol-run carry test): through `build_steps(plan, 200)` and
`spoken_texts`, 300 `a`s give `aaa` once over all pieces; "ok " + 250 `x`s + " done" gives "ok done" (the token is
skipped in both of its pieces); "ok " + 300 `a`s with repeated letters off and long words on gives "ok" (a 300-letter
word is skipped); a Silence between two runs resets the state.

`tests/unit/test_lexicon.cpp`: `custom_rules()` sets `repeated_letters = false`, `long_words = false`,
`long_word_limit = 35`; round trip; the keys are written right after `"symbols"`; a 1.1-style file without them
reads true / true / 20; `"long_word_limit": 5` reads 10, `1000` reads 100, `"20"` (a string) reads 20.

- [ ] **Step 2: Implement** (text_rules → speak_plan → lexicon → settings page → self-test), running the unit tests
  after each part.

- [ ] **Step 3: Verify and commit**

`python build.py build` (zero warnings) and `python build.py test` (unit tests on both architectures, host test,
settings self-test dark and light). Commit as soon as green:
`Speech text: shorten runs of the same letter, skip words longer than a limit (rules, lexicon, settings page)`
with the trailer `Co-Authored-By: Claude Fable 5.1 <noreply@anthropic.com>`. Report:
`.superpowers/sdd/task-14-report.md` (status, commit, unit/host/self-test numbers, deviations, concerns).

### Release 1.2.0 (controller)

Review (Opus) → fix round → `VERSION` 1.2.0, README ("What's new in 1.2.0", the Speech text tab bullets, the
troubleshooting line), HANDOFF (state, checklist items 16-17: Speak "Hellooooooo wwwwwww" → "Hellooo www";
"my key is laksjdhasd090a980sadasda ok" → "my key is ok"; limit 10 → "extraordinary things" → "things"),
`build` + `test` → `stage` + `installer` → elevated `tools\test_installer.ps1 -Force` → final silent install →
`test --sapi` → merge `v1.2-filters` → `master`, tag `v1.2.0`.
