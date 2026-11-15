add_executable(unit_tests
  unit/main.cpp
  unit/test_bias.cpp
  unit/test_foreign_scripts.cpp
  unit/test_lexicon.cpp
  unit/test_paths.cpp
  unit/test_pipe_io.cpp
  unit/test_protocol.cpp
  unit/test_rate_map.cpp
  unit/test_resample.cpp
  unit/test_roman_numerals.cpp
  unit/test_settings.cpp
  unit/test_speak_plan.cpp
  unit/test_synth_tuning.cpp
  unit/test_text_rules.cpp
  unit/test_text_split.cpp
  unit/test_utf.cpp
  unit/test_voice_config.cpp
)
target_link_libraries(unit_tests PRIVATE piper_common)
target_compile_definitions(unit_tests PRIVATE "TEST_REPO_ROOT=L\"${PIPER_REPO_ROOT}\"")
# doctest 2.4.11 forward-declares std::tuple, which MSVC 19.51 flags (C5285); let it include the std headers
target_compile_definitions(unit_tests PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)
add_test(NAME unit_tests COMMAND unit_tests)
if(PIPER_X64)
  # The settings window's voices model, catalogue, downloader and theme are x64 only, like the window: their sources
  # are linked into the x64 tests directly (winhttp: the downloader; bcrypt: MD5; normaliz: NormalizeString for slugs;
  # uxtheme, dwmapi, comctl32: the theme's control painting and title bar).
  target_sources(unit_tests PRIVATE unit/test_voices_model.cpp "${PIPER_REPO_ROOT}/src/settings/voices_model.cpp"
                 unit/test_catalog.cpp "${PIPER_REPO_ROOT}/src/settings/catalog.cpp" "${PIPER_REPO_ROOT}/src/settings/downloader.cpp"
                 unit/test_theme.cpp "${PIPER_REPO_ROOT}/src/settings/theme.cpp")
  target_include_directories(unit_tests PRIVATE "${PIPER_REPO_ROOT}/src/settings")
  target_link_libraries(unit_tests PRIVATE winhttp bcrypt normaliz uxtheme dwmapi comctl32)
  add_executable(host_test host_test/host_test.cpp)
  target_link_libraries(host_test PRIVATE piper_common)
  # The patched libpiper's own API (spec 3.4b). It links piper.dll directly, so the DLLs go beside it as for the host.
  add_executable(libpiper_test libpiper_test/libpiper_test.cpp)
  target_include_directories(libpiper_test PRIVATE "${PIPER_LIBPIPER_DIR}/include")
  target_link_libraries(libpiper_test PRIVATE "${PIPER_LIBPIPER_DIR}/lib/piper.lib")
  add_custom_command(TARGET libpiper_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${PIPER_LIBPIPER_DIR}/bin/piper.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime_providers_shared.dll"
      "$<TARGET_FILE_DIR:libpiper_test>")
  # The synthesis benchmark (spec 3.4b), run by `python build.py bench`, not by `test`. It links libpiper like the
  # libpiper test; psapi: GetProcessMemoryInfo.
  add_executable(piper_bench bench/piper_bench.cpp)
  target_include_directories(piper_bench PRIVATE "${PIPER_LIBPIPER_DIR}/include")
  target_link_libraries(piper_bench PRIVATE "${PIPER_LIBPIPER_DIR}/lib/piper.lib" psapi)
  add_custom_command(TARGET piper_bench POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${PIPER_LIBPIPER_DIR}/bin/piper.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime_providers_shared.dll"
      "$<TARGET_FILE_DIR:piper_bench>")
  # Both copy the same three DLLs into the same folder after linking: one after the other, never at once.
  add_dependencies(piper_bench libpiper_test)
endif()
# End-to-end through SAPI for both bitnesses; needs `python build.py register-dev` first, so it is not an add_test.
add_executable(sapi_smoke sapi_smoke/sapi_smoke.cpp)
target_link_libraries(sapi_smoke PRIVATE piper_common sapi ole32 oleaut32)
