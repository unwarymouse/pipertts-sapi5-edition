add_executable(unit_tests
  unit/main.cpp
  unit/test_rate_map.cpp
  unit/test_utf.cpp
)
target_link_libraries(unit_tests PRIVATE piper_common)
target_compile_definitions(unit_tests PRIVATE "TEST_REPO_ROOT=L\"${PIPER_REPO_ROOT}\"")
# doctest 2.4.11 forward-declares std::tuple, which MSVC 19.51 flags (C5285); let it include the std headers
target_compile_definitions(unit_tests PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS)
add_test(NAME unit_tests COMMAND unit_tests)
