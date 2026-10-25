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

struct ServerOptions { std::wstring pipe_name; int idle_seconds = 600; std::wstring voice_id; /* echoed in HELLO_OK */ };

class Server {
public:
    Server(const ServerOptions& opts, PiperSynth& synth, Logger& log);
    ~Server();
    bool listen(std::wstring& error);                       // first pipe instance; false = another host owns the name
                                                            // (then GetLastError() == ERROR_ACCESS_DENIED) or a pipe error
    void set_ready(bool ok, const std::string& error);      // after the model load; releases connections waiting in HELLO
    int run();                                              // accept loop until shutdown or idle; returns 0
    void request_shutdown();
private:
    struct Connection {
        PipeStream stream; std::mutex write_mutex; std::atomic<bool> closed{false};
        std::atomic<bool> finished{false};                  // serve() has returned: its thread can be joined at once
        explicit Connection(HANDLE h) : stream(h) {}
        bool send(proto::MsgType t, const std::vector<uint8_t>& p);
    };
    struct Job { std::shared_ptr<Connection> conn; proto::SynthRequest req; std::shared_ptr<std::atomic<bool>> cancelled; };
    struct Session { std::shared_ptr<Connection> conn; std::thread thread; };
    void serve(std::shared_ptr<Connection> conn);           // one thread per connection
    bool answer_hello(Connection& conn, const std::vector<uint8_t>& payload);   // false: close the connection
    void queue_synth(const std::shared_ptr<Connection>& conn, const std::vector<uint8_t>& payload);
    void worker();                                          // the single synthesis thread
    void process(const Job& job);
    void cancel_jobs_of(const Connection* conn, uint32_t request_id /*0 = all*/);
    bool idle_expired();
    void reap_sessions();                                   // joins the threads of connections that have ended
    void stop_all();                                        // closes every pipe instance, joins every thread
    ServerOptions opts_; PiperSynth& synth_; Logger& log_;
    HANDLE listening_ = INVALID_HANDLE_VALUE;               // the instance currently waiting in ConnectNamedPipe
    HANDLE stop_event_ = nullptr; HANDLE ready_event_ = nullptr;
    std::atomic<bool> ready_ok_{false}; std::string ready_error_;
    std::atomic<int> connections_{0}; std::atomic<ULONGLONG> last_activity_{0};
    std::mutex queue_mutex_; std::condition_variable queue_cv_; std::deque<Job> queue_; std::shared_ptr<std::atomic<bool>> current_cancel_; const Connection* current_conn_ = nullptr; uint32_t current_id_ = 0;
    std::atomic<bool> stopping_{false}; std::thread worker_;
    std::vector<Session> sessions_;                         // touched only by the thread in run()
};

} // namespace piper_sapi::host
