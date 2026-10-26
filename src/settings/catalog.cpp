// The Piper voice catalogue (voices.json of rhasspy/piper-voices on Hugging Face): parsing, the local names of the
// downloaded files and the download addresses (spec 3.3, "Get more voices"; docs/research/02 section 3).
#include "catalog.h"
#include <windows.h>
#include <algorithm>
#include <iterator>
#include <tuple>
#include <json.hpp>
#include "utf.h"

namespace piper_sapi::settings {

namespace {
using json = nlohmann::json;

// Voices whose phoneme_type needs a phonemizer libpiper 1.8.0 does not have (hebrew, japanese, lithuanian, thai,
// pinyin): <code>-<name>, so every quality of them is hidden.
constexpr const char* kUnsupported[] = {"he_IL-saspeech", "ja_JP-hi_fi_captain", "lt_LT-reginute1", "lt_LT-ingute",
                                        "th_TH-tsync2",   "zh_CN-chaowen",       "zh_CN-xiao_ya"};

const json* member(const json& parent, const char* key) {
    if (!parent.is_object()) return nullptr;
    const auto it = parent.find(key);
    return it == parent.end() ? nullptr : &*it;
}

std::string text_of(const json* value) { return value && value->is_string() ? value->get<std::string>() : std::string(); }

uint64_t size_of(const json* value) {
    if (!value) return 0;
    if (value->is_number_unsigned()) return value->get<uint64_t>();
    if (value->is_number_integer()) return static_cast<uint64_t>(std::max<int64_t>(value->get<int64_t>(), 0));
    return 0;
}

int quality_rank(const std::string& quality) {
    if (quality == "x_low") return 0;
    if (quality == "low") return 1;
    if (quality == "medium") return 2;
    if (quality == "high") return 3;
    return 4;
}

// The kinds of files a voice is made of, by the last part of the catalogue path.
enum class FileKind { Model, Config, Card, Other };
FileKind kind_of(const std::string& path) {
    const std::string name = path.substr(path.rfind('/') + 1);   // npos + 1 == 0: a path without folders
    if (name.ends_with(".onnx.json")) return FileKind::Config;
    if (name.ends_with(".onnx")) return FileKind::Model;
    if (name == "MODEL_CARD") return FileKind::Card;
    return FileKind::Other;
}

// The text in Unicode normalization form D (accents split from their letters); as it is when Windows refuses it.
std::wstring decomposed(const std::wstring& text) {
    if (text.empty()) return text;
    const int length = static_cast<int>(text.size());
    int size = NormalizeString(NormalizationD, text.c_str(), length, nullptr, 0);   // an estimate
    for (int attempt = 0; attempt < 4 && size > 0; ++attempt) {
        std::wstring out(static_cast<size_t>(size), L'\0');
        const int n = NormalizeString(NormalizationD, text.c_str(), length, out.data(), size);
        if (n > 0) {
            out.resize(static_cast<size_t>(n));
            return out;
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) break;
        size = -n;   // a better estimate
    }
    return text;
}

bool parse_voice(const json& entry, CatalogVoice& v) {
    v.key = text_of(member(entry, "key"));
    const json* files = member(entry, "files");
    if (v.key.empty() || !files || !files->is_object()) return false;
    v.name = text_of(member(entry, "name"));
    if (const json* language = member(entry, "language")) {
        v.language_code = text_of(member(*language, "code"));
        v.language_family = text_of(member(*language, "family"));
        v.language_name_english = text_of(member(*language, "name_english"));
        v.country_english = text_of(member(*language, "country_english"));
    }
    v.quality = text_of(member(entry, "quality"));
    if (const json* speakers = member(entry, "num_speakers"); speakers && speakers->is_number_integer()) {
        const int64_t n = speakers->get<int64_t>();
        v.num_speakers = n >= 1 && n <= 1'000'000 ? static_cast<int>(n) : 1;
    }
    bool model = false, config = false;
    for (const auto& item : files->items()) {
        const FileKind kind = kind_of(item.key());
        if (kind == FileKind::Other) continue;   // only what makes up the voice is downloaded
        model = model || kind == FileKind::Model;
        config = config || kind == FileKind::Config;
        CatalogFile f;
        f.path = item.key();
        f.size_bytes = size_of(member(item.value(), "size_bytes"));
        f.md5 = text_of(member(item.value(), "md5_digest"));
        v.total_bytes += f.size_bytes;
        v.files.push_back(std::move(f));
    }
    v.slug = slug_for_key(v.key);
    return model && config;   // without both there is nothing a voices folder could use
}
} // namespace

bool parse_catalog(const std::string& json_text, std::vector<CatalogVoice>& out, std::string& error) {
    try {
        const json catalog = json::parse(json_text, nullptr, false);
        if (catalog.is_discarded()) {
            error = "invalid JSON";
            return false;
        }
        if (!catalog.is_object()) {
            error = "not a voice list";
            return false;
        }
        std::vector<CatalogVoice> voices;
        for (const auto& item : catalog.items()) {
            CatalogVoice v;
            if (parse_voice(item.value(), v)) voices.push_back(std::move(v));
        }
        if (voices.empty()) {
            error = "no voices in the list";
            return false;
        }
        std::sort(voices.begin(), voices.end(), [](const CatalogVoice& a, const CatalogVoice& b) {
            const auto order = [](const CatalogVoice& v) {
                return std::make_tuple(std::cref(v.language_name_english), std::cref(v.country_english), std::cref(v.name),
                                       quality_rank(v.quality), std::cref(v.key));
            };
            return order(a) < order(b);
        });
        out = std::move(voices);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

std::wstring slug_for_key(const std::string& key) {
    std::wstring slug;
    for (const wchar_t c : decomposed(to_utf16(key))) {
        if (c >= 0x0300 && c <= 0x036F) continue;   // a combining mark: the accent of the letter before it
        const bool keep = (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'.' ||
                          c == L'_' || c == L'-';
        slug += keep ? c : L'_';
    }
    return slug;
}

bool catalog_voice_supported(const CatalogVoice& v) {
    const std::string voice = v.key.substr(0, v.key.rfind('-'));   // without the quality
    return std::none_of(std::begin(kUnsupported), std::end(kUnsupported), [&](const char* name) { return voice == name; });
}

std::wstring catalog_file_url(const std::string& path) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    std::wstring url = kCatalogBaseUrl;
    for (const char ch : path) {
        const auto c = static_cast<unsigned char>(ch);
        const bool keep = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' ||
                          c == '_' || c == '~' || c == '/';
        if (keep) {
            url += static_cast<wchar_t>(c);
        } else {
            url += L'%';
            url += static_cast<wchar_t>(kHex[c >> 4]);
            url += static_cast<wchar_t>(kHex[c & 0x0F]);
        }
    }
    return url;
}

std::wstring local_name_for(const CatalogVoice& v, const CatalogFile& f) {
    if (v.slug.empty()) return {};
    switch (kind_of(f.path)) {
        case FileKind::Model: return v.slug + L".onnx";
        case FileKind::Config: return v.slug + L".onnx.json";
        case FileKind::Card: return v.slug + L".MODEL_CARD";
        default: return {};
    }
}

std::vector<std::string> language_families(const std::vector<CatalogVoice>& voices) {
    std::vector<std::string> families;
    for (const CatalogVoice& v : voices)
        if (!v.language_name_english.empty()) families.push_back(v.language_name_english);
    std::sort(families.begin(), families.end());
    families.erase(std::unique(families.begin(), families.end()), families.end());
    return families;
}

} // namespace piper_sapi::settings
