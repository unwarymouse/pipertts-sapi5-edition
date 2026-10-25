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
