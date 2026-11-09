// Synthesis benchmark for the patched libpiper (spec 3.4b): one configuration of ONNX Runtime session options per
// process (a process holds one synthesizer: freeing it ends espeak-ng), a fixed set of texts, tab-separated records on
// stdout that `python build.py bench` parses. Not a test: it passes or fails nothing, it measures.
//
// piper_bench --voice <voice.onnx> --espeak-data <dir> [--threads N] [--opt N] [--arena 0|1] [--config key=value]...
//             [--run-config key=value]... [--length-scale F] [--repeat N] [--affinity HEXMASK]
//             [--priority normal|above] [--label TEXT]
// --config entries are session configuration (session_config), --run-config entries run configuration (run_config).
// Accepted values: threads 1..64, opt 0, 1, 3, 4 (0 = the library's basic level), arena 0 or 1, length scale 0.25..4,
// repeat 1..1000, affinity a non-zero hex mask; anything else is refused, so the config record always says what ran.
//
// Records, one per line, fields separated by tabs:
//   config   <label> threads=<n> opt=<n> arena=<n> config=<k=v;k=v or -> run_config=<k=v;k=v or ->
//            length_scale=<f> affinity=<hex or -> priority=<normal|above>
//   load_ms  <ms>
//   text     <id> <bytes> <median ms> <min ms> <audio ms> <median ms / audio ms>   (one per text)
//   memory_mb <peak working set> <working set at the end>
//   cpu_ms   <user + kernel time of the process> <wall ms from start to end>
// Exit code 0, or 2 with one line on stderr when the synthesizer cannot be created or a text fails; 3 on bad arguments.
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <exception>
#include <string>
#include <vector>
#include <piper.h>

namespace {

struct Text { const char* id; const char* text; };

// ASCII only: the engine's text rules do not run here, so numbers appear both written out (`words`) and as digits
// (`digits`), which espeak-ng expands itself.
const Text kTexts[] = {
    {"ok", "OK."},
    {"item", "Desktop, list, twelve items."},
    {"pangram", "The quick brown fox jumps over the lazy dog."},
    {"medium", "Piper reads this sentence at the speed you chose in the settings window."},
    {"long", "When the download has finished, open the folder, run the installer, and wait until it says that the "
             "voice is ready to use."},
    {"full", "This last sentence is as long as a piece can get in the engine, about two hundred characters, with a few "
             "commas in it, so that the time it takes here is the longest wait a listener can meet before speech "
             "starts."},
    {"words", "four two nine four nine six seven two nine four, twelve forty five, the eighth of November twenty "
              "twenty six."},
    {"digits", "4294967294, 12:45, 2026-11-08."},
    {"letters", "A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z."},
    {"code", "x86_64-pc-windows-msvc build 0x7FFE12AB failed with error C2143 at line 1182."},
};
const char kWarmUp[] = "The quick brown fox jumps over the lazy dog.";

double now_ms() {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return 1000.0 * static_cast<double>(c.QuadPart) / static_cast<double>(f.QuadPart);
}

std::string narrow(const std::wstring& w, UINT code_page) {
    if (w.empty()) return {};
    const int size = static_cast<int>(w.size());
    const int n = WideCharToMultiByte(code_page, 0, w.c_str(), size, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(code_page, 0, w.c_str(), size, s.data(), n, nullptr, nullptr);
    return s;
}

int fail(int code, const char* what) {
    std::fflush(stdout);
    std::fprintf(stderr, "piper_bench: %s\n", what);
    return code;
}

// Whole-string number parsing: a value the tool would run differently from what its config record says ("x" read as
// 0, "2" for an arena flag) is refused rather than measured under a wrong label. The wcsto* functions skip leading
// whitespace, which would let " -1" through to wcstoull: a value must start with its first character.
bool starts_clean(const wchar_t* text) { return text[0] != L'\0' && !std::iswspace(text[0]); }

bool parse_int(const wchar_t* text, long lo, long hi, int& out) {
    if (!starts_clean(text)) return false;
    wchar_t* end = nullptr;
    errno = 0;
    const long v = std::wcstol(text, &end, 10);
    if (end == text || *end != L'\0' || errno == ERANGE || v < lo || v > hi) return false;
    out = static_cast<int>(v);
    return true;
}

bool parse_float(const wchar_t* text, double lo, double hi, float& out) {
    if (!starts_clean(text)) return false;
    wchar_t* end = nullptr;
    errno = 0;
    const double v = std::wcstod(text, &end);
    if (end == text || *end != L'\0' || errno == ERANGE || !(v >= lo && v <= hi)) return false;
    out = static_cast<float>(v);
    return true;
}

bool parse_mask(const wchar_t* text, unsigned long long& out) {
    if (!starts_clean(text)) return false;
    wchar_t* end = nullptr;
    errno = 0;
    const unsigned long long v = std::wcstoull(text, &end, 16);
    if (end == text || *end != L'\0' || errno == ERANGE || v == 0 || text[0] == L'-') return false;
    out = v;
    return true;
}

struct Run { int rc = PIPER_ERR_GENERIC; size_t samples = 0; int sample_rate = 0; double ms = 0; };

// One text to its end: piper_synthesize_start plus every piper_synthesize_next. Both noise scales are 0, which makes
// the audio's length repeatable, so a configuration that changes it shows up in the audio column.
Run synthesize(piper_synthesizer* synth, const char* text, float length_scale) {
    Run r;
    piper_synthesize_options opts = piper_default_synthesize_options(synth);
    opts.noise_scale = 0.0f;
    opts.noise_w_scale = 0.0f;
    opts.length_scale = length_scale;
    const double t0 = now_ms();
    r.rc = piper_synthesize_start(synth, text, &opts);
    while (r.rc == PIPER_OK) {
        piper_audio_chunk chunk{};
        r.rc = piper_synthesize_next(synth, &chunk);
        if (r.rc == PIPER_OK || r.rc == PIPER_DONE) {
            r.samples += chunk.num_samples;
            if (chunk.sample_rate > 0) r.sample_rate = chunk.sample_rate;
        }
    }
    r.ms = now_ms() - t0;
    return r;
}

double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2.0;
}

double filetime_ms(const FILETIME& t) {
    ULARGE_INTEGER u;
    u.LowPart = t.dwLowDateTime;
    u.HighPart = t.dwHighDateTime;
    return static_cast<double>(u.QuadPart) / 10000.0;   // 100 ns units
}

// key, value, key, value, ... as "k=v;k=v", or "-" when there are none.
std::string entries_text(const std::vector<std::string>& entries) {
    std::string text;
    for (size_t i = 0; i + 1 < entries.size(); i += 2) text += (i ? ";" : "") + entries[i] + "=" + entries[i + 1];
    return text.empty() ? "-" : text;
}

// The same entries as libpiper takes them: key, value, ..., NULL (pointers into `entries`, which must outlive them).
std::vector<const char*> entries_array(const std::vector<std::string>& entries) {
    std::vector<const char*> a;
    for (const std::string& s : entries) a.push_back(s.c_str());
    a.push_back(nullptr);
    return a;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    const double started = now_ms();
    // A crash in the library must end this process quietly: no dialog may appear on this machine.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

    std::wstring voice, espeak, label = L"-", priority = L"normal";
    int threads = 1, opt = 0, arena = 0, repeat = 5;
    float length_scale = 1.0f;
    unsigned long long affinity = 0;
    std::vector<std::string> config, run_config;   // key, value, key, value, ...
    for (int i = 1; i < argc; ++i) {
        const std::wstring name = argv[i];
        if (i + 1 >= argc) {
            const std::string what = "option " + narrow(name, CP_UTF8) + " takes a value";
            return fail(3, what.c_str());
        }
        const wchar_t* value = argv[++i];
        const char* bad = nullptr;   // what the option takes, when its value is refused
        if (name == L"--voice") voice = value;
        else if (name == L"--espeak-data") espeak = value;
        else if (name == L"--threads") { if (!parse_int(value, 1, 64, threads)) bad = "1..64"; }
        else if (name == L"--opt") {   // 2 is the library's default level (basic), which 0 already says
            if (!parse_int(value, 0, 4, opt) || opt == 2) bad = "0, 1, 3 or 4";
        }
        else if (name == L"--arena") { if (!parse_int(value, 0, 1, arena)) bad = "0 or 1"; }
        else if (name == L"--length-scale") { if (!parse_float(value, 0.25, 4.0, length_scale)) bad = "0.25..4"; }
        else if (name == L"--repeat") { if (!parse_int(value, 1, 1000, repeat)) bad = "1..1000"; }
        else if (name == L"--affinity") { if (!parse_mask(value, affinity)) bad = "a non-zero hex mask"; }
        else if (name == L"--priority") {
            priority = value;
            if (priority != L"normal" && priority != L"above") bad = "normal or above";
        }
        else if (name == L"--label") label = value;
        else if (name == L"--config" || name == L"--run-config") {
            const std::wstring entry = value;
            const size_t eq = entry.find(L'=');
            if (eq == std::wstring::npos || eq == 0) {
                bad = "key=value with a non-empty key";
            } else {
                std::vector<std::string>& into = name == L"--config" ? config : run_config;
                into.push_back(narrow(entry.substr(0, eq), CP_UTF8));
                into.push_back(narrow(entry.substr(eq + 1), CP_UTF8));
            }
        } else {
            const std::string what = "unknown option " + narrow(name, CP_UTF8) + " (see the file header)";
            return fail(3, what.c_str());
        }
        if (bad) {
            const std::string what =
                "bad " + narrow(name, CP_UTF8) + " '" + narrow(value, CP_UTF8) + "': it takes " + bad;
            return fail(3, what.c_str());
        }
    }
    if (voice.empty() || espeak.empty()) return fail(3, "--voice and --espeak-data are required");

    // Affinity and priority first, so that ONNX Runtime's thread pool is created inside them.
    if (affinity && !SetProcessAffinityMask(GetCurrentProcess(), static_cast<DWORD_PTR>(affinity)))
        return fail(3, "SetProcessAffinityMask failed");
    if (priority == L"above" && !SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS))
        return fail(3, "SetPriorityClass failed");

    char affinity_text[32] = "-";
    if (affinity) std::snprintf(affinity_text, sizeof affinity_text, "%llx", affinity);
    std::printf("config\t%s\tthreads=%d\topt=%d\tarena=%d\tconfig=%s\trun_config=%s\tlength_scale=%.2f\taffinity=%s\t"
                "priority=%ls\n", narrow(label, CP_UTF8).c_str(), threads, opt, arena, entries_text(config).c_str(),
                entries_text(run_config).c_str(), static_cast<double>(length_scale), affinity_text, priority.c_str());
    std::fflush(stdout);

    const std::vector<const char*> session_entries = entries_array(config), run_entries = entries_array(run_config);

    // ANSI paths: libpiper opens its files through the ANSI code page.
    const std::string model = narrow(voice, CP_ACP), espeak_dir = narrow(espeak, CP_ACP);
    piper_create_options o;
    piper_init_create_options(&o);
    o.model_path = model.c_str();
    o.espeak_data_path = espeak_dir.c_str();
    o.intra_op_num_threads = threads;
    o.graph_optimization_level = opt;
    o.enable_cpu_mem_arena = arena;
    o.session_config = config.empty() ? nullptr : session_entries.data();
    o.run_config = run_config.empty() ? nullptr : run_entries.data();

    try {
        const double t0 = now_ms();
        piper_synthesizer* synth = piper_create_with_options(&o);
        const double load_ms = now_ms() - t0;
        if (!synth) return fail(2, "piper_create_with_options returned NULL");
        std::printf("load_ms\t%.1f\n", load_ms);
        std::fflush(stdout);

        const Run warm = synthesize(synth, kWarmUp, length_scale);   // the first run of a session is slower
        if (warm.rc != PIPER_DONE || warm.samples == 0) return fail(2, "the warm-up text failed");

        for (const Text& t : kTexts) {
            std::vector<double> times;
            size_t samples = 0;
            int sample_rate = 0;
            for (int i = 0; i < repeat; ++i) {
                const Run r = synthesize(synth, t.text, length_scale);
                if (r.rc != PIPER_DONE || r.samples == 0 || r.sample_rate <= 0) {
                    const std::string what = std::string("text ") + t.id + " failed with rc " + std::to_string(r.rc);
                    return fail(2, what.c_str());
                }
                times.push_back(r.ms);
                samples = r.samples;
                sample_rate = r.sample_rate;
            }
            const double med = median(times);
            const double audio_ms = 1000.0 * static_cast<double>(samples) / sample_rate;
            std::printf("text\t%s\t%zu\t%.1f\t%.1f\t%.1f\t%.3f\n", t.id, std::strlen(t.text), med,
                        *std::min_element(times.begin(), times.end()), audio_ms, med / audio_ms);
            std::fflush(stdout);
        }

        PROCESS_MEMORY_COUNTERS mem{};
        mem.cb = sizeof mem;
        GetProcessMemoryInfo(GetCurrentProcess(), &mem, sizeof mem);
        std::printf("memory_mb\t%.1f\t%.1f\n", static_cast<double>(mem.PeakWorkingSetSize) / (1024.0 * 1024.0),
                    static_cast<double>(mem.WorkingSetSize) / (1024.0 * 1024.0));
        FILETIME created, exited, kernel, user;
        GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
        std::printf("cpu_ms\t%.0f\t%.0f\n", filetime_ms(user) + filetime_ms(kernel), now_ms() - started);
        std::fflush(stdout);
        piper_free(synth);
    } catch (const std::exception& e) {
        return fail(2, e.what());
    } catch (...) {
        return fail(2, "an exception left libpiper");
    }
    return 0;
}
