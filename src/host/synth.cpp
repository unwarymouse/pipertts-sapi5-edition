#include "synth.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <exception>
#include <piper.h>
#include "paths.h"
#include "resample.h"
#include "utf.h"

namespace piper_sapi::host {

namespace {
// espeak-ng's LoadPhData calls exit(1) when one of these is missing, which would end the host silently.
constexpr const wchar_t* kEspeakCoreFiles[] = {L"phontab", L"phonindex", L"phondata", L"intonations"};

// piper.dll is delay-loaded (src/host/CMakeLists.txt) and loaded here, before any libpiper call, from beside the
// exe: a missing piper.dll or onnxruntime.dll becomes a load error the client hears about, not the loader's modal
// dialog and a host that never exits. The module is never freed; the delay-load thunks resolve into it.
HMODULE load_piper_dll(std::string& error) {
    static HMODULE module = nullptr;
    if (module) return module;
    module = LoadLibraryExW(L"piper.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (module) return module;
    const DWORD code = GetLastError();
    error = "piper.dll, onnxruntime.dll or one of the Visual C++ runtime DLLs they need (msvcp140.dll, msvcp140_1.dll, "
            "vcruntime140.dll, vcruntime140_1.dll) is missing beside PiperSapiHost.exe or cannot be loaded (error " +
            std::to_string(code) + "); running Setup again repairs them";
    return nullptr;
}

// A function of piper.dll by name, or nullptr when this build of it has none.
template <typename Fn>
Fn find_export(HMODULE module, const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(module, name)));
}

// A request value clamped to [lo, hi]; NaN, which std::clamp lets through, gives the voice's default.
float clamp_or(float value, float lo, float hi, float fallback) {
    return std::isnan(value) ? fallback : std::clamp(value, lo, hi);
}
} // namespace

PiperSynth::~PiperSynth() {
    // piper_free also terminates espeak-ng, hence one synthesizer per process, freed at exit
    if (piper_synthesizer* s = synth_.load()) piper_free(s);
}

bool PiperSynth::load(const std::wstring& model_path, const std::wstring& config_path, const std::wstring& espeak_data_dir,
                      const SynthTuning& tuning, std::string& error) {
    if (synth_) { error = "a voice is already loaded"; return false; }
    const HMODULE module = load_piper_dll(error);
    if (!module) return false;
    if (!file_exists(model_path)) { error = "voice model not found: " + to_utf8(model_path); return false; }
    if (!file_exists(config_path)) { error = "voice config not found: " + to_utf8(config_path); return false; }
    for (const wchar_t* name : kEspeakCoreFiles) {
        const std::wstring path = join_path(espeak_data_dir, name);
        if (!file_exists(path)) { error = "espeak-ng data not found: " + to_utf8(path); return false; }
    }
    VoiceConfig config;
    if (!load_voice_config(config_path, config, error)) return false;
    if (!phoneme_type_supported(config.phoneme_type)) {
        error = "this voice needs a phonemizer Piper TTS does not include (phoneme_type \"" + config.phoneme_type + "\")";
        return false;
    }
    // A corrupt model or an unexpected config throws a C++ exception through libpiper's extern "C" API. /EHsc lets
    // the compiler assume extern "C" functions never throw, so these handlers survive only because this block
    // also makes C++ calls that can throw (path_for_libpiper builds std::strings): keep one in it.
    piper_synthesizer* synth = nullptr;
    try {
        piper_create_options options;
        piper_init_create_options(&options);
        const std::string model = path_for_libpiper(model_path), config_file = path_for_libpiper(config_path),
                          espeak = path_for_libpiper(espeak_data_dir);
        options.model_path = model.c_str();
        options.config_path = config_file.c_str();
        options.espeak_data_path = espeak.c_str();
        options.intra_op_num_threads = tuning.threads;
        options.graph_optimization_level = tuning.graph_optimization_level;
        options.enable_cpu_mem_arena = tuning.cpu_mem_arena ? 1 : 0;
        // key, value, ..., NULL; the strings live in `tuning`, which outlives the call
        std::vector<const char*> entries;
        for (const auto& [key, value] : tuning.session_config) { entries.push_back(key.c_str()); entries.push_back(value.c_str()); }
        entries.push_back(nullptr);
        options.session_config = tuning.session_config.empty() ? nullptr : entries.data();
        std::vector<const char*> run_entries;
        for (const auto& [key, value] : tuning.run_config) { run_entries.push_back(key.c_str()); run_entries.push_back(value.c_str()); }
        run_entries.push_back(nullptr);
        options.run_config = tuning.run_config.empty() ? nullptr : run_entries.data();
        synth = piper_create_with_options(&options);
    } catch (const std::exception& e) {
        error = std::string("piper_create failed: ") + e.what();
        return false;
    } catch (...) {
        error = "piper_create failed with an exception";
        return false;
    }
    if (!synth) { error = "piper_create failed"; return false; }
    // The cancel calls came with 1.5's libpiper patch. Setup may leave a 1.4 piper.dll beside this host until its
    // restart, and a delay-loaded call into a DLL that lacks the function raises an exception that ends the host.
    cancel_fn_ = find_export<void (*)(piper_synthesizer*)>(module, "piper_synthesize_cancel");
    reset_cancel_fn_ = find_export<void (*)(piper_synthesizer*)>(module, "piper_synthesize_reset_cancel");
    config_ = std::move(config);
    synth_ = synth;   // published last: cancel() and synthesize() see a synthesizer only once the load is complete
    return true;
}

// Through the pointers load() looked up, never the delay-loaded imports: those would end the host on an old piper.dll.
void PiperSynth::cancel() {
    piper_synthesizer* const s = synth_.load();
    if (s && cancel_supported()) cancel_fn_(s);
}

void PiperSynth::reset_cancel() {
    piper_synthesizer* const s = synth_.load();
    if (s && cancel_supported()) reset_cancel_fn_(s);
}

std::string PiperSynth::piper_version() const {
    const char* version = ::piper_version();   // the libpiper function, not this member
    return version ? version : "";
}

uint32_t PiperSynth::synthesize(const proto::SynthRequest& req, const std::function<bool()>& cancelled,
                                const std::function<void(std::vector<int16_t>&&, uint32_t)>& on_chunk, std::string& error) {
    piper_synthesizer* const synth = synth_.load();
    if (!synth) { error = "no voice loaded"; return proto::kDoneError; }
    piper_synthesize_options opts = piper_default_synthesize_options(synth);
    opts.speaker_id = std::clamp(req.speaker_id, 0, std::max(0, config_.num_speakers - 1));
    opts.length_scale = clamp_or(req.length_scale, 0.25f, 4.0f, opts.length_scale);
    opts.noise_scale = clamp_or(req.noise_scale, 0.0f, 2.0f, opts.noise_scale);
    opts.noise_w_scale = clamp_or(req.noise_w, 0.0f, 2.0f, opts.noise_w_scale);
    // As in load(): /EHsc assumes extern "C" functions never throw, so these handlers catch libpiper's exceptions
    // only because this block also makes C++ calls that can throw (to_pcm16_22050, on_chunk, cancelled): keep one.
    try {
        if (piper_synthesize_start(synth, req.text.c_str(), &opts) != PIPER_OK) { error = "piper_synthesize_start failed"; return proto::kDoneError; }
        uint32_t index = 0;
        int rc = PIPER_OK;
        // The chunk that comes back together with PIPER_DONE carries the last sentence: consume it before stopping.
        do {
            piper_audio_chunk chunk{};
            rc = piper_synthesize_next(synth, &chunk);
            if (rc == PIPER_CANCELLED) return proto::kDoneCancelled;   // cancel() ended the inference
            if (rc < 0) { error = "piper_synthesize_next failed"; return proto::kDoneError; }
            if (chunk.num_samples > 0) on_chunk(to_pcm16_22050(chunk.samples, chunk.num_samples, chunk.sample_rate), index++);
            if (cancelled()) return proto::kDoneCancelled;
            if (chunk.is_last) break;
        } while (rc != PIPER_DONE);
    } catch (const std::exception& e) {
        if (cancelled()) return proto::kDoneCancelled;   // an error while the job is cancelled answers as a cancel
        error = std::string("exception in libpiper: ") + e.what();
        return proto::kDoneError;
    } catch (...) {
        if (cancelled()) return proto::kDoneCancelled;
        error = "exception in libpiper";
        return proto::kDoneError;
    }
    return proto::kDoneOk;
}

} // namespace piper_sapi::host
