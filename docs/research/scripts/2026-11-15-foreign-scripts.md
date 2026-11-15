# What an English eSpeak NG voice says for other scripts (1.7, spec §3.4e)

Measured on 2026-11-15 with the build's own `espeak-ng.exe`
(`build/libpiper/espeak_ng-install/bin/espeak-ng.exe --path=third_party/libpiper -v en-us -q -x -f <file>`) and
the shipped data (the 1.6.0 `en_dict`). The text was a UTF-8 file with one sample each. The phonemes are
eSpeak NG's own notation; `l,Et#3` is "letter".

The source says why (`research/refs/espeak-ng/src/libespeak-ng/tr_languages.c`, the table `alphabets`, and
`translateword.c`): a letter outside the voice's alphabet is said as the alphabet's name (`_ja`, `_zh`, `_th`
... in `dictsource/en_list`) and "letter" (`_?A`); alphabets without the flag `AL_NOT_CODE` add the
character's code in hexadecimal; an alphabet with a language and the flag `AL_WORDS` is read by that
language's rules instead.

## Said for every character: the rule names the script

| Script | Sample | What eSpeak NG says | Rule |
|---|---|---|---|
| Kana | ヴァリス | `dZ'ap@ni:zl,Et#3` four times: "Japanese letter" each | Japanese |
| Kana, prolonged sound mark U+30FC | ー | "Japanese letter" | Japanese |
| Halfwidth katakana | ｶﾀｶﾅ | "letter F F seven six" and so on: the code alone | Japanese |
| Kana Supplement | U+1B001 | "letter one B zero zero one" | Japanese |
| Han | 漢字 | `tS'aIni:zl,Et#3` twice: "Chinese letter" each | Chinese |
| Han in Japanese text | 日本語のテキスト | three "Chinese letter", five "Japanese letter" | Japanese (a kana in the run) |
| Han, iteration mark U+3005 | 々 | "letter three zero zero five" | Chinese |
| CJK Extension B | U+20000 | "letter two zero zero zero zero" | Chinese |
| Bopomofo | ㄅㄆ | "Chinese letter" each | Chinese |
| Thai | ไทย | "Thai letter E zero four four" and so on | Thai |
| Lao | ລາວ | "Lao letter E A five" and so on | Lao |
| Tibetan | བོད | "Tibetan letter F five six" and so on | Tibetan |
| Myanmar | မြန်မာ | "Myanmar letter one zero one nine" and so on | Burmese |
| Khmer | ខ្មែរ | "letter one seven eight one" and so on | Khmer |
| Ethiopic | አማርኛ | "Ethiopic letter one two A zero" and so on | Ethiopic |
| Syriac | ܣܘܪܝܝܐ | "Syriac letter seven two three" and so on | Syriac |
| Thaana | ދިވެހި | "letter seven eight B" and so on | Thaana |
| Odia | ଓଡ଼ିଆ | "Oriya letter B one three" and so on | Odia |
| Telugu | తెలుగు | "Telugu" and the syllable, for each character | Telugu |
| Mongolian | ᠮᠣᠩ | "letter one eight two E" and so on | Mongolian |
| Hebrew | שלום | "Hebrew shin, Hebrew lamed, Hebrew vav, Hebrew mem" | Hebrew; one letter stays |
| Arabic | مرحبا | "Arabic mim, Arabic ra" and so on | Arabic; one letter stays |
| Cyrillic | Привет мир | "pe er i ve ye te, em i er": the letters' names | Cyrillic; one letter stays |
| Greek | Ελληνικά | "epsilon lambda lambda eta nu iota kappa alpha" | Greek; one letter stays |
| Roman numeral characters | Ⅲ, ⅳ | "letter two one six two", "letter two one seven three" | the value in digits |

A single Cyrillic or Greek letter is its name ("я" is "ya", "π" is "pi"), which is what a formula or a list
wants, so the rule leaves a single letter of the four scripts in the last rows alone, and also a run in which
no two letters stand next to each other ("α + β = γ").

## Read as words by another language's rules: left alone

| Script | Sample | What eSpeak NG says |
|---|---|---|
| Hangul | 한국어 | `(ko)h'anquq,@(en-us)`: the Korean word |
| Devanagari | हिन्दी | `(hi)H'Indi(en-us)` |
| Bengali | বাংলা | `(bn)b'aNla(en-us)` |
| Tamil | தமிழ் | `(ta)t'Vmiz.(en-us)` |
| Georgian | ქართული | `(ka)k#'art#uli(en-us)` |
| Armenian | հայերեն | `(hy)h,aIer'en(en-us)` |

The other `AL_WORDS` alphabets of the table (Gurmukhi, Gujarati, Kannada, Malayalam, Sinhala) were not
measured and are left alone for the same reason.

## What the rule writes

"Japanese letters" is `dZ,ap@n'i:z l'Et#3z`: two plain words. The report's file name,
"01 - Valis III(ヴァリスⅢ)-Grames(グラメス).ogg", leaves the text rules as
"one - Valis III(Japanese letters three)-Grames(Japanese letters).ogg".

## Kept out

- Voices that are not English: the names are English words, and each language's dictionary has its own
  names, or none, for the alphabets.
- Fullwidth Latin letters and digits, not measured.
- Carrying a run over the splitter's pieces: a paragraph in such a script says the name once a sentence.
- The settings window: no box (the Speech text tab has no room left at 175 % scaling); the switch is
  `"foreign_scripts": false` in `lexicon.json`.
