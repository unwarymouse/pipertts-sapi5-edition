#pragma once
#include <windows.h>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "voice_config.h"

namespace piper_sapi::settings {

struct InstalledVoice {
    std::wstring id;                 // file stem, e.g. en_GB-northern_english_male-medium
    std::wstring onnx_path, config_path, model_card_path;   // model_card_path may be empty
    VoiceConfig config;
    uint64_t size_bytes = 0;         // of the .onnx
    std::wstring display_name;       // "Northern English Male"
    std::wstring language_label;     // "English (United Kingdom)" or the raw code
    std::wstring quality_label;      // "Medium"
};

// Every <id>.onnx in voices_dir that has a readable <id>.onnx.json beside it, sorted by language label then name.
std::vector<InstalledVoice> scan_voices(const std::wstring& voices_dir);
// "en_GB-northern_english_male-medium" -> "Northern English Male"; ids without two dashes -> the id itself.
std::wstring pretty_voice_name(const std::wstring& id);
// "en_GB" -> "English (United Kingdom)" through GetLocaleInfoEx(LOCALE_SLOCALIZEDDISPLAYNAME); unknown -> the code.
std::wstring language_label(const std::string& code);
std::wstring quality_label(const std::string& quality);     // "x_low"->"Very low", "low"->"Low", "medium"->"Medium", "high"->"High"
std::wstring format_size(uint64_t bytes);                   // "63.2 MB"

enum class AddResult { Ok, NoConfig, Unsupported, Exists, CopyFailed };
// Copies <stem>.onnx, <stem>.onnx.json (and MODEL_CARD / <stem>.MODEL_CARD if present) into voices_dir.
AddResult add_voice_from_file(const std::wstring& onnx_path, const std::wstring& voices_dir, std::wstring& new_id, std::wstring& error);
bool remove_voice(const std::wstring& voices_dir, const std::wstring& id, std::wstring& error);   // deletes the files of that id

// Add voice from zip (spec 3.3b). Unpacks `zip_path` with Windows' own tar.exe (%SystemRoot%\System32\tar.exe:
// bsdtar, which reads zip files, in Windows 10 since 1803; CREATE_NO_WINDOW; it refuses ".." paths and strips
// absolute ones; it runs as `tar.exe -x -f -` with the zip on its stdin and the unpack folder as its current
// directory, since it converts paths in its argv through the ANSI code page) into a fresh folder under %TEMP%
// (PiperTTS-unzip-<pid>-<tick>, made deletable and deleted on every path), waits for it through `wait` (true
// when it exited; false: give up, the process is terminated), adds every <stem>.onnx that has <stem>.onnx.json beside
// it, at most three folders deep, with add_voice_from_file (MODEL_CARD or <stem>.MODEL_CARD beside it comes along, as
// there), and deletes the folder. `added`: the ids added, shallowest first. True when at least one voice was added;
// then `error` holds the first refusal's message when some voice of the zip was refused, and is empty when every voice
// found was added.
// False with `error`: "This Windows has no tar.exe to unpack zip files. Unpack the zip yourself and use Add voice
// files...", "The zip file could not be unpacked: <tar's first stderr line, or 'exit code N'>.", "The zip file holds
// no voice: no .onnx file with its .onnx.json beside it.", or the first refusal's message (phoneme type, already
// installed, copy failed) when every voice found was refused.
using ProcessWait = std::function<bool(HANDLE process)>;
bool add_voices_from_zip(const std::wstring& zip_path, const std::wstring& voices_dir, const ProcessWait& wait,
                         std::vector<std::wstring>& added, std::wstring& error);

} // namespace piper_sapi::settings
