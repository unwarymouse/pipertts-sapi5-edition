// Drives a real PiperSapiHost.exe over its pipe. Usage:
//   host_test --host <PiperSapiHost.exe> --voices-dir <dir> --espeak-data <dir> --voice <id>
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "host_client.h"
#include "paths.h"
#include "pipe_io.h"

using namespace piper_sapi;
using namespace piper_sapi::proto;

static int g_failures = 0;
#define CHECK(cond, what) do { if (cond) std::printf("  ok   %s\n", what); else { std::printf("  FAIL %s\n", what); ++g_failures; } } while (0)

struct Collected { std::vector<AudioFrame> audio; DoneMsg done{}; bool got_done = false; std::wstring error; };

// Reads frames until request `id`'s DONE or the timeout; cancel_after_first_audio sends its CANCEL on the first AUDIO.
static Collected collect(HostClient& c, uint32_t id, bool cancel_after_first_audio, DWORD timeout_ms) {
    Collected out;
    const ULONGLONG deadline = GetTickCount64() + timeout_ms;
    bool cancelled = false;
    while (GetTickCount64() < deadline) {
        Frame f;
        const auto st = c.read(f, 500);
        if (st == PipeStream::ReadStatus::Timeout) continue;
        if (st != PipeStream::ReadStatus::Ok) { out.error = L"pipe closed"; return out; }
        if (f.type == MsgType::Audio) {
            AudioFrame a; if (decode_audio(f.payload, a) && a.request_id == id) out.audio.push_back(std::move(a));
            if (cancel_after_first_audio && !cancelled) { c.send_cancel(id); cancelled = true; }
        } else if (f.type == MsgType::Done) {
            DoneMsg d; if (decode_done(f.payload, d) && d.request_id == id) { out.done = d; out.got_done = true; return out; }
        } else if (f.type == MsgType::Error) {
            ErrorMsg e; decode_error(f.payload, e); std::printf("  host error %d: %s\n", e.code, e.message.c_str());
        }
    }
    out.error = L"timeout";
    return out;
}

static Collected synth_and_collect(HostClient& c, const std::string& text, bool cancel_after_first_audio = false, DWORD timeout_ms = 30000) {
    SynthRequest r; r.request_id = c.next_request_id(); r.text = text;
    if (!c.send_synth(r)) { Collected out; out.error = L"send failed"; return out; }
    return collect(c, r.request_id, cancel_after_first_audio, timeout_ms);
}

static bool indices_in_order(const Collected& c) {
    for (size_t i = 0; i < c.audio.size(); ++i) if (c.audio[i].chunk_index != i) return false;
    return true;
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

// True once a host listens on `name`, polled for up to timeout_ms. A probe that opens the pipe closes it at once.
static bool wait_for_pipe(const std::wstring& name, DWORD timeout_ms) {
    const ULONGLONG deadline = GetTickCount64() + timeout_ms;
    for (;;) {
        HANDLE h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return true; }
        if (GetLastError() == ERROR_PIPE_BUSY) return true;   // there, with every instance taken for a moment
        if (GetTickCount64() >= deadline) return false;
        Sleep(50);
    }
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
    CHECK(two.audio.size() >= 2 && indices_in_order(two), "two chunks, indices 0 and 1");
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
      // Its pipe first, so connect() attaches to this host: a host connect() started would lose the race for the
      // pipe name and exit 0 at once, which would pass for an idle exit.
      CHECK(wait_for_pipe(HostClient::pipe_name(idle), 10000), "idle host's pipe is up");
      HostClient ic; const auto r = ic.connect(idle, 30000, [] { return false; }, e);
      CHECK(r == HostClient::ConnectResult::Ok, "idle host connected");
      ic.close();
      const ULONGLONG left_at = GetTickCount64();
      DWORD code = 99; const bool exited = p && wait_exit(p, 15000, &code);
      const ULONGLONG after = GetTickCount64() - left_at;
      std::printf("  exit %s %llu ms after the client left\n", exited ? "came" : "not seen", after);
      CHECK(exited && code == 0, "idle host exited with 0 within 15 s of the last client leaving");
      CHECK(exited && after + 500 >= idle.idle_seconds * 1000ull, "not before its idle time");
      if (p) CloseHandle(p); }

    std::printf("10. a client that stops reading holds up nobody else\n");
    { HostClient a, b; std::wstring e;
      const bool both = a.connect(loc, 30000, [] { return false; }, e) == HostClient::ConnectResult::Ok &&
                        b.connect(loc, 30000, [] { return false; }, e) == HostClient::ConnectResult::Ok;
      CHECK(both, "clients A and B connected");
      if (both) {
          SynthRequest ra; ra.request_id = a.next_request_id(); ra.text = longtext;
          const ULONGLONG ta = GetTickCount64();
          CHECK(a.send_synth(ra), "A asked for ten sentences and reads nothing for 3 s");
          Sleep(200);   // A's request is queued first
          const ULONGLONG tb = GetTickCount64();
          auto quick = synth_and_collect(b, "Hello from the other client.", false, 2500);
          const ULONGLONG b_ms = GetTickCount64() - tb;
          std::printf("  B's DONE %llu ms after its SYNTH\n", b_ms);
          CHECK(quick.got_done && quick.done.status == kDoneOk && b_ms <= 2500, "B's one sentence done within 2.5 s");
          const ULONGLONG waited = GetTickCount64() - ta;
          if (waited < 3000) Sleep(static_cast<DWORD>(3000 - waited));
          auto late = collect(a, ra.request_id, false, 30000);
          std::printf("  A read late: %zu chunks, done %d status %u\n", late.audio.size(), late.got_done ? 1 : 0, late.done.status);
          CHECK(late.got_done && late.done.status == kDoneOk && late.audio.size() == 10 && indices_in_order(late),
                "A still gets all ten chunks in order and its DONE");
      } }

    std::printf("11. the host's pipe admits SYSTEM, the Administrators and this user, and nobody else\n");
    { // A probe with READ_CONTROL only: the host takes it for a client that leaves at once.
      const std::wstring name = HostClient::pipe_name(loc);
      HANDLE probe = INVALID_HANDLE_VALUE;
      for (int attempt = 0; attempt < 10 && probe == INVALID_HANDLE_VALUE; ++attempt) {
          probe = CreateFileW(name.c_str(), READ_CONTROL, 0, nullptr, OPEN_EXISTING, 0, nullptr);
          if (probe == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY) WaitNamedPipeW(name.c_str(), 100);
          else break;
      }
      PACL dacl = nullptr; PSECURITY_DESCRIPTOR sd = nullptr;
      const DWORD rc = probe == INVALID_HANDLE_VALUE ? GetLastError()
                     : GetSecurityInfo(probe, SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &dacl, nullptr, &sd);
      bool system = false, admins = false, user = false; int others = 0;
      for (DWORD i = 0; rc == ERROR_SUCCESS && dacl && i < dacl->AceCount; ++i) {
          ACCESS_ALLOWED_ACE* ace = nullptr;
          LPWSTR text = nullptr;
          if (!GetAce(dacl, i, reinterpret_cast<void**>(&ace)) || ace->Header.AceType != ACCESS_ALLOWED_ACE_TYPE ||
              !ConvertSidToStringSidW(&ace->SidStart, &text)) { ++others; continue; }
          const std::wstring sid = text;
          LocalFree(text);
          const bool full = (ace->Mask & FILE_ALL_ACCESS) == FILE_ALL_ACCESS;
          std::printf("  ACE %ls mask 0x%08lX\n", sid.c_str(), static_cast<unsigned long>(ace->Mask));
          if (full && sid == L"S-1-5-18") system = true;
          else if (full && sid == L"S-1-5-32-544") admins = true;
          else if (full && sid == current_user_sid()) user = true;
          else ++others;
      }
      CHECK(rc == ERROR_SUCCESS && dacl, "the DACL was read through a client handle");
      CHECK(system && admins && user, "full access for SYSTEM, the Administrators and this user");
      CHECK(others == 0, "no other ACE (no Everyone, no anonymous)");
      if (sd) LocalFree(sd);
      if (probe != INVALID_HANDLE_VALUE) CloseHandle(probe); }

    std::printf("12. a program that took the voice's pipe name first gets no HELLO, and no SHUTDOWN from --shutdown\n");
    { HostLocation fake = loc; fake.pipe_override = loc.pipe_override + L".fake";
      // True when the client that came to this server instance closed its end without writing a byte.
      const auto received_nothing = [](HANDLE instance) {
          DWORD waiting = 0;
          const BOOL peeked = instance != INVALID_HANDLE_VALUE && PeekNamedPipe(instance, nullptr, 0, nullptr, &waiting, nullptr);
          const DWORD peek_error = peeked ? ERROR_SUCCESS : GetLastError();
          return peeked ? waiting == 0 : peek_error == ERROR_BROKEN_PIPE || peek_error == ERROR_PIPE_NOT_CONNECTED;
      };
      DWORD create_error = 0;
      const HANDLE server = create_pipe_instance(fake.pipe_override, true, &create_error);   // this test process, not PiperSapiHost.exe
      CHECK(server != INVALID_HANDLE_VALUE, "fake server pipe created");
      HostClient fc; std::wstring e;
      const ULONGLONG tf = GetTickCount64();
      const auto r = fc.connect(fake, 5000, [] { return false; }, e);
      std::printf("  result %d after %llu ms: %ls\n", static_cast<int>(r), GetTickCount64() - tf, e.c_str());
      CHECK(r == HostClient::ConnectResult::HostFailed && e.find(L"another program answered") != std::wstring::npos,
            "connect fails: another program answered on the voice pipe");
      CHECK(e.find(L"(process " + std::to_wstring(GetCurrentProcessId()) + L", ") != std::wstring::npos &&
                e.find(L"host_test.exe)") != std::wstring::npos,
            "the message names the process that answered: its id and image");
      CHECK(received_nothing(server), "the fake server received nothing");
      // A second, listening instance for PiperSapiHost.exe --shutdown, which checks the server's image before it writes.
      const HANDLE second = create_pipe_instance(fake.pipe_override, false, &create_error);
      std::wstring command = L"\"" + loc.host_exe + L"\" --shutdown --pipe " + fake.pipe_override;
      STARTUPINFOW si{}; si.cb = sizeof si;
      PROCESS_INFORMATION pi{};
      const ULONGLONG ts = GetTickCount64();
      const bool started = second != INVALID_HANDLE_VALUE &&
                           CreateProcessW(loc.host_exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi);
      DWORD code = 99;
      const bool exited = started && wait_exit(pi.hProcess, 15000, &code);
      const ULONGLONG shutdown_ms = GetTickCount64() - ts;
      std::printf("  --shutdown on it: exit %lu after %llu ms\n", static_cast<unsigned long>(code), shutdown_ms);
      CHECK(exited && code == 0 && shutdown_ms < 3000, "--shutdown on a server that is not PiperSapiHost.exe returns at once (exit 0)");
      CHECK(received_nothing(second), "and sent it nothing (no SHUTDOWN)");
      if (started) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
      if (second != INVALID_HANDLE_VALUE) CloseHandle(second);
      if (server != INVALID_HANDLE_VALUE) CloseHandle(server); }

    std::printf("13. shutdown\n");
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
