# Dark Theme for the Settings Window (1.1) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Read `2026-10-25-piper-sapi5-voice.md` for the global constraints and file map; everything there applies here.

**Goal:** `PiperVoiceSettings.exe` follows the Windows app mode: dark when "Choose your app mode" is Dark, light otherwise, never when High Contrast is on; no new user setting.

**Architecture:** one new module `src/settings/theme.{h,cpp}` holds the decision, the palette, the uxtheme/DWM plumbing and the painting helpers; every dialog procedure (main dialog, Voice page, Speech text page, download dialog, Replacement dialog, Swear words dialog) calls `theme::apply(hwnd)` once after creation and forwards `WM_CTLCOLOR*`, `WM_NOTIFY` (`NM_CUSTOMDRAW` for trackbars and list-view headers), `WM_DRAWITEM` (tab items) and `WM_SETTINGCHANGE` to it. Spec §3.3a.

**Tech Stack:** Win32 (uxtheme.lib, dwmapi.lib, comctl32), C++20, the existing doctest unit tests and the `--selftest` mode.

## Global Constraints

- Standard controls only; names, roles, values and keyboard behaviour unchanged; text contrast ≥ 7:1 on its background.
- Palette (spec §3.3a): window `#202020`, controls `#2B2B2B`, borders `#3C3C3C`, text `#F0F0F0`, disabled text `#9A9A9A`, selection `#0A5BBF` with white text, slider channel `#3C3C3C`, thumb `#C8C8C8`.
- Decision: `AppsUseLightTheme == 0` → dark; High Contrast active → always light (system colours untouched); `--theme light|dark|auto` override (default auto); live switch on `WM_SETTINGCHANGE` / `ImmersiveColorSet`.
- Undocumented uxtheme ordinals (135, 133, 104, 136) resolved with `GetProcAddress` by ordinal, used only on build ≥ 18362, every call null-checked; failures degrade to "dark paint, light chrome", never to an error.
- Message boxes keep the system look. No new files outside `src/settings/`, `tests/unit/`, docs.
- Version becomes `1.1.0` (VERSION, README "What's new" line, HANDOFF). Commit trailer `Co-Authored-By: Claude Fable 5.1 <noreply@anthropic.com>`.

---

### Task 12: Dark theme following the Windows app mode

**Files:**
- Create: `src/settings/theme.h`, `src/settings/theme.cpp`, `tests/unit/test_theme.cpp`
- Modify: `src/settings/main.cpp` (`--theme` option, `theme::init`), `src/settings/main_dialog.cpp` (apply + forward messages + self-test checks), `src/settings/voice_page.cpp`, `src/settings/text_page.cpp`, `src/settings/download_dialog.cpp` (apply + forward), `src/settings/settings.rc` (tab control gets `TCS_OWNERDRAWFIXED`; nothing else), `src/settings/CMakeLists.txt` (link `uxtheme dwmapi`), `tests/CMakeLists.txt` (x64: `theme.cpp` + `test_theme.cpp` as sources of `unit_tests`; link `uxtheme dwmapi` there too), `VERSION` → `1.1.0`, `README.md` (a "What's new in 1.1.0" line: dark theme follows Windows; High Contrast respected; `--theme` override), `HANDOFF.md` (state table + a checklist item: switch Windows to Dark, open the window, both tabs, the download dialog; then High Contrast on → the window uses the system colours).
- As built (2026-10-26, `.superpowers/sdd/review-task12-report.md`): `settings.rc` is unchanged (`TCS_OWNERDRAWFIXED` is set at run time in dark mode only, since in the template it makes the light window classic); VERSION, README and HANDOFF moved to the release step; check boxes, group boxes, spin buttons, disabled labels, list headers, multi-line edit borders and the pages' background are painted by the theme module itself because Windows 10 has no dark classes for them (spec §3.3a describes the result).

**Interfaces:**

`src/settings/theme.h`:
```cpp
#pragma once
#include <windows.h>

namespace piper_sapi::settings::theme {

enum class Mode { Auto, Light, Dark };

struct Palette {
    COLORREF window = RGB(0x20, 0x20, 0x20);
    COLORREF control = RGB(0x2B, 0x2B, 0x2B);
    COLORREF border = RGB(0x3C, 0x3C, 0x3C);
    COLORREF text = RGB(0xF0, 0xF0, 0xF0);
    COLORREF disabled_text = RGB(0x9A, 0x9A, 0x9A);
    COLORREF selection = RGB(0x0A, 0x5B, 0xBF);
    COLORREF selection_text = RGB(0xFF, 0xFF, 0xFF);
    COLORREF slider_channel = RGB(0x3C, 0x3C, 0x3C);
    COLORREF slider_thumb = RGB(0xC8, 0xC8, 0xC8);
};

// Pure decision (unit-tested): apps_use_light_theme = the registry DWORD (nullopt when absent),
// high_contrast = SPI_GETHIGHCONTRAST flag. Dark only when mode is Dark, or Auto with the value 0 and no high contrast;
// high contrast always wins (light).
bool should_use_dark(Mode mode, std::optional<unsigned long> apps_use_light_theme, bool high_contrast);
bool read_apps_use_light_theme(std::optional<unsigned long>& value);   // HKCU\...\Themes\Personalize
bool high_contrast_active();

void init(Mode mode);                 // once per process before the first dialog: stores the mode, calls SetPreferredAppMode when available
bool dark_active();                   // the current decision (re-evaluated by refresh())
void refresh();                       // re-evaluate after WM_SETTINGCHANGE; callers then re-apply
const Palette& palette();

// Applies the theme to a dialog and all its children (idempotent; call after creation and after refresh()):
// title bar attribute, AllowDarkModeForWindow, SetWindowTheme per class, list-view colours, progress colours,
// tab control owner-draw items, and subclassing of trackbars/list-view headers for NM_CUSTOMDRAW if needed.
// In light mode it restores the defaults for everything it touched.
void apply(HWND dialog);

// Message helpers for dialog procedures. Each returns true and sets *result when it handled the message
// (dark mode only); otherwise returns false and the dialog proceeds as before.
bool on_ctlcolor(HWND dialog, UINT msg, WPARAM wparam, LPARAM lparam, INT_PTR* result);     // WM_CTLCOLORDLG/STATIC/BTN/EDIT/LISTBOX
bool on_notify(HWND dialog, LPARAM lparam, INT_PTR* result);                                 // NM_CUSTOMDRAW: trackbars, list-view headers
bool on_drawitem(HWND dialog, LPARAM lparam);                                                // tab control items
bool on_setting_change(HWND dialog, LPARAM lparam);                                          // "ImmersiveColorSet" -> refresh + apply + redraw; true when it did

} // namespace piper_sapi::settings::theme
```

- [ ] **Step 1: Write the failing unit test**

`tests/unit/test_theme.cpp`:
```cpp
#include <doctest.h>
#include <optional>
#include "theme.h"
using namespace piper_sapi::settings::theme;

TEST_CASE("dark only when Windows apps are dark, never under high contrast") {
    CHECK(should_use_dark(Mode::Auto, 0ul, false));
    CHECK_FALSE(should_use_dark(Mode::Auto, 1ul, false));
    CHECK_FALSE(should_use_dark(Mode::Auto, std::nullopt, false));   // value absent: Windows default is light
    CHECK_FALSE(should_use_dark(Mode::Auto, 0ul, true));             // high contrast wins
    CHECK(should_use_dark(Mode::Dark, 1ul, false));
    CHECK_FALSE(should_use_dark(Mode::Dark, 1ul, true));
    CHECK_FALSE(should_use_dark(Mode::Light, 0ul, false));
}

TEST_CASE("palette contrast: text on window and control backgrounds is at least 7:1") {
    auto luminance = [](COLORREF c) {
        auto lin = [](int v) { double s = v / 255.0; return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4); };
        return 0.2126 * lin(GetRValue(c)) + 0.7152 * lin(GetGValue(c)) + 0.0722 * lin(GetBValue(c));
    };
    auto contrast = [&](COLORREF a, COLORREF b) { double la = luminance(a), lb = luminance(b); if (la < lb) std::swap(la, lb); return (la + 0.05) / (lb + 0.05); };
    const Palette& p = palette();
    CHECK(contrast(p.text, p.window) >= 7.0);
    CHECK(contrast(p.text, p.control) >= 7.0);
    CHECK(contrast(p.selection_text, p.selection) >= 4.5);
    CHECK(contrast(p.disabled_text, p.window) >= 3.0);
}

TEST_CASE("registry and high-contrast probes do not fail") {
    std::optional<unsigned long> v;
    read_apps_use_light_theme(v);     // either outcome is fine on a test machine
    (void)high_contrast_active();
}
```

- [ ] **Step 2: Build to see it fail, then implement `theme.cpp`**

Implementation notes:
- `init(mode)`: store the mode; if `dark_active()`, resolve `uxtheme.dll` ordinal 135 (`SetPreferredAppMode`, enum value `AllowDark = 1`) and 104 (`RefreshImmersiveColorPolicyState`) on build ≥ 18362 (`RtlGetVersion` or `GetVersionEx`-free: read the build from `GetProcAddress(ntdll, "RtlGetVersion")`), call them; keep the function pointers for `apply`.
- `apply(hwnd)`: `DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &on, sizeof on)` with a fallback to attribute 19 when 20 fails; `AllowDarkModeForWindow(hwnd, on)` (ordinal 133) when available; `EnumChildWindows`: by class name (`GetClassNameW`): `Button` (push/check/radio/group: group boxes → `SetWindowTheme(h, L"", L"")` in dark, `nullptr,nullptr` in light; others → `DarkMode_Explorer` / `nullptr`), `Edit` → `DarkMode_Explorer`, `ComboBox` → `DarkMode_CFD`, `SysListView32` → `DarkMode_Explorer` + `LVM_SETBKCOLOR/TEXTCOLOR/TEXTBKCOLOR` (dark) or `CLR_DEFAULT`/`GetSysColor` (light) and its header (`LVM_GETHEADER`) → `DarkMode_ItemsView` + a subclass (`SetWindowSubclass`) only if needed for text colour — prefer handling the header's `NM_CUSTOMDRAW` in `on_notify` (it arrives at the list view's parent, the dialog), `msctls_trackbar32` → nothing (custom draw via `on_notify`), `msctls_progress32` → `SetWindowTheme(h, L"", L"")` + `PBM_SETBKCOLOR`/`PBM_SETBARCOLOR` (dark) or defaults (light), `SysTabControl32` → `SetWindowTheme(h, L"", L"")` in dark (classic drawing so the owner-drawn items and our `WM_CTLCOLOR` background show) and default in light, `msctls_updown32` → `DarkMode_Explorer`, `ScrollBar` → `DarkMode_Explorer`. Child dialogs (`#32770`) are recursed into (the pages). Finally `RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN)`.
- Brushes: two `HBRUSH` (window, control) created once, destroyed at exit.
- `on_ctlcolor`: in dark mode: `WM_CTLCOLORDLG` → window brush; `WM_CTLCOLORSTATIC` (statics, check boxes, radio buttons, read-only edits, group box captions) → `SetTextColor(text or disabled_text when !IsWindowEnabled)`, `SetBkMode(TRANSPARENT)`, return window brush; `WM_CTLCOLORBTN` → window brush; `WM_CTLCOLOREDIT`/`WM_CTLCOLORLISTBOX` → `SetTextColor(text)`, `SetBkColor(control)`, return control brush.
- `on_notify`: `NMHDR* h`; trackbar `NM_CUSTOMDRAW` (`h->code == NM_CUSTOMDRAW` and the control class is `msctls_trackbar32`): `CDDS_PREPAINT` → `CDRF_NOTIFYITEMDRAW`; `CDDS_ITEMPREPAINT` with `dwItemSpec == TBCD_CHANNEL` → fill the rect with `slider_channel` and a 1-px `border` frame, return `CDRF_SKIPDEFAULT`; `TBCD_THUMB` → fill with `slider_thumb` (or `disabled_text` when disabled) rounded by 2 px, return `CDRF_SKIPDEFAULT`; `TBCD_TICS` → `CDRF_DODEFAULT` after `SetTextColor`? Tics are drawn with the pen; return `CDRF_DODEFAULT` (light tics are acceptable) — or skip them; focus rectangle: when the control has focus, draw `DrawFocusRect` around the channel after the thumb (handle in `CDDS_POSTPAINT`, request it with `CDRF_NOTIFYPOSTPAINT`). List-view header `NM_CUSTOMDRAW` (class `SysHeader32`): `CDDS_PREPAINT` → `CDRF_NOTIFYITEMDRAW`; `CDDS_ITEMPREPAINT` → `SetTextColor(text)`, fill the item rect with `control`, draw the text yourself with `DrawTextW` (`DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS`, 6 px padding) and return `CDRF_SKIPDEFAULT`.
- `on_drawitem`: `DRAWITEMSTRUCT` with `CtlType == ODT_TAB`: fill `rcItem` with `control` (selected) or `window` (others), text from `TCM_GETITEM` (`TCIF_TEXT`, 128 chars) in `text`, centred; focus rectangle when `ODS_FOCUS`.
- `on_setting_change`: `lparam` string equals `L"ImmersiveColorSet"` → `refresh()`; `apply(dialog)`; return true.
- Light mode: `apply` sets every class back to defaults (`SetWindowTheme(h, nullptr, nullptr)`, `CLR_DEFAULT`, `PBM_SETBKCOLOR CLR_DEFAULT`); `on_*` return false so the dialogs behave exactly as 1.0.
- High contrast: `dark_active()` is false → nothing touched.

- [ ] **Step 3: Wire the dialogs**

In each dialog procedure: after `WM_INITDIALOG` work: `theme::apply(hwnd)` (the main dialog applies after creating the pages, which recurses into them; the pages' own procs still forward messages for their children). Add to every proc: `case WM_CTLCOLORDLG: case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: { INT_PTR r; if (theme::on_ctlcolor(hwnd, msg, wParam, lParam, &r)) return r; break; }`, `WM_NOTIFY` (before the existing handling: `if (theme::on_notify(hwnd, lParam, &r)) { SetWindowLongPtr(hwnd, DWLP_MSGRESULT, r); return TRUE; }`), `WM_DRAWITEM` (`if (theme::on_drawitem(hwnd, lParam)) return TRUE;`), `WM_SETTINGCHANGE` (main dialog only: `theme::on_setting_change(hwnd, lParam)`; the pages are children, so one `apply` from the main dialog covers them; the download/replacement/word-list dialogs apply themselves at init and also handle `WM_SETTINGCHANGE` while open). `settings.rc`: add `TCS_OWNERDRAWFIXED` to the tab control's style (owner-draw items need it in both modes; in light mode `on_drawitem` returns false so... no: with `TCS_OWNERDRAWFIXED` the control never draws items itself; `on_drawitem` must therefore draw in both modes, using system colours in light mode (`COLOR_BTNFACE`/`COLOR_WINDOWTEXT`, `COLOR_WINDOW` for the selected tab) so light mode looks as before).
- `main.cpp`: parse `--theme light|dark|auto` (default auto; invalid → auto), call `theme::init(mode)` before any dialog; in `--selftest`, run with `--theme dark` forced when the option is absent and add checks: `theme::dark_active()` is true; `on_ctlcolor(WM_CTLCOLORDLG)` returns a brush whose colour (`GetObject` → `LOGBRUSH.lbColor`) equals the palette window colour; the tab control has `TCS_OWNERDRAWFIXED`; a `WM_SETTINGCHANGE` with `L"ImmersiveColorSet"` returns true; and in a second run with `--theme light` (the self-test runs both internally) `dark_active()` is false and `on_ctlcolor` returns false.

- [ ] **Step 4: Verify by eye and by test**

`python build.py build && python build.py test` (unit tests gain 3 cases on x64; self-test gains the theme checks). Stage (`python build.py stage`); the product is installed, so run the staged exe directly: `dist\stage\bin\PiperVoiceSettings.exe --theme dark` and `--theme light`, and once with `--theme auto` after switching Windows to Dark (Settings → Personalization → Colors → "Choose your mode" → Dark; switch back afterwards) and once with High Contrast on (Settings → Accessibility → Contrast themes; switch it off afterwards). If a screenshot tool is available in the session (computer-use MCP), take screenshots of: the Voice tab, the Speech text tab, Get more voices, Replacement, Swear words, each in dark; check text is readable everywhere, sliders and tabs are drawn in the palette, the list header is dark, and nothing is white-on-white. Close the windows afterwards. Then `python build.py test --sapi`? Not needed (engine untouched) — run it anyway once since `stage` was rebuilt: the installed product is unaffected (its own files).

- [ ] **Step 5: Release 1.1.0**

`VERSION` → `1.1.0`; README "What's new in 1.1.0"; HANDOFF state table + checklist item. `python build.py stage && python build.py installer` → `dist\PiperTTS-Setup-1.1.0.exe` + source zip. Elevated `tools\test_installer.ps1 -Force` (upgrades 1.0.0 → 1.1.0 in the repair pass, uninstalls, restores the dev registration); then the final elevated install of 1.1.0 (`/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NOCLOSEAPPLICATIONS`), confirm both PowerShells speak and the Settings button opens the dark window when Windows is dark. Commit: `Settings window: dark theme following the Windows app mode; release 1.1.0`.

---

### Task 13: Symbol-run shortening (user request 2026-10-26)

Spec §3.4a "Symbol runs". Runs after Task 12 (both touch `text_page.cpp`).

**Files:**
- Modify: `src/common/text_rules.h` (`TextRules::symbols = true`; `std::wstring trim_symbol_runs(std::wstring_view text, size_t keep = 3);` and the new step in `apply_text_rules` right after `rewrite_links`), `src/common/text_rules.cpp`, `src/common/lexicon.cpp` (`"symbols"` key, default true, round trip), `src/settings/resource.h` (`IDC_SYMBOLS 1251`), `src/settings/settings.rc` (an `AUTOCHECKBOX "Shorten runs of s&ymbols to three characters (!!!!!! becomes !!!)"` on the Speech text page under the Numbers box; keep the page height), `src/settings/text_page.cpp` (load/read/changed/apply the box), `tests/unit/test_text_rules.cpp`, `tests/unit/test_lexicon.cpp`.
- As built (2026-10-26): the box reads "Shorten runs of &symbols to three characters" (Alt+S; Alt+Y is Apply's, and the "(!!!!!! becomes !!!)" example was dropped as screen-reader noise); a character is a code point plus its extenders; the fix round (`.superpowers/sdd/fix-round-1.1-brief.md`) carries runs across piece cuts, keeps signs glued to digits and treats letters unknown to Windows' character table as letters.

- [ ] **Step 1: Failing tests**

`test_text_rules.cpp`:
```cpp
TEST_CASE("symbol runs longer than three are cut to their first three") {
    CHECK(trim_symbol_runs(L"!@$@$!@!@%$") == L"!@$");
    CHECK(trim_symbol_runs(L"Wow!!!!!! Really???") == L"Wow!!! Really???");
    CHECK(trim_symbol_runs(L"........") == L"...");
    CHECK(trim_symbol_runs(L"<<<<>>>>") == L"<<<");
    CHECK(trim_symbol_runs(L"a - b, c... d!!!") == L"a - b, c... d!!!");          // nothing longer than three
    CHECK(trim_symbol_runs(L"!! !! !!") == L"!! !! !!");                         // whitespace ends a run
    CHECK(trim_symbol_runs(L"\U0001F600\U0001F600\U0001F600\U0001F600\U0001F600") == L"\U0001F600\U0001F600\U0001F600");   // pairs count once
    CHECK(trim_symbol_runs(L"x86 #1 $5") == L"x86 #1 $5");
    CHECK(trim_symbol_runs(L"") .empty());
}
TEST_CASE("apply_text_rules applies the symbol rule after links and before replacements, and the flag turns it off") {
    TextRules rules; rules.replacements = {{L"!!!", L"bang", true}};
    CHECK(apply_text_rules(L"Go!!!!!! now", rules, true) == L"Gobang now");    // hmm: whole-word replacement of "!!!"? see note
    rules.symbols = false;
    CHECK(apply_text_rules(L"Go!!!!!! now", rules, true) == L"Go!!!!!! now");
}
```
Note on the second case: `apply_replacements` matches `from` at word boundaries where boundaries are "neither neighbour is a letter or digit"; for `!!!` after `Go` the left neighbour is a letter, so a whole-word rule does not fire. Replace that expectation with a substring rule (`whole_word = false`) → `L"Gobang now"`, and keep the flag-off expectation. `test_lexicon.cpp`: `symbols = false` round-trips; a file without the key loads `true`.

- [ ] **Step 2: Implement**

`trim_symbol_runs`: walk code points (treat a high+low surrogate pair as one unit); a character is "symbol" when it is not whitespace (`is_text_space`/`iswspace`) and `GetStringTypeW(CT_CTYPE1)` reports neither `C1_ALPHA` nor `C1_DIGIT`; count the run; copy the first `keep` units of each run and drop the rest. `apply_text_rules`: `links → (symbols ? trim_symbol_runs : id) → replacements → censor → numbers`. Lexicon: `"symbols"` next to `"numbers"`. UI: the box between Numbers and the bottom of the page.

- [ ] **Step 3: Verify and commit**

`python build.py build && python build.py test` (unit cases +2 on both architectures; self-test unchanged), `python build.py stage`, open `dist\stage\bin\PiperVoiceSettings.exe --theme light`, confirm the box shows and toggles, Speak `Wow!!!!!!!! what????????` with the box on and off and listen for the difference (optional). Commit: `Speech text: shorten symbol runs to three characters (new rule, lexicon flag, settings box)`.
