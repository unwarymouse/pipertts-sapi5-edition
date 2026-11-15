# Foreign scripts named once, and Setup leaving the bundled voice out (1.7) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** An English voice says "Japanese letters" once for a run of letters it cannot read, and Setup no
longer puts the bundled voice back for a user who removed it and has other voices.

**Architecture:** A new pure text rule, `name_foreign_scripts` (`src/common/foreign_scripts.*`), called from
`apply_text_rules` after the replacements and before the Roman numerals, with a script table in the source.
The engine gets a second fallback voice (`first_voice_id`, `paths.*`). Setup gets a `Check:` function on the
three bundled-voice lines.

**Tech Stack:** C++20 (MSVC, static CRT), doctest, Inno Setup 6 Pascal script, PowerShell (installer test).

## Global Constraints

- Spec: `docs/superpowers/specs/2026-10-25-piper-sapi5-voice-design.md` §3.4e and §3.6.
- `VERSION` becomes 1.7.0; `piper.dll` and the eSpeak NG data are not rebuilt.
- English voices only; `TextRules::foreign_scripts`, on when `"foreign_scripts"` is absent from
  `lexicon.json`; no control in the settings window, which writes back what it read.
- No build warnings; `python build.py test` must end with `ALL TESTS PASSED`.
- Never run `python build.py installer` before `VERSION` is raised (it would overwrite the released 1.6.0
  package), and nothing is installed without the user's word (HANDOFF.md, Releasing).

---

### Task 1: The rule `name_foreign_scripts`

**Files:**
- Create: `src/common/foreign_scripts.h`, `src/common/foreign_scripts.cpp`, `tests/unit/test_foreign_scripts.cpp`
- Modify: `src/common/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces: `std::wstring name_foreign_scripts(std::wstring_view text);` in namespace `piper_sapi`.

The script table (name; ranges; what a single letter becomes), from the measurement of 2026-11-15:

| Name | Ranges | Single letter |
|---|---|---|
| Japanese (kana) | 3040-30FF, 31F0-31FF, FF66-FF9F, 1B000-1B16F | "Japanese letter" |
| Chinese (Han, bopomofo) | 3005-3007, 3100-312F, 31A0-31BF, 3400-4DBF, 4E00-9FFF, F900-FAFF, 20000-3FFFF | "Chinese letter" |
| Thai | 0E00-0E7F | named |
| Lao | 0E80-0EFF | named |
| Tibetan | 0F00-0FFF | named |
| Burmese | 1000-109F | named |
| Khmer | 1780-17FF | named |
| Ethiopic | 1200-139F | named |
| Syriac | 0700-074F | named |
| Thaana | 0780-07BF | named |
| Odia | 0B00-0B7F | named |
| Telugu | 0C00-0C7F | named |
| Mongolian | 1800-18AF | named |
| Hebrew | 0590-05FF, FB1D-FB4F | stays |
| Arabic | 0600-06FF, 0750-077F, FB50-FDFF, FE70-FEFF | stays |
| Cyrillic | 0400-052F | stays |
| Greek | 0370-03FF, 1F00-1FFF | stays |

Kana and Chinese are one group: a run with a kana is "Japanese", else "Chinese". A run of a "stays" script
in which no two letters stand next to each other ("α + β") stays as written. Roman numeral characters
U+2160-U+217F end a run and become their value in digits.

- [ ] Step 1: write `tests/unit/test_foreign_scripts.cpp` (table of rows, spec §3.4e Tests) and add it to
  `tests/CMakeLists.txt`; add `foreign_scripts.cpp` to `src/common/CMakeLists.txt` with a stub that returns
  the text; build, run: the rows fail.
- [ ] Step 2: implement the rule; build, run: the rows pass.
- [ ] Step 3: commit.

### Task 2: The switch and the chain

**Files:**
- Modify: `src/common/text_rules.h`, `src/common/text_rules.cpp`, `src/common/lexicon.h`,
  `src/common/lexicon.cpp`, `src/settings/text_page.cpp`, `src/settings/main_dialog.cpp` (the self-test's
  `check_roman_switch_kept` also sets and checks `foreign_scripts`), `tests/unit/test_foreign_scripts.cpp`,
  `tests/unit/test_lexicon.cpp`

- [ ] Step 1: tests: the report's file name through `apply_text_rules`, the switch off, a voice that is not
  English, a replacement first, the lexicon key (round trip, absent, wrong types). They fail.
- [ ] Step 2: `TextRules::foreign_scripts = true`; the call in `apply_text_rules` after `apply_replacements`;
  `"foreign_scripts"` read and written right after `"roman_numerals"`; `TextPage` keeps the saved value.
- [ ] Step 3: `python build.py build` and `python build.py test`; commit.

### Task 3: The engine's second fallback voice

**Files:**
- Modify: `src/common/paths.h`, `src/common/paths.cpp`, `src/engine/speak.cpp`, `tests/unit/test_paths.cpp`

**Interfaces:**
- Produces: `std::wstring first_voice_id(const std::wstring& voices_dir);` the name without `.onnx` of the
  first `*.onnx` file by ordinal, case-insensitive order; empty when there is none.

- [ ] Step 1: unit test with a temporary folder (none, one, several in mixed case, a folder named `x.onnx`).
- [ ] Step 2: implement; in `SpeakSession::prepare`, when the default voice's `.onnx` is missing, take
  `first_voice_id` and log it.
- [ ] Step 3: build, test, commit.

### Task 4: Setup leaves the bundled voice out

**Files:**
- Modify: `installer/PiperTTS.iss` (`Check: InstallBundledVoice` on the three lines, the function in
  `[Code]`), `tools/test_installer.ps1` (what to expect is worked out before each install; step 5 puts the
  user's voice there before the install and checks that the bundled voice is left out)

- [ ] Step 1: the script and the test; `ISCC` compiles (at `python build.py installer`, after `VERSION` is 1.7.0).
- [ ] Step 2: commit. The test itself runs at the release gate (it installs and uninstalls the product).

### Task 5: Version, documents, release gate

- [ ] `VERSION` 1.7.0; README, the research note `docs/research/scripts/2026-11-15-foreign-scripts.md`,
  HANDOFF.md (state, checklist items 41 on, known gaps).
- [ ] `python build.py build`, `test` (three runs), `stage`, `installer`.
- [ ] Releasing steps 2 to 7 of HANDOFF.md, after asking the user.
