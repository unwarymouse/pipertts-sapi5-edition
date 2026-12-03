// PiperSapiHost.exe: loads one Piper voice and serves it over a named pipe (server.h), or stops running hosts.
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cwchar>
#include <cwctype>
#include <iterator>
#include <string>
#include <thread>
#include <vector>
#include "host_client.h"
#include "logger.h"
#include "paths.h"
#include "pipe_io.h"
#include "server.h"
#include "settings.h"
#include "synth.h"
#include "synth_tuning.h"
#include "version.h"

using namespace piper_sapi;

namespace {

constexpr int kExitOk = 0;
constexpr int kExitLoadFailed = 2;
constexpr int kExitBadArguments = 3;

// --shutdown and --shutdown-all bound every step: Setup and the uninstaller wait for this process, elevated, and must
// never hang on whatever holds a pipe name.
constexpr DWORD kOpenMs = 3000;       // a busy pipe is tried again until then (one budget for all the pipes)
constexpr DWORD kExchangeMs = 3000;   // per host: its SHUTDOWN written and its DONE read
constexpr DWORD kExitWaitMs = 5000;   // then the hosts that said DONE get this long, all together, to exit

const wchar_t kUsage[] =
    L"usage:\n"
    L"  PiperSapiHost.exe --voice <id> --voices-dir <dir> --espeak-data <dir> [--idle-seconds N] [--pipe <name>]\n"
    L"                    [--threads N]   (1..64 synthesis threads; default: the Threads setting, else automatic)\n"
    L"  PiperSapiHost.exe --shutdown --voice <id> [--pipe <name>]\n"
    L"  PiperSapiHost.exe --shutdown-all --voices-dir <dir>\n";

struct Args {
    std::wstring voice, voices_dir, espeak_data, pipe;
    int idle_seconds = 600;
    int threads = 0;   // --threads N, 1..kMaxSynthThreads; 0 = not given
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
        } else if (option == L"--threads") {
            wchar_t* end = nullptr;
            const long n = std::wcstol(value.c_str(), &end, 10);
            if (value.empty() || *end != L'\0' || n < 1 || n > kMaxSynthThreads) return false;
            a.threads = static_cast<int>(n);
        } else {
            return false;
        }
    }
    return true;
}

// This exe's own path: only a server that runs this same file is told to exit.
std::wstring own_exe_path() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (n == 0) return {};
        if (n < path.size()) { path.resize(n); return path; }
        if (path.size() >= 32768) return {};
        path.resize(path.size() * 2);
    }
}

// Opens `pipe_name` for identification only: whatever holds the name cannot act as Setup, which runs this elevated.
// A busy pipe (a host between two pipe instances) is tried again until `deadline`; every pipe gets one try.
HANDLE open_pipe(const std::wstring& pipe_name, ULONGLONG deadline) {
    for (;;) {
        const HANDLE h = CreateFileW(pipe_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                     FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
        if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_PIPE_BUSY) return h;
        const ULONGLONG now = GetTickCount64();
        if (now >= deadline) return INVALID_HANDLE_VALUE;
        // At least 1 ms: 0 would be NMPWAIT_USE_DEFAULT_WAIT, the time-out the pipe's creator chose.
        WaitNamedPipeW(pipe_name.c_str(), static_cast<DWORD>(std::min<ULONGLONG>(deadline - now, 100)));
    }
}

// SHUTDOWN on `pipe`, the write given up at `deadline`.
bool write_shutdown(HANDLE pipe, ULONGLONG deadline) {
    uint8_t frame[proto::kHeaderSize];
    proto::put_header(frame, proto::MsgType::Shutdown, 0);
    OVERLAPPED ov{};
    ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ov.hEvent) return false;
    bool ok = WriteFile(pipe, frame, static_cast<DWORD>(sizeof frame), nullptr, &ov) || GetLastError() == ERROR_IO_PENDING;
    if (ok) {
        const ULONGLONG now = GetTickCount64();
        if (WaitForSingleObject(ov.hEvent, now >= deadline ? 0 : static_cast<DWORD>(deadline - now)) != WAIT_OBJECT_0)
            CancelIoEx(pipe, &ov);
        DWORD written = 0;
        ok = GetOverlappedResult(pipe, &ov, &written, TRUE) && written == sizeof frame;   // returns once cancelled
    }
    CloseHandle(ov.hEvent);
    return ok;
}

// SHUTDOWN to the host on `pipe_name`, if one listens and its process runs `own_exe`: anything else that holds the name
// gets no byte. Returns that host's process (SYNCHRONIZE) when it answered DONE, for the caller to wait on and close.
// Each step is bounded: the open by `open_deadline`, SHUTDOWN and DONE by kExchangeMs. Never starts a host.
HANDLE stop_host_on(const std::wstring& pipe_name, const std::wstring& own_exe, ULONGLONG open_deadline) {
    const HANDLE h = open_pipe(pipe_name, open_deadline);
    if (h == INVALID_HANDLE_VALUE) return nullptr;
    // The server's process, opened once before anything is sent: the image checked is the process waited on, and its id
    // cannot name another process meanwhile. Without query rights the image stays unknown and nothing is sent.
    ULONG pid = 0;
    HANDLE process = GetNamedPipeServerProcessId(h, &pid)
                         ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid) : nullptr;
    const std::wstring image = process ? process_image(process) : std::wstring();
    if (!is_image_of(image, own_exe)) {
        CloseHandle(h);
        if (process) CloseHandle(process);
        std::fwprintf(stderr, L"left alone: %ls (process %lu, %ls, is not this PiperSapiHost.exe)\n", pipe_name.c_str(), pid,
                      image.empty() ? L"image unknown" : image.c_str());
        return nullptr;
    }
    bool done = false;
    {
        PipeStream s(h);
        const ULONGLONG deadline = GetTickCount64() + kExchangeMs;
        proto::Frame f;
        done = write_shutdown(s.handle(), deadline) &&
               s.read_frame(f, kExchangeMs, [deadline] { return GetTickCount64() >= deadline; }) == PipeStream::ReadStatus::Ok &&
               f.type == proto::MsgType::Done;
    }   // this end of the pipe is closed before the wait
    if (!done) {
        CloseHandle(process);
        return nullptr;
    }
    return process;
}

// Up to kExitWaitMs, all together, for the hosts told to exit, so that the files they held (their exe, piper.dll, the
// models) can be replaced or deleted once this returns (Setup, the uninstaller and the Settings window rely on that).
void wait_for_exits(const std::vector<HANDLE>& processes) {
    const ULONGLONG deadline = GetTickCount64() + kExitWaitMs;
    for (const HANDLE process : processes) {
        const ULONGLONG now = GetTickCount64();
        WaitForSingleObject(process, now >= deadline ? 0 : static_cast<DWORD>(deadline - now));
        CloseHandle(process);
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
// whose slug is a model's in that folder and whose server runs this exe. Setup and the uninstaller run elevated and the
// pipes admit the Administrators, so the hosts of other accounts (SYSTEM's, for NVDA on the secure desktop) stop as
// well. However many pipes match, the opens share one kOpenMs budget and the exits one kExitWaitMs wait.
void shutdown_all(const std::wstring& voices_dir) {
    std::vector<std::wstring> slugs;
    WIN32_FIND_DATAW found{};
    HANDLE find = FindFirstFileW(join_path(voices_dir, L"*.onnx").c_str(), &found);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring name = found.cFileName;
        const bool model = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && name.size() > 5 &&
                           _wcsicmp(name.c_str() + name.size() - 5, L".onnx") == 0;
        if (model) {   // the voice's own name, and the one it moves to when another voice holds that (paths.h)
            const std::wstring id = name.substr(0, name.size() - 5);
            slugs.push_back(sanitize_voice_id(id));
            slugs.push_back(sanitize_voice_id(id) + L"." + voice_id_tag(id));
        }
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
    const std::wstring own_exe = own_exe_path();
    const ULONGLONG open_deadline = GetTickCount64() + kOpenMs;
    std::vector<HANDLE> stopping;
    for (const std::wstring& pipe : pipes) {
        if (const HANDLE process = stop_host_on(pipe, own_exe, open_deadline)) stopping.push_back(process);
    }
    wait_for_exits(stopping);
}

// --shutdown: the one host on `pipe_name`, as above.
void shutdown_one(const std::wstring& pipe_name) {
    std::vector<HANDLE> stopping;
    if (const HANDLE process = stop_host_on(pipe_name, own_exe_path(), GetTickCount64() + kOpenMs)) stopping.push_back(process);
    wait_for_exits(stopping);
}

int serve_voice(const Args& a) {
    Logger& log = global_log();
    log.open(join_path(join_path(local_app_data_dir(), L"Piper TTS\\logs"), L"host-" + sanitize_voice_id(a.voice) + L".log"));
    // The threads first: the priority depends on them.
    const int cores = performance_core_count(), logical = logical_processor_count();
    const SynthThreads threads = choose_synth_threads(a.threads, load_user_settings().threads, cores, logical);
    // Speech is what the user waits on: under load (a build, a game) above-normal priority keeps it from queueing
    // behind normal work (research note 2026-11-08, section 4); idle, it changes nothing. Not when the threads fill
    // every logical processor: above the screen reader's priority they would let nothing else run during an inference.
    // With kHostAboveNormalPriority off the log line must not blame the threads, so that case has its own wording.
    HostPriority priority = kHostAboveNormalPriority ? HostPriority::normal_every_processor : HostPriority::normal_by_choice;
    DWORD raise_error = 0;
    if (host_runs_above_normal(threads.count, logical)) {
        priority = HostPriority::above_normal;
        if (!SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS)) {
            raise_error = GetLastError();
            priority = HostPriority::normal_not_raised;
        }
    }
    host::ServerOptions opts{a.pipe.empty() ? pipe_name_for_voice(a.voice) : a.pipe, a.idle_seconds};
    if (opts.pipe_name.empty()) {   // pipe_name_for_voice: the process token's user SID could not be read
        log.log("not serving voice %ls: cannot determine the current user (its SID is part of the pipe name)", a.voice.c_str());
        return kExitBadArguments;
    }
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
    log.log("synthesis threads: %d (%s; %d performance cores, %d logical processors)", threads.count, threads.source,
            cores, logical);
    const SynthTuning tuning = synth_tuning(threads.count);
    log.log("%s", describe_session(tuning, priority, raise_error).c_str());
    std::atomic<bool> load_ok{false}, run_finished{false};
    std::thread loader([&] {
        const ULONGLONG t0 = GetTickCount64();
        std::string load_error;
        const bool ok = synth.load(join_path(a.voices_dir, a.voice + L".onnx"), join_path(a.voices_dir, a.voice + L".onnx.json"),
                                   a.espeak_data, tuning, load_error);
        if (ok) {
            log.log("voice %ls loaded in %llu ms (%d Hz, %d speakers, piper %s)", a.voice.c_str(), GetTickCount64() - t0,
                    synth.config().sample_rate, synth.config().num_speakers, synth.piper_version().c_str());
            if (!synth.cancel_supported())
                log.log("this piper.dll has no piper_synthesize_cancel (an older build beside this host): a cancelled "
                        "sentence runs to its end, and it synthesizes on one thread without the memory arena, as "
                        "before 1.5");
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
        const std::wstring pipe = a.pipe.empty() ? pipe_name_for_voice(a.voice) : a.pipe;
        if (pipe.empty()) {
            std::fputws(L"cannot determine the current user (its SID is part of the pipe name)\n", stderr);
            return kExitBadArguments;
        }
        shutdown_one(pipe);
        return kExitOk;
    }
    if (a.voice.empty() || a.voices_dir.empty() || a.espeak_data.empty()) return usage();
    return serve_voice(a);
}
