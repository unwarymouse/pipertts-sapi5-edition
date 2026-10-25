#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace piper_sapi::proto {

constexpr uint32_t kProtocolVersion = 1;
constexpr uint32_t kOutputSampleRate = 22050;
constexpr uint32_t kMaxPayload = 64u * 1024u * 1024u;
constexpr size_t kHeaderSize = 8;   // u32 payload_length, u32 type, little-endian

enum class MsgType : uint32_t { Hello = 1, HelloOk = 2, Error = 3, Synth = 4, Audio = 5, Done = 6,
                                Cancel = 7, Ping = 8, Pong = 9, Shutdown = 10 };
enum DoneStatus : uint32_t { kDoneOk = 0, kDoneCancelled = 1, kDoneError = 2 };
enum ErrorCode : int32_t { kErrVoiceLoad = 1, kErrBadRequest = 2, kErrSynthesis = 3, kErrShuttingDown = 4 };

struct Frame { MsgType type{}; std::vector<uint8_t> payload; };

struct HelloOk {
    uint32_t protocol_version = kProtocolVersion;
    uint32_t sample_rate_native = 0;   // the model's own rate (output is always kOutputSampleRate)
    uint32_t num_speakers = 1;
    std::string piper_version;         // "1.8.0"
    std::string voice_id;              // file stem
};
struct ErrorMsg { uint32_t request_id = 0; int32_t code = 0; std::string message; };
struct SynthRequest {
    uint32_t request_id = 0; int32_t speaker_id = 0;
    float length_scale = 1.0f; float noise_scale = 0.667f; float noise_w = 0.8f;
    uint32_t flags = 0; std::string text;   // UTF-8, one piece (normally one sentence)
};
struct AudioFrame { uint32_t request_id = 0; uint32_t chunk_index = 0; uint32_t sample_rate = kOutputSampleRate; std::vector<int16_t> pcm; };
struct DoneMsg { uint32_t request_id = 0; uint32_t status = kDoneOk; };

void put_header(uint8_t out[kHeaderSize], MsgType type, uint32_t payload_length);
bool parse_header(const uint8_t in[kHeaderSize], MsgType& type, uint32_t& payload_length);   // false: unknown type or length > kMaxPayload

std::vector<uint8_t> encode_hello();                        // u32 protocol_version
std::vector<uint8_t> encode_hello_ok(const HelloOk&);       // u32 ver, u32 rate, u32 speakers, str piper_version, str voice_id
std::vector<uint8_t> encode_error(const ErrorMsg&);         // u32 request_id, i32 code, str message
std::vector<uint8_t> encode_synth(const SynthRequest&);     // u32 id, i32 speaker, f32 ls, f32 ns, f32 nw, u32 flags, str text
std::vector<uint8_t> encode_audio(const AudioFrame&);       // u32 id, u32 chunk, u32 rate, u32 count, i16[count]
std::vector<uint8_t> encode_done(const DoneMsg&);           // u32 id, u32 status
std::vector<uint8_t> encode_cancel(uint32_t request_id);    // u32 id
// Ping, Pong and Shutdown carry an empty payload.

bool decode_hello(const std::vector<uint8_t>&, uint32_t& protocol_version);
bool decode_hello_ok(const std::vector<uint8_t>&, HelloOk&);
bool decode_error(const std::vector<uint8_t>&, ErrorMsg&);
bool decode_synth(const std::vector<uint8_t>&, SynthRequest&);
bool decode_audio(const std::vector<uint8_t>&, AudioFrame&);
bool decode_done(const std::vector<uint8_t>&, DoneMsg&);
bool decode_cancel(const std::vector<uint8_t>&, uint32_t& request_id);

} // namespace piper_sapi::proto
