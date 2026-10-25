# Piper TTS SAPI 5 Voice Implementation Plan (part 1 of 3: foundations)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ship `PiperTTS-Setup-1.0.0.exe`: an installer after which "Piper TTS" is a working voice in every Windows SAPI 5 program, with a Settings window (reachable from the Speech control panel's Settings... button) that picks the Piper voice model, speed and speaker and downloads more voices.

**Architecture:** A thin C++ COM engine DLL (`PiperSapi.dll`, built for x86 and x64; one class implementing `ISpTTSEngine`, `ISpObjectWithToken` and `ISpTokenUI`) talks over a named pipe to a 64-bit host process (`PiperSapiHost.exe`, one per voice model) that links libpiper + onnxruntime and streams 16-bit PCM at 22050 Hz back. A Win32 settings program (`PiperVoiceSettings.exe`) writes per-user settings to HKCU and manages the voices folder. Inno Setup packages everything with one bundled English voice.

**Tech Stack:** C++20, MSVC (Visual Studio 2026, toolset 14.51), CMake ≥ 3.26 + Ninja (both shipped inside Visual Studio), Windows SDK 10.0.26100 (`sapi.h`, `sapiddk.h`, `sphelper.h`), libpiper v1.8.0 (OHF-Voice/piper1-gpl, GPL v3) + onnxruntime 1.22.0, nlohmann/json 3.11.2 (vendored single header), doctest 2.4.11 (vendored single header), Python 3.10 for `build.py`, Inno Setup 6.7.3 (portable, under `tools/innosetup`).

**Spec:** `docs/superpowers/specs/2026-10-25-piper-sapi5-voice-design.md` (read sections 3.1–3.7 before each task). Research with measured SAPI and libpiper behaviour: `docs/research/01-sapi5-engine.md`, `docs/research/02-piper-and-prior-art.md`. A working raw-COM engine skeleton that registers and speaks: `research/sapi-probe/sapiprobe.cpp`. The Microsoft sample engine: `research/refs/Windows-classic-samples/Samples/Win7Samples/winui/speech/engines/samplettsengine/samplettsengine/ttsengobj.cpp`.

**Plan parts:** this file (Tasks 1–3), `2026-10-25-piper-sapi5-voice-part2.md` (Tasks 4–6: host, engine), `2026-10-25-piper-sapi5-voice-part2b.md` (Task 11, added 2026-10-25: speech text rules and volume boost; runs between Tasks 6 and 7), `2026-10-25-piper-sapi5-voice-part3.md` (Tasks 7–10: settings window with two tabs, downloader, installer, release).

## Global Constraints

- Product name in every user-visible place: **Piper TTS**. Voice token id `PiperTTS`, display name "Piper TTS", vendor "Piper (OHF-Voice)".
- Engine CLSID, fixed: `{D845E8A9-1AB1-43D1-911B-81B81F7BCD0F}`. Inno Setup AppId: `{44A89756-09F7-42AD-8D7F-9EB08FBB32F2}`.
- Install layout (spec §3): `C:\Program Files\Piper TTS\bin\x64\PiperSapi.dll`, `bin\x86\PiperSapi.dll`, `bin\PiperSapiHost.exe`, `bin\PiperVoiceSettings.exe`, `bin\piper.dll`, `bin\onnxruntime.dll`, `bin\onnxruntime_providers_shared.dll`, `bin\msvcp140.dll`, `bin\msvcp140_1.dll`, `bin\vcruntime140.dll`, `bin\vcruntime140_1.dll`, `espeak-ng-data\`, `LICENSES\`; voices in `C:\ProgramData\Piper TTS\voices\`.
- Registry: token `HKLM\SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS` in both views with values `CLSID`, `InstallDir`, `VoicesDir`, `DefaultVoice`, `809`, default; `Attributes` (Name, Vendor, Language `809;409`, Gender `Male`, Age `Adult`, Version); `UI\EngineProperties\CLSID` = engine CLSID. User settings `HKCU\Software\Piper TTS\SAPI`: `ActiveVoice` (REG_SZ), `SpeakerId` (REG_DWORD), `Speed` (REG_DWORD, signed −10..10), `NoiseScale`, `NoiseW` (REG_SZ, empty = voice default), `SentencePauseMs` (REG_DWORD, default 200), `Debug` (REG_DWORD).
- Engine output format: PCM 16-bit mono 22050 Hz, always. Rate: `length_scale = voice_default × 3^(−(Speed + rate)/10)` with each term clamped to ±10, result clamped to 0.25..4.
- Named pipe: `\\.\pipe\PiperTTS.SAPI.<session-id>.<voice-slug>`; wire protocol of spec §3.2 (`u32 length, u32 type, payload`, little-endian).
- All our binaries: static CRT (`/MT`), `/W4 /permissive- /EHsc /utf-8`, C++20, `UNICODE`. The engine DLL depends only on kernel32, user32, advapi32, ole32, oleaut32, shell32, shlwapi. Every COM entry point is wrapped in `try/catch(...)`.
- Paths handed to libpiper go through `path_for_libpiper()` (ANSI code page or 8.3 short name).
- Text goes to libpiper as UTF-8; SAPI offsets are UTF-16 code units of the fragment text.
- Blind users are a primary audience: standard Win32 controls only, every control labelled, keyboard operable.
- License: GPL v3 for the product (libpiper is GPL). Vendored MIT headers keep their notices.
- Commit after every task with a message that says what works now. Never commit `third_party/libpiper`, `downloads/`, `build/`, `dist/*.exe`, `tools/innosetup/`.

## File structure (all tasks)

```
VERSION                         1.0.0
build.py                        fetch / libpiper / build / test / stage / installer / register-dev / unregister-dev
CMakeLists.txt                  root: toolchain flags, arch detection, subdirs
src/version.h.in                version + CLSID macros (configured into build/<arch>/generated/version.h)
vendor/doctest.h, vendor/json.hpp, vendor/README.md     single-header libraries (pinned, with notices)
src/common/                     static lib piper_common (no SAPI, no libpiper):
  utf.h/.cpp                    UTF-8 <-> UTF-16
  rate_map.h                    SAPI rate + Speed -> length_scale
  protocol.h/.cpp               wire messages encode/decode
  pipe_io.h/.cpp                PipeStream: framed, overlapped named-pipe I/O with timeout + abort polling
  voice_config.h/.cpp           *.onnx.json reader
  settings.h/.cpp               HKCU user settings, HKLM token values
  paths.h/.cpp                  module dir, %LOCALAPPDATA%, directory creation, path_for_libpiper
  resample.h/.cpp               float -> int16 @ 22050 Hz, gain
  text_split.h/.cpp             sentence pieces, words, weights, proportional word offsets
  host_client.h/.cpp            connect-or-spawn the host, HELLO handshake, send/receive
  logger.h/.cpp                 tiny append logger with 1 MB rotation
src/engine/                     PiperSapi.dll (x86 + x64)
  dllmain.cpp                   DllMain, DllGetClassObject, DllCanUnloadNow, DllRegisterServer, DllUnregisterServer
  class_factory.h/.cpp          IClassFactory for the engine class
  engine.h/.cpp                 CPiperEngine: QueryInterface, ISpObjectWithToken, GetOutputFormat, ISpTokenUI
  speak.h/.cpp                  ISpTTSEngine::Speak: fragment plan + execution against the host
  PiperSapi.def, engine.rc      exports, version resource
src/host/                       PiperSapiHost.exe (x64)
  main.cpp                      args, single-instance pipe, model load, idle exit
  synth.h/.cpp                  PiperSynth: libpiper wrapper (load, synthesize with cancel)
  server.h/.cpp                 Server: connections, request queue, worker thread
src/settings/                   PiperVoiceSettings.exe (x64)
  main.cpp                      WinMain, command line, dialog launch, --selftest
  voices_model.h/.cpp           installed voices: scan, add from files, remove
  main_dialog.h/.cpp            the Settings dialog
  speak_test.h/.cpp             speaks the sample through SAPI with the Piper TTS token
  catalog.h/.cpp                voices.json parsing, slugs, deny list, URLs
  downloader.h/.cpp             WinHTTP GET with progress + MD5
  download_dialog.h/.cpp        "Get more voices" dialog
  resource.h, settings.rc, app.manifest
tests/unit/                     doctest executable unit_tests (x64 and x86)
tests/host_test/host_test.cpp   drives a real host over the pipe
tests/sapi_smoke/sapi_smoke.cpp end-to-end through SAPI (x64 and x86); needs register-dev
installer/PiperTTS.iss, installer/info-before.txt, installer/piper.ico
tools/test_installer.ps1        silent install -> checks -> silent uninstall
LICENSES/                       GPL-3.0.txt, piper1-gpl, espeak-ng, onnxruntime (MIT), bundled voice MODEL_CARD
README.md, LICENSE
```

Build trees: `build/x64`, `build/x86` (Ninja, one configuration each); `dist/stage` mirrors the install layout; `dist/PiperTTS-Setup-1.0.0.exe`.

---

### Task 1: Build skeleton, version plumbing, first common code, unit test runner

**Files:**
- Create: `VERSION`, `LICENSE`, `CMakeLists.txt`, `src/version.h.in`, `src/common/CMakeLists.txt`, `src/common/utf.h`, `src/common/utf.cpp`, `src/common/rate_map.h`, `tests/CMakeLists.txt`, `tests/unit/main.cpp`, `tests/unit/test_rate_map.cpp`, `tests/unit/test_utf.cpp`, `vendor/README.md`, `build.py`
- Downloaded by `build.py fetch`: `vendor/doctest.h`, `vendor/json.hpp` (copied from the piper1-gpl clone), `third_party/piper1-gpl/`, `downloads/...`, `tools/innosetup/`

**Interfaces:**
- Produces: `piper_sapi::to_utf8(std::wstring_view) -> std::string`, `piper_sapi::to_utf16(std::string_view) -> std::wstring`; `piper_sapi::length_scale_for(float voice_default, int speed_setting, int sapi_rate) -> float`, `piper_sapi::rate_factor(int) -> float`; CMake target `piper_common` (static) that every later target links; `piper_version` interface target providing `generated/version.h` with `PIPER_SAPI_VERSION_STRING`, `PIPER_SAPI_ENGINE_CLSID_STRING` (wide literal); `build.py` subcommands `fetch`, `libpiper`, `build`, `test`, `stage`, `installer`, `register-dev`, `unregister-dev`, `all` (later tasks fill in `stage`/`installer` details but the functions exist now).

- [ ] **Step 1: Version, licence, vendor notes**

`VERSION`:
```
1.0.0
```
`LICENSE`: the GPL v3 text. Copy it: `cp research/refs/espeak-ng/COPYING LICENSE` (that file is the unmodified GPL-3.0 text; check its first line reads `GNU GENERAL PUBLIC LICENSE` and `Version 3, 29 June 2007`).

`vendor/README.md`:
```markdown
# Vendored single-header libraries

| File | Project | Version | License | Source |
|---|---|---|---|---|
| doctest.h | doctest | 2.4.11 | MIT | https://raw.githubusercontent.com/doctest/doctest/v2.4.11/doctest/doctest.h |
| json.hpp | nlohmann/json | 3.11.2 | MIT | third_party/piper1-gpl/libpiper/include/json.hpp (the copy libpiper itself uses) |

`python build.py fetch` downloads/copies them; their SHA-256 is printed on first fetch and recorded here:
- doctest.h: (fill in after the first fetch)
- json.hpp: (fill in after the first fetch)
```

- [ ] **Step 2: Root CMake and version header**

`CMakeLists.txt`:
```cmake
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
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/CMakeLists.txt")
  add_subdirectory(src/engine)
endif()
if(PIPER_X64)
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/host/CMakeLists.txt")
    add_subdirectory(src/host)
  endif()
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/settings/CMakeLists.txt")
    add_subdirectory(src/settings)
  endif()
endif()
enable_testing()
add_subdirectory(tests)
```
(The `EXISTS` guards let the tree build before later tasks add those folders; remove them in Task 7 once every folder exists.)

`src/version.h.in`:
```c
#pragma once
#define PIPER_SAPI_VERSION_STRING "@PIPER_SAPI_VERSION@"
#define PIPER_SAPI_VERSION_WSTRING L"@PIPER_SAPI_VERSION@"
#define PIPER_SAPI_VERSION_MAJOR @PROJECT_VERSION_MAJOR@
#define PIPER_SAPI_VERSION_MINOR @PROJECT_VERSION_MINOR@
#define PIPER_SAPI_VERSION_PATCH @PROJECT_VERSION_PATCH@
#define PIPER_SAPI_ENGINE_CLSID_STRING L"@PIPER_ENGINE_CLSID@"
#define PIPER_SAPI_PRODUCT_NAME L"Piper TTS"
```

`src/common/CMakeLists.txt`:
```cmake
add_library(piper_common STATIC
  utf.cpp
)
target_include_directories(piper_common PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${PIPER_REPO_ROOT}/vendor")
target_link_libraries(piper_common PUBLIC piper_version advapi32 shlwapi)
```

`tests/CMakeLists.txt`:
```cmake
add_executable(unit_tests
  unit/main.cpp
  unit/test_rate_map.cpp
  unit/test_utf.cpp
)
target_link_libraries(unit_tests PRIVATE piper_common)
target_compile_definitions(unit_tests PRIVATE "TEST_REPO_ROOT=L\"${PIPER_REPO_ROOT}\"")
add_test(NAME unit_tests COMMAND unit_tests)
```

`tests/unit/main.cpp`:
```cpp
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>
```

- [ ] **Step 3: Write the failing tests**

`tests/unit/test_rate_map.cpp`:
```cpp
#include <doctest.h>
#include "rate_map.h"

using namespace piper_sapi;

TEST_CASE("rate 0 and speed 0 keep the voice's own length scale") {
    CHECK(length_scale_for(1.0f, 0, 0) == doctest::Approx(1.0f));
    CHECK(length_scale_for(1.2f, 0, 0) == doctest::Approx(1.2f));
}

TEST_CASE("+10 is three times faster, -10 three times slower") {
    CHECK(length_scale_for(1.0f, 0, 10) == doctest::Approx(1.0f / 3.0f));
    CHECK(length_scale_for(1.0f, 0, -10) == doctest::Approx(3.0f));
    CHECK(length_scale_for(1.0f, 10, 0) == doctest::Approx(1.0f / 3.0f));
    CHECK(rate_factor(10) == doctest::Approx(3.0f));
    CHECK(rate_factor(-10) == doctest::Approx(1.0f / 3.0f));
}

TEST_CASE("speed setting and SAPI rate add up") {
    CHECK(length_scale_for(1.0f, 5, 5) == doctest::Approx(1.0f / 3.0f));
    CHECK(length_scale_for(1.0f, -5, 5) == doctest::Approx(1.0f));
}

TEST_CASE("inputs are clamped to +-10 each and the result to 0.25..4") {
    CHECK(length_scale_for(1.0f, 0, 99) == doctest::Approx(length_scale_for(1.0f, 0, 10)));
    CHECK(length_scale_for(1.0f, 10, 10) == doctest::Approx(0.25f));
    CHECK(length_scale_for(1.4f, -10, -10) == doctest::Approx(4.0f));
}
```

`tests/unit/test_utf.cpp`:
```cpp
#include <doctest.h>
#include "utf.h"

using namespace piper_sapi;

TEST_CASE("UTF-16 to UTF-8 and back") {
    const std::wstring w = L"h\u00e9llo \u65e5\u672c \U0001F600";
    const std::string u = to_utf8(w);
    CHECK(u == "h\xC3\xA9llo \xE6\x97\xA5\xE6\x9C\xAC \xF0\x9F\x98\x80");
    CHECK(to_utf16(u) == w);
}

TEST_CASE("empty strings") {
    CHECK(to_utf8(L"").empty());
    CHECK(to_utf16("").empty());
}
```

- [ ] **Step 4: Write build.py**

`build.py` (complete; later tasks only extend `cmd_stage` and `cmd_test` where noted):
```python
#!/usr/bin/env python3
"""Build driver for Piper TTS, SAPI 5 edition (Windows, MSVC).

    python build.py fetch                  pinned inputs: onnxruntime zip, piper1-gpl v1.8.0, doctest, json.hpp, Inno Setup (portable)
    python build.py libpiper [--from DIR]  build libpiper x64 into third_party/libpiper (or copy an existing libpiper install)
    python build.py build [--debug]        configure + build build/x64 and build/x86 (Ninja + MSVC from Visual Studio)
    python build.py test [--sapi]          unit tests (x64 + x86) and the host test; --sapi adds the SAPI smoke (after register-dev)
    python build.py stage                  dist/stage in the install layout
    python build.py installer              dist/PiperTTS-Setup-<version>.exe
    python build.py register-dev           (elevated) COM-register the staged DLLs + a token pointing at dist/stage and voices/
    python build.py unregister-dev         (elevated) undo register-dev
    python build.py all                    libpiper (if missing), build, test, stage, installer
"""
from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
VERSION = (ROOT / "VERSION").read_text(encoding="utf-8").strip()
DOWNLOADS = ROOT / "downloads"
THIRD = ROOT / "third_party"
LIBPIPER = THIRD / "libpiper"
PIPER_SRC = THIRD / "piper1-gpl"
VENDOR = ROOT / "vendor"
BUILD = ROOT / "build"
DIST = ROOT / "dist"
STAGE = DIST / "stage"
TOOLS = ROOT / "tools"
ARCHES = ("x64", "x86")

ORT_VER = "1.22.0"
ORT_ZIP = DOWNLOADS / "onnxruntime" / f"onnxruntime-win-x64-{ORT_VER}.zip"
ORT_URL = f"https://github.com/microsoft/onnxruntime/releases/download/v{ORT_VER}/onnxruntime-win-x64-{ORT_VER}.zip"
ORT_SHA = "174c616efc0271194488642a72f1a514e01487da4dfe84c49296d66e40ebe0da"
PIPER_REPO = "https://github.com/OHF-Voice/piper1-gpl"
PIPER_TAG = "v1.8.0"
PIPER_COMMIT = "639388b6317fc4731e91d53da42aea68fd4166ff"
INNO_EXE = DOWNLOADS / "innosetup" / "innosetup-6.7.3.exe"
INNO_URL = "https://github.com/jrsoftware/issrc/releases/download/is-6_7_3/innosetup-6.7.3.exe"
INNO_SHA = "9c73c3bae7ed48d44112a0f48e66742c00090bdb5bef71d9d3c056c66e97b732"
ISCC = TOOLS / "innosetup" / "ISCC.exe"
DOCTEST_URL = "https://raw.githubusercontent.com/doctest/doctest/v2.4.11/doctest/doctest.h"

ENGINE_CLSID = "{D845E8A9-1AB1-43D1-911B-81B81F7BCD0F}"
TOKEN_SUBKEY = r"SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS"
BUNDLED_VOICE = "en_GB-northern_english_male-medium"
LIBPIPER_FILES = ("bin/piper.dll", "bin/onnxruntime.dll", "bin/onnxruntime_providers_shared.dll",
                  "lib/piper.lib", "include/piper.h", "espeak-ng-data/phontab")


def run(cmd, env=None, cwd=None):
    cmd = [str(c) for c in cmd]
    print("+", " ".join(cmd), flush=True)
    subprocess.check_call(cmd, env=env, cwd=str(cwd) if cwd else None)


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def download(url: str, dest: Path, sha: str | None = None):
    if dest.exists() and (sha is None or sha256(dest) == sha):
        return
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp = dest.with_name(dest.name + ".part")
    print(f"downloading {url}", flush=True)
    req = urllib.request.Request(url, headers={"User-Agent": "piper-sapi-build"})
    with urllib.request.urlopen(req) as r, open(tmp, "wb") as f:
        shutil.copyfileobj(r, f)
    got = sha256(tmp)
    if sha and got != sha:
        tmp.unlink()
        sys.exit(f"sha256 mismatch for {url}: {got}")
    tmp.replace(dest)
    print(f"  sha256 {got}")


def vswhere() -> Path:
    return Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"


def vs_path() -> Path:
    if not vswhere().exists():
        sys.exit("vswhere.exe not found: install Visual Studio with 'Desktop development with C++'")
    out = subprocess.check_output([str(vswhere()), "-latest", "-products", "*", "-requires",
                                   "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                                   "-property", "installationPath"], text=True).strip()
    if not out:
        sys.exit("no Visual Studio with the C++ x86/x64 tools found")
    return Path(out)


def vc_env(arch: str) -> dict:
    """Environment after `vcvarsall.bat <arch>`, with Visual Studio's CMake and Ninja first on PATH."""
    vs = vs_path()
    vcvars = vs / "VC" / "Auxiliary" / "Build" / "vcvarsall.bat"
    call_env = dict(os.environ)
    call_env["PATH"] = str(vswhere().parent) + ";" + call_env.get("PATH", "")   # vcvarsall runs vswhere by name
    out = subprocess.check_output(f'"{vcvars}" {arch} >nul && set', shell=True, text=True, env=call_env)
    env = {}
    for line in out.splitlines():
        key, sep, value = line.partition("=")
        if sep:
            env[key] = value
    path_key = next((k for k in env if k.upper() == "PATH"), "Path")
    cmake_dir = vs / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake" / "CMake" / "bin"
    ninja_dir = vs / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake" / "Ninja"
    env[path_key] = f"{cmake_dir};{ninja_dir};" + env.get(path_key, "")
    return env


def find_file(root: Path, name: str) -> Path:
    hit = next((p for p in root.rglob(name) if p.is_file()), None)
    if hit is None:
        sys.exit(f"{name} not found under {root}")
    return hit


def libpiper_ok() -> bool:
    return all((LIBPIPER / f).exists() for f in LIBPIPER_FILES)


def cmd_fetch(args):
    download(ORT_URL, ORT_ZIP, ORT_SHA)
    download(INNO_URL, INNO_EXE, INNO_SHA)
    download(DOCTEST_URL, VENDOR / "doctest.h")
    if not (PIPER_SRC / "libpiper" / "CMakeLists.txt").exists():
        run(["git", "clone", "--depth", "1", "--branch", PIPER_TAG, PIPER_REPO, PIPER_SRC])
    head = subprocess.check_output(["git", "-C", str(PIPER_SRC), "rev-parse", "HEAD"], text=True).strip()
    if head != PIPER_COMMIT:
        sys.exit(f"third_party/piper1-gpl is at {head}, expected {PIPER_COMMIT} ({PIPER_TAG})")
    if not (VENDOR / "json.hpp").exists():
        shutil.copy2(PIPER_SRC / "libpiper" / "include" / "json.hpp", VENDOR / "json.hpp")
        print(f"  json.hpp sha256 {sha256(VENDOR / 'json.hpp')}")
    if not ISCC.exists():
        run([INNO_EXE, "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/PORTABLE=1", f"/DIR={TOOLS / 'innosetup'}"])
    if not ISCC.exists():
        sys.exit("Inno Setup portable unpack failed: tools/innosetup/ISCC.exe missing")


def copy_libpiper_install(src: Path):
    """third_party/libpiper/{bin,lib,include,espeak-ng-data} from a libpiper `cmake --install` tree."""
    if LIBPIPER.exists():
        shutil.rmtree(LIBPIPER)
    for sub in ("bin", "lib", "include"):
        (LIBPIPER / sub).mkdir(parents=True)
    for name in ("piper.dll", "onnxruntime.dll", "onnxruntime_providers_shared.dll"):
        shutil.copy2(find_file(src, name), LIBPIPER / "bin" / name)
    shutil.copy2(find_file(src, "piper.lib"), LIBPIPER / "lib" / "piper.lib")
    shutil.copy2(find_file(src, "piper.h"), LIBPIPER / "include" / "piper.h")
    data = next((p for p in src.rglob("espeak-ng-data") if p.is_dir()), None)
    if data is None:
        sys.exit(f"espeak-ng-data not found under {src}")
    shutil.copytree(data, LIBPIPER / "espeak-ng-data")
    exe = next((p for p in src.rglob("piper_exe.exe")), None)
    if exe:
        shutil.copy2(exe, LIBPIPER / "bin" / "piper_exe.exe")
    if not libpiper_ok():
        sys.exit("third_party/libpiper is incomplete after the copy")
    for name in ("piper.dll", "onnxruntime.dll"):
        print(f"  {name} sha256 {sha256(LIBPIPER / 'bin' / name)}")


def cmd_libpiper(args):
    if args.from_dir:
        copy_libpiper_install(Path(args.from_dir))
        return
    cmd_fetch(args)
    ort_dir = BUILD / f"onnxruntime-win-x64-{ORT_VER}"
    if not (ort_dir / "lib" / "onnxruntime.dll").exists():
        BUILD.mkdir(exist_ok=True)
        with zipfile.ZipFile(ORT_ZIP) as z:
            z.extractall(BUILD)          # the zip's root folder is onnxruntime-win-x64-<ver>
    env = vc_env("x64")
    b = BUILD / "libpiper"
    inst = BUILD / "libpiper-install"
    run(["cmake", "-S", PIPER_SRC / "libpiper", "-B", b, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
         f"-DCMAKE_INSTALL_PREFIX={inst.as_posix()}", f"-DONNXRUNTIME_DIR={ort_dir.as_posix()}"], env)
    run(["cmake", "--build", b], env)
    run(["cmake", "--install", b], env)
    copy_libpiper_install(inst)


def cmd_build(args):
    if not libpiper_ok():
        sys.exit("third_party/libpiper missing: run `python build.py libpiper` (or `libpiper --from <install dir>`)")
    for need in ("doctest.h", "json.hpp"):
        if not (VENDOR / need).exists():
            sys.exit(f"vendor/{need} missing: run `python build.py fetch`")
    cfg = "Debug" if args.debug else "Release"
    for arch in ARCHES:
        env = vc_env(arch)
        b = BUILD / arch
        run(["cmake", "-S", ROOT, "-B", b, "-G", "Ninja", f"-DCMAKE_BUILD_TYPE={cfg}"], env)
        run(["cmake", "--build", b], env)


def cmd_test(args):
    for arch in ARCHES:
        run([BUILD / arch / "tests" / "unit_tests.exe"], cwd=ROOT)
    host_test = BUILD / "x64" / "tests" / "host_test.exe"
    if host_test.exists():
        run([host_test, "--host", BUILD / "x64" / "src" / "host" / "PiperSapiHost.exe",
             "--voices-dir", ROOT / "voices", "--espeak-data", LIBPIPER / "espeak-ng-data",
             "--voice", BUNDLED_VOICE], cwd=ROOT)
    if args.sapi:
        for arch in ARCHES:
            run([BUILD / arch / "tests" / "sapi_smoke.exe"], cwd=ROOT)
    print("ALL TESTS PASSED")


def vc_runtime_dlls() -> list[Path]:
    crt_dirs = sorted((vs_path() / "VC" / "Redist" / "MSVC").glob("*/x64/Microsoft.VC*.CRT"))
    if not crt_dirs:
        sys.exit("no VC redistributable CRT folder under Visual Studio's VC/Redist/MSVC")
    crt = crt_dirs[-1]
    return [crt / n for n in ("msvcp140.dll", "msvcp140_1.dll", "vcruntime140.dll", "vcruntime140_1.dll")]


def cmd_stage(args):
    if STAGE.exists():
        shutil.rmtree(STAGE)
    for sub in ("bin/x64", "bin/x86", "voices"):
        (STAGE / sub).mkdir(parents=True)
    shutil.copy2(BUILD / "x64" / "src" / "engine" / "PiperSapi.dll", STAGE / "bin" / "x64" / "PiperSapi.dll")
    shutil.copy2(BUILD / "x86" / "src" / "engine" / "PiperSapi.dll", STAGE / "bin" / "x86" / "PiperSapi.dll")
    for exe in ("src/host/PiperSapiHost.exe", "src/settings/PiperVoiceSettings.exe"):
        src = BUILD / "x64" / exe
        if src.exists():
            shutil.copy2(src, STAGE / "bin" / src.name)
    for name in ("piper.dll", "onnxruntime.dll", "onnxruntime_providers_shared.dll"):
        shutil.copy2(LIBPIPER / "bin" / name, STAGE / "bin" / name)
    for dll in vc_runtime_dlls():
        shutil.copy2(dll, STAGE / "bin" / dll.name)
    shutil.copytree(LIBPIPER / "espeak-ng-data", STAGE / "espeak-ng-data")
    if (ROOT / "LICENSES").exists():
        shutil.copytree(ROOT / "LICENSES", STAGE / "LICENSES")
    for f in (ROOT / "voices").glob(BUNDLED_VOICE + "*"):
        shutil.copy2(f, STAGE / "voices" / f.name)
    print(f"staged into {STAGE}")


def cmd_installer(args):
    if not ISCC.exists():
        sys.exit("tools/innosetup/ISCC.exe missing: run `python build.py fetch`")
    DIST.mkdir(exist_ok=True)
    run([ISCC, f"/DMyAppVersion={VERSION}", f"/DStageDir={STAGE}", f"/DOutputDir={DIST}", ROOT / "installer" / "PiperTTS.iss"])
    print(f"installer: {DIST / f'PiperTTS-Setup-{VERSION}.exe'}")


def _write_token(view_flag: int, install_dir: str, voices_dir: str):
    import winreg
    key = winreg.CreateKeyEx(winreg.HKEY_LOCAL_MACHINE, TOKEN_SUBKEY, 0, winreg.KEY_WRITE | view_flag)
    for name, value in ((None, "Piper TTS"), ("809", "Piper TTS"), ("CLSID", ENGINE_CLSID), ("InstallDir", install_dir),
                        ("VoicesDir", voices_dir), ("DefaultVoice", BUNDLED_VOICE)):
        winreg.SetValueEx(key, name, 0, winreg.REG_SZ, value)
    attrs = winreg.CreateKeyEx(key, "Attributes", 0, winreg.KEY_WRITE | view_flag)
    for name, value in (("Name", "Piper TTS"), ("Vendor", "Piper (OHF-Voice)"), ("Language", "809;409"),
                        ("Gender", "Male"), ("Age", "Adult"), ("Version", VERSION)):
        winreg.SetValueEx(attrs, name, 0, winreg.REG_SZ, value)
    ui = winreg.CreateKeyEx(key, r"UI\EngineProperties", 0, winreg.KEY_WRITE | view_flag)
    winreg.SetValueEx(ui, "CLSID", 0, winreg.REG_SZ, ENGINE_CLSID)


def _delete_tree(root, subkey: str, view_flag: int):
    import winreg
    try:
        key = winreg.OpenKeyEx(root, subkey, 0, winreg.KEY_ALL_ACCESS | view_flag)
    except FileNotFoundError:
        return
    with key:
        while True:
            try:
                child = winreg.EnumKey(key, 0)
            except OSError:
                break
            _delete_tree(key, child, view_flag)
    winreg.DeleteKeyEx(root, subkey, view_flag, 0)


def cmd_register_dev(args):
    import winreg
    for dll in ("bin/x64/PiperSapi.dll", "bin/x86/PiperSapi.dll"):
        if not (STAGE / dll).exists():
            sys.exit(f"{STAGE / dll} missing: run `python build.py stage` first")
    run([r"C:\Windows\System32\regsvr32.exe", "/s", STAGE / "bin" / "x64" / "PiperSapi.dll"])
    run([r"C:\Windows\SysWOW64\regsvr32.exe", "/s", STAGE / "bin" / "x86" / "PiperSapi.dll"])
    for view in (winreg.KEY_WOW64_64KEY, winreg.KEY_WOW64_32KEY):
        _write_token(view, str(STAGE), str(ROOT / "voices"))
    print("dev registration done: token PiperTTS -> dist/stage, voices -> voices/")


def cmd_unregister_dev(args):
    import winreg
    for view in (winreg.KEY_WOW64_64KEY, winreg.KEY_WOW64_32KEY):
        _delete_tree(winreg.HKEY_LOCAL_MACHINE, TOKEN_SUBKEY, view)
    for exe, dll in ((r"C:\Windows\System32\regsvr32.exe", "x64"), (r"C:\Windows\SysWOW64\regsvr32.exe", "x86")):
        path = STAGE / "bin" / dll / "PiperSapi.dll"
        if path.exists():
            subprocess.call([exe, "/u", "/s", str(path)])
    print("dev registration removed")


def cmd_all(args):
    if not libpiper_ok():
        cmd_libpiper(args)
    cmd_build(args)
    cmd_test(args)
    cmd_stage(args)
    cmd_installer(args)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)
    sub.add_parser("fetch").set_defaults(fn=cmd_fetch)
    lp = sub.add_parser("libpiper")
    lp.add_argument("--from", dest="from_dir", help="copy an existing libpiper install tree instead of building")
    lp.set_defaults(fn=cmd_libpiper)
    b = sub.add_parser("build")
    b.add_argument("--debug", action="store_true")
    b.set_defaults(fn=cmd_build)
    t = sub.add_parser("test")
    t.add_argument("--sapi", action="store_true", help="also run the SAPI smoke tests (needs register-dev)")
    t.set_defaults(fn=cmd_test)
    sub.add_parser("stage").set_defaults(fn=cmd_stage)
    sub.add_parser("installer").set_defaults(fn=cmd_installer)
    sub.add_parser("register-dev").set_defaults(fn=cmd_register_dev)
    sub.add_parser("unregister-dev").set_defaults(fn=cmd_unregister_dev)
    a = sub.add_parser("all")
    a.add_argument("--debug", action="store_true")
    a.add_argument("--sapi", action="store_true")
    a.set_defaults(fn=cmd_all, from_dir=None)
    args = p.parse_args()
    for name, default in (("debug", False), ("sapi", False), ("from_dir", None)):
        if not hasattr(args, name):
            setattr(args, name, default)
    args.fn(args)


if __name__ == "__main__":
    main()
```

- [ ] **Step 5: Fetch inputs and stage libpiper from the existing local build**

Run:
```bash
python build.py fetch
python build.py libpiper --from <local piper build>\native\install
```
Expected: `vendor/doctest.h` and `vendor/json.hpp` exist (sha256 printed; paste both into `vendor/README.md`); `third_party/piper1-gpl` at commit `639388b6…`; `tools/innosetup/ISCC.exe` exists; `third_party/libpiper/bin/piper.dll` sha256 `0f8c9fc4…` and `onnxruntime.dll` sha256 `579b6364…` (the hashes of the known-good local build). `third_party/libpiper` is already present on the build machine from the planning session; the command is still required to prove the path works.

- [ ] **Step 6: Run the tests to see them fail to build**

Run: `python build.py build`
Expected: FAIL, the compiler cannot find `rate_map.h` / `utf.h`.

- [ ] **Step 7: Implement utf and rate_map**

`src/common/utf.h`:
```cpp
#pragma once
#include <string>
#include <string_view>

namespace piper_sapi {
std::string to_utf8(std::wstring_view text);
std::wstring to_utf16(std::string_view utf8);
}
```
`src/common/utf.cpp`:
```cpp
#include "utf.h"
#include <windows.h>

namespace piper_sapi {

std::string to_utf8(std::wstring_view text) {
    if (text.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring to_utf16(std::string_view utf8) {
    if (utf8.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), n);
    return out;
}

} // namespace piper_sapi
```
`src/common/rate_map.h`:
```cpp
#pragma once
#include <algorithm>
#include <cmath>

namespace piper_sapi {

// SAPI rates run -10..10; the de-facto convention (RHVoice, Outloud, NaturalVoiceSAPIAdapter) is that
// +10 speaks about three times as fast and -10 a third as fast: factor = 3^(rate/10).
inline int clamp_rate(int rate) { return std::clamp(rate, -10, 10); }
inline float rate_factor(int rate) { return std::pow(3.0f, static_cast<float>(rate) / 10.0f); }

// Piper's length_scale stretches time (2.0 = twice as slow). The user's Speed setting and the program's
// own SAPI rate add up, each clamped to +-10 first; the result stays inside what the model tolerates.
inline float length_scale_for(float voice_default_length_scale, int speed_setting, int sapi_rate) {
    const int combined = clamp_rate(speed_setting) + clamp_rate(sapi_rate);
    const float scale = voice_default_length_scale / rate_factor(combined);
    return std::clamp(scale, 0.25f, 4.0f);
}

} // namespace piper_sapi
```
Note `rate_factor(20)` = 9 is reached only through the sum; `clamp_rate` is applied to each input, the 0.25..4 clamp bounds the result.

- [ ] **Step 8: Build and run the unit tests for both architectures**

Run: `python build.py build && python build.py test`
Expected: both `unit_tests.exe` runs print `[doctest] test cases: 6 | 6 passed`, then `ALL TESTS PASSED` (the host test is skipped because it does not exist yet).

- [ ] **Step 9: Commit**

```bash
git add VERSION LICENSE CMakeLists.txt build.py src tests vendor
git commit -m "Build skeleton: CMake x64+x86, build.py, utf and rate mapping with unit tests"
```

---

### Task 2: Wire protocol, pipe I/O, voice config, settings, paths, resampler

**Files:**
- Create: `src/common/protocol.h`, `src/common/protocol.cpp`, `src/common/pipe_io.h`, `src/common/pipe_io.cpp`, `src/common/voice_config.h`, `src/common/voice_config.cpp`, `src/common/settings.h`, `src/common/settings.cpp`, `src/common/paths.h`, `src/common/paths.cpp`, `src/common/resample.h`, `src/common/resample.cpp`, `src/common/logger.h`, `src/common/logger.cpp`, `tests/unit/test_protocol.cpp`, `tests/unit/test_pipe_io.cpp`, `tests/unit/test_voice_config.cpp`, `tests/unit/test_settings.cpp`, `tests/unit/test_paths.cpp`, `tests/unit/test_resample.cpp`
- Modify: `src/common/CMakeLists.txt` (add the .cpp files), `tests/CMakeLists.txt` (add the test files)

**Interfaces:**
- Consumes: `to_utf8`/`to_utf16` from Task 1.
- Produces (used by the host, the engine and the settings program):

`src/common/protocol.h`:
```cpp
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace piper_sapi::proto {

constexpr uint32_t kProtocolVersion = 1;
constexpr uint32_t kOutputSampleRate = 22050;
constexpr uint32_t kMaxPayload = 64u * 1024u * 1024u;
constexpr size_t kHeaderSize = 8;   // u32 payload_length, u32 type, little-endian

enum class MsgType : uint32_t { Hello = 1, HelloOk = 2, Error = 3, Synth = 4, Audio = 5, Done = 6,
                                Cancel = 7, Ping = 8, Pong = 9, Shutdown = 10 };
enum DoneStatus : uint32_t { kDoneOk = 0, kDoneCancelled = 1, kDoneError = 2 };
enum ErrorCode : int32_t { kErrVoiceLoad = 1, kErrBadRequest = 2, kErrSynthesis = 3, kErrShuttingDown = 4 };

struct Frame { MsgType type{}; std::vector<uint8_t> payload; };

struct HelloOk {
    uint32_t protocol_version = kProtocolVersion;
    uint32_t sample_rate_native = 0;   // the model's own rate (output is always kOutputSampleRate)
    uint32_t num_speakers = 1;
    std::string piper_version;         // "1.8.0"
    std::string voice_id;              // file stem
};
struct ErrorMsg { uint32_t request_id = 0; int32_t code = 0; std::string message; };
struct SynthRequest {
    uint32_t request_id = 0; int32_t speaker_id = 0;
    float length_scale = 1.0f; float noise_scale = 0.667f; float noise_w = 0.8f;
    uint32_t flags = 0; std::string text;   // UTF-8, one piece (normally one sentence)
};
struct AudioFrame { uint32_t request_id = 0; uint32_t chunk_index = 0; uint32_t sample_rate = kOutputSampleRate; std::vector<int16_t> pcm; };
struct DoneMsg { uint32_t request_id = 0; uint32_t status = kDoneOk; };

void put_header(uint8_t out[kHeaderSize], MsgType type, uint32_t payload_length);
bool parse_header(const uint8_t in[kHeaderSize], MsgType& type, uint32_t& payload_length);   // false: unknown type or length > kMaxPayload

std::vector<uint8_t> encode_hello();                        // u32 protocol_version
std::vector<uint8_t> encode_hello_ok(const HelloOk&);       // u32 ver, u32 rate, u32 speakers, str piper_version, str voice_id
std::vector<uint8_t> encode_error(const ErrorMsg&);         // u32 request_id, i32 code, str message
std::vector<uint8_t> encode_synth(const SynthRequest&);     // u32 id, i32 speaker, f32 ls, f32 ns, f32 nw, u32 flags, str text
std::vector<uint8_t> encode_audio(const AudioFrame&);       // u32 id, u32 chunk, u32 rate, u32 count, i16[count]
std::vector<uint8_t> encode_done(const DoneMsg&);           // u32 id, u32 status
std::vector<uint8_t> encode_cancel(uint32_t request_id);    // u32 id
// Ping, Pong and Shutdown carry an empty payload.

bool decode_hello(const std::vector<uint8_t>&, uint32_t& protocol_version);
bool decode_hello_ok(const std::vector<uint8_t>&, HelloOk&);
bool decode_error(const std::vector<uint8_t>&, ErrorMsg&);
bool decode_synth(const std::vector<uint8_t>&, SynthRequest&);
bool decode_audio(const std::vector<uint8_t>&, AudioFrame&);
bool decode_done(const std::vector<uint8_t>&, DoneMsg&);
bool decode_cancel(const std::vector<uint8_t>&, uint32_t& request_id);

} // namespace piper_sapi::proto
```
Strings are `u32 byte_length` + bytes. Decoders return false when the payload is short, has trailing bytes, or a string runs past the end.

`src/common/pipe_io.h`:
```cpp
#pragma once
#include <windows.h>
#include <functional>
#include "protocol.h"

namespace piper_sapi {

// One end of a named pipe opened with FILE_FLAG_OVERLAPPED (client: CreateFileW; server: CreateNamedPipeW).
// Byte mode. One PipeStream per handle; callers serialize write_frame themselves.
class PipeStream {
public:
    enum class ReadStatus { Ok, Timeout, Closed, Aborted };
    PipeStream() = default;
    explicit PipeStream(HANDLE pipe);                 // takes ownership of the handle
    ~PipeStream();
    PipeStream(const PipeStream&) = delete;
    PipeStream& operator=(const PipeStream&) = delete;
    PipeStream(PipeStream&& other) noexcept;          // steals handle and events, leaves `other` invalid
    PipeStream& operator=(PipeStream&& other) noexcept;   // closes the current handle first
    bool valid() const { return pipe_ != INVALID_HANDLE_VALUE; }
    HANDLE handle() const { return pipe_; }
    // Writes header + payload completely; false when the pipe is gone.
    bool write_frame(proto::MsgType type, const std::vector<uint8_t>& payload);
    // Waits up to timeout_ms (INFINITE allowed) for the first byte of a frame; after that the rest of
    // the frame is read without a timeout. should_abort, when given, is polled every 50 ms during any
    // wait and ends it with Aborted (the pending read is cancelled with CancelIoEx).
    ReadStatus read_frame(proto::Frame& out, DWORD timeout_ms, const std::function<bool()>& should_abort = {});
    void close();
private:
    ReadStatus read_exact(void* buffer, DWORD size, DWORD first_byte_timeout_ms, const std::function<bool()>& should_abort);
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    HANDLE read_event_ = nullptr;
    HANDLE write_event_ = nullptr;
};

// Server-side helper: creates one instance of the named pipe (overlapped, byte mode, duplex,
// PIPE_UNLIMITED_INSTANCES); first_instance adds FILE_FLAG_FIRST_PIPE_INSTANCE. Returns INVALID_HANDLE_VALUE
// and sets *error on failure (ERROR_ACCESS_DENIED with first_instance means another server owns the name).
HANDLE create_pipe_instance(const std::wstring& name, bool first_instance, DWORD* error);

} // namespace piper_sapi
```

`src/common/voice_config.h`:
```cpp
#pragma once
#include <filesystem>
#include <map>
#include <string>

namespace piper_sapi {

struct VoiceConfig {
    int sample_rate = 22050;
    int num_speakers = 1;
    std::map<std::string, int> speaker_id_map;   // name -> id (empty for single-speaker voices)
    std::string language_code;    // "en_GB" (missing in some old voices)
    std::string language_family;  // "en"
    std::string phoneme_type;     // "" (old voices = espeak), "espeak", "text", "pinyin", ...
    std::string espeak_voice;     // "en-gb-x-rp"
    std::string dataset;          // "northern_english_male"
    std::string quality;          // "medium"
    float length_scale = 1.0f, noise_scale = 0.667f, noise_w = 0.8f;
};

// Reads a Piper *.onnx.json. Missing optional keys keep their defaults; a missing file, invalid JSON,
// or a missing audio.sample_rate fails with a one-line error.
bool load_voice_config(const std::filesystem::path& json_path, VoiceConfig& out, std::string& error);
bool phoneme_type_supported(const std::string& phoneme_type);   // "", "espeak", "text"

} // namespace piper_sapi
```

`src/common/settings.h`:
```cpp
#pragma once
#include <windows.h>
#include <optional>
#include <string>

namespace piper_sapi {

constexpr wchar_t kUserSettingsKey[] = L"Software\\Piper TTS\\SAPI";
constexpr wchar_t kTokenKey[] = L"SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens\\PiperTTS";
constexpr wchar_t kDefaultVoiceId[] = L"en_GB-northern_english_male-medium";

struct UserSettings {
    std::wstring active_voice;          // voice id (file stem); empty = the token's DefaultVoice
    int speaker_id = 0;
    int speed = 0;                      // -10..10
    std::optional<float> noise_scale;   // nullopt = the voice config's value
    std::optional<float> noise_w;
    int sentence_pause_ms = 200;
    bool debug = false;
    bool operator==(const UserSettings&) const = default;
};

// Never fails: a missing key or value yields the defaults above. Out-of-range values are clamped
// (speed to -10..10, sentence_pause_ms to 0..5000, speaker_id to >= 0).
UserSettings load_user_settings(const wchar_t* subkey = kUserSettingsKey, HKEY root = HKEY_CURRENT_USER);
bool save_user_settings(const UserSettings& s, const wchar_t* subkey = kUserSettingsKey, HKEY root = HKEY_CURRENT_USER);
bool delete_user_settings(const wchar_t* subkey, HKEY root = HKEY_CURRENT_USER);

// Values the installer writes into the voice token (64-bit view). The engine reads them through the
// SAPI token object instead; the settings program and tests read them here.
struct MachineSettings { std::wstring install_dir, voices_dir, default_voice; };
std::optional<MachineSettings> load_machine_settings(HKEY root = HKEY_LOCAL_MACHINE, const wchar_t* token_subkey = kTokenKey);

// HKCU\Software\Microsoft\Speech\Voices\DefaultTokenId (not WOW64-redirected, one write serves both).
bool default_voice_is_piper();
bool set_default_voice_to_piper(bool enable);   // enable=false restores nothing: it deletes the value only if it points at PiperTTS

} // namespace piper_sapi
```
Registry representation: `ActiveVoice` REG_SZ; `SpeakerId`, `Speed` (stored as the DWORD bit pattern of the int), `SentencePauseMs`, `Debug` REG_DWORD; `NoiseScale`/`NoiseW` REG_SZ with `%.4g` formatting, empty string = nullopt; unparsable = nullopt.

`src/common/paths.h`:
```cpp
#pragma once
#include <windows.h>
#include <string>

namespace piper_sapi {
std::wstring module_directory(HMODULE module);   // folder containing the module, no trailing backslash
std::wstring parent_directory(const std::wstring& path);
std::wstring join_path(const std::wstring& a, const std::wstring& b);
std::wstring local_app_data_dir();               // %LOCALAPPDATA%, or %TEMP% if unset
bool ensure_directory(const std::wstring& dir);  // creates missing parents; true if it exists afterwards
bool file_exists(const std::wstring& path);
bool directory_exists(const std::wstring& path);
// What libpiper can open: its paths go through the ANSI code page. Returns the path encoded in CP_ACP when
// every character survives, else the 8.3 short form (needs the file to exist), else the lossy CP_ACP form.
std::string path_for_libpiper(const std::wstring& path);
// Named-pipe name for a voice: \\.\pipe\PiperTTS.SAPI.<session-id>.<slug>, slug = voice id with every
// character outside [A-Za-z0-9._-] replaced by '_'.
std::wstring pipe_name_for_voice(const std::wstring& voice_id);
std::wstring sanitize_voice_id(const std::wstring& voice_id);
}
```

`src/common/resample.h`:
```cpp
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace piper_sapi {
// float (-1..1) at in_rate -> 16-bit PCM at 22050 Hz. 22050: conversion only; 44100: pairwise average then
// conversion; any other rate: linear interpolation to round(count * 22050 / in_rate) samples. Clips.
std::vector<int16_t> to_pcm16_22050(const float* samples, size_t count, int in_rate);
void apply_gain(std::vector<int16_t>& pcm, float gain);    // clips to int16
}
```

`src/common/logger.h`:
```cpp
#pragma once
#include <string>

namespace piper_sapi {
// Append-only UTF-8 log with timestamps; when the file passes 1 MB it is renamed to <name>.1 (replacing an
// older .1) and a new file starts. Thread-safe. Disabled (no-op) until open() succeeds.
class Logger {
public:
    bool open(const std::wstring& path);   // creates parent folders
    void log(const char* fmt, ...);        // printf-style, one line, '\n' appended
    bool enabled() const;
};
Logger& global_log();                       // process-wide instance
}
```

- [ ] **Step 1: Write the failing tests**

`tests/unit/test_protocol.cpp`:
```cpp
#include <doctest.h>
#include "protocol.h"

using namespace piper_sapi::proto;

TEST_CASE("header round trip") {
    uint8_t h[kHeaderSize];
    put_header(h, MsgType::Audio, 1234);
    CHECK(h[0] == 0xD2); CHECK(h[1] == 0x04); CHECK(h[2] == 0); CHECK(h[3] == 0);   // 1234 little-endian
    CHECK(h[4] == 5);
    MsgType t; uint32_t n;
    REQUIRE(parse_header(h, t, n));
    CHECK(t == MsgType::Audio); CHECK(n == 1234);
    put_header(h, static_cast<MsgType>(99), 1);
    CHECK_FALSE(parse_header(h, t, n));
    put_header(h, MsgType::Ping, kMaxPayload + 1);
    CHECK_FALSE(parse_header(h, t, n));
}

TEST_CASE("synth request round trip") {
    SynthRequest in; in.request_id = 7; in.speaker_id = 3; in.length_scale = 0.8f; in.noise_scale = 0.5f;
    in.noise_w = 0.9f; in.flags = 1; in.text = "Hello, w\xC3\xB6rld.";
    SynthRequest out;
    REQUIRE(decode_synth(encode_synth(in), out));
    CHECK(out.request_id == 7); CHECK(out.speaker_id == 3); CHECK(out.length_scale == doctest::Approx(0.8f));
    CHECK(out.noise_scale == doctest::Approx(0.5f)); CHECK(out.noise_w == doctest::Approx(0.9f));
    CHECK(out.flags == 1); CHECK(out.text == in.text);
}

TEST_CASE("audio frame round trip") {
    AudioFrame in; in.request_id = 1; in.chunk_index = 2; in.pcm = {0, 1, -1, 32767, -32768};
    AudioFrame out;
    REQUIRE(decode_audio(encode_audio(in), out));
    CHECK(out.request_id == 1); CHECK(out.chunk_index == 2); CHECK(out.sample_rate == kOutputSampleRate);
    CHECK(out.pcm == in.pcm);
}

TEST_CASE("hello, hello_ok, error, done, cancel round trips") {
    uint32_t v = 0;
    REQUIRE(decode_hello(encode_hello(), v)); CHECK(v == kProtocolVersion);
    HelloOk hi; hi.sample_rate_native = 16000; hi.num_speakers = 904; hi.piper_version = "1.8.0"; hi.voice_id = "en_US-libritts_r-medium";
    HelloOk ho; REQUIRE(decode_hello_ok(encode_hello_ok(hi), ho));
    CHECK(ho.sample_rate_native == 16000); CHECK(ho.num_speakers == 904); CHECK(ho.piper_version == "1.8.0"); CHECK(ho.voice_id == hi.voice_id);
    ErrorMsg ei; ei.request_id = 5; ei.code = kErrSynthesis; ei.message = "boom";
    ErrorMsg eo; REQUIRE(decode_error(encode_error(ei), eo)); CHECK(eo.request_id == 5); CHECK(eo.code == kErrSynthesis); CHECK(eo.message == "boom");
    DoneMsg di; di.request_id = 9; di.status = kDoneCancelled;
    DoneMsg dout; REQUIRE(decode_done(encode_done(di), dout)); CHECK(dout.request_id == 9); CHECK(dout.status == kDoneCancelled);
    uint32_t id = 0; REQUIRE(decode_cancel(encode_cancel(42), id)); CHECK(id == 42);
}

TEST_CASE("malformed payloads are rejected") {
    SynthRequest r;
    CHECK_FALSE(decode_synth({}, r));
    std::vector<uint8_t> truncated = encode_synth(SynthRequest{}); truncated.pop_back();
    CHECK_FALSE(decode_synth(truncated, r));
    std::vector<uint8_t> trailing = encode_cancel(1); trailing.push_back(0);
    uint32_t id; CHECK_FALSE(decode_cancel(trailing, id));
}
```

`tests/unit/test_pipe_io.cpp` (a server and a client in one process, two threads):
```cpp
#include <doctest.h>
#include <windows.h>
#include <atomic>
#include <thread>
#include "pipe_io.h"

using namespace piper_sapi;
using namespace piper_sapi::proto;

static std::wstring unique_pipe_name() {
    return L"\\\\.\\pipe\\PiperTTS.test." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64());
}

TEST_CASE("frames travel both ways and a timeout returns Timeout") {
    const std::wstring name = unique_pipe_name();
    DWORD err = 0;
    HANDLE server_handle = create_pipe_instance(name, true, &err);
    REQUIRE(server_handle != INVALID_HANDLE_VALUE);
    // doctest assertions belong on the test thread: the server thread records its results in plain bools.
    bool srv_hello = false, srv_wrote_hello = false, srv_ping = false, srv_pong1 = false, srv_pong2 = false;
    std::thread server([&] {
        OVERLAPPED ov{}; ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        ConnectNamedPipe(server_handle, &ov);
        WaitForSingleObject(ov.hEvent, 5000);
        CloseHandle(ov.hEvent);
        PipeStream s(server_handle);
        Frame f;
        srv_hello = s.read_frame(f, 5000) == PipeStream::ReadStatus::Ok && f.type == MsgType::Hello;
        HelloOk hi; hi.sample_rate_native = 22050; hi.piper_version = "1.8.0"; hi.voice_id = "v";
        srv_wrote_hello = s.write_frame(MsgType::HelloOk, encode_hello_ok(hi));
        srv_ping = s.read_frame(f, 5000) == PipeStream::ReadStatus::Ok && f.type == MsgType::Ping;
        srv_pong1 = s.write_frame(MsgType::Pong, {});
        Sleep(400);                                                        // client times out meanwhile
        srv_pong2 = s.write_frame(MsgType::Pong, {});
    });
    HANDLE ch = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 100 && ch == INVALID_HANDLE_VALUE; ++i) {
        ch = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (ch == INVALID_HANDLE_VALUE) Sleep(20);
    }
    REQUIRE(ch != INVALID_HANDLE_VALUE);
    PipeStream c(ch);
    CHECK(c.write_frame(MsgType::Hello, encode_hello()));
    Frame f;
    REQUIRE(c.read_frame(f, 5000) == PipeStream::ReadStatus::Ok);
    HelloOk ho; REQUIRE(decode_hello_ok(f.payload, ho)); CHECK(ho.voice_id == "v");
    CHECK(c.write_frame(MsgType::Ping, {}));
    REQUIRE(c.read_frame(f, 5000) == PipeStream::ReadStatus::Ok);
    CHECK(f.type == MsgType::Pong);
    CHECK(c.read_frame(f, 100) == PipeStream::ReadStatus::Timeout);     // nothing for 400 ms
    REQUIRE(c.read_frame(f, 5000) == PipeStream::ReadStatus::Ok);       // the late Pong
    server.join();
    CHECK(srv_hello); CHECK(srv_wrote_hello); CHECK(srv_ping); CHECK(srv_pong1); CHECK(srv_pong2);
    CHECK(c.read_frame(f, 1000) == PipeStream::ReadStatus::Closed);     // server side closed
}

TEST_CASE("should_abort ends a wait with Aborted") {
    const std::wstring name = unique_pipe_name();
    DWORD err = 0;
    HANDLE server_handle = create_pipe_instance(name, true, &err);
    REQUIRE(server_handle != INVALID_HANDLE_VALUE);
    std::thread server([&] {
        OVERLAPPED ov{}; ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        ConnectNamedPipe(server_handle, &ov); WaitForSingleObject(ov.hEvent, 5000); CloseHandle(ov.hEvent);
        PipeStream s(server_handle);
        Sleep(1500);
    });
    HANDLE ch = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 100 && ch == INVALID_HANDLE_VALUE; ++i) {
        ch = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (ch == INVALID_HANDLE_VALUE) Sleep(20);
    }
    REQUIRE(ch != INVALID_HANDLE_VALUE);
    PipeStream c(ch);
    std::atomic<bool> abort{false};
    const ULONGLONG t0 = GetTickCount64();
    std::thread trigger([&] { Sleep(200); abort = true; });
    Frame f;
    CHECK(c.read_frame(f, INFINITE, [&] { return abort.load(); }) == PipeStream::ReadStatus::Aborted);
    CHECK(GetTickCount64() - t0 < 1000);
    trigger.join(); server.join();
}

TEST_CASE("a second first-instance pipe is refused") {
    const std::wstring name = unique_pipe_name();
    DWORD err = 0;
    HANDLE a = create_pipe_instance(name, true, &err);
    REQUIRE(a != INVALID_HANDLE_VALUE);
    HANDLE b = create_pipe_instance(name, true, &err);
    CHECK(b == INVALID_HANDLE_VALUE);
    CHECK(err == ERROR_ACCESS_DENIED);
    CloseHandle(a);
}
```

`tests/unit/test_voice_config.cpp`:
```cpp
#include <doctest.h>
#include <fstream>
#include "voice_config.h"

using namespace piper_sapi;

TEST_CASE("the bundled voice's config") {
    VoiceConfig c; std::string err;
    REQUIRE_MESSAGE(load_voice_config(std::filesystem::path(TEST_REPO_ROOT) / L"voices" / L"en_GB-northern_english_male-medium.onnx.json", c, err), err);
    CHECK(c.sample_rate == 22050);
    CHECK(c.num_speakers == 1);
    CHECK(c.speaker_id_map.empty());
    CHECK(c.language_code == "en_GB");
    CHECK(c.language_family == "en");
    CHECK(c.phoneme_type == "espeak");
    CHECK(c.espeak_voice == "en-gb-x-rp");
    CHECK(c.quality == "medium");
    CHECK(c.length_scale == doctest::Approx(1.0f));
    CHECK(c.noise_scale == doctest::Approx(0.667f));
    CHECK(c.noise_w == doctest::Approx(0.8f));
}

TEST_CASE("minimal and broken configs") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests";
    std::filesystem::create_directories(dir);
    { std::ofstream(dir / L"min.json") << R"({"audio":{"sample_rate":16000},"num_speakers":2,"speaker_id_map":{"a":0,"b":1}})"; }
    VoiceConfig c; std::string err;
    REQUIRE(load_voice_config(dir / L"min.json", c, err));
    CHECK(c.sample_rate == 16000); CHECK(c.num_speakers == 2); CHECK(c.speaker_id_map.at("b") == 1);
    CHECK(c.phoneme_type.empty()); CHECK(c.language_code.empty());
    { std::ofstream(dir / L"bad.json") << "{not json"; }
    CHECK_FALSE(load_voice_config(dir / L"bad.json", c, err)); CHECK_FALSE(err.empty());
    { std::ofstream(dir / L"norate.json") << R"({"num_speakers":1})"; }
    CHECK_FALSE(load_voice_config(dir / L"norate.json", c, err));
    CHECK_FALSE(load_voice_config(dir / L"missing.json", c, err));
}

TEST_CASE("phoneme types libpiper 1.8.0 can use") {
    CHECK(phoneme_type_supported("")); CHECK(phoneme_type_supported("espeak")); CHECK(phoneme_type_supported("text"));
    CHECK_FALSE(phoneme_type_supported("pinyin")); CHECK_FALSE(phoneme_type_supported("japanese"));
}
```

`tests/unit/test_settings.cpp`:
```cpp
#include <doctest.h>
#include "settings.h"

using namespace piper_sapi;
static const wchar_t* kTestKey = L"Software\\Piper TTS Test\\SAPI";

TEST_CASE("defaults when nothing is stored") {
    delete_user_settings(kTestKey);
    const UserSettings s = load_user_settings(kTestKey);
    CHECK(s.active_voice.empty()); CHECK(s.speaker_id == 0); CHECK(s.speed == 0);
    CHECK_FALSE(s.noise_scale.has_value()); CHECK_FALSE(s.noise_w.has_value());
    CHECK(s.sentence_pause_ms == 200); CHECK_FALSE(s.debug);
}

TEST_CASE("save and load round trip, including negative speed and optional floats") {
    UserSettings s; s.active_voice = L"en_US-amy-medium"; s.speaker_id = 4; s.speed = -7;
    s.noise_scale = 0.5f; s.sentence_pause_ms = 350; s.debug = true;
    REQUIRE(save_user_settings(s, kTestKey));
    const UserSettings back = load_user_settings(kTestKey);
    CHECK(back == s);
    s.noise_scale.reset(); s.noise_w = 0.333f;
    REQUIRE(save_user_settings(s, kTestKey));
    CHECK(load_user_settings(kTestKey) == s);
    delete_user_settings(kTestKey);
}

TEST_CASE("out-of-range values are clamped on load") {
    UserSettings s; s.speed = 50; s.sentence_pause_ms = 99999; s.speaker_id = -3;
    REQUIRE(save_user_settings(s, kTestKey));
    const UserSettings back = load_user_settings(kTestKey);
    CHECK(back.speed == 10); CHECK(back.sentence_pause_ms == 5000); CHECK(back.speaker_id == 0);
    delete_user_settings(kTestKey);
}
```

`tests/unit/test_paths.cpp`:
```cpp
#include <doctest.h>
#include <filesystem>
#include <fstream>
#include "paths.h"

using namespace piper_sapi;

TEST_CASE("join, parent, module directory") {
    CHECK(join_path(L"C:\\a", L"b") == L"C:\\a\\b");
    CHECK(join_path(L"C:\\a\\", L"b") == L"C:\\a\\b");
    CHECK(parent_directory(L"C:\\a\\b\\c.dll") == L"C:\\a\\b");
    const std::wstring dir = module_directory(nullptr);   // the test exe's folder
    CHECK(directory_exists(dir));
    CHECK(dir.back() != L'\\');
}

TEST_CASE("ASCII paths pass through path_for_libpiper unchanged") {
    CHECK(path_for_libpiper(L"C:\\Program Files\\Piper TTS\\voices\\a.onnx") == "C:\\Program Files\\Piper TTS\\voices\\a.onnx");
}

TEST_CASE("a path with characters outside the ANSI code page becomes its short form") {
    const auto dir = std::filesystem::temp_directory_path() / L"piper_sapi_tests" / L"\u65e5\u672c\u8a9e";
    std::filesystem::create_directories(dir);
    const auto file = dir / L"\u0e2a\u0e27\u0e31\u0e2a\u0e14\u0e35.onnx";
    { std::ofstream(file) << "x"; }
    const std::string p = path_for_libpiper(file.wstring());
    bool all_ascii = true;
    for (unsigned char ch : p) all_ascii = all_ascii && ch < 128;
    CHECK(all_ascii);
    CHECK(std::filesystem::exists(std::filesystem::path(p)));   // the short path opens the same file
}

TEST_CASE("pipe names are per session and sanitized") {
    const std::wstring n = pipe_name_for_voice(L"pt_PT-tug\u00e3o-medium");
    CHECK(n.rfind(L"\\\\.\\pipe\\PiperTTS.SAPI.", 0) == 0);
    CHECK(n.find(L"pt_PT-tug_o-medium") != std::wstring::npos);
    CHECK(sanitize_voice_id(L"a b/c") == L"a_b_c");
}
```
(If the test machine's volume has 8.3 names disabled, the short-form test cannot pass; it then has to be marked with `* doctest::skip(true)` and the reason noted in the commit message. On this machine the system volume has them enabled.)

`tests/unit/test_resample.cpp`:
```cpp
#include <doctest.h>
#include <cmath>
#include <numbers>
#include "resample.h"

using namespace piper_sapi;

static std::vector<float> sine(int rate, float hz, float seconds) {
    std::vector<float> v(static_cast<size_t>(rate * seconds));
    for (size_t i = 0; i < v.size(); ++i) v[i] = 0.5f * std::sin(2.0f * std::numbers::pi_v<float> * hz * static_cast<float>(i) / static_cast<float>(rate));
    return v;
}
static int zero_crossings(const std::vector<int16_t>& p) {
    int n = 0;
    for (size_t i = 1; i < p.size(); ++i) if ((p[i - 1] < 0) != (p[i] < 0)) ++n;
    return n;
}

TEST_CASE("22050 passes through, 16000 and 44100 land at 22050 and keep the pitch") {
    const auto s22 = sine(22050, 440.0f, 1.0f);
    const auto p22 = to_pcm16_22050(s22.data(), s22.size(), 22050);
    CHECK(p22.size() == 22050);
    CHECK(p22[0] == 0);
    const auto s16 = sine(16000, 440.0f, 1.0f);
    const auto p16 = to_pcm16_22050(s16.data(), s16.size(), 16000);
    CHECK(std::abs(static_cast<int>(p16.size()) - 22050) <= 2);
    CHECK(std::abs(zero_crossings(p16) - zero_crossings(p22)) <= 4);   // 880 crossings per second either way
    const auto s44 = sine(44100, 440.0f, 1.0f);
    const auto p44 = to_pcm16_22050(s44.data(), s44.size(), 44100);
    CHECK(p44.size() == 22050);
    CHECK(std::abs(zero_crossings(p44) - zero_crossings(p22)) <= 4);
}

TEST_CASE("conversion clips and gain scales") {
    const float loud[] = {2.0f, -2.0f, 0.5f};
    auto p = to_pcm16_22050(loud, 3, 22050);
    CHECK(p[0] == 32767); CHECK(p[1] == -32768); CHECK(p[2] == doctest::Approx(16383).epsilon(0.01));
    apply_gain(p, 0.5f);
    CHECK(p[0] == doctest::Approx(16383).epsilon(0.01));
    apply_gain(p, 4.0f);
    CHECK(p[0] == 32767);
}
```

Add every new `.cpp` to `src/common/CMakeLists.txt` and `tests/CMakeLists.txt`.

- [ ] **Step 2: Build to see the tests fail**

Run: `python build.py build`
Expected: FAIL on the missing headers.

- [ ] **Step 3: Implement protocol.cpp**

Use two small helpers inside the .cpp:
```cpp
namespace {
struct Writer {
    std::vector<uint8_t> out;
    void u32(uint32_t v) { for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i))); }
    void i32(int32_t v) { u32(static_cast<uint32_t>(v)); }
    void f32(float v) { uint32_t bits; std::memcpy(&bits, &v, 4); u32(bits); }
    void str(const std::string& s) { u32(static_cast<uint32_t>(s.size())); out.insert(out.end(), s.begin(), s.end()); }
    void i16s(const std::vector<int16_t>& v) { u32(static_cast<uint32_t>(v.size())); for (int16_t x : v) { out.push_back(static_cast<uint8_t>(x & 0xFF)); out.push_back(static_cast<uint8_t>((x >> 8) & 0xFF)); } }
};
struct Reader {
    const std::vector<uint8_t>& in; size_t pos = 0; bool ok = true;
    explicit Reader(const std::vector<uint8_t>& v) : in(v) {}
    bool need(size_t n) { if (pos + n > in.size()) ok = false; return ok; }
    uint32_t u32() { if (!need(4)) return 0; uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(in[pos + i]) << (8 * i); pos += 4; return v; }
    int32_t i32() { return static_cast<int32_t>(u32()); }
    float f32() { uint32_t b = u32(); float f = 0; std::memcpy(&f, &b, 4); return f; }
    std::string str() { uint32_t n = u32(); if (!need(n)) return {}; std::string s(reinterpret_cast<const char*>(in.data() + pos), n); pos += n; return s; }
    std::vector<int16_t> i16s() { uint32_t n = u32(); if (!ok || !need(static_cast<size_t>(n) * 2)) { ok = false; return {}; } std::vector<int16_t> v(n); for (uint32_t i = 0; i < n; ++i) { v[i] = static_cast<int16_t>(in[pos] | (in[pos + 1] << 8)); pos += 2; } return v; }
    bool done() const { return ok && pos == in.size(); }
};
}
```
Each `decode_*` builds a Reader, reads the fields in the documented order and returns `r.done()`. `parse_header` accepts types 1..10 only.

- [ ] **Step 4: Implement pipe_io.cpp**

Key points:
- Constructor creates two manual-reset events. `close()` cancels pending I/O (`CancelIoEx(pipe_, nullptr)`), closes the handle and events.
- `write_frame`: build header + payload into one buffer (header first); loop `WriteFile` with an `OVERLAPPED` using `write_event_`; on `ERROR_IO_PENDING` wait `GetOverlappedResult(..., TRUE)`; advance by bytes written until complete; any other error → false.
- `read_exact(buffer, size, first_byte_timeout_ms, should_abort)`: `DWORD got = 0; ULONGLONG start = GetTickCount64();` loop while `got < size`: `ResetEvent(read_event_)`, `OVERLAPPED ov{}; ov.hEvent = read_event_;` call `ReadFile(pipe_, buf + got, size - got, nullptr, &ov)`. If it fails with anything but `ERROR_IO_PENDING` → `Closed` (includes `ERROR_BROKEN_PIPE`, `ERROR_PIPE_NOT_CONNECTED`, `ERROR_INVALID_HANDLE`). Then wait in 50 ms steps with `WaitForSingleObject(read_event_, 50)`: on `WAIT_OBJECT_0` call `GetOverlappedResult(pipe_, &ov, &n, FALSE)` (failure → `Closed`; `n == 0` → `Closed`), `got += n`; on `WAIT_TIMEOUT`: if `should_abort && should_abort()` → `CancelIoEx(pipe_, &ov); GetOverlappedResult(pipe_, &ov, &n, TRUE); return Aborted;` else if `got == 0 && first_byte_timeout_ms != INFINITE && GetTickCount64() - start >= first_byte_timeout_ms` → cancel the same way and return `Timeout`; otherwise keep waiting. (After a cancel, bytes may have arrived: `GetOverlappedResult` reports them in `n`; a cancelled read that did transfer bytes is treated as data received, `got += n`, and the loop continues only when nothing is cancelling; for Timeout the contract says nothing had arrived, so `n` is 0.)
- `read_frame`: `uint8_t h[kHeaderSize]; st = read_exact(h, 8, timeout_ms, should_abort); if (st != Ok) return st; if (!parse_header(h, out.type, len)) return Closed;` (a corrupt header means the stream is unusable), then `out.payload.resize(len); if (len) st = read_exact(out.payload.data(), len, INFINITE, should_abort); return st;`.
- `create_pipe_instance(name, first, &err)`: `CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0), PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, PIPE_UNLIMITED_INSTANCES, 64 * 1024, 64 * 1024, 0, nullptr)`; on failure `*err = GetLastError()`.

- [ ] **Step 5: Implement voice_config.cpp, settings.cpp, paths.cpp, resample.cpp, logger.cpp**

voice_config: open the file with `std::ifstream(json_path, std::ios::binary)`; `nlohmann::json::parse(stream, nullptr, false)`; `is_discarded()` → error "invalid JSON"; read `audio.sample_rate` (required), `audio.quality`, `num_speakers`, `speaker_id_map` (object of name→int), `language.code`, `language.family`, `phoneme_type`, `espeak.voice`, `dataset`, `inference.length_scale/noise_scale/noise_w`, each guarded with `contains()` and `is_number()/is_string()/is_object()` checks (a wrong type is treated as missing, never an exception escaping: wrap the whole function body in `try/catch (const std::exception& e) { error = e.what(); return false; }`).

settings: use `RegGetValueW` for reads (`RRF_RT_REG_SZ`, `RRF_RT_REG_DWORD`) and `RegCreateKeyExW` + `RegSetValueExW` for writes; floats formatted with `swprintf(L"%.4g")` and parsed with `wcstof` (nullopt on empty or no conversion); `delete_user_settings` = `RegDeleteTreeW` on the subkey, true also when it did not exist. `load_machine_settings`: `RegOpenKeyExW(root, token_subkey, 0, KEY_READ | KEY_WOW64_64KEY, ...)`, read `InstallDir`, `VoicesDir`, `DefaultVoice`; nullopt when the key or `InstallDir` is missing. `default_voice_is_piper`: read `HKCU\Software\Microsoft\Speech\Voices` value `DefaultTokenId` and compare case-insensitively with `HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Speech\Voices\Tokens\PiperTTS`; `set_default_voice_to_piper(true)` writes that string, `(false)` deletes the value only if it currently names PiperTTS.

paths: `module_directory` = `GetModuleFileNameW` (grow the buffer until it fits) then strip the file name; `local_app_data_dir` = `SHGetKnownFolderPath(FOLDERID_LocalAppData)` (link `shell32`; add it to `piper_common`'s link list) falling back to `%TEMP%`; `ensure_directory` = `SHCreateDirectoryExW` treating `ERROR_ALREADY_EXISTS` as success; `path_for_libpiper`: `WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, ..., &used_default)`; if `!used_default` return it; else `GetShortPathNameW` (buffer `MAX_PATH * 2`); if that succeeds, convert the short path with CP_ACP again and return it when `used_default` is now false; otherwise return the lossy CP_ACP string (log at the call site). `pipe_name_for_voice`: `ProcessIdToSessionId(GetCurrentProcessId(), &session)`; name = `L"\\\\.\\pipe\\PiperTTS.SAPI." + session + L"." + sanitize_voice_id(id)`.

resample: as specified; linear interpolation: `out_count = (size_t)llround((double)count * 22050 / in_rate)`, position `src = i * (in_rate / 22050.0)`, `i0 = floor`, `frac`, clamp `i0+1` to the last sample; conversion `lrintf(clamp(x, -1, 1) * 32767)`.

logger: `open` ensures the parent folder, keeps the path, opens lazily per `log` call (`CreateFileW` with `FILE_APPEND_DATA`, `FILE_SHARE_READ | FILE_SHARE_WRITE`), checks size with `GetFileSizeEx` and rotates (`MoveFileExW(path, path + L".1", MOVEFILE_REPLACE_EXISTING)`) when over 1 MB; formats `YYYY-MM-DD HH:MM:SS.mmm [pid:tid] message\n` with `GetLocalTime`; a `std::mutex` guards everything. `global_log()` returns a function-local static.

- [ ] **Step 6: Build and run the tests**

Run: `python build.py build && python build.py test`
Expected: both architectures report `test cases: 20 | 20 passed` (6 from Task 1 + 14 new); `ALL TESTS PASSED`.

- [ ] **Step 7: Commit**

```bash
git add src/common tests
git commit -m "Common library: wire protocol, overlapped pipe I/O, voice config, settings, paths, resampler, logger"
```

---

### Task 3: Sentence pieces, words and proportional word offsets

**Files:**
- Create: `src/common/text_split.h`, `src/common/text_split.cpp`, `tests/unit/test_text_split.cpp`
- Modify: `src/common/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces:
```cpp
#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace piper_sapi {

struct TextSpan { size_t offset; size_t length; };   // UTF-16 code units, relative to the string passed in

// Per-character cost in "letters", from the Godot Piper project's measurements: a letter, mark, space,
// control or prose punctuation . , ; : ' " - ( ) ? ! costs 1; any other ASCII symbol 4; a digit 6
// (read as number words); anything else that is not a letter (symbols, emoji) 8. A low surrogate costs 0
// (its high surrogate carried the weight).
int char_weight(wchar_t c, wchar_t next = 0);
size_t text_weight(std::wstring_view text);

// Sentence pieces. A sentence ends at . ! ? U+2026 U+3002 U+FF01 U+FF1F (plus any directly following
// closing quotes/brackets/terminators) when followed by whitespace or the end, or at a line break.
// A '.' after a single letter or after Mr Mrs Ms Dr St vs etc e.g i.e No Prof Sr Jr Inc Ltd (case-
// insensitive) does not end a sentence. Pieces start at their first non-whitespace character and keep
// trailing punctuation; whitespace-only stretches produce no piece. A piece heavier than max_weight is
// cut at the last , ; : or dash within budget (keeping the punctuation with the left part), else at the
// last space, else hard; max_weight <= 0 means no cutting.
std::vector<TextSpan> split_sentences(std::wstring_view text, size_t max_weight = 200);

// Whitespace-separated words of a piece (offsets relative to the piece).
std::vector<TextSpan> split_words(std::wstring_view piece);

// One byte offset per word, spread over [0, total_bytes) in proportion to the words' weights, rounded
// down to an even number (16-bit samples), non-decreasing, first = 0. Empty words -> empty result.
std::vector<uint64_t> place_word_offsets(std::wstring_view piece, const std::vector<TextSpan>& words, uint64_t total_bytes);

} // namespace piper_sapi
```

- [ ] **Step 1: Write the failing tests**

`tests/unit/test_text_split.cpp`:
```cpp
#include <doctest.h>
#include <string>
#include "text_split.h"

using namespace piper_sapi;

static std::vector<std::wstring> pieces_of(std::wstring_view text, size_t max_weight = 200) {
    std::vector<std::wstring> out;
    for (const TextSpan& s : split_sentences(text, max_weight)) out.emplace_back(text.substr(s.offset, s.length));
    return out;
}

TEST_CASE("plain sentences") {
    CHECK(pieces_of(L"Hello world. How are you? Fine!") == std::vector<std::wstring>{L"Hello world.", L"How are you?", L"Fine!"});
    const auto spans = split_sentences(L"  Hello world.  How are you?");
    REQUIRE(spans.size() == 2);
    CHECK(spans[0].offset == 2); CHECK(spans[0].length == 12);
    CHECK(spans[1].offset == 16); CHECK(spans[1].length == 12);
}

TEST_CASE("abbreviations and single letters do not end a sentence") {
    CHECK(pieces_of(L"Dr. Smith lives at 5 St. James St. in the U.S. today.").size() == 1);
    CHECK(pieces_of(L"See e.g. the manual. Then stop.").size() == 2);
    CHECK(pieces_of(L"Item No. 5 is here. Done.").size() == 2);
}

TEST_CASE("line breaks, ellipses, quotes and CJK terminators") {
    CHECK(pieces_of(L"Line one\nLine two\r\n\r\nLine three") == std::vector<std::wstring>{L"Line one", L"Line two", L"Line three"});
    CHECK(pieces_of(L"Wait\u2026 what? \"Really?\" Yes.") == std::vector<std::wstring>{L"Wait\u2026", L"what?", L"\"Really?\"", L"Yes."});
    CHECK(pieces_of(L"\u3053\u3093\u306b\u3061\u306f\u3002\u5143\u6c17\uff1f \u306f\u3044\u3002").size() == 3);
    CHECK(pieces_of(L"Wow!!! Really?!").size() == 2);
}

TEST_CASE("no text, only whitespace, no terminator") {
    CHECK(pieces_of(L"").empty());
    CHECK(pieces_of(L"   \n ").empty());
    CHECK(pieces_of(L"no terminator at all") == std::vector<std::wstring>{L"no terminator at all"});
}

TEST_CASE("weights") {
    CHECK(char_weight(L'a') == 1); CHECK(char_weight(L' ') == 1); CHECK(char_weight(L'.') == 1); CHECK(char_weight(L'!') == 1);
    CHECK(char_weight(L'#') == 4); CHECK(char_weight(L'$') == 4); CHECK(char_weight(L'5') == 6);
    CHECK(char_weight(0x2192) == 8);            // arrow
    CHECK(char_weight(0xD83D, 0xDE00) == 8);    // emoji high surrogate
    CHECK(char_weight(0xDE00) == 0);            // its low surrogate
    CHECK(char_weight(0x00E9) == 1);            // e-acute
    CHECK(char_weight(0x201C) == 1);            // curly quote: prose punctuation
    CHECK(text_weight(L"12345") == 30);
    CHECK(text_weight(L"ab 12") == 15);
}

TEST_CASE("long sentences are cut at clause punctuation, then spaces, within the weight budget") {
    std::wstring longer;
    for (int i = 0; i < 12; ++i) longer += L"this clause has some words in it, ";
    longer += L"and it ends here.";
    const auto spans = split_sentences(longer, 100);
    REQUIRE(spans.size() >= 4);
    size_t covered = 0;
    for (size_t i = 0; i < spans.size(); ++i) {
        const std::wstring_view p = std::wstring_view(longer).substr(spans[i].offset, spans[i].length);
        CHECK(text_weight(p) <= 100);
        if (i + 1 < spans.size()) CHECK(p.back() == L',');          // cut right after the comma
        if (i > 0) CHECK(spans[i].offset >= spans[i - 1].offset + spans[i - 1].length);
        covered += spans[i].length;
    }
    CHECK(covered >= longer.size() - 2 * spans.size());             // only the separating spaces are dropped
    const std::wstring words = L"word word word word word word word word word word word word word word word word word word word word";
    for (const TextSpan& s : split_sentences(words, 40)) CHECK(text_weight(std::wstring_view(words).substr(s.offset, s.length)) <= 40);
    const std::wstring glued(300, L'x');
    const auto hard = split_sentences(glued, 100);
    CHECK(hard.size() == 3);
    CHECK(split_sentences(glued, 0).size() == 1);
}

TEST_CASE("words and proportional offsets") {
    const auto w = split_words(L"  a  bb\tccc ");
    REQUIRE(w.size() == 3);
    CHECK(w[0].offset == 2); CHECK(w[0].length == 1);
    CHECK(w[1].offset == 5); CHECK(w[1].length == 2);
    CHECK(w[2].offset == 8); CHECK(w[2].length == 3);
    const std::wstring_view eq = L"aa bb cc";
    CHECK(place_word_offsets(eq, split_words(eq), 600) == std::vector<uint64_t>{0, 200, 400});
    const std::wstring_view uneven = L"a bbb";
    CHECK(place_word_offsets(uneven, split_words(uneven), 1001) == std::vector<uint64_t>{0, 250});   // 1001*1/4 = 250.25 -> 250
    const auto odd = place_word_offsets(L"a b c", split_words(L"a b c"), 10);
    for (uint64_t o : odd) CHECK(o % 2 == 0);
    CHECK(place_word_offsets(L"", {}, 100).empty());
}
```

- [ ] **Step 2: Build to see the test fail**

Run: `python build.py build` — Expected: FAIL (missing `text_split.h`).

- [ ] **Step 3: Implement text_split.cpp**

Character classes via `GetStringTypeW(CT_CTYPE1, &c, 1, &type)`: `C1_ALPHA` → letter, `C1_DIGIT` → digit, `C1_SPACE | C1_CNTRL | C1_BLANK` → whitespace/control, `C1_PUNCT` → punctuation. Weight rules:
```cpp
int char_weight(wchar_t c, wchar_t next) {
    if (c >= 0xDC00 && c <= 0xDFFF) return 0;                 // low surrogate
    if (c >= 0xD800 && c <= 0xDBFF) return 8;                 // supplementary plane: emoji and symbols (next unused but kept for callers)
    WORD type = 0; GetStringTypeW(CT_CTYPE1, &c, 1, &type);
    if (type & C1_DIGIT) return 6;
    if (type & (C1_ALPHA | C1_SPACE | C1_CNTRL | C1_BLANK)) return 1;
    if (c < 0x80) {                                           // ASCII punctuation and symbols
        return std::wcschr(L".,;:'\"-()?!", c) ? 1 : 4;
    }
    if (type & C1_PUNCT) return 1;                            // curly quotes, dashes, ellipsis: prose punctuation
    return 8;                                                 // other symbols
}
```
Sentence scanning (indices in UTF-16 units):
```cpp
static bool is_terminator(wchar_t c) { return c == L'.' || c == L'!' || c == L'?' || c == 0x2026 || c == 0x3002 || c == 0xFF01 || c == 0xFF1F; }
static bool is_closer(wchar_t c) { return c == L'"' || c == L'\'' || c == L')' || c == L']' || c == 0x201D || c == 0x2019 || c == 0x300D; }
static bool is_space(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r' || c == 0x00A0 || c == 0x3000 || (c >= 0x2000 && c <= 0x200A); }
// true when the word ending just before index dot is a single letter or a known abbreviation
static bool abbreviation_before(std::wstring_view text, size_t dot);
```
`abbreviation_before`: walk back from `dot` over letters (and dots inside like "e.g") to the previous space or start; the word (letters only, lowercased, inner dots removed) is an abbreviation if its last letter-run has length 1 (`U.S` → `s`, `e.g` → `g`, `A`) or it is one of `mr mrs ms dr st vs etc no prof sr jr inc ltd`.

Main loop: `i` = start of the current piece (first non-space); for `j` from `i`: if `text[j]` is `\n` or `\r` → emit `[i, j)` if `j > i`, then `i` = next non-space after the break; else if `is_terminator(text[j])`: `k = j; while (k + 1 < n && (is_terminator(text[k+1]) || is_closer(text[k+1]))) ++k;` if `k + 1 == n || is_space(text[k+1])`: if `text[j] == L'.' && abbreviation_before(text, j)` → `j = k; continue;` else emit `[i, k+1)`, `i` = next non-space after `k`, `j = i - 1`; else `j = k`. After the loop emit the tail `[i, n)` trimmed of trailing whitespace if non-empty. Then cut: for every piece with `text_weight > max_weight` (and `max_weight > 0`) run `cut_piece` which scans the piece accumulating weight, remembering the last index after a `, ; :` or dash (`-`, U+2013, U+2014) and the last space; when adding the next character would exceed `max_weight`, cut at the remembered clause position if it is past the piece start, else at the last space, else right here; emitted parts start at their first non-space character and end before the trailing separator space. Repeat on the remainder.

`split_words`: runs of `!is_space(c)` (treat any `iswspace` as separator too). `place_word_offsets`: `total = Σ text_weight(word)`; `running = 0`; for each word: `off = total ? total_bytes * running / total : 0` (use unsigned 64-bit arithmetic: `total_bytes * running` fits for any realistic input), `off &= ~1ull`, push, `running += weight(word)`.

- [ ] **Step 4: Build and run**

Run: `python build.py build && python build.py test`
Expected: `test cases: 27 | 27 passed` on both architectures.

- [ ] **Step 5: Commit**

```bash
git add src/common/text_split.h src/common/text_split.cpp src/common/CMakeLists.txt tests
git commit -m "Sentence pieces, words and proportional word offsets with unit tests"
```

(Continue with part 2: `docs/superpowers/plans/2026-10-25-piper-sapi5-voice-part2.md`.)
