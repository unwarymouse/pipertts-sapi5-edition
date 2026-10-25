#pragma once
#include <functional>
#include <string>
#include <vector>
#include "protocol.h"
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
    // exist, reads the config, refuses unsupported phoneme types, then piper_create inside try/catch.
    // One PiperSynth per process, loaded once.
    bool load(const std::wstring& model_path, const std::wstring& config_path, const std::wstring& espeak_data_dir, std::string& error);
    const VoiceConfig& config() const { return config_; }
    std::string piper_version() const;
    // Returns proto::kDoneOk, kDoneCancelled or kDoneError. on_chunk receives 22050 Hz PCM per libpiper chunk.
    uint32_t synthesize(const proto::SynthRequest& req, const std::function<bool()>& cancelled,
                        const std::function<void(std::vector<int16_t>&&, uint32_t)>& on_chunk, std::string& error);
private:
    piper_synthesizer* synth_ = nullptr;
    VoiceConfig config_;
};

} // namespace piper_sapi::host
