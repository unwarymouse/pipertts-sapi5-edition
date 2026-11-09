#!/usr/bin/env python3
"""Build driver for Piper TTS, SAPI 5 edition (Windows, MSVC).

    python build.py fetch                  pinned inputs: onnxruntime zip, piper1-gpl v1.8.0, doctest, json.hpp, Inno Setup (portable),
                                           the included voice (voices/, from Hugging Face)
    python build.py libpiper [--from DIR]  apply patches/libpiper to piper1-gpl, build libpiper x64 into third_party/libpiper
                                           (or copy an existing install tree of a patched libpiper)
    python build.py build [--debug]        configure + build build/x64 and build/x86 (Ninja + MSVC from Visual Studio)
    python build.py test [--sapi]          unit tests (x64 + x86), the host test, the libpiper test and the settings self-test
                                           (dark, then light);
                                           --sapi adds the SAPI smoke (after register-dev)
    python build.py stage                  dist/stage in the install layout
    python build.py installer              source-zip, then dist/PiperTTS-Setup-<version>.exe (which installs that zip too)
    python build.py source-zip             dist/PiperTTS-Source-<version>.zip: the committed sources (git archive HEAD)
    python build.py register-dev           (elevated) COM-register the staged DLLs + a token pointing at dist/stage and voices/
                                           (refuses while the installed product owns the token)
    python build.py unregister-dev         (elevated) undo register-dev (only a token that points at dist/stage)
    python build.py all                    libpiper (if missing), build, test, stage, source-zip, installer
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
PATCHES = ROOT / "patches" / "libpiper"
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
VOICES = ROOT / "voices"
VOICE_REVISION = "5041a7a49ae5b3a0f30e6837769eb03fdbb231bd"   # rhasspy/piper-voices commit, not the moving `main`
VOICE_URL = f"https://huggingface.co/rhasspy/piper-voices/resolve/{VOICE_REVISION}/en/en_GB/northern_english_male/medium/"
VOICE_FILES = (   # (name on Hugging Face, name in voices/, sha256); git holds the last two, never the 63 MB model
    (f"{BUNDLED_VOICE}.onnx", f"{BUNDLED_VOICE}.onnx", "57a219ae8e638873db7d18893304be5069c42868f392bb95c3ff17f0690d0689"),
    (f"{BUNDLED_VOICE}.onnx.json", f"{BUNDLED_VOICE}.onnx.json", "69557ed3d974463453e9b0c09dd99a7ed0e52b8b87b64b357dbeeb2540a97d47"),
    ("MODEL_CARD", f"{BUNDLED_VOICE}.MODEL_CARD", "75661c3a50c0ba82b32b3a438e54103d8dfe5bbe8fbb864ac687a040e79948bb"),
)
SOURCE_ZIP = DIST / f"PiperTTS-Source-{VERSION}.zip"
LIBPIPER_FILES = ("bin/piper.dll", "bin/onnxruntime.dll", "bin/onnxruntime_providers_shared.dll",
                  "lib/piper.lib", "include/piper.h", "espeak-ng-data/phontab")


def run(cmd, env=None, cwd=None):
    cmd = [str(c) for c in cmd]
    print("+", " ".join(cmd), flush=True)
    if env is not None:   # Windows finds the program on our own PATH, never on env's: resolve it against env's PATH
        path = next((v for k, v in env.items() if k.upper() == "PATH"), None)
        cmd[0] = shutil.which(cmd[0], path=path) or cmd[0]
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
    DOWNLOADS.mkdir(parents=True, exist_ok=True)
    # The partial file waits in downloads/ (git-ignored), never beside dest: voices/ is committed and staged by name.
    tmp = DOWNLOADS / (dest.name + ".part")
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
    fetch_voice()


def fetch_voice():
    """The included voice's three files into voices/, each one that is missing (the model is checked against its
    SHA-256 every time, so a damaged copy is fetched again). The .onnx.json and MODEL_CARD that git holds are left as
    they are: a checkout may have changed their line endings."""
    for remote, local, sha in VOICE_FILES:
        dest = VOICES / local
        if local.endswith(".onnx") or not dest.exists():
            download(VOICE_URL + remote, dest, sha)


def require_voice():
    if not (VOICES / f"{BUNDLED_VOICE}.onnx").exists():
        sys.exit(f"voices/{BUNDLED_VOICE}.onnx missing (git does not hold the voice model): run `python build.py fetch`")


def apply_libpiper_patches():
    """Applies patches/libpiper/*.patch to the pinned piper1-gpl checkout, each one once: a patch that reverses
    cleanly is already in the tree."""
    for patch in sorted(PATCHES.glob("*.patch")):
        git = ["git", "-C", str(PIPER_SRC), "apply", "--whitespace=nowarn"]
        if subprocess.call(git + ["--reverse", "--check", str(patch)],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) == 0:
            print(f"  {patch.name}: already applied")
            continue
        run(git + ["--check", patch])   # stops with git's own message when the checkout is not the pinned one
        run(git + [patch])
        print(f"  {patch.name}: applied")
    verify_libpiper_checkout()


def verify_libpiper_checkout():
    """Exits unless piper1-gpl's working tree is exactly the pinned commit plus patches/libpiper (LICENSES/README.txt
    and the source zip say the patches are the only change to it). The reverse check above accepts a tree that holds
    a patch and other edits too, so the tree is compared with what it must be: a temporary index made of HEAD with
    every patch applied to it, against which `git diff --quiet` sees any other change to a tracked file. Untracked
    files are not looked at: libpiper's CMake names its sources."""
    BUILD.mkdir(exist_ok=True)
    index = BUILD / "piper1-gpl-expected.index"
    env = dict(os.environ, GIT_INDEX_FILE=str(index))
    git = ["git", "-C", str(PIPER_SRC)]
    try:
        subprocess.check_call(git + ["read-tree", "HEAD"], env=env)
        for patch in sorted(PATCHES.glob("*.patch")):
            subprocess.check_call(git + ["apply", "--cached", "--whitespace=nowarn", str(patch)], env=env)
        same = subprocess.call(git + ["diff", "--quiet"], env=env) == 0
    finally:
        index.unlink(missing_ok=True)
    if not same:
        sys.exit("third_party/piper1-gpl has changes besides patches/libpiper: see them with "
                 "`git -C third_party/piper1-gpl status`; to start again from the pinned commit, run "
                 "`git -C third_party/piper1-gpl checkout -- .` and then `python build.py libpiper`")


def copy_libpiper_install(src: Path):
    """third_party/libpiper/{bin,lib,include,espeak-ng-data} from a libpiper `cmake --install` tree. The new tree is
    put together beside the old one and checked first: a bad source leaves the working third_party/libpiper alone."""
    new = THIRD / "libpiper.new"
    old = THIRD / "libpiper.old"
    if src.resolve() == new.resolve() or new.resolve() in src.resolve().parents:
        sys.exit(f"--from {src}: that is the folder this command builds its new tree in (and deletes first); "
                 "copy the install tree somewhere else and pass that")
    if new.exists():
        shutil.rmtree(new)
    for sub in ("bin", "lib", "include"):
        (new / sub).mkdir(parents=True)
    for name in ("piper.dll", "onnxruntime.dll", "onnxruntime_providers_shared.dll"):
        shutil.copy2(find_file(src, name), new / "bin" / name)
    shutil.copy2(find_file(src, "piper.lib"), new / "lib" / "piper.lib")
    shutil.copy2(find_file(src, "piper.h"), new / "include" / "piper.h")
    data = next((p for p in src.rglob("espeak-ng-data") if p.is_dir()), None)
    if data is None:
        shutil.rmtree(new)
        sys.exit(f"espeak-ng-data not found under {src}")
    shutil.copytree(data, new / "espeak-ng-data")
    exe = next((p for p in src.rglob("piper_exe.exe")), None)
    if exe:
        shutil.copy2(exe, new / "bin" / "piper_exe.exe")
    if not all((new / f).exists() for f in LIBPIPER_FILES):
        shutil.rmtree(new)
        sys.exit(f"{src} is incomplete: it lacks one of {', '.join(LIBPIPER_FILES)}")
    # The host and the tests use the patch's API (spec 3.4b): an upstream build would not link. The import library is
    # checked too, so that a patched header beside an unpatched piper.lib is refused as well.
    header_ok = "piper_synthesize_cancel" in (new / "include" / "piper.h").read_text(encoding="utf-8", errors="replace")
    if not header_ok or b"piper_synthesize_cancel" not in (new / "lib" / "piper.lib").read_bytes():
        shutil.rmtree(new)
        sys.exit(f"{src} holds an unpatched libpiper (its piper.h or piper.lib lacks piper_synthesize_cancel): "
                 "build it with `python build.py libpiper`")
    # Renamed aside first, not deleted in place: a locked file (a running test or host) makes the rename fail before
    # anything is lost, where rmtree would stop halfway through the working tree.
    if old.exists():
        shutil.rmtree(old)
    if LIBPIPER.exists():
        try:
            LIBPIPER.rename(old)
        except OSError as e:
            shutil.rmtree(new)
            sys.exit(f"third_party/libpiper is in use ({e}); close what uses its files (a test, a host) and run again")
    new.rename(LIBPIPER)
    shutil.rmtree(old, ignore_errors=True)
    for name in ("piper.dll", "onnxruntime.dll"):
        print(f"  {name} sha256 {sha256(LIBPIPER / 'bin' / name)}")


def cmd_libpiper(args):
    if args.from_dir:
        copy_libpiper_install(Path(args.from_dir))
        return
    cmd_fetch(args)
    apply_libpiper_patches()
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
    require_voice()   # the tests and the installer need it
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
    libpiper_test = BUILD / "x64" / "tests" / "libpiper_test.exe"
    if libpiper_test.exists():
        run([libpiper_test, "--voice", VOICES / f"{BUNDLED_VOICE}.onnx", "--espeak-data", LIBPIPER / "espeak-ng-data"],
            cwd=ROOT)
    settings_exe = BUILD / "x64" / "src" / "settings" / "PiperVoiceSettings.exe"
    if settings_exe.exists():
        # The self-test's voice tab checks start the staged host (on a pipe of their own): stage it when it is missing
        # or older than the build, or the stage lacks the espeak data or piper.dll.
        built_host = BUILD / "x64" / "src" / "host" / "PiperSapiHost.exe"
        staged_host = STAGE / "bin" / "PiperSapiHost.exe"
        stage_incomplete = not (STAGE / "espeak-ng-data" / "phontab").exists() or not (STAGE / "bin" / "piper.dll").exists()
        if stage_incomplete or not staged_host.exists() or (built_host.exists() and staged_host.stat().st_mtime < built_host.stat().st_mtime):
            print("staging for the settings self-test")
            cmd_stage(args)
        # Twice: driven through the dark painting (the self-test's default), and light, the default Windows look.
        for theme in ([], ["--theme", "light"]):
            rc = subprocess.call([str(settings_exe), "--selftest", "--voices-dir", str(ROOT / "voices"), "--install-dir", str(STAGE),
                                  "--settings-key", r"Software\Piper TTS Test\SAPI", *theme], timeout=240)
            run_name = "light" if theme else "dark"
            if rc != 0:
                sys.exit(f"PiperVoiceSettings --selftest ({run_name}) failed with {rc}")
            print(f"settings self-test passed ({run_name})")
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


def _retire_locked(path: Path):
    """Moves a file Windows will not delete or overwrite out of the way: a DLL that a SAPI program (NVDA, say) has
    loaded, or the running host. Windows still lets it be renamed, to <name>.old, or <name>.<n>.old while an older
    retired copy is loaded too. The next stage deletes it once nothing holds it."""
    for n in range(10):
        old = path.with_name(f"{path.name}.{n}.old" if n else f"{path.name}.old")
        try:
            old.unlink(missing_ok=True)
            path.rename(old)
            return
        except PermissionError:
            continue   # that name belongs to an older copy that is still loaded
    raise PermissionError(f"{path} is in use and cannot be moved out of the way")


def _retire_on_error(func, path, exc_info):
    """shutil.rmtree's onerror for dist/stage: a file that cannot be deleted is retired (see _retire_locked) and the
    folders holding a retired file stay; any other error is raised as before."""
    p = Path(path)
    if func is os.unlink and isinstance(exc_info[1], PermissionError):
        if p.suffix != ".old":   # a copy retired earlier that is still loaded just stays where it is
            _retire_locked(p)
    elif not (func is os.rmdir and any(p.rglob("*.old"))):
        raise exc_info[1]


def cmd_stage(args):
    require_voice()
    bias = sorted((ROOT / "data" / "bias").glob("*.json"))   # the normalization bias dictionaries (data/bias/README.md)
    if not bias:
        sys.exit("data/bias holds no *.json dictionary")
    if STAGE.exists():   # deletes everything it can, .old files left by an earlier stage included
        shutil.rmtree(STAGE, onerror=_retire_on_error)
    for sub in ("bin/x64", "bin/x86", "voices", "bias"):
        (STAGE / sub).mkdir(parents=True, exist_ok=True)
    # A PiperSapi.dll that a SAPI program still has loaded was renamed to .old just above, so these copies cannot hit it.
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
    shutil.copytree(LIBPIPER / "espeak-ng-data", STAGE / "espeak-ng-data", dirs_exist_ok=True)
    if (ROOT / "LICENSES").exists():
        shutil.copytree(ROOT / "LICENSES", STAGE / "LICENSES", dirs_exist_ok=True)
    for f in (ROOT / "voices").glob(BUNDLED_VOICE + "*"):
        shutil.copy2(f, STAGE / "voices" / f.name)
    for f in bias:   # the dictionaries only, not the README
        shutil.copy2(f, STAGE / "bias" / f.name)
    print(f"staged into {STAGE}")


def _compile_installer():
    if not ISCC.exists():
        sys.exit("tools/innosetup/ISCC.exe missing: run `python build.py fetch`")
    DIST.mkdir(exist_ok=True)
    # SourceZip: installed as {app}\source\PiperTTS-Source-<version>.zip; skipped by the setup when it is not there.
    run([ISCC, f"/DMyAppVersion={VERSION}", f"/DStageDir={STAGE}", f"/DOutputDir={DIST}", f"/DSourceZip={SOURCE_ZIP}",
         ROOT / "installer" / "PiperTTS.iss"])
    setup = DIST / f"PiperTTS-Setup-{VERSION}.exe"
    print(f"installer: {setup} ({setup.stat().st_size:,} bytes)")


def cmd_source_zip(args):
    """dist/PiperTTS-Source-<version>.zip, the source that the installer puts in {app}\\source and that goes beside
    every binary release (LICENSES/README.txt says so): the files git tracks, as committed at HEAD."""
    if not (ROOT / ".git").exists():
        print("  note: no .git here (not a git checkout): the source zip is skipped, and the installer goes without it")
        return
    DIST.mkdir(exist_ok=True)
    run(["git", "archive", "--format=zip", "-o", SOURCE_ZIP, "HEAD"], cwd=ROOT)
    if subprocess.call(["git", "diff", "--quiet", "HEAD"], cwd=str(ROOT), stderr=subprocess.DEVNULL) != 0:
        print("  note: the working tree has uncommitted changes, which are not in the source zip")
    print(f"source zip: {SOURCE_ZIP} ({SOURCE_ZIP.stat().st_size:,} bytes)")


def cmd_installer(args):
    cmd_source_zip(args)   # first: the setup installs it
    _compile_installer()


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


def _token_install_dir(view_flag: int) -> str | None:
    """InstallDir of the PiperTTS voice token in one registry view: None when there is no token, "" when the token
    has no InstallDir value."""
    import winreg
    try:
        key = winreg.OpenKeyEx(winreg.HKEY_LOCAL_MACHINE, TOKEN_SUBKEY, 0, winreg.KEY_READ | view_flag)
    except FileNotFoundError:
        return None
    with key:
        try:
            value, _ = winreg.QueryValueEx(key, "InstallDir")
        except FileNotFoundError:
            return ""
    return str(value)


def _same_path(a: str, b: Path) -> bool:
    return os.path.normcase(os.path.normpath(a)) == os.path.normcase(os.path.normpath(str(b)))


def _foreign_token_dirs() -> list[str]:
    """InstallDir of each PiperTTS token (64- and 32-bit registry views) that does not point at dist/stage."""
    import winreg
    dirs = []
    for view in (winreg.KEY_WOW64_64KEY, winreg.KEY_WOW64_32KEY):
        d = _token_install_dir(view)
        if d is not None and not (d and _same_path(d, STAGE)) and d not in dirs:
            dirs.append(d)
    return dirs


def cmd_register_dev(args):
    import winreg
    # The installed product owns the token (and the COM class) while its uninstaller sits in the folder the token
    # names: overwriting both would point the user's installed voice at the stage.
    installed = [d for d in _foreign_token_dirs() if d and (Path(d) / "unins000.exe").exists()]
    if installed:
        sys.exit(f"Piper TTS is installed in {installed[0]}: uninstall Piper TTS first (Settings > Apps), "
                 "then run register-dev again")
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
    foreign = _foreign_token_dirs()
    if foreign:   # the installed product's token, or someone else's: deleting it (or the COM class) breaks that voice
        sys.exit(f"the PiperTTS voice token points at {foreign[0] or '(no InstallDir)'}, not at {STAGE}: "
                 "it is not a dev registration, nothing was removed (to remove an installed Piper TTS, uninstall it)")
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
    sub.add_parser("source-zip").set_defaults(fn=cmd_source_zip)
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
