// ISpTTSEngine::Speak (spec 3.4): the fragment list becomes a plan of sentence pieces, silences and bookmarks. The
// voice host synthesizes the pieces, two requests in flight, and the audio goes to SAPI in slices of at most 100 ms
// with GetActions polled before each one. Everything here lives for one Speak call; only the host connection
// (CPiperEngine::client) outlives it.
#include "engine.h"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <new>
#include <string>
#include <vector>
#include "logger.h"
#include "paths.h"
#include "rate_map.h"
#include "resample.h"
#include "speak_plan.h"
#include "text_split.h"
#include "utf.h"
#include "voice_config.h"

namespace piper_sapi::engine {

namespace {

constexpr size_t kMaxPieceWeight = 200;      // no piece weighs more than 200 characters
constexpr size_t kSliceSamples = 2205;       // 100 ms at 22050 Hz: the most one Write carries
constexpr size_t kWindow = 2;                // SYNTH requests in flight
constexpr DWORD kConnectTimeoutMs = 20000;   // a host's first start includes its model load
constexpr DWORD kDrainMs = 250;              // after an abort: how long cancelled requests may take to answer

// %LOCALAPPDATA%\Piper TTS\logs\sapi.log, opened on first use: debug on, or a failure to record.
Logger& engine_log() {
    static std::once_flag once;
    std::call_once(once, [] {
        global_log().open(join_path(join_path(join_path(local_app_data_dir(), L"Piper TTS"), L"logs"), L"sapi.log"));
    });
    return global_log();
}

struct Piece {
    std::wstring text; ULONG src_offset = 0; ULONG src_length = 0; int rate_adj = 0; ULONG volume = 100;
    bool spell_out = false; bool last_in_plan = false; uint32_t request_id = 0;
    bool skipped = false;   // dropped by a SAPI skip request
};

class SpeakSession {
public:
    SpeakSession(CPiperEngine& engine, ISpTTSEngineSite* site) : engine_(engine), site_(site) {}
    HRESULT run(const SPVTEXTFRAG* frags);
private:
    enum class Outcome { Done, Aborted, Failed };   // Failed: hr_ says why
    enum class Flow { Go, Abort, Skip, Fail };       // how a write ended
    enum class PieceResult { Ok, Cancelled, Error, Lost, Aborted };
    struct Step { PlanItem::Kind kind; size_t index; };   // Text: into pieces_; Silence, Bookmark: into plan_

    // SAPI side
    DWORD actions();                                  // GetActions; re-reads rate and volume when they changed
    bool aborted() { return (actions() & SPVES_ABORT) != 0; }
    void poll_rate_volume();
    bool wants(SPEVENTENUM e) const { return (interest_ & (1ull << e)) != 0; }
    void add_bookmark(const std::wstring& name);
    std::vector<SPEVENT> piece_events(const Piece& p, uint64_t piece_bytes) const;
    Flow write_samples(const int16_t* pcm, size_t count, ULONG frag_volume, const std::vector<SPEVENT>* events);
    Flow write_silence_ms(ULONG ms);
    bool take_skip();
    void complete_skip(size_t first, long current);
    // host side
    Outcome prepare();
    HRESULT connect();                                // S_FALSE: aborted while connecting
    bool send_piece(Piece& p);
    bool top_up();
    PieceResult collect(const Piece& p, std::vector<int16_t>& pcm);
    Outcome recover(size_t from);
    void cancel_outstanding();
    // the plan
    void build_steps();
    Outcome execute();
    Outcome speak_piece(size_t k);
    Outcome fail(HRESULT hr) { hr_ = hr; return Outcome::Failed; }

    CPiperEngine& engine_; ISpTTSEngineSite* site_;
    UserSettings settings_; TokenPaths paths_; VoiceConfig config_; std::wstring voice_id_;
    ULONGLONG interest_ = 0; long rate_ = 0; USHORT volume_ = 100; ULONGLONG bytes_ = 0;
    std::vector<PlanItem> plan_;
    std::vector<Piece> pieces_;
    std::vector<Step> steps_;
    size_t send_next_ = 0;                 // the next piece to send
    std::vector<uint32_t> in_flight_;      // request ids sent and not yet DONE
    int reconnects_ = 0;
    long skip_count_ = 0;                  // the forward skip take_skip() accepted
    bool stream_suspect_ = false;          // an abort cut a read short: the stream may sit mid-frame
    HRESULT hr_ = S_OK;
    std::vector<int16_t> slice_;           // one slice with the gain applied
    size_t pieces_written_ = 0;            // for the debug line
};

DWORD SpeakSession::actions() {
    const DWORD a = site_->GetActions();
    if (a & (SPVES_RATE | SPVES_VOLUME)) poll_rate_volume();
    return a;
}

void SpeakSession::poll_rate_volume() {
    site_->GetRate(&rate_);
    site_->GetVolume(&volume_);
}

// At the current audio offset; wParam is the name as a number ("42" -> 42, else 0). SAPI copies the string.
void SpeakSession::add_bookmark(const std::wstring& name) {
    if (!wants(SPEI_TTS_BOOKMARK)) return;
    SPEVENT e{};
    e.eEventId = SPEI_TTS_BOOKMARK;
    e.elParamType = SPET_LPARAM_IS_STRING;
    e.ullAudioStreamOffset = bytes_;
    e.wParam = static_cast<WPARAM>(_wtol(name.c_str()));
    e.lParam = reinterpret_cast<LPARAM>(name.c_str());
    site_->AddEvents(&e, 1);
}

// The piece's sentence event and, unless it is spelled out, one word event per word, its words spread over the
// piece's audio in proportion to their weights. Offsets are absolute (from bytes_) and non-decreasing; wParam is
// the length and lParam the offset in the application's text. Only the events the application asked for.
std::vector<SPEVENT> SpeakSession::piece_events(const Piece& p, uint64_t piece_bytes) const {
    std::vector<SPEVENT> events;
    if (wants(SPEI_SENTENCE_BOUNDARY)) {
        SPEVENT e{};
        e.eEventId = SPEI_SENTENCE_BOUNDARY;
        e.elParamType = SPET_LPARAM_IS_UNDEFINED;
        e.ullAudioStreamOffset = bytes_;
        e.wParam = p.src_length;
        e.lParam = static_cast<LPARAM>(p.src_offset);
        events.push_back(e);
    }
    if (!p.spell_out && wants(SPEI_WORD_BOUNDARY)) {
        const std::vector<TextSpan> words = split_words(p.text);
        const std::vector<uint64_t> offsets = place_word_offsets(p.text, words, piece_bytes);
        for (size_t i = 0; i < words.size(); ++i) {
            SPEVENT e{};
            e.eEventId = SPEI_WORD_BOUNDARY;
            e.elParamType = SPET_LPARAM_IS_UNDEFINED;
            e.ullAudioStreamOffset = bytes_ + offsets[i];
            e.wParam = words[i].length;
            e.lParam = static_cast<LPARAM>(p.src_offset + words[i].offset);
            events.push_back(e);
        }
    }
    return events;
}

// Writes `count` samples (pcm nullptr: silence) in slices of at most 100 ms. Before each slice: GetActions (abort,
// skip, rate, volume), then the events that fall inside the slice, so each is queued before the Write that carries
// its audio and none for audio that a skip or an abort leaves unwritten. The volume is the one of the moment: the
// program's times the fragment's. Bytes are counted as asked; pcbWritten is not to be trusted.
SpeakSession::Flow SpeakSession::write_samples(const int16_t* pcm, size_t count, ULONG frag_volume,
                                               const std::vector<SPEVENT>* events) {
    static const int16_t kZeros[kSliceSamples] = {};
    size_t next_event = 0;
    auto queue_events = [&](ULONGLONG before) {   // the events at offsets below `before`, in one call
        size_t end = next_event;
        while (events && end < events->size() && (*events)[end].ullAudioStreamOffset < before) ++end;
        if (end > next_event) site_->AddEvents(events->data() + next_event, static_cast<ULONG>(end - next_event));
        next_event = end;
    };
    for (size_t pos = 0; pos < count;) {
        const DWORD a = actions();
        if (a & SPVES_ABORT) return Flow::Abort;
        if ((a & SPVES_SKIP) && take_skip()) return Flow::Skip;
        const size_t n = std::min(kSliceSamples, count - pos);
        const ULONGLONG end = bytes_ + n * sizeof(int16_t);
        queue_events(end);
        const int16_t* data = kZeros;
        if (pcm) {
            data = pcm + pos;
            const float gain = (static_cast<float>(volume_) / 100.0f) * (static_cast<float>(std::min<ULONG>(frag_volume, 100)) / 100.0f);
            if (gain != 1.0f) {
                slice_.assign(data, data + n);
                apply_gain(slice_, gain);
                data = slice_.data();
            }
        }
        ULONG written = 0;
        const HRESULT hr = site_->Write(data, static_cast<ULONG>(n * sizeof(int16_t)), &written);
        if (FAILED(hr)) {
            engine_log().log("Write failed (0x%08lX)", static_cast<unsigned long>(hr));
            hr_ = hr;
            return Flow::Fail;
        }
        bytes_ = end;
        pos += n;
    }
    queue_events(ULLONG_MAX);   // a piece without audio: its events sit where it starts
    return Flow::Go;
}

SpeakSession::Flow SpeakSession::write_silence_ms(ULONG ms) {
    const uint64_t samples = (static_cast<uint64_t>(ms) * proto::kOutputSampleRate + 500) / 1000;
    return write_samples(nullptr, static_cast<size_t>(std::min<uint64_t>(samples, SIZE_MAX)), 100, nullptr);
}

// SPVES_SKIP: a forward skip by sentences is taken (true, the count in skip_count_); a backward skip, a restart of
// the current sentence (0) or another unit is answered at once with "none skipped".
bool SpeakSession::take_skip() {
    SPVSKIPTYPE type = SPVST_SENTENCE;
    long count = 0;
    if (SUCCEEDED(site_->GetSkipInfo(&type, &count)) && type == SPVST_SENTENCE && count > 0) {
        skip_count_ = count;
        return true;
    }
    site_->CompleteSkip(0);
    return false;
}

// Ends the skip take_skip() took. `current` (0 or 1) counts the piece whose audio or pause was cut short; then the
// pieces from `first` on are dropped until skip_count_ sentences are skipped or the plan ends. Dropped requests in
// flight are cancelled and leave the window (their frames are passed over when they come). Silences and bookmarks
// are not sentences and stay. SAPI hears how many sentences were really skipped.
void SpeakSession::complete_skip(size_t first, long current) {
    long skipped = current;
    for (size_t i = first; i < pieces_.size() && skipped < skip_count_; ++i) {
        Piece& p = pieces_[i];
        if (p.skipped) continue;
        p.skipped = true;
        ++skipped;
        const auto it = std::find(in_flight_.begin(), in_flight_.end(), p.request_id);
        if (p.request_id != 0 && it != in_flight_.end()) {
            engine_.client().send_cancel(p.request_id);   // a host that is gone shows up at the next read
            in_flight_.erase(it);
        }
    }
    site_->CompleteSkip(skipped);
    skip_count_ = 0;
}

// The voice (the user's choice, else the token's default when the choice's files are gone), its config, and a
// connection to its host.
SpeakSession::Outcome SpeakSession::prepare() {
    paths_ = engine_.paths();
    voice_id_ = settings_.active_voice.empty() ? paths_.default_voice : settings_.active_voice;
    if (voice_id_ != paths_.default_voice && !file_exists(join_path(paths_.voices_dir, voice_id_ + L".onnx"))) {
        engine_log().log("voice %ls is not in %ls: using %ls", voice_id_.c_str(), paths_.voices_dir.c_str(), paths_.default_voice.c_str());
        voice_id_ = paths_.default_voice;
    }
    std::string error;
    if (!load_voice_config(join_path(paths_.voices_dir, voice_id_ + L".onnx.json"), config_, error)) {
        engine_log().log("voice %ls: %s", voice_id_.c_str(), error.c_str());
        return fail(E_FAIL);
    }
    const HRESULT hr = connect();
    if (hr == S_FALSE) return Outcome::Aborted;
    return FAILED(hr) ? fail(hr) : Outcome::Done;
}

// Reuses the engine's connection when it serves this voice; otherwise finds or starts the voice's host and waits
// for its HELLO_OK (up to 20 s for a first model load), polling for an abort.
HRESULT SpeakSession::connect() {
    HostClient& client = engine_.client();
    if (client.connected() && engine_.client_voice() == voice_id_) return S_OK;
    client.close();
    engine_.client_voice().clear();
    HostLocation where;
    where.host_exe = join_path(join_path(paths_.install_dir, L"bin"), L"PiperSapiHost.exe");
    where.voices_dir = paths_.voices_dir;
    where.espeak_data = join_path(paths_.install_dir, L"espeak-ng-data");
    where.voice_id = voice_id_;
    std::wstring error;
    switch (client.connect(where, kConnectTimeoutMs, [this] { return aborted(); }, error)) {
    case HostClient::ConnectResult::Ok:
        engine_.client_voice() = voice_id_;
        return S_OK;
    case HostClient::ConnectResult::Aborted:
        return S_FALSE;
    default:
        engine_log().log("cannot reach the voice host for %ls: %ls", voice_id_.c_str(), error.c_str());
        return E_FAIL;
    }
}

// The rate is the one of the moment the piece is sent: a rate change reaches the pieces not sent yet.
bool SpeakSession::send_piece(Piece& p) {
    HostClient& client = engine_.client();
    proto::SynthRequest r;
    r.request_id = client.next_request_id();
    r.speaker_id = settings_.speaker_id;
    r.length_scale = length_scale_for(config_.length_scale, settings_.speed, static_cast<int>(rate_) + p.rate_adj);
    r.noise_scale = settings_.noise_scale.value_or(config_.noise_scale);
    r.noise_w = settings_.noise_w.value_or(config_.noise_w);
    r.text = to_utf8(p.text);
    if (!client.send_synth(r)) return false;
    p.request_id = r.request_id;
    in_flight_.push_back(r.request_id);
    return true;
}

// Keeps kWindow requests in flight, so the host synthesizes the next piece while this one plays. False: a send
// failed (the host is gone).
bool SpeakSession::top_up() {
    while (send_next_ < pieces_.size() && in_flight_.size() < kWindow) {
        Piece& p = pieces_[send_next_];
        if (!p.skipped && !send_piece(p)) return false;
        ++send_next_;
    }
    return true;
}

// Reads frames until piece p's DONE, collecting its audio. Frames of other requests (cancelled by a skip, or left
// from an earlier Speak) are passed over. No overall timeout: the host answers or its pipe closes (Lost).
SpeakSession::PieceResult SpeakSession::collect(const Piece& p, std::vector<int16_t>& pcm) {
    HostClient& client = engine_.client();
    for (;;) {
        proto::Frame f;
        const PipeStream::ReadStatus st = client.read(f, INFINITE, [this] { return aborted(); });
        if (st == PipeStream::ReadStatus::Aborted) {
            stream_suspect_ = true;
            return PieceResult::Aborted;
        }
        if (st != PipeStream::ReadStatus::Ok) return PieceResult::Lost;   // Closed (an INFINITE read has no Timeout)
        if (f.type == proto::MsgType::Audio) {
            proto::AudioFrame a;
            if (proto::decode_audio(f.payload, a) && a.request_id == p.request_id) pcm.insert(pcm.end(), a.pcm.begin(), a.pcm.end());
        } else if (f.type == proto::MsgType::Done) {
            proto::DoneMsg d;
            if (!proto::decode_done(f.payload, d)) continue;
            std::erase(in_flight_, d.request_id);
            if (d.request_id != p.request_id) continue;
            if (d.status == proto::kDoneOk) return PieceResult::Ok;
            return d.status == proto::kDoneCancelled ? PieceResult::Cancelled : PieceResult::Error;
        } else if (f.type == proto::MsgType::Error) {
            proto::ErrorMsg e;
            if (proto::decode_error(f.payload, e) && (e.request_id == p.request_id || e.request_id == 0))
                engine_log().log("voice host %ls: %s (request %u, code %d)", voice_id_.c_str(), e.message.c_str(), e.request_id, e.code);
        }
    }
}

// The host's pipe closed or a send failed: one new connection per Speak, then the pieces from `from` (the first
// one not collected yet) are sent again. A second loss fails the Speak.
SpeakSession::Outcome SpeakSession::recover(size_t from) {
    engine_.client().close();
    engine_.client_voice().clear();
    in_flight_.clear();
    if (reconnects_++ > 0) {
        engine_log().log("lost the voice host for %ls again: giving up on this utterance", voice_id_.c_str());
        return fail(E_FAIL);
    }
    engine_log().log("lost the voice host for %ls: reconnecting", voice_id_.c_str());
    const HRESULT hr = connect();
    if (hr == S_FALSE) return Outcome::Aborted;
    if (FAILED(hr)) return fail(hr);
    send_next_ = from;
    return Outcome::Done;
}

// After an abort or a failure: CANCEL what is in flight and read until those requests' DONE frames are in, so the
// connection is clean for the next Speak. When that takes longer than kDrainMs (a request in the middle of a long
// sentence), or an abort cut a read short (the stream may sit mid-frame), the connection is closed instead: the
// host drops a closed connection's work, and the next Speak reconnects in a few milliseconds.
void SpeakSession::cancel_outstanding() {
    HostClient& client = engine_.client();
    bool clean = client.connected() && !stream_suspect_;
    for (const uint32_t id : in_flight_) clean = clean && client.send_cancel(id);
    const ULONGLONG deadline = GetTickCount64() + kDrainMs;
    while (clean && !in_flight_.empty()) {
        const ULONGLONG now = GetTickCount64();
        proto::Frame f;
        if (now >= deadline || client.read(f, static_cast<DWORD>(deadline - now)) != PipeStream::ReadStatus::Ok) {
            clean = false;
            break;
        }
        proto::DoneMsg d;
        if (f.type == proto::MsgType::Done && proto::decode_done(f.payload, d)) std::erase(in_flight_, d.request_id);
    }
    if (!clean) {
        client.close();
        engine_.client_voice().clear();
    }
    in_flight_.clear();
}

// Steps in plan order: a Text item becomes its sentence pieces (a spelled-out one stays whole), a silence or a
// bookmark stays one step. Piece offsets point into the application's text.
void SpeakSession::build_steps() {
    for (size_t i = 0; i < plan_.size(); ++i) {
        const PlanItem& item = plan_[i];
        if (item.kind != PlanItem::Kind::Text) {
            steps_.push_back({item.kind, i});
            continue;
        }
        auto add = [&](std::wstring text, size_t offset, size_t length) {
            steps_.push_back({PlanItem::Kind::Text, pieces_.size()});
            Piece p;
            p.text = std::move(text);
            p.src_offset = static_cast<ULONG>(offset);
            p.src_length = static_cast<ULONG>(length);
            p.rate_adj = item.rate_adj;
            p.volume = item.volume;
            p.spell_out = item.spell_out;
            pieces_.push_back(std::move(p));
        };
        if (item.spell_out) {
            add(item.text, item.src_offset, item.src_length);   // its events cover the whole fragment
        } else {
            for (const TextSpan& span : split_sentences(item.text, kMaxPieceWeight))
                add(item.text.substr(span.offset, span.length), item.src_offset + span.offset, span.length);
        }
    }
    if (!pieces_.empty()) pieces_.back().last_in_plan = true;
}

SpeakSession::Outcome SpeakSession::execute() {
    top_up();   // the first pieces synthesize during any silence before them; a failed send shows up again below
    size_t next_piece = 0;   // the first piece not reached yet: where a skip during a silence starts
    for (const Step& s : steps_) {
        if (aborted()) return Outcome::Aborted;
        if (s.kind == PlanItem::Kind::Bookmark) {
            add_bookmark(plan_[s.index].text);
        } else if (s.kind == PlanItem::Kind::Silence) {
            const Flow flow = write_silence_ms(plan_[s.index].silence_ms);
            if (flow == Flow::Abort) return Outcome::Aborted;
            if (flow == Flow::Fail) return Outcome::Failed;
            if (flow == Flow::Skip) complete_skip(next_piece, 0);
        } else {
            next_piece = s.index + 1;
            if (pieces_[s.index].skipped) continue;
            const Outcome o = speak_piece(s.index);
            if (o != Outcome::Done) return o;
        }
    }
    return Outcome::Done;
}

// Piece k: on its way (with the next one), its audio collected, then its events, its audio and the pause after it.
SpeakSession::Outcome SpeakSession::speak_piece(size_t k) {
    Piece& p = pieces_[k];
    std::vector<int16_t> pcm;
    PieceResult r = PieceResult::Lost;
    while (r == PieceResult::Lost) {
        pcm.clear();
        r = top_up() ? collect(p, pcm) : PieceResult::Lost;
        if (r == PieceResult::Lost) {
            const Outcome o = recover(k);
            if (o != Outcome::Done) return o;
        }
    }
    if (r == PieceResult::Aborted || aborted()) return Outcome::Aborted;
    if (!top_up()) {   // the host went away after this piece's DONE: this piece is in hand, the rest goes again
        const Outcome o = recover(k + 1);
        if (o != Outcome::Done) return o;
    }
    if (r != PieceResult::Ok) return Outcome::Done;   // cancelled, or a host error (logged): nothing to say
    const std::vector<SPEVENT> events = piece_events(p, pcm.size() * sizeof(int16_t));
    Flow flow = write_samples(pcm.data(), pcm.size(), p.volume, &events);
    if (flow == Flow::Go && !p.last_in_plan && settings_.sentence_pause_ms > 0)
        flow = write_silence_ms(static_cast<ULONG>(settings_.sentence_pause_ms));
    ++pieces_written_;
    switch (flow) {
    case Flow::Abort: return Outcome::Aborted;
    case Flow::Fail: return Outcome::Failed;
    case Flow::Skip: complete_skip(k + 1, 1); return Outcome::Done;
    default: return Outcome::Done;
    }
}

HRESULT SpeakSession::run(const SPVTEXTFRAG* frags) {
    const ULONGLONG t0 = GetTickCount64();
    plan_ = plan_fragments(frags);
    if (FAILED(site_->GetEventInterest(&interest_))) interest_ = 0;
    site_->GetRate(&rate_);
    site_->GetVolume(&volume_);
    bytes_ = 0;   // offsets restart in every engine Speak
    if (!plan_has_speech(plan_)) {   // NVDA's cancel (one empty fragment), bookmark-only requests: no host, no wait
        for (const PlanItem& item : plan_)
            if (item.kind == PlanItem::Kind::Bookmark) add_bookmark(item.text);
        return S_OK;
    }
    settings_ = load_user_settings();
    build_steps();
    Outcome outcome = pieces_.empty() ? Outcome::Done : prepare();   // silences alone need no host
    if (outcome == Outcome::Done) outcome = execute();
    if (outcome == Outcome::Done && (site_->GetActions() & SPVES_SKIP) && take_skip()) complete_skip(pieces_.size(), 0);
    if (!in_flight_.empty() || stream_suspect_) cancel_outstanding();
    if (settings_.debug)
        engine_log().log("speak: %zu pieces (%zu written), %llu bytes, %s, %llu ms", pieces_.size(), pieces_written_, bytes_,
                         outcome == Outcome::Done ? "done" : outcome == Outcome::Aborted ? "aborted" : "failed", GetTickCount64() - t0);
    return outcome == Outcome::Failed ? hr_ : S_OK;
}

} // namespace

STDMETHODIMP CPiperEngine::Speak(DWORD, REFGUID, const WAVEFORMATEX*, const SPVTEXTFRAG* frags, ISpTTSEngineSite* site) {
    try {
        if (!site) return E_INVALIDARG;
        SpeakSession session(*this, site);
        return session.run(frags);
    } catch (const std::bad_alloc&) {
        return E_OUTOFMEMORY;
    } catch (...) {
        return E_FAIL;
    }
}

} // namespace piper_sapi::engine
