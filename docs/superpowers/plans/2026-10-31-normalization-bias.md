# Plan: 1.3 normalization bias

Spec: `docs/superpowers/specs/2026-10-25-piper-sapi5-voice-design.md` §3.4a, bullet "Normalization bias"
(user request 2026-10-31, design approved by the user the same day). Branch `v1.3-bias` from `master`
(= tag v1.2.0). Dictionary format: `data/bias/README.md`. Two tasks, then the release.

Global constraints (from the earlier plans): C++20, /W4 zero warnings on both architectures, static CRT, no
new dependencies (`vendor/json.hpp` is already in the tree and used by the lexicon), doctest TDD (failing test
first), standard Win32 controls only, screen-reader names and unique access keys verified by the settings
self-test, light mode unchanged for existing controls, the dark theme covers new controls by itself. Build and
test with `python build.py build` and `python build.py test`; never run `stage`/`installer`/`test --sapi` or start
the product exes with `--install-dir dist\stage` during a task (the product 1.2.0 is installed on this machine).

### Task 15: The six dictionaries (research, Sonnet; controller review)

Six Sonnet agents, one per bias, write `data/bias/<name>.json` and `docs/research/bias/<name>.md` following
`data/bias/README.md`. The controller runs `python tools/check_bias.py` (format, duplicates, sorting, casing
warnings), reads every warning and a sample of each file for junk, ambiguity and anything that looks like
instructions copied from a web page, fixes or removes entries, and commits the six files. Done when the
checker passes with every warning reviewed.

### Task 16: Bias in the engine, the lexicon and the settings page (Opus)

**Files:**
- Create: `src/common/bias.h`, `src/common/bias.cpp`, `tests/unit/test_bias.cpp`.
- Modify: `src/common/CMakeLists.txt` (add `bias.cpp`), `src/common/text_rules.h/.cpp` (`TextRules::bias`,
  `apply_text_rules` takes the dictionary), `src/common/lexicon.h/.cpp` (key `"bias"`), `src/common/paths.h/.cpp`
  (the bias file path under the install folder), `src/engine/speak.cpp` (load and cache the dictionary the
  lexicon names), `src/settings/resource.h` (`IDC_BIAS_LABEL 1258`, `IDC_BIAS 1259`), `src/settings/settings.rc`
  (Speech text page layout), `src/settings/text_page.h/.cpp` (the drop-down), `src/settings/main_dialog.cpp`
  (self-test), `build.py` (`cmd_stage` copies `data/bias/*.json` to `dist/stage/bias/`), `installer/PiperTTS.iss`
  (`[Files]`: `{#StageDir}\bias\*.json` → `{app}\bias`, `ignoreversion`; the uninstaller removes them with the
  folder), `tools/test_installer.ps1` (the file-by-file stage comparison already covers new files under the
  stage; add one check that `{app}\bias\common.json` exists after the install), `tests/CMakeLists.txt`
  (`test_bias.cpp` in the common list; the unit tests find `data/bias` the way they find `tests/data`),
  `tests/unit/test_lexicon.cpp`, `tests/unit/test_text_rules.cpp` (order with a bias).
- Not yours: `VERSION`, `README.md`, `HANDOFF.md`, the spec, the plans, `data/bias/*.json` (report any entry
  you believe is wrong instead of editing it), `theme.*`.

**Interfaces** (`src/common/bias.h`):

```cpp
#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace piper_sapi {

// Spec 3.4a normalization bias: one dictionary per bias, the file format of data/bias/README.md.
struct BiasTerm { std::wstring from; std::wstring to; bool exact_case = false; };   // exact_case: `from` has an uppercase letter
struct BiasUnit { std::wstring singular; std::wstring plural; };
enum class BiasPattern { MilitaryTime, MoneyMagnitudes };

struct BiasDictionary {
    std::wstring name;                            // "medical"
    std::wstring title;                           // "Medical"
    std::vector<BiasTerm> terms;                  // sorted longest `from` first, then ordinal
    std::map<std::wstring, BiasUnit> units;       // exact keys
    std::vector<BiasPattern> patterns;
    bool empty() const { return terms.empty() && units.empty() && patterns.empty(); }
};

// The seven fixed choices, in drop-down order: none, common, computers, medical, engineering, financial, military.
const std::vector<std::wstring>& bias_names();
const std::vector<std::wstring>& bias_titles();           // None, Common, Computers, Medical, Engineering, Financial, Military
std::wstring normalize_bias_name(std::wstring_view name); // lower-cased known name; anything else -> L"common"

// Parses the JSON (UTF-8, as in the file). False with `error` (which entry, what is wrong) on a malformed file;
// unknown fields are ignored; duplicate `from` entries: the first wins (reported in `error`? no: accepted, logged by
// the caller if it wants); a `to` that is empty is an error.
bool parse_bias(std::string_view json_utf8, BiasDictionary& out, std::string* error);
bool load_bias_file(const std::filesystem::path& file, BiasDictionary& out, std::string* error);

// Terms: whole-word matches (neighbours in the original text neither letters nor digits, the same test as
// apply_replacements), longest `from` first, each source span once, the output not searched again; an exact_case
// term compares ordinally, the others on CharUpperBuffW copies.
std::wstring apply_bias_terms(std::wstring_view text, const BiasDictionary& d);
// Units: an ASCII digit run with an optional decimal part, then optionally one space, then a unit key, followed by
// a non-letter/non-digit or the end: the number stays, the key becomes its words, singular when the number is
// exactly "1" (not "1.0"): "5mg" -> "5 milligrams", "1 mg" -> "1 milligram", "0.5mL" -> "0.5 millilitres",
// "16GB" -> "16 gigabytes"; "5mgx" and "mg" alone are untouched; keys are matched exactly (case-sensitive).
std::wstring apply_bias_units(std::wstring_view text, const BiasDictionary& d);
// Military: a standalone run of exactly four ASCII digits hhmm (hh 00-23, mm 00-59; neighbours neither letters,
// digits nor '.', ':' or ','), optionally followed by Z, hrs, hours or h (glued or after one space): hh then mm,
// "hundred" for mm == 00; each two-digit part: 00 -> "zero zero", 01..09 -> "zero one".."zero nine", else
// number_to_words; suffix Z -> " zulu", hrs/hours/h -> " hours". "0600" -> "zero six hundred", "1430" -> "fourteen
// thirty", "0605" -> "zero six zero five", "0015" -> "zero zero fifteen", "2359" -> "twenty three fifty nine",
// "0600Z" -> "zero six hundred zulu", "0600 hrs" -> "zero six hundred hours"; "2400", "1260", "600", "12345" and
// "06:00" are untouched.
std::wstring rewrite_military_time(std::wstring_view text);
// Financial: [currency sign] integer part of 1-3 digits [ "." decimals ] magnitude, where the sign is one of
// $ € £ ¥ (optional), the magnitude is K or k (thousand), M, m, MM or mm (million), B, b or bn (billion), T
// (trillion), the token stands alone (neighbours neither letters nor digits) and nothing but the magnitude follows
// the number: the number as words (1-3 digit integer part in full: "two hundred fifty", decimals " point " +
// digits one by one), then the magnitude, then the currency ("dollars", "euros", "pounds", "yen"; "dollar",
// "euro", "pound" for exactly 1 with no decimals): "250K" -> "two hundred fifty thousand", "1.5M" -> "one point
// five million", "$1.5M" -> "one point five million dollars", "£10k" -> "ten thousand pounds", "$3bn" -> "three
// billion dollars", "$1M" -> "one million dollars"; "$2.50", "4K TV"? -> "4K" IS rewritten ("four thousand"; the
// Financial bias is a choice), "1,250K" (four digits) and "M&A" are untouched.
std::wstring rewrite_money_magnitudes(std::wstring_view text);
// terms -> units -> patterns (in the dictionary's order of patterns).
std::wstring apply_bias(std::wstring_view text, const BiasDictionary& d);

} // namespace piper_sapi
```

Add to `text_rules.h`: `struct TextRules { ...; std::wstring bias = L"common"; }` and
`std::wstring apply_text_rules(std::wstring_view text, const TextRules& rules, bool english_voice, RunState* run =
nullptr, const BiasDictionary* bias = nullptr);` with the order links → symbols → repeated letters → replacements
→ bias (when `bias` is not null and not empty) → censor → long words → numbers. `number_to_words` and the digit
reader of `text_rules.cpp` are reused by the patterns (expose a small `hundreds_to_words(int)` for 100-999 if
`three_digit_words` does not read "250" as "two hundred fifty"; it reads "two fifty" by design, so the money
pattern needs its own full reading).

`lexicon.cpp`: `"bias"` written after `"long_word_limit"`; read leniently (missing, wrong type or unknown name →
`"common"`; names are normalised to lower case). Update the JSON example comment in `lexicon.h`.

`paths`: `std::filesystem::path bias_file(const std::filesystem::path& install_dir, std::wstring_view name)` →
`install_dir / L"bias" / (name + L".json")`. The engine already knows its install folder (how it finds the host:
look at `engine.cpp` / `host_client` / `paths`); use the same source. Dev builds: `build.py stage` copies the
files, so `dist\stage\bias\` exists for the dev registration; the unit tests load `data/bias/*.json` from the repo.

`speak.cpp`: a `BiasCache` next to the lexicon cache: `const BiasDictionary* current(name)` loads
`bias_file(install_dir, name)` on first use and re-reads it when the file's modification time changes; "none" →
nullptr; a missing or malformed file → nullptr with one `Logger` line per file state change. Pass the pointer into
`spoken_texts` / `apply_text_rules`.

**Settings page** (`settings.rc`, `IDD_PAGE_TEXT`): the Replacements list becomes 6,14,388,50 (four visible rows);
Add/Edit/Remove at y 68; the censor row at 92 (check box 92, edit 90, button 89); the links row at 112 (label 112,
combo 110); the new row: `LTEXT "Normalization &bias:", IDC_BIAS_LABEL, 6, 130, 70, 9` and `COMBOBOX IDC_BIAS, 78,
128, 100, 100, CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP`; the Numbers box stays at 144 and everything below it
stays where it is. Access keys on the page after this: R A E M W L I B N S T G H (B is new); main window X K O D Y.
The combo lists `bias_titles()` in order; `load` selects the lexicon's bias (unknown → Common), `read` writes
`bias_names()[sel]`, `CBN_SELCHANGE` marks the page changed. The MSAA name of the combo comes from the preceding
static ("Normalization bias:"), as for Web links. Dark theme: nothing to add (combo boxes are themed by
`theme::apply`).

**Self-test** (`main_dialog.cpp`): the Tab-order check includes `IDC_BIAS` after `IDC_LINKS`; a new check
`check_bias_box` after `check_filter_boxes`: the combo has seven items with the titles in order; its MSAA name is
"Normalization bias:"; its access key is unique on the page and in the main window; a lexicon with
`"bias": "medical"` selects Medical; selecting Military enables Apply and Apply writes `"bias": "military"`; a
lexicon without the key selects Common; `"bias": "nonsense"` selects Common.

**Installer and stage:** `build.py` `cmd_stage` copies `data/bias/*.json` (not the README) to `dist/stage/bias/`;
`installer/PiperTTS.iss` installs `{#StageDir}\bias\*.json` to `{app}\bias` (`Flags: ignoreversion`); the
uninstaller removes the files (the folder goes with `{app}`); `tools/test_installer.ps1` gets one `Check` that
`$app\bias\common.json` exists after the first install (the existing stage comparison covers the rest).

- [ ] **Step 1: Failing unit tests** (`tests/unit/test_bias.cpp`; both architectures)

```cpp
TEST_CASE("bias file parses: terms sorted longest first, case flag, units, patterns") {
    BiasDictionary d; std::string err;
    REQUIRE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[{"from":"IT","to":"I T"},{"from":"btw","to":"by the way"},{"from":"e.g.","to":"for example"}],"units":{"mg":["milligram","milligrams"]},"patterns":["military_time"]})", d, &err));
    CHECK(d.terms[0].from == L"e.g."); CHECK(d.terms[0].exact_case == false);
    CHECK(d.terms[1].from == L"btw"); CHECK(d.terms[2].from == L"IT"); CHECK(d.terms[2].exact_case);
    CHECK(d.units.at(L"mg").plural == L"milligrams"); REQUIRE(d.patterns.size() == 1); CHECK(d.patterns[0] == BiasPattern::MilitaryTime);
    CHECK_FALSE(parse_bias("{", d, &err)); CHECK_FALSE(err.empty());
    CHECK_FALSE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[{"from":"x","to":""}],"units":{},"patterns":[]})", d, &err));
}
TEST_CASE("bias terms: whole word, case rule, longest first, each span once") {
    BiasDictionary d; std::string err;
    REQUIRE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[{"from":"IT","to":"I T"},{"from":"btw","to":"by the way"},{"from":"e.g.","to":"for example"},{"from":"w/o","to":"without"},{"from":"SQL","to":"sequel"},{"from":"SQL Server","to":"sequel server"}],"units":{},"patterns":[]})", d, &err));
    CHECK(apply_bias_terms(L"IT is it", d) == L"I T is it");
    CHECK(apply_bias_terms(L"BTW btw Btw", d) == L"by the way by the way by the way");
    CHECK(apply_bias_terms(L"see e.g. this w/o that", d) == L"see for example this without that");
    CHECK(apply_bias_terms(L"SQL Server and SQL", d) == L"sequel server and sequel");
    CHECK(apply_bias_terms(L"ITEM bits SQLite", d) == L"ITEM bits SQLite");          // whole words only
}
TEST_CASE("bias units after numbers") {
    BiasDictionary d; std::string err;
    REQUIRE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[],"units":{"mg":["milligram","milligrams"],"mL":["millilitre","millilitres"],"GB":["gigabyte","gigabytes"]},"patterns":[]})", d, &err));
    CHECK(apply_bias_units(L"take 5mg now", d) == L"take 5 milligrams now");
    CHECK(apply_bias_units(L"1 mg", d) == L"1 milligram");
    CHECK(apply_bias_units(L"0.5mL and 16GB", d) == L"0.5 millilitres and 16 gigabytes");
    CHECK(apply_bias_units(L"5mgx mg 5 ML", d) == L"5mgx mg 5 ML");
}
TEST_CASE("military time") {
    CHECK(rewrite_military_time(L"meet at 0600") == L"meet at zero six hundred");
    CHECK(rewrite_military_time(L"1430") == L"fourteen thirty");
    CHECK(rewrite_military_time(L"0605") == L"zero six zero five");
    CHECK(rewrite_military_time(L"0015") == L"zero zero fifteen");
    CHECK(rewrite_military_time(L"2359") == L"twenty three fifty nine");
    CHECK(rewrite_military_time(L"0600Z") == L"zero six hundred zulu");
    CHECK(rewrite_military_time(L"0600 hrs") == L"zero six hundred hours");
    CHECK(rewrite_military_time(L"0600hrs, 0700 hours, 0800h") == L"zero six hundred hours, zero seven hundred hours, zero eight hundred hours");
    CHECK(rewrite_military_time(L"2400 1260 600 12345 06:00 1,430 3.1415") == L"2400 1260 600 12345 06:00 1,430 3.1415");
    CHECK(rewrite_military_time(L"in 2026") == L"in twenty twenty six");
}
TEST_CASE("money magnitudes") {
    CHECK(rewrite_money_magnitudes(L"raised 250K") == L"raised two hundred fifty thousand");
    CHECK(rewrite_money_magnitudes(L"1.5M users") == L"one point five million users");
    CHECK(rewrite_money_magnitudes(L"$1.5M") == L"one point five million dollars");
    CHECK(rewrite_money_magnitudes(L"£10k") == L"ten thousand pounds");
    CHECK(rewrite_money_magnitudes(L"$3bn and €2M and ¥500m") == L"three billion dollars and two million euros and five hundred million yen");
    CHECK(rewrite_money_magnitudes(L"$1M $1K $1T") == L"one million dollars one thousand dollars one trillion dollars");
    CHECK(rewrite_money_magnitudes(L"$2.50 1,250K M&A 5MB 10km") == L"$2.50 1,250K M&A 5MB 10km");
}
TEST_CASE("apply_text_rules: the bias runs after the user's replacements and before the swear filter") {
    BiasDictionary d; std::string err;
    REQUIRE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[{"from":"BP","to":"blood pressure"},{"from":"NVDA","to":"N V D A"}],"units":{"mg":["milligram","milligrams"]},"patterns":[]})", d, &err));
    TextRules rules; rules.replacements = {{L"NVDA", L"en vee dee ay", true}};
    CHECK(apply_text_rules(L"BP 120 and NVDA and 5mg", rules, true, nullptr, &d) == L"blood pressure one twenty and en vee dee ay and five milligrams");
    CHECK(apply_text_rules(L"BP 120", rules, true, nullptr, nullptr) == L"BP one twenty");
}
TEST_CASE("every shipped dictionary loads and is sane") {
    for (const auto& name : bias_names()) {
        if (name == L"none") continue;
        BiasDictionary d; std::string err;
        REQUIRE_MESSAGE(load_bias_file(repo_data_dir() / "bias" / (to_utf8(name) + ".json"), d, &err), err);
        CHECK(d.name == name); CHECK_FALSE(d.terms.empty());
        // no duplicate `from`, every `to` non-empty
    }
}
```
`test_lexicon.cpp`: `"bias": "medical"` round-trips; missing → "common"; `"Medical"` → "medical"; `"nonsense"` →
"common"; `custom_rules()` sets `bias = L"military"`.

- [ ] **Step 2: Implement** (bias → text_rules/lexicon → paths/engine → settings page → self-test → build.py/iss),
  running the unit tests after each part.

- [ ] **Step 3: Verify and commit**

`python build.py build` (zero warnings) and `python build.py test` (unit tests on both architectures, host test,
settings self-test dark and light). Commit as soon as green:
`Normalization bias: per-field dictionaries in the engine, the lexicon and the Speech text tab (terms, units, military time, money)`
with the trailer `Co-Authored-By: Claude Fable 5.1 <noreply@anthropic.com>`. Report:
`.superpowers/sdd/task-16-report.md` (status, commit, numbers, deviations, concerns, and any dictionary entry you
believe is wrong).

### Release 1.3.0 (controller)

Review (Opus) → fix round → `VERSION` 1.3.0, README (done in advance: "What's new in 1.3.0" and the Speech text
bullet), HANDOFF (state, checklist items 19-21: pick Computers and Speak "SQL and 16GB of RAM"; pick Medical and
Speak "BP 120 over 80, 5mg q4h"; pick Military and Speak "RTB at 0600"; back to Common), `build` + `test` → `stage`
+ `installer` → elevated `tools\test_installer.ps1 -Force` → final silent install → `test --sapi` → merge
`v1.3-bias` → `master`, tag `v1.3.0`.
