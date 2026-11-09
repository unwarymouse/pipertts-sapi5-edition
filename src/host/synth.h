#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "protocol.h"
#include "synth_tuning.h"
#include "voice_config.h"

struct piper_synthesizer;

namespace piper_sapi::host {

class PiperSynth {
public:
    PiperSynth() = default;
    ~PiperSynth();
    PiperSynth(const PiperSynth&) = delete;              // owns the synthesizer; freeing it ends espeak-ng
    PiperSynth& operator=(const PiperSynth&) = delete;
    // Loads the delay-loaded piper.dll from beside the exe (a missing DLL is an error here, before any libpiper
    // call), checks the model, config and espeak-ng data (phontab and the other files espeak-ng exits without)
    // exist, reads the config, refuses unsupported phoneme types, then piper_create_with_options inside try/catch, with
    // the thread count and the ONNX Runtime options of `tuning` (spec 3.4b A). One PiperSynth per process, loaded once.
    bool load(const std::wstring& model_path, const std::wstring& config_path, const std::wstring& espeak_data_dir,
              const SynthTuning& tuning, std::string& error);
    const VoiceConfig& config() const { return config_; }
    std::string piper_version() const;
    // Any thread: ends the inference that is running, or the next one, until reset_cancel (spec 3.4b B: libpiper's
    // abort, polled by ONNX Runtime, frees the worker within 100 ms). Nothing before the load, nor with a piper.dll
    // that has no cancel (cancel_supported).
    void cancel();
    // The worker, before each job.
    void reset_cancel();
    // After a successful load: whether this piper.dll has piper_synthesize_cancel and piper_synthesize_reset_cancel.
    // A 1.4 piper.dll (unpatched v1.8.0) beside a 1.5 host, until Setup's restart replaces it, has neither: then a
    // cancelled sentence runs to its end, as before 1.5, instead of the delay-loaded call ending the host.
    bool cancel_supported() const { return cancel_fn_ != nullptr && reset_cancel_fn_ != nullptr; }
    // Returns proto::kDoneOk, kDoneCancelled or kDoneError. on_chunk receives 22050 Hz PCM per libpiper chunk. An
    // inference ended by cancel(), or an error while `cancelled` says true, answers kDoneCancelled.
    uint32_t synthesize(const proto::SynthRequest& req, const std::function<bool()>& cancelled,
                        const std::function<void(std::vector<int16_t>&&, uint32_t)>& on_chunk, std::string& error);
private:
    std::atomic<piper_synthesizer*> synth_{nullptr};   // atomic: cancel() may come while the loader thread loads
    // Looked up with GetProcAddress, never through the delay-load thunks; set before synth_ is published.
    void (*cancel_fn_)(piper_synthesizer*) = nullptr;
    void (*reset_cancel_fn_)(piper_synthesizer*) = nullptr;
    VoiceConfig config_;
};

} // namespace piper_sapi::host
