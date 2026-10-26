#pragma once
#include <windows.h>
#include <functional>
#include <string>

namespace piper_sapi::settings {

std::string md5_hex(const void* data, size_t size);   // lowercase hex, via BCrypt

class Downloader {
public:
    enum class Result { Ok, Cancelled, HttpError, NetworkError, WriteError, ChecksumMismatch };
    // Called from the download thread; return false to cancel. total is 0 when unknown.
    using Progress = std::function<bool(uint64_t received, uint64_t total)>;
    Result fetch_to_memory(const std::wstring& url, std::string& body, std::wstring& error, DWORD timeout_ms = 20000);
    // Streams to dest_path + ".part", verifies the MD5 when expected_md5 is non-empty, then renames over dest_path.
    Result fetch_to_file(const std::wstring& url, const std::wstring& dest_path, const std::string& expected_md5, const Progress& progress, std::wstring& error);
};

} // namespace piper_sapi::settings
