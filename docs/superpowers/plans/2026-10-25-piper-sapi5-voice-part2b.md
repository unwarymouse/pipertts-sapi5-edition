# Piper TTS SAPI 5 Voice Implementation Plan (part 2b: speech text rules and volume boost)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Read part 1 (`2026-10-25-piper-sapi5-voice.md`) for the goal, global constraints and file map; everything there applies here.

Added 2026-10-25 at the user's request (spec §3.4a). Runs after Task 6's fix round because it touches `speak.cpp`, before Task 7 (the settings window edits what this task reads).

---

### Task 11: Speech text rules (replacements, swear filter, web links, numbers) and volume boost

**Files:**
- Create: `src/common/text_rules.h`, `src/common/text_rules.cpp`, `src/common/lexicon.h`, `src/common/lexicon.cpp`, `tests/unit/test_text_rules.cpp`, `tests/unit/test_lexicon.cpp`
- Modify: `src/common/settings.h`, `src/common/settings.cpp` (`volume_boost`), `src/common/resample.h`, `src/common/resample.cpp` (`apply_gain_limited`), `src/engine/engine.h` (a `LexiconCache` member beside `client_`), `src/engine/speak.cpp` (rules per piece, boost gain), `tests/unit/test_settings.cpp`, `tests/unit/test_resample.cpp`, `tests/sapi_smoke/sapi_smoke.cpp` (boost and replacement checks), `src/common/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `text_weight` (Task 3), `UserSettings` (Task 2), `VoiceConfig::language_family`, the engine's `SpeakSession` (Task 6), nlohmann/json, `local_app_data_dir`/`ensure_directory`.
- Produces:

`src/common/text_rules.h`:
```cpp
#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace piper_sapi {

enum class LinkMode { Site, Link, Skip, Full };
struct Replacement { std::wstring from; std::wstring to; bool whole_word = true; bool operator==(const Replacement&) const = default; };

struct TextRules {
    std::vector<Replacement> replacements;
    bool censor_enabled = true;
    std::wstring censor_replacement = L"bleep";
    std::vector<std::wstring> censor_words;     // empty = use default_censor_words()
    LinkMode links = LinkMode::Site;
    bool numbers = true;
    bool operator==(const TextRules&) const = default;
};

const std::vector<std::wstring>& default_censor_words();   // common English swear words and slurs, lower case

std::wstring number_to_words(int value);                 // -99..99: "zero", "seventeen", "ninety nine", "minus five"
std::wstring speak_digits(std::wstring_view digits);     // "4435" -> "four four three five" ("0" -> "zero")
std::wstring three_digit_words(std::wstring_view d3);     // "934" -> "nine thirty four", "105" -> "one oh five", "900" -> "nine hundred", "110" -> "one ten"
// Spec §3.4a number rule on standalone digit runs (optional leading '-', thousands separators ',', decimal '.').
std::wstring rewrite_numbers(std::wstring_view text);
std::wstring rewrite_links(std::wstring_view text, LinkMode mode);   // http(s)://, www., name.tld/path, e-mail
std::wstring apply_replacements(std::wstring_view text, const std::vector<Replacement>& rules);  // longest `from` first, case-insensitive
std::wstring apply_censor(std::wstring_view text, const std::vector<std::wstring>& words, std::wstring_view replacement);  // whole word, case-insensitive
// links -> replacements -> censor -> numbers (numbers only when english_voice && rules.numbers; censor only when rules.censor_enabled)
std::wstring apply_text_rules(std::wstring_view text, const TextRules& rules, bool english_voice);

} // namespace piper_sapi
```

`src/common/lexicon.h`:
```cpp
#pragma once
#include <string>
#include "text_rules.h"

namespace piper_sapi {
std::wstring lexicon_path();                                                        // %LOCALAPPDATA%\Piper TTS\lexicon.json
// Missing file -> defaults and true; malformed -> defaults, false and an error line; unknown keys ignored.
bool load_lexicon(const std::wstring& path, TextRules& out, std::string& error);
bool save_lexicon(const std::wstring& path, const TextRules& rules, std::string& error);   // creates folders; writes .tmp then MoveFileEx-replaces
// Re-reads the file when its last-write time changes (one GetFileAttributesEx per call); one per engine instance.
class LexiconCache {
public:
    explicit LexiconCache(std::wstring path = lexicon_path());
    const TextRules& current();
private:
    std::wstring path_; TextRules rules_; unsigned long long last_write_ = 0; bool loaded_ = false;
};
}
```
JSON layout (spec §3.4a): `version` (1), `replacements[] {from, to, whole_word}`, `censor {enabled, replacement, words[]}`, `links` ("site"|"link"|"skip"|"full"), `numbers` (bool). `save_lexicon` writes the default censor list explicitly when `censor_words` is empty, so the user sees and can edit it; `load_lexicon` leaves `censor_words` empty when the file's list equals the default (so a later default-list update reaches users who never edited it).

Settings: `UserSettings::volume_boost` (int percent, default 100, clamped 0..200 on load; REG_DWORD `VolumeBoost`). Resampler: `void apply_gain_limited(std::vector<int16_t>& pcm, float gain)`: scale in float (full-scale units), then a soft knee: `|y| <= 0.8` unchanged, above it `0.8 + 0.2 * tanh((|y| - 0.8) / 0.2)`, so output never exceeds 1.0 and gains up to about 1.25 on normal speech stay transparent.

- [ ] **Step 1: Write the failing unit tests**

`tests/unit/test_text_rules.cpp` (the spec's examples are the oracle):
```cpp
#include <doctest.h>
#include "text_rules.h"
using namespace piper_sapi;

TEST_CASE("number words 0..99 and negatives") {
    CHECK(number_to_words(0) == L"zero"); CHECK(number_to_words(7) == L"seven"); CHECK(number_to_words(13) == L"thirteen");
    CHECK(number_to_words(20) == L"twenty"); CHECK(number_to_words(99) == L"ninety nine"); CHECK(number_to_words(-5) == L"minus five");
    CHECK(number_to_words(-99) == L"minus ninety nine");
}
TEST_CASE("digits and three-digit splits") {
    CHECK(speak_digits(L"4435") == L"four four three five"); CHECK(speak_digits(L"0") == L"zero");
    CHECK(three_digit_words(L"934") == L"nine thirty four"); CHECK(three_digit_words(L"105") == L"one oh five");
    CHECK(three_digit_words(L"900") == L"nine hundred"); CHECK(three_digit_words(L"110") == L"one ten");
}
TEST_CASE("rewrite_numbers follows the spec") {
    CHECK(rewrite_numbers(L"I have 99 problems") == L"I have ninety nine problems");
    CHECK(rewrite_numbers(L"Room 934 please") == L"Room nine thirty four please");
    CHECK(rewrite_numbers(L"Code 4435.") == L"Code four four three five.");
    CHECK(rewrite_numbers(L"Only 1,000 left") == L"Only one zero zero zero left");
    CHECK(rewrite_numbers(L"Pi is 3.14") == L"Pi is three point one four");
    CHECK(rewrite_numbers(L"It was -5 degrees") == L"It was minus five degrees");
    CHECK(rewrite_numbers(L"well-known x86 MP3 at 10:30 on 1st") == L"well-known x86 MP3 at 10:30 on 1st");   // untouched
    CHECK(rewrite_numbers(L"Call 555-1234") == L"Call five five five-one two three four");
    CHECK(rewrite_numbers(L"").empty());
}
TEST_CASE("links") {
    CHECK(rewrite_links(L"See https://github.com/OHF-Voice/piper1-gpl now", LinkMode::Site) == L"See link to github dot com now");
    CHECK(rewrite_links(L"go to www.example.co.uk/x?y=1", LinkMode::Site) == L"go to link to example dot co dot uk");
    CHECK(rewrite_links(L"mail me at bob@example.org today", LinkMode::Site) == L"mail me at link to example dot org today");
    CHECK(rewrite_links(L"See https://a.b/c", LinkMode::Link) == L"See link");
    CHECK(rewrite_links(L"See https://a.b/c now", LinkMode::Skip) == L"See now");
    CHECK(rewrite_links(L"See https://a.b/c", LinkMode::Full) == L"See https://a.b/c");
    CHECK(rewrite_links(L"The end.", LinkMode::Site) == L"The end.");          // a sentence-final dot is not a domain
    CHECK(rewrite_links(L"version 1.2 ok", LinkMode::Site) == L"version 1.2 ok");
    CHECK(rewrite_links(L"(see example.com).", LinkMode::Site) == L"(see link to example dot com).");
}
TEST_CASE("replacements: whole word, case-insensitive, phrases, longest first") {
    std::vector<Replacement> r = {{L"NVDA", L"N V D A", true}, {L"gif", L"jif", true}, {L"sapi 5", L"sappy five", true}, {L"tts", L"text to speech", false}};
    CHECK(apply_replacements(L"nvda reads a GIF with SAPI 5 TTS.", r) == L"N V D A reads a jif with sappy five text to speech.");
    CHECK(apply_replacements(L"gifts", r) == L"gifts");                              // whole word
    CHECK(apply_replacements(L"ttsx", r) == L"text to speechx");                     // substring rule
    CHECK(apply_replacements(L"plain", {}) == L"plain");
}
TEST_CASE("censor") {
    CHECK(apply_censor(L"What the Fuck, really?", {L"fuck"}, L"bleep") == L"What the bleep, really?");
    CHECK(apply_censor(L"Fucking hell", {L"fuck"}, L"bleep") == L"Fucking hell");    // whole word only; "fucking" is its own entry in the default list
    CHECK(apply_censor(L"shitake mushrooms", {L"shit"}, L"bleep") == L"shitake mushrooms");
    CHECK_FALSE(default_censor_words().empty());
    CHECK(apply_censor(L"oh shit", default_censor_words(), L"bleep") == L"oh bleep");
}
TEST_CASE("apply_text_rules order and the English gate") {
    TextRules rules; rules.replacements = {{L"ninety nine", L"many", true}};
    CHECK(apply_text_rules(L"Visit https://x.y and count 99", rules, true) == L"Visit link to x dot y and count ninety nine");   // numbers run after replacements
    CHECK(apply_text_rules(L"count 99", rules, false) == L"count 99");                                                           // non-English voice: numbers untouched
    rules.numbers = false; CHECK(apply_text_rules(L"count 4435", rules, true) == L"count 4435");
    rules.censor_enabled = false; CHECK(apply_text_rules(L"oh shit", rules, true) == L"oh shit");
}
```
`tests/unit/test_lexicon.cpp`: round trip of a `TextRules` with two replacements, censor off with a custom two-word list, `LinkMode::Skip`, `numbers = false` through `save_lexicon`/`load_lexicon` in `%TEMP%\piper_sapi_tests\lexicon.json` (`==`); default rules saved then loaded compare equal to `TextRules{}` (the default list round-trips to an empty `censor_words`); missing file → defaults + true; a file holding `{` → false, non-empty error, defaults; `LexiconCache` returns the saved rules, then after a `save_lexicon` with a change (and a 20 ms sleep so the mtime differs) returns the new rules.

`tests/unit/test_settings.cpp`: `volume_boost` round trip (150) and clamp (999 → 200; default 100). `tests/unit/test_resample.cpp`: `apply_gain_limited` leaves {1000, -1000} unchanged at gain 1; gain 2 on 20000 gives a value > 26214 (0.8 full scale) and ≤ 32767; gain 4 on 30000 ≤ 32767; monotonic: gain 2 on 20000 < gain 2 on 25000; gain 0 gives 0.

- [ ] **Step 2: Build to see them fail, then implement `text_rules.cpp`, `lexicon.cpp`, the settings and resample additions**

Number scanning: a candidate is a maximal run of `-?\d{1,3}(,\d{3})+(\.\d+)?` or `-?\d+(\.\d+)?` whose neighbours are not letters, digits, `:` or `/` (so `10:30`, `1/2`, `x86`, `MP3`, `1st` stay); the leading `-` counts as a minus only when preceded by start of text, whitespace or `(`. Strip the thousands separators; integer part: 1–2 digits → `number_to_words`, exactly 3 → `three_digit_words`, 4 or more → `speak_digits`; decimal part → `" point "` + `speak_digits`. `555-1234`: two runs separated by a `-` preceded by a digit, each rewritten on its own, the hyphen kept.
Links: a hand-written scanner (no regex library) for `https?://\S+`, `www\.\S+`, `[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}`, and bare `label(.label)+` where the last label is 2–6 letters and at least one label contains a letter (so `1.2` and `The end.` are not links); trailing `.,;:!?)` punctuation stays outside the link. Site name: the last two labels, or the last three when the second-last is one of {co, com, org, net, ac, gov, edu} and there are three or more labels (`example.co.uk`); joined with `" dot "`; `Site` output is `"link to " + site`, `Link` is `"link"`, `Skip` removes the link and one adjacent space.
Replacements/censor: case-insensitive comparison on `CharUpperBuffW` copies; word boundaries = neither neighbour is a letter or digit; replacements sorted longest `from` first; one left-to-right pass, non-overlapping; the censor runs the same engine with every word as a whole-word rule.

- [ ] **Step 3: Wire the engine**

`CPiperEngine` gets a `LexiconCache lexicon_;` member (used only by Speak, like `client_`). In `speak.cpp`: read `settings.volume_boost`; `english = config_.language_family == "en"` (fallback: `voice_id_` starts with `L"en_"`); the text sent for a piece becomes `to_utf8(apply_text_rules(piece.text, engine_.lexicon().current(), english))`. A piece whose rewritten text is whitespace-only is not sent: no audio, no sentence pause, no sentence event, but its bookmarks still fire at the current offset. Gain per slice becomes `(site_volume/100) × (fragment volume/100) × (boost/100)` through `apply_gain_limited` (replace `apply_gain` there). With `debug` logging on, log the rewritten text once per piece when it differs from the original.

- [ ] **Step 4: Smoke additions (`part2`, before the abort section)**

Save the user's current `VolumeBoost` value (or note its absence) and the lexicon file (copy to `.bak` when present); then: `VolumeBoost=200` → speak the sample to a WAV: RMS ≥ 1.3 × the RMS of the same text at `VolumeBoost=100`; `VolumeBoost=0` → RMS < 30; restore. Save a lexicon with the replacement `{"from":"zebra","to":"elephant walrus hippopotamus rhinoceros","whole_word":true}`, speak `"A zebra."` → duration ≥ 1.6 × the duration of `"A zebra."` with the lexicon file removed; restore the user's lexicon (or delete the test one). Print the measured numbers. All restores run even when a check fails.

- [ ] **Step 5: Build, stage, test, commit**

`python build.py build && python build.py stage && python build.py test --sapi` → unit cases (previous count + the new ones) on both architectures, host test, both smokes `SMOKE PASS`.
```bash
git add src tests
git commit -m "Speech text rules (replacements, swear filter, links, numbers) and volume boost with a soft limiter"
```
