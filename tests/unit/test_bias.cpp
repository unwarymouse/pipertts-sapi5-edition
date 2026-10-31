#include <doctest.h>
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include "bias.h"
#include "paths.h"
#include "speak_plan.h"
#include "text_rules.h"

using namespace piper_sapi;

namespace {
BiasDictionary parsed(const char* json) {
    BiasDictionary d;
    std::string err;
    REQUIRE_MESSAGE(parse_bias(json, d, &err), err);
    return d;
}

void write_all(const std::filesystem::path& path, const std::string& text) {
    std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
}
} // namespace

TEST_CASE("bias file parses: terms sorted longest first, case flag, units, patterns") {
    BiasDictionary d; std::string err;
    REQUIRE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[{"from":"IT","to":"I T"},{"from":"btw","to":"by the way"},{"from":"e.g.","to":"for example"}],"units":{"mg":["milligram","milligrams"]},"patterns":["military_time"]})", d, &err));
    REQUIRE(d.terms.size() == 3);
    CHECK(d.terms[0].from == L"e.g."); CHECK(d.terms[0].exact_case == false);
    CHECK(d.terms[1].from == L"btw"); CHECK(d.terms[2].from == L"IT"); CHECK(d.terms[2].exact_case);
    CHECK(d.units.at(L"mg").plural == L"milligrams"); REQUIRE(d.patterns.size() == 1); CHECK(d.patterns[0] == BiasPattern::MilitaryTime);
    CHECK(d.name == L"t"); CHECK(d.title == L"T"); CHECK(d.units.at(L"mg").singular == L"milligram");
    CHECK_FALSE(parse_bias("{", d, &err)); CHECK_FALSE(err.empty());
    CHECK_FALSE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[{"from":"x","to":""}],"units":{},"patterns":[]})", d, &err));
}

// What a malformed file is (bias.h), what is ignored, and which of two equal terms stays.
TEST_CASE("bias file: malformed entries are errors that name them; unknown fields are ignored; the first of two equal terms stays") {
    const std::string head = R"({"name":"t","title":"T","version":1,)";
    const std::pair<std::string, const char*> bad[] = {
        {"[1, 2]", "object"},
        {R"({"name":1,"title":"T","version":1,"terms":[],"units":{},"patterns":[]})", "name"},
        {R"({"name":"t","version":1,"terms":[],"units":{},"patterns":[]})", "title"},
        {R"({"name":"t","title":"T","version":2,"terms":[],"units":{},"patterns":[]})", "version"},
        {head + R"("terms":{},"units":{},"patterns":[]})", "terms"},
        {head + R"("terms":[{"from":"ab","to":"a b"},{"to":"no from"}],"units":{},"patterns":[]})", "terms[1]"},
        {head + R"("terms":[{"from":"","to":"x"}],"units":{},"patterns":[]})", "terms[0]"},
        {head + R"("terms":[7],"units":{},"patterns":[]})", "terms[0]"},
        {head + R"("terms":[],"units":{"mg":["milligram"]},"patterns":[]})", "mg"},
        {head + R"("terms":[],"units":{"mg":["milligram",""]},"patterns":[]})", "mg"},
        {head + R"("terms":[],"units":[],"patterns":[]})", "units"},
        {head + R"("terms":[],"units":{},"patterns":["military"]})", "military"},
        {head + R"("terms":[],"units":{},"patterns":"military_time"})", "patterns"},
    };
    for (const auto& [json, names] : bad) {
        BiasDictionary d = parsed(R"({"name":"x","title":"X","version":1,"terms":[{"from":"ab","to":"a b"}],"units":{},"patterns":[]})");
        std::string err;
        CHECK_MESSAGE(!parse_bias(json, d, &err), json);
        CHECK_MESSAGE(err.find(names) != std::string::npos, (json + " -> " + err));
        CHECK(d.empty());   // nothing of a malformed file is kept
        CHECK(d.name.empty());
    }
    BiasDictionary scratch;
    CHECK_FALSE(parse_bias("{", scratch, nullptr));   // no error text asked for
    const BiasDictionary d = parsed(R"({"name":"t","title":"T","version":1,"future":true,"terms":[{"from":"BP","to":"blood pressure","note":"why"},
        {"from":"bp","to":"any case"},{"from":"BP","to":"bee pee"}],"units":{"mg":["milligram","milligrams"]},"patterns":["money_magnitudes","military_time"]})");
    REQUIRE(d.terms.size() == 2);
    CHECK(d.terms[0].from == L"BP"); CHECK(d.terms[0].to == L"blood pressure");   // the first of the two "BP" entries
    CHECK(d.terms[1].from == L"bp"); CHECK_FALSE(d.terms[1].exact_case);          // another casing is another term, after the exact one
    REQUIRE(d.patterns.size() == 2);
    CHECK(d.patterns[0] == BiasPattern::MoneyMagnitudes); CHECK(d.patterns[1] == BiasPattern::MilitaryTime);   // the file's order
    CHECK_FALSE(d.empty());
    CHECK(BiasDictionary{}.empty());
}

TEST_CASE("bias terms: whole word, case rule, longest first, each span once") {
    BiasDictionary d; std::string err;
    REQUIRE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[{"from":"IT","to":"I T"},{"from":"btw","to":"by the way"},{"from":"e.g.","to":"for example"},{"from":"w/o","to":"without"},{"from":"SQL","to":"sequel"},{"from":"SQL Server","to":"sequel server"}],"units":{},"patterns":[]})", d, &err));
    CHECK(apply_bias_terms(L"IT is it", d) == L"I T is it");
    CHECK(apply_bias_terms(L"BTW btw Btw", d) == L"by the way by the way by the way");
    CHECK(apply_bias_terms(L"see e.g. this w/o that", d) == L"see for example this without that");
    CHECK(apply_bias_terms(L"SQL Server and SQL", d) == L"sequel server and sequel");
    CHECK(apply_bias_terms(L"ITEM bits SQLite", d) == L"ITEM bits SQLite");          // whole words only
}

TEST_CASE("bias terms: neighbours in the original text, punctuation, the output is not searched again") {
    const BiasDictionary d = parsed(R"({"name":"t","title":"T","version":1,"terms":[{"from":"BP","to":"blood pressure"},{"from":"HR","to":"heart rate"},
        {"from":"ab","to":"cd"},{"from":"cd","to":"x"},{"from":".NET","to":"dot net"},{"from":"caf\u00e9","to":"coffee"}],"units":{},"patterns":[]})");
    CHECK(apply_bias_terms(L"BP/HR, (BP) BP.", d) == L"blood pressure/heart rate, (blood pressure) blood pressure.");
    CHECK(apply_bias_terms(L"BP2 2BP xBP BP_x", d) == L"BP2 2BP xBP blood pressure_x");   // a digit or letter touching it: no word
    CHECK(apply_bias_terms(L"ab cd", d) == L"cd x");                                     // "cd" from "ab" is not looked at again
    CHECK(apply_bias_terms(L"ASP.NET and .NET", d) == L"ASP.NET and dot net");            // a letter before the dot
    CHECK(apply_bias_terms(L"CAF\u00C9 caf\u00E9s", d) == L"coffee caf\u00E9s");   // CharUpperBuffW beyond ASCII
    CHECK(apply_bias_terms(L"", d).empty());
    CHECK(apply_bias_terms(L"BP", BiasDictionary{}) == L"BP");
}

TEST_CASE("bias units after numbers") {
    BiasDictionary d; std::string err;
    REQUIRE(parse_bias(R"({"name":"t","title":"T","version":1,"terms":[],"units":{"mg":["milligram","milligrams"],"mL":["millilitre","millilitres"],"GB":["gigabyte","gigabytes"]},"patterns":[]})", d, &err));
    CHECK(apply_bias_units(L"take 5mg now", d) == L"take 5 milligrams now");
    CHECK(apply_bias_units(L"1 mg", d) == L"1 milligram");
    CHECK(apply_bias_units(L"0.5mL and 16GB", d) == L"0.5 millilitres and 16 gigabytes");
    CHECK(apply_bias_units(L"5mgx mg 5 ML", d) == L"5mgx mg 5 ML");
}

TEST_CASE("bias units: what a number is, the space, the longest key, singular only for exactly 1") {
    const BiasDictionary d = parsed(R"({"name":"t","title":"T","version":1,"terms":[],"units":{"km":["kilometre","kilometres"],
        "km/h":["kilometre per hour","kilometres per hour"],"mg":["milligram","milligrams"],"%":["percent","percent"]},"patterns":[]})");
    CHECK(apply_bias_units(L"1mg, 1.0mg, 1.5 mg, 10 mg, 21 mg", d) == L"1 milligram, 1.0 milligrams, 1.5 milligrams, 10 milligrams, 21 milligrams");
    CHECK(apply_bias_units(L"at 60km/h for 2km.", d) == L"at 60 kilometres per hour for 2 kilometres.");   // the longest key first
    CHECK(apply_bias_units(L"x5mg B12mg 5  mg 5mg2", d) == L"x5mg B12mg 5  mg 5mg2");   // glued to a letter, two spaces, a digit after
    CHECK(apply_bias_units(L"2,1mg and 1,000mg", d) == L"2,1 milligrams and 1,000 milligrams");   // the end of a larger number is no 1
    CHECK(apply_bias_units(L"5\u00A0mg 5\u202Fmg 5\u2009mg", d) == L"5 milligrams 5 milligrams 5 milligrams");   // typographic spaces
    CHECK(apply_bias_units(L"(5mg) 5mg/day 50%", d) == L"(5 milligrams) 5 milligrams/day 50 percent");
    CHECK(apply_bias_units(L"5.mg 5.5.5mg", d) == L"5.mg 5.5.5 milligrams");
    CHECK(apply_bias_units(L"", d).empty());
}

TEST_CASE("military time") {
    CHECK(rewrite_military_time(L"meet at 0600") == L"meet at zero six hundred");
    CHECK(rewrite_military_time(L"1430") == L"fourteen thirty");
    CHECK(rewrite_military_time(L"0605") == L"zero six zero five");
    CHECK(rewrite_military_time(L"0015") == L"zero zero fifteen");
    CHECK(rewrite_military_time(L"2359") == L"twenty three fifty nine");
    CHECK(rewrite_military_time(L"0600Z") == L"zero six hundred zulu");
    CHECK(rewrite_military_time(L"0600 hrs") == L"zero six hundred hours");
    CHECK(rewrite_military_time(L"0600hrs, 0700 hours, 0800h") == L"zero six hundred hours, zero seven hundred hours, zero eight hundred hours");
    CHECK(rewrite_military_time(L"2400 1260 600 12345 06:00 1,430 3.1415") == L"2400 1260 600 12345 06:00 1,430 3.1415");
    CHECK(rewrite_military_time(L"in 2026") == L"in twenty twenty six");
}

// Where the brief left the edges open (bias.h): a sentence's full stop or comma may follow, a number glued to a sign,
// a decimal, a time or a date may not; chains read only as ranges.
TEST_CASE("military time: what may touch it, ranges, suffixes in any case") {
    CHECK(rewrite_military_time(L"RTB at 0600. Then 1200, 1300; (1400) 1500: done") ==
          L"RTB at zero six hundred. Then twelve hundred, thirteen hundred; (fourteen hundred) fifteen hundred: done");
    CHECK(rewrite_military_time(L"0000 1000 0001") == L"zero zero hundred ten hundred zero zero zero one");
    CHECK(rewrite_military_time(L"$2000 #1430 No.1430 v:1430 1/1430") == L"$2000 #1430 No.1430 v:1430 1/1430");
    CHECK(rewrite_military_time(L"1430.5 1430,5 1430:00 1430/31 1430% 1430s A1430") == L"1430.5 1430,5 1430:00 1430/31 1430% 1430s A1430");
    CHECK(rewrite_military_time(L"0600-0800 and 0600-0800Z") == L"zero six hundred-zero eight hundred and zero six hundred-zero eight hundred zulu");
    CHECK(rewrite_military_time(L"call 555-1234 or 1-800-555-1234 on 2026-10-31 or 0600-2400") ==
          L"call 555-1234 or 1-800-555-1234 on 2026-10-31 or 0600-2400");
    CHECK(rewrite_military_time(L"0600HRS 0600 Hours 0600z 0600 Z") == L"zero six hundred hours zero six hundred hours zero six hundred zulu zero six hundred zulu");
    CHECK(rewrite_military_time(L"0600 history 0600Zulu 0600  hrs") == L"zero six hundred history 0600Zulu zero six hundred  hrs");
    CHECK(rewrite_military_time(L"0600hrs.") == L"zero six hundred hours.");
    CHECK(rewrite_military_time(L"").empty());
}

TEST_CASE("money magnitudes") {
    CHECK(rewrite_money_magnitudes(L"raised 250K") == L"raised two hundred fifty thousand");
    CHECK(rewrite_money_magnitudes(L"1.5M users") == L"one point five million users");
    CHECK(rewrite_money_magnitudes(L"$1.5M") == L"one point five million dollars");
    CHECK(rewrite_money_magnitudes(L"\u00A310k") == L"ten thousand pounds");
    CHECK(rewrite_money_magnitudes(L"$3bn and \u20AC2M and \u00A5500m") == L"three billion dollars and two million euros and five hundred million yen");
    CHECK(rewrite_money_magnitudes(L"$1M $1K $1T") == L"one million dollars one thousand dollars one trillion dollars");
    CHECK(rewrite_money_magnitudes(L"$2.50 1,250K M&A 5MB 10km") == L"$2.50 1,250K M&A 5MB 10km");
}

TEST_CASE("money magnitudes: every magnitude, decimals, what may touch the token") {
    CHECK(rewrite_money_magnitudes(L"5k 5K 5m 5M 5mm 5MM 5b 5B 5bn 5T") ==
          L"five thousand five thousand five million five million five million five million five billion five billion five billion five trillion");
    CHECK(rewrite_money_magnitudes(L"$105K, $0.5M; 1.25B. 999k") ==
          L"one hundred five thousand dollars, zero point five million dollars; one point two five billion. nine hundred ninety nine thousand");
    CHECK(rewrite_money_magnitudes(L"5t 5Bn 5BN 5kg 5M2 x5M US$5M 1250K 1.2.3M 2,5M 5.M") == L"5t 5Bn 5BN 5kg 5M2 x5M US$5M 1250K 1.2.3M 2,5M 5.M");
    CHECK(rewrite_money_magnitudes(L"(4K) -$2M 4K TV") == L"(four thousand) -two million dollars four thousand TV");
    CHECK(rewrite_money_magnitudes(L"$ 5M 5M$") == L"$ five million five million$");   // the sign glued to the number only
    CHECK(rewrite_money_magnitudes(L"").empty());
}

TEST_CASE("apply_bias: terms, then units, then the patterns the dictionary names") {
    const BiasDictionary d = parsed(R"({"name":"t","title":"T","version":1,"terms":[{"from":"BP","to":"blood pressure"}],
        "units":{"mg":["milligram","milligrams"]},"patterns":["military_time","money_magnitudes"]})");
    CHECK(apply_bias(L"BP at 1430, 5mg, $1.5M", d) == L"blood pressure at fourteen thirty, 5 milligrams, one point five million dollars");
    const BiasDictionary terms_only = parsed(R"({"name":"t","title":"T","version":1,"terms":[{"from":"BP","to":"blood pressure"}],"units":{},"patterns":[]})");
    CHECK(apply_bias(L"BP at 1430, 5mg, $1.5M", terms_only) == L"blood pressure at 1430, 5mg, $1.5M");
    CHECK(apply_bias(L"BP at 1430", BiasDictionary{}) == L"BP at 1430");
}

TEST_CASE("the seven biases, their titles and names read leniently") {
    REQUIRE(bias_names().size() == 7);
    REQUIRE(bias_titles().size() == 7);
    const wchar_t* const names[] = {L"none", L"common", L"computers", L"medical", L"engineering", L"financial", L"military"};
    const wchar_t* const titles[] = {L"None", L"Common", L"Computers", L"Medical", L"Engineering", L"Financial", L"Military"};
    for (size_t i = 0; i < 7; ++i) {
        CHECK(bias_names()[i] == names[i]);
        CHECK(bias_titles()[i] == titles[i]);
        CHECK(normalize_bias_name(names[i]) == names[i]);
        CHECK(normalize_bias_name(titles[i]) == names[i]);
    }
    CHECK(normalize_bias_name(L"MILITARY") == L"military");
    CHECK(normalize_bias_name(L"nonsense") == L"common");
    CHECK(normalize_bias_name(L"") == L"common");
    CHECK(normalize_bias_name(L" medical") == L"common");
    CHECK(bias_file(L"C:\\Program Files\\Piper TTS", L"medical") == L"C:\\Program Files\\Piper TTS\\bias\\medical.json");
}

TEST_CASE("spoken_texts hands the dictionary to every piece") {
    const BiasDictionary d = parsed(R"({"name":"t","title":"T","version":1,"terms":[{"from":"BP","to":"blood pressure"}],"units":{},"patterns":[]})");
    PlanItem item;
    item.text = L"BP 120. BP 90.";
    item.src_length = static_cast<ULONG>(item.text.size());
    const auto steps = build_steps({item}, 200);
    REQUIRE(steps.size() == 2);
    const auto said = spoken_texts(steps, TextRules{}, true, &d);
    CHECK(said[0] == L"blood pressure one twenty.");
    CHECK(said[1] == L"blood pressure ninety.");
    CHECK(spoken_texts(steps, TextRules{}, true)[0] == L"BP one twenty.");
}

TEST_CASE("BiasCache follows the file the lexicon names") {
    const auto install = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"bias_cache";
    std::filesystem::create_directories(install / L"bias");
    const auto medical = install / L"bias" / L"medical.json";
    std::filesystem::remove(medical);
    std::filesystem::remove(install / L"bias" / L"military.json");
    const std::string one = R"({"name":"medical","title":"Medical","version":1,"terms":[{"from":"BP","to":"blood pressure"}],"units":{},"patterns":[]})";
    const std::string two = R"({"name":"medical","title":"Medical","version":1,"terms":[{"from":"BP","to":"blood pressure"},{"from":"HR","to":"heart rate"}],"units":{},"patterns":[]})";
    BiasCache cache;
    std::string problem = "stale";
    CHECK(cache.current(install.wstring(), L"none", problem) == nullptr);
    CHECK(problem.empty());
    CHECK(cache.current(install.wstring(), L"medical", problem) == nullptr);   // no file
    CHECK(problem.find("medical.json") != std::string::npos);
    CHECK(cache.current(install.wstring(), L"medical", problem) == nullptr);
    CHECK(problem.empty());                                                    // said once
    write_all(medical, one);
    const BiasDictionary* d = cache.current(install.wstring(), L"medical", problem);
    REQUIRE(d != nullptr);
    CHECK(problem.empty());
    CHECK(d->terms.size() == 1);
    CHECK(cache.current(install.wstring(), L"Medical", problem) == d);
    Sleep(20);   // so the last-write time differs
    write_all(medical, "{");
    CHECK(cache.current(install.wstring(), L"medical", problem) == nullptr);   // malformed
    CHECK_FALSE(problem.empty());
    CHECK(cache.current(install.wstring(), L"medical", problem) == nullptr);
    CHECK(problem.empty());
    Sleep(20);
    write_all(medical, two);
    d = cache.current(install.wstring(), L"medical", problem);
    REQUIRE(d != nullptr);
    CHECK(d->terms.size() == 2);
    CHECK(cache.current(install.wstring(), L"military", problem) == nullptr);   // another file, not there
    CHECK(problem.find("military.json") != std::string::npos);
    d = cache.current(install.wstring(), L"medical", problem);                  // back again: read again
    REQUIRE(d != nullptr);
    CHECK(d->terms.size() == 2);
    std::filesystem::remove(medical);
    CHECK(cache.current(install.wstring(), L"medical", problem) == nullptr);   // gone
    CHECK_FALSE(problem.empty());
    std::filesystem::remove_all(install);
}
