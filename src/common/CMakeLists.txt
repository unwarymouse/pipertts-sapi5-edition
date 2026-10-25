add_library(piper_common STATIC
  utf.cpp
)
target_include_directories(piper_common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${PIPER_REPO_ROOT}/vendor")
target_link_libraries(piper_common PUBLIC piper_version advapi32 shlwapi)
