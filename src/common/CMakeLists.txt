add_library(piper_common STATIC
  bias.cpp
  foreign_scripts.cpp
  host_client.cpp
  lexicon.cpp
  logger.cpp
  paths.cpp
  pipe_io.cpp
  protocol.cpp
  resample.cpp
  roman_numerals.cpp
  settings.cpp
  speak_plan.cpp
  synth_tuning.cpp
  text_rules.cpp
  text_split.cpp
  utf.cpp
  voice_config.cpp
)
target_include_directories(piper_common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${PIPER_REPO_ROOT}/vendor")
# shell32: SHGetKnownFolderPath, SHCreateDirectoryExW; ole32: CoTaskMemFree for the known-folder path;
# user32: CharUpperBuffW / CharLowerBuffW for the speech text rules
target_link_libraries(piper_common PUBLIC piper_version advapi32 shlwapi shell32 ole32 user32)
