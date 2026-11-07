#!/usr/bin/env python3
"""Check the C decoders (lzsinfo) against tools/skyroads_extractor.py.

usage: verify_extract.py <build-dir> [gamedir]

For every image record of every .LZS file and for every level of ROADS.LZS the
C output must be byte-identical to the Python reference implementation.
"""
import os
import struct
import subprocess
import sys

root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(root, "tools"))
import skyroads_extractor as ex  # noqa: E402

build = sys.argv[1]
game = sys.argv[2] if len(sys.argv) > 2 else os.path.join(root, "skyroads-dos")
lzsinfo = os.path.join(build, "lzsinfo")
tmp = os.environ.get("TMPDIR", "/tmp")

IMAGE_FILES = ["WORLD%d.LZS" % i for i in range(10)] + [
    "CARS.LZS", "DASHBRD.LZS", "MAINMENU.LZS", "GOMENU.LZS", "HELPMENU.LZS",
    "SETMENU.LZS", "INTRO.LZS", "ANIM.LZS",
]


def ppm(path):
    d = open(path, "rb").read()
    parts = d.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3]


def dac8(v):
    return (v << 2) | (v >> 4)


fail = 0
checked = 0
for name in IMAGE_FILES:
    path = os.path.join(game, name)
    if not os.path.exists(path):
        print("skip", name)
        continue
    raw = open(path, "rb").read()
    recs = ex.parse_image_file(path)
    for i, r in enumerate(recs):
        if r["type"] != "image":
            continue
        out = os.path.join(tmp, "verify_%s_%d.ppm" % (name, i))
        subprocess.run([lzsinfo, game, name, str(i), out], check=True, capture_output=True)
        w, h, px = ppm(out)
        os.remove(out)
        off, n = r["offset"], r["pal_count"]
        pal = [tuple(raw[off + 5 + k * 3 + c] & 63 for c in range(3)) for k in range(n)] + [(0, 0, 0)] * 256
        exp = b"".join(bytes(dac8(v) for v in pal[p]) for p in r["pixels"])
        ok = (w, h) == (r["width"], r["height"]) and px == exp
        checked += 1
        if not ok:
            fail += 1
            print("FAIL", name, "record", i)

levels = ex.parse_level_file(os.path.join(game, "ROADS.LZS"))
for i, lv in enumerate(levels):
    out = subprocess.run([lzsinfo, game, "--tiles", str(i)], check=True, capture_output=True, text=True).stdout
    c = [int(v, 16) for line in out.splitlines()[1:] for v in line.split(":")[1].split()]
    p = [t["raw"] for row in lv["tiles"] for t in row]
    checked += 1
    if c != p:
        fail += 1
        print("FAIL level", i)

print("%d checks, %d failures" % (checked, fail))
sys.exit(1 if fail else 0)
