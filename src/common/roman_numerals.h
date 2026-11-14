#pragma once
#include <string>
#include <string_view>

namespace piper_sapi {

// The speech text rule for Roman numerals (spec 3.4c, layer 2). eSpeak NG reads a numeral of two or more letters and
// value 2 to 49 as its bare number (layer 1, the patched English dictionary); this rule rewrites what it cannot know.
//
// A numeral is a maximal run of the capital ASCII letters I V X L C D M in strict modern form (value 1 to 3999;
// "IIII", "VX" and "IC" are none), a single C, D, L or M never. Before it: the start of the text, whitespace, or an opening
// bracket or quote. After it: the end, whitespace, one of . , ; : ! ? ) ] } > " or a closing quote, or a possessive
// ('s or U+2019 s, followed by no letter or digit), which stays. Anything else on either side (a hyphen, a letter, a
// digit): no numeral. "The words before" are the words separated from the numeral and from each other by one or more spaces
// (U+0020, U+00A0) and nothing else; a word is a run of letters, digits and apostrophes (not leading ones) and may end
// in one full stop. A listed phrase matches when the last words, lower case, are it; U+2019 counts as an apostrophe.
// Every context is read from the text as it came in. The first part that applies wins:
//  1. heading: the words before end in a heading word or phrase: the number in digits ("Super Bowl LVIII" -> "Super
//     Bowl 58"); a single I or X only when the phrase starts with a capital letter in the text ("Part I", not "in part
//     I agree").
//  2. ruler: the words before end in a regnal name (one or two words, the longest) whose first letter in the text is
//     a capital ("innocent IV" stays), maybe followed by "the": "the " (unless "the" is there) and the ordinal in
//     words for 2 to 99 ("Henry VIII" -> "Henry the eighth"). A single V or X only when regnal_single_letter lists
//     that letter for the name ("Henry V"; "Michael X" stays), a royal title stands before the name ("Queen Mary V")
//     or a possessive follows ("Michael X's"); a single I only by the title or the possessive ("Queen Elizabeth I",
//     "Charles I's"); a single V or X followed by a full stop, whitespace and a capital letter is an initial and stays
//     in every case ("James V. Forrestal").
//  3. intravenous: the token "IV" or "iv" becomes "I V" when (a) the word before is in iv_before and the word after,
//     if there is one, is not in iv_not_after and does not begin with a capital letter ("the IV Corps", "the IV
//     Olympiad" stay); or (b) the word after is in iv_after_clear; or (c) the word after is in iv_after_generic and
//     the word before is in iv_before_weak or the token is the first word of the text (nothing before it but
//     whitespace and opening brackets or quotes: "Diablo III, IV use" stays). The word after: separated by spaces
//     only; punctuation may follow it.
//  4. title: a single V or X listed for the title the words before end in: "5" or "10" ("Grand Theft Auto V").
// Anything else stays as written. The lists come from data/roman/lists.json (roman_lists.inc, generated). One pass,
// linear in the length of the text: each numeral looks at no more than four words before it and one after, and a
// word longer than any listed one ends the look. No exceptions beyond std::bad_alloc.
std::wstring rewrite_roman_numerals(std::wstring_view text);

// 1..99 in words: "first", "twelfth", "twenty third", "ninety ninth"; anything else: empty.
std::wstring ordinal_words(int n);

} // namespace piper_sapi
