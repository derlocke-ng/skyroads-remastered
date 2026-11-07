#!/usr/bin/env python3
"""Diff a real-game screenshot (PNG from gt.py) against an engine screenshot (BMP from skyroads --shot).

usage: diff.py real.png ours.bmp [out_diff.png] [--skip-hud]

Prints the percentage of exactly matching pixels (optionally ignoring the
dashboard, rows 129-199) and writes a visual diff: matching pixels dimmed,
mismatches red.
"""
import struct
import sys
import zlib


def read_png(path):
    d = open(path, "rb").read()
    assert d[:8] == b"\x89PNG\r\n\x1a\n"
    pos, idat, pal = 8, b"", None
    while pos < len(d):
        ln = struct.unpack(">I", d[pos:pos + 4])[0]
        typ, body = d[pos + 4:pos + 8], d[pos + 8:pos + 8 + ln]
        if typ == b"IHDR":
            w, h, depth, ctype, _, _, il = struct.unpack(">IIBBBBB", body)
            assert depth == 8 and il == 0
        elif typ == b"PLTE":
            pal = body
        elif typ == b"IDAT":
            idat += body
        pos += 12 + ln
    bpp = {2: 3, 6: 4, 3: 1, 0: 1}[ctype]
    raw = zlib.decompress(idat)
    stride = w * bpp
    out, prev, p = [], bytearray(stride), 0
    for y in range(h):
        f = raw[p]; p += 1
        line = bytearray(raw[p:p + stride]); p += stride
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + ((a + b) >> 1)) & 255
            elif f == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else (b if pb <= pc else c))) & 255
        out.append(bytes(line)); prev = line
    px = []
    for line in out:
        if ctype == 3:
            px.append(b"".join(pal[v * 3:v * 3 + 3] for v in line))
        elif ctype == 6:
            px.append(b"".join(line[i:i + 3] for i in range(0, stride, 4)))
        else:
            px.append(bytes(line))
    return w, h, px


def read_bmp(path):
    d = open(path, "rb").read()
    off = struct.unpack("<I", d[10:14])[0]
    w, h = struct.unpack("<ii", d[18:26])
    bypp = struct.unpack("<H", d[28:30])[0] // 8
    stride = (w * bypp + 3) // 4 * 4
    px = []
    for y in range(abs(h)):
        s = off + ((abs(h) - 1 - y) if h > 0 else y) * stride
        px.append(bytes(b for x in range(w) for b in (d[s + x * bypp + 2], d[s + x * bypp + 1], d[s + x * bypp])))
    return w, abs(h), px


def write_png(path, w, h, rows):
    ch = lambda t, b: struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xffffffff)
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                           ch(b"IDAT", zlib.compress(b"".join(b"\x00" + r for r in rows))) + ch(b"IEND", b""))


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    skip_hud = "--skip-hud" in sys.argv
    real, ours = args[0], args[1]
    w, h, a = read_png(real) if real.endswith(".png") else read_bmp(real)
    w2, h2, b = read_bmp(ours) if ours.endswith(".bmp") else read_png(ours)
    assert (w, h) == (w2, h2), f"size {w}x{h} vs {w2}x{h2}"
    y1 = 129 if skip_hud else h
    same = total = 0
    rows = []
    for y in range(h):
        ra, rb = a[y], b[y]
        row = bytearray()
        for x in range(w):
            pa, pb = ra[x * 3:x * 3 + 3], rb[x * 3:x * 3 + 3]
            if y < y1:
                total += 1
                if pa == pb:
                    same += 1
                    row += bytes(v // 2 for v in pa)
                else:
                    row += b"\xff\x00\x00"
            else:
                row += bytes(v // 3 for v in pa)
        rows.append(bytes(row))
    print(f"{real}: {same}/{total} pixels identical ({100 * same / total:.1f}%)")
    if len(args) > 2:
        write_png(args[2], w, h, rows)


if __name__ == "__main__":
    main()
