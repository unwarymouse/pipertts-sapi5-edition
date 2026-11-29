#include "voice_config.h"
#include <fstream>
#include <limits>
#include <json.hpp>
#include "utf.h"

namespace piper_sapi {

namespace {
using json = nlohmann::json;

const json* member(const json& parent, const char* key) {
    if (!parent.is_object()) return nullptr;
    const auto it = parent.find(key);
    return it == parent.end() ? nullptr : &*it;
}

bool read_int(const json* v, int& out) {   // a number that fits an int; anything else counts as missing
    if (!v || !v->is_number()) return false;
    const double d = v->get<double>();
    if (!(d >= std::numeric_limits<int>::min() && d <= std::numeric_limits<int>::max())) return false;
    out = static_cast<int>(d);
    return true;
}

void read_string(const json* v, std::string& out) {
    if (v && v->is_string()) out = v->get<std::string>();
}

// length_scale, noise_scale, noise_w: missing, not a number, NaN or <= 0 keeps the default.
void read_scale(const json* v, float& out) {
    if (!v || !v->is_number()) return;
    const double d = v->get<double>();
    if (d > 0.0 && d <= std::numeric_limits<float>::max()) out = static_cast<float>(d);
}
} // namespace

bool load_voice_config(const std::filesystem::path& json_path, VoiceConfig& out, std::string& error) {
    try {
        const std::string name = to_utf8(json_path.native());
        std::ifstream in(json_path, std::ios::binary);
        if (!in) { error = "cannot open " + name; return false; }
        const json j = json::parse(in, nullptr, false);
        if (j.is_discarded()) { error = "invalid JSON in " + name; return false; }

        VoiceConfig c;
        const json* audio = member(j, "audio");
        if (!audio || !read_int(member(*audio, "sample_rate"), c.sample_rate) || c.sample_rate <= 0) {
            error = "no audio.sample_rate in " + name;
            return false;
        }
        read_string(member(*audio, "quality"), c.quality);
        // The largest voice in the catalogue has 2,306 speakers; a larger number than kMaxSpeakers is a damaged file,
        // and the settings window would list every one of them.
        constexpr int kMaxSpeakers = 10000;
        if (int n = 0; read_int(member(j, "num_speakers"), n) && n >= 1 && n <= kMaxSpeakers) c.num_speakers = n;
        if (const json* map = member(j, "speaker_id_map"); map && map->is_object()) {
            for (const auto& item : map->items()) {
                if (int id = 0; read_int(&item.value(), id)) c.speaker_id_map[item.key()] = id;
            }
        }
        if (const json* language = member(j, "language")) {
            read_string(member(*language, "code"), c.language_code);
            read_string(member(*language, "family"), c.language_family);
        }
        read_string(member(j, "phoneme_type"), c.phoneme_type);
        if (const json* espeak = member(j, "espeak")) read_string(member(*espeak, "voice"), c.espeak_voice);
        read_string(member(j, "dataset"), c.dataset);
        if (const json* inference = member(j, "inference")) {
            read_scale(member(*inference, "length_scale"), c.length_scale);
            read_scale(member(*inference, "noise_scale"), c.noise_scale);
            read_scale(member(*inference, "noise_w"), c.noise_w);
        }
        out = std::move(c);
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool phoneme_type_supported(const std::string& phoneme_type) {
    return phoneme_type.empty() || phoneme_type == "espeak" || phoneme_type == "text";
}

} // namespace piper_sapi
