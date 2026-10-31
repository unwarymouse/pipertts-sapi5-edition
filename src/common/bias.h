#pragma once
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace piper_sapi {

// Spec 3.4a normalization bias: how a field says its shorthand aloud. One dictionary per bias, shipped as
// {app}\bias\<name>.json in the format of data/bias/README.md, applied to what each piece says right after the user's
// replacements (apply_text_rules). Common is the base of every other bias: the engine applies a field's dictionary
// merged over Common's (merge_bias, BiasCache). Pure functions on UTF-16 text; "letter" and "digit" are
// is_letter_or_digit's (text_rules.h), the digits of a number ASCII 0-9.

struct BiasTerm {
    std::wstring from;          // as the file writes it
    std::wstring to;            // what is said instead
    bool exact_case = false;    // `from` has an uppercase letter: it matches that casing only
    std::wstring key;           // what the text is compared with: `from` (exact_case) or its CharUpperBuffW copy
};
struct BiasUnit { std::wstring singular; std::wstring plural; };
enum class BiasPattern { MilitaryTime, MoneyMagnitudes };

struct BiasDictionary {
    std::wstring name;                            // "medical"
    std::wstring title;                           // "Medical"
    std::vector<BiasTerm> terms;                  // longest `from` first, then `from` in ordinal order
    std::map<std::wstring, BiasUnit> units;       // exact keys
    std::vector<BiasPattern> patterns;            // in the file's order
    bool empty() const { return terms.empty() && units.empty() && patterns.empty(); }
};

// The seven fixed choices, in the drop-down's order: none, common, computers, medical, engineering, financial, military.
const std::vector<std::wstring>& bias_names();
// Their titles, in the same order: None, Common, Computers, Medical, Engineering, Financial, Military.
const std::vector<std::wstring>& bias_titles();
// The one of bias_names() that `name` is, compared without ASCII case ("Medical" -> "medical"); anything else "common".
std::wstring normalize_bias_name(std::wstring_view name);

// A dictionary file's JSON (UTF-8, as in the file). False on a malformed file, with *error (when error is not null)
// naming the entry and what is wrong with it: not a JSON object; "name" or "title" not text; "version" not 1; "terms"
// not a list of objects whose "from" and "to" are non-empty text; "units" not an object of [singular, plural] pairs of
// non-empty text; "patterns" not a list of known names ("military_time", "money_magnitudes"). Unknown fields are
// ignored; of two terms with the same `from` (same casing) the first is kept. `out` is empty after a failure. In what is
// said (a term's `to`, a unit's words) a capital "A" on its own (between spaces or at an end) becomes "eh": espeak-ng
// reads a lone "A" as the article ("A P R" would be "uh P R"), "eh" as the letter's name.
bool parse_bias(std::string_view json_utf8, BiasDictionary& out, std::string* error);
// The file read whole (a missing or unreadable one is an error too), then parse_bias; *error names the file.
bool load_bias_file(const std::wstring& path, BiasDictionary& out, std::string* error);

// Terms, one left-to-right pass: at each position the first term (longest `from` first) whose `from` matches there
// as a whole word, i.e. neither neighbour in the original text a letter or digit (the test of apply_replacements), is
// replaced by its `to`, and the pass goes on after the matched text (each source span once; the output is not searched
// again). An exact_case term compares ordinally, the others on CharUpperBuffW copies. A `from` that ends in a full stop
// with nothing but whitespace after it in the text ends the sentence too: the full stop stays after the `to` ("pears,
// etc." -> "pears, et cetera.").
std::wstring apply_bias_terms(std::wstring_view text, const BiasDictionary& d);
// Units: a number (an ASCII digit run not glued to a letter, a digit or a currency sign before it, so an amount such
// as "$5mm" is left to the money pattern, with an optional decimal part: "." and digits), then nothing or one space
// (U+0020, U+00A0, U+2009 or U+202F), then a unit key, followed by neither a
// letter nor a digit: the number stays, the key becomes its words after one space, singular when the number is exactly
// "1" (not "1.0", nor the end of a larger number such as "2,1"): "5mg" -> "5 milligrams", "1 mg" -> "1 milligram",
// "0.5mL" -> "0.5 millilitres", "16GB" -> "16 gigabytes"; "5mgx", "x5mg" and "mg" alone are untouched. Keys match
// exactly (case-sensitive), the longest that fits first ("km/h" before "km").
std::wstring apply_bias_units(std::wstring_view text, const BiasDictionary& d);
// Military time: a run of exactly four ASCII digits hhmm (hh 00-23, mm 00-59), optionally followed by Z, hrs, hours or
// h in any case (glued, or after one space as for units; the suffix followed by neither a letter nor a digit), is read
// hh then mm, "hundred" for mm 00; each two-digit part: 00 -> "zero zero", 01..09 -> "zero one".."zero nine", else
// number_to_words; the suffix Z -> " zulu", hrs, hours and h -> " hours". "0600" -> "zero six hundred", "1430" ->
// "fourteen thirty", "0605" -> "zero six zero five", "0015" -> "zero zero fifteen", "2359" -> "twenty three fifty
// nine", "0600Z" -> "zero six hundred zulu", "0600 hrs" -> "zero six hundred hours", "2026" -> "twenty twenty six".
// The character before the run is no letter, digit, '.', ':', ',', '/' or amount sign ($ # U+00A3 U+20AC U+00A5, as the
// number rule leaves "$2000" to the voice); the one after it (without a suffix) no letter or digit, nor '.', ':', ','
// or '/' followed by a letter or digit (a decimal, a time, a date), nor '%'; a sentence's full stop or comma may
// follow. Runs joined by a '-' with a digit on each side form a chain, as in the number rule: a chain is read only
// when each of its runs is such an hhmm (a range, "0600-0800" -> "zero six hundred-zero eight hundred"), so phone
// numbers and ISO dates ("555-1234", "2026-10-31") stay for the number rule. "2400", "1260", "600", "12345", "06:00",
// "1,430" and "3.1415" are untouched.
std::wstring rewrite_military_time(std::wstring_view text);
// Money magnitudes: [currency sign] integer part of 1-3 digits ["." decimals] magnitude, where the sign is one of
// $ U+20AC U+00A3 U+00A5 (optional) and the magnitude K or k (thousand), M, m, MM, mm or mn (million), B, b, bn or bln
// (billion), T or tn (trillion), as written, right after the number and followed by neither a letter nor a digit; the
// character before the token (the sign, or the first digit) is no letter or digit, nor a '.' or ',' that follows a
// digit (a larger number: "1,250K"). It becomes the number in words (the integer part in full: "two hundred fifty"; decimals " point " and
// their digits one by one), the magnitude and, after a sign, the currency in the plural (the amount is never just one):
// "250K" -> "two hundred fifty thousand", "1.5M" -> "one point five million", "$1.5M" -> "one point five million
// dollars", "$3bn" -> "three billion dollars", "$1M" -> "one million dollars", and with the pound, euro and yen signs
// "pounds", "euros" and "yen" ("10k" after a pound sign -> "ten thousand pounds"). "$2.50", "1,250K", "M&A", "5MB" and
// "10km" are untouched; "4K" is read "four thousand" (the Financial bias is the user's choice).
std::wstring rewrite_money_magnitudes(std::wstring_view text);
// units -> terms -> patterns, in the dictionary's order of patterns. Units first, so a number keeps its unit ("5 yr" ->
// "5 years") before a term with the same letters takes them alone ("yr" -> "year"); terms before the patterns, so a
// term such as "401k" keeps the money pattern off it.
std::wstring apply_bias(std::wstring_view text, const BiasDictionary& d);
// A field's dictionary over Common's (`base`): the field's terms win (a `from` in both, compared exactly, keeps the
// field's entry) and Common's others fill in, the units the same way by key, the patterns are the field's alone; the
// name and title are the field's. The terms are sorted again (longest `from` first).
BiasDictionary merge_bias(const BiasDictionary& base, const BiasDictionary& field);

// The dictionary the lexicon names, for the engine (one per engine instance; Speak alone uses it, it is not
// thread-safe): "none" gives nullptr; "common" the file bias_file(install_dir, "common"); any other bias that file
// merged under the field's own (merge_bias). Each bias's dictionary is kept and made again when one of its files
// changes (their last-write times, one GetFileAttributesEx each per call). A file that is missing or malformed adds
// nothing (the other one still applies; neither: nullptr), and `problem` says so, once for each state a file is found
// in, for the caller's log (empty otherwise).
class BiasCache {
public:
    const BiasDictionary* current(const std::wstring& install_dir, std::wstring_view name, std::string& problem);
private:
    struct Made { unsigned long long common = 0, field = 0; bool usable = false; BiasDictionary dictionary; };   // with the files' times then
    bool read(const std::wstring& path, unsigned long long last_write, BiasDictionary& out, std::string& problem);
    std::wstring install_dir_;
    std::map<std::wstring, Made> made_;                        // by bias name
    std::map<std::wstring, unsigned long long> reported_;      // a file whose problem was said, with its last-write time then
};

} // namespace piper_sapi
