// The speech text rule that names the letters of a script an English voice cannot read (spec 3.4e, 1.7).
// The texts are written as \u escapes; the comment beside each row says what it is.
#include <doctest.h>
#include <string>
#include "foreign_scripts.h"
#include "text_rules.h"
#include "utf.h"
using namespace piper_sapi;

namespace {
struct Case { const wchar_t* in; const wchar_t* out; };   // out == nullptr: the text stays as written

template <size_t N> void check_table(const Case (&cases)[N]) {
    for (const Case& c : cases) {
        const std::wstring want = c.out ? c.out : c.in;
        const std::wstring got = name_foreign_scripts(c.in);
        const std::string message = to_utf8(c.in) + "  ->  " + to_utf8(got) + "  (wanted " + to_utf8(want) + ")";
        CHECK_MESSAGE(got == want, message);
    }
}

// The user's report of 2026-11-15: a file name with katakana and the Roman numeral character U+2162.
const wchar_t kReport[] = L"01 - Valis III(ヴァリスⅢ)-Grames(グラメス).ogg";
} // namespace

TEST_CASE("foreign scripts: Japanese and Chinese") {
    const Case cases[] = {
        {kReport, L"01 - Valis III(Japanese letters 3)-Grames(Japanese letters).ogg"},
        {L"ヴァリス", L"Japanese letters"},                                    // katakana
        {L"(グラメス)", L"(Japanese letters)"},                                // brackets stay
        {L"グラメス ヴァリス", L"Japanese letters"},           // a space inside a run
        {L"グラメス・ヴァリス", L"Japanese letters"},      // the katakana middle dot
        {L"グラ, メス! ヴァ", L"Japanese letters"},                    // punctuation inside a run goes
        {L"こんにちは。", L"Japanese letters。"},                  // hiragana; the full stop after it stays
        {L"日本語のテキスト", L"Japanese letters"},            // Han with kana
        {L"漢字", L"Chinese letters"},                                                 // Han alone
        {L"第3章", L"Chinese letters"},                                                // a digit inside a run
        {L"ㄅㄆ", L"Chinese letters"},                                                 // bopomofo
        {L"人々", L"Chinese letters"},                                                 // the iteration mark U+3005
        {L"あ", L"Japanese letter"},                                                       // one kana
        {L"字", L"Chinese letter"},                                                        // one ideograph
        {L"が", L"Japanese letter"},                                                       // one kana, precomposed voiced
        {L"が", L"Japanese letter"},                                                 // one kana with a combining voiced mark
        {L"ｶﾀｶﾅ", L"Japanese letters"},                                    // halfwidth katakana
        {L"\xD82C\xDC01\xD82C\xDC02", L"Japanese letters"},                                    // Kana Supplement, beyond U+FFFF
        {L"\xD840\xDC00\xD840\xDC01", L"Chinese letters"},                                     // CJK Extension B
        {L"\xD840\xDC00", L"Chinese letter"},
    };
    check_table(cases);
}

TEST_CASE("foreign scripts: the spacing and what ends a run") {
    const Case cases[] = {
        {L"Valisヴァリス2", L"Valis Japanese letters 2"},                      // glued to a word and a digit
        {L"abc ヴァ def リス", L"abc Japanese letters def Japanese letters"},  // Latin letters end a run
        {L"ヴァ 2 abc", L"Japanese letters 2 abc"},                                    // a digit after the last letter stays
        {L"ヴァリス Привет", L"Japanese letters Cyrillic letters"},   // another script
        {L"ヴァ한국リス", L"Japanese letters 한국 Japanese letters"},               // Hangul between
        {L"ヴァリス.ogg", L"Japanese letters.ogg"},
        {L"ヴァリス\nグラ", L"Japanese letters"},                      // a line break inside a run
        {L"", L""},
        {L"plain text, 123 and a café", nullptr},
        // a script's own digits are no letters: eSpeak NG reads them as a number
        {L"Call \u0661\u0662\u0663\u0664 now", nullptr},                               // Arabic-Indic
        {L"Thai year \u0E52\u0E55\u0E56\u0E57", nullptr},                              // Thai
        {L"\u06F1\u06F2 and \u0ED1 and \u1041", nullptr},                              // Persian, Lao, Burmese
        {L"\u0E2A\u0E27\u0E31\u0E2A\u0E14\u0E35 \u0E52\u0E55", L"Thai letters \u0E52\u0E55"},   // after the last letter
        {L"\uFEFF\uFEFFHello", nullptr},                                               // byte order marks
    };
    check_table(cases);
}

TEST_CASE("foreign scripts: the Roman numeral characters become digits") {
    const Case cases[] = {
        {L"ヴァリスⅢ", L"Japanese letters 3"},
        {L"Ⅲ", L"3"},
        {L"Chapter Ⅻ", L"Chapter 12"},
        {L"ⅳ", L"4"},                                                                     // a small form
        {L"ⅩⅡ", L"10 2"},                                                            // two in a row: each its value
        {L"Ⅼ Ⅽ Ⅾ Ⅿ", L"50 100 500 1000"},
        {L"ValisⅢx", L"Valis 3 x"},
        {L"(Ⅰ)", L"(1)"},
        {L"ↀ", nullptr},                                                                  // beyond the range
    };
    check_table(cases);
}

TEST_CASE("foreign scripts: the scripts whose letters eSpeak NG names keep a single letter") {
    const Case cases[] = {
        {L"Привет мир", L"Cyrillic letters"},
        {L"Привет, мир!", L"Cyrillic letters!"},
        {L"Приве́т", L"Cyrillic letters"},                  // a combining acute inside
        {L"Привет́!", L"Cyrillic letters!"},                // a combining acute on the last letter
        {L"я", nullptr},                                                                  // one Cyrillic letter
        {L"π", nullptr},                                                                  // pi
        {L"α + β = γ", nullptr},                                                // single letters apart
        {L"2πr", nullptr},
        {L"Ελληνικά", L"Greek letters"},
        {L"αβ + γ", L"Greek letters"},                                          // two together: the whole run
        {L"שלום", L"Hebrew letters"},
        {L"ש", nullptr},
        {L"مرحبا", L"Arabic letters"},
    };
    check_table(cases);
}

TEST_CASE("foreign scripts: the other listed scripts, and the ones eSpeak NG reads as words") {
    const Case cases[] = {
        {L"ไทย", L"Thai letters"},
        {L"ก", L"Thai letter"},
        {L"ລາວ", L"Lao letters"},
        {L"བོད", L"Tibetan letters"},
        {L"မြန", L"Burmese letters"},
        {L"ខ្ម", L"Khmer letters"},
        {L"አማ", L"Ethiopic letters"},
        {L"ܣܘ", L"Syriac letters"},
        {L"ދިވ", L"Thaana letters"},
        {L"ଓଡ", L"Odia letters"},
        {L"తెల", L"Telugu letters"},
        {L"ᠮᠣ", L"Mongolian letters"},
        {L"한국어", nullptr},                                                      // Hangul
        {L"हिन्दी", nullptr},                                    // Devanagari
        {L"ქარ", nullptr},                                                      // Georgian
    };
    check_table(cases);
}

TEST_CASE("foreign scripts through apply_text_rules: the order, English voices, the switch") {
    TextRules rules;
    CHECK(TextRules{}.foreign_scripts);
    // the number rule reads "01" and the digit of U+2162
    CHECK(apply_text_rules(kReport, rules, true) == L"one - Valis III(Japanese letters three)-Grames(Japanese letters).ogg");
    CHECK(apply_text_rules(L"Chapter Ⅳ", rules, true) == L"Chapter four");               // the number rule reads the digits
    CHECK(apply_text_rules(kReport, rules, false) == kReport);                                 // a voice that is not English
    rules.foreign_scripts = false;
    CHECK(apply_text_rules(kReport, rules, true) == std::wstring(L"one") + (kReport + 2));   // only the number rule
    rules.foreign_scripts = true;
    rules.replacements.push_back({L"ヴァリス", L"Valis", false});              // the user's replacement comes first
    CHECK(apply_text_rules(L"(ヴァリス)-(グラメス)", rules, true) == L"(Valis)-(Japanese letters)");
    rules.numbers = false;
    CHECK(apply_text_rules(L"ヴァⅢ", rules, true) == L"Japanese letters 3");
}

TEST_CASE("foreign scripts: a long text is one pass") {
    std::wstring text;
    for (int k = 0; k < 50000; ++k) text += L"ヴ ";
    CHECK(name_foreign_scripts(text) == L"Japanese letters ");
    std::wstring greek;
    for (int k = 0; k < 50000; ++k) greek += L"α ";
    CHECK(name_foreign_scripts(greek) == greek);
}
