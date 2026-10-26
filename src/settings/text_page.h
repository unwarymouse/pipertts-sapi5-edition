#pragma once
#include <windows.h>
#include <functional>
#include <string>
#include <vector>
#include "text_rules.h"

namespace piper_sapi::settings {

// The Speech text tab (spec 3.4a): replacements, the swear filter, web links, numbers and symbol runs, stored in the
// lexicon file. A child dialog (IDD_PAGE_TEXT) of the main dialog; it also runs the Replacement and Swear words dialogs.
class TextPage {
public:
    struct Events {
        std::function<void()> changed;                     // a control changed: the main dialog recomputes Apply
        std::function<void(const std::wstring&)> status;   // a line for the status bar
    };
    HWND create(HINSTANCE instance, HWND parent, const std::wstring& lexicon_path, Events events);
    HWND hwnd() const { return hwnd_; }
    // Reads the lexicon file into the controls: the defaults when it is missing; a malformed file adds its error to
    // `problems` and the page starts from the defaults (the file stays as it is until a change is applied).
    void load(std::vector<std::wstring>& problems);
    TextRules read() const;                   // the rules as the controls show them
    bool changed() const { return !(read() == saved_); }
    bool apply(std::wstring& error);          // save_lexicon when the rules differ from the file's
    // What the Add dialog does with its result: the rule goes to the end of the list, or replaces the rule for the same
    // text (compared without case), which could never apply after it. A rule without text is ignored.
    void add_replacement(const Replacement& replacement);

private:
    static INT_PTR CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    void init_controls();
    INT_PTR on_command(int id, int code);
    INT_PTR on_notify(const NMHDR* header);
    void fill_list(int select);
    int selected_index() const;
    bool edit_dialog(Replacement& value);
    void add_new();
    void edit_selected();
    void remove_selected();
    void edit_word_list();
    void update_buttons();
    HWND item(int id) const { return GetDlgItem(hwnd_, id); }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    std::wstring path_;
    Events events_;
    TextRules saved_;                          // what the file holds
    std::vector<Replacement> replacements_;    // the list as shown
    std::vector<std::wstring> censor_words_;   // empty = the default list
};

} // namespace piper_sapi::settings
