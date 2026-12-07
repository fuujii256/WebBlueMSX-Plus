#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
"""Phase 0 spike probe: try compiling the blueMSX+ core with Emscripten.

Extracts the source list from the MSVC project file (Make/msvc2022/blueMSX.vcxproj),
drops the Win32 platform layer and ImGui, then compiles each remaining file to an
object file with emcc/em++. Reports per-directory success counts and the first
error of each failing file. This measures how portable the core is; it does not
attempt to link.

Usage:
    probe_core_compile.py <path-to-blueMSX-plus-checkout> [emcc-path] [--permissive]

--permissive adds flags that downgrade clang-strictness errors MSVC tolerates
(incompatible function pointers, implicit declarations) to warnings, to measure
how many files need real source changes vs. flag/shim fixes.

The checkout is expected to contain blueMSX/Make/msvc2022/blueMSX.vcxproj.
Objects and logs go to /tmp/bluemsx-probe/.
"""
import collections
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

# Defines adapted from the MSVC Release configuration, minus WIN32/WINDOWS.
DEFINES = [
    "OLD_Y8950", "NOCRYPT", "NOUNCRYPT", "NO_ASM", "NDEBUG", "NARROW",
    "SOUND", "DISK", "PROPERTIES_LOCAL_INI_FILE", "USE_PACKET_FS",
    "LSB_FIRST",
]

INCLUDE_SUBDIRS = [
    "Bios", "Board", "Theme", "Utils", "Emulator", "BuildInfo", "Common",
    "IoDevice", "Resources", "SoundChips", "Unzip", "VideoChips",
    "VideoRender", "Z80", "Language", "Memory", "TinyXML", "Arch",
    "Media", "Debugger", "Control", "Input", "",
]

# Platform layer and desktop UI: not part of the portable core.
EXCLUDE_PREFIXES = ("Src/Win32/", "Src/ThirdParty/")


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    root = os.path.abspath(sys.argv[1])
    permissive = "--permissive" in sys.argv
    emcc = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith("--") else "emcc"
    emxx = emcc.replace("emcc", "em++")
    blue = os.path.join(root, "blueMSX")
    vcxproj = os.path.join(blue, "Make/msvc2022/blueMSX.vcxproj")
    xml = open(vcxproj, encoding="utf-8", errors="replace").read()

    sources = []
    for entry in re.findall(r'<ClCompile Include="([^"]+)"', xml):
        rel = os.path.normpath(os.path.join("Make/msvc2022", entry.replace("\\", "/")))
        if rel.startswith(EXCLUDE_PREFIXES):
            continue
        sources.append(rel)
    print(f"core sources to probe: {len(sources)}")

    outdir = "/tmp/bluemsx-probe"
    os.makedirs(outdir, exist_ok=True)
    incflags = []
    for sub in INCLUDE_SUBDIRS:
        incflags.append("-I" + os.path.join(blue, "Src", sub))
    defflags = ["-D" + d for d in DEFINES]

    def compile_one(rel):
        src = os.path.join(blue, rel)
        obj = os.path.join(outdir, rel.replace("/", "_") + ".o")
        is_cxx = rel.endswith((".cpp", ".cxx", ".cc"))
        cmd = [emxx if is_cxx else emcc, "-c", src, "-o", obj,
               "-O1", "-w", "-fno-exceptions"] + incflags + defflags
        if permissive:
            cmd += ["-Wno-error=incompatible-function-pointer-types",
                    "-Wno-error=implicit-function-declaration",
                    "-Wno-error=implicit-int",
                    "-D_GNU_SOURCE"]
        if is_cxx:
            cmd.append("-std=c++20")
        proc = subprocess.run(cmd, capture_output=True, text=True)
        first_err = ""
        if proc.returncode != 0:
            for line in proc.stderr.splitlines():
                if "error:" in line or "fatal error:" in line:
                    first_err = line.strip()
                    break
            if not first_err and proc.stderr.splitlines():
                first_err = proc.stderr.splitlines()[0].strip()
        return rel, proc.returncode == 0, first_err

    results = []
    with ThreadPoolExecutor(max_workers=8) as pool:
        results = list(pool.map(compile_one, sources))

    by_dir = collections.defaultdict(lambda: [0, 0])
    failures = []
    for rel, ok, err in results:
        d = "/".join(rel.split("/")[:2])
        by_dir[d][0 if ok else 1] += 1
        if not ok:
            failures.append((rel, err))

    total_ok = sum(1 for _, ok, _ in results if ok)
    print(f"\ncompiled OK: {total_ok} / {len(results)}")
    print("\nper directory (ok/fail):")
    for d in sorted(by_dir):
        ok, fail = by_dir[d]
        print(f"  {d}: {ok}/{fail}")

    print(f"\nfailures ({len(failures)}):")
    for rel, err in sorted(failures):
        # strip the absolute path prefix from the error for readability
        err = err.replace(blue + "/", "")
        print(f"  {rel}\n      {err[:220]}")

    with open(os.path.join(outdir, "failures.txt"), "w") as f:
        for rel, err in sorted(failures):
            f.write(f"{rel}\t{err}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
