add_executable(PiperSapiHost main.cpp synth.cpp server.cpp)
target_include_directories(PiperSapiHost PRIVATE "${PIPER_LIBPIPER_DIR}/include")
# piper.dll is delay-loaded: PiperSynth::load loads it (and so onnxruntime.dll) itself, so a missing DLL is an error
# the client hears about instead of the loader's modal dialog and a host that never exits.
target_link_libraries(PiperSapiHost PRIVATE piper_common "${PIPER_LIBPIPER_DIR}/lib/piper.lib" delayimp)
target_link_options(PiperSapiHost PRIVATE /SUBSYSTEM:CONSOLE /DELAYLOAD:piper.dll)
add_custom_command(TARGET PiperSapiHost POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${PIPER_LIBPIPER_DIR}/bin/piper.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime_providers_shared.dll"
    "$<TARGET_FILE_DIR:PiperSapiHost>")
