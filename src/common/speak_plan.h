#pragma once
#include <windows.h>
#include <sapiddk.h>
#include <string>
#include <vector>

namespace piper_sapi {

struct PlanItem {
    enum class Kind { Text, Silence, Bookmark } kind = Kind::Text;
    std::wstring text;        // Text: what to synthesize (SpellOut: characters separated by ", " ); Bookmark: the name
    ULONG src_offset = 0;     // Text: ulTextSrcOffset of the fragment
    ULONG src_length = 0;     // Text: ulTextLen of the fragment
    int rate_adj = 0;         // Text: State.RateAdj
    ULONG volume = 100;       // Text: State.Volume (0..100)
    bool spell_out = false;   // Text: no word events, one piece
    ULONG silence_ms = 0;     // Silence
};

// Flattens the fragment list: Speak/Pronounce/Section -> Text (empty text dropped), SpellOut -> Text with
// spell_out, Silence -> Silence(SilenceMSecs), Bookmark -> Bookmark, ParseUnknownTag -> dropped.
std::vector<PlanItem> plan_fragments(const SPVTEXTFRAG* frags);
bool plan_has_speech(const std::vector<PlanItem>& plan);   // any Text with a non-whitespace character, or any Silence

} // namespace piper_sapi
