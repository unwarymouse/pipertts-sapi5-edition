// The patched libpiper's own API (spec 3.4b): the session options piper_create_options gained and the cancel call.
// Usage: libpiper_test --voice <voice.onnx> --espeak-data <dir>
// A process holds one synthesizer (freeing it ends espeak-ng), so a check that needs another configuration runs in a
// child process of this same exe: --child length|old-struct|options [--threads N] prints
// "samples <n> ms <t> rc <code> threads <before> <after>", the threads in the child's process just before and just after
// piper_create_with_options: the parent compares what each child gained, not totals that other threads of the process
// (the loader's, the runtime's) could change.
#include <windows.h>
#include <tlhelp32.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <string>
#include <thread>
#include <piper.h>

static_assert(PIPER_CANCELLED == 2, "the host maps this value to DONE 1");

static int g_failures = 0;
#define CHECK(cond, what) do { if (cond) std::printf("  ok   %s\n", what); else { std::printf("  FAIL %s\n", what); ++g_failures; } } while (0)

static const char kShort[] = "The quick brown fox jumps over the lazy dog.";
// One sentence without a clause mark: libpiper runs it as one inference, long enough to cancel in its middle.
static const char kLong[] =
    "this single sentence goes on and on without any comma or full stop so that the voice model has to "
    "render every word of it in one long inference that takes many times longer than the moment the test "
    "waits before it asks the synthesizer to stop and then measures how quickly the call returns to it "
    "and whether the next sentence still works after that";

static std::wstring arg(int argc, wchar_t** argv, const wchar_t* name) {
    for (int i = 1; i + 1 < argc; ++i) if (!wcscmp(argv[i], name)) return argv[i + 1];
    return L"";
}

static std::string narrow(const std::wstring& w) {   // ANSI: libpiper opens its files through the ANSI code page
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

static double now_ms() {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return 1000.0 * static_cast<double>(c.QuadPart) / static_cast<double>(f.QuadPart);
}

struct Result { int rc = PIPER_ERR_GENERIC; size_t samples = 0; double ms = 0; };

// One text to its end, or to the first return code that is neither PIPER_OK nor PIPER_DONE. Both noise scales are 0,
// which makes the audio's length repeatable.
static Result synthesize(piper_synthesizer* synth, const char* text) {
    Result r;
    piper_synthesize_options opts = piper_default_synthesize_options(synth);
    opts.noise_scale = 0.0f;
    opts.noise_w_scale = 0.0f;
    const double t0 = now_ms();
    r.rc = piper_synthesize_start(synth, text, &opts);
    while (r.rc == PIPER_OK) {
        piper_audio_chunk chunk{};
        r.rc = piper_synthesize_next(synth, &chunk);
        if (r.rc == PIPER_OK || r.rc == PIPER_DONE) r.samples += chunk.num_samples;
    }
    r.ms = now_ms() - t0;
    return r;
}

// The phonemes of a whole text, every chunk's array as libpiper returns it (each phoneme repeated once per id, groups
// separated by a 0): two texts that are spoken alike give equal arrays. Empty unless the synthesis ended with
// PIPER_DONE: an error is no empty success, so two failed texts never compare equal by accident.
static std::u32string phonemes_of(piper_synthesizer* synth, const char* text) {
    std::u32string all;
    piper_synthesize_options opts = piper_default_synthesize_options(synth);
    opts.noise_scale = 0.0f;
    opts.noise_w_scale = 0.0f;
    int rc = piper_synthesize_start(synth, text, &opts);
    while (rc == PIPER_OK) {
        piper_audio_chunk chunk{};
        rc = piper_synthesize_next(synth, &chunk);
        if ((rc == PIPER_OK || rc == PIPER_DONE) && chunk.phonemes)
            all.append(chunk.phonemes, chunk.num_phonemes);
    }
    if (rc != PIPER_DONE) {
        std::printf("  synthesis of \"%s\" ended with %d, not done\n", text, rc);
        return {};
    }
    return all;
}

// One code point per group, without the sentence marks ^ and $, the stress marks and the length mark: "roman" inside a
// phrase carries secondary stress and alone primary stress, so only this form can be searched for a word.
static std::u32string reduced(const std::u32string& raw) {
    std::u32string out;
    char32_t prev = 0;
    for (const char32_t c : raw) {
        if (c != 0 && c != prev && c != U'^' && c != U'$' && c != 0x02C8 && c != 0x02CC && c != 0x02D0)
            out.push_back(c);
        prev = c;
    }
    return out;
}

static std::string utf8(const std::u32string& s) {   // for the log only
    std::string out;
    for (const char32_t c : s) {
        if (c < 0x80) out += static_cast<char>(c);
        else if (c < 0x800) { out += static_cast<char>(0xC0 | (c >> 6)); out += static_cast<char>(0x80 | (c & 0x3F)); }
        else {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

enum class Config { plain, old_struct, options };

static piper_synthesizer* create(const std::string& model, const std::string& espeak, int threads,
                                 Config config = Config::plain) {
    static const char* const kSessionConfig[] = {"session.intra_op.allow_spinning", "0", nullptr};
    // Shrinking the CPU arena after each run needs the arena on, which this configuration turns on
    static const char* const kRunConfig[] = {"memory.enable_memory_arena_shrinkage", "cpu:0", nullptr};
    piper_create_options o;
    piper_init_create_options(&o);
    o.model_path = model.c_str();
    o.espeak_data_path = espeak.c_str();
    o.intra_op_num_threads = threads;
    if (config == Config::options) {
        o.graph_optimization_level = 4;
        o.enable_cpu_mem_arena = 1;
        o.session_config = kSessionConfig;
        o.run_config = kRunConfig;
    } else if (config == Config::old_struct) {
        // What a v1.8.0 caller passes: its struct ends before the new fields, which hold whatever lies beyond it. A
        // library that read them anyway would start more threads, or crash on this session_config.
        o.session_config = reinterpret_cast<const char* const*>(static_cast<uintptr_t>(1));
        o.struct_size = offsetof(piper_create_options, intra_op_num_threads);
    }
    try { return piper_create_with_options(&o); } catch (...) { return nullptr; }
}

// The threads of this process (ONNX Runtime starts one pool thread per intra-op thread beyond the caller's).
static int thread_count() {
    const HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return -1;
    int n = 0;
    THREADENTRY32 e{};
    e.dwSize = sizeof e;
    for (BOOL more = Thread32First(snap, &e); more; more = Thread32Next(snap, &e))
        if (e.th32OwnerProcessID == GetCurrentProcessId()) ++n;
    CloseHandle(snap);
    return n;
}

static int child(const std::wstring& what, const std::string& model, const std::string& espeak, int threads) {
    // A crash (the old-struct check's purpose) must end this process quietly: no dialog may appear on this machine.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    const Config config = what == L"old-struct" ? Config::old_struct : what == L"options" ? Config::options : Config::plain;
    const int threads_before = thread_count();
    piper_synthesizer* synth = create(model, espeak, threads, config);
    const int threads_after = thread_count();
    if (!synth) { std::printf("create failed\n"); return 2; }
    synthesize(synth, kShort);   // the first run of a session is slower
    const Result r = synthesize(synth, kShort);
    std::printf("samples %zu ms %.0f rc %d threads %d %d\n", r.samples, r.ms, r.rc, threads_before, threads_after);
    piper_free(synth);
    return r.rc == PIPER_DONE && r.samples > 0 ? 0 : 1;
}

struct ChildResult { size_t samples = 0; int gained = -1; };   // samples 0: the child failed; gained: threads the create started

// Runs this exe again as a child and returns what it printed.
static ChildResult run_child(const std::wstring& exe, const std::wstring& what, int threads, const std::wstring& voice,
                             const std::wstring& espeak) {
    // cmd /c strips one pair of quotes around the whole command: hence the pair around it.
    const std::wstring command = L"\"\"" + exe + L"\" --child " + what + L" --threads " + std::to_wstring(threads) +
                                 L" --voice \"" + voice + L"\" --espeak-data \"" + espeak + L"\"\"";
    FILE* pipe = _wpopen(command.c_str(), L"r");
    if (!pipe) return {};
    char line[256] = "";
    ChildResult r;
    while (std::fgets(line, sizeof line, pipe)) {
        std::printf("  child %ls: %s", what.c_str(), line);
        unsigned long long n = 0;
        if (sscanf_s(line, "samples %llu", &n) == 1) r.samples = static_cast<size_t>(n);   // _s: MSVC's C4996
        int before = 0, after = 0;
        if (const char* t = std::strstr(line, " threads "); t && sscanf_s(t, " threads %d %d", &before, &after) == 2 && before > 0)
            r.gained = after - before;
    }
    const int rc = _pclose(pipe);
    if (rc != 0) {
        std::printf("  child %ls exited with %d\n", what.c_str(), rc);
        r.samples = 0;
    }
    return r;
}

int wmain(int argc, wchar_t** argv) {
    const std::wstring voice = arg(argc, argv, L"--voice"), espeak = arg(argc, argv, L"--espeak-data");
    const std::wstring what = arg(argc, argv, L"--child"), threads_text = arg(argc, argv, L"--threads");
    if (voice.empty() || espeak.empty()) { std::printf("usage: see the file header\n"); return 3; }
    const int threads = threads_text.empty() ? 4 : _wtoi(threads_text.c_str());
    if (!what.empty()) return child(what, narrow(voice), narrow(espeak), threads);

    std::printf("1. thread counts, a v1.8.0 caller's struct and the other options\n");
    // A thread Windows starts in the child meanwhile (a thread pool worker of the loader) is counted too and makes a
    // count one too high: measured again, at most three times in all, until the counts agree (seen once in a few runs).
    ChildResult one, four, old;
    for (int attempt = 1; attempt <= 3; ++attempt) {
        one = run_child(argv[0], L"length", 1, voice, espeak);
        four = run_child(argv[0], L"length", 4, voice, espeak);
        old = run_child(argv[0], L"old-struct", 4, voice, espeak);
        if (one.gained >= 0 && four.gained == one.gained + 3 && old.gained == one.gained) break;
        if (attempt < 3) std::printf("  the thread counts disagree (1 thread %d, 4 threads %d, v1.8.0 struct %d): measuring again\n",
                                     one.gained, four.gained, old.gained);
    }
    const ChildResult options = run_child(argv[0], L"options", 4, voice, espeak);
    CHECK(one.samples > 0 && four.samples > 0, "1 thread and 4 threads both synthesize");
    const size_t diff = one.samples > four.samples ? one.samples - four.samples : four.samples - one.samples;
    CHECK(one.samples > 0 && diff * 100 <= one.samples, "their audio has the same length within 1 %");
    std::printf("  threads the create started: 1 thread %d, 4 threads %d, a v1.8.0 caller's struct %d\n", one.gained, four.gained, old.gained);
    CHECK(one.gained >= 0 && four.gained == one.gained + 3, "4 intra-op threads start exactly 3 more threads than 1");
    CHECK(old.samples > 0, "a struct of v1.8.0's size (new fields 4 threads and a bad pointer beyond it) speaks");
    CHECK(old.samples > 0 && one.gained >= 0 && old.gained == one.gained, "and its fields beyond struct_size are not read (1 thread's count)");
    std::printf("  options (level 4, memory arena, allow_spinning 0, arena shrinkage): %zu samples\n", options.samples);
    CHECK(options.samples > 0, "graph_optimization_level, enable_cpu_mem_arena, session_config and run_config: it speaks");

    std::printf("2. this process: 4 threads\n");
    piper_synthesizer* synth = create(narrow(voice), narrow(espeak), 4);
    CHECK(synth != nullptr, "piper_create_with_options with intra_op_num_threads = 4");
    if (!synth) { std::printf("LIBPIPER TEST FAIL (%d)\n", g_failures); return 1; }
    const Result first = synthesize(synth, kShort);
    CHECK(first.rc == PIPER_DONE && first.samples > 0, "a short sentence");

    std::printf("3. a cancel from another thread ends a long inference\n");
    const Result full = synthesize(synth, kLong);   // the reference time, and the session warmed up for this length
    std::printf("  uncancelled: %zu samples in %.0f ms (rc %d)\n", full.samples, full.ms, full.rc);
    CHECK(full.rc == PIPER_DONE && full.samples > 0, "the long sentence synthesizes");
    if (full.ms < 150.0) {
        std::printf("  this machine renders it in under 150 ms: the timing check is skipped\n");
    } else {
        piper_synthesize_reset_cancel(synth);
        std::atomic<double> cancelled_at{0.0};
        std::thread canceller([&] { Sleep(50); cancelled_at = now_ms(); piper_synthesize_cancel(synth); });
        const Result cut = synthesize(synth, kLong);
        const double returned_at = now_ms();
        canceller.join();
        const double lag = returned_at - cancelled_at.load();
        std::printf("  cancelled: rc %d, %.0f ms after the cancel, %.0f ms into a %.0f ms run\n", cut.rc, lag, cut.ms, full.ms);
        CHECK(cut.rc == PIPER_CANCELLED, "piper_synthesize_next returns PIPER_CANCELLED");
        CHECK(lag <= 100.0, "within 100 ms of the cancel");
        CHECK(cut.samples == 0, "no audio from the cancelled sentence");
    }

    std::printf("4. the cancel stays until it is reset\n");
    piper_synthesize_cancel(synth);   // also the case of a cancel that arrives while nothing runs
    const double t4 = now_ms();
    const Result still = synthesize(synth, kShort);
    CHECK(still.rc == PIPER_CANCELLED && still.samples == 0, "the next synthesis is cancelled");
    CHECK(now_ms() - t4 < 50.0, "at once, without running the model");
    piper_synthesize_reset_cancel(synth);
    const Result after = synthesize(synth, kShort);
    CHECK(after.rc == PIPER_DONE && after.samples == first.samples, "after piper_synthesize_reset_cancel the same sentence gives the same audio length");

    std::printf("5. five more cancels in a row leave the synthesizer usable\n");
    if (full.ms < 150.0) {
        std::printf("  this machine renders it in under 150 ms: the five cancels are skipped\n");
    } else {
        bool all_cancelled = true;
        for (int i = 0; i < 5; ++i) {
            piper_synthesize_reset_cancel(synth);
            std::thread canceller([&] { Sleep(20 + 15 * i); piper_synthesize_cancel(synth); });
            const Result cut = synthesize(synth, kLong);
            canceller.join();
            all_cancelled = all_cancelled && cut.rc == PIPER_CANCELLED;
        }
        CHECK(all_cancelled, "each one returned PIPER_CANCELLED");
    }
    piper_synthesize_reset_cancel(synth);
    const Result last = synthesize(synth, kShort);
    CHECK(last.rc == PIPER_DONE && last.samples == first.samples, "and the short sentence still gives the same audio length");

    // Spec 3.4c, layer 1: the English dictionary is compiled without its word "roman", so a numeral eSpeak NG
    // recognizes is the bare number. Its abbreviation VI stays: a lone "VI" is spelled, as in 1.5.0 ("visually
    // impaired"); the speech text rule writes 6 where a listed title stands before it.
    std::printf("6. Roman numerals: the dictionary has no word for them\n");
    piper_synthesize_reset_cancel(synth);
    std::u32string roman = reduced(phonemes_of(synth, "roman."));
    const auto edge = [](char32_t c) { return c == U' ' || c == U'.' || c == U',' || c == U'!' || c == U'?'; };
    while (!roman.empty() && edge(roman.back())) roman.pop_back();
    while (!roman.empty() && edge(roman.front())) roman.erase(roman.begin());
    std::printf("  \"roman\": %s\n", utf8(roman).c_str());
    const auto reduced_of = [&](const char* text) {
        const std::u32string r = reduced(phonemes_of(synth, text));
        std::printf("  \"%s\": %s\n", text, utf8(r).c_str());
        return r;
    };
    const auto contains_roman = [&](const std::u32string& r) {
        return !roman.empty() && r.find(roman) != std::u32string::npos;
    };
    CHECK(roman.size() >= 4 && contains_roman(reduced_of("a roman road.")),
          "the phonemes of \"roman\" are found in \"a roman road.\"");
    const auto same = [&](const char* a, const char* b) {
        const std::u32string pa = phonemes_of(synth, a), pb = phonemes_of(synth, b);
        if (pa != pb) std::printf("  \"%s\": %s\n  \"%s\": %s\n", a, utf8(reduced(pa)).c_str(), b, utf8(reduced(pb)).c_str());
        return !pa.empty() && pa == pb;
    };
    CHECK(same("Diablo IV.", "Diablo 4."), "\"Diablo IV.\" has the phonemes of \"Diablo 4.\"");
    CHECK(same("World War II.", "World War 2."), "\"World War II.\" has the phonemes of \"World War 2.\"");
    // eSpeak NG says a spelled abbreviation as one word ("viʲaɪ", not "viʲ aɪ"), so the two are compared without the
    // word gaps and stress marks; the second check keeps the comparison from passing on a numeral. The two phoneme
    // lines are printed only when the check fails (`expected` is what the check wants), so a green log shows no
    // pair that reads like a mismatch.
    const auto same_sounds = [&](const char* a, const char* b, bool expected) {
        std::u32string ra = reduced(phonemes_of(synth, a)), rb = reduced(phonemes_of(synth, b));
        std::erase(ra, U' ');
        std::erase(rb, U' ');
        const bool same_result = !ra.empty() && ra == rb;
        if (same_result != expected)
            std::printf("  \"%s\": %s\n  \"%s\": %s\n", a, utf8(ra).c_str(), b, utf8(rb).c_str());
        return same_result;
    };
    CHECK(same_sounds("blind and VI users.", "blind and V I users.", true),
          "\"blind and VI users.\" has the sounds of \"blind and V I users.\" (VI is spelled)");
    CHECK(!same_sounds("blind and VI users.", "blind and 6 users.", false),
          "\"blind and VI users.\" does not have the sounds of \"blind and 6 users.\"");
    // A synthesis that failed gives no phonemes, which would hold no "roman" either: the result must not be empty.
    const std::u32string numerals = reduced_of("Rocky III, Chapter IV and Part II.");
    CHECK(roman.size() >= 4 && !numerals.empty() && !contains_roman(numerals),
          "the phonemes of \"roman\" are not in \"Rocky III, Chapter IV and Part II.\" (and it has phonemes)");

    piper_free(synth);
    std::printf(g_failures ? "LIBPIPER TEST FAIL (%d)\n" : "LIBPIPER TEST PASS\n", g_failures);
    return g_failures ? 1 : 0;
}
