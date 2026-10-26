#pragma once
#include <cstdint>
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

} // namespace piper_sapi::settings
