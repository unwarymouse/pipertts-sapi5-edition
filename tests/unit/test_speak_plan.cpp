#include <doctest.h>
#include <string>
#include "speak_plan.h"

using namespace piper_sapi;

static SPVTEXTFRAG frag(SPVACTIONS action, const wchar_t* text, ULONG offset, SPVTEXTFRAG* next = nullptr) {
    SPVTEXTFRAG f{};
    f.pNext = next; f.State.eAction = action; f.State.Volume = 100; f.State.RateAdj = 0;
    f.pTextStart = text; f.ulTextLen = static_cast<ULONG>(wcslen(text)); f.ulTextSrcOffset = offset;
    return f;
}

TEST_CASE("speak, silence, bookmark and spell-out fragments") {
    SPVTEXTFRAG f4 = frag(SPVA_SpellOut, L"abc", 40);
    SPVTEXTFRAG f3 = frag(SPVA_Bookmark, L"mark42", 30, &f4);
    SPVTEXTFRAG f2 = frag(SPVA_Silence, L"", 20, &f3); f2.State.SilenceMSecs = 250;
    SPVTEXTFRAG f1 = frag(SPVA_Speak, L"Hello there.", 0, &f2); f1.State.RateAdj = 3; f1.State.Volume = 60;
    const auto plan = plan_fragments(&f1);
    REQUIRE(plan.size() == 4);
    CHECK(plan[0].kind == PlanItem::Kind::Text); CHECK(plan[0].text == L"Hello there."); CHECK(plan[0].src_offset == 0);
    CHECK(plan[0].src_length == 12); CHECK(plan[0].rate_adj == 3); CHECK(plan[0].volume == 60); CHECK_FALSE(plan[0].spell_out);
    CHECK(plan[1].kind == PlanItem::Kind::Silence); CHECK(plan[1].silence_ms == 250);
    CHECK(plan[2].kind == PlanItem::Kind::Bookmark); CHECK(plan[2].text == L"mark42");
    CHECK(plan[3].kind == PlanItem::Kind::Text); CHECK(plan[3].spell_out); CHECK(plan[3].text == L"a, b, c");
    CHECK(plan_has_speech(plan));
}

TEST_CASE("empty, whitespace and unknown-tag fragments carry no speech") {
    SPVTEXTFRAG e = frag(SPVA_Speak, L"", 0);
    CHECK(plan_fragments(&e).empty());
    CHECK_FALSE(plan_has_speech(plan_fragments(&e)));
    SPVTEXTFRAG ws = frag(SPVA_Speak, L"   ", 0);
    CHECK_FALSE(plan_has_speech(plan_fragments(&ws)));
    SPVTEXTFRAG unk = frag(SPVA_ParseUnknownTag, L"<foo>", 0);
    CHECK(plan_fragments(&unk).empty());
    SPVTEXTFRAG bm = frag(SPVA_Bookmark, L"only", 0);
    const auto only_bookmark = plan_fragments(&bm);
    CHECK(only_bookmark.size() == 1); CHECK_FALSE(plan_has_speech(only_bookmark));
    CHECK(plan_fragments(nullptr).empty());
}

TEST_CASE("pronounce and section fragments speak their text") {
    SPVTEXTFRAG s = frag(SPVA_Section, L"B", 5);
    SPVTEXTFRAG p = frag(SPVA_Pronounce, L"tomato", 0, &s);
    const auto plan = plan_fragments(&p);
    REQUIRE(plan.size() == 2);
    CHECK(plan[0].text == L"tomato"); CHECK(plan[1].text == L"B"); CHECK(plan[1].src_offset == 5);
}

// build_steps: plan items as plan_fragments makes them. SAPI drops the whitespace right after a tag (measured:
// "<spell>ab<bookmark mark="1"/>  cd  </spell>" gives "ab" and "cd  "), so a fragment after a tag starts at a non-space.
static PlanItem text_item(const wchar_t* text, ULONG src_offset, int rate_adj = 0, ULONG volume = 100) {
    PlanItem item;
    item.kind = PlanItem::Kind::Text; item.text = text; item.src_offset = src_offset;
    item.src_length = static_cast<ULONG>(wcslen(text)); item.rate_adj = rate_adj; item.volume = volume;
    return item;
}
static PlanItem spell_item(const wchar_t* spelled, ULONG src_offset, ULONG src_length) {
    PlanItem item = text_item(spelled, src_offset);
    item.src_length = src_length; item.spell_out = true;
    return item;
}
static PlanItem bookmark_item(const wchar_t* name) { PlanItem item; item.kind = PlanItem::Kind::Bookmark; item.text = name; return item; }
static PlanItem silence_item(ULONG ms) { PlanItem item; item.kind = PlanItem::Kind::Silence; item.silence_ms = ms; return item; }

using Kind = SpeakStep::Kind;

TEST_CASE("build_steps: a bookmark inside a sentence stays inside its piece") {
    // Hello <bookmark mark="a"/> world. Next one.   ("world." starts at 27: the tag spans 6..25)
    const auto steps = build_steps({text_item(L"Hello ", 0), bookmark_item(L"a"), text_item(L"world. Next one.", 27)});
    REQUIRE(steps.size() == 2);
    CHECK(steps[0].kind == Kind::Piece);
    CHECK(steps[0].text == L"Hello world.");
    CHECK(steps[0].src_offset == 0);
    CHECK(steps[0].src_length == 33);              // through "world." (27..32), the tag included
    REQUIRE(steps[0].bookmarks.size() == 1);
    CHECK(steps[0].bookmarks[0].name == L"a");
    CHECK(steps[0].bookmarks[0].char_offset == 6);
    CHECK(steps[0].sentence_end);
    CHECK_FALSE(steps[0].last_in_plan);
    CHECK(steps[1].kind == Kind::Piece);
    CHECK(steps[1].text == L"Next one.");
    CHECK(steps[1].src_offset == 34);
    CHECK(steps[1].src_length == 9);
    CHECK(steps[1].bookmarks.empty());
    CHECK(steps[1].last_in_plan);
    const SourceRange world = source_range(steps[0], 6, 6);   // a word of the second fragment: its own place
    CHECK(world.offset == 27); CHECK(world.length == 6);
    const SourceRange hello = source_range(steps[0], 0, 5);
    CHECK(hello.offset == 0); CHECK(hello.length == 5);
}

TEST_CASE("build_steps: a change of rate or volume starts a new piece") {
    // This is <rate speed="5">fast</rate> text.
    const auto steps = build_steps({text_item(L"This is ", 0), text_item(L"fast", 24, 5), text_item(L"text.", 36)});
    REQUIRE(steps.size() == 3);
    CHECK(steps[0].text == L"This is"); CHECK(steps[0].rate_adj == 0); CHECK_FALSE(steps[0].sentence_end);
    CHECK(steps[1].text == L"fast"); CHECK(steps[1].rate_adj == 5); CHECK_FALSE(steps[1].sentence_end);
    CHECK(steps[1].src_offset == 24); CHECK(steps[1].src_length == 4);
    CHECK(steps[2].text == L"text."); CHECK(steps[2].src_offset == 36); CHECK(steps[2].sentence_end); CHECK(steps[2].last_in_plan);
    const auto loud = build_steps({text_item(L"Quiet ", 0, 0, 40), text_item(L"loud.", 30)});
    REQUIRE(loud.size() == 2);
    CHECK(loud[0].volume == 40); CHECK(loud[1].volume == 100);
    CHECK_FALSE(loud[0].sentence_end);
    const auto ended = build_steps({text_item(L"Done. ", 0), text_item(L"Next.", 20, 3)});   // that run ended a sentence
    REQUIRE(ended.size() == 2);
    CHECK(ended[0].sentence_end);
    const auto line = build_steps({text_item(L"First line\n", 0), text_item(L"Second.", 20, 3)});   // so did this one
    REQUIRE(line.size() == 2);
    CHECK(line[0].sentence_end);
    const auto abbr = build_steps({text_item(L"Ask Dr. ", 0), text_item(L"Smith.", 20, 3)});   // "Dr." ends nothing
    REQUIRE(abbr.size() == 2);
    CHECK_FALSE(abbr[0].sentence_end);
}

TEST_CASE("build_steps: a silence breaks the run and is a step of its own") {
    const auto steps = build_steps({text_item(L"One.", 0), silence_item(300), text_item(L"Two.", 30)});
    REQUIRE(steps.size() == 3);
    CHECK(steps[0].kind == Kind::Piece); CHECK(steps[0].text == L"One."); CHECK_FALSE(steps[0].last_in_plan);
    CHECK(steps[1].kind == Kind::Silence); CHECK(steps[1].silence_ms == 300);
    CHECK(steps[2].kind == Kind::Piece); CHECK(steps[2].text == L"Two."); CHECK(steps[2].src_offset == 30);
    CHECK(steps[2].last_in_plan);
    const auto silences = build_steps({silence_item(100), silence_item(200)});   // no text: silences only
    REQUIRE(silences.size() == 2);
    CHECK(silences[0].kind == Kind::Silence); CHECK(silences[1].silence_ms == 200);
}

TEST_CASE("build_steps: a spelled-out fragment is a piece of its own") {
    // Press <spell>ab</spell> now.
    const auto steps = build_steps({text_item(L"Press ", 0), spell_item(L"a, b", 13, 2), text_item(L"now.", 24)});
    REQUIRE(steps.size() == 3);
    CHECK(steps[0].text == L"Press"); CHECK_FALSE(steps[0].spell_out); CHECK_FALSE(steps[0].sentence_end);
    // A spelled-out piece ends no sentence: no pause after it, the text after it carries its own sentence end.
    CHECK(steps[1].text == L"a, b"); CHECK(steps[1].spell_out); CHECK_FALSE(steps[1].sentence_end);
    CHECK(steps[1].src_offset == 13); CHECK(steps[1].src_length == 2);
    CHECK_FALSE(steps[1].last_in_plan);
    CHECK(steps[2].text == L"now."); CHECK(steps[2].src_offset == 24); CHECK_FALSE(steps[2].spell_out);
    CHECK(steps[2].last_in_plan);
}

TEST_CASE("build_steps: a bookmark after all the text ends the last piece") {
    const auto steps = build_steps({text_item(L"Hello there. ", 0), bookmark_item(L"end")});
    REQUIRE(steps.size() == 1);
    REQUIRE(steps[0].bookmarks.size() == 1);
    CHECK(steps[0].bookmarks[0].name == L"end");
    CHECK(steps[0].bookmarks[0].char_offset == steps[0].text.length());
    const auto tight = build_steps({text_item(L"Hi.", 0), bookmark_item(L"end")});
    REQUIRE(tight.size() == 1);
    REQUIRE(tight[0].bookmarks.size() == 1);
    CHECK(tight[0].bookmarks[0].char_offset == tight[0].text.length());
}

TEST_CASE("build_steps: a plan of bookmarks alone has no steps") {
    CHECK(build_steps({bookmark_item(L"1"), bookmark_item(L"2")}).empty());
    CHECK(build_steps({}).empty());
    CHECK(build_steps({text_item(L"   ", 0), bookmark_item(L"1"), text_item(L"\n", 9)}).empty());
}

TEST_CASE("build_steps: a long run is cut into pieces that do not end sentences") {
    std::wstring longer;
    for (int i = 0; i < 12; ++i) longer += L"this clause has some words in it, ";
    const ULONG tail_offset = static_cast<ULONG>(longer.size()) + 20;
    const auto steps = build_steps({text_item(longer.c_str(), 0), bookmark_item(L"m"), text_item(L"and it ends here.", tail_offset)}, 100);
    REQUIRE(steps.size() >= 4);
    for (size_t i = 0; i + 1 < steps.size(); ++i) {
        CHECK_FALSE(steps[i].sentence_end);
        CHECK(steps[i].text.back() == L',');
        CHECK_FALSE(steps[i].last_in_plan);
    }
    CHECK(steps.back().sentence_end);
    CHECK(steps.back().last_in_plan);
    size_t marks = 0;
    for (const SpeakStep& s : steps) marks += s.bookmarks.size();
    CHECK(marks == 1);
}

TEST_CASE("build_steps: fragments that meet without whitespace get a space, words map to their own fragment") {
    // This is <emph>very</emph> important.   ->  "This is ", "very", "important." (SAPI dropped the space at 25)
    const auto steps = build_steps({text_item(L"This is ", 0), text_item(L"very", 14), text_item(L"important.", 26)});
    REQUIRE(steps.size() == 1);
    CHECK(steps[0].text == L"This is very important.");
    CHECK(steps[0].src_offset == 0); CHECK(steps[0].src_length == 36);
    const SourceRange very = source_range(steps[0], 8, 4);
    CHECK(very.offset == 14); CHECK(very.length == 4);
    const SourceRange important = source_range(steps[0], 13, 10);
    CHECK(important.offset == 26); CHECK(important.length == 10);
    // no space before punctuation that belongs to the word in front of it
    const auto comma = build_steps({text_item(L"It is ", 0), text_item(L"very", 12), text_item(L", really.", 23)});
    REQUIRE(comma.size() == 1);
    CHECK(comma[0].text == L"It is very, really.");
    // a bookmark between them stays before the space
    const auto marked = build_steps({text_item(L"One", 0), bookmark_item(L"b"), text_item(L"two.", 24)});
    REQUIRE(marked.size() == 1);
    CHECK(marked[0].text == L"One two.");
    REQUIRE(marked[0].bookmarks.size() == 1);
    CHECK(marked[0].bookmarks[0].char_offset == 3);
}

TEST_CASE("build_steps: bookmarks between pieces, before the text and around silences") {
    // in the whitespace between two pieces: the start of the next one
    const auto gap = build_steps({text_item(L"One.   ", 0), bookmark_item(L"g"), text_item(L"Two.", 30)});
    REQUIRE(gap.size() == 2);
    CHECK(gap[0].bookmarks.empty());
    REQUIRE(gap[1].bookmarks.size() == 1);
    CHECK(gap[1].bookmarks[0].char_offset == 0);
    // before any text: the first piece at 0
    const auto first = build_steps({bookmark_item(L"s"), text_item(L"  Hello.", 20)});
    REQUIRE(first.size() == 1);
    REQUIRE(first[0].bookmarks.size() == 1);
    CHECK(first[0].bookmarks[0].char_offset == 0);
    // a run without pieces: the next step, here a silence (before it), so it still fires at offset 0
    const auto lead = build_steps({bookmark_item(L"a"), silence_item(300), text_item(L"Hi.", 40)});
    REQUIRE(lead.size() == 2);
    REQUIRE(lead[0].kind == Kind::Silence);
    REQUIRE(lead[0].bookmarks.size() == 1);
    CHECK(lead[0].bookmarks[0].name == L"a");
    CHECK(lead[0].bookmarks[0].char_offset == 0);
    CHECK(lead[1].bookmarks.empty());
    // between two silences: before the second one
    const auto between = build_steps({text_item(L"One.", 0), silence_item(100), bookmark_item(L"b"), silence_item(200), text_item(L"Two.", 60)});
    REQUIRE(between.size() == 4);
    CHECK(between[1].bookmarks.empty());
    REQUIRE(between[2].bookmarks.size() == 1);
    CHECK(between[2].bookmarks[0].char_offset == 0);
    // a bookmark before a silence stays with the piece in front of it, at its end
    const auto before = build_steps({text_item(L"One. ", 0), bookmark_item(L"e"), silence_item(100), text_item(L"Two.", 60)});
    REQUIRE(before.size() == 3);
    REQUIRE(before[0].bookmarks.size() == 1);
    CHECK(before[0].bookmarks[0].char_offset == 4);
    // a run without pieces before a spelled-out piece: that piece at 0
    const auto spell = build_steps({text_item(L"One.", 0), silence_item(100), bookmark_item(L"x"), spell_item(L"a, b", 50, 2)});
    REQUIRE(spell.size() == 3);
    REQUIRE(spell[2].bookmarks.size() == 1);
    CHECK(spell[2].bookmarks[0].char_offset == 0);
    // no step after it: the end of the last step, after a silence
    const auto tail = build_steps({text_item(L"Hi.", 0), silence_item(500), bookmark_item(L"z")});
    REQUIRE(tail.size() == 2);
    REQUIRE(tail[1].bookmarks.size() == 1);
    CHECK(tail[1].bookmarks[0].char_offset == 500);
    // several bookmarks keep their order
    const auto order = build_steps({bookmark_item(L"1"), silence_item(100), bookmark_item(L"2"), text_item(L"Go.", 40), bookmark_item(L"3")});
    REQUIRE(order.size() == 2);
    REQUIRE(order[0].bookmarks.size() == 1);
    CHECK(order[0].bookmarks[0].name == L"1");
    REQUIRE(order[1].bookmarks.size() == 2);
    CHECK(order[1].bookmarks[0].name == L"2"); CHECK(order[1].bookmarks[0].char_offset == 0);
    CHECK(order[1].bookmarks[1].name == L"3"); CHECK(order[1].bookmarks[1].char_offset == 3);
}

// What the pieces say, as the engine works it out (spec 3.4a): a symbol run longer than a piece is cut hard by the
// splitter, and the pieces cut from it keep three symbols in all, not three each ('=' weighs 4, an emoji 8: 50 '=' or
// 25 emoji fill a piece of 200). A cut at a space ends the run as the space does.
TEST_CASE("spoken_texts: a symbol run cut into pieces keeps three symbols in all") {
    const std::wstring equals(80, L'=');
    const auto steps = build_steps({text_item(equals.c_str(), 0)}, 200);
    REQUIRE(steps.size() == 2);
    CHECK(steps[1].src_offset == steps[0].src_offset + steps[0].src_length);   // a hard cut: the second goes on from the first
    const auto said = spoken_texts(steps, TextRules{}, true);
    REQUIRE(said.size() == 2);
    CHECK(said[0] == L"===");
    CHECK(said[1].empty());   // all of it the same run: silent
    std::wstring laughing = L"lol ";
    for (int i = 0; i < 100; ++i) laughing += L"\U0001F602";
    laughing += L" ok";
    const auto emoji = build_steps({text_item(laughing.c_str(), 0)}, 200);
    REQUIRE(emoji.size() == 6);   // "lol", four pieces of 25 emoji, "ok"
    const auto emoji_said = spoken_texts(emoji, TextRules{}, true);
    REQUIRE(emoji_said.size() == 6);
    CHECK(emoji_said[0] == L"lol");
    CHECK(emoji_said[1] == L"\U0001F602\U0001F602\U0001F602");
    CHECK(emoji_said[2].empty());
    CHECK(emoji_said[3].empty());
    CHECK(emoji_said[4].empty());
    CHECK(emoji_said[5] == L"ok");
    // Two runs a space apart, cut at that space: each keeps its own three.
    const std::wstring two = std::wstring(40, L'=') + L" " + std::wstring(40, L'=');
    const auto spaced = build_steps({text_item(two.c_str(), 0)}, 200);
    REQUIRE(spaced.size() == 2);
    const auto spaced_said = spoken_texts(spaced, TextRules{}, true);
    CHECK(spaced_said[0] == L"===");
    CHECK(spaced_said[1] == L"===");
    // The rule off, or a silence between: nothing goes on.
    TextRules off;
    off.symbols = false;
    CHECK(spoken_texts(steps, off, true)[1] == std::wstring(30, L'='));
    const auto broken = build_steps({text_item(L"!!!!", 0), silence_item(100), text_item(L"!!!!", 4)}, 200);
    REQUIRE(broken.size() == 3);
    const auto broken_said = spoken_texts(broken, TextRules{}, true);
    CHECK(broken_said[0] == L"!!!");
    CHECK(broken_said[1].empty());   // the silence says nothing
    CHECK(broken_said[2] == L"!!!");
}

// The 1.2 rules go on across the same hard cuts (spec 3.4a): a run of one letter longer than a piece keeps three letters
// in all, and a word cut in two by the splitter is skipped in both of its pieces ('a' weighs 1: 200 fill a piece).
TEST_CASE("spoken_texts: a letter run and a long word cut into pieces go on from piece to piece") {
    const std::wstring letters(300, L'a');
    const auto steps = build_steps({text_item(letters.c_str(), 0)}, 200);
    REQUIRE(steps.size() == 2);
    CHECK(steps[1].src_offset == steps[0].src_offset + steps[0].src_length);
    const auto said = spoken_texts(steps, TextRules{}, true);
    REQUIRE(said.size() == 2);
    CHECK(said[0] == L"aaa");   // the long-word rule sees what the letter rule left: three letters
    CHECK(said[1].empty());
    // 210 letters, none repeated (the letter rule leaves it to the long-word rule): the 10 after the cut are within the
    // limit on their own and go only because the word goes on from the piece before (review fix, Task 14 m4).
    std::wstring token;
    for (int i = 0; i < 210; ++i) token += i % 2 ? L'y' : L'x';
    const std::wstring ok_token = L"ok " + token + L" done";
    const auto cut = build_steps({text_item(ok_token.c_str(), 0)}, 200);
    REQUIRE(cut.size() == 3);   // "ok" (cut at the space), 200 letters, then 10 letters and " done" (a hard cut)
    CHECK(cut[2].src_offset == cut[1].src_offset + cut[1].src_length);
    CHECK(cut[2].text == token.substr(200) + L" done");
    const auto cut_said = spoken_texts(cut, TextRules{}, true);
    REQUIRE(cut_said.size() == 3);
    CHECK(cut_said[0] == L"ok");
    CHECK(cut_said[1].empty());
    CHECK(cut_said[2] == L" done");   // its last 10 letters go too; the space after them stays ("ok" + " done")
    TextRules words_only;
    words_only.repeated_letters = false;
    const std::wstring ok_letters = L"ok " + letters;
    const auto long_word = build_steps({text_item(ok_letters.c_str(), 0)}, 200);
    REQUIRE(long_word.size() == 3);
    const auto long_said = spoken_texts(long_word, words_only, true);
    CHECK(long_said[0] == L"ok");   // a 300-letter word: skipped in both pieces
    CHECK(long_said[1].empty());
    CHECK(long_said[2].empty());
    const std::wstring ok_210 = L"ok " + std::wstring(210, L'a') + L" ok";
    const auto tail = build_steps({text_item(ok_210.c_str(), 0)}, 200);
    REQUIRE(tail.size() == 3);
    const auto tail_said = spoken_texts(tail, words_only, true);
    CHECK(tail_said[2] == L" ok");   // ten a's after the cut: skipped only through the carry
    // A silence between: each run starts afresh.
    const auto broken = build_steps({text_item(L"aaaa", 0), silence_item(100), text_item(L"aaaa", 4)}, 200);
    REQUIRE(broken.size() == 3);
    const auto broken_said = spoken_texts(broken, TextRules{}, true);
    CHECK(broken_said[0] == L"aaa");
    CHECK(broken_said[2] == L"aaa");
    const auto halves = build_steps({text_item(L"abcdefghijklmno", 0), silence_item(100), text_item(L"pqrstuvwxyzabcd", 15)}, 200);
    REQUIRE(halves.size() == 3);
    const auto halves_said = spoken_texts(halves, TextRules{}, true);
    CHECK(halves_said[0] == L"abcdefghijklmno");   // 15 and 15: no word of 30
    CHECK(halves_said[2] == L"pqrstuvwxyzabcd");
}

TEST_CASE("build_steps: the early cut applies to a Speak's first piece only") {
    const std::wstring a = L"When the download has finished, open the folder and run the installer.";   // 70; cut at 31
    const std::wstring text = a + L" " + a;
    const auto steps = build_steps({text_item(text.c_str(), 0)}, 200, 60, 20);
    REQUIRE(steps.size() == 3);
    CHECK(steps[0].text == L"When the download has finished,"); CHECK_FALSE(steps[0].sentence_end);
    CHECK(steps[0].src_offset == 0); CHECK(steps[0].src_length == 31); CHECK_FALSE(steps[0].last_in_plan);
    CHECK(steps[1].text == L"open the folder and run the installer."); CHECK(steps[1].sentence_end);
    CHECK(steps[1].src_offset == 32); CHECK(steps[1].src_length == 38);
    CHECK(steps[2].text == a); CHECK(steps[2].sentence_end); CHECK(steps[2].last_in_plan);   // the second sentence stays whole
    CHECK(steps[2].src_offset == 71);
    const auto whole = build_steps({text_item(text.c_str(), 0)}, 200, 0, 20);                 // QuickStart off
    REQUIRE(whole.size() == 2); CHECK(whole[0].text == a); CHECK(whole[0].sentence_end);
    CHECK(build_steps({text_item(text.c_str(), 0)}, 200).size() == 2);                        // the default is off
}

TEST_CASE("build_steps: the early cut and what comes before the first text") {
    const std::wstring a = L"When the download has finished, open the folder and run the installer.";
    // A silence is no piece: the text after it is still the first piece.
    const auto after_silence = build_steps({silence_item(200), text_item(a.c_str(), 0)}, 200, 60, 20);
    REQUIRE(after_silence.size() == 3);
    CHECK(after_silence[0].kind == Kind::Silence); CHECK(after_silence[1].text == L"When the download has finished,");
    // A spell-out piece is a piece: the text after it is not cut.
    const auto after_spell = build_steps({spell_item(L"a, b", 0, 2), text_item(a.c_str(), 10)}, 200, 60, 20);
    REQUIRE(after_spell.size() == 2);
    CHECK(after_spell[1].text == a);
    // The last piece of a run that more follows keeps its rule: a cut run's second part ends no sentence when the
    // run did not.
    const std::wstring open = L"When the download has finished, open the folder and run the installer and then";
    const auto run = build_steps({text_item(open.c_str(), 0), spell_item(L"x", 100, 1)}, 200, 60, 20);
    REQUIRE(run.size() == 3);
    CHECK_FALSE(run[0].sentence_end); CHECK_FALSE(run[1].sentence_end);
}

TEST_CASE("build_steps: bookmarks around the early cut") {
    // "When the download has finished," <bookmark a> "open the folder and run the installer." <bookmark b>
    const auto steps = build_steps({text_item(L"When the download has finished,", 0), bookmark_item(L"a"),
                                    text_item(L"open the folder and run the installer.", 50), bookmark_item(L"b")}, 200, 60, 20);
    REQUIRE(steps.size() == 2);
    CHECK(steps[0].text == L"When the download has finished,");
    REQUIRE(steps[0].bookmarks.size() == 1);
    CHECK(steps[0].bookmarks[0].name == L"a"); CHECK(steps[0].bookmarks[0].char_offset == 31);   // at the cut: the end of the first part
    CHECK(steps[1].src_offset == 50);
    REQUIRE(steps[1].bookmarks.size() == 1);
    CHECK(steps[1].bookmarks[0].name == L"b"); CHECK(steps[1].bookmarks[0].char_offset == steps[1].text.size());
}
