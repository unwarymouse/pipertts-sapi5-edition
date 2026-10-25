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

struct OwnedProcess {   // the host this connect() started, watched until its pipe appears
    HANDLE handle = nullptr;
    ~OwnedProcess() { if (handle) CloseHandle(handle); }
};
} // namespace

std::wstring HostClient::pipe_name(const HostLocation& where) {
    return where.pipe_override.empty() ? pipe_name_for_voice(where.voice_id) : where.pipe_override;
}

bool HostClient::spawn_host(const HostLocation& where, HANDLE* process, std::wstring& error) {
    if (process) *process = nullptr;
    std::wstring cmdline = L"\"" + where.host_exe + L"\" --voice " + quoted(where.voice_id) + L" --voices-dir " +
                           quoted(where.voices_dir) + L" --espeak-data " + quoted(where.espeak_data);
    if (!where.pipe_override.empty()) cmdline += L" --pipe " + quoted(where.pipe_override);
    if (where.idle_seconds > 0) cmdline += L" --idle-seconds " + std::to_wstring(where.idle_seconds);
    const std::wstring dir = parent_directory(where.host_exe);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    auto start = [&](DWORD flags) {
        return CreateProcessW(where.host_exe.c_str(), cmdline.data(), nullptr, nullptr, FALSE, flags, nullptr,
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
    bool did_spawn = false;
    int closed_retries = 0;
    for (;;) {
        HANDLE h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            pipe_ = PipeStream(h);
            // A HELLO that cannot be written means the host closed its end (an idle exit racing this
            // connect): retried below like a close during the handshake.
            if (pipe_.write_frame(proto::MsgType::Hello, proto::encode_hello())) {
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
                if (!did_spawn) {
                    if (!spawn_host(where, &spawned.handle, error)) return ConnectResult::HostFailed;
                    did_spawn = true;
                } else if (spawned.handle && WaitForSingleObject(spawned.handle, 0) == WAIT_OBJECT_0) {
                    // Our host is gone and no pipe is there. Exit code 0 means another host won the race for
                    // the pipe name and is still starting, so only a failure ends the wait early.
                    DWORD code = 0;
                    GetExitCodeProcess(spawned.handle, &code);
                    if (code != 0) {
                        error = L"PiperSapiHost.exe exited with code " + std::to_wstring(code) + L" before it answered";
                        return ConnectResult::HostFailed;
                    }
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
