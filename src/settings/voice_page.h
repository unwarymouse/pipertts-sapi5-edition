#pragma once
#include <windows.h>
#include <functional>
#include <string>
#include <vector>
#include "settings.h"
#include "voice_test.h"
#include "voices_model.h"

namespace piper_sapi::settings {

struct DialogContext;

// The Voice tab (spec 3.3 items 1-4, the volume boost and 3.3b's buttons): the installed voices, speaker, speed, volume
// boost and the advanced values, and Test voice, Refresh and Add voice from zip. A child dialog (IDD_PAGE_VOICE) of the
// main dialog; it stores the user's settings at ctx.settings_key. Adding and removing voices changes the voices folder
// at once; everything else waits for apply().
class VoicePage {
public:
    struct Events {
        std::function<void()> changed;                     // a control changed: the main dialog recomputes Apply
        std::function<void(const std::wstring&)> status;   // a line for the status bar
        std::function<std::wstring()> test_sentence;   // Test voice pressed: the main dialog ends a Speak still running and gives the Test group's sentence
    };
    // `ctx` must outlive the page.
    HWND create(HINSTANCE instance, HWND parent, const DialogContext& ctx, Events events);
    HWND hwnd() const { return hwnd_; }
    // Scans the voices folder and reads the stored settings into the controls; problems are appended to `problems`.
    void load(std::vector<std::wstring>& problems);
    // What keeps the active voice from starting, judged by its files in the voices folder (looked at now): empty when
    // its model and config are there. The window's voice check starts a host only then.
    std::wstring files_problem() const;
    UserSettings read() const;                // the settings as the controls show them
    bool changed() const { return !(read() == saved_); }
    bool apply(std::wstring& error);          // writes the settings when they differ from the stored ones
    const std::wstring& active_id() const { return active_id_; }
    std::wstring active_name() const;         // the active voice's display name; its id when it is not installed
    void stop_test();                         // ends a running Test voice: "Test stopped." (Stop, Speak, Remove voice)
    size_t last_test_samples() const { return last_test_samples_; }   // of the last test that ended (the self-test)
    bool test_running() const { return tester_.running(); }   // a Test voice started and not ended yet (the self-test)

private:
    static INT_PTR CALLBACK proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    void init_controls();
    INT_PTR on_command(int id, int code);
    INT_PTR on_notify(const NMHDR* header);
    void on_scroll(HWND control);
    void fill_list(const std::wstring& select_id);
    void reload_voices(const std::wstring& select_id);   // scans the voices folder again, then fill_list
    void mark_active();
    void show_active(int speaker_id);   // the speaker combo and the noise sliders for the active voice
    void fill_speakers(const InstalledVoice* voice, int speaker_id);
    void show_voice_noise();
    void update_noise_controls();
    void show_speed();
    void show_boost();
    void update_buttons();
    void use_selected();
    void get_voices();
    void add_voice();
    void remove_selected();
    void open_folder();
    void test_selected();
    void refresh();
    void add_zip();
    void on_test_done(WPARAM generation);
    int selected_index() const;
    int current_speaker() const;
    bool removable(const std::wstring& id) const;
    const InstalledVoice* find(const std::wstring& id) const;
    const VoiceConfig& active_config() const;
    std::wstring list_name(const InstalledVoice& voice) const;
    HWND item(int id) const { return GetDlgItem(hwnd_, id); }

    const DialogContext* ctx_ = nullptr;
    Events events_;
    HWND hwnd_ = nullptr;
    std::vector<InstalledVoice> voices_;    // in list order: row i shows voices_[i]
    UserSettings saved_;                    // as stored, ActiveVoice resolved to the voice it stands for
    std::wstring active_id_;                // the voice the settings will name
    VoiceTester tester_;                    // Test voice
    std::wstring testing_name_;             // the display name of the voice the test speaks with
    size_t last_test_samples_ = 0;
};

} // namespace piper_sapi::settings
