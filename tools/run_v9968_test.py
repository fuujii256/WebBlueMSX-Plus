#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
"""Headless Phase 2 V9968 test driver (Node, no real browser).

Runs the Node build twice with the self-made probe ROM
(tools/make_v9968_test_rom.py) inserted via webInsertMedia -- the
same path as browser drag & drop:

  1. Default config (turbo R C-BIOS + V9968 in slot 2): the ROM
     probes P#4 (port 8Ch), checks the S#1 ID, writes/reads VRAM
     bank markers (banks 0/1/15 of the 4MB VRAM), fills bank 0
     with a SCREEN 7 pattern, re-checks bank 15, and only then
     enables the V9968 display. Pass = frame log shows v9968=1 and
     shownMode=7 with a stable checksum, and the dumped presented
     frame contains the multi-colour band pattern. Because the ROM
     enables the display only after every check passes, a shown
     SCREEN 7 pattern proves cartridge presence + VDP ID + VRAM
     bank independence + video-source switching to the 2nd VDP +
     512-wide (doubleWidth) presentation together.
  2. Control (WEBMSX_NO_V9968=1): same ROM must take its no-cart
     failure path (dark-red backdrop marker, V9968 display never
     enabled). Pass = v9968=0, shownMode=-1 throughout, checksum
     different from run 1, dumped frame has few colours.

Note on geometry: FrameBuffer.maxWidth stays 272 for SCREEN 7;
512-wide lines are flagged doubleWidth and videoRender expands
them into the same 640x480 texture a 256-wide mode uses. The
pattern check on the dumped frame is what proves the wide mode
actually reached the presented pixels.

What this does NOT prove: real-browser canvas/WebAudio/input,
frame pacing, geo3d, V9968 command engine, or behaviour with real
VNStudio/RetroGCStudio output.
"""

import os
import re
import subprocess
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NODE_DIR = os.path.join(ROOT, "build", "node")
ROM_PATH = os.path.join(ROOT, "build", "v9968test.rom")
RUN_SECONDS = 18

FRAME_RE = re.compile(
    r"web: frame (\d+) fb (\d+)x(\d+) tex (\d+)x(\d+) "
    r"checksum ([0-9a-f]+) v9968=(\d) shownMode=(-?\d+) "
    r"videoActive=(\d+)/(\d+)")


def run_case(name, dump_name, extra_env):
    dump_path = os.path.join(ROOT, "build", dump_name)
    if os.path.exists(dump_path):
        os.remove(dump_path)
    env = dict(os.environ)
    env.update({
        "WEBMSX_HEADLESS": "1",
        "WEBMSX_DEBUG": "1",
        "WEBMSX_TEST_ROM": ROM_PATH,
        "WEBMSX_DUMP": dump_path,
    })
    env.update(extra_env)
    print("== %s ==" % name)
    try:
        proc = subprocess.run(
            ["node", "bluemsx-node.js"], cwd=NODE_DIR, env=env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            timeout=RUN_SECONDS)
        out = proc.stdout.decode("utf-8", "replace")
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b"").decode("utf-8", "replace")
    frames = []
    for line in out.splitlines():
        if "V9968 cartridge" in line or "harness:" in line:
            print("  " + line)
        m = FRAME_RE.search(line)
        if m:
            frames.append({
                "n": int(m.group(1)), "fbw": int(m.group(2)),
                "fbh": int(m.group(3)), "texw": int(m.group(4)),
                "texh": int(m.group(5)), "sum": m.group(6),
                "v9968": int(m.group(7)), "mode": int(m.group(8)),
                "vact": int(m.group(9)), "vcnt": int(m.group(10)),
            })
    for f in frames:
        print("  frame %(n)d fb %(fbw)dx%(fbh)d tex %(texw)dx%(texh)d "
              "checksum %(sum)s v9968=%(v9968)d shownMode=%(mode)d "
              "videoActive=%(vact)d/%(vcnt)d" % f)
    if not frames:
        print("  (no frame log lines; raw output tail:)")
        print("\n".join(out.splitlines()[-15:]))
    return out, frames, dump_path


def dump_colors(path):
    """Return (width, height, Counter of RGB tuples, center-column
    distinct colours) for a P6 PPM, or None if missing/unparsable."""
    try:
        data = open(path, "rb").read()
    except OSError:
        return None
    parts = data.split(b"\n", 3)
    if len(parts) < 4 or parts[0] != b"P6":
        return None
    w, h = map(int, parts[1].split())
    pix = parts[3]
    if len(pix) < w * h * 3:
        return None
    colors = Counter()
    for i in range(0, w * h * 3, 3):
        colors[pix[i:i + 3]] += 1
    col = set()
    x = w // 2
    for y in range(h):
        i = (y * w + x) * 3
        col.add(pix[i:i + 3])
    return w, h, colors, col


def main():
    subprocess.run([sys.executable,
                    os.path.join(ROOT, "tools", "make_v9968_test_rom.py"),
                    ROM_PATH], check=True)

    failures = []

    out, frames, dump = run_case("default config: turbo R + V9968",
                                 "frame-v9968.ppm", {})
    if "V9968 cartridge in slot 2" not in out:
        failures.append("default run: V9968 insertion not logged")
    shown = [f for f in frames if f["v9968"] == 1 and f["mode"] == 7]
    if len(shown) < 2:
        failures.append("default run: fewer than 2 shown SCREEN 7 frames "
                        "(got %d)" % len(shown))
    else:
        if shown[-1]["sum"] != shown[-2]["sum"]:
            failures.append("default run: shown checksum not stable "
                            "(%s vs %s)" % (shown[-2]["sum"], shown[-1]["sum"]))
        if shown[-1]["vcnt"] < 2 or shown[-1]["vact"] == 0:
            failures.append("default run: V9968 video source not active "
                            "(videoActive=%d/%d)"
                            % (shown[-1]["vact"], shown[-1]["vcnt"]))
    success_sum = shown[-1]["sum"] if shown else None
    info = dump_colors(dump)
    if info is None:
        failures.append("default run: no frame dump at %s" % dump)
    else:
        w, h, colors, col = info
        print("  dump %dx%d, %d distinct colours, %d down centre column"
              % (w, h, len(colors), len(col)))
        if len(colors) < 8 or len(col) < 6:
            failures.append("default run: SCREEN 7 band pattern not in "
                            "presented frame")

    out, frames, dump = run_case("control: WEBMSX_NO_V9968=1",
                                 "frame-control.ppm",
                                 {"WEBMSX_NO_V9968": "1"})
    if "V9968 cartridge disabled" not in out:
        failures.append("control run: disable not logged")
    if not frames:
        failures.append("control run: no frames logged")
    else:
        if any(f["v9968"] != 0 or f["mode"] != -1 for f in frames):
            failures.append("control run: V9968 unexpectedly present/shown")
        if success_sum and frames[-1]["sum"] == success_sum:
            failures.append("control run: checksum matches success run")
    info = dump_colors(dump)
    if info is None:
        failures.append("control run: no frame dump at %s" % dump)
    else:
        w, h, colors, col = info
        print("  dump %dx%d, %d distinct colours, %d down centre column"
              % (w, h, len(colors), len(col)))
        if len(colors) >= 8:
            failures.append("control run: pattern-like frame without V9968")

    if failures:
        print("\nFAIL:")
        for f in failures:
            print("  - " + f)
        return 1
    print("\nPASS: V9968 present by default, probe ROM checks passed, "
          "SCREEN 7 pattern presented; control run without V9968 "
          "takes the failure path.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
