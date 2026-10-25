#pragma once
#include <filesystem>
#include <map>
#include <string>

namespace piper_sapi {

struct VoiceConfig {
    int sample_rate = 22050;
    int num_speakers = 1;
    std::map<std::string, int> speaker_id_map;   // name -> id (empty for single-speaker voices)
    std::string language_code;    // "en_GB" (missing in some old voices)
    std::string language_family;  // "en"
    std::string phoneme_type;     // "" (old voices = espeak), "espeak", "text", "pinyin", ...
    std::string espeak_voice;     // "en-gb-x-rp"
    std::string dataset;          // "northern_english_male"
    std::string quality;          // "medium"
    float length_scale = 1.0f, noise_scale = 0.667f, noise_w = 0.8f;
};

// Reads a Piper *.onnx.json. Missing optional keys keep their defaults; a missing file, invalid JSON,
// or a missing audio.sample_rate fails with a one-line error.
bool load_voice_config(const std::filesystem::path& json_path, VoiceConfig& out, std::string& error);
bool phoneme_type_supported(const std::string& phoneme_type);   // "", "espeak", "text"

} // namespace piper_sapi
