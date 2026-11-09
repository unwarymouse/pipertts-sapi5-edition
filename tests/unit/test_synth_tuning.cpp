#include <doctest.h>
#include <string>
#include "synth_tuning.h"

using namespace piper_sapi;

TEST_CASE("choose_synth_threads: automatic is the performance cores, at most the cap") {
    CHECK(choose_synth_threads(0, 0, 1).count == 1);
    CHECK(choose_synth_threads(0, 0, 2).count == 2);
    CHECK(choose_synth_threads(0, 0, kAutoThreadCap).count == kAutoThreadCap);
    CHECK(choose_synth_threads(0, 0, 16).count == kAutoThreadCap);
    CHECK(choose_synth_threads(0, 0, 0).count == 1);     // Windows would not say
    CHECK(choose_synth_threads(0, 0, -3).count == 1);
    CHECK(std::string(choose_synth_threads(0, 0, 16).source) == "automatic");
}

TEST_CASE("choose_synth_threads: the command line, then the setting, then automatic") {
    const SynthThreads cl = choose_synth_threads(8, 2, 16);
    CHECK(cl.count == 8); CHECK(std::string(cl.source) == "--threads");
    const SynthThreads st = choose_synth_threads(0, 2, 16);
    CHECK(st.count == 2); CHECK(std::string(st.source) == "Threads setting");
    CHECK(choose_synth_threads(0, 1, 16).count == 1);                      // 1 is a choice, not "not given"
    CHECK(choose_synth_threads(kMaxSynthThreads, 0, 4).count == kMaxSynthThreads);
    CHECK(choose_synth_threads(kMaxSynthThreads + 1, 3, 16).count == 3);   // out of range: the next source
    CHECK(choose_synth_threads(-1, kMaxSynthThreads + 1, 16).count == kAutoThreadCap);
}

TEST_CASE("count_performance_cores: the cores of the highest efficiency class") {
    CHECK(count_performance_cores({}) == 1);
    CHECK(count_performance_cores({0}) == 1);
    CHECK(count_performance_cores({0, 0, 0, 0}) == 4);                     // cores that are alike
    CHECK(count_performance_cores({1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0}) == 6);   // 6 P cores, 8 E cores
    CHECK(count_performance_cores({0, 0, 1, 1}) == 2);
    CHECK(performance_core_count() >= 1);
}

TEST_CASE("synth_tuning carries the thread count and the adopted options") {
    const SynthTuning t = synth_tuning(3);
    CHECK(t.threads == 3);
    CHECK(synth_tuning(0).threads == 1);
    CHECK(t.cpu_mem_arena);
    CHECK(t.graph_optimization_level == 0);
    REQUIRE(t.session_config.size() == 1);
    CHECK(t.session_config[0].first == "session.intra_op.allow_spinning"); CHECK(t.session_config[0].second == "0");
    REQUIRE(t.run_config.size() == 1);   // shrinkage only works with the arena on
    CHECK(t.run_config[0].first == "memory.enable_memory_arena_shrinkage"); CHECK(t.run_config[0].second == "cpu:0");
}

TEST_CASE("describe_session reads the tuning and the priority") {
    CHECK(describe_session(synth_tuning(4), true) ==
          "session: memory arena on, shrinks after each run, thread spinning off; priority above normal");
    CHECK(describe_session(SynthTuning{}, false) ==
          "session: memory arena off, keeps its memory, thread spinning on; priority normal");
    SynthTuning t = synth_tuning(4);
    t.run_config[0].second = "gpu:0";             // shrinks another device's arena, not the CPU's
    t.session_config[0].second = "1";
    CHECK(describe_session(t, false) == "session: memory arena on, keeps its memory, thread spinning on; priority normal");
}
