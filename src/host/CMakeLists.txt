add_executable(PiperSapiHost main.cpp synth.cpp server.cpp)
target_include_directories(PiperSapiHost PRIVATE "${PIPER_LIBPIPER_DIR}/include")
target_link_libraries(PiperSapiHost PRIVATE piper_common "${PIPER_LIBPIPER_DIR}/lib/piper.lib")
target_link_options(PiperSapiHost PRIVATE /SUBSYSTEM:CONSOLE)
add_custom_command(TARGET PiperSapiHost POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${PIPER_LIBPIPER_DIR}/bin/piper.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime.dll" "${PIPER_LIBPIPER_DIR}/bin/onnxruntime_providers_shared.dll"
    "$<TARGET_FILE_DIR:PiperSapiHost>")
