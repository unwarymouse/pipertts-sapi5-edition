#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace piper_sapi::settings {

constexpr wchar_t kCatalogUrl[] = L"https://huggingface.co/rhasspy/piper-voices/resolve/main/voices.json";
constexpr wchar_t kCatalogBaseUrl[] = L"https://huggingface.co/rhasspy/piper-voices/resolve/main/";

struct CatalogFile { std::string path; uint64_t size_bytes = 0; std::string md5; };
struct CatalogVoice {
    std::string key;                 // "en_GB-northern_english_male-medium"
    std::string name;                // "northern_english_male"
    std::string language_code, language_family, language_name_english, country_english;
    std::string quality;             // x_low, low, medium, high
    int num_speakers = 1;
    std::vector<CatalogFile> files;  // the .onnx, .onnx.json and MODEL_CARD entries
    uint64_t total_bytes = 0;
    std::wstring slug;               // ASCII-safe local id (see slug_for_key)
};

bool parse_catalog(const std::string& json_text, std::vector<CatalogVoice>& out, std::string& error);  // sorted by language_name_english, country_english, name, quality rank
// Local id for a catalogue key: Unicode NFD, combining marks dropped, every remaining character outside
// [A-Za-z0-9._-] replaced by '_'. "pt_PT-tugão-medium" -> "pt_PT-tugao-medium".
std::wstring slug_for_key(const std::string& key);
// Voices whose phonemizer libpiper 1.8.0 lacks (he_IL-saspeech, ja_JP-hi_fi_captain, lt_LT-reginute1,
// lt_LT-ingute, th_TH-tsync2, zh_CN-chaowen, zh_CN-xiao_ya) are hidden.
bool catalog_voice_supported(const CatalogVoice& v);
std::wstring catalog_file_url(const std::string& path);   // kCatalogBaseUrl + path percent-encoded (UTF-8 bytes; A-Z a-z 0-9 - . _ ~ / kept)
// "<slug>.onnx", "<slug>.onnx.json" or "<slug>.MODEL_CARD" by the file's name; other files -> empty.
std::wstring local_name_for(const CatalogVoice& v, const CatalogFile& f);
std::vector<std::string> language_families(const std::vector<CatalogVoice>&);   // sorted unique "name_english" of families, for the filter

} // namespace piper_sapi::settings
