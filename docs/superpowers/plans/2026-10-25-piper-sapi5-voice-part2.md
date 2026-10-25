# Piper TTS SAPI 5 Voice Implementation Plan (part 2 of 3: host and engine)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Read part 1 (`2026-10-25-piper-sapi5-voice.md`) for the goal, global constraints and file map; everything there applies here.

---

### Task 4: Synthesis host, host client, host test

**Files:**
- Create: `src/host/CMakeLists.txt`, `src/host/main.cpp`, `src/host/synth.h`, `src/host/synth.cpp`, `src/host/server.h`, `src/host/server.cpp`, `src/common/host_client.h`, `src/common/host_client.cpp`, `tests/host_test/host_test.cpp`
- Modify: `src/common/CMakeLists.txt` (add `host_client.cpp`), `tests/CMakeLists.txt` (add `host_test`, x64 only)

**Interfaces:**
- Consumes: `proto::*`, `PipeStream`, `create_pipe_instance`, `VoiceConfig`/`load_voice_config`, `path_for_libpiper`, `pipe_name_for_voice`, `to_pcm16_22050`, `Logger`, `local_app_data_dir`, `join_path` (Tasks 1–2); libpiper's `piper.h` (`third_party/libpiper/include`), link `third_party/libpiper/lib/piper.lib`.
- Produces: `PiperSapiHost.exe` command line and behaviour below; `piper_sapi::HostClient` (used by the engine in Task 6, the settings program in Task 7 and the host test):

`src/common/host_client.h`:
```cpp
#pragma once
#include <windows.h>
#include <functional>
#include <string>
#include "pipe_io.h"
#include "protocol.h"

namespace piper_sapi {

struct HostLocation {
    std::wstring host_exe;        // ...\bin\PiperSapiHost.exe
    std::wstring voices_dir;      // folder holding <voice_id>.onnx and .onnx.json
    std::wstring espeak_data;     // ...\espeak-ng-data
    std::wstring voice_id;        // file stem
    std::wstring pipe_override;   // tests only: use this pipe name instead of pipe_name_for_voice(voice_id)
    int idle_seconds = 0;         // tests only: passed as --idle-seconds when > 0
};

// A connection to the host process of one voice. Not thread-safe; one per engine instance.
class HostClient {
public:
    enum class ConnectResult { Ok, Aborted, Timeout, HostFailed };
    // Connects to the voice's pipe, starting PiperSapiHost.exe when nothing listens, then performs the
    // HELLO handshake. should_abort is polled every 50 ms. HostFailed carries the host's message in `error`.
    ConnectResult connect(const HostLocation& where, DWORD timeout_ms, const std::function<bool()>& should_abort, std::wstring& error);
    bool connected() const { return pipe_.valid(); }
    const proto::HelloOk& info() const { return info_; }
    bool send_synth(const proto::SynthRequest& req);
    bool send_cancel(uint32_t request_id);
    bool send_shutdown();
    bool send_ping();
    PipeStream::ReadStatus read(proto::Frame& out, DWORD timeout_ms, const std::function<bool()>& should_abort = {});
    void close();
    uint32_t next_request_id() { return ++last_id_; }
    static std::wstring pipe_name(const HostLocation& where);
    // CreateProcess of the host (no window; CREATE_BREAKAWAY_FROM_JOB when allowed). The returned process
    // handle is the caller's to close (nullptr when not wanted).
    static bool spawn_host(const HostLocation& where, HANDLE* process, std::wstring& error);
private:
    PipeStream pipe_;
    proto::HelloOk info_;
    uint32_t last_id_ = 0;
};

} // namespace piper_sapi
```

`PiperSapiHost.exe` command line:
```
PiperSapiHost.exe --voice <id> --voices-dir <dir> --espeak-data <dir> [--idle-seconds N] [--pipe <name>]
PiperSapiHost.exe --shutdown --voice <id> [--pipe <name>]                 send SHUTDOWN to that voice's host, exit 0 either way
PiperSapiHost.exe --shutdown-all --voices-dir <dir>                       SHUTDOWN every host whose voice file is in <dir>
```
Exit codes: 0 normal (idle, shutdown, or another host already owns the voice), 2 voice failed to load, 3 bad arguments.

- [ ] **Step 1: Write the host test (it is the failing test for this task)**

`tests/host_test/host_test.cpp`:
```cpp
// Drives a real PiperSapiHost.exe over its pipe. Usage:
//   host_test --host <PiperSapiHost.exe> --voices-dir <dir> --espeak-data <dir> --voice <id>
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "host_client.h"
#include "paths.h"

using namespace piper_sapi;
using namespace piper_sapi::proto;

static int g_failures = 0;
#define CHECK(cond, what) do { if (cond) std::printf("  ok   %s\n", what); else { std::printf("  FAIL %s\n", what); ++g_failures; } } while (0)

struct Collected { std::vector<AudioFrame> audio; DoneMsg done{}; bool got_done = false; std::wstring error; };

static Collected synth_and_collect(HostClient& c, const std::string& text, bool cancel_after_first_audio = false, DWORD timeout_ms = 30000) {
    SynthRequest r; r.request_id = c.next_request_id(); r.text = text;
    Collected out;
    if (!c.send_synth(r)) { out.error = L"send failed"; return out; }
    const ULONGLONG deadline = GetTickCount64() + timeout_ms;
    bool cancelled = false;
    while (GetTickCount64() < deadline) {
        Frame f;
        const auto st = c.read(f, 500);
        if (st == PipeStream::ReadStatus::Timeout) continue;
        if (st != PipeStream::ReadStatus::Ok) { out.error = L"pipe closed"; return out; }
        if (f.type == MsgType::Audio) {
            AudioFrame a; if (decode_audio(f.payload, a) && a.request_id == r.request_id) out.audio.push_back(std::move(a));
            if (cancel_after_first_audio && !cancelled) { c.send_cancel(r.request_id); cancelled = true; }
        } else if (f.type == MsgType::Done) {
            DoneMsg d; if (decode_done(f.payload, d) && d.request_id == r.request_id) { out.done = d; out.got_done = true; return out; }
        } else if (f.type == MsgType::Error) {
            ErrorMsg e; decode_error(f.payload, e); std::printf("  host error %d: %s\n", e.code, e.message.c_str());
        }
    }
    out.error = L"timeout";
    return out;
}

static size_t total_samples(const Collected& c) { size_t n = 0; for (const auto& a : c.audio) n += a.pcm.size(); return n; }
static int peak(const Collected& c) { int p = 0; for (const auto& a : c.audio) for (int16_t s : a.pcm) p = std::max(p, std::abs(static_cast<int>(s))); return p; }

static std::wstring arg(int argc, wchar_t** argv, const wchar_t* name) {
    for (int i = 1; i + 1 < argc; ++i) if (!wcscmp(argv[i], name)) return argv[i + 1];
    return L"";
}

static bool wait_exit(HANDLE process, DWORD ms, DWORD* code) {
    if (WaitForSingleObject(process, ms) != WAIT_OBJECT_0) return false;
    GetExitCodeProcess(process, code); return true;
}

int wmain(int argc, wchar_t** argv) {
    HostLocation loc;
    loc.host_exe = arg(argc, argv, L"--host"); loc.voices_dir = arg(argc, argv, L"--voices-dir");
    loc.espeak_data = arg(argc, argv, L"--espeak-data"); loc.voice_id = arg(argc, argv, L"--voice");
    if (loc.host_exe.empty() || loc.voices_dir.empty() || loc.espeak_data.empty() || loc.voice_id.empty()) { std::printf("usage: see file header\n"); return 3; }
    loc.pipe_override = L"\\\\.\\pipe\\PiperTTS.hosttest." + std::to_wstring(GetCurrentProcessId());

    std::printf("1. connect (spawns the host)\n");
    HostClient c; std::wstring err;
    const ULONGLONG t0 = GetTickCount64();
    const auto cr = c.connect(loc, 30000, [] { return false; }, err);
    std::printf("  connect: %d in %llu ms %ls\n", static_cast<int>(cr), GetTickCount64() - t0, err.c_str());
    CHECK(cr == HostClient::ConnectResult::Ok, "connect ok");
    if (cr != HostClient::ConnectResult::Ok) return 1;
    CHECK(c.info().sample_rate_native == 22050, "native rate 22050");
    CHECK(c.info().num_speakers == 1, "one speaker");
    CHECK(c.info().piper_version == "1.8.0", "piper 1.8.0");
    CHECK(c.info().voice_id == "en_GB-northern_english_male-medium", "voice id echoed");

    std::printf("2. one sentence (the PIPER_DONE trap)\n");
    auto one = synth_and_collect(c, "Hello from Piper.");
    CHECK(one.got_done && one.done.status == kDoneOk, "done ok");
    CHECK(!one.audio.empty() && one.audio[0].chunk_index == 0, "first chunk index 0");
    CHECK(total_samples(one) >= 8820, "at least 0.4 s of audio");
    CHECK(peak(one) > 1000, "not silent");
    CHECK(!one.audio.empty() && one.audio[0].sample_rate == 22050, "frames say 22050");

    std::printf("3. two sentences\n");
    auto two = synth_and_collect(c, "This is the first sentence. And this is the second one.");
    CHECK(two.got_done && two.done.status == kDoneOk, "done ok");
    bool idx_ok = two.audio.size() >= 2;
    for (size_t i = 0; i < two.audio.size(); ++i) idx_ok = idx_ok && two.audio[i].chunk_index == i;
    CHECK(idx_ok, "two chunks, indices 0 and 1");
    CHECK(total_samples(two) >= 22050, "at least 1 s of audio");

    std::printf("4. cancel after the first chunk\n");
    std::string longtext; for (int i = 0; i < 10; ++i) longtext += "Sentence number " + std::to_string(i + 1) + " of a long paragraph that keeps going. ";
    const ULONGLONG tc = GetTickCount64();
    auto cut = synth_and_collect(c, longtext, true);
    CHECK(cut.got_done && cut.done.status == kDoneCancelled, "done cancelled");
    CHECK(GetTickCount64() - tc < 5000, "cancel honoured within 5 s");
    CHECK(cut.audio.size() < 10, "not every sentence was synthesized");

    std::printf("5. empty text\n");
    auto empty = synth_and_collect(c, "   ");
    CHECK(empty.got_done && empty.done.status == kDoneOk && empty.audio.empty(), "done ok with no audio");

    std::printf("6. ping and a second request after cancel still work\n");
    CHECK(c.send_ping(), "ping sent");
    { Frame f; CHECK(c.read(f, 5000) == PipeStream::ReadStatus::Ok && f.type == MsgType::Pong, "pong"); }
    auto again = synth_and_collect(c, "Still working.");
    CHECK(again.got_done && again.done.status == kDoneOk && total_samples(again) > 4000, "synthesis after cancel");

    std::printf("7. a second host for the same pipe exits at once\n");
    { HANDLE p = nullptr; std::wstring e;
      CHECK(HostClient::spawn_host(loc, &p, e), "second host spawned");
      DWORD code = 99; CHECK(p && wait_exit(p, 10000, &code) && code == 0, "second host exited with 0");
      if (p) CloseHandle(p); }

    std::printf("8. a missing voice fails cleanly\n");
    { HostLocation bad = loc; bad.voice_id = L"does_not_exist"; bad.pipe_override = loc.pipe_override + L".bad";
      HostClient bc; std::wstring e; const auto r = bc.connect(bad, 20000, [] { return false; }, e);
      std::printf("  result %d: %ls\n", static_cast<int>(r), e.c_str());
      CHECK(r == HostClient::ConnectResult::HostFailed && !e.empty(), "HostFailed with a message"); }

    std::printf("9. idle exit\n");
    { HostLocation idle = loc; idle.pipe_override = loc.pipe_override + L".idle"; idle.idle_seconds = 2;
      HANDLE p = nullptr; std::wstring e; CHECK(HostClient::spawn_host(idle, &p, e), "idle host spawned");
      HostClient ic; const auto r = ic.connect(idle, 30000, [] { return false; }, e);
      CHECK(r == HostClient::ConnectResult::Ok, "idle host connected");
      ic.close();
      DWORD code = 99; CHECK(p && wait_exit(p, 15000, &code) && code == 0, "idle host exited with 0 after the last client left");
      if (p) CloseHandle(p); }

    std::printf("10. shutdown\n");
    CHECK(c.send_shutdown(), "shutdown sent");
    { Frame f; const auto st = c.read(f, 5000); CHECK(st == PipeStream::ReadStatus::Ok && f.type == MsgType::Done, "done after shutdown"); }
    c.close();
    Sleep(1500);
    HANDLE probe = CreateFileW(HostClient::pipe_name(loc).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    CHECK(probe == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND, "pipe gone after shutdown");
    if (probe != INVALID_HANDLE_VALUE) CloseHandle(probe);

    std::printf(g_failures ? "HOST TEST FAIL (%d)\n" : "HOST TEST PASS\n", g_failures);
    return g_failures ? 1 : 0;
}
```
`tests/CMakeLists.txt` addition:
```cmake
if(PIPER_X64)
  add_executable(host_test host_test/host_test.cpp)
  target_link_libraries(host_test PRIVATE piper_common)
endif()
```

- [ ] **Step 2: Build to see it fail**

Run: `python build.py build` — Expected: FAIL (`host_client.h` missing).

- [ ] **Step 3: Implement host_client.cpp**

`pipe_name(where)`: `where.pipe_override.empty() ? pipe_name_for_voice(where.voice_id) : where.pipe_override`.

`spawn_host`: command line `L"\"" + host_exe + L"\" --voice \"" + voice_id + L"\" --voices-dir \"" + voices_dir + L"\" --espeak-data \"" + espeak_data + L"\""` plus ` --pipe "<override>"` when set and ` --idle-seconds N` when `idle_seconds > 0`. `STARTUPINFOW si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;` `CreateProcessW(host_exe.c_str(), cmdline.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB, nullptr, parent_directory(host_exe).c_str(), &si, &pi)`; if that fails with `ERROR_ACCESS_DENIED`, retry without `CREATE_BREAKAWAY_FROM_JOB`; on failure `error = L"cannot start PiperSapiHost.exe (error N)"`. Close `pi.hThread`; hand back `pi.hProcess` or close it.

`connect`:
```cpp
close();
const std::wstring name = pipe_name(where);
const ULONGLONG deadline = GetTickCount64() + timeout_ms;
bool spawned = false; int closed_retries = 0;
for (;;) {
    HANDLE h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        pipe_ = PipeStream(h);   // move assignment from Task 2
        if (!pipe_.write_frame(proto::MsgType::Hello, proto::encode_hello())) { close(); error = L"write failed"; return ConnectResult::HostFailed; }
        for (;;) {
            proto::Frame f;
            const DWORD left = static_cast<DWORD>(std::max<LONGLONG>(0, static_cast<LONGLONG>(deadline - GetTickCount64())));
            const auto st = pipe_.read_frame(f, left, should_abort);
            if (st == PipeStream::ReadStatus::Aborted) { close(); return ConnectResult::Aborted; }
            if (st == PipeStream::ReadStatus::Timeout) { close(); error = L"the voice took too long to load"; return ConnectResult::Timeout; }
            if (st == PipeStream::ReadStatus::Closed) break;      // host went away during the handshake: retry below
            if (f.type == proto::MsgType::HelloOk && proto::decode_hello_ok(f.payload, info_)) return ConnectResult::Ok;
            if (f.type == proto::MsgType::Error) { proto::ErrorMsg e; proto::decode_error(f.payload, e); error = to_utf16(e.message); close(); return ConnectResult::HostFailed; }
        }
        close();
        if (++closed_retries > 1) { error = L"the voice host closed the connection"; return ConnectResult::HostFailed; }
    } else {
        const DWORD err = GetLastError();
        if (err == ERROR_PIPE_BUSY) { WaitNamedPipeW(name.c_str(), 50); }
        else if (err == ERROR_FILE_NOT_FOUND) {
            if (!spawned) { HANDLE p = nullptr; if (!spawn_host(where, &p, error)) return ConnectResult::HostFailed; if (p) CloseHandle(p); spawned = true; }
            Sleep(50);
        } else { error = L"cannot open the voice pipe (error " + std::to_wstring(err) + L")"; return ConnectResult::HostFailed; }
    }
    if (should_abort && should_abort()) return ConnectResult::Aborted;
    if (GetTickCount64() >= deadline) { error = L"the voice host did not start in time"; return ConnectResult::Timeout; }
}
```
Add to `PipeStream` (Task 2 file): a move constructor and move assignment (`close()` the current handle, steal the other's handle and events, set the other's to invalid/null). `send_*` wrap `write_frame`; `read` forwards to `pipe_.read_frame`.

- [ ] **Step 4: Implement the host: synth.cpp**

`src/host/synth.h`:
```cpp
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
    ~PiperSynth();
    // Checks the model, config and espeak-ng data (phontab) exist, reads the config, refuses unsupported
    // phoneme types, then piper_create inside try/catch. One PiperSynth per process, loaded once.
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
```
`synthesize` body (the loop shape matters: the chunk that comes back with `PIPER_DONE` carries the last sentence):
```cpp
uint32_t PiperSynth::synthesize(const proto::SynthRequest& req, const std::function<bool()>& cancelled,
                                const std::function<void(std::vector<int16_t>&&, uint32_t)>& on_chunk, std::string& error) {
    if (!synth_) { error = "no voice loaded"; return proto::kDoneError; }
    piper_synthesize_options opts = piper_default_synthesize_options(synth_);
    opts.speaker_id = std::clamp(req.speaker_id, 0, std::max(0, config_.num_speakers - 1));
    opts.length_scale = std::clamp(req.length_scale, 0.25f, 4.0f);
    opts.noise_scale = std::clamp(req.noise_scale, 0.0f, 2.0f);
    opts.noise_w_scale = std::clamp(req.noise_w, 0.0f, 2.0f);
    try {
        if (piper_synthesize_start(synth_, req.text.c_str(), &opts) != PIPER_OK) { error = "piper_synthesize_start failed"; return proto::kDoneError; }
        uint32_t index = 0;
        int rc = PIPER_OK;
        do {
            piper_audio_chunk chunk{};
            rc = piper_synthesize_next(synth_, &chunk);
            if (rc < 0) { error = "piper_synthesize_next failed"; return proto::kDoneError; }
            if (chunk.num_samples > 0) on_chunk(to_pcm16_22050(chunk.samples, chunk.num_samples, chunk.sample_rate), index++);
            if (cancelled()) return proto::kDoneCancelled;
            if (chunk.is_last) break;
        } while (rc != PIPER_DONE);
    } catch (const std::exception& e) { error = std::string("exception in libpiper: ") + e.what(); return proto::kDoneError; }
      catch (...) { error = "exception in libpiper"; return proto::kDoneError; }
    return proto::kDoneOk;
}
```
`load`: `file_exists(model) && file_exists(config) && file_exists(join_path(espeak_data_dir, L"phontab"))` else error naming the missing path; `load_voice_config(config, config_, error)`; `phoneme_type_supported(config_.phoneme_type)` else error "this voice needs a phonemizer Piper TTS does not include"; then `synth_ = piper_create(path_for_libpiper(model).c_str(), path_for_libpiper(config).c_str(), path_for_libpiper(espeak_data_dir).c_str())` inside `try/catch(...)`; NULL → "piper_create failed". Destructor: `if (synth_) piper_free(synth_)`.

- [ ] **Step 5: Implement the host: server.cpp and main.cpp**

`src/host/server.h`:
```cpp
#pragma once
#include <windows.h>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "logger.h"
#include "pipe_io.h"
#include "synth.h"

namespace piper_sapi::host {

struct ServerOptions { std::wstring pipe_name; int idle_seconds = 600; };

class Server {
public:
    Server(const ServerOptions& opts, PiperSynth& synth, Logger& log);
    ~Server();
    bool listen(std::wstring& error);                       // first pipe instance; false = another host owns the name
    void set_ready(bool ok, const std::string& error);      // after the model load; releases connections waiting in HELLO
    int run();                                              // accept loop until shutdown or idle; returns 0
    void request_shutdown();
private:
    struct Connection { PipeStream stream; std::mutex write_mutex; std::atomic<bool> closed{false}; explicit Connection(HANDLE h) : stream(h) {} bool send(proto::MsgType t, const std::vector<uint8_t>& p); };
    struct Job { std::shared_ptr<Connection> conn; proto::SynthRequest req; std::shared_ptr<std::atomic<bool>> cancelled; };
    void serve(std::shared_ptr<Connection> conn);           // one thread per connection
    void worker();                                          // the single synthesis thread
    void cancel_jobs_of(const Connection* conn, uint32_t request_id /*0 = all*/);
    ServerOptions opts_; PiperSynth& synth_; Logger& log_;
    HANDLE listening_ = INVALID_HANDLE_VALUE;               // the instance currently waiting in ConnectNamedPipe
    HANDLE stop_event_ = nullptr; HANDLE ready_event_ = nullptr;
    std::atomic<bool> ready_ok_{false}; std::string ready_error_;
    std::atomic<int> connections_{0}; std::atomic<ULONGLONG> last_activity_{0};
    std::mutex queue_mutex_; std::condition_variable queue_cv_; std::deque<Job> queue_; std::shared_ptr<std::atomic<bool>> current_cancel_; const Connection* current_conn_ = nullptr; uint32_t current_id_ = 0;
    std::atomic<bool> stopping_{false}; std::thread worker_; std::vector<std::thread> serve_threads_; std::mutex threads_mutex_;
};

} // namespace piper_sapi::host
```
Behaviour:
- `listen`: `listening_ = create_pipe_instance(opts_.pipe_name, true, &err)`; on `ERROR_ACCESS_DENIED` → false with `error = L"another host owns this voice"`; other errors → false with the code. Creates `stop_event_` (manual reset) and `ready_event_` (manual reset), starts `worker_`.
- `run`: loop: `OVERLAPPED ov{}; ov.hEvent = CreateEvent(manual)`; `ConnectNamedPipe(listening_, &ov)`; if it fails with `ERROR_PIPE_CONNECTED` treat as connected now; else wait `WaitForMultipleObjects({ov.hEvent, stop_event_}, FALSE, 1000)` repeatedly; on `WAIT_TIMEOUT` check idle: `connections_ == 0 && queue empty && GetTickCount64() - last_activity_ > idle_seconds*1000` → log "idle exit" and `request_shutdown()`; on stop → `CancelIoEx(listening_, &ov)`, break; on connect: `auto conn = std::make_shared<Connection>(listening_); ++connections_; listening_ = create_pipe_instance(name, false, &err)` (if that fails, log and set stop); `serve_threads_.emplace_back(&Server::serve, this, conn)`. After the loop: `stopping_ = true; queue_cv_.notify_all(); worker_.join();` close every connection's stream (so serve threads unblock) and join them; return 0. `last_activity_` starts at construction time so an idle host that never gets a client still exits.
- `serve(conn)`: loop `conn->stream.read_frame(f, INFINITE)`: not Ok → break. `Hello`: `WaitForSingleObject(ready_event_, INFINITE)`; if `ready_ok_` → `conn->send(HelloOk, encode_hello_ok(info))` where info = {kProtocolVersion, config.sample_rate, config.num_speakers, synth.piper_version(), to_utf8(voice id)}; else `send(Error, encode_error({0, kErrVoiceLoad, ready_error_}))` then break. `Synth`: decode (bad → `Error{id, kErrBadRequest}`), push `Job{conn, req, make_shared<atomic<bool>>(false)}`, `queue_cv_.notify_one()`, `last_activity_ = now`. `Cancel`: `cancel_jobs_of(conn.get(), id)`. `Ping` → `Pong`. `Shutdown` → `send(Done, encode_done({0, kDoneOk}))`, `request_shutdown()`, break. On exit: `conn->closed = true; cancel_jobs_of(conn.get(), 0); conn->stream.close(); --connections_; last_activity_ = now`.
- `cancel_jobs_of(conn, id)`: under `queue_mutex_`: erase queued jobs matching (conn, id or all) after sending each a `Done{id, kDoneCancelled}`; if the current job matches set `*current_cancel_ = true`.
- `worker`: loop: wait for a job or `stopping_`; pop; set `current_*`; if already cancelled → `Done cancelled`; else `t0`, `status = synth_.synthesize(req, [&]{ return current_cancel_->load() || conn->closed; }, [&](pcm, idx){ AudioFrame a{req.request_id, idx, 22050, std::move(pcm)}; if (!conn->send(Audio, encode_audio(a))) conn->closed = true; }, err)`; if `status == kDoneError` send `Error{id, kErrSynthesis, err}`; send `Done{id, status}`; log one line `req %u: %zu bytes text, %u chunks, status %u, %llu ms`. `Connection::send` locks `write_mutex`, returns false (and sets closed) when the write fails.
- `request_shutdown`: `SetEvent(stop_event_)`.

`src/host/main.cpp`:
```cpp
int wmain(int argc, wchar_t** argv) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    parse: --voice, --voices-dir, --espeak-data, --idle-seconds (default 600), --pipe, --shutdown, --shutdown-all
    if --shutdown-all: for each *.onnx in voices-dir: send_shutdown_to(pipe_name_for_voice(stem)); return 0
    if --shutdown: send_shutdown_to(pipe or pipe_name_for_voice(voice)); return 0
    if voice/voices-dir/espeak-data missing: print usage, return 3
    Logger& log = global_log(); log.open(join_path(join_path(local_app_data_dir(), L"Piper TTS\\logs"), L"host-" + sanitize_voice_id(voice) + L".log"));
    ServerOptions opts{ pipe.empty() ? pipe_name_for_voice(voice) : pipe, idle_seconds };
    PiperSynth synth; Server server(opts, synth, log);
    std::wstring err;
    if (!server.listen(err)) { log.log("not listening: %ls", err.c_str()); return 0; }
    std::thread loader([&] {
        std::string e;
        const bool ok = synth.load(join_path(voices_dir, voice + L".onnx"), join_path(voices_dir, voice + L".onnx.json"), espeak_data, e);
        log.log(ok ? "voice %ls loaded (%d Hz, %d speakers)" : "voice %ls failed: %s", ...);
        server.set_ready(ok, e);
        if (!ok) { Sleep(3000); server.request_shutdown(); }   // 3 s lets waiting clients receive the ERROR
    });
    const int rc = server.run();
    loader.join();
    return synth.config().sample_rate == 0 && !ready ? 2 : rc;   // keep a bool `load_ok` instead; return 2 when the load failed
}
```
`send_shutdown_to(name)`: `CreateFileW` the pipe (no spawn); if it opens, `PipeStream s(h); s.write_frame(Shutdown, {}); s.read_frame(f, 3000);` ignore results. `set_ready` stores `ready_ok_`/`ready_error_` then `SetEvent(ready_event_)`.

`src/host/CMakeLists.txt`:
```cmake
add_executable(PiperSapiHost main.cpp synth.cpp server.cpp)
target_include_directories(PiperSapiHost PRIVATE "${PIPER_LIBPIPER_DIR}/include")
target_link_libraries(PiperSapiHost PRIVATE piper_common "${PIPER_LIBPIPER_DIR}/lib/piper.lib")
target_link_options(PiperSapiHost PRIVATE /SUBSYSTEM:CONSOLE)
add_custom_command(TARGET PiperSapiHost POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${PIPER_LIBPIPER_DIR}/bin/piper.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime_providers_shared.dll"
    "$<TARGET_FILE_DIR:PiperSapiHost>")
```
The console subsystem is fine: the client starts it with `CREATE_NO_WINDOW`, so no console window ever appears; a developer can run it by hand and read its output. The VC runtime DLLs are not copied into the build tree: the developer machine has them system-wide; staging copies them for users.

- [ ] **Step 6: Build and run the host test**

Run: `python build.py build && python build.py test`
Expected: unit tests as before, then the host test prints `ok` for every line and `HOST TEST PASS`. Typical timings on this machine: connect ≈ 1.0–1.5 s, cancel within 1 s. Check `%LOCALAPPDATA%\Piper TTS\logs\host-en_GB-northern_english_male-medium.log` has the request lines.

- [ ] **Step 7: Commit**

```bash
git add src/host src/common tests
git commit -m "Synthesis host over a named pipe, host client, host test"
```

---

### Task 5: Engine DLL skeleton: COM plumbing, token, output format, Settings button, dev registration

**Files:**
- Create: `src/engine/CMakeLists.txt`, `src/engine/dllmain.cpp`, `src/engine/class_factory.h`, `src/engine/class_factory.cpp`, `src/engine/engine.h`, `src/engine/engine.cpp`, `src/engine/speak.cpp` (stub this task), `src/engine/PiperSapi.def`, `src/engine/engine.rc`, `tests/sapi_smoke/sapi_smoke.cpp`
- Modify: `tests/CMakeLists.txt` (add `sapi_smoke` for both architectures)

**Interfaces:**
- Consumes: `paths.h`, `settings.h`, `host_client.h`, `logger.h`, `generated/version.h`.
- Produces: `PiperSapi.dll` exporting `DllGetClassObject`, `DllCanUnloadNow`, `DllRegisterServer`, `DllUnregisterServer`; class `piper_sapi::engine::CPiperEngine` (declared below) whose `Speak` Task 6 fills in; `read_token_paths(ISpObjectToken*) -> TokenPaths`; `run_settings_ui(HWND, const std::wstring& install_dir) -> HRESULT`.

`src/engine/engine.h`:
```cpp
#pragma once
#include <windows.h>
#include <sapi.h>
#include <sapiddk.h>
#include <atomic>
#include <mutex>
#include <string>
#include "host_client.h"
#include "settings.h"

namespace piper_sapi::engine {

extern std::atomic<long> g_object_count;       // live engine objects + class factories, for DllCanUnloadNow
extern HMODULE g_module;                        // set in DllMain

struct TokenPaths { std::wstring install_dir, voices_dir, default_voice; };
// InstallDir / VoicesDir / DefaultVoice from the token; missing values fall back to the DLL's grandparent
// folder (bin\x64\PiperSapi.dll -> install dir), <install>\..\voices, and kDefaultVoiceId.
TokenPaths read_token_paths(ISpObjectToken* token);
std::wstring dll_directory();

class CPiperEngine final : public ISpTTSEngine, public ISpObjectWithToken, public ISpTokenUI {
public:
    CPiperEngine();
    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;
    STDMETHODIMP SetObjectToken(ISpObjectToken* token) override;
    STDMETHODIMP GetObjectToken(ISpObjectToken** token) override;
    STDMETHODIMP Speak(DWORD flags, REFGUID format_id, const WAVEFORMATEX* wfx, const SPVTEXTFRAG* frags, ISpTTSEngineSite* site) override;
    STDMETHODIMP GetOutputFormat(const GUID* target_id, const WAVEFORMATEX* target_wfx, GUID* out_id, WAVEFORMATEX** out_wfx) override;
    STDMETHODIMP IsUISupported(LPCWSTR type, void* extra, ULONG extra_size, IUnknown* obj, BOOL* supported) override;
    STDMETHODIMP DisplayUI(HWND parent, LPCWSTR title, LPCWSTR type, void* extra, ULONG extra_size, ISpObjectToken* token, IUnknown* obj) override;

    // Used by Speak (Task 6). Guarded by mutex_.
    TokenPaths paths();
    HostClient& client() { return client_; }
    std::wstring& client_voice() { return client_voice_; }
private:
    ~CPiperEngine();
    std::atomic<long> ref_{1};
    std::mutex mutex_;
    ISpObjectToken* token_ = nullptr;
    TokenPaths paths_;
    HostClient client_;              // only Speak touches it (SAPI serializes Speak per instance)
    std::wstring client_voice_;      // the voice client_ is connected to
};

HRESULT run_settings_ui(HWND parent, const std::wstring& install_dir);

} // namespace piper_sapi::engine
```

- [ ] **Step 1: Write the smoke test (part 1: enumeration, UI support, instantiation, empty Speak)**

`tests/sapi_smoke/sapi_smoke.cpp` (Task 6 extends it; write the frame now):
```cpp
// End-to-end through SAPI. Needs `python build.py register-dev` (elevated) first.
// Runs as x64 and x86; each loads its own bitness of PiperSapi.dll.
#include <windows.h>
#include <sapi.h>
#include <sphelper.h>
#include <atlbase.h>
#include <cstdio>
#include <string>
#include <vector>

static int g_failures = 0;
#define CHECK(cond, what) do { if (cond) std::printf("  ok   %s\n", what); else { std::printf("  FAIL %s\n", what); ++g_failures; } } while (0)

static CComPtr<ISpObjectToken> find_piper_token(const wchar_t* attributes) {
    CComPtr<IEnumSpObjectTokens> en;
    if (FAILED(SpEnumTokens(SPCAT_VOICES, attributes, nullptr, &en))) return nullptr;
    CComPtr<ISpObjectToken> tok;
    if (en->Next(1, &tok, nullptr) != S_OK) return nullptr;
    return tok;
}

int part1() {
    std::printf("part 1: token, UI support, engine instantiation (%zu-bit)\n", sizeof(void*) * 8);
    CComPtr<ISpObjectToken> tok = find_piper_token(L"Name=Piper TTS");
    CHECK(tok != nullptr, "token with Name=Piper TTS enumerated");
    if (!tok) return 1;
    { CSpDynamicString id; tok->GetId(&id); std::printf("  token id %ls\n", id.m_psz ? id.m_psz : L"?"); }
    CHECK(find_piper_token(L"Language=409") != nullptr, "found by Language=409");
    CHECK(find_piper_token(L"Language=809") != nullptr, "found by Language=809");
    BOOL ui = FALSE;
    CHECK(SUCCEEDED(tok->IsUISupported(SPDUI_EngineProperties, nullptr, 0, nullptr, &ui)) && ui, "IsUISupported(EngineProperties) TRUE");
    CComPtr<ISpVoice> voice;
    CHECK(SUCCEEDED(voice.CoCreateInstance(CLSID_SpVoice)), "SpVoice created");
    const ULONGLONG t0 = GetTickCount64();
    CHECK(SUCCEEDED(voice->SetVoice(tok)), "SetVoice(Piper TTS) succeeded (engine instantiated)");
    std::printf("  SetVoice took %llu ms\n", GetTickCount64() - t0);
    const ULONGLONG t1 = GetTickCount64();
    CHECK(SUCCEEDED(voice->Speak(L"", SPF_PURGEBEFORESPEAK, nullptr)), "empty purge Speak returns S_OK");
    CHECK(GetTickCount64() - t1 < 500, "empty Speak returned within 500 ms");
    return 0;
}

int part2();   // Task 6

int wmain(int argc, wchar_t** argv) {
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) { std::printf("CoInitializeEx failed\n"); return 2; }
    int rc = part1();
    if (rc == 0 && !(argc > 1 && !wcscmp(argv[1], L"--part1"))) rc = part2();
    CoUninitialize();
    std::printf(g_failures ? "SMOKE FAIL (%d)\n" : "SMOKE PASS\n", g_failures);
    return g_failures ? 1 : rc;
}
```
For this task `part2()` is a stub in the same file returning 0 and printing `part 2: not yet implemented`. `tests/CMakeLists.txt`:
```cmake
add_executable(sapi_smoke sapi_smoke/sapi_smoke.cpp)
target_link_libraries(sapi_smoke PRIVATE piper_common sapi ole32 oleaut32)
```
(`atlbase.h` needs ATL, which is installed; it is used only for `CComPtr` in the test, never in the product.)

- [ ] **Step 2: Build to see the test fail**

Run: `python build.py build` — the test builds already; `python build.py stage && python build.py register-dev` fails because `dist/stage/bin/x64/PiperSapi.dll` does not exist. That is the failing state.

- [ ] **Step 3: Implement the DLL**

`src/engine/CMakeLists.txt`:
```cmake
add_library(PiperSapi SHARED dllmain.cpp class_factory.cpp engine.cpp speak.cpp engine.rc PiperSapi.def)
target_link_libraries(PiperSapi PRIVATE piper_common sapi ole32 oleaut32 user32 shell32)
set_target_properties(PiperSapi PROPERTIES PREFIX "" OUTPUT_NAME "PiperSapi")
```
`src/engine/PiperSapi.def`:
```
LIBRARY PiperSapi
EXPORTS
    DllGetClassObject   PRIVATE
    DllCanUnloadNow     PRIVATE
    DllRegisterServer   PRIVATE
    DllUnregisterServer PRIVATE
```
`src/engine/engine.rc`: a `VS_VERSION_INFO` block with `FileDescription "Piper TTS SAPI 5 engine"`, `ProductName "Piper TTS"`, `FileVersion`/`ProductVersion` from `PIPER_SAPI_VERSION_*` (include `version.h`; the RC compiler gets the generated include dir through `piper_version`), `LegalCopyright "GPL v3; see LICENSES"`, `OriginalFilename "PiperSapi.dll"`.

`dllmain.cpp`:
```cpp
#include "engine.h"
#include "class_factory.h"
#include "version.h"
#include <shlwapi.h>
using namespace piper_sapi::engine;

static const CLSID kEngineClsid = {0xD845E8A9, 0x1AB1, 0x43D1, {0x91, 0x1B, 0x81, 0xB8, 0x1F, 0x7B, 0xCD, 0x0F}};

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_module = inst; DisableThreadLibraryCalls(inst); }
    return TRUE;
}
STDAPI DllGetClassObject(REFCLSID clsid, REFIID riid, void** ppv) {
    try {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (clsid != kEngineClsid) return CLASS_E_CLASSNOTAVAILABLE;
        auto* f = new (std::nothrow) ClassFactory();
        if (!f) return E_OUTOFMEMORY;
        const HRESULT hr = f->QueryInterface(riid, ppv);
        f->Release();
        return hr;
    } catch (...) { return E_FAIL; }
}
STDAPI DllCanUnloadNow() { return g_object_count.load() == 0 ? S_OK : S_FALSE; }
STDAPI DllRegisterServer() {
    try {
        wchar_t path[MAX_PATH * 2]; GetModuleFileNameW(g_module, path, MAX_PATH * 2);
        const std::wstring key = std::wstring(L"CLSID\\") + PIPER_SAPI_ENGINE_CLSID_STRING;
        HKEY k = nullptr;
        if (RegCreateKeyExW(HKEY_CLASSES_ROOT, key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS) return SELFREG_E_CLASS;
        const wchar_t* name = L"Piper TTS Engine";
        RegSetValueExW(k, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(name), static_cast<DWORD>((wcslen(name) + 1) * 2));
        HKEY ips = nullptr;
        RegCreateKeyExW(k, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &ips, nullptr);
        RegSetValueExW(ips, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(path), static_cast<DWORD>((wcslen(path) + 1) * 2));
        const wchar_t* model = L"Both";
        RegSetValueExW(ips, L"ThreadingModel", 0, REG_SZ, reinterpret_cast<const BYTE*>(model), static_cast<DWORD>((wcslen(model) + 1) * 2));
        RegCloseKey(ips); RegCloseKey(k);
        return S_OK;
    } catch (...) { return SELFREG_E_CLASS; }
}
STDAPI DllUnregisterServer() {
    const std::wstring key = std::wstring(L"CLSID\\") + PIPER_SAPI_ENGINE_CLSID_STRING;
    const LSTATUS st = RegDeleteTreeW(HKEY_CLASSES_ROOT, key.c_str());
    return (st == ERROR_SUCCESS || st == ERROR_FILE_NOT_FOUND) ? S_OK : SELFREG_E_CLASS;
}
```
`HKEY_CLASSES_ROOT` maps to the registry view of the regsvr32 that loaded the DLL, so the x86 DLL lands in `WOW6432Node` by itself.

`class_factory.h/.cpp`: a plain `IClassFactory` (`QueryInterface` for `IUnknown`/`IClassFactory`, refcount with `g_object_count` ++/--, `CreateInstance(outer, riid, ppv)`: `if (outer) return CLASS_E_NOAGGREGATION; auto* e = new (std::nothrow) CPiperEngine(); hr = e->QueryInterface(riid, ppv); e->Release(); return hr;`, `LockServer(lock)`: `lock ? ++g_object_count : --g_object_count; return S_OK`). Every method in `try/catch(...)`.

`engine.cpp`:
- `g_object_count`, `g_module` definitions; constructor `++g_object_count`, destructor releases `token_`, `--g_object_count`.
- `QueryInterface`: `IUnknown`/`ISpTTSEngine` → `static_cast<ISpTTSEngine*>(this)`, `ISpObjectWithToken`, `ISpTokenUI`; else `E_NOINTERFACE`.
- `SetObjectToken(token)`: `if (!token) return E_INVALIDARG; lock; release old; token->AddRef(); token_ = token; paths_ = read_token_paths(token); return S_OK;` — nothing else (no I/O).
- `GetObjectToken(out)`: `if (!out) return E_POINTER; lock; *out = token_; if (token_) token_->AddRef(); return token_ ? S_OK : S_FALSE;`
- `GetOutputFormat`: as in the spec, no state touched:
```cpp
if (!out_id || !out_wfx) return E_POINTER;
*out_id = SPDFID_WaveFormatEx;
auto* w = static_cast<WAVEFORMATEX*>(CoTaskMemAlloc(sizeof(WAVEFORMATEX)));
if (!w) return E_OUTOFMEMORY;
w->wFormatTag = WAVE_FORMAT_PCM; w->nChannels = 1; w->nSamplesPerSec = 22050; w->wBitsPerSample = 16;
w->nBlockAlign = 2; w->nAvgBytesPerSec = 44100; w->cbSize = 0;
*out_wfx = w; return S_OK;
```
- `IsUISupported`: `if (!supported) return E_POINTER; *supported = type && wcscmp(type, SPDUI_EngineProperties) == 0; return S_OK;`
- `DisplayUI`: `if (!type || wcscmp(type, SPDUI_EngineProperties)) return E_INVALIDARG; TokenPaths p = read_token_paths(token); return run_settings_ui(parent, p.install_dir);` (token may be NULL: `read_token_paths(nullptr)` then falls back to the DLL location).
- `read_token_paths`: for each of `InstallDir`, `VoicesDir`, `DefaultVoice`: `CSpDynamicString`-free version: `LPWSTR v = nullptr; if (token && SUCCEEDED(token->GetStringValue(L"InstallDir", &v)) && v) { out.install_dir = v; CoTaskMemFree(v); }`. Fallbacks: `install_dir = parent_directory(parent_directory(dll_directory()))`, `voices_dir = join_path(L"C:\\ProgramData\\Piper TTS", L"voices")` only if `install_dir` came from the fallback too (dev builds have a token, so this rarely matters), `default_voice = kDefaultVoiceId`.
- `run_settings_ui(parent, install_dir)`: as specified:
```cpp
HRESULT run_settings_ui(HWND parent, const std::wstring& install_dir) {
    try {
        const std::wstring exe = join_path(join_path(install_dir, L"bin"), L"PiperVoiceSettings.exe");
        if (!file_exists(exe)) { MessageBoxW(parent, L"Piper TTS Voice Settings was not found. Please reinstall Piper TTS.", L"Piper TTS", MB_OK | MB_ICONERROR); return S_OK; }
        std::wstring cmd = L"\"" + exe + L"\" --parent " + std::to_wstring(reinterpret_cast<uintptr_t>(parent));
        STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
        if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            MessageBoxW(parent, L"Piper TTS Voice Settings could not be started.", L"Piper TTS", MB_OK | MB_ICONERROR); return S_OK;
        }
        AllowSetForegroundWindow(pi.dwProcessId);
        const bool disable = parent && IsWindow(parent) && IsWindowEnabled(parent);
        if (disable) EnableWindow(parent, FALSE);
        for (;;) {
            const DWORD r = MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_ALLINPUT);
            if (r == WAIT_OBJECT_0 || r == WAIT_FAILED) break;
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        }
        if (disable) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        return S_OK;
    } catch (...) { return E_FAIL; }
}
```
- `speak.cpp` for this task: `STDMETHODIMP CPiperEngine::Speak(...) { return S_OK; }` (Task 6 replaces it).

- [ ] **Step 4: Build, stage, register, run part 1 on both architectures**

Run (the registration needs an elevated shell; in this project's Claude sessions the Bash tool must run it with the sandbox disabled):
```bash
python build.py build && python build.py stage && python build.py register-dev
build\x64\tests\sapi_smoke.exe --part1
build\x86\tests\sapi_smoke.exe --part1
```
Expected: every line `ok`, `SMOKE PASS` for both. Also check by hand that `reg query "HKLM\SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS" /s` and the `WOW6432Node` twin show the values, and that 64-bit and 32-bit PowerShell both list the voice:
```powershell
Add-Type -AssemblyName System.Speech; (New-Object System.Speech.Synthesis.SpeechSynthesizer).GetInstalledVoices() | % { $_.VoiceInfo.Name }
```
(`C:\Windows\SysWOW64\WindowsPowerShell\v1.0\powershell.exe` for the 32-bit view.) "Piper TTS" must appear in both.

- [ ] **Step 5: Commit**

```bash
git add src/engine tests
git commit -m "Engine DLL skeleton: COM class, token, output format, Settings button launcher, dev registration"
```

---

### Task 6: Speak: fragments to pieces, host streaming, events, abort and skip

**Files:**
- Create: `src/common/speak_plan.h`, `src/common/speak_plan.cpp`, `tests/unit/test_speak_plan.cpp`
- Modify: `src/engine/speak.cpp` (real implementation), `src/common/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/sapi_smoke/sapi_smoke.cpp` (part 2)

**Interfaces:**
- Consumes: `CPiperEngine::paths()/client()/client_voice()`, `HostClient`, `split_sentences`, `split_words`, `place_word_offsets`, `length_scale_for`, `load_user_settings`, `load_voice_config`, `apply_gain`, `Logger`.
- Produces: `speak_plan.h`:
```cpp
#pragma once
#include <windows.h>
#include <sapiddk.h>
#include <string>
#include <vector>

namespace piper_sapi {

struct PlanItem {
    enum class Kind { Text, Silence, Bookmark } kind = Kind::Text;
    std::wstring text;        // Text: what to synthesize (SpellOut: characters separated by ", " ); Bookmark: the name
    ULONG src_offset = 0;     // Text: ulTextSrcOffset of the fragment
    ULONG src_length = 0;     // Text: ulTextLen of the fragment
    int rate_adj = 0;         // Text: State.RateAdj
    ULONG volume = 100;       // Text: State.Volume (0..100)
    bool spell_out = false;   // Text: no word events, one piece
    ULONG silence_ms = 0;     // Silence
};

// Flattens the fragment list: Speak/Pronounce/Section -> Text (empty text dropped), SpellOut -> Text with
// spell_out, Silence -> Silence(SilenceMSecs), Bookmark -> Bookmark, ParseUnknownTag -> dropped.
std::vector<PlanItem> plan_fragments(const SPVTEXTFRAG* frags);
bool plan_has_speech(const std::vector<PlanItem>& plan);   // any Text with a non-whitespace character, or any Silence

} // namespace piper_sapi
```

- [ ] **Step 1: Write the failing unit test for the plan**

`tests/unit/test_speak_plan.cpp`:
```cpp
#include <doctest.h>
#include <string>
#include "speak_plan.h"

using namespace piper_sapi;

static SPVTEXTFRAG frag(SPVACTIONS action, const wchar_t* text, ULONG offset, SPVTEXTFRAG* next = nullptr) {
    SPVTEXTFRAG f{};
    f.pNext = next; f.State.eAction = action; f.State.Volume = 100; f.State.RateAdj = 0;
    f.pTextStart = text; f.ulTextLen = static_cast<ULONG>(wcslen(text)); f.ulTextSrcOffset = offset;
    return f;
}

TEST_CASE("speak, silence, bookmark and spell-out fragments") {
    SPVTEXTFRAG f4 = frag(SPVA_SpellOut, L"abc", 40);
    SPVTEXTFRAG f3 = frag(SPVA_Bookmark, L"mark42", 30, &f4);
    SPVTEXTFRAG f2 = frag(SPVA_Silence, L"", 20, &f3); f2.State.SilenceMSecs = 250;
    SPVTEXTFRAG f1 = frag(SPVA_Speak, L"Hello there.", 0, &f2); f1.State.RateAdj = 3; f1.State.Volume = 60;
    const auto plan = plan_fragments(&f1);
    REQUIRE(plan.size() == 4);
    CHECK(plan[0].kind == PlanItem::Kind::Text); CHECK(plan[0].text == L"Hello there."); CHECK(plan[0].src_offset == 0);
    CHECK(plan[0].src_length == 12); CHECK(plan[0].rate_adj == 3); CHECK(plan[0].volume == 60); CHECK_FALSE(plan[0].spell_out);
    CHECK(plan[1].kind == PlanItem::Kind::Silence); CHECK(plan[1].silence_ms == 250);
    CHECK(plan[2].kind == PlanItem::Kind::Bookmark); CHECK(plan[2].text == L"mark42");
    CHECK(plan[3].kind == PlanItem::Kind::Text); CHECK(plan[3].spell_out); CHECK(plan[3].text == L"a, b, c");
    CHECK(plan_has_speech(plan));
}

TEST_CASE("empty, whitespace and unknown-tag fragments carry no speech") {
    SPVTEXTFRAG e = frag(SPVA_Speak, L"", 0);
    CHECK(plan_fragments(&e).empty());
    CHECK_FALSE(plan_has_speech(plan_fragments(&e)));
    SPVTEXTFRAG ws = frag(SPVA_Speak, L"   ", 0);
    CHECK_FALSE(plan_has_speech(plan_fragments(&ws)));
    SPVTEXTFRAG unk = frag(SPVA_ParseUnknownTag, L"<foo>", 0);
    CHECK(plan_fragments(&unk).empty());
    SPVTEXTFRAG bm = frag(SPVA_Bookmark, L"only", 0);
    const auto only_bookmark = plan_fragments(&bm);
    CHECK(only_bookmark.size() == 1); CHECK_FALSE(plan_has_speech(only_bookmark));
    CHECK(plan_fragments(nullptr).empty());
}

TEST_CASE("pronounce and section fragments speak their text") {
    SPVTEXTFRAG s = frag(SPVA_Section, L"B", 5);
    SPVTEXTFRAG p = frag(SPVA_Pronounce, L"tomato", 0, &s);
    const auto plan = plan_fragments(&p);
    REQUIRE(plan.size() == 2);
    CHECK(plan[0].text == L"tomato"); CHECK(plan[1].text == L"B"); CHECK(plan[1].src_offset == 5);
}
```
Add `speak_plan.cpp` to `piper_common` and the test to `unit_tests`. `piper_common` now includes `sapiddk.h` in one file; that header is in the Windows SDK, no extra link input.

- [ ] **Step 2: Build to see it fail, then implement speak_plan.cpp**

`plan_fragments`: walk `pNext`; `text = std::wstring(f->pTextStart, f->ulTextLen)` (guard `pTextStart == nullptr`); switch on `f->State.eAction`: `SPVA_Speak`, `SPVA_Pronounce`, `SPVA_Section` → Text if `text` not empty; `SPVA_SpellOut` → Text with `spell_out = true` and `text` rebuilt as the characters (skipping whitespace) joined with `L", "`; `SPVA_Silence` → Silence with `State.SilenceMSecs`; `SPVA_Bookmark` → Bookmark with `text` as the name; `SPVA_ParseUnknownTag` and anything else → skip. `plan_has_speech`: any Silence item, or any Text item whose text has a character for which `!iswspace`.

Run `python build.py build && python build.py test` → 30 test cases pass on both architectures.

- [ ] **Step 3: Extend the smoke test with part 2 (the failing end-to-end test)**

Replace the `part2()` stub in `tests/sapi_smoke/sapi_smoke.cpp`:
```cpp
struct WavInfo { double seconds = 0; double rms = 0; };

static bool wav_info(const std::wstring& path, WavInfo& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{}; GetFileSizeEx(h, &size);
    std::vector<unsigned char> bytes(static_cast<size_t>(size.QuadPart));
    DWORD read = 0; ReadFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr); CloseHandle(h);
    if (read < 44) return false;
    // find the "data" chunk
    size_t pos = 12; size_t data_off = 0, data_len = 0; uint32_t rate = 22050; uint16_t bits = 16, channels = 1;
    while (pos + 8 <= read) {
        const uint32_t len = *reinterpret_cast<const uint32_t*>(&bytes[pos + 4]);
        if (!memcmp(&bytes[pos], "fmt ", 4)) { channels = *reinterpret_cast<const uint16_t*>(&bytes[pos + 10]); rate = *reinterpret_cast<const uint32_t*>(&bytes[pos + 12]); bits = *reinterpret_cast<const uint16_t*>(&bytes[pos + 22]); }
        if (!memcmp(&bytes[pos], "data", 4)) { data_off = pos + 8; data_len = std::min<size_t>(len, read - data_off); break; }
        pos += 8 + len + (len & 1);
    }
    if (!data_off || bits != 16) return false;
    const size_t n = data_len / 2; const auto* s = reinterpret_cast<const int16_t*>(&bytes[data_off]);
    double acc = 0; for (size_t i = 0; i < n; ++i) acc += double(s[i]) * s[i];
    out.seconds = double(n) / channels / rate; out.rms = n ? std::sqrt(acc / n) : 0;
    return true;
}

static bool speak_to_wav(ISpVoice* voice, const wchar_t* text, const std::wstring& path, WavInfo& info) {
    CComPtr<ISpStream> stream;
    CSpStreamFormat fmt; fmt.AssignFormat(SPSF_22kHz16BitMono);
    if (FAILED(SPBindToFile(path.c_str(), SPFM_CREATE_ALWAYS, &stream, &fmt.FormatId(), fmt.WaveFormatExPtr()))) return false;
    if (FAILED(voice->SetOutput(stream, TRUE))) return false;
    const HRESULT hr = voice->Speak(text, SPF_DEFAULT, nullptr);
    voice->SetOutput(nullptr, TRUE);
    stream->Close();
    return SUCCEEDED(hr) && wav_info(path, info);
}

int part2() {
    std::printf("part 2: audio, rate, volume, events, abort, two voices (%zu-bit)\n", sizeof(void*) * 8);
    CComPtr<ISpObjectToken> tok = find_piper_token(L"Name=Piper TTS");
    CComPtr<ISpVoice> voice; voice.CoCreateInstance(CLSID_SpVoice); voice->SetVoice(tok);
    wchar_t tmp[MAX_PATH]; GetTempPathW(MAX_PATH, tmp);
    const std::wstring base = std::wstring(tmp) + L"piper_smoke_" + (sizeof(void*) == 8 ? L"x64" : L"x86");
    const wchar_t* text = L"Hello from Piper. This is a test of the Piper text to speech engine, speaking through SAPI five.";

    WavInfo a{};
    const ULONGLONG t0 = GetTickCount64();
    CHECK(speak_to_wav(voice, text, base + L"_a.wav", a), "spoke to a WAV file");
    std::printf("  %.2f s of audio, rms %.0f, in %llu ms\n", a.seconds, a.rms, GetTickCount64() - t0);
    CHECK(a.seconds > 3.0 && a.seconds < 12.0, "duration between 3 and 12 s");
    CHECK(a.rms > 300, "not silent");

    voice->SetRate(5); WavInfo fast{}; CHECK(speak_to_wav(voice, text, base + L"_fast.wav", fast), "rate +5 spoken");
    voice->SetRate(-5); WavInfo slow{}; CHECK(speak_to_wav(voice, text, base + L"_slow.wav", slow), "rate -5 spoken");
    voice->SetRate(0);
    std::printf("  fast %.2f s, normal %.2f s, slow %.2f s\n", fast.seconds, a.seconds, slow.seconds);
    CHECK(fast.seconds < a.seconds * 0.8, "rate +5 is clearly shorter");
    CHECK(slow.seconds > a.seconds * 1.25, "rate -5 is clearly longer");

    voice->SetVolume(50); WavInfo half{}; CHECK(speak_to_wav(voice, text, base + L"_half.wav", half), "volume 50 spoken");
    voice->SetVolume(100);
    std::printf("  rms full %.0f, half %.0f\n", a.rms, half.rms);
    CHECK(half.rms > a.rms * 0.3 && half.rms < a.rms * 0.7, "volume 50 roughly halves the level");

    std::printf("  events (plays on the default device)\n");
    voice->SetOutput(nullptr, TRUE);
    const ULONGLONG interest = SPFEI(SPEI_SENTENCE_BOUNDARY) | SPFEI(SPEI_WORD_BOUNDARY) | SPFEI(SPEI_TTS_BOOKMARK) | SPFEI(SPEI_END_INPUT_STREAM);
    voice->SetInterest(interest, interest);
    voice->SetNotifyWin32Event();
    CHECK(SUCCEEDED(voice->Speak(L"One two three. <bookmark mark=\"42\"/> Four five.", SPF_ASYNC | SPF_IS_XML, nullptr)), "async XML speak started");
    int sentences = 0, words = 0, bookmarks = 0; bool ended = false; ULONGLONG last_word_offset = 0; bool increasing = true; std::wstring mark;
    const ULONGLONG deadline = GetTickCount64() + 30000;
    while (!ended && GetTickCount64() < deadline) {
        voice->WaitForNotifyEvent(100);
        CSpEvent ev;
        while (ev.GetFrom(voice) == S_OK) {
            if (ev.eEventId == SPEI_SENTENCE_BOUNDARY) ++sentences;
            else if (ev.eEventId == SPEI_WORD_BOUNDARY) { ++words; if (ev.ullAudioStreamOffset < last_word_offset) increasing = false; last_word_offset = ev.ullAudioStreamOffset; }
            else if (ev.eEventId == SPEI_TTS_BOOKMARK) { ++bookmarks; mark = ev.String() ? ev.String() : L""; CHECK(ev.wParam == 42, "bookmark wParam is the number"); }
            else if (ev.eEventId == SPEI_END_INPUT_STREAM) ended = true;
        }
    }
    std::printf("  sentences %d, words %d, bookmarks %d (%ls), ended %d\n", sentences, words, bookmarks, mark.c_str(), ended);
    CHECK(ended, "end of stream arrived");
    CHECK(sentences >= 2, "at least two sentence events");
    CHECK(words == 5, "five word events");
    CHECK(increasing, "word offsets never decrease");
    CHECK(bookmarks == 1 && mark == L"42", "bookmark event with its string");

    std::printf("  abort\n");
    std::wstring longtext; for (int i = 0; i < 12; ++i) longtext += L"This sentence is here to make the utterance long enough to interrupt. ";
    voice->Speak(longtext.c_str(), SPF_ASYNC, nullptr);
    Sleep(1500);
    const ULONGLONG ta = GetTickCount64();
    voice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
    voice->WaitUntilDone(5000);
    const ULONGLONG stop_ms = GetTickCount64() - ta;
    std::printf("  stop took %llu ms\n", stop_ms);
    CHECK(stop_ms < 500, "purge stopped speech within 500 ms");

    std::printf("  two voices in one process\n");
    CComPtr<ISpVoice> v2; v2.CoCreateInstance(CLSID_SpVoice); v2->SetVoice(tok);
    WavInfo b1{}, b2{};
    CHECK(speak_to_wav(voice, L"Voice one speaking.", base + L"_v1.wav", b1) && b1.seconds > 0.5, "first voice spoke");
    CHECK(speak_to_wav(v2, L"Voice two speaking.", base + L"_v2.wav", b2) && b2.seconds > 0.5, "second voice spoke");
    return 0;
}
```
(`CSpStreamFormat`, `CSpEvent`, `SPBindToFile` come from `sphelper.h`.)

Run `python build.py build && build\x64\tests\sapi_smoke.exe` → part 1 passes, part 2 FAILS (no audio: `Speak` is still the stub).

- [ ] **Step 4: Implement speak.cpp**

Structure:
```cpp
namespace {
using namespace piper_sapi;
using namespace piper_sapi::engine;

struct Piece { std::wstring text; ULONG src_offset; ULONG src_length; int rate_adj; ULONG volume; bool spell_out; bool last_in_plan; uint32_t request_id = 0; };

class SpeakSession {
public:
    SpeakSession(CPiperEngine& engine, ISpTTSEngineSite* site) : engine_(engine), site_(site) {}
    HRESULT run(const SPVTEXTFRAG* frags);
private:
    // SAPI side
    bool aborted();                                   // GetActions() & SPVES_ABORT
    void poll_rate_volume();                          // SPVES_RATE / SPVES_VOLUME -> rate_, volume_
    bool wants(SPEVENTENUM e) const { return (interest_ & (1ull << e)) != 0; }
    void add_bookmark(const std::wstring& name);
    void add_sentence_event(ULONG offset, ULONG length);
    void add_word_events(const Piece& p, uint64_t piece_bytes);
    HRESULT write_pcm(std::vector<int16_t>& pcm, float gain);       // <= 100 ms slices, GetActions before each
    HRESULT write_silence_ms(ULONG ms);
    // host side
    HRESULT connect();                                 // uses engine_.client(), spawns if needed, polls aborted()
    bool send_piece(Piece& p);                         // fills request_id
    enum class PieceResult { Ok, Cancelled, Error, Lost };
    PieceResult collect(const Piece& p, std::vector<int16_t>& pcm);   // reads frames until DONE(p.request_id)
    void cancel_outstanding();                         // CANCEL + drain every sent-but-unfinished piece
    HRESULT speak_text(const std::vector<Piece>& pieces);
    CPiperEngine& engine_; ISpTTSEngineSite* site_;
    UserSettings settings_; TokenPaths paths_; VoiceConfig config_; std::wstring voice_id_;
    ULONGLONG interest_ = 0; long rate_ = 0; USHORT volume_ = 100; ULONGLONG bytes_ = 0;
    std::vector<uint32_t> in_flight_;                  // request ids sent and not yet DONE
    int reconnects_ = 0;
};
}
```
`run(frags)`:
1. `plan = plan_fragments(frags)`; `site_->GetEventInterest(&interest_)`; `site_->GetRate(&rate_)`; `site_->GetVolume(&volume_)`; `bytes_ = 0`.
2. If `!plan_has_speech(plan)`: for each Bookmark item `add_bookmark(name)`; return `S_OK`.
3. `settings_ = load_user_settings(); paths_ = engine_.paths(); voice_id_ = settings_.active_voice.empty() ? paths_.default_voice : settings_.active_voice;` if `!file_exists(join_path(paths_.voices_dir, voice_id_ + L".onnx"))` fall back to `paths_.default_voice` (log it); load `config_` from the `.onnx.json` (failure → log, return `E_FAIL`).
4. `hr = connect()`; `E_ABORT`-style early exit: when `connect` reports Aborted return `S_OK`; Timeout/HostFailed → log + `E_FAIL`.
5. Build the piece list: for each plan item in order, keep a vector of "steps": Text items expand to pieces via `split_sentences(text, 200)` (spell_out: one piece = whole text); Silence and Bookmark stay single steps. Mark the last Text piece in the whole plan with `last_in_plan`.
6. Execute steps in order: Bookmark → `add_bookmark`; Silence → `write_silence_ms`; a run of consecutive Text pieces → `speak_text(run)`. Any `FAILED(hr)` or abort → stop; abort returns `S_OK`.

`speak_text(pieces)` with the two-deep window:
```cpp
size_t next_to_send = 0;
auto top_up = [&] { while (next_to_send < pieces.size() && in_flight_.size() < 2) { if (!send_piece(pieces[next_to_send])) return false; ++next_to_send; } return true; };
if (!top_up()) return handle_lost();   // host gone: reconnect once (reconnects_++ <= 1) and retry from the current piece, else E_FAIL
for (size_t i = 0; i < pieces.size(); ++i) {
    std::vector<int16_t> pcm;
    const PieceResult r = collect(pieces[i], pcm);          // polls aborted() while waiting
    if (r == PieceResult::Lost) { reconnect-once-or-E_FAIL; resend pieces[i..] (clear in_flight_, next_to_send = i, top_up()); --i; continue; }
    if (aborted()) { cancel_outstanding(); return S_OK; }
    if (!top_up()) ...;                                       // keep two in flight
    if (r == PieceResult::Error) continue;                    // the host logged it; skip this piece
    if (r == PieceResult::Cancelled) continue;
    // SKIP handling: if a skip was requested during collect, see below
    add_sentence_event(pieces[i].src_offset, pieces[i].src_length);   // whole fragment text offsets for spell_out; piece offsets otherwise
    if (!pieces[i].spell_out) add_word_events(pieces[i], pcm.size() * 2);
    const float gain = (volume_ / 100.0f) * (pieces[i].volume / 100.0f);
    HRESULT hr = write_pcm(pcm, gain);
    if (hr == S_FALSE) { cancel_outstanding(); return S_OK; }  // aborted mid-write
    if (FAILED(hr)) return hr;
    if (!pieces[i].last_in_plan && settings_.sentence_pause_ms > 0) { hr = write_silence_ms(settings_.sentence_pause_ms); if (hr == S_FALSE) { cancel_outstanding(); return S_OK; } }
}
return S_OK;
```
Piece text offsets: `split_sentences` returns spans relative to the fragment text; `Piece.src_offset = item.src_offset + span.offset`, `src_length = span.length`.

`send_piece(p)`: `SynthRequest r; r.request_id = client.next_request_id(); r.speaker_id = settings_.speaker_id; r.length_scale = length_scale_for(config_.length_scale, settings_.speed, rate_ + p.rate_adj); r.noise_scale = settings_.noise_scale.value_or(config_.noise_scale); r.noise_w = settings_.noise_w.value_or(config_.noise_w); r.text = to_utf8(p.text);` → `client.send_synth(r)`; push id into `in_flight_`; `p.request_id = id`. (`rate_` is re-read by `poll_rate_volume()` whenever `GetActions` reports `SPVES_RATE`, so pieces sent later use the new rate.)

`collect(p, pcm)`: loop `client.read(frame, 50, [&]{ return aborted(); })`: `Aborted` → return Cancelled (the caller sees `aborted()`); `Timeout` → `poll_rate_volume()` and continue (no overall timeout: the host answers or dies; a dead host shows up as Closed); `Closed` → return Lost; `Audio` with `request_id == p.request_id` → append pcm (frames of other ids cannot arrive before this id's DONE because the host is FIFO, but tolerate them by ignoring); `Done` with the id → erase from `in_flight_`, return Ok/Cancelled/Error by status; `Error` with the id → log, keep waiting for its Done; `Pong`/others → ignore.

`write_pcm(pcm, gain)`: `apply_gain(pcm, gain)` (skip when gain == 1); slice = 2205 samples (100 ms); for each slice: `DWORD actions = site_->GetActions(); if (actions & SPVES_ABORT) return S_FALSE; if (actions & (SPVES_RATE | SPVES_VOLUME)) poll_rate_volume();` (a volume change applies to the next piece; applying it mid-piece would need re-scaling—skip); `if (actions & SPVES_SKIP) { handle_skip(); }`; `ULONG written = 0; HRESULT hr = site_->Write(slice_ptr, slice_bytes, &written); if (FAILED(hr)) return hr; bytes_ += slice_bytes;` (count what we asked to write, never `written`). Return `S_OK`.

`handle_skip()`: `SPVSKIPTYPE type; long count; if (SUCCEEDED(site_->GetSkipInfo(&type, &count)) && type == SPVSKIPTYPE_SENTENCE && count > 0)`: set `skip_pieces_ = count` and `skip_current_ = true` so `write_pcm` returns a special code (`S_FALSE` plus `skipping_ = true`) that makes `speak_text` drop the rest of the current piece, cancel and drop the next `count - 1` pieces (send CANCEL for in-flight ones, keep their Done frames flowing through `collect`), then `site_->CompleteSkip(actually_skipped)`; `count <= 0` or other types → `site_->CompleteSkip(0)` and continue normally.

`write_silence_ms(ms)`: bytes = `((ms * 22050 + 500) / 1000) * 2`, written in 100 ms zero slices with the same `GetActions` checks.

Events: `add_sentence_event(off, len)`: `SPEVENT e{}; e.eEventId = SPEI_SENTENCE_BOUNDARY; e.elParamType = SPET_LPARAM_IS_UNDEFINED; e.ullAudioStreamOffset = bytes_; e.wParam = len; e.lParam = off; if (wants(SPEI_SENTENCE_BOUNDARY)) site_->AddEvents(&e, 1);`. `add_word_events(p, piece_bytes)`: `words = split_words(p.text)`, `offs = place_word_offsets(p.text, words, piece_bytes)`; one `SPEVENT` per word with `ullAudioStreamOffset = bytes_ + offs[i]`, `wParam = words[i].length`, `lParam = p.src_offset + words[i].offset`; `AddEvents(events.data(), count)` in one call, only `if (wants(SPEI_WORD_BOUNDARY))`. `add_bookmark(name)`: `SPEI_TTS_BOOKMARK`, `SPET_LPARAM_IS_STRING`, `lParam = (LPARAM)name.c_str()`, `wParam = _wtol(name.c_str())`, offset `bytes_`, only `if (wants(SPEI_TTS_BOOKMARK))`.

`aborted()`: `return (site_->GetActions() & SPVES_ABORT) != 0;` `poll_rate_volume()`: `site_->GetRate(&rate_); site_->GetVolume(&volume_);`.

`connect()`: `HostClient& c = engine_.client(); if (c.connected() && engine_.client_voice() == voice_id_) { if (c.send_ping()) { /* wait for Pong up to 2 s; Closed -> fall through to reconnect */ } }` — simpler and sufficient: try to reuse; if the first `send_synth` fails or `collect` reports Lost, the Lost path reconnects. So: `if (c.connected() && engine_.client_voice() == voice_id_) return S_OK; c.close(); HostLocation where{ join_path(join_path(paths_.install_dir, L"bin"), L"PiperSapiHost.exe"), paths_.voices_dir, join_path(paths_.install_dir, L"espeak-ng-data"), voice_id_ }; std::wstring err; const auto r = c.connect(where, 20000, [&]{ return aborted(); }, err); switch (r) { Ok: engine_.client_voice() = voice_id_; return S_OK; Aborted: return S_FALSE; default: log; return E_FAIL; }` — and `run()` treats `S_FALSE` from `connect()` as "aborted, return S_OK".

`cancel_outstanding()`: for each id in `in_flight_`: `client.send_cancel(id)`; then read frames (timeout 2 s total) until every id's Done arrived or the pipe closed; clear `in_flight_`.

`CPiperEngine::Speak`:
```cpp
STDMETHODIMP CPiperEngine::Speak(DWORD, REFGUID, const WAVEFORMATEX*, const SPVTEXTFRAG* frags, ISpTTSEngineSite* site) {
    try {
        if (!site) return E_INVALIDARG;
        SpeakSession session(*this, site);
        return session.run(frags);
    } catch (const std::bad_alloc&) { return E_OUTOFMEMORY; }
      catch (...) { return E_FAIL; }
}
```
Debug logging: when `settings_.debug` is set, `global_log().open(%LOCALAPPDATA%\Piper TTS\logs\sapi.log)` once per process and log each Speak (pieces, bytes, outcome); connection and host failures are always logged there (open the log lazily on first error too).

- [ ] **Step 5: Build, re-stage, run the smoke on both architectures**

Run:
```bash
python build.py build && python build.py stage
build\x64\tests\sapi_smoke.exe
build\x86\tests\sapi_smoke.exe
```
(`register-dev` from Task 5 still points at `dist/stage`, so re-staging is enough; no re-registration needed as long as the paths did not change. If a SAPI host still has the old DLL loaded — e.g. a PowerShell left open — staging fails to overwrite it: close that program.)
Expected: `SMOKE PASS` for both, with the events block reporting `sentences 2, words 5, bookmarks 1 (42)`, stop under 500 ms. Listen once: `powershell -c "Add-Type -AssemblyName System.Speech; $s = New-Object System.Speech.Synthesis.SpeechSynthesizer; $s.SelectVoice('Piper TTS'); $s.Speak('Piper TTS is now a Windows voice.')"`.

- [ ] **Step 6: Run everything and commit**

Run: `python build.py test --sapi` → `ALL TESTS PASSED`.
```bash
git add src tests
git commit -m "Engine Speak: sentence pieces streamed from the host, events, rate, volume, abort and skip"
```

(Continue with part 3: `docs/superpowers/plans/2026-10-25-piper-sapi5-voice-part3.md`.)
