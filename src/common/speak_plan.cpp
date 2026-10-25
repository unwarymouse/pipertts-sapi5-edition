#include "speak_plan.h"
#include <algorithm>
#include <cwctype>
#include <utility>

namespace piper_sapi {

namespace {
// <spell>: every character but whitespace, joined with ", " so the voice says each one on its own. A surrogate
// pair stays one character.
std::wstring spelled(const std::wstring& text) {
    std::wstring out;
    for (size_t i = 0; i < text.size(); ++i) {
        if (std::iswspace(text[i])) continue;
        if (!out.empty()) out += L", ";
        out += text[i];
        const bool pair = text[i] >= 0xD800 && text[i] <= 0xDBFF && i + 1 < text.size() && text[i + 1] >= 0xDC00 && text[i + 1] <= 0xDFFF;
        if (pair) out += text[++i];
    }
    return out;
}
} // namespace

std::vector<PlanItem> plan_fragments(const SPVTEXTFRAG* frags) {
    std::vector<PlanItem> plan;
    for (const SPVTEXTFRAG* f = frags; f; f = f->pNext) {
        PlanItem item;
        if (f->pTextStart && f->ulTextLen) item.text.assign(f->pTextStart, f->ulTextLen);   // not NUL-terminated
        const SPVACTIONS action = f->State.eAction;
        if (action == SPVA_Speak || action == SPVA_Pronounce || action == SPVA_Section || action == SPVA_SpellOut) {
            // Pronounce: its SAPI phoneme ids are ignored, the enclosed text is spoken.
            if (action == SPVA_SpellOut) {
                item.text = spelled(item.text);
                item.spell_out = true;
            }
            if (item.text.empty()) continue;
            item.kind = PlanItem::Kind::Text;
            item.src_offset = f->ulTextSrcOffset;
            item.src_length = f->ulTextLen;
            item.rate_adj = static_cast<int>(f->State.RateAdj);
            item.volume = std::min<ULONG>(f->State.Volume, 100);
        } else if (action == SPVA_Silence) {
            item.kind = PlanItem::Kind::Silence;
            item.text.clear();
            item.silence_ms = f->State.SilenceMSecs;
        } else if (action == SPVA_Bookmark) {
            item.kind = PlanItem::Kind::Bookmark;   // the fragment text is the bookmark's name
        } else {
            continue;   // SPVA_ParseUnknownTag holds a raw tag: never spoken
        }
        plan.push_back(std::move(item));
    }
    return plan;
}

bool plan_has_speech(const std::vector<PlanItem>& plan) {
    return std::any_of(plan.begin(), plan.end(), [](const PlanItem& item) {
        if (item.kind == PlanItem::Kind::Silence) return true;
        return item.kind == PlanItem::Kind::Text &&
               std::any_of(item.text.begin(), item.text.end(), [](wchar_t c) { return !std::iswspace(c); });
    });
}

} // namespace piper_sapi
