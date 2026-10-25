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
