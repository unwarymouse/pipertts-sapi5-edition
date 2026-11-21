# Speech text rules: where the time went, and the faster passes (2026-11-20)

The user's request: "look for a way to speed up text normalization and its features ... before I upload it". The
rules were never the delay (2026-11-08-assessment.md: about 0.22 ms per Speak plus 0.12 ms per 1,000 characters,
against some 80 to 740 ms of synthesis), but 1.6 and 1.7 had added three passes since that measurement, and a Speak
works out every piece's text before its first piece goes to the host, so a long Speak waits for all of them.

## Method

Two programs outside the repository, built with the same compiler options against `piper_common.lib` and the headers:
once against a copy of the library and headers taken before any change, once against the changed build.

- A per-pass profiler: each public pass alone (`rewrite_links`, `collapse_symbol_repeats`, `trim_symbol_runs`,
  `trim_letter_runs`, `apply_replacements`, `name_foreign_scripts`, `rewrite_roman_numerals`, `apply_bias_units`,
  `apply_bias_terms`, `apply_bias`, `apply_censor`, `skip_long_words`, `rewrite_numbers`), `apply_text_rules` whole and
  `build_steps`, on five texts; then `spoken_texts` over whole Speaks. Every rule at its default, the Common dictionary
  merged under Computers (669 terms, 85 units). The best of five rounds; Ryzen 9 9950X3D, x64 release build.
- An equivalence harness: 6,000 texts made from a fixed-seed generator (every term's `from` of every shipped dictionary
  in three casings, units after numbers, the default swear words, Roman numerals, numbers, links, symbol and letter
  runs, long words, nine scripts, combining marks, abbreviations, surrogates and random code units), each through
  `apply_text_rules` with 14 rule sets (each link mode, each rule off in turn, user replacements, a swear list of the
  user's own, a copy of the default list) and 13 dictionaries (none, Common, each field alone and merged over Common),
  a carried `RunState`; through every pass alone; through the splitter, the weights and the word offsets; and through
  `build_steps` and `spoken_texts` with hard cuts, rate changes, bookmarks and spell-outs. 348,000 outputs, each hashed
  with its `RunState`. The changed code gave the same 348,000 hashes as the code before it.

## Before

Microseconds per call:

| pass | "File menu" | prose sentence (113 chars) | dense sentence (150) | kana (40) | code line |
|---|---|---|---|---|---|
| bias terms | 1.45 | 17.0 | 28.0 | 1.6 | 27.8 |
| swear filter | 2.60 | 5.4 | 6.7 | 3.6 | 5.2 |
| letter runs | 0.25 | 2.8 | 3.6 | 1.1 | 1.6 |
| links | 0.14 | 1.8 | 2.5 | 0.5 | 1.2 |
| all of `apply_text_rules` | 5.68 | 35.0 | 57.0 | 10.1 | 35.4 |

The bias terms took half to four fifths of the time: at every position after anything but a letter or digit, every
term of the dictionary was compared in turn (669 of them, some 70 KB of term records walked each time). The swear
filter rebuilt its 45 patterns (an upper-case copy of each, then a sort) for every piece, and tried all 45 at every
position. Most other passes called `GetStringTypeW`, `iswspace` or `CharLowerBuffW` for every character, ASCII too.

## What changed (no output changed)

- Bias terms: an index of the terms by the first unit of their key (`BiasTermIndex`, made by `parse_bias` and
  `merge_bias`), exact-case terms against the text and the others against its upper-case copy, walked together in the
  terms' order, with the key's length and second unit checked before the term is read. A dictionary put together by hand
  (its index made for another number of terms) is still searched term by term. Units: only the keys that start with
  the character after the number (`std::map::lower_bound`).
- Replacements and the swear filter: the patterns made once per list, grouped by first unit; the default swear list
  once per process, the user's lists kept from call to call (the last list of each kind, compared whole at every call,
  under a lock, as engines in one process may speak on several threads).
- ASCII without a call: `is_text_space`, `char_weight`, the letter rule's case folding; `is_combining_mark` is false
  below U+0300 (the first marks are those of Combining Diacritical Marks). A unit test compares the three functions with
  the Windows calls for every UTF-16 unit.
- Runs of plain ASCII letters, digits and spaces (each followed by an ASCII unit, so no mark can belong to it) are taken
  in one step by the symbol-run, repeated-symbol and long-word passes and by the letter rule's look through a word; the
  foreign-script pass copies everything below U+0370 as a run.
- Links: a text without a '.' or a ':' has none; no link starts right after an ASCII letter or digit, nor at a
  character that cannot start an address.
- The source's first and last character for the long-word carry (the bug sweep's fix) are looked at only when there is
  a word to carry.

## After

| | "File menu" | prose sentence | dense sentence | kana | code line |
|---|---|---|---|---|---|
| bias terms | 0.16 | 1.27 | 1.74 | 0.41 | 1.01 |
| swear filter | 0.12 | 0.65 | 0.77 | 0.23 | 0.42 |
| letter runs | 0.11 | 1.31 | 1.66 | 1.13 | 0.83 |
| links | 0.04 | 0.54 | 1.21 | 0.05 | 0.42 |
| all of `apply_text_rules` | 0.76 | 4.41 | 9.28 | 4.02 | 4.40 |

Whole Speaks through `spoken_texts` (every piece, before the first goes to the host): a paragraph of the dense sentence
(1,800 characters, 25 pieces) 730 to 115 microseconds; a prose paragraph (1,392 characters) 414 to 58; a document of
95,760 characters (1,081 pieces) 33.9 to 5.3 ms. Five to eight times faster for English text, two and a half times for
kana, whose characters still each cost a `GetStringTypeW` in several passes (about 0.1 microseconds a character).

## Not done

A table of the character classes for the whole BMP (it would speed up text in other scripts, at 64 KB per process);
working out each piece's text just before it is sent instead of all of them first (the engine needs every piece's
text to know which piece is the last one heard); the fixed cost of a Speak outside the rules (settings, lexicon and
dictionary checks, some 0.2 ms by the 2026-11-08 measurement). None of them is near anything a listener could hear.
