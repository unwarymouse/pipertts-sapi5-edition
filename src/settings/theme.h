#pragma once
#include <windows.h>
#include <optional>

// The settings window's dark theme (spec 3.3a): every dialog of PiperVoiceSettings.exe follows the Windows app mode,
// dark when "Choose your app mode" is Dark, light otherwise, and never dark while a High Contrast theme is on. The
// controls stay standard controls; only their colours change (WM_CTLCOLOR*, SetWindowTheme, custom draw), so names,
// roles, values and keyboard behaviour are those of the light window.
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
bool read_apps_use_light_theme(std::optional<unsigned long>& value);   // HKCU\...\Themes\Personalize; false when absent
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
