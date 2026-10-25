#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace piper_sapi {

struct TextSpan { size_t offset; size_t length; };   // UTF-16 code units, relative to the string passed in

// Per-character cost in "letters", from the Godot Piper project's measurements: a letter, mark, space,
// control or prose punctuation . , ; : ' " - ( ) ? ! costs 1; any other ASCII symbol 4; a digit 6
// (read as number words); anything else that is not a letter (symbols, emoji) 8. A low surrogate costs 0
// (its high surrogate carried the weight). The classes come from GetStringTypeW; text_split.cpp lists
// the few characters whose weight strays from this rule.
int char_weight(wchar_t c, wchar_t next = 0);
size_t text_weight(std::wstring_view text);

// Whitespace, here and in split_words: iswspace, U+00A0, U+3000 and U+2000-U+200A.
//
// Sentence pieces. A sentence ends at . ! ? U+2026 U+3002 U+FF01 U+FF1F (plus any directly following
// closing quotes/brackets/terminators) when followed by whitespace or the end (a run holding one of the
// CJK U+3002 U+FF01 U+FF1F ends it whatever follows: CJK text puts no space after them), or at a line
// break (LF, VT, FF, CR, U+0085, U+2028, U+2029). A '.' after a single letter or after Mr Mrs Ms Dr St
// vs etc e.g i.e No Prof Sr Jr Inc Ltd (case-insensitive) does not end a sentence. Pieces are trimmed of
// whitespace at both ends and keep trailing punctuation; whitespace-only stretches produce no piece. A
// piece heavier than max_weight is cut after the last , ; : or dash (- U+2013 U+2014) within budget
// that is followed by whitespace (keeping the punctuation with the left part; "1,000" and "10:30" stay
// whole), else at the last space, else hard (taking at least one character, never half a surrogate
// pair); max_weight 0 means no cutting.
std::vector<TextSpan> split_sentences(std::wstring_view text, size_t max_weight = 200);

// Whitespace-separated words of a piece (offsets relative to the piece).
std::vector<TextSpan> split_words(std::wstring_view piece);

// One byte offset per word, spread over [0, total_bytes) in proportion to the words' weights, rounded
// down to an even number (16-bit samples), non-decreasing, first = 0 (all 0 when the words weigh
// nothing). Empty words -> empty result.
std::vector<uint64_t> place_word_offsets(std::wstring_view piece, const std::vector<TextSpan>& words, uint64_t total_bytes);

} // namespace piper_sapi
