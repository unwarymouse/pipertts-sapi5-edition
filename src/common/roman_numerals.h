#pragma once
#include <string>
#include <string_view>

namespace piper_sapi {

// The speech text rule for Roman numerals (spec 3.4c, layer 2). eSpeak NG reads a numeral of two or more letters and
// value 2 to 49 as its bare number (layer 1, the patched English dictionary); this rule rewrites what it cannot know.
//
// A numeral is a maximal run of the capital ASCII letters I V X L C D M in strict modern form (value 1 to 3999; "IIII",
// "VX" and "IC" are none), a single C, D, L or M never. Before it: the start of the text, whitespace, or an opening
// bracket or quote. After it: the end, whitespace, one of . , ; : ! ? ) ] " or a closing quote, or a possessive ('s or
// U+2019 s, followed by no letter or digit), which stays. Anything else on either side (a hyphen, a letter, a digit):
// no numeral. "The words before" are the words separated from the numeral and from each other by one or more spaces
// (U+0020, U+00A0) and nothing else; a word is a run of letters, digits and apostrophes (not leading ones) and may end
// in one full stop. A listed phrase matches when the last words, lower case, are it; U+2019 counts as an apostrophe.
// Every context is read from the text as it came in. The first part that applies wins:
//  1. heading: the words before end in a heading word or phrase: the number in digits ("Super Bowl LVIII" -> "Super
//     Bowl 58"); a single I or X only when the phrase starts with a capital letter in the text ("Part I", not "in part
//     I agree").
//  2. ruler: the words before end in a regnal name (one or two words, the longest), maybe followed by "the": "the "
//     (unless "the" is there) and the ordinal in words for 2 to 99 ("Henry VIII" -> "Henry the eighth"); a single I
//     only after a royal title before the name or before a possessive ("Queen Elizabeth I", "Charles I's"); a single V
//     or X followed by a full stop, whitespace and a capital letter is an initial and stays ("James V. Forrestal").
//  3. intravenous: the token "IV" or "iv" becomes "I V" when the word before is in iv_before and the word after is not
//     in iv_not_after, or the word after is in iv_after_clear, or the word after is in iv_after_generic and no word or
//     one of iv_before_weak stands before it. The word after: separated by spaces only; punctuation may follow it.
//  4. title: a single V or X listed for the title the words before end in: "5" or "10" ("Grand Theft Auto V").
// Anything else stays as written. The lists come from data/roman/lists.json (roman_lists.inc, generated). One pass,
// linear in the length of the text: each numeral looks at no more than four words before it and one after, and a
// word longer than any listed one ends the look. No exceptions beyond std::bad_alloc.
std::wstring rewrite_roman_numerals(std::wstring_view text);

// 1..99 in words: "first", "twelfth", "twenty third", "ninety ninth"; anything else: empty.
std::wstring ordinal_words(int n);

} // namespace piper_sapi
