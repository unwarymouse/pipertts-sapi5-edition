#pragma once
#include <windows.h>
#include <winhttp.h>
#include <functional>
#include <mutex>
#include <string>

namespace piper_sapi::settings {

std::string md5_hex(const void* data, size_t size);   // lowercase hex, via BCrypt

// Stops a fetch_to_file from another thread at once, even one blocked on a stalled connection: cancel() closes the
// request handle, which ends WinHTTP's waiting call. Shared by the thread that downloads and the one that cancels.
class Canceller {
public:
    void cancel();
    void reset();   // before the next download; only while no fetch is running
    bool cancelled() const;

private:
    friend class Downloader;
    bool attach(HINTERNET request);   // false: already cancelled, the request was not attached
    bool detach();                    // true: cancel() closed the attached request, its owner must not close it again
    mutable std::mutex mutex_;
    HINTERNET request_ = nullptr;
    bool cancelled_ = false;
    bool closed_ = false;
};

class Downloader {
public:
    enum class Result { Ok, Cancelled, HttpError, NetworkError, WriteError, ChecksumMismatch };
    // Called from the download thread; return false to cancel. total is 0 when unknown.
    using Progress = std::function<bool(uint64_t received, uint64_t total)>;
    Result fetch_to_memory(const std::wstring& url, std::string& body, std::wstring& error, DWORD timeout_ms = 20000);
    // Streams to dest_path + ".part", verifies the MD5 when expected_md5 is non-empty, then renames over dest_path.
    Result fetch_to_file(const std::wstring& url, const std::wstring& dest_path, const std::string& expected_md5, const Progress& progress, std::wstring& error,
                        Canceller* canceller = nullptr);
};

} // namespace piper_sapi::settings
