// PiperSapiHost.exe: loads one Piper voice and serves it over a named pipe (server.h), or stops running hosts.
#include <windows.h>
#include <atomic>
#include <cstdio>
#include <cwchar>
#include <cwctype>
#include <iterator>
#include <string>
#include <thread>
#include <vector>
#include "logger.h"
#include "paths.h"
#include "pipe_io.h"
#include "server.h"
#include "synth.h"
#include "version.h"

using namespace piper_sapi;

namespace {

constexpr int kExitOk = 0;
constexpr int kExitLoadFailed = 2;
constexpr int kExitBadArguments = 3;

const wchar_t kUsage[] =
    L"usage:\n"
    L"  PiperSapiHost.exe --voice <id> --voices-dir <dir> --espeak-data <dir> [--idle-seconds N] [--pipe <name>]\n"
    L"  PiperSapiHost.exe --shutdown --voice <id> [--pipe <name>]\n"
    L"  PiperSapiHost.exe --shutdown-all --voices-dir <dir>\n";

struct Args {
    std::wstring voice, voices_dir, espeak_data, pipe;
    int idle_seconds = 600;
    bool shutdown = false, shutdown_all = false;
};

bool parse_args(int argc, wchar_t** argv, Args& a) {
    for (int i = 1; i < argc; ++i) {
        const std::wstring option = argv[i];
        if (option == L"--shutdown") { a.shutdown = true; continue; }
        if (option == L"--shutdown-all") { a.shutdown_all = true; continue; }
        if (i + 1 >= argc) return false;
        const std::wstring value = argv[++i];
        if (option == L"--voice") a.voice = value;
        else if (option == L"--voices-dir") a.voices_dir = value;
        else if (option == L"--espeak-data") a.espeak_data = value;
        else if (option == L"--pipe") a.pipe = value;
        else if (option == L"--idle-seconds") {
            wchar_t* end = nullptr;
            const long n = std::wcstol(value.c_str(), &end, 10);
            if (value.empty() || *end != L'\0' || n < 1) return false;
            a.idle_seconds = static_cast<int>(n);
        } else {
            return false;
        }
    }
    return true;
}

// SHUTDOWN to the host on `pipe_name`, if one listens, a short wait for its DONE, then up to 5 s for the host process
// to exit, so that the files it held (its exe, piper.dll, the model) can be replaced or deleted once this returns
// (Setup, the uninstaller and the Settings window rely on that). Never starts a host.
void send_shutdown_to(const std::wstring& pipe_name) {
    HANDLE h = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 10; ++attempt) {   // busy: the host is between two pipe instances
        // Identification only: whatever holds the name cannot act as Setup, which runs this elevated.
        h = CreateFileW(pipe_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                        FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
        if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_PIPE_BUSY) break;
        WaitNamedPipeW(pipe_name.c_str(), 100);
    }
    if (h == INVALID_HANDLE_VALUE) return;
    // The host's process, opened before the SHUTDOWN so that its id cannot name another process by the time it is
    // waited on. Without it (no rights, say) this only waits for the DONE, as before.
    ULONG server_pid = 0;
    const HANDLE server = GetNamedPipeServerProcessId(h, &server_pid) ? OpenProcess(SYNCHRONIZE, FALSE, server_pid) : nullptr;
    bool done = false;
    {
        PipeStream s(h);
        proto::Frame f;
        done = s.write_frame(proto::MsgType::Shutdown, {}) && s.read_frame(f, 3000) == PipeStream::ReadStatus::Ok &&
               f.type == proto::MsgType::Done;
    }   // this end of the pipe is closed before the wait
    if (server) {
        if (done) WaitForSingleObject(server, 5000);
        CloseHandle(server);
    }
}

// The voice slug in a host's pipe name, PiperTTS.SAPI.<session-id>.<user-sid>.<slug>; empty for any other pipe.
std::wstring slug_of_pipe(const std::wstring& name) {
    static constexpr wchar_t kPrefix[] = L"PiperTTS.SAPI.";
    const size_t prefix = std::size(kPrefix) - 1;
    if (name.size() <= prefix || _wcsnicmp(name.c_str(), kPrefix, prefix) != 0) return {};
    size_t i = prefix;
    while (i < name.size() && std::iswdigit(name[i])) ++i;   // the session id
    if (i == prefix || i >= name.size() || name[i] != L'.') return {};
    const size_t sid = ++i;
    while (i < name.size() && (name[i] == L'S' || name[i] == L'-' || std::iswdigit(name[i]))) ++i;   // the user's SID
    if (i == sid || i >= name.size() || name[i] != L'.') return {};
    return name.substr(i + 1);
}

// Every running host of a voice in `voices_dir`, whichever account started it and in whichever session: the pipes
// whose slug is a model's in that folder. Setup and the uninstaller run elevated and the pipes admit the
// Administrators, so the hosts of other accounts (SYSTEM's, for NVDA on the secure desktop) stop as well.
void shutdown_all(const std::wstring& voices_dir) {
    std::vector<std::wstring> slugs;
    WIN32_FIND_DATAW found{};
    HANDLE find = FindFirstFileW(join_path(voices_dir, L"*.onnx").c_str(), &found);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring name = found.cFileName;
        const bool model = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && name.size() > 5 &&
                           _wcsicmp(name.c_str() + name.size() - 5, L".onnx") == 0;
        if (model) slugs.push_back(sanitize_voice_id(name.substr(0, name.size() - 5)));
    } while (FindNextFileW(find, &found));
    FindClose(find);
    std::vector<std::wstring> pipes;   // all found first: every shutdown changes the list of pipes
    find = FindFirstFileW(L"\\\\.\\pipe\\*", &found);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring slug = slug_of_pipe(found.cFileName);
        for (const std::wstring& wanted : slugs) {
            if (!slug.empty() && _wcsicmp(slug.c_str(), wanted.c_str()) == 0) {
                pipes.push_back(std::wstring(L"\\\\.\\pipe\\") + found.cFileName);
                break;
            }
        }
    } while (FindNextFileW(find, &found));
    FindClose(find);
    for (const std::wstring& pipe : pipes) send_shutdown_to(pipe);
}

int serve_voice(const Args& a) {
    Logger& log = global_log();
    log.open(join_path(join_path(local_app_data_dir(), L"Piper TTS\\logs"), L"host-" + sanitize_voice_id(a.voice) + L".log"));
    host::ServerOptions opts{a.pipe.empty() ? pipe_name_for_voice(a.voice) : a.pipe, a.idle_seconds};
    opts.voice_id = a.voice;
    host::PiperSynth synth;
    host::Server server(opts, synth, log);
    std::wstring error;
    if (!server.listen(error)) {
        const DWORD code = GetLastError();   // listen() leaves the pipe error there
        log.log("not serving voice %ls on %ls: %ls", a.voice.c_str(), opts.pipe_name.c_str(), error.c_str());
        return code == ERROR_ACCESS_DENIED ? kExitOk : kExitBadArguments;
    }
    log.log("host %s serving voice %ls on %ls (idle exit after %d s)", PIPER_SAPI_VERSION_STRING, a.voice.c_str(),
            opts.pipe_name.c_str(), a.idle_seconds);
    std::atomic<bool> load_ok{false}, run_finished{false};
    std::thread loader([&] {
        const ULONGLONG t0 = GetTickCount64();
        std::string load_error;
        const bool ok = synth.load(join_path(a.voices_dir, a.voice + L".onnx"), join_path(a.voices_dir, a.voice + L".onnx.json"),
                                   a.espeak_data, load_error);
        if (ok) {
            log.log("voice %ls loaded in %llu ms (%d Hz, %d speakers, piper %s)", a.voice.c_str(), GetTickCount64() - t0,
                    synth.config().sample_rate, synth.config().num_speakers, synth.piper_version().c_str());
        } else {
            log.log("voice %ls failed to load: %s", a.voice.c_str(), load_error.c_str());
        }
        load_ok = ok;
        server.set_ready(ok, load_error);
        if (!ok) {   // 3 s lets clients waiting in HELLO receive the ERROR; a SHUTDOWN meanwhile ends it sooner
            const ULONGLONG until = GetTickCount64() + 3000;
            while (!run_finished && GetTickCount64() < until) Sleep(50);
            server.request_shutdown();
        }
    });
    const int rc = server.run();
    run_finished = true;
    loader.join();
    log.log("host exiting");
    return load_ok ? rc : kExitLoadFailed;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    // First, before anything loads piper.dll (delay-loaded): no system error dialog may hold a hidden host open.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    const auto usage = [] { std::fputws(kUsage, stderr); return kExitBadArguments; };
    Args a;
    if (!parse_args(argc, argv, a)) return usage();
    if (a.shutdown_all) {
        if (a.voices_dir.empty()) return usage();
        shutdown_all(a.voices_dir);
        return kExitOk;
    }
    if (a.shutdown) {
        if (a.pipe.empty() && a.voice.empty()) return usage();
        send_shutdown_to(a.pipe.empty() ? pipe_name_for_voice(a.voice) : a.pipe);
        return kExitOk;
    }
    if (a.voice.empty() || a.voices_dir.empty() || a.espeak_data.empty()) return usage();
    return serve_voice(a);
}
