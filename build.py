#!/usr/bin/env python3
"""Build driver for Piper TTS, SAPI 5 edition (Windows, MSVC).

    python build.py fetch                  pinned inputs: onnxruntime zip, piper1-gpl v1.8.0, doctest, json.hpp, Inno Setup (portable),
                                           the included voice (voices/, from Hugging Face)
    python build.py libpiper [--from DIR]  apply patches/libpiper to piper1-gpl, build libpiper x64 into third_party/libpiper,
                                           compile its English dictionary with patches/espeak-ng
                                           (or copy an existing install tree of a patched libpiper with that dictionary)
    python build.py build [--debug]        configure + build build/x64 and build/x86 (Ninja + MSVC from Visual Studio)
    python build.py test [--sapi]          unit tests (x64 + x86), the host test, the libpiper test and the settings self-test
                                           (dark, then light);
                                           --sapi adds the SAPI smoke (after register-dev)
    python build.py bench [--quick] [--part N] [--threads N]
                                           the synthesis benchmark (spec 3.4b; not part of test or all): build/bench/bench-<stamp>.csv
                                           and a summary; --quick: the bundled voice with 1 and 4 threads only; --part: one part
                                           (1-4 by default, 5 = the arena, 6 = 1.5 against 1.4.0); --threads: T* for parts 2 and 4 without part 1
    python build.py stage                  dist/stage in the install layout
    python build.py installer              source-zip, then dist/PiperTTS-Setup-<version>.exe: two packages, the setup holds no source
    python build.py source-zip             dist/PiperTTS-Source-<version>.zip: the committed sources (git archive HEAD)
    python build.py register-dev           (elevated) COM-register the staged DLLs + a token pointing at dist/stage and voices/
                                           (refuses while the installed product owns the token)
    python build.py unregister-dev         (elevated) undo register-dev (only a token that points at dist/stage)
    python build.py all                    libpiper (if missing), build, test, stage, source-zip, installer
"""
from __future__ import annotations

import argparse
import hashlib
import json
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
DOCTEST_SHA = "44faa038e9c3f9728efbda143748d01124ea0a27f4bf78f35a15d8fab2e039fb"   # the LF file, as committed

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
# eSpeak NG as libpiper's CMakeLists.txt pins it, cloned and built by the libpiper build. Its English dictionary is
# compiled again from its sources with patches/espeak-ng applied (spec 3.4c), by the build's own espeak-ng.exe.
ESPEAK_COMMIT = "212928b394a96e8fd2096616bfd54e17845c48f6"
# Upstream's en_dict at that commit (checked 2026-11-13): the unpatched sources must compile to this very file, so the
# proof that the procedure reproduces upstream rests on these numbers, not on whatever build/libpiper-install holds.
UPSTREAM_EN_DICT_SIZE = 168_204
UPSTREAM_EN_DICT_SHA256 = "1053f74a34af38abb6fbd64b7838dacbc655a687c48ce1bb663d364a127b05de"
ESPEAK_PATCHES = ROOT / "patches" / "espeak-ng"
ESPEAK_SRC = BUILD / "libpiper" / "espeak_ng" / "src" / "espeak_ng_external"
ESPEAK_EXE = BUILD / "libpiper" / "espeak_ng" / "src" / "espeak_ng_external-build" / "src" / "espeak-ng.exe"
DICT_MANIFEST = "espeak-ng-patches.json"   # beside espeak-ng-data (not in it: the stage copies that folder whole)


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
    with urllib.request.urlopen(req, timeout=60) as r, open(tmp, "wb") as f:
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


def libpiper_state() -> str:
    """"ok", "missing" (a file of LIBPIPER_FILES is not there), "unpatched" (built without patches/libpiper: its
    piper.h has no piper_synthesize_cancel, which the host and the libpiper test need) or "dictionary" (its English
    dictionary was not compiled with patches/espeak-ng as they are now: see dictionary_problem)."""
    if not all((LIBPIPER / f).exists() for f in LIBPIPER_FILES):
        return "missing"
    header = (LIBPIPER / "include" / "piper.h").read_text(encoding="utf-8", errors="replace")
    if "piper_synthesize_cancel" not in header:
        return "unpatched"
    return "dictionary" if dictionary_problem(LIBPIPER) else "ok"


def libpiper_ok() -> bool:
    return libpiper_state() == "ok"


def require_libpiper():
    """Exits with what to do unless third_party/libpiper is a complete, patched tree with the patched dictionary."""
    state = libpiper_state()
    if state == "missing":
        sys.exit("third_party/libpiper missing: run `python build.py libpiper` (or `libpiper --from <install dir>`)")
    if state == "unpatched":
        sys.exit("third_party/libpiper was built without patches/libpiper (its piper.h has no piper_synthesize_cancel): "
                 "run `python build.py libpiper`")
    if state == "dictionary":
        sys.exit(f"third_party/libpiper's English dictionary was not compiled with patches/espeak-ng "
                 f"({dictionary_problem(LIBPIPER)}): run `python build.py libpiper`")


def espeak_patch_hashes() -> dict[str, str]:
    return {p.name: sha256(p) for p in sorted(ESPEAK_PATCHES.glob("*.patch"))}


def dictionary_problem(root: Path) -> str | None:
    """None when the install tree `root` holds a manifest (DICT_MANIFEST) written for exactly the patches now in
    patches/espeak-ng and its espeak-ng-data/en_dict is the file that manifest names; else what is wrong."""
    manifest = root / DICT_MANIFEST
    if not manifest.is_file():
        return f"{DICT_MANIFEST} is missing"
    try:
        m = json.loads(manifest.read_text(encoding="utf-8"))
        patches, en_dict_sha = m["patches"], m["en_dict_sha256"]
    except (ValueError, KeyError, TypeError) as e:
        return f"{DICT_MANIFEST} cannot be read ({e!r})"
    if patches != espeak_patch_hashes():
        return f"{DICT_MANIFEST} names other patches than patches/espeak-ng holds"
    if en_dict_sha == UPSTREAM_EN_DICT_SHA256:   # a hand-made manifest for the unpatched file (T23-M3)
        return f"{DICT_MANIFEST} names upstream's en_dict, not one compiled with patches/espeak-ng"
    en_dict = root / "espeak-ng-data" / "en_dict"
    if not en_dict.is_file() or sha256(en_dict) != en_dict_sha:
        return f"espeak-ng-data/en_dict is not the file {DICT_MANIFEST} names"
    return None


def _differing_files(a: Path, b: Path) -> list[str]:
    """The relative paths of the files that differ between two folders, or are in one of them only."""
    fa = {p.relative_to(a).as_posix() for p in a.rglob("*") if p.is_file()}
    fb = {p.relative_to(b).as_posix() for p in b.rglob("*") if p.is_file()}
    return sorted((fa ^ fb) | {f for f in fa & fb if (a / f).read_bytes() != (b / f).read_bytes()})


def compile_english_dictionary(upstream_data: Path, dest_data: Path) -> dict:
    """Puts into dest_data/en_dict the English dictionary compiled from eSpeak NG's pinned dictsource/en_* with
    patches/espeak-ng applied, and returns the manifest that records it. upstream_data is the espeak-ng-data that the
    libpiper build installed, unchanged. The sources are read from the clone's commit (git show), never from its
    working tree, which is never written: the copies are patched in a work folder under build/. The unpatched sources
    are compiled first and must give upstream_data's en_dict byte for byte, the proof that this procedure reproduces
    upstream's file, so that the shipped one differs from it by the patch alone."""
    if not ESPEAK_EXE.is_file():
        sys.exit(f"{ESPEAK_EXE} missing: the libpiper build did not build eSpeak NG's program")
    head = subprocess.check_output(["git", "-C", str(ESPEAK_SRC), "rev-parse", "HEAD"], text=True).strip()
    if head != ESPEAK_COMMIT:
        sys.exit(f"{ESPEAK_SRC} is at {head}, expected eSpeak NG {ESPEAK_COMMIT} (the commit libpiper pins)")
    patches = sorted(ESPEAK_PATCHES.glob("*.patch"))
    if not patches:
        sys.exit("patches/espeak-ng holds no *.patch")
    work = BUILD / "espeak-ng-dict"
    if work.exists():
        shutil.rmtree(work)
    (work / "dictsource").mkdir(parents=True)
    shutil.copytree(upstream_data, work / "espeak-ng-data")
    listing = subprocess.check_output(["git", "-C", str(ESPEAK_SRC), "ls-tree", "--name-only", ESPEAK_COMMIT,
                                       "dictsource/"], text=True).split()
    sources = [p for p in listing if p.startswith("dictsource/en_")]
    for path in sources:
        blob = subprocess.check_output(["git", "-C", str(ESPEAK_SRC), "show", f"{ESPEAK_COMMIT}:{path}"])
        (work / path).write_bytes(blob)
    print(f"  English dictionary sources from eSpeak NG {ESPEAK_COMMIT[:8]}: {', '.join(Path(p).name for p in sources)}")

    def compile_en():
        run([ESPEAK_EXE, f"--path={work}", "--compile=en"], cwd=work / "dictsource")

    compile_en()
    changed = _differing_files(work / "espeak-ng-data", upstream_data)
    if changed:
        sys.exit(f"compiling eSpeak NG's unpatched English sources did not reproduce the installed data ({', '.join(changed)} "
                 f"differ, in {work}): the dictionary cannot be patched by this procedure")
    unpatched = work / "espeak-ng-data" / "en_dict"
    if unpatched.stat().st_size != UPSTREAM_EN_DICT_SIZE or sha256(unpatched) != UPSTREAM_EN_DICT_SHA256:
        sys.exit(f"compiling eSpeak NG's unpatched English sources gave an en_dict of {unpatched.stat().st_size:,} bytes, "
                 f"sha256 {sha256(unpatched)}, not upstream's ({UPSTREAM_EN_DICT_SIZE:,} bytes, "
                 f"{UPSTREAM_EN_DICT_SHA256}): the dictionary cannot be patched by this procedure")
    print(f"  unpatched: en_dict is upstream's byte for byte ({UPSTREAM_EN_DICT_SIZE:,} bytes, {UPSTREAM_EN_DICT_SHA256})")
    # GIT_CEILING_DIRECTORIES: git must not find this repository above build/ and read the patch's paths against it.
    env = dict(os.environ, GIT_CEILING_DIRECTORIES=str(BUILD))
    git = ["git", "apply", "--whitespace=nowarn"]
    for patch in patches:
        before = {p: (work / p).read_bytes() for p in sources}
        # git prints why a patch does not apply; this step then ends in one sentence, not in a traceback.
        if subprocess.call(git + ["--check", str(patch)], cwd=str(work), env=env) != 0:
            sys.exit(f"patches/espeak-ng/{patch.name} does not apply to eSpeak NG {ESPEAK_COMMIT[:8]}'s English "
                     f"dictionary sources (git's message above)")
        if subprocess.call(git + [str(patch)], cwd=str(work), env=env) != 0:
            sys.exit(f"patches/espeak-ng/{patch.name} passed git apply --check but could not be applied")
        if all((work / p).read_bytes() == b for p, b in before.items()):
            sys.exit(f"{patch.name} changed none of the English dictionary sources")
        print(f"  {patch.name}: applied")
    compile_en()
    changed = _differing_files(work / "espeak-ng-data", upstream_data)
    if changed != ["en_dict"]:
        sys.exit(f"the patched English sources changed {', '.join(changed) or 'nothing'} in the data, not en_dict alone "
                 f"(in {work})")
    shutil.copy2(work / "espeak-ng-data" / "en_dict", dest_data / "en_dict")
    en_dict = dest_data / "en_dict"
    print(f"  patched: en_dict {en_dict.stat().st_size:,} bytes, sha256 {sha256(en_dict)}")
    return {"about": "espeak-ng-data/en_dict is compiled by `python build.py libpiper` from eSpeak NG's dictsource/en_* "
                     "with these patches applied; build, test and stage refuse a tree whose files differ from it",
            "espeak_ng_commit": ESPEAK_COMMIT,
            "patches": espeak_patch_hashes(),
            "en_dict_sha256": sha256(en_dict),
            "en_dict_size": en_dict.stat().st_size,
            "upstream_en_dict_sha256": sha256(upstream_data / "en_dict"),
            "upstream_en_dict_size": (upstream_data / "en_dict").stat().st_size}


def cmd_fetch(args):
    download(ORT_URL, ORT_ZIP, ORT_SHA)
    download(INNO_URL, INNO_EXE, INNO_SHA)
    if not (VENDOR / "doctest.h").exists():   # committed; a CRLF checkout of it would not match the LF hash
        download(DOCTEST_URL, VENDOR / "doctest.h", DOCTEST_SHA)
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


def copy_libpiper_install(src: Path, compile_dictionary: bool = False):
    """third_party/libpiper/{bin,lib,include,espeak-ng-data} from a libpiper `cmake --install` tree. The new tree is
    put together beside the old one and checked first: a bad source leaves the working third_party/libpiper alone.
    compile_dictionary (the build's own install tree): its en_dict is upstream's, and is replaced by the one compiled
    with patches/espeak-ng. Otherwise (--from) the tree must bring that dictionary and its manifest itself."""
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
    # The English dictionary (spec 3.4c): compiled here for the build's own tree; a --from tree brings its manifest.
    if compile_dictionary:
        try:
            manifest = compile_english_dictionary(data, new / "espeak-ng-data")
        except BaseException:
            shutil.rmtree(new, ignore_errors=True)
            raise
        (new / DICT_MANIFEST).write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    elif (data.parent / DICT_MANIFEST).is_file():
        shutil.copy2(data.parent / DICT_MANIFEST, new / DICT_MANIFEST)
    problem = dictionary_problem(new)
    if problem:
        shutil.rmtree(new)
        sys.exit(f"{src} holds no English dictionary compiled with patches/espeak-ng ({problem}): "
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
    # build/libpiper-install keeps upstream's en_dict (only third_party/libpiper gets the patched one): the step
    # compares its unpatched compile with that file again on every run.
    copy_libpiper_install(inst, compile_dictionary=True)


def cmd_build(args):
    require_libpiper()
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


def require_built(exe: Path) -> Path:
    """exe, or an exit naming it: a program the build makes is never skipped quietly."""
    if not exe.exists():
        sys.exit(f"{exe} is missing: run `python build.py build`")
    return exe


def cmd_test(args):
    # The Roman numeral word lists compiled into the engine must be what data/roman/lists.json says (spec 3.4c).
    run([sys.executable, ROOT / "tools" / "gen_roman_lists.py", "--check"], cwd=ROOT)
    require_libpiper()   # the libpiper test and the host read its espeak-ng-data
    for arch in ARCHES:
        run([BUILD / arch / "tests" / "unit_tests.exe"], cwd=ROOT)
    # Every one of them is built with x64 (tests/CMakeLists.txt): a missing one fails the run instead of being skipped.
    host_test = require_built(BUILD / "x64" / "tests" / "host_test.exe")
    if host_test:
        run([host_test, "--host", BUILD / "x64" / "src" / "host" / "PiperSapiHost.exe",
             "--voices-dir", ROOT / "voices", "--espeak-data", LIBPIPER / "espeak-ng-data",
             "--voice", BUNDLED_VOICE], cwd=ROOT)
    libpiper_test = require_built(BUILD / "x64" / "tests" / "libpiper_test.exe")
    if libpiper_test:
        run([libpiper_test, "--voice", VOICES / f"{BUNDLED_VOICE}.onnx", "--espeak-data", LIBPIPER / "espeak-ng-data"],
            cwd=ROOT)
    settings_exe = require_built(BUILD / "x64" / "src" / "settings" / "PiperVoiceSettings.exe")
    if settings_exe:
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


PROGRAMDATA_VOICES = Path(r"C:\ProgramData\Piper TTS\voices")   # read only: the installed product's voices
BENCH_CSV_FIELDS = ("part", "label", "voice", "threads", "opt", "arena", "config", "run_config", "length_scale",
                    "affinity", "priority", "text", "bytes", "median_ms", "min_ms", "audio_ms", "ratio", "load_ms",
                    "peak_mb", "end_mb", "cpu_ms", "wall_ms")


def _physical_cores() -> int | None:
    """Cores from GetLogicalProcessorInformationEx(RelationProcessorCore), or None when the call fails."""
    import ctypes
    k32 = ctypes.windll.kernel32
    size = ctypes.c_ulong(0)
    k32.GetLogicalProcessorInformationEx(0, None, ctypes.byref(size))
    buf = ctypes.create_string_buffer(size.value)
    if not size.value or not k32.GetLogicalProcessorInformationEx(0, buf, ctypes.byref(size)):
        return None
    cores, offset = 0, 0
    while offset < size.value:   # each entry starts with Relationship (DWORD) and Size (DWORD)
        cores += 1
        offset += int.from_bytes(buf.raw[offset + 4:offset + 8], "little")
    return cores


def _bench_voices() -> list[tuple[str, Path, float]]:
    """(name, model, length scale): the bundled voice at 1.0, and the user's active voice at 1.25 (their Speed -2 is a
    length scale of 1.246) when it is a model in ProgramData other than the bundled one. The registry is only read."""
    voices = [(BUNDLED_VOICE, VOICES / f"{BUNDLED_VOICE}.onnx", 1.0)]
    try:
        import winreg
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Piper TTS\SAPI") as key:
            active = str(winreg.QueryValueEx(key, "ActiveVoice")[0]).strip()
    except OSError:
        active = ""
    stem = Path(active).stem if active.lower().endswith(".onnx") else active
    if stem and stem != BUNDLED_VOICE and (PROGRAMDATA_VOICES / f"{stem}.onnx").is_file():
        voices.append((stem, PROGRAMDATA_VOICES / f"{stem}.onnx", 1.25))
    return voices


def _bench_one(writer, part: str, label: str, voice: tuple[str, Path, float], extra: list[str]) -> dict:
    """One process of piper_bench.exe: one configuration. Returns its records; writes its text records to the CSV."""
    name, model, length_scale = voice
    exe = BUILD / "x64" / "tests" / "piper_bench.exe"
    cmd = [str(exe), "--voice", str(model), "--espeak-data", str(LIBPIPER / "espeak-ng-data"),
           "--length-scale", str(length_scale), "--label", label, *extra]
    print("+", label, " ".join(extra), flush=True)
    proc = subprocess.run(cmd, capture_output=True, text=True, timeout=900)
    if proc.returncode != 0:
        raise SystemExit(f"piper_bench failed ({proc.returncode}) for {label}: {proc.stderr.strip()}")
    r = {"label": label, "voice": name, "texts": {}, "config": {}}
    for line in proc.stdout.splitlines():
        f = line.split("\t")
        if f[0] == "config":
            r["config"] = dict(x.split("=", 1) for x in f[2:])
        elif f[0] == "load_ms":
            r["load_ms"] = float(f[1])
        elif f[0] == "text":
            r["texts"][f[1]] = {"bytes": int(f[2]), "median_ms": float(f[3]), "min_ms": float(f[4]),
                                "audio_ms": float(f[5]), "ratio": float(f[6])}
        elif f[0] == "memory_mb":
            r["peak_mb"], r["end_mb"] = float(f[1]), float(f[2])
        elif f[0] == "cpu_ms":
            r["cpu_ms"], r["wall_ms"] = float(f[1]), float(f[2])
    r["score"] = sum(t["median_ms"] for t in r["texts"].values())
    r["audio"] = sum(t["audio_ms"] for t in r["texts"].values())
    c = r["config"]
    for tid, t in r["texts"].items():
        writer.writerow({"part": part, "label": label, "voice": name, "threads": c.get("threads"), "opt": c.get("opt"),
                         "arena": c.get("arena"), "config": c.get("config"), "run_config": c.get("run_config"),
                         "length_scale": c.get("length_scale"),
                         "affinity": c.get("affinity"), "priority": c.get("priority"), "text": tid, **t,
                         "load_ms": r["load_ms"], "peak_mb": r["peak_mb"], "end_mb": r["end_mb"],
                         "cpu_ms": r["cpu_ms"], "wall_ms": r["wall_ms"]})
    return r


def _bench_table(title: str, runs: list[dict], reference: dict | None):
    print(f"\n{title}")
    print(f"  {'configuration':44} {'score ms':>9} {'vs ref':>7} {'/audio':>7} {'audio ms':>9} {'load ms':>8} "
          f"{'peak MB':>8} {'end MB':>7} {'cpu/wall':>8}")
    for r in runs:
        speed = f"{reference['score'] / r['score']:.2f}x" if reference else "-"
        print(f"  {r['label']:44} {r['score']:9.0f} {speed:>7} {r['score'] / r['audio']:7.3f} {r['audio']:9.0f} "
              f"{r['load_ms']:8.0f} {r['peak_mb']:8.0f} {r['end_mb']:7.0f} {r['cpu_ms'] / r['wall_ms']:8.2f}")


def _bench_t_star(scores: dict[int, float], cores: int, name: str, what: str = "") -> int:
    """Rule 1 of spec 3.4b: the smallest of 2, 3, 4, 6, 8 (never more than the cores) whose score is within 10 % of the
    best score."""
    best = min(scores.values())
    candidates = [t for t in (2, 3, 4, 6, 8) if t <= cores and t in scores]
    within = [t for t in candidates if scores[t] <= 1.10 * best]
    if not within:   # only 1 thread is within 10 % of the best: report it and go on with the best of the others
        print("no thread count of 2 or more is within 10 % of the best score")
    if not candidates:   # a computer of one core: no count of 2 or more was measured
        candidates = [min(scores, key=lambda t: scores[t])]
    t_star = within[0] if within else min(candidates, key=lambda t: scores[t])
    print(f"\nT* = {t_star}{' ' + what if what else ''} (on {name}: best score {best:.0f} ms, T*'s "
          f"{scores[t_star]:.0f} ms)")
    return t_star


def _kill_on_close_job():
    """A job object whose processes are killed when its last handle closes (with this process, however it ends), or
    None when one cannot be created or set up. A job this process already sits in may refuse it only later, at
    AssignProcessToJobObject: the caller handles that by closing it and going on without it."""
    import ctypes
    from ctypes import wintypes

    class IoCounters(ctypes.Structure):
        _fields_ = [(n, ctypes.c_ulonglong) for n in ("ReadOperationCount", "WriteOperationCount",
                                                       "OtherOperationCount", "ReadTransferCount",
                                                       "WriteTransferCount", "OtherTransferCount")]

    class BasicLimits(ctypes.Structure):
        _fields_ = [("PerProcessUserTimeLimit", ctypes.c_longlong), ("PerJobUserTimeLimit", ctypes.c_longlong),
                    ("LimitFlags", wintypes.DWORD), ("MinimumWorkingSetSize", ctypes.c_size_t),
                    ("MaximumWorkingSetSize", ctypes.c_size_t), ("ActiveProcessLimit", wintypes.DWORD),
                    ("Affinity", ctypes.c_size_t), ("PriorityClass", wintypes.DWORD),
                    ("SchedulingClass", wintypes.DWORD)]

    class ExtendedLimits(ctypes.Structure):
        _fields_ = [("BasicLimitInformation", BasicLimits), ("IoInfo", IoCounters),
                    ("ProcessMemoryLimit", ctypes.c_size_t), ("JobMemoryLimit", ctypes.c_size_t),
                    ("PeakProcessMemoryUsed", ctypes.c_size_t), ("PeakJobMemoryUsed", ctypes.c_size_t)]

    JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE = 0x2000
    JOB_OBJECT_EXTENDED_LIMIT_INFORMATION = 9
    k32 = ctypes.windll.kernel32
    k32.CreateJobObjectW.restype = ctypes.c_void_p
    k32.CreateJobObjectW.argtypes = (ctypes.c_void_p, ctypes.c_wchar_p)
    k32.SetInformationJobObject.argtypes = (ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, wintypes.DWORD)
    k32.CloseHandle.argtypes = (ctypes.c_void_p,)
    job = k32.CreateJobObjectW(None, None)
    info = ExtendedLimits()
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
    if not job or not k32.SetInformationJobObject(job, JOB_OBJECT_EXTENDED_LIMIT_INFORMATION, ctypes.byref(info),
                                                  ctypes.sizeof(info)):
        if job:
            k32.CloseHandle(job)
        print("no job object for the load: it ends in the finally only (a hard kill of this driver would leave it)")
        return None
    return job


def _bench_part4(writer, f, bundled, logical: int, t_star: int):
    """Part 4: priority, in the upper half of the logical processors, without and with load."""
    import ctypes
    import time
    # Part 4: priority, in the upper half of the logical processors, without and with one busy process per
    # logical processor of that half. The lower half stays free for the user, whose screen reader must stay
    # responsive: the load is confined to the upper half from its first instruction (it inherits this process's
    # mask, set around its start) and is killed in the finally.
    upper = ((1 << logical) - 1) ^ ((1 << (logical // 2)) - 1)
    base = ["--threads", str(t_star), "--affinity", f"{upper:x}"]
    runs = [_bench_one(writer, "4", f"p4 upper half t{t_star} normal, idle", bundled, base + ["--priority", "normal"]),
            _bench_one(writer, "4", f"p4 upper half t{t_star} above, idle", bundled, base + ["--priority", "above"])]
    k32 = ctypes.windll.kernel32
    k32.GetCurrentProcess.restype = ctypes.c_void_p
    k32.SetProcessAffinityMask.argtypes = (ctypes.c_void_p, ctypes.c_size_t)
    k32.AssignProcessToJobObject.argtypes = (ctypes.c_void_p, ctypes.c_void_p)
    k32.CloseHandle.argtypes = (ctypes.c_void_p,)
    ntdll = ctypes.windll.ntdll   # NtResumeProcess: resumes every thread of a process Popen started suspended
    ntdll.NtResumeProcess.argtypes = (ctypes.c_void_p,)
    ntdll.NtResumeProcess.restype = ctypes.c_long
    CREATE_SUSPENDED = 0x4
    k32.GetProcessAffinityMask.argtypes = (ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t),
                                           ctypes.POINTER(ctypes.c_size_t))
    own, system = ctypes.c_size_t(0), ctypes.c_size_t(0)
    k32.GetProcessAffinityMask(k32.GetCurrentProcess(), ctypes.byref(own), ctypes.byref(system))
    load: list[subprocess.Popen] = []
    job = _kill_on_close_job()   # the load dies with this process even when a hard kill skips the finally
    try:
        if not k32.SetProcessAffinityMask(k32.GetCurrentProcess(), upper):
            print("part 4 stopped: SetProcessAffinityMask failed for the driver, so the load could not be confined")
            return
        try:
            for _ in range(logical - logical // 2):
                # Started suspended: it runs only once it is in the job and confined, so no hard kill of this
                # driver can leave it behind and it never spins outside the upper half.
                p = subprocess.Popen([sys.executable, "-c", "while True: pass"], creationflags=CREATE_SUSPENDED)
                load.append(p)
                handle = ctypes.c_void_p(int(p._handle))
                if job and not k32.AssignProcessToJobObject(job, handle):
                    # The refusal shows here, not at CreateJobObjectW: this driver sits in a job that does not
                    # allow one inside it. Go on without, the finally alone ending the load.
                    print("the load runs without a job object (this process is in a job that refuses one): it ends "
                          "in the finally only, so a hard kill of this driver would leave it running")
                    k32.CloseHandle(job)
                    job = None
                if not k32.SetProcessAffinityMask(handle, upper):
                    raise SystemExit("SetProcessAffinityMask failed for a load process")
                if ntdll.NtResumeProcess(handle) != 0:
                    raise SystemExit("NtResumeProcess failed for a load process")
        finally:
            k32.SetProcessAffinityMask(k32.GetCurrentProcess(), own.value)
        time.sleep(1.0)   # let the load reach full speed
        runs.append(_bench_one(writer, "4", f"p4 upper half t{t_star} normal, load", bundled,
                               base + ["--priority", "normal"]))
        runs.append(_bench_one(writer, "4", f"p4 upper half t{t_star} above, load", bundled,
                               base + ["--priority", "above"]))
    finally:
        for p in load:
            p.kill()
        for p in load:
            p.wait()
        if job:
            k32.CloseHandle(job)
    f.flush()
    _bench_table(f"Part 4: priority, upper half (mask {upper:x}), {logical - logical // 2} busy processes in the "
                 f"load runs, {bundled[0]} (vs ref = speed-up over normal priority idle)", runs, runs[0])


def _bench_part6(writer, f):
    """Part 6: the configuration 1.5 ships (assessment section 4) against 1.4.0's, for the bundled voice at length
    scale 1.0 and every other voice in ProgramData at 1.25; two passes interleaved (every configuration of every voice
    once, then all again), so that a drift in the machine's load falls on all of them alike."""
    shrink = ["--run-config", "memory.enable_memory_arena_shrinkage=cpu:0"]
    no_spin = ["--config", "session.intra_op.allow_spinning=0"]
    configs = (("1.4.0: t1", ["--threads", "1"]),
               ("1.5: t4 arena+shrink+no_spin", ["--threads", "4", "--arena", "1"] + shrink + no_spin),
               ("t4 arena+shrink", ["--threads", "4", "--arena", "1"] + shrink),
               ("t3 arena+shrink+no_spin", ["--threads", "3", "--arena", "1"] + shrink + no_spin))
    voices = [(BUNDLED_VOICE, VOICES / f"{BUNDLED_VOICE}.onnx", 1.0)]
    voices += [(m.stem, m, 1.25) for m in sorted(PROGRAMDATA_VOICES.glob("*.onnx")) if m.stem != BUNDLED_VOICE]
    print("part 6 voices: " + ", ".join(f"{n} at length scale {ls}" for n, _, ls in voices))
    results: dict[tuple[str, str], list[dict]] = {}
    for n in (1, 2):
        for voice in voices:
            for label, extra in configs:
                results.setdefault((voice[0], label), []).append(
                    _bench_one(writer, "6", f"p6 {voice[0]} {label} (pass {n})", voice, extra))
            f.flush()
    mean = lambda rs, key: sum(r[key] for r in rs) / len(rs)
    for voice in voices:
        print(f"\nPart 6: the configuration that ships against 1.4.0's, {voice[0]} at length scale {voice[2]} "
              f"(means of two passes)")
        print(f"  {'configuration':30} {'score ms':>9} {'pass 1':>7} {'pass 2':>7} {'speed-up':>8} {'end MB':>7} "
              f"{'peak MB':>8} {'cpu/wall':>8}")
        ref = mean(results[(voice[0], configs[0][0])], "score")
        for label, _ in configs:
            rs = results[(voice[0], label)]
            print(f"  {label:30} {mean(rs, 'score'):9.0f} {rs[0]['score']:7.0f} {rs[1]['score']:7.0f} "
                  f"{ref / mean(rs, 'score'):7.2f}x {mean(rs, 'end_mb'):7.0f} {mean(rs, 'peak_mb'):8.0f} "
                  f"{sum(r['cpu_ms'] / r['wall_ms'] for r in rs) / len(rs):8.2f}")
        old, new = results[(voice[0], configs[0][0])], results[(voice[0], configs[1][0])]
        print(f"  per text, median ms (mean of the two passes): {'1.4.0':>8} {'1.5':>8} {'audio ms':>9}")
        for tid, t in old[0]["texts"].items():
            print(f"    {tid:10} {sum(r['texts'][tid]['median_ms'] for r in old) / 2:43.1f} "
                  f"{sum(r['texts'][tid]['median_ms'] for r in new) / 2:8.1f} {t['audio_ms']:9.0f}")


def cmd_bench(args):
    """The synthesis benchmark of spec 3.4b (not a test): one piper_bench.exe process per configuration."""
    import csv
    import time
    exe = BUILD / "x64" / "tests" / "piper_bench.exe"
    if not exe.exists():
        sys.exit("build/x64/tests/piper_bench.exe missing: run `python build.py build`")
    require_voice()
    voices = _bench_voices()
    bundled = voices[0]
    short = {v[0]: "bundled" if i == 0 else "user" for i, v in enumerate(voices)}   # labels; the CSV has the names
    logical = os.cpu_count() or 1
    cores = _physical_cores() or logical
    out_dir = BUILD / "bench"
    out_dir.mkdir(parents=True, exist_ok=True)
    out = out_dir / f"bench-{time.strftime('%Y%m%d-%H%M%S')}.csv"
    parts = {args.part} if args.part else {1, 2, 3, 4}   # parts 5 and 6 run only when asked for
    print(f"{logical} logical processors, {cores} cores; voices: " +
          ", ".join(f"{n} at length scale {s}" for n, _, s in voices))
    with open(out, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=BENCH_CSV_FIELDS)
        writer.writeheader()

        # Part 1: threads, everything else as in 1.8.0.
        t_star = args.threads or 3   # parts 2 and 4 without part 1: the thread count given, or 3
        if 1 in parts:
            thread_counts = (1, 4) if args.quick else (1, 2, 3, 4, 6, 8)
            part1: dict[str, dict[int, dict]] = {}
            for voice in (voices[:1] if args.quick else voices):
                part1[voice[0]] = {t: _bench_one(writer, "1", f"p1 {short[voice[0]]} t{t}", voice,
                                                 ["--threads", str(t)]) for t in thread_counts}
                f.flush()
            for name, runs in part1.items():
                _bench_table(f"Part 1: threads, {name}", list(runs.values()), runs[1])
            if args.quick:
                print(f"\nCSV: {out}")
                return
            t_star = _bench_t_star({t: r["score"] for t, r in part1[voices[-1][0]].items()}, cores, voices[-1][0])
        elif {2, 4} & parts:
            print(f"T* = {t_star} (part 1 not run: --threads, or 3)")

        # Part 2: session options at T*, one change at a time, each against a baseline run next to it in time.
        if 2 in parts:
            options = (("opt 3", ["--opt", "3"]), ("opt 4", ["--opt", "4"]), ("arena 1", ["--arena", "1"]),
                       ("allow_spinning=0", ["--config", "session.intra_op.allow_spinning=0"]),
                       ("set_denormal_as_zero=1", ["--config", "session.set_denormal_as_zero=1"]))
            for voice in voices:
                base = ["--threads", str(t_star)]
                runs = [_bench_one(writer, "2", f"p2 {short[voice[0]]} t{t_star} baseline", voice, base)]
                runs += [_bench_one(writer, "2", f"p2 {short[voice[0]]} t{t_star} {n}", voice, base + extra)
                         for n, extra in options]
                f.flush()
                _bench_table(f"Part 2: session options at T* = {t_star}, {voice[0]} (vs ref = speed-up over the "
                             f"baseline)", runs, runs[0])

        # Parts 3 and 4 confine processes with one 64-bit affinity mask and assume alike cores; part 3's masks also
        # assume two logical processors per core or one, as on the machine the benchmark was written on.
        if logical < 8 and {3, 4} & parts:
            print("\nfewer than 8 logical processors: parts 3 and 4 skipped")
            parts = parts - {3, 4}
        if logical > 64 and {3, 4} & parts:
            print("\nmore than 64 logical processors (more than one processor group): parts 3 and 4 skipped")
            parts = parts - {3, 4}

        # Part 3: small CPUs: the process confined to 2 and to 4 cores (the first logical processors).
        if 3 in parts:
            smt = logical >= 2 * cores
            for n_cores, mask in ((2, 0xF if smt else 0x3), (4, 0xFF if smt else 0xF)):
                runs = [_bench_one(writer, "3", f"p3 {n_cores} cores (mask {mask:x}) t{t}", bundled,
                                   ["--threads", str(t), "--affinity", f"{mask:x}"]) for t in (1, 2, 4)]
                f.flush()
                _bench_table(f"Part 3: confined to {n_cores} cores, {bundled[0]}", runs, runs[0])

        if 4 in parts:
            _bench_part4(writer, f, bundled, logical, t_star)

        # Part 5: the CPU memory arena, its shrinkage after each run, and the thread curve with the arena on.
        if 5 in parts:
            arena = ["--arena", "1"]
            shrink = ["--run-config", "memory.enable_memory_arena_shrinkage=cpu:0"]
            no_spin = ["--config", "session.intra_op.allow_spinning=0"]
            curves: dict[str, dict[int, float]] = {}
            for voice in voices:
                s = short[voice[0]]
                steps = (("baseline", []), ("arena", arena), ("arena+shrink", arena + shrink),
                         ("arena+shrink+no_spin", arena + shrink + no_spin), ("arena+no_spin", arena + no_spin))
                runs = [_bench_one(writer, "5", f"p5 {s} t3 {n}", voice, ["--threads", "3"] + extra)
                        for n, extra in steps]
                f.flush()
                _bench_table(f"Part 5: the arena at 3 threads, {voice[0]} (vs ref = speed-up over the baseline)",
                             runs, runs[0])
                # The curve's 3-thread run repeats the sequence's arena+shrink run: its own label tells them apart
                curve = {t: _bench_one(writer, "5", f"p5 {s} t{t} arena+shrink" + (" (curve)" if t == 3 else ""),
                                       voice, ["--threads", str(t)] + arena + shrink) for t in (1, 2, 3, 4, 6, 8)}
                cross = [_bench_one(writer, "5", f"p5 {s} t{t} arena (cross-check)", voice,
                                    ["--threads", str(t)] + arena) for t in (3, 4)]
                f.flush()
                _bench_table(f"Part 5: threads with arena and shrinkage, {voice[0]} (vs ref = speed-up over 1 thread)",
                             list(curve.values()) + cross, curve[1])
                curves[voice[0]] = {t: r["score"] for t, r in curve.items()}
            _bench_t_star(curves[voices[-1][0]], cores, voices[-1][0], "with arena and shrinkage")

        if 6 in parts:
            _bench_part6(writer, f)
    print(f"\nCSV: {out}")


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
    require_libpiper()   # the stage ships its espeak-ng-data
    require_voice()
    bias = sorted((ROOT / "data" / "bias").glob("*.json"))   # the normalization bias dictionaries (data/bias/README.md)
    if not bias:
        sys.exit("data/bias holds no *.json dictionary")
    if STAGE.exists():   # deletes everything it can, .old files left by an earlier stage included
        if sys.version_info >= (3, 12):
            shutil.rmtree(STAGE, onexc=lambda func, path, exc: _retire_on_error(func, path, (type(exc), exc, None)))
        else:
            shutil.rmtree(STAGE, onerror=_retire_on_error)
    for sub in ("bin/x64", "bin/x86", "voices", "bias"):
        (STAGE / sub).mkdir(parents=True, exist_ok=True)
    # A PiperSapi.dll that a SAPI program still has loaded was renamed to .old just above, so these copies cannot hit it.
    shutil.copy2(BUILD / "x64" / "src" / "engine" / "PiperSapi.dll", STAGE / "bin" / "x64" / "PiperSapi.dll")
    shutil.copy2(BUILD / "x86" / "src" / "engine" / "PiperSapi.dll", STAGE / "bin" / "x86" / "PiperSapi.dll")
    for exe in ("src/host/PiperSapiHost.exe", "src/settings/PiperVoiceSettings.exe"):
        src = require_built(BUILD / "x64" / exe)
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
    # The setup holds the stage only; the source zip goes beside it as a package of its own (from 1.7.2).
    run([ISCC, f"/DMyAppVersion={VERSION}", f"/DStageDir={STAGE}", f"/DOutputDir={DIST}",
         ROOT / "installer" / "PiperTTS.iss"])
    setup = DIST / f"PiperTTS-Setup-{VERSION}.exe"
    print(f"installer: {setup} ({setup.stat().st_size:,} bytes)")


def cmd_source_zip(args):
    """dist/PiperTTS-Source-<version>.zip, the source that goes beside every binary release as a package of its own
    (LICENSES/README.txt says so; the setup does not hold it): the files git tracks, as committed at HEAD."""
    if not (ROOT / ".git").exists():
        print("  note: no .git here (not a git checkout): the source zip is skipped")
        return
    refuse_released_package()   # `source-zip` on its own would write over a released version's zip as well
    # The zip is named for the working tree's VERSION and holds HEAD's files: with VERSION raised and not committed it
    # would be this version's source by name and the last one's by content.
    head = subprocess.run(["git", "show", "HEAD:VERSION"], cwd=str(ROOT), capture_output=True, text=True)
    if head.returncode == 0 and head.stdout.strip() != VERSION:
        sys.exit(f"VERSION is {VERSION} but the last commit's is {head.stdout.strip()}: the source zip is made from the "
                 "last commit, so commit first")
    DIST.mkdir(exist_ok=True)
    run(["git", "archive", "--format=zip", "-o", SOURCE_ZIP, "HEAD"], cwd=ROOT)
    print(f"source zip: {SOURCE_ZIP} ({SOURCE_ZIP.stat().st_size:,} bytes)")
    warn_uncommitted()


def warn_uncommitted():
    """Says so when the working tree differs from HEAD (changed or untracked files): the binaries are built from the
    working tree and the source zip from HEAD, so such a package must not be released."""
    status = subprocess.run(["git", "status", "--porcelain"], cwd=str(ROOT), capture_output=True, text=True)
    if status.returncode == 0 and status.stdout.strip():
        print(f"  WARNING: {len(status.stdout.splitlines())} uncommitted or untracked file(s) are not in the source zip: "
              "it is not the source of these binaries. Commit and build again before releasing.")


def require_staged_dictionary():
    """Exits with what to do unless dist/stage ships the English dictionary that third_party/libpiper's manifest names
    (size and SHA-256): a stage made before the dictionary step, or by hand, would package another en_dict."""
    require_libpiper()
    m = json.loads((LIBPIPER / DICT_MANIFEST).read_text(encoding="utf-8"))
    staged = STAGE / "espeak-ng-data" / "en_dict"
    if not staged.is_file():
        sys.exit(f"{staged.relative_to(ROOT).as_posix()} is missing: run `python build.py stage` before `installer`")
    if staged.stat().st_size != m["en_dict_size"] or sha256(staged) != m["en_dict_sha256"]:
        sys.exit(f"{staged.relative_to(ROOT).as_posix()} ({staged.stat().st_size:,} bytes, sha256 {sha256(staged)}) "
                 f"is not the English dictionary third_party/libpiper/{DICT_MANIFEST} names "
                 f"({m['en_dict_size']:,} bytes, {m['en_dict_sha256']}): "
                 "run `python build.py stage` before `installer`")


def refuse_released_package():
    """Exits when dist/ already holds the setup of a version that is tagged as released: building it again would write
    another file over the released package (HANDOFF, Releasing, step 7). Raise VERSION first."""
    setup = DIST / f"PiperTTS-Setup-{VERSION}.exe"
    if not setup.exists() and not SOURCE_ZIP.exists():
        return
    tagged = subprocess.call(["git", "rev-parse", "-q", "--verify", f"refs/tags/v{VERSION}"], cwd=str(ROOT),
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) == 0
    if tagged:
        sys.exit(f"dist holds the released {VERSION} (tag v{VERSION}; {setup.name} or {SOURCE_ZIP.name}): raise VERSION "
                 "before building another installer or source zip (or move those files out of dist first)")


def cmd_installer(args):
    refuse_released_package()   # before the source zip or anything else is written into dist
    require_staged_dictionary()   # before anything is written into dist
    cmd_source_zip(args)   # the other package of the release, beside the setup
    _compile_installer()
    if (ROOT / ".git").exists():
        warn_uncommitted()   # again, as the last line: the one above has scrolled away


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
            rc = subprocess.call([exe, "/u", "/s", str(path)])
            if rc != 0:
                sys.exit(f"{exe} /u {path} failed with {rc} (an elevated prompt is needed): the COM class may still be registered")
    print("dev registration removed")


def cmd_all(args):
    refuse_released_package()   # before an hour of building ends in the refusal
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
    bn = sub.add_parser("bench")
    bn.add_argument("--quick", action="store_true", help="the bundled voice with 1 and 4 threads only")
    bn.add_argument("--part", type=int, choices=range(1, 7),
                    help="run this part only (5: the arena, 6: the shipping configuration against 1.4.0's; default 1-4)")
    bn.add_argument("--threads", type=int, default=0, help="T* for parts 2 and 4 when part 1 does not run (default 3)")
    bn.set_defaults(fn=cmd_bench)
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
