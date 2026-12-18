#!/usr/bin/env python3
"""Compare road pixels with the VGA span routines in the local, unpacked EXE."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from unicorn import Uc, UC_ARCH_X86, UC_MODE_16
from unicorn.x86_const import UC_X86_REG_DS, UC_X86_REG_SS, UC_X86_REG_SP

native = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(native.parent / "tools"))
import skyroads_extractor as ex

# Only the draw calls run. No DOS, hardware access, sound or file I/O.
ds = 0x6760
screen = 0xA0000
vm = Uc(UC_ARCH_X86, UC_MODE_16)
vm.mem_map(0, 0x100000)


def put_words(offset, *words):
    vm.mem_write(ds + offset, struct.pack(f"<{len(words)}H", *words))


def call(addr, *args):
    vm.reg_write(UC_X86_REG_DS, ds >> 4)
    vm.reg_write(UC_X86_REG_SS, ds >> 4)
    vm.reg_write(UC_X86_REG_SP, 0xf000)
    put_words(0xf000, 0x6600, *args)
    vm.emu_start(addr, 0x6600, count=2000000)


def prepare(game):
    exe = (native / "re/SKYROADS_UNPACKED.EXE").read_bytes()
    if len(exe) != 30588:
        raise ValueError("Expected the unpacked DOS executable, 30588 bytes")
    vm.mem_write(0, exe[512:])
    # Skip dirty rectangle copies and the car stamp. Compare the road in isolation.
    vm.mem_write(0x34ae, b"\xc3")
    put_words(0x3c, 1)
    put_words(0xe38, 0x3ac9, 0x3153, 0x3190, 0x3ac9)
    data = (game / "TREKDAT.LZS").read_bytes()
    for phase in range(8):
        expanded, size = struct.unpack_from("<HH", data)
        raw, used = ex.decompress_skyroads(data[4:], size, return_consumed=True)
        base = 0x20000 + phase * 0x10000
        put_words(0xe76 + phase * 2, base >> 4)
        vm.mem_write(base, struct.pack("<H", expanded - size + 2))
        vm.mem_write(base + expanded - size + 2, raw)
        data = data[4 + used:]
    call(0x3a96)


def verify(tool, game, out):
    prepare(game)
    total = failures = 0
    for level, road in enumerate(ex.parse_level_file(game / "ROADS.LZS")):
        vm.mem_write(ds + 0x162c, road["road_data_raw"].ljust(7000, b"\0"))
        for phase in range(8):
            row = 3 + (road["num_rows"] - 4) * phase // 7
            vm.mem_write(screen, bytes(64000))
            call(0x2d1f, 256, row * 8 + phase, 80, 0, 0, 0, 0, screen >> 4)
            subprocess.run([tool, game, str(level), out, "--at", str(row + phase / 8),
                            "--no-dash", "--no-backdrop"], check=True)
            actual = out.with_suffix(".pgm").read_bytes().split(b"\n", 3)[3]
            expected = vm.mem_read(screen, 320 * 138)
            if actual[:len(expected)] != expected:
                differences = [i for i, pixel in enumerate(expected) if pixel != actual[i]]
                i = differences[0]
                print(f"Road {level}, row {row}+{phase}/8: {len(differences)} differences,"
                      f" first at ({i % 320}, {i // 320}): DOS {expected[i]}, native {actual[i]}")
                failures += 1
            total += 1
    print(f"{total} road frames, {failures} failures")
    return int(failures != 0)


if __name__ == "__main__":
    build = Path(sys.argv[1]) if len(sys.argv) > 1 else native / "build"
    assets = Path(sys.argv[2]) if len(sys.argv) > 2 else native.parent / "skyroads-dos"
    with tempfile.TemporaryDirectory() as temp:
        sys.exit(verify(build / "dumplevel", assets, Path(temp) / "road.ppm"))
