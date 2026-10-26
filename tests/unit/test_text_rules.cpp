#include <doctest.h>
#include <algorithm>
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

// The cases below pin the decisions taken where the brief left the rule open (Task 11 answers).

TEST_CASE("hyphen chains read digit by digit only when one group has four or more digits") {
    CHECK(rewrite_numbers(L"pages 10-20") == L"pages ten-twenty");
    CHECK(rewrite_numbers(L"pages 100-200") == L"pages one hundred-two hundred");
    CHECK(rewrite_numbers(L"Call 1-800-555-1234") == L"Call one-eight zero zero-five five five-one two three four");
    CHECK(rewrite_numbers(L"On 2026-10-25") == L"On two zero two six-one zero-two five");
    CHECK(rewrite_numbers(L"ages 18-25.") == L"ages eighteen-twenty five.");
    CHECK(rewrite_numbers(L"COVID-19 and x-5") == L"COVID-nineteen and x-five");   // a '-' after a letter is a hyphen
    CHECK(rewrite_numbers(L"(-5) and -12") == L"(minus five) and minus twelve");
}
TEST_CASE("a currency sign or '#' right before a number leaves it to the voice") {
    CHECK(rewrite_numbers(L"It costs $5 now") == L"It costs $5 now");
    CHECK(rewrite_numbers(L"pay $934 or #12") == L"pay $934 or #12");
    CHECK(rewrite_numbers(L"£20, €100 and ¥500") == L"£20, €100 and ¥500");
    CHECK(rewrite_numbers(L"$3.50 or -$5") == L"$3.50 or -$5");
    CHECK(rewrite_numbers(L"5 $ and # 12") == L"five $ and # twelve");   // only right before the number
    CHECK(rewrite_numbers(L"5$ left") == L"five$ left");                 // after it, as before
}

TEST_CASE("three-digit runs with a leading zero read digit by digit; numbers outside the word range too") {
    CHECK(three_digit_words(L"034") == L"zero three four");
    CHECK(three_digit_words(L"007") == L"zero zero seven");
    CHECK(three_digit_words(L"000") == L"zero zero zero");
    CHECK(rewrite_numbers(L"Agent 007 here") == L"Agent zero zero seven here");
    CHECK(number_to_words(100) == L"one zero zero");
    CHECK(number_to_words(-120) == L"minus one two zero");
}
TEST_CASE("digit runs glued by dots or commas that are neither decimals nor thousands are left to espeak-ng") {
    CHECK(rewrite_numbers(L"version 1.2.3 at 192.168.1.1") == L"version 1.2.3 at 192.168.1.1");
    CHECK(rewrite_numbers(L"pi 3,14 or 1,2345 or 1,2,3") == L"pi 3,14 or 1,2345 or 1,2,3");
    CHECK(rewrite_numbers(L"total 12,345.67 and -0.5") == L"total one two three four five point six seven and minus zero point five");
    CHECK(rewrite_numbers(L"see 1/2 or 10/25/2026") == L"see 1/2 or 10/25/2026");
}
TEST_CASE("a scheme-less domain is a link only at the start of a word, never with a mixed-case last label") {
    CHECK(rewrite_links(L"It ends.Then more", LinkMode::Site) == L"It ends.Then more");
    CHECK(rewrite_links(L"Hello Mr.Smith", LinkMode::Site) == L"Hello Mr.Smith");
    CHECK(rewrite_links(L"open C:\\dir\\file.txt now", LinkMode::Site) == L"open C:\\dir\\file.txt now");
    CHECK(rewrite_links(L"open readme.txt now", LinkMode::Site) == L"open readme.txt now");   // a file name, not a site
    CHECK(rewrite_links(L"It ends.In time", LinkMode::Site) == L"It ends.In time");           // a known ending, mixed case
    CHECK(rewrite_links(L"Shop at AMAZON.COM today", LinkMode::Site) == L"Shop at link to amazon dot com today");
    CHECK(rewrite_links(L"Read (news.bbc.co.uk/sport).", LinkMode::Site) == L"Read (link to bbc dot co dot uk).");
    CHECK(rewrite_links(L"e.g. U.S.A. and a.m.", LinkMode::Site) == L"e.g. U.S.A. and a.m.");
}
TEST_CASE("a scheme-less name needs a known top-level domain: file names and words joined by a dot stay text") {
    CHECK(rewrite_links(L"report.pdf", LinkMode::Site) == L"report.pdf");
    CHECK(rewrite_links(L"setup.exe", LinkMode::Site) == L"setup.exe");
    CHECK(rewrite_links(L"index.html", LinkMode::Site) == L"index.html");
    CHECK(rewrite_links(L"Node.js", LinkMode::Site) == L"Node.js");
    CHECK(rewrite_links(L"home.then slept", LinkMode::Site) == L"home.then slept");
    CHECK(rewrite_links(L"Hello.world", LinkMode::Site) == L"Hello.world");
    CHECK(rewrite_links(L"ok.thanks", LinkMode::Site) == L"ok.thanks");
    CHECK(rewrite_links(L"Look here.https://x.y", LinkMode::Site) == L"Look here.link to x dot y");   // the address starts after the dot
    CHECK(rewrite_links(L"Open my.app://settings", LinkMode::Site) == L"Open my.app://settings");     // a known ending glued to "://"
    CHECK(rewrite_links(L"example.com", LinkMode::Site) == L"link to example dot com");
    CHECK(rewrite_links(L"github.io", LinkMode::Site) == L"link to github dot io");
    CHECK(rewrite_links(L"bbc.co.uk", LinkMode::Site) == L"link to bbc dot co dot uk");
    CHECK(rewrite_links(L"https://example.zip/x", LinkMode::Site) == L"link to example dot zip");     // a scheme: any ending
    CHECK(rewrite_links(L"www.example.md", LinkMode::Site) == L"link to example dot md");             // www.: any ending
}
TEST_CASE("links: modes at the edges, hosts with a user or a port, any case") {
    CHECK(rewrite_links(L"https://a.b/c now", LinkMode::Skip) == L"now");
    CHECK(rewrite_links(L"https://a.b/c", LinkMode::Skip).empty());
    CHECK(rewrite_links(L"See https://a.b/c.", LinkMode::Skip) == L"See.");
    CHECK(rewrite_links(L"write to bob@example.org.", LinkMode::Link) == L"write to link.");
    CHECK(rewrite_links(L"at http://user@host.example.com:8080/x?y", LinkMode::Site) == L"at link to example dot com");
    CHECK(rewrite_links(L"HTTPS://GitHub.COM/x", LinkMode::Site) == L"link to github dot com");
    CHECK(rewrite_links(L"xhttps://a.b/c", LinkMode::Site) == L"xhttps://a.b/c");   // glued to a word: not a link
}
TEST_CASE("replacements: empty from ignored, each source span once, longest first") {
    CHECK(apply_replacements(L"abc", {{L"", L"x", false}}) == L"abc");
    CHECK(apply_replacements(L"aaa", {{L"a", L"aa", false}}) == L"aaaaaa");
    CHECK(apply_replacements(L"New York, new york", {{L"york", L"Y", true}, {L"new york", L"N Y", true}}) == L"N Y, N Y");
}
TEST_CASE("text rules: the default censor list, a custom list and the bleep fallback") {
    for (const std::wstring& w : default_censor_words())
        CHECK(std::none_of(w.begin(), w.end(), [](wchar_t c) { return c >= L'A' && c <= L'Z'; }));
    TextRules rules;
    rules.censor_replacement.clear();
    CHECK(apply_text_rules(L"oh shit", rules, true) == L"oh bleep");   // an empty replacement word says "bleep"
    rules.censor_words = {L"darn"};
    rules.censor_replacement = L"beep";
    CHECK(apply_text_rules(L"darn this shit", rules, true) == L"beep this shit");   // a custom list replaces the default one
}
TEST_CASE("the default censor list leaves ordinary words alone and holds the usual forms") {
    const std::vector<std::wstring>& list = default_censor_words();
    CHECK(apply_censor(L"a pin prick", list, L"bleep") == L"a pin prick");
    CHECK(apply_censor(L"a chink in the armour", list, L"bleep") == L"a chink in the armour");
    CHECK(apply_censor(L"spic and span", list, L"bleep") == L"spic and span");
    CHECK(apply_censor(L"the pussy cat", list, L"bleep") == L"the pussy cat");
    CHECK(apply_censor(L"whores and sluts", list, L"bleep") == L"bleep and bleep");   // each whole word, one replacement word
    CHECK(apply_censor(L"motherfuckers, fuckers, fuckin cocksuckers, dickheads, twats, wankers, cunts, retards", list, L"bleep")
          == L"bleep, bleep, bleep bleep, bleep, bleep, bleep, bleep, bleep");
    CHECK(apply_censor(L"shit's", list, L"bleep") == L"bleep's");                     // a possessive keeps its 's
    CHECK(apply_text_rules(L"whores and sluts", TextRules{}, true) == L"bleep and bleep");
}
TEST_CASE("whole words and case beyond ASCII") {
    const std::vector<Replacement> cafe = {{L"caf\u00e9", L"coffee", true}};
    CHECK(apply_replacements(L"CAF\u00c9 au lait", cafe) == L"coffee au lait");   // CharUpperBuffW: E acute matches its capital
    CHECK(apply_replacements(L"caf\u00e9s", cafe) == L"caf\u00e9s");               // "s" after it: not the whole word
}
