#include "host_client.h"
#include <algorithm>
#include "paths.h"
#include "utf.h"

namespace piper_sapi {

namespace {
// One command-line argument in double quotes, escaped the way the CRT and CommandLineToArgvW read it back:
// backslashes are literal except before a quote, so a folder's trailing backslash is doubled.
std::wstring quoted(const std::wstring& arg) {
    std::wstring out = L"\"";
    size_t backslashes = 0;
    for (const wchar_t c : arg) {
        if (c == L'\\') { ++backslashes; continue; }
        out.append(c == L'"' ? backslashes * 2 + 1 : backslashes, L'\\');
        out += c;
        backslashes = 0;
    }
    out.append(backslashes * 2, L'\\');
    return out + L"\"";
}

// The host runs in its own folder, so a relative path is made absolute against the caller's current directory.
std::wstring absolute(const std::wstring& path) {
    if (path.empty()) return path;
    std::wstring out(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetFullPathNameW(path.c_str(), static_cast<DWORD>(out.size()), out.data(), nullptr);
        if (n == 0) return path;
        if (n < out.size()) { out.resize(n); return out; }
        out.resize(n);   // n counts the terminator when the buffer was too small
    }
}

struct OwnedProcess {   // the host this connect() started last, watched until its pipe appears
    HANDLE handle = nullptr;
    ~OwnedProcess() { if (handle) CloseHandle(handle); }
};

// The same file under two names (an 8.3 name, a junction, another mount point of the volume).
bool same_file(const std::wstring& a, const std::wstring& b) {
    const auto identify = [](const std::wstring& path, BY_HANDLE_FILE_INFORMATION& info) {
        const HANDLE h = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                     OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        const bool ok = GetFileInformationByHandle(h, &info) != FALSE;
        CloseHandle(h);
        return ok;
    };
    BY_HANDLE_FILE_INFORMATION x{}, y{};
    return identify(a, x) && identify(b, y) && x.dwVolumeSerialNumber == y.dwVolumeSerialNumber &&
           x.nFileIndexHigh == y.nFileIndexHigh && x.nFileIndexLow == y.nFileIndexLow;
}

// True when the process at the server end of `pipe` runs `host_exe`.
bool served_by_host(HANDLE pipe, const std::wstring& host_exe) {
    ULONG pid = 0;
    if (!GetNamedPipeServerProcessId(pipe, &pid)) return false;
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    std::wstring image(MAX_PATH, L'\0');
    bool named = false;
    for (;;) {
        DWORD size = static_cast<DWORD>(image.size());
        if (QueryFullProcessImageNameW(process, 0, image.data(), &size)) {
            image.resize(size);
            named = true;
            break;
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || image.size() >= 32768) break;
        image.resize(image.size() * 2);
    }
    CloseHandle(process);
    if (!named) return false;
    const std::wstring wanted = absolute(host_exe);
    return CompareStringOrdinal(image.c_str(), -1, wanted.c_str(), -1, TRUE) == CSTR_EQUAL || same_file(image, wanted);
}

// Who answered on the voice's pipe, checked before anything is sent: the host, a host that left meanwhile (an idle exit
// racing this connect: its end of the pipe is closed), or another program that took the name first. That one gets no
// HELLO and no text, and cannot act as this client either (the pipe is opened for identification only).
enum class Answer { Host, Gone, Other };
Answer who_answered(HANDLE pipe, const std::wstring& host_exe) {
    if (served_by_host(pipe, host_exe)) return Answer::Host;
    DWORD available = 0;
    if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) {
        const DWORD err = GetLastError();
        if (err == ERROR_BROKEN_PIPE || err == ERROR_PIPE_NOT_CONNECTED) return Answer::Gone;
    }
    return Answer::Other;
}

// A host that exits 0 found the pipe name taken. If no pipe shows up this long after that exit, the owner left
// too (an idle exit racing this connect) and connect() starts one more host.
constexpr ULONGLONG kRespawnAfterMs = 500;
} // namespace

std::wstring HostClient::pipe_name(const HostLocation& where) {
    return where.pipe_override.empty() ? pipe_name_for_voice(where.voice_id) : where.pipe_override;
}

bool HostClient::spawn_host(const HostLocation& where, HANDLE* process, std::wstring& error) {
    if (process) *process = nullptr;
    const std::wstring exe = absolute(where.host_exe);
    std::wstring cmdline = L"\"" + exe + L"\" --voice " + quoted(where.voice_id) + L" --voices-dir " +
                           quoted(absolute(where.voices_dir)) + L" --espeak-data " + quoted(absolute(where.espeak_data));
    if (!where.pipe_override.empty()) cmdline += L" --pipe " + quoted(where.pipe_override);
    if (where.idle_seconds > 0) cmdline += L" --idle-seconds " + std::to_wstring(where.idle_seconds);
    const std::wstring dir = parent_directory(exe);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    auto start = [&](DWORD flags) {
        return CreateProcessW(exe.c_str(), cmdline.data(), nullptr, nullptr, FALSE, flags, nullptr,
                              dir.empty() ? nullptr : dir.c_str(), &si, &pi) != FALSE;
    };
    // Breakaway keeps the host alive when the client's job object is closed; a job may forbid it.
    bool ok = start(CREATE_NO_WINDOW | CREATE_BREAKAWAY_FROM_JOB);
    if (!ok && GetLastError() == ERROR_ACCESS_DENIED) ok = start(CREATE_NO_WINDOW);
    if (!ok) {
        error = L"cannot start PiperSapiHost.exe (error " + std::to_wstring(GetLastError()) + L")";
        return false;
    }
    CloseHandle(pi.hThread);
    if (process) *process = pi.hProcess;
    else CloseHandle(pi.hProcess);
    return true;
}

HostClient::ConnectResult HostClient::connect(const HostLocation& where, DWORD timeout_ms,
                                              const std::function<bool()>& should_abort, std::wstring& error) {
    close();
    const std::wstring name = pipe_name(where);
    const std::string wanted_voice = to_utf8(where.voice_id);
    const ULONGLONG deadline = GetTickCount64() + timeout_ms;
    OwnedProcess spawned;
    int spawns = 0;              // hosts this call started: the first, and at most one more after a 0 exit
    ULONGLONG respawn_at = 0;    // when that one more host is due (0: none planned)
    int closed_retries = 0;
    for (;;) {
        HANDLE h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                               FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            const Answer answer = who_answered(h, where.host_exe);
            if (answer == Answer::Other) {
                CloseHandle(h);
                error = L"another program answered on the voice pipe";
                return ConnectResult::HostFailed;
            }
            pipe_ = PipeStream(h);
            // A host that left, or a HELLO that cannot be written, means the host closed its end (an idle exit
            // racing this connect): retried below like a close during the handshake.
            if (answer == Answer::Host && pipe_.write_frame(proto::MsgType::Hello, proto::encode_hello())) {
                for (;;) {
                    proto::Frame f;
                    const DWORD left = static_cast<DWORD>(std::max<LONGLONG>(0, static_cast<LONGLONG>(deadline - GetTickCount64())));
                    const auto st = pipe_.read_frame(f, left, should_abort);
                    if (st == PipeStream::ReadStatus::Aborted) { close(); return ConnectResult::Aborted; }
                    if (st == PipeStream::ReadStatus::Timeout) { close(); error = L"the voice took too long to load"; return ConnectResult::Timeout; }
                    if (st == PipeStream::ReadStatus::Closed) break;      // host went away during the handshake: retry below
                    if (f.type == proto::MsgType::HelloOk) {
                        if (!proto::decode_hello_ok(f.payload, info_)) { close(); error = L"the voice host sent a malformed HELLO_OK"; return ConnectResult::HostFailed; }
                        // Two voice ids can share one pipe name (the slug replaces characters outside [A-Za-z0-9._-]).
                        if (info_.voice_id != wanted_voice) { close(); error = L"another voice answered on this pipe"; return ConnectResult::HostFailed; }
                        return ConnectResult::Ok;
                    }
                    if (f.type == proto::MsgType::Error) {
                        proto::ErrorMsg e;
                        proto::decode_error(f.payload, e);
                        error = to_utf16(e.message);
                        close();
                        return ConnectResult::HostFailed;
                    }
                }
            }
            close();
            if (++closed_retries > 1) { error = L"the voice host closed the connection"; return ConnectResult::HostFailed; }
        } else {
            const DWORD err = GetLastError();
            if (err == ERROR_PIPE_BUSY) {
                WaitNamedPipeW(name.c_str(), 50);
            } else if (err == ERROR_FILE_NOT_FOUND) {
                if (spawns == 0 || (respawn_at != 0 && GetTickCount64() >= respawn_at)) {
                    if (!spawn_host(where, &spawned.handle, error)) return ConnectResult::HostFailed;
                    ++spawns;
                    respawn_at = 0;
                } else if (spawned.handle && WaitForSingleObject(spawned.handle, 0) == WAIT_OBJECT_0) {
                    // Our host is gone and no pipe is there. A non-zero code is a failure: report it now. Code 0
                    // means another host owned the pipe name; it may still be starting, or it may have been
                    // leaving (an idle exit), and then no pipe comes back: plan one more host (kRespawnAfterMs).
                    DWORD code = 0;
                    GetExitCodeProcess(spawned.handle, &code);
                    if (code != 0) {
                        error = L"PiperSapiHost.exe exited with code " + std::to_wstring(code) + L" before it answered";
                        return ConnectResult::HostFailed;
                    }
                    CloseHandle(spawned.handle);
                    spawned.handle = nullptr;
                    if (spawns == 1) respawn_at = GetTickCount64() + kRespawnAfterMs;
                }
                Sleep(50);
            } else {
                error = L"cannot open the voice pipe (error " + std::to_wstring(err) + L")";
                return ConnectResult::HostFailed;
            }
        }
        if (should_abort && should_abort()) return ConnectResult::Aborted;
        if (GetTickCount64() >= deadline) { error = L"the voice host did not start in time"; return ConnectResult::Timeout; }
    }
}

bool HostClient::send_synth(const proto::SynthRequest& req) { return pipe_.write_frame(proto::MsgType::Synth, proto::encode_synth(req)); }
bool HostClient::send_cancel(uint32_t request_id) { return pipe_.write_frame(proto::MsgType::Cancel, proto::encode_cancel(request_id)); }
bool HostClient::send_shutdown() { return pipe_.write_frame(proto::MsgType::Shutdown, {}); }
bool HostClient::send_ping() { return pipe_.write_frame(proto::MsgType::Ping, {}); }

PipeStream::ReadStatus HostClient::read(proto::Frame& out, DWORD timeout_ms, const std::function<bool()>& should_abort) {
    return pipe_.read_frame(out, timeout_ms, should_abort);
}

void HostClient::close() {
    pipe_.close();
    info_ = proto::HelloOk{};
}

} // namespace piper_sapi
