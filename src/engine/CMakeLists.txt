add_library(PiperSapi SHARED dllmain.cpp class_factory.cpp engine.cpp speak.cpp engine.rc PiperSapi.def)
target_link_libraries(PiperSapi PRIVATE piper_common sapi ole32 oleaut32 user32 shell32)
set_target_properties(PiperSapi PROPERTIES PREFIX "" OUTPUT_NAME "PiperSapi")
