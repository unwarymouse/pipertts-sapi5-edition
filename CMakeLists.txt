cmake_minimum_required(VERSION 3.26)
cmake_policy(SET CMP0091 NEW)   # CMAKE_MSVC_RUNTIME_LIBRARY controls /MT vs /MD
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" PIPER_SAPI_VERSION LIMIT_COUNT 1)
project(PiperSapi VERSION ${PIPER_SAPI_VERSION} LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # static CRT everywhere
add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
add_compile_options(/W4 /permissive- /EHsc /utf-8 /Zc:__cplusplus /Zc:preprocessor)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(PIPER_X64 ON)
  set(PIPER_ARCH "x64")
else()
  set(PIPER_X64 OFF)
  set(PIPER_ARCH "x86")
endif()
message(STATUS "Piper TTS SAPI ${PIPER_SAPI_VERSION}, ${PIPER_ARCH}")

set(PIPER_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(PIPER_LIBPIPER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libpiper")
set(PIPER_ENGINE_CLSID "{D845E8A9-1AB1-43D1-911B-81B81F7BCD0F}")

configure_file(src/version.h.in "${CMAKE_BINARY_DIR}/generated/version.h" @ONLY)
add_library(piper_version INTERFACE)
target_include_directories(piper_version INTERFACE "${CMAKE_BINARY_DIR}/generated")

add_subdirectory(src/common)
add_subdirectory(src/engine)
if(PIPER_X64)
  add_subdirectory(src/host)
  add_subdirectory(src/settings)
endif()
enable_testing()
add_subdirectory(tests)
