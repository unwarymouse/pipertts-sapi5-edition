// Speech text rules (spec 3.4a): links, symbol runs, replacements, the swear filter and numbers. Each rule is
// described in text_rules.h; everything here is a single left-to-right scan that copies the text it does not rewrite.
#include "text_rules.h"
#include <windows.h>
#include <algorithm>
#include <cwchar>
#include <iterator>
#include "text_split.h"

namespace piper_sapi {

// The default swear filter list: common English swear words with their usual forms, and slurs. Lower case; the
// settings window shows it and lets the user edit it. Words that are just as often ordinary ("a pin prick", "a chink
// in the armour", "spic and span", "the pussy cat") are left for the user to add.
static const wchar_t* const kDefaultCensorWords[] = {
    L"fuck", L"fucks", L"fucking", L"fuckin", L"fucked", L"fucker", L"fuckers",
    L"motherfucker", L"motherfuckers", L"motherfucking",
    L"shit", L"shits", L"shitty", L"bullshit", L"bitch", L"bitches", L"asshole", L"assholes", L"cunt", L"cunts",
    L"cocksucker", L"cocksuckers", L"dickhead", L"dickheads", L"bastard", L"bastards", L"whore", L"whores",
    L"slut", L"sluts", L"twat", L"twats", L"wanker", L"wankers",
    L"nigger", L"niggers", L"nigga", L"faggot", L"faggots", L"fag", L"retard", L"retards", L"retarded",
    L"kike", L"tranny",
};

namespace {

constexpr const wchar_t* kOnes[] = {L"zero", L"one", L"two", L"three", L"four", L"five", L"six", L"seven", L"eight",
                                    L"nine", L"ten", L"eleven", L"twelve", L"thirteen", L"fourteen", L"fifteen",
                                    L"sixteen", L"seventeen", L"eighteen", L"nineteen"};
constexpr const wchar_t* kTens[] = {L"", L"", L"twenty", L"thirty", L"forty", L"fifty", L"sixty", L"seventy", L"eighty", L"ninety"};

bool is_ascii_digit(wchar_t c) { return c >= L'0' && c <= L'9'; }
bool is_ascii_letter(wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); }
unsigned digit_value(wchar_t c) { return static_cast<unsigned>(c - L'0'); }

// A letter or a digit as GetStringTypeW classes them (ASCII without the call).
bool is_alnum(wchar_t c) {
    if (c < 0x80) return is_ascii_digit(c) || is_ascii_letter(c);
    WORD type = 0;
    return GetStringTypeW(CT_CTYPE1, &c, 1, &type) && (type & (C1_ALPHA | C1_DIGIT)) != 0;
}

bool is_one_of(wchar_t c, const wchar_t* set) { return c != 0 && std::wcschr(set, c) != nullptr; }

std::wstring upper(std::wstring_view s) {
    std::wstring u(s);
    if (!u.empty()) CharUpperBuffW(u.data(), static_cast<DWORD>(u.size()));
    return u;
}

std::wstring lower(std::wstring_view s) {
    std::wstring l(s);
    if (!l.empty()) CharLowerBuffW(l.data(), static_cast<DWORD>(l.size()));
    return l;
}

// ---- numbers ----

std::wstring small_number_words(unsigned v) {   // 0..99
    if (v < 20) return kOnes[v];
    std::wstring w = kTens[v / 10];
    if (v % 10 != 0) {
        w += L' ';
        w += kOnes[v % 10];
    }
    return w;
}

size_t digits_end(std::wstring_view t, size_t i) {
    while (i < t.size() && is_ascii_digit(t[i])) ++i;
    return i;
}

// A digit run and the runs glued to it by '.' or ',' (each followed by a digit).
struct NumberGroup {
    size_t end = 0;            // one past its last digit
    std::wstring integer;      // the integer part, thousands separators removed
    std::wstring fraction;     // the decimal part; empty: none
    bool readable = false;     // a whole number, a decimal or a thousands form; anything else is left alone
};

NumberGroup read_group(std::wstring_view t, size_t begin) {
    std::vector<std::wstring_view> runs;
    std::wstring separators;
    size_t i = digits_end(t, begin);
    runs.push_back(t.substr(begin, i - begin));
    while (i + 1 < t.size() && (t[i] == L'.' || t[i] == L',') && is_ascii_digit(t[i + 1])) {
        separators += t[i];
        const size_t start = i + 1;
        i = digits_end(t, start);
        runs.push_back(t.substr(start, i - start));
    }
    NumberGroup g;
    g.end = i;
    const size_t commas = std::min(separators.find_first_not_of(L','), separators.size());
    const std::wstring_view rest = std::wstring_view(separators).substr(commas);
    if (!rest.empty() && rest != L".") return g;   // "1.2.3", "1.5,3"
    if (commas > 0) {                               // thousands: 1-3 digits, then groups of exactly three
        if (runs[0].size() > 3) return g;
        for (size_t k = 1; k <= commas; ++k)
            if (runs[k].size() != 3) return g;     // "3,14", "1,2345"
    }
    for (size_t k = 0; k <= commas; ++k) g.integer += runs[k];
    if (!rest.empty()) g.fraction = runs.back();
    g.readable = true;
    return g;
}

std::wstring group_words(const NumberGroup& g, bool digit_by_digit) {
    const std::wstring& d = g.integer;
    std::wstring w;
    if (digit_by_digit || d.size() >= 4) w = speak_digits(d);
    else if (d.size() == 3) w = three_digit_words(d);
    else w = small_number_words(d.size() == 1 ? digit_value(d[0]) : digit_value(d[0]) * 10 + digit_value(d[1]));
    if (!g.fraction.empty()) w += L" point " + speak_digits(g.fraction);
    return w;
}

// What may not touch a number: a letter, a digit, ':' or '/' (x86, MP3, 1st, 10:30, 1/2).
bool blocks_number(wchar_t c) { return is_alnum(c) || c == L':' || c == L'/'; }
// What may not stand right before one either: '#' or a currency sign, dollar, pound (U+00A3), euro (U+20AC) or yen
// (U+00A5): "$5" and "#1" are an amount and a number sign the voice reads itself.
bool blocks_number_after(wchar_t c) {
    return blocks_number(c) || c == L'$' || c == L'#' || c == 0x00A3 || c == 0x20AC || c == 0x00A5;
}

// ---- links ----

bool is_label_char(wchar_t c) { return is_ascii_letter(c) || is_ascii_digit(c) || c == L'-'; }     // bare domains
bool is_host_char(wchar_t c) { return is_alnum(c) || c == L'-' || c == L'.'; }                    // after :// or www.
bool is_local_char(wchar_t c) { return is_label_char(c) || is_one_of(c, L"._%+"); }               // e-mail local part
bool is_trailing_punct(wchar_t c) { return is_one_of(c, L".,;:!?)"); }
// What may follow a bare domain without a path: punctuation, a closing bracket or quote.
bool ends_domain(wchar_t c) { return is_one_of(c, L".,;:!?)]}>\"'") || c == 0x2019 || c == 0x201D || c == 0x00BB; }

// "http://", "https://" and "www." may start where the text before is not part of a word, a host or a path. A '.'
// right before a scheme is a missing space ("here.https://x.y"): no host or path ends just before "://".
bool free_start(std::wstring_view t, size_t i, bool scheme) {
    return i == 0 || !(is_alnum(t[i - 1]) || is_one_of(t[i - 1], scheme ? L"-_@/\\" : L".-_@/\\"));
}

// The top-level domains a name without "http(s)://" or "www." must end in to be a link: common generic and country
// ones. Anything else after the last dot ("readme.txt", "setup.exe", "Node.js", "home.then") is a file name or two
// words without a space.
constexpr std::wstring_view kKnownTopLevelDomains[] = {
    L"com", L"org", L"net", L"edu", L"gov", L"mil", L"int", L"info", L"biz", L"io", L"co", L"uk", L"de", L"fr", L"ca",
    L"au", L"us", L"eu", L"nl", L"ru", L"jp", L"cn", L"in", L"br", L"es", L"it", L"se", L"no", L"ch", L"at", L"be",
    L"dk", L"fi", L"pl", L"cz", L"ie", L"nz", L"za", L"mx", L"ar", L"kr", L"tv", L"me", L"app", L"dev", L"ai", L"xyz",
    L"site", L"online", L"tech", L"store", L"blog", L"news", L"cloud", L"gg", L"fm", L"ly", L"to", L"cc", L"ws", L"pro",
    L"name", L"mobi", L"asia", L"tel", L"travel", L"museum", L"aero", L"coop", L"jobs",
};

bool known_top_level_domain(std::wstring_view label) {
    const std::wstring l = lower(label);
    return std::find(std::begin(kKnownTopLevelDomains), std::end(kKnownTopLevelDomains), l) != std::end(kKnownTopLevelDomains);
}

// The start of a word: start of text, whitespace, or an opening bracket or quote.
bool word_start(std::wstring_view t, size_t i) {
    if (i == 0) return true;
    const wchar_t c = t[i - 1];
    return is_text_space(c) || is_one_of(c, L"([{<\"'") || c == 0x201C || c == 0x2018 || c == 0x00AB;
}

bool starts_with_nocase(std::wstring_view t, size_t i, std::wstring_view lower_prefix) {
    if (t.size() - i < lower_prefix.size()) return false;
    for (size_t k = 0; k < lower_prefix.size(); ++k) {
        wchar_t c = t[i + k];
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
        if (c != lower_prefix[k]) return false;
    }
    return true;
}

// The end of a link that runs to the next whitespace, the punctuation that closes the sentence around it left out.
size_t token_end(std::wstring_view t, size_t i) {
    size_t end = i;
    while (end < t.size() && !is_text_space(t[end])) ++end;
    while (end > i && is_trailing_punct(t[end - 1])) --end;
    return end;
}

// The host of an address that starts at t[from] (after "://", or at "www."): up to the first '/', '?' or '#', after
// a user ("user@"), and only its letters, digits, '-' and '.' (no port).
std::wstring_view host_at(std::wstring_view t, size_t from, size_t end) {
    std::wstring_view s = t.substr(from, end > from ? end - from : 0);
    s = s.substr(0, std::min(s.find_first_of(L"/?#"), s.size()));
    if (const size_t at = s.rfind(L'@'); at != std::wstring_view::npos) s.remove_prefix(at + 1);
    size_t n = 0;
    while (n < s.size() && is_host_char(s[n])) ++n;
    s = s.substr(0, n);
    while (!s.empty() && s.back() == L'.') s.remove_suffix(1);
    return s;
}

// The host's last two labels, or three for example.co.uk, lower case and joined by " dot ".
std::wstring site_name(std::wstring_view host) {
    std::vector<std::wstring_view> labels;
    for (size_t i = 0; i <= host.size();) {
        const size_t dot = std::min(host.find(L'.', i), host.size());
        if (dot > i) labels.push_back(host.substr(i, dot - i));
        i = dot + 1;
    }
    if (labels.empty()) return {};
    size_t take = std::min<size_t>(2, labels.size());
    if (labels.size() >= 3) {
        static constexpr std::wstring_view kSecondLevel[] = {L"co", L"com", L"org", L"net", L"ac", L"gov", L"edu"};
        const std::wstring second = lower(labels[labels.size() - 2]);
        if (std::find(std::begin(kSecondLevel), std::end(kSecondLevel), second) != std::end(kSecondLevel)) take = 3;
    }
    std::wstring site;
    for (size_t k = labels.size() - take; k < labels.size(); ++k) {
        if (!site.empty()) site += L" dot ";
        site += labels[k];
    }
    return lower(site);
}

struct Link { size_t end = 0; std::wstring_view host; };

// [A-Za-z0-9._%+-]+ @ a domain whose last label is 2 or more letters; the local part starts at t[i].
bool email_at(std::wstring_view t, size_t i, Link& link) {
    if (!is_local_char(t[i]) || (i > 0 && is_local_char(t[i - 1]))) return false;
    size_t at = i;
    while (at < t.size() && is_local_char(t[at])) ++at;
    if (at >= t.size() || t[at] != L'@') return false;
    size_t end = at + 1;
    while (end < t.size() && (is_label_char(t[end]) || t[end] == L'.')) ++end;
    while (end > at + 1 && (t[end - 1] == L'.' || t[end - 1] == L'-')) --end;   // a full stop after the address
    const std::wstring_view domain = t.substr(at + 1, end - at - 1);
    const size_t dot = domain.rfind(L'.');
    if (dot == std::wstring_view::npos || dot == 0) return false;
    const std::wstring_view tld = domain.substr(dot + 1);
    if (tld.size() < 2 || !std::all_of(tld.begin(), tld.end(), is_ascii_letter)) return false;
    link.end = end;
    link.host = domain;
    return true;
}

// label(.label)+ at the start of a word, the last label a known top-level domain in one case and not glued to "://",
// then a path, the end, whitespace or punctuation.
bool bare_domain_at(std::wstring_view t, size_t i, Link& link) {
    if (!is_label_char(t[i]) || !word_start(t, i)) return false;
    size_t end = i, last = i, labels = 0;
    for (;;) {
        last = end;
        while (end < t.size() && is_label_char(t[end])) ++end;
        ++labels;
        if (end + 1 < t.size() && t[end] == L'.' && is_label_char(t[end + 1])) {
            ++end;
            continue;
        }
        break;
    }
    const std::wstring_view tld = t.substr(last, end - last);   // letters only once it is a known one
    if (labels < 2 || !known_top_level_domain(tld)) return false;
    if (t.substr(end).starts_with(L"://")) return false;         // "here.https://x.y": the address starts after the dot
    const bool lower_case = std::all_of(tld.begin(), tld.end(), [](wchar_t c) { return c >= L'a'; });
    const bool upper_case = std::all_of(tld.begin(), tld.end(), [](wchar_t c) { return c <= L'Z'; });
    if (!lower_case && !upper_case) return false;   // "It ends.In time", "Go.To": a missing space, not a site
    link.host = t.substr(i, end - i);
    if (end < t.size() && t[end] == L'/') end = token_end(t, i);
    else if (end < t.size() && !is_text_space(t[end]) && !ends_domain(t[end])) return false;
    link.end = end;
    return true;
}

bool link_at(std::wstring_view t, size_t i, Link& link) {
    if (free_start(t, i, true)) {
        for (const std::wstring_view scheme : {std::wstring_view(L"https://"), std::wstring_view(L"http://")}) {
            if (!starts_with_nocase(t, i, scheme)) continue;
            link.end = token_end(t, i);
            link.host = host_at(t, i + scheme.size(), link.end);
            return true;
        }
    }
    if (free_start(t, i, false) && starts_with_nocase(t, i, L"www.") && i + 4 < t.size() && is_alnum(t[i + 4])) {
        link.end = token_end(t, i);
        link.host = host_at(t, i, link.end);
        return true;
    }
    return email_at(t, i, link) || bare_domain_at(t, i, link);
}

// ---- replacements and the swear filter ----

struct Pattern { std::wstring upper; std::wstring_view to; bool whole_word; };

// The pass apply_replacements and apply_censor share: longest pattern first (stable), one left-to-right pass.
std::wstring replace_patterns(std::wstring_view text, std::vector<Pattern>& patterns) {
    if (patterns.empty() || text.empty()) return std::wstring(text);
    std::stable_sort(patterns.begin(), patterns.end(), [](const Pattern& a, const Pattern& b) { return a.upper.size() > b.upper.size(); });
    const std::wstring up = upper(text);
    const size_t n = text.size();
    std::wstring out;
    out.reserve(n);
    for (size_t i = 0; i < n;) {
        const Pattern* hit = nullptr;
        for (const Pattern& p : patterns) {
            const size_t len = p.upper.size();
            if (len > n - i || up[i] != p.upper[0] || up.compare(i, len, p.upper) != 0) continue;
            if (p.whole_word && ((i > 0 && is_alnum(text[i - 1])) || (i + len < n && is_alnum(text[i + len])))) continue;
            hit = &p;
            break;
        }
        if (hit) {
            out += hit->to;
            i += hit->upper.size();
        } else {
            out += text[i++];
        }
    }
    return out;
}

// ---- symbol runs ----

bool is_high_surrogate(wchar_t c) { return c >= 0xD800 && c <= 0xDBFF; }
bool is_low_surrogate(wchar_t c) { return c >= 0xDC00 && c <= 0xDFFF; }

// The code point at t[i] and its length in UTF-16 units: 2 for a surrogate pair, else 1 (a lone surrogate is one).
char32_t code_point_at(std::wstring_view t, size_t i, size_t& length) {
    if (is_high_surrogate(t[i]) && i + 1 < t.size() && is_low_surrogate(t[i + 1])) {
        length = 2;
        return 0x10000 + ((static_cast<char32_t>(t[i]) - 0xD800) << 10) + (static_cast<char32_t>(t[i + 1]) - 0xDC00);
    }
    length = 1;
    return t[i];
}

// Neither whitespace nor a letter or digit. GetStringTypeW classes UTF-16 units, so beyond U+FFFF (every surrogate is
// just C1_DEFINED) only the emoji and pictograph blocks count as symbols.
bool is_symbol(char32_t cp) {
    if (cp > 0xFFFF) return cp >= 0x1F000 && cp <= 0x1FAFF;
    const auto c = static_cast<wchar_t>(cp);
    return !is_text_space(c) && !is_alnum(c);
}

// What belongs to the character before it: a combining mark (no letter, digit or space class; nonspacing or a vowel
// sign: diacritics, VS1-VS16, the keycap U+20E3), ZWNJ, ZWJ, an emoji skin tone, a tag or VS17-VS256.
bool extends_character(char32_t cp) {
    if (cp > 0xFFFF) return (cp >= 0x1F3FB && cp <= 0x1F3FF) || (cp >= 0xE0020 && cp <= 0xE007F) || (cp >= 0xE0100 && cp <= 0xE01EF);
    if (cp == 0x200C || cp == 0x200D) return true;
    if (cp < 0x0300) return false;   // the combining marks start at U+0300
    const auto c = static_cast<wchar_t>(cp);
    WORD type1 = 0, type3 = 0;
    return GetStringTypeW(CT_CTYPE1, &c, 1, &type1) && (type1 & (C1_ALPHA | C1_DIGIT | C1_SPACE)) == 0 &&
           GetStringTypeW(CT_CTYPE3, &c, 1, &type3) && (type3 & (C3_NONSPACING | C3_VOWELMARK)) != 0;
}

bool is_regional_indicator(char32_t cp) { return cp >= 0x1F1E6 && cp <= 0x1F1FF; }

// The character that starts at t[i] (text_rules.h, trim_symbol_runs): one past its end, and whether it is a symbol.
struct Character { size_t end = 0; bool symbol = false; };

Character character_at(std::wstring_view t, size_t i) {
    size_t length = 0;
    const char32_t first = code_point_at(t, i, length);
    Character c{i + length, is_symbol(first)};
    if (is_regional_indicator(first) && c.end < t.size()) {   // two regional indicators are one flag
        const char32_t second = code_point_at(t, c.end, length);
        if (is_regional_indicator(second)) c.end += length;
    }
    while (c.end < t.size()) {
        const char32_t next = code_point_at(t, c.end, length);
        if (!extends_character(next)) break;
        c.end += length;
        if (next == 0x200D && c.symbol && c.end < t.size()) {   // an emoji ZWJ sequence goes on with the symbol after the ZWJ
            const char32_t joined = code_point_at(t, c.end, length);
            if (is_symbol(joined) && !extends_character(joined)) c.end += length;
        }
    }
    return c;
}

} // namespace

const std::vector<std::wstring>& default_censor_words() {
    static const std::vector<std::wstring> words(std::begin(kDefaultCensorWords), std::end(kDefaultCensorWords));
    return words;
}

std::wstring number_to_words(int value) {
    const bool negative = value < 0;
    const unsigned magnitude = negative ? 0u - static_cast<unsigned>(value) : static_cast<unsigned>(value);
    std::wstring w = magnitude < 100 ? small_number_words(magnitude) : speak_digits(std::to_wstring(magnitude));
    return negative ? L"minus " + w : w;
}

std::wstring speak_digits(std::wstring_view digits) {
    std::wstring w;
    for (const wchar_t c : digits) {
        if (!is_ascii_digit(c)) continue;
        if (!w.empty()) w += L' ';
        w += kOnes[digit_value(c)];
    }
    return w;
}

std::wstring three_digit_words(std::wstring_view d3) {
    if (d3.size() != 3 || !std::all_of(d3.begin(), d3.end(), is_ascii_digit) || d3[0] == L'0') return speak_digits(d3);
    std::wstring w = kOnes[digit_value(d3[0])];
    const unsigned tens = digit_value(d3[1]), units = digit_value(d3[2]);
    if (tens == 0 && units == 0) return w + L" hundred";
    if (tens == 0) return w + L" oh " + kOnes[units];
    return w + L' ' + small_number_words(tens * 10 + units);
}

std::wstring rewrite_numbers(std::wstring_view text) {
    std::wstring out;
    size_t copied = 0;   // text[copied, ...) is not in out yet
    for (size_t i = 0; i < text.size();) {
        if (!is_ascii_digit(text[i])) {
            ++i;
            continue;
        }
        std::vector<NumberGroup> chain{read_group(text, i)};   // groups joined by a '-' with a digit on each side
        while (chain.back().end + 1 < text.size() && text[chain.back().end] == L'-' && is_ascii_digit(text[chain.back().end + 1]))
            chain.push_back(read_group(text, chain.back().end + 1));
        const size_t end = chain.back().end;
        const bool minus = i > 0 && text[i - 1] == L'-' && (i == 1 || is_text_space(text[i - 2]) || text[i - 2] == L'(');
        const size_t begin = minus ? i - 1 : i;
        const bool readable = std::all_of(chain.begin(), chain.end(), [](const NumberGroup& g) { return g.readable; });
        const bool alone = (begin == 0 || !blocks_number_after(text[begin - 1])) && (end == text.size() || !blocks_number(text[end]));
        if (readable && alone) {
            const bool by_digit = std::any_of(chain.begin(), chain.end(), [](const NumberGroup& g) { return g.integer.size() >= 4; });
            out.append(text.substr(copied, begin - copied));
            if (minus) out += L"minus ";
            for (size_t k = 0; k < chain.size(); ++k) {
                if (k > 0) out += L'-';
                out += group_words(chain[k], by_digit);
            }
            copied = end;
        }
        i = end;
    }
    out.append(text.substr(copied));
    return out;
}

std::wstring rewrite_links(std::wstring_view text, LinkMode mode) {
    if (mode == LinkMode::Full) return std::wstring(text);
    std::wstring out;
    size_t copied = 0;
    for (size_t i = 0; i < text.size();) {
        Link link;
        if (!link_at(text, i, link)) {
            ++i;
            continue;
        }
        size_t keep = i;               // text[copied, keep) goes out before what the link becomes
        size_t resume = link.end;
        if (mode == LinkMode::Skip) {  // one adjacent space goes with it: the one before, else the one after
            if (i > copied && is_text_space(text[i - 1])) --keep;
            else if (link.end < text.size() && is_text_space(text[link.end])) ++resume;
        }
        out.append(text.substr(copied, keep - copied));
        if (mode == LinkMode::Site) {
            const std::wstring site = site_name(link.host);
            out += site.empty() ? std::wstring(L"link") : L"link to " + site;
        } else if (mode == LinkMode::Link) {
            out += L"link";
        }
        copied = i = resume;
    }
    out.append(text.substr(copied));
    return out;
}

std::wstring trim_symbol_runs(std::wstring_view text, size_t keep) {
    std::wstring out;
    out.reserve(text.size());
    size_t run = 0;   // the symbols of the run so far, this one included
    for (size_t i = 0; i < text.size();) {
        const Character c = character_at(text, i);
        run = c.symbol ? run + 1 : 0;
        if (run <= keep) out.append(text.substr(i, c.end - i));
        i = c.end;
    }
    return out;
}

std::wstring apply_replacements(std::wstring_view text, const std::vector<Replacement>& rules) {
    std::vector<Pattern> patterns;
    for (const Replacement& r : rules)
        if (!r.from.empty()) patterns.push_back({upper(r.from), r.to, r.whole_word});
    return replace_patterns(text, patterns);
}

std::wstring apply_censor(std::wstring_view text, const std::vector<std::wstring>& words, std::wstring_view replacement) {
    std::vector<Pattern> patterns;
    for (const std::wstring& w : words)
        if (!w.empty()) patterns.push_back({upper(w), replacement, true});
    return replace_patterns(text, patterns);
}

std::wstring apply_text_rules(std::wstring_view text, const TextRules& rules, bool english_voice) {
    std::wstring said = rewrite_links(text, rules.links);
    if (rules.symbols) said = trim_symbol_runs(said);
    said = apply_replacements(said, rules.replacements);
    if (rules.censor_enabled) {
        const std::vector<std::wstring>& words = rules.censor_words.empty() ? default_censor_words() : rules.censor_words;
        said = apply_censor(said, words, rules.censor_replacement.empty() ? std::wstring_view(L"bleep") : std::wstring_view(rules.censor_replacement));
    }
    if (english_voice && rules.numbers) said = rewrite_numbers(said);
    return said;
}

} // namespace piper_sapi
