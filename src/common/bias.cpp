// Spec 3.4a normalization bias: the dictionaries (data/bias/README.md) and what they hold, terms, units and patterns;
// bias.h describes each. As in text_rules.cpp, every pass is a single left-to-right scan that copies the text it does
// not rewrite.
#include "bias.h"
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <exception>
#include <iterator>
#include <memory>
#include <utility>
#include <json.hpp>
#include "paths.h"
#include "text_rules.h"
#include "utf.h"

namespace piper_sapi {

namespace {
using json = nlohmann::json;

constexpr LONGLONG kMaxBiasBytes = 16LL * 1024 * 1024;   // as the lexicon: far beyond any dictionary

constexpr const wchar_t* kNames[] = {L"none", L"common", L"computers", L"medical", L"engineering", L"financial", L"military"};
constexpr const wchar_t* kTitles[] = {L"None", L"Common", L"Computers", L"Medical", L"Engineering", L"Financial", L"Military"};

struct PatternName { BiasPattern pattern; const char* name; };
constexpr PatternName kPatternNames[] = {{BiasPattern::MilitaryTime, "military_time"}, {BiasPattern::MoneyMagnitudes, "money_magnitudes"}};

constexpr wchar_t kPound = 0x00A3, kYen = 0x00A5, kEuro = 0x20AC;

bool is_digit(wchar_t c) { return c >= L'0' && c <= L'9'; }
unsigned digit_value(wchar_t c) { return static_cast<unsigned>(c - L'0'); }
bool is_one_of(wchar_t c, std::wstring_view set) { return set.find(c) != std::wstring_view::npos; }
wchar_t ascii_upper(wchar_t c) { return c >= L'a' && c <= L'z' ? static_cast<wchar_t>(c - L'a' + L'A') : c; }

size_t digits_end(std::wstring_view t, size_t i) {
    while (i < t.size() && is_digit(t[i])) ++i;
    return i;
}

std::wstring upper(std::wstring_view s) {
    std::wstring u(s);
    if (!u.empty()) CharUpperBuffW(u.data(), static_cast<DWORD>(u.size()));
    return u;
}

// What may stand between a number and its unit or time suffix: one space, also the no-break, thin and narrow
// no-break spaces of typesetting ("5 mg" with U+00A0, U+2009 or U+202F).
bool is_unit_space(wchar_t c) { return c == L' ' || c == 0x00A0 || c == 0x2009 || c == 0x202F; }

// ---- the file ----

// The whole file. Shared for writing and deleting too, so an upgrade can replace it while the engine reads it.
bool read_all(const std::wstring& path, std::string& bytes, std::string& error) {
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = "cannot open " + to_utf8(path) + " (error " + std::to_string(GetLastError()) + ")";
        return false;
    }
    const std::unique_ptr<void, decltype(&CloseHandle)> closer(file, &CloseHandle);
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart > kMaxBiasBytes) {
        error = to_utf8(path) + " is unreadable or larger than 16 MB";
        return false;
    }
    bytes.assign(static_cast<size_t>(size.QuadPart), '\0');
    DWORD got = 0;
    if (!bytes.empty() && !ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &got, nullptr)) {
        error = "cannot read " + to_utf8(path);
        return false;
    }
    bytes.resize(got);
    return true;
}

// The text of a JSON string; false for anything else.
bool text_of(const json& value, std::wstring& out) {
    if (!value.is_string()) return false;
    out = to_utf16(value.get_ref<const std::string&>());
    return true;
}

const json* member(const json& object, const char* key) {
    const auto it = object.find(key);
    return it == object.end() ? nullptr : &*it;
}

bool read_terms(const json& list, BiasDictionary& out, std::string& error) {
    for (size_t i = 0; i < list.size(); ++i) {
        const json& item = list[i];
        const std::string where = "terms[" + std::to_string(i) + "]";
        BiasTerm term;
        const json* from = item.is_object() ? member(item, "from") : nullptr;
        if (!from || !text_of(*from, term.from) || term.from.empty()) {
            error = where + ": no \"from\" text";
            return false;
        }
        const json* to = member(item, "to");
        if (!to || !text_of(*to, term.to) || term.to.empty()) {
            error = where + " \"" + from->get_ref<const std::string&>() + "\": no \"to\" text";
            return false;
        }
        term.exact_case = std::any_of(term.from.begin(), term.from.end(), [](wchar_t c) { return IsCharUpperW(c) != FALSE; });
        term.key = term.exact_case ? term.from : upper(term.from);
        out.terms.push_back(std::move(term));
    }
    // Longest first, then in ordinal order (so of two casings of one word the exact one comes before the all-lowercase
    // one, which matches any casing); of two equal `from`s the first in the file stays.
    std::stable_sort(out.terms.begin(), out.terms.end(), [](const BiasTerm& a, const BiasTerm& b) {
        return a.from.size() != b.from.size() ? a.from.size() > b.from.size() : a.from < b.from;
    });
    out.terms.erase(std::unique(out.terms.begin(), out.terms.end(), [](const BiasTerm& a, const BiasTerm& b) { return a.from == b.from; }),
                    out.terms.end());
    return true;
}

bool read_units(const json& object, BiasDictionary& out, std::string& error) {
    for (auto it = object.begin(); it != object.end(); ++it) {
        const json& words = it.value();
        BiasUnit unit;
        if (it.key().empty() || !words.is_array() || words.size() != 2 || !text_of(words[0], unit.singular) ||
            !text_of(words[1], unit.plural) || unit.singular.empty() || unit.plural.empty()) {
            error = "units[\"" + it.key() + "\"]: not [singular, plural] (two non-empty texts)";
            return false;
        }
        out.units.emplace(to_utf16(it.key()), std::move(unit));
    }
    return true;
}

bool read_patterns(const json& list, BiasDictionary& out, std::string& error) {
    for (const json& name : list) {
        const auto known = std::find_if(std::begin(kPatternNames), std::end(kPatternNames), [&name](const PatternName& p) {
            return name.is_string() && name.get_ref<const std::string&>() == p.name;
        });
        if (known == std::end(kPatternNames)) {
            error = "patterns: unknown pattern " + name.dump();
            return false;
        }
        if (std::find(out.patterns.begin(), out.patterns.end(), known->pattern) == out.patterns.end()) out.patterns.push_back(known->pattern);
    }
    return true;
}

bool read_dictionary(const json& j, BiasDictionary& out, std::string& error) {
    if (!j.is_object()) {
        error = "not a JSON object";
        return false;
    }
    const json* name = member(j, "name");
    const json* title = member(j, "title");
    const json* version = member(j, "version");
    const json* terms = member(j, "terms");
    const json* units = member(j, "units");
    const json* patterns = member(j, "patterns");
    if (!name || !text_of(*name, out.name)) error = "\"name\" is missing or not text";
    else if (!title || !text_of(*title, out.title)) error = "\"title\" is missing or not text";
    else if (!version || !version->is_number_integer() || version->get<std::int64_t>() != 1) error = "\"version\" is not 1";
    else if (!terms || !terms->is_array()) error = "\"terms\" is missing or not a list";
    else if (!units || !units->is_object()) error = "\"units\" is missing or not an object";
    else if (!patterns || !patterns->is_array()) error = "\"patterns\" is missing or not a list";
    else return read_terms(*terms, out, error) && read_units(*units, out, error) && read_patterns(*patterns, out, error);
    return false;
}

// ---- terms ----

const BiasTerm* term_at(std::wstring_view text, std::wstring_view up, size_t i, const BiasDictionary& d) {
    if (i > 0 && is_letter_or_digit(text[i - 1])) return nullptr;   // a whole word starts after no letter or digit
    const size_t n = text.size();
    for (const BiasTerm& t : d.terms) {
        const size_t len = t.key.size();
        const std::wstring_view source = t.exact_case ? text : up;
        if (len == 0 || len > n - i || source[i] != t.key[0] || source.compare(i, len, t.key) != 0) continue;
        if (i + len < n && is_letter_or_digit(text[i + len])) continue;
        return &t;
    }
    return nullptr;
}

// ---- military time ----

bool is_amount_sign(wchar_t c) { return c == L'$' || c == L'#' || c == kPound || c == kEuro || c == kYen; }

// The digits text[begin, end) as a military time: exactly four, hh 00-23 and mm 00-59.
bool military_time_at(std::wstring_view t, size_t begin, size_t end, unsigned& hh, unsigned& mm) {
    if (end - begin != 4) return false;
    hh = digit_value(t[begin]) * 10 + digit_value(t[begin + 1]);
    mm = digit_value(t[begin + 2]) * 10 + digit_value(t[begin + 3]);
    return hh <= 23 && mm <= 59;
}

// One half of a military time: 00 -> "zero zero", 01..09 -> "zero one".."zero nine", else the number in words.
std::wstring time_half(unsigned v) {
    if (v == 0) return L"zero zero";
    if (v < 10) return L"zero " + number_to_words(static_cast<int>(v));
    return number_to_words(static_cast<int>(v));
}

std::wstring military_words(unsigned hh, unsigned mm) { return time_half(hh) + L" " + (mm == 0 ? std::wstring(L"hundred") : time_half(mm)); }

// The suffix after a time that ends at t[i] (glued, or after one space): Z, hrs, hours or h in any case, followed by
// neither a letter nor a digit. What it says, with `end` after it; nullptr when there is none.
const wchar_t* time_suffix_at(std::wstring_view t, size_t i, size_t& end) {
    struct Suffix { std::wstring_view text; const wchar_t* words; };
    static constexpr Suffix kSuffixes[] = {{L"HOURS", L" hours"}, {L"HRS", L" hours"}, {L"H", L" hours"}, {L"Z", L" zulu"}};
    const size_t at = i < t.size() && is_unit_space(t[i]) ? i + 1 : i;
    for (const Suffix& s : kSuffixes) {
        const size_t stop = at + s.text.size();
        if (stop > t.size()) continue;
        bool same = true;
        for (size_t k = 0; k < s.text.size() && same; ++k) same = ascii_upper(t[at + k]) == s.text[k];
        if (!same || (stop < t.size() && is_letter_or_digit(t[stop]))) continue;
        end = stop;
        return s.words;
    }
    return nullptr;
}

// What may not stand right before a military time: a letter, a digit, '.', ':', ',', '/' or an amount sign.
bool blocks_time_before(wchar_t c) { return is_letter_or_digit(c) || is_one_of(c, L".:,/") || is_amount_sign(c); }

// What may not follow one (without a suffix): a letter, a digit, '%', or '.', ':', ',' or '/' with a letter or digit
// after it (a decimal, a time, a date). A full stop or comma that ends a sentence or clause may.
bool blocks_time_after(std::wstring_view t, size_t j) {
    const wchar_t c = t[j];
    return is_letter_or_digit(c) || c == L'%' || (is_one_of(c, L".:,/") && j + 1 < t.size() && is_letter_or_digit(t[j + 1]));
}

// ---- money magnitudes ----

struct Magnitude { std::wstring_view text; const wchar_t* words; };
constexpr Magnitude kMagnitudes[] = {   // the two-letter ones first
    {L"MM", L"million"}, {L"mm", L"million"}, {L"bn", L"billion"}, {L"K", L"thousand"}, {L"k", L"thousand"},
    {L"M", L"million"}, {L"m", L"million"}, {L"B", L"billion"}, {L"b", L"billion"}, {L"T", L"trillion"},
};

const wchar_t* currency_words(wchar_t sign) {
    switch (sign) {
        case L'$': return L"dollars";
        case kEuro: return L"euros";
        case kPound: return L"pounds";
        case kYen: return L"yen";
        default: return nullptr;
    }
}

// 0..999 in full, as an amount is said: "two hundred fifty", "one hundred five", "nine hundred", "forty two".
std::wstring amount_words(unsigned v) {
    if (v < 100) return number_to_words(static_cast<int>(v));
    std::wstring w = number_to_words(static_cast<int>(v / 100)) + L" hundred";
    if (v % 100 != 0) w += L" " + number_to_words(static_cast<int>(v % 100));
    return w;
}
} // namespace

const std::vector<std::wstring>& bias_names() {
    static const std::vector<std::wstring> names(std::begin(kNames), std::end(kNames));
    return names;
}

const std::vector<std::wstring>& bias_titles() {
    static const std::vector<std::wstring> titles(std::begin(kTitles), std::end(kTitles));
    return titles;
}

std::wstring normalize_bias_name(std::wstring_view name) {
    std::wstring lowered(name);
    for (wchar_t& c : lowered)
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    for (const wchar_t* known : kNames)
        if (lowered == known) return lowered;
    return L"common";
}

bool parse_bias(std::string_view json_utf8, BiasDictionary& out, std::string* error) {
    out = BiasDictionary{};
    std::string problem;
    try {
        const json j = json::parse(json_utf8.begin(), json_utf8.end(), nullptr, false);   // no exceptions
        if (j.is_discarded()) problem = "not valid JSON";
        else if (read_dictionary(j, out, problem)) return true;
    } catch (const std::exception& e) {
        problem = std::string("cannot read the dictionary: ") + e.what();
    }
    out = BiasDictionary{};
    if (error) *error = problem;
    return false;
}

bool load_bias_file(const std::wstring& path, BiasDictionary& out, std::string* error) {
    out = BiasDictionary{};
    std::string bytes, problem;
    try {
        if (!read_all(path, bytes, problem)) {
            if (error) *error = problem;
            return false;
        }
    } catch (const std::exception& e) {
        if (error) *error = "cannot read " + to_utf8(path) + ": " + e.what();
        return false;
    }
    if (parse_bias(bytes, out, &problem)) return true;
    if (error) *error = to_utf8(path) + ": " + problem;
    return false;
}

std::wstring apply_bias_terms(std::wstring_view text, const BiasDictionary& d) {
    if (d.terms.empty() || text.empty()) return std::wstring(text);
    const std::wstring up = upper(text);
    std::wstring out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        if (const BiasTerm* hit = term_at(text, up, i, d)) {
            out += hit->to;
            i += hit->key.size();
        } else {
            out += text[i++];
        }
    }
    return out;
}

std::wstring apply_bias_units(std::wstring_view text, const BiasDictionary& d) {
    if (d.units.empty()) return std::wstring(text);
    std::wstring out;
    size_t copied = 0;   // text[copied, ...) is not in out yet
    const size_t n = text.size();
    for (size_t i = 0; i < n;) {
        if (!is_digit(text[i]) || (i > 0 && is_letter_or_digit(text[i - 1]))) {   // a number glued to a word is none ("x5mg")
            ++i;
            continue;
        }
        size_t end = digits_end(text, i);
        if (end + 1 < n && text[end] == L'.' && is_digit(text[end + 1])) end = digits_end(text, end + 1);
        const size_t at = end < n && is_unit_space(text[end]) ? end + 1 : end;
        const std::pair<const std::wstring, BiasUnit>* unit = nullptr;   // the longest key that fits there
        for (const auto& entry : d.units) {
            const std::wstring& key = entry.first;
            if (key.empty() || key.size() > n - at || text.compare(at, key.size(), key) != 0) continue;
            if (at + key.size() < n && is_letter_or_digit(text[at + key.size()])) continue;
            if (!unit || key.size() > unit->first.size()) unit = &entry;
        }
        if (!unit) {
            i = end;
            continue;
        }
        // Exactly "1", and not the end of a larger number ("2,1", "3.1" read as a whole elsewhere).
        const bool one = text.substr(i, end - i) == L"1" && !(i >= 2 && (text[i - 1] == L',' || text[i - 1] == L'.') && is_digit(text[i - 2]));
        out.append(text.substr(copied, end - copied));
        out += L' ';
        out += one ? unit->second.singular : unit->second.plural;
        copied = i = at + unit->first.size();
    }
    out.append(text.substr(copied));
    return out;
}

std::wstring rewrite_military_time(std::wstring_view t) {
    std::wstring out;
    size_t copied = 0;   // t[copied, ...) is not in out yet
    for (size_t i = 0; i < t.size();) {
        if (!is_digit(t[i])) {
            ++i;
            continue;
        }
        std::vector<std::pair<size_t, size_t>> runs{{i, digits_end(t, i)}};   // a chain: runs joined by '-' with a digit on each side
        while (runs.back().second + 1 < t.size() && t[runs.back().second] == L'-' && is_digit(t[runs.back().second + 1])) {
            const size_t next = runs.back().second + 1;
            runs.push_back({next, digits_end(t, next)});
        }
        const size_t end = runs.back().second;
        std::vector<std::pair<unsigned, unsigned>> times;
        for (const auto& [begin, stop] : runs) {
            unsigned hh = 0, mm = 0;
            if (!military_time_at(t, begin, stop, hh, mm)) break;
            times.push_back({hh, mm});
        }
        size_t resume = end;
        const wchar_t* suffix = times.size() == runs.size() ? time_suffix_at(t, end, resume) : nullptr;
        const bool alone = (i == 0 || !blocks_time_before(t[i - 1])) && (suffix || end == t.size() || !blocks_time_after(t, end));
        if (times.size() == runs.size() && alone) {
            out.append(t.substr(copied, i - copied));
            for (size_t k = 0; k < times.size(); ++k) {
                if (k > 0) out += L'-';
                out += military_words(times[k].first, times[k].second);
            }
            if (suffix) out += suffix;
            copied = resume;
        }
        i = std::max(end, copied);
    }
    out.append(t.substr(copied));
    return out;
}

std::wstring rewrite_money_magnitudes(std::wstring_view t) {
    std::wstring out;
    size_t copied = 0;   // t[copied, ...) is not in out yet
    for (size_t i = 0; i < t.size();) {
        if (!is_digit(t[i])) {
            ++i;
            continue;
        }
        const size_t integer_end = digits_end(t, i);
        size_t end = integer_end;
        if (end + 1 < t.size() && t[end] == L'.' && is_digit(t[end + 1])) end = digits_end(t, end + 1);
        const wchar_t* currency = i > 0 ? currency_words(t[i - 1]) : nullptr;
        const size_t begin = currency ? i - 1 : i;   // the token: its sign, or its first digit
        const Magnitude* magnitude = nullptr;
        for (const Magnitude& m : kMagnitudes) {
            const size_t stop = end + m.text.size();
            if (t.substr(end).starts_with(m.text) && (stop == t.size() || !is_letter_or_digit(t[stop]))) {
                magnitude = &m;
                break;
            }
        }
        const bool part_of_more = begin >= 2 && (t[begin - 1] == L'.' || t[begin - 1] == L',') && is_digit(t[begin - 2]);   // "1,250K"
        const bool alone = (begin == 0 || !is_letter_or_digit(t[begin - 1])) && !part_of_more;
        if (magnitude && integer_end - i <= 3 && alone) {
            unsigned integer = 0;
            for (size_t k = i; k < integer_end; ++k) integer = integer * 10 + digit_value(t[k]);
            out.append(t.substr(copied, begin - copied));
            out += amount_words(integer);
            if (end > integer_end) out += L" point " + speak_digits(t.substr(integer_end + 1, end - integer_end - 1));
            out += L" ";
            out += magnitude->words;
            if (currency) {
                out += L" ";
                out += currency;
            }
            copied = end + magnitude->text.size();
        }
        i = std::max(end, copied);
    }
    out.append(t.substr(copied));
    return out;
}

std::wstring apply_bias(std::wstring_view text, const BiasDictionary& d) {
    std::wstring said = apply_bias_units(apply_bias_terms(text, d), d);
    for (const BiasPattern pattern : d.patterns)
        said = pattern == BiasPattern::MilitaryTime ? rewrite_military_time(said) : rewrite_money_magnitudes(said);
    return said;
}

const BiasDictionary* BiasCache::current(const std::wstring& install_dir, std::wstring_view name, std::string& problem) {
    problem.clear();
    const std::wstring wanted = normalize_bias_name(name);
    if (wanted == L"none") return nullptr;
    const std::wstring path = bias_file(install_dir, wanted);
    WIN32_FILE_ATTRIBUTE_DATA data{};
    unsigned long long stamp = 0;   // the file's last-write time; 0: no file
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) && !(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        stamp = (static_cast<unsigned long long>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
    if (loaded_ && path == path_ && stamp == last_write_) return ok_ ? &dictionary_ : nullptr;
    loaded_ = true;
    path_ = path;
    last_write_ = stamp;
    std::string error;
    ok_ = stamp != 0 && load_bias_file(path, dictionary_, &error);
    if (!ok_) {
        dictionary_ = BiasDictionary{};
        problem = stamp == 0 ? to_utf8(path) + " is missing" : error;
    }
    return ok_ ? &dictionary_ : nullptr;
}

} // namespace piper_sapi
