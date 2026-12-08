// HTTPS downloads for "Get more voices" (spec 3.3): WinHTTP with the system's proxy settings, redirects followed
// (Hugging Face sends the models on to a signed CDN address), progress and cancel, an MD5 check and an atomic rename.
#include "downloader.h"
#include <bcrypt.h>
#include <winhttp.h>
#include <algorithm>
#include <climits>
#include <cstdint>
#include <cwchar>
#include <exception>
#include <utility>
#include <vector>
#include "version.h"

namespace piper_sapi::settings {

namespace {
using Result = Downloader::Result;

constexpr wchar_t kUserAgent[] = L"PiperTTS/" PIPER_SAPI_VERSION_WSTRING;
constexpr DWORD kChunk = 64 * 1024;
constexpr size_t kMaxMemoryBody = 32u << 20;   // fetch_to_memory holds a catalogue or a model card, never a model

// "Access is denied. (error 5)"
std::wstring system_message(DWORD code) {
    wchar_t* text = nullptr;
    const DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                                   code, 0, reinterpret_cast<wchar_t*>(&text), 0, nullptr);
    std::wstring message = n && text ? std::wstring(text, n) : std::wstring();
    LocalFree(text);
    while (!message.empty() && (message.back() == L'\n' || message.back() == L'\r' || message.back() == L' ')) message.pop_back();
    return (message.empty() ? L"" : message + L" ") + L"(error " + std::to_wstring(code) + L")";
}

// A short text for a WinHTTP failure, for people rather than programmers.
std::wstring network_message(DWORD code) {
    const std::wstring number = L" (error " + std::to_wstring(code) + L").";
    switch (code) {
        case ERROR_WINHTTP_TIMEOUT: return L"The server did not answer in time" + number;
        case ERROR_WINHTTP_SECURE_FAILURE:
        case ERROR_WINHTTP_SECURE_CERT_DATE_INVALID:
        case ERROR_WINHTTP_SECURE_CERT_CN_INVALID:
        case ERROR_WINHTTP_SECURE_INVALID_CA:
        case ERROR_WINHTTP_SECURE_CERT_REV_FAILED:
        case ERROR_WINHTTP_SECURE_CHANNEL_ERROR:
        case ERROR_WINHTTP_SECURE_INVALID_CERT:
        case ERROR_WINHTTP_SECURE_CERT_REVOKED:
        case ERROR_WINHTTP_SECURE_CERT_WRONG_USAGE: return L"No secure connection to the server could be made" + number;
        default: break;
    }
    if (code >= WINHTTP_ERROR_BASE && code <= WINHTTP_ERROR_LAST) return L"No internet connection or the server is unreachable" + number;
    return system_message(code);
}

Result network_failure(std::wstring& error) {
    error = network_message(GetLastError());
    return Result::NetworkError;
}

std::wstring file_name(const std::wstring& path) { return path.substr(path.find_last_of(L"\\/") + 1); }

class InternetHandle {
public:
    InternetHandle() = default;
    InternetHandle(const InternetHandle&) = delete;
    InternetHandle& operator=(const InternetHandle&) = delete;
    ~InternetHandle() { reset(nullptr); }
    void reset(HINTERNET handle) {
        if (handle_) WinHttpCloseHandle(handle_);
        handle_ = handle;
    }
    HINTERNET get() const { return handle_; }
    void release() { handle_ = nullptr; }   // someone else closed it
    explicit operator bool() const { return handle_ != nullptr; }

private:
    HINTERNET handle_ = nullptr;
};

class FileHandle {
public:
    explicit FileHandle(HANDLE handle) : handle_(handle == INVALID_HANDLE_VALUE ? nullptr : handle) {}
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;
    ~FileHandle() { close(); }
    bool close() {
        const bool ok = !handle_ || CloseHandle(handle_) != FALSE;
        handle_ = nullptr;
        return ok;
    }
    HANDLE get() const { return handle_; }
    explicit operator bool() const { return handle_ != nullptr; }

private:
    HANDLE handle_;
};

// MD5 through CNG, fed piece by piece.
class Md5 {
public:
    Md5() {
        if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&algorithm_, BCRYPT_MD5_ALGORITHM, nullptr, 0))) {
            algorithm_ = nullptr;
            return;
        }
        DWORD length = 0;
        ULONG got = 0;
        if (!BCRYPT_SUCCESS(BCryptGetProperty(algorithm_, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&length), sizeof length, &got, 0)))
            return;
        object_.resize(length);
        if (!BCRYPT_SUCCESS(BCryptCreateHash(algorithm_, &hash_, object_.data(), length, nullptr, 0, 0))) hash_ = nullptr;
    }
    Md5(const Md5&) = delete;
    Md5& operator=(const Md5&) = delete;
    ~Md5() {
        if (hash_) BCryptDestroyHash(hash_);
        if (algorithm_) BCryptCloseAlgorithmProvider(algorithm_, 0);
    }
    void update(const void* data, size_t size) {
        auto* bytes = static_cast<const UCHAR*>(data);
        while (hash_ && !failed_ && size > 0) {
            const ULONG piece = static_cast<ULONG>(std::min<size_t>(size, ULONG_MAX));
            if (!BCRYPT_SUCCESS(BCryptHashData(hash_, const_cast<PUCHAR>(bytes), piece, 0))) failed_ = true;
            bytes += piece;
            size -= piece;
        }
    }
    std::string hex() {   // lowercase; empty when CNG failed. Ends the hash: call once.
        UCHAR digest[16];
        if (!hash_ || failed_ || !BCRYPT_SUCCESS(BCryptFinishHash(hash_, digest, sizeof digest, 0))) return {};
        static constexpr char kHex[] = "0123456789abcdef";
        std::string out;
        for (const UCHAR b : digest) {
            out += kHex[b >> 4];
            out += kHex[b & 0x0F];
        }
        return out;
    }

private:
    BCRYPT_ALG_HANDLE algorithm_ = nullptr;
    BCRYPT_HASH_HANDLE hash_ = nullptr;
    std::vector<UCHAR> object_;   // the hash object's memory: outlives hash_
    bool failed_ = false;
};

bool same_digest(const std::string& a, const std::string& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };
               return lower(x) == lower(y);
           });
}

// A GET whose response headers have arrived with status 200.
struct Request {
    InternetHandle session, connection, request;
    uint64_t content_length = 0;   // 0 when the server sends none
};

HINTERNET open_session() {
    HINTERNET session = WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)   // before Windows 8.1
        session = WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    return session;
}

// The timeouts are WinHTTP's: name resolution, connect, send, and each receive, in milliseconds. The default redirect
// policy follows HTTPS to HTTPS across hosts (the 302 to the CDN) and refuses HTTPS to HTTP.
// on_request(handle) is called once the request handle exists, before anything is sent; false stops with Cancelled.
template <typename OnRequest>
Result open_request(const std::wstring& url, int resolve_ms, int connect_ms, int send_ms, int receive_ms, Request& r, std::wstring& error,
                    OnRequest&& on_request) {
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof parts;
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts) || !parts.lpszHostName || parts.dwHostNameLength == 0) {
        error = L"Not a web address: " + url;
        return Result::NetworkError;
    }
    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring path = parts.lpszUrlPath ? std::wstring(parts.lpszUrlPath, parts.dwUrlPathLength) : std::wstring();
    if (parts.lpszExtraInfo) path.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    if (path.empty()) path = L"/";
    r.session.reset(open_session());
    if (!r.session) return network_failure(error);
    WinHttpSetTimeouts(r.session.get(), resolve_ms, connect_ms, send_ms, receive_ms);
    r.connection.reset(WinHttpConnect(r.session.get(), host.c_str(), parts.nPort, 0));
    if (!r.connection) return network_failure(error);
    const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    r.request.reset(WinHttpOpenRequest(r.connection.get(), L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
    if (!r.request) return network_failure(error);
    if (!on_request(r.request.get())) {
        error = L"The download was cancelled.";
        return Result::Cancelled;
    }
    if (!WinHttpSendRequest(r.request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(r.request.get(), nullptr))
        return network_failure(error);
    DWORD status = 0, size = sizeof status;
    if (!WinHttpQueryHeaders(r.request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status,
                             &size, WINHTTP_NO_HEADER_INDEX))
        return network_failure(error);
    if (status != 200) {
        error = L"HTTP " + std::to_wstring(status);
        return Result::HttpError;
    }
    wchar_t length[32] = {};
    DWORD length_size = sizeof length;
    if (WinHttpQueryHeaders(r.request.get(), WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, length, &length_size,
                            WINHTTP_NO_HEADER_INDEX))
        r.content_length = std::wcstoull(length, nullptr, 10);
    return Result::Ok;
}

// Reads the body to its end, handing each piece to `sink`, which returns Ok to go on (anything else stops the read).
template <typename Sink>
Result read_body(const Request& r, std::wstring& error, Sink&& sink) {
    std::vector<char> buffer(kChunk);
    uint64_t received = 0;
    for (;;) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(r.request.get(), &available)) return network_failure(error);
        DWORD read = 0;
        if (available > 0 && !WinHttpReadData(r.request.get(), buffer.data(), std::min(available, kChunk), &read)) return network_failure(error);
        if (read == 0) break;   // the end of the body
        received += read;
        if (const Result result = sink(buffer.data(), read, received); result != Result::Ok) return result;
    }
    if (r.content_length != 0 && received != r.content_length) {
        error = L"The connection broke off after " + std::to_wstring(received) + L" of " + std::to_wstring(r.content_length) + L" bytes.";
        return Result::NetworkError;
    }
    return Result::Ok;
}
} // namespace

std::string md5_hex(const void* data, size_t size) {
    Md5 md5;
    md5.update(data, size);
    return md5.hex();
}

Downloader::Result Downloader::fetch_to_memory(const std::wstring& url, std::string& body, std::wstring& error, DWORD timeout_ms) {
    body.clear();
    try {
        Request r;
        const int timeout = static_cast<int>(std::min<DWORD>(timeout_ms, INT_MAX));
        if (const Result opened = open_request(url, timeout, timeout, timeout, timeout, r, error, [](HINTERNET) { return true; }); opened != Result::Ok) return opened;
        std::string data;
        const Result read = read_body(r, error, [&](const char* bytes, DWORD size, uint64_t) {
            if (data.size() + size > kMaxMemoryBody) {
                error = L"The server sent more than expected.";
                return Result::NetworkError;
            }
            data.append(bytes, size);
            return Result::Ok;
        });
        if (read == Result::Ok) body = std::move(data);
        return read;
    } catch (const std::exception&) {   // out of memory
        error = L"Not enough memory for the download.";
        return Result::NetworkError;
    }
}

void Canceller::cancel() {
    std::lock_guard<std::mutex> lock(mutex_);
    cancelled_ = true;
    if (request_ && !closed_) {
        WinHttpCloseHandle(request_);
        closed_ = true;
    }
}

void Canceller::reset() {
    std::lock_guard<std::mutex> lock(mutex_);
    cancelled_ = closed_ = false;
    request_ = nullptr;
}

bool Canceller::cancelled() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return cancelled_;
}

bool Canceller::attach(HINTERNET request) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (cancelled_) return false;
    request_ = request;
    closed_ = false;
    return true;
}

bool Canceller::detach() {
    std::lock_guard<std::mutex> lock(mutex_);
    const bool closed = closed_;
    request_ = nullptr;
    closed_ = false;
    return closed;
}

Downloader::Result Downloader::fetch_to_file(const std::wstring& url, const std::wstring& dest_path, const std::string& expected_md5,
                                             const Progress& progress, std::wstring& error, Canceller* canceller) {
    const std::wstring part = dest_path + L".part";
    Result result = Result::Ok;
    const auto cancelled = [&] {
        error = L"The download was cancelled.";
        return Result::Cancelled;
    };
    try {
        Request r;
        // Attached once the request exists; detached (before r closes its handles) on every way out of this block.
        struct Attachment {
            Canceller* canceller;
            Request& r;
            ~Attachment() {
                if (canceller && r.request && canceller->detach()) r.request.release();
            }
        } attachment{nullptr, r};
        result = open_request(url, 10000, 20000, 20000, 60000, r, error, [&](HINTERNET request) {
            if (!canceller) return true;
            if (!canceller->attach(request)) return false;
            attachment.canceller = canceller;
            return true;
        });
        if (result != Result::Ok)   // nothing was written yet
            return canceller && canceller->cancelled() ? cancelled() : result;
        FileHandle file(CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (!file) {
            error = L"Saving " + file_name(dest_path) + L" failed: " + system_message(GetLastError());
            return Result::WriteError;
        }
        Md5 md5;
        result = read_body(r, error, [&](const char* bytes, DWORD size, uint64_t received) {
            DWORD written = 0;
            if (!WriteFile(file.get(), bytes, size, &written, nullptr) || written != size) {
                error = L"Saving " + file_name(dest_path) + L" failed: " + system_message(GetLastError());
                return Result::WriteError;
            }
            md5.update(bytes, size);
            if (progress && !progress(received, r.content_length)) {
                error = L"The download was cancelled.";
                return Result::Cancelled;
            }
            return Result::Ok;
        });
        if (!file.close() && result == Result::Ok) {
            error = L"Saving " + file_name(dest_path) + L" failed: " + system_message(GetLastError());
            result = Result::WriteError;
        }
        if (result == Result::NetworkError && canceller && canceller->cancelled()) result = cancelled();   // its handle was closed
        if (result == Result::Ok && !expected_md5.empty() && !same_digest(md5.hex(), expected_md5)) {
            error = L"The downloaded file " + file_name(dest_path) + L" is damaged (its MD5 checksum does not match).";
            result = Result::ChecksumMismatch;
        }
        if (result == Result::Ok && !MoveFileExW(part.c_str(), dest_path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            error = L"Saving " + file_name(dest_path) + L" failed: " + system_message(GetLastError());
            result = Result::WriteError;
        }
    } catch (const std::exception&) {   // out of memory; the file handle is closed by now
        error = L"Not enough memory for the download.";
        result = Result::NetworkError;
    }
    if (result != Result::Ok) DeleteFileW(part.c_str());
    return result;
}

} // namespace piper_sapi::settings
