#include <doctest.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include "catalog.h"
#include "downloader.h"
#include "utf.h"

using namespace piper_sapi::settings;

static std::vector<CatalogVoice> load_catalog() {
    std::ifstream in(std::filesystem::path(TEST_REPO_ROOT) / L"tests" / L"data" / L"voices.json", std::ios::binary);
    std::stringstream ss; ss << in.rdbuf();
    std::vector<CatalogVoice> v; std::string err;
    REQUIRE_MESSAGE(parse_catalog(ss.str(), v, err), err);
    return v;
}

TEST_CASE("the catalogue parses and the bundled voice is in it") {
    const auto v = load_catalog();
    CHECK(v.size() >= 150);
    const auto it = std::find_if(v.begin(), v.end(), [](const CatalogVoice& c) { return c.key == "en_GB-northern_english_male-medium"; });
    REQUIRE(it != v.end());
    CHECK(it->name == "northern_english_male"); CHECK(it->language_code == "en_GB"); CHECK(it->language_family == "en");
    CHECK(it->language_name_english == "English"); CHECK(it->country_english == "Great Britain");
    CHECK(it->quality == "medium"); CHECK(it->num_speakers == 1);
    CHECK(it->files.size() == 3);
    const auto onnx = std::find_if(it->files.begin(), it->files.end(), [](const CatalogFile& f) { return f.path.ends_with(".onnx"); });
    REQUIRE(onnx != it->files.end());
    CHECK(onnx->size_bytes == 63201294); CHECK(onnx->md5.size() == 32);
    CHECK(it->total_bytes > onnx->size_bytes);
    CHECK(it->slug == L"en_GB-northern_english_male-medium");
    CHECK(local_name_for(*it, *onnx) == L"en_GB-northern_english_male-medium.onnx");
    CHECK(catalog_file_url(onnx->path) == L"https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_GB/northern_english_male/medium/en_GB-northern_english_male-medium.onnx");
    CHECK(language_families(v).size() >= 30);
    CHECK(std::is_sorted(v.begin(), v.end(), [](const CatalogVoice& a, const CatalogVoice& b) { return a.language_name_english < b.language_name_english; }));
}

TEST_CASE("slugs, deny list, url encoding") {
    CHECK(slug_for_key("pt_PT-tug\xC3\xA3o-medium") == L"pt_PT-tugao-medium");
    CHECK(slug_for_key("a b/c") == L"a_b_c");
    CatalogVoice ok; ok.key = "en_US-amy-medium"; CHECK(catalog_voice_supported(ok));
    CatalogVoice ja; ja.key = "ja_JP-hi_fi_captain-medium"; CHECK_FALSE(catalog_voice_supported(ja));
    CatalogVoice zh; zh.key = "zh_CN-xiao_ya-medium"; CHECK_FALSE(catalog_voice_supported(zh));
    CHECK(catalog_file_url("pt/pt_PT/tug\xC3\xA3o/medium/x.onnx") == L"https://huggingface.co/rhasspy/piper-voices/resolve/main/pt/pt_PT/tug%C3%A3o/medium/x.onnx");
    std::vector<CatalogVoice> bad; std::string err;
    CHECK_FALSE(parse_catalog("{", bad, err));
    CHECK_FALSE(err.empty());
}

TEST_CASE("md5") {
    CHECK(md5_hex("abc", 3) == "900150983cd24fb0d6963f7d28e17f72");
    CHECK(md5_hex("", 0) == "d41d8cd98f00b204e9800998ecf8427e");
}

TEST_CASE("the catalogue's local names, hidden voices and families") {
    const auto v = load_catalog();
    const auto amy = std::find_if(v.begin(), v.end(), [](const CatalogVoice& c) { return c.key == "en_US-amy-low"; });
    REQUIRE(amy != v.end());
    for (const CatalogFile& f : amy->files) {
        const std::wstring local = local_name_for(*amy, f);
        if (f.path.ends_with("/MODEL_CARD")) CHECK(local == L"en_US-amy-low.MODEL_CARD");
        else if (f.path.ends_with(".onnx.json")) CHECK(local == L"en_US-amy-low.onnx.json");
        else CHECK(local == L"en_US-amy-low.onnx");
    }
    CHECK(local_name_for(*amy, CatalogFile{"en/en_US/amy/low/samples/speaker_0.mp3"}) == L"");
    const auto tugao = std::find_if(v.begin(), v.end(), [](const CatalogVoice& c) { return c.key == "pt_PT-tug\xC3\xA3o-medium"; });
    REQUIRE(tugao != v.end());
    CHECK(tugao->slug == L"pt_PT-tugao-medium");
    // The seven voices libpiper 1.8.0 cannot speak are in the catalogue and are the only ones hidden.
    std::vector<std::string> hidden;
    for (const CatalogVoice& c : v)
        if (!catalog_voice_supported(c)) hidden.push_back(c.key);
    std::sort(hidden.begin(), hidden.end());
    CHECK(hidden == std::vector<std::string>{"he_IL-saspeech-medium", "ja_JP-hi_fi_captain-medium", "lt_LT-ingute-medium", "lt_LT-reginute1-medium",
                                             "th_TH-tsync2-medium", "zh_CN-chaowen-medium", "zh_CN-xiao_ya-medium"});
    const auto families = language_families(v);
    CHECK(std::is_sorted(families.begin(), families.end()));
    CHECK(std::adjacent_find(families.begin(), families.end()) == families.end());
    CHECK(std::find(families.begin(), families.end(), "English") != families.end());
}

TEST_CASE("parse_catalog: quality order, incomplete entries, empty lists") {
    const std::string text = R"({
      "xx_XX-b-high": {"key": "xx_XX-b-high", "name": "b", "quality": "high", "num_speakers": 4,
                       "language": {"code": "xx_XX", "family": "xx", "name_english": "Xish", "country_english": "Xland"},
                       "files": {"xx/b/high/xx_XX-b-high.onnx": {"size_bytes": 10, "md5_digest": "00112233445566778899aabbccddeeff"},
                                 "xx/b/high/xx_XX-b-high.onnx.json": {"size_bytes": 3, "md5_digest": "0123"},
                                 "xx/b/high/MODEL_CARD": {"size_bytes": 2, "md5_digest": "ffeeddccbbaa99887766554433221100"},
                                 "xx/b/high/samples/speaker_0.mp3": {"size_bytes": 99, "md5_digest": "4567"}}},
      "xx_XX-b-x_low": {"key": "xx_XX-b-x_low", "name": "b", "quality": "x_low",
                        "language": {"code": "xx_XX", "family": "xx", "name_english": "Xish", "country_english": "Xland"},
                        "files": {"xx/b/x_low/xx_XX-b-x_low.onnx": {"size_bytes": 5, "md5_digest": "0123"},
                                  "xx/b/x_low/xx_XX-b-x_low.onnx.json": {"size_bytes": 1, "md5_digest": "4567"}}},
      "xx_XX-b-medium": {"key": "xx_XX-b-medium", "name": "b", "quality": "medium",
                         "language": {"code": "xx_XX", "family": "xx", "name_english": "Xish", "country_english": "Xland"},
                         "files": {"xx/b/medium/xx_XX-b-medium.onnx": {"size_bytes": 5, "md5_digest": "0123"},
                                   "xx/b/medium/xx_XX-b-medium.onnx.json": {"size_bytes": 1, "md5_digest": "4567"}}},
      "aa_AA-a-low": {"key": "aa_AA-a-low", "name": "a", "quality": "low",
                      "language": {"code": "aa_AA", "family": "aa", "name_english": "Aish", "country_english": "Aland"},
                      "files": {"aa/a/low/aa_AA-a-low.onnx": {"size_bytes": 7, "md5_digest": "4567"},
                                "aa/a/low/aa_AA-a-low.onnx.json": {"size_bytes": 1, "md5_digest": "89ab"}}},
      "no-key": {"name": "c", "files": {"c.onnx": {"size_bytes": 1, "md5_digest": "89ab"}, "c.onnx.json": {"size_bytes": 1, "md5_digest": "cdef"}}},
      "no-files": {"key": "yy_YY-c-low", "name": "c"},
      "no-config": {"key": "zz_ZZ-d-low", "name": "d", "files": {"zz/d/low/zz_ZZ-d-low.onnx": {"size_bytes": 1, "md5_digest": "89ab"}}}
    })";
    std::vector<CatalogVoice> v;
    std::string err;
    REQUIRE_MESSAGE(parse_catalog(text, v, err), err);
    REQUIRE(v.size() == 4);   // skipped: no key, no files, no .onnx.json beside the .onnx
    CHECK(v[0].key == "aa_AA-a-low");
    CHECK(v[1].key == "xx_XX-b-x_low");
    CHECK(v[2].key == "xx_XX-b-medium");
    CHECK(v[3].key == "xx_XX-b-high");
    CHECK(v[3].num_speakers == 4);
    CHECK(v[3].files.size() == 3);   // the sample is no part of the voice
    CHECK(v[3].total_bytes == 15);
    CHECK(v[1].num_speakers == 1);
    CHECK(language_families(v) == std::vector<std::string>{"Aish", "Xish"});
    v.clear();
    CHECK_FALSE(parse_catalog("{}", v, err));   // no voices: not a catalogue
    CHECK(err == "no voices in the list");
    CHECK_FALSE(parse_catalog("[1, 2]", v, err));
    CHECK(v.empty());
}

// The live catalogue and two small files of the bundled voice through WinHTTP. Needs the internet, so it runs only
// when PIPER_SAPI_NETWORK_TESTS is set.
TEST_CASE("network: the live catalogue and the bundled voice's small files") {
    if (GetEnvironmentVariableW(L"PIPER_SAPI_NETWORK_TESTS", nullptr, 0) == 0) {
        MESSAGE("skipped: set PIPER_SAPI_NETWORK_TESTS=1 to run the network test");
        return;
    }
    Downloader downloader;
    std::string body;
    std::wstring error;
    const Downloader::Result fetched = downloader.fetch_to_memory(kCatalogUrl, body, error);
    REQUIRE_MESSAGE(fetched == Downloader::Result::Ok, piper_sapi::to_utf8(error));
    std::vector<CatalogVoice> v;
    std::string parse_error;
    REQUIRE_MESSAGE(parse_catalog(body, v, parse_error), parse_error);
    CHECK(v.size() >= 150);
    MESSAGE("live catalogue: " << body.size() << " bytes, " << v.size() << " voices");
    const auto it = std::find_if(v.begin(), v.end(), [](const CatalogVoice& c) { return c.key == "en_GB-northern_english_male-medium"; });
    REQUIRE(it != v.end());
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"dl";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    int fetched_files = 0;
    for (const CatalogFile& f : it->files) {
        if (f.path.ends_with(".onnx")) continue;   // the 63 MB model stays on the server
        const auto dest = dir / local_name_for(*it, f);
        error.clear();
        const Downloader::Result r = downloader.fetch_to_file(catalog_file_url(f.path), dest.wstring(), f.md5, {}, error);
        CHECK_MESSAGE(r == Downloader::Result::Ok, piper_sapi::to_utf8(error));
        CHECK(std::filesystem::file_size(dest) == f.size_bytes);
        CHECK_FALSE(std::filesystem::exists(dest.wstring() + L".part"));
        ++fetched_files;
    }
    CHECK(fetched_files == 2);
    // A wrong digest: the file is refused and nothing stays behind.
    const CatalogFile& card = *std::find_if(it->files.begin(), it->files.end(), [](const CatalogFile& f) { return f.path.ends_with("/MODEL_CARD"); });
    const auto damaged = dir / L"damaged.MODEL_CARD";
    CHECK(downloader.fetch_to_file(catalog_file_url(card.path), damaged.wstring(), std::string(32, '0'), {}, error) == Downloader::Result::ChecksumMismatch);
    CHECK_FALSE(std::filesystem::exists(damaged));
    CHECK_FALSE(std::filesystem::exists(damaged.wstring() + L".part"));
    // A cancel from the progress callback: Cancelled, nothing stays behind.
    const auto cancelled = dir / L"cancelled.MODEL_CARD";
    CHECK(downloader.fetch_to_file(catalog_file_url(card.path), cancelled.wstring(), card.md5, [](uint64_t, uint64_t) { return false; }, error) ==
          Downloader::Result::Cancelled);
    CHECK_FALSE(std::filesystem::exists(cancelled));
    CHECK_FALSE(std::filesystem::exists(cancelled.wstring() + L".part"));
    // A file the server does not have: HttpError with the status code.
    error.clear();
    CHECK(downloader.fetch_to_memory(catalog_file_url("no/such/file.onnx.json"), body, error, 10000) == Downloader::Result::HttpError);
    CHECK(error == L"HTTP 404");
    std::filesystem::remove_all(dir);
}
