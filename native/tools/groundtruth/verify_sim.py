#!/usr/bin/env python3
"""Compare the C simulation against the local DOS game's demo, one tick at a time."""
from pathlib import Path
import struct
import subprocess
import sys

from unicorn.x86_const import UC_X86_REG_DS, UC_X86_REG_SS, UC_X86_REG_SP, UC_X86_REG_IP
from verify_road import ds, ex, native, put_words, vm

fields = [
    ("z", 0x9618, "i"), ("x", 0xaf1c, "H"), ("y", 0xaf2c, "H"),
    ("speed", 0x54ac, "i"), ("vy", 0x9336, "h"), ("vx", 0x4568, "h"),
    ("slip", 0x5496, "h"), ("boost", 0xaf2e, "i"), ("fuel", 0x5494, "H"),
    ("oxygen", 0xb13c, "H"), ("dead", 0x456a, "H"), ("state", 0x456e, "H"),
    ("end_timer", 0x4558, "H"), ("assist", 0x455a, "H"),
]


def verify(tool, game):
    exe = (native / "re/SKYROADS_UNPACKED.EXE").read_bytes()
    if len(exe) != 30588:
        raise ValueError("Expected the unpacked DOS executable, 30588 bytes")
    road = ex.parse_level_file(game / "ROADS.LZS")[0]
    vm.mem_write(0, exe[512:])
    vm.reg_write(UC_X86_REG_DS, ds >> 4)
    vm.reg_write(UC_X86_REG_SS, ds >> 4)
    vm.reg_write(UC_X86_REG_SP, 0xf000)
    vm.mem_write(ds + 0x162c, road["road_data_raw"])
    vm.mem_write(ds + 0x961e, (game / "DEMO.REC").read_bytes())
    for offset, value in [(0x4562, road["gravity"]), (0x54a2, road["fuel"]),
                          (0x4566, road["oxygen"]), (0x41c0, road["num_rows"]),
                          (0x4570, 1), (0x95f6, 3)]:
        put_words(offset, value)
    # No hardware I/O. Stop at the finish animation instead of drawing it.
    vm.mem_write(0x03c2, b"\xc3")
    vm.mem_write(0x241b, b"\xf4")
    vm.emu_start(0x1fd9, 0x20a7, count=10000)
    run = subprocess.run([tool, game, "demo", "--numeric"], capture_output=True, text=True, check=True)
    lines = run.stdout.splitlines()
    for tick, line in enumerate(lines, 1):
        put_words(0x1600, tick)
        vm.emu_start(0x2317, 0x2afd, count=500000)
        ip = vm.reg_read(UC_X86_REG_IP)
        if ip not in (0x2afd, 0x241c):
            raise RuntimeError(f"Tick {tick} stopped at {ip:04x}")
        memory = vm.mem_read(ds, 0x10000)
        actual = list(map(int, line.split()))
        expected = [struct.unpack_from("<" + fmt, memory, off)[0] for _, off, fmt in fields]
        expected.append(int(ip == 0x241c))
        if actual != expected:
            for name, port, dos in zip([f[0] for f in fields] + ["finished"], actual, expected):
                if port != dos:
                    print(f"Tick {tick}, {name}: DOS {dos}, native {port}")
            return 1
    print(f"{len(lines)} demo ticks matched across {len(fields)+1} fields")
    return 0


if __name__ == "__main__":
    build = Path(sys.argv[1]) if len(sys.argv) > 1 else native / "build"
    assets = Path(sys.argv[2]) if len(sys.argv) > 2 else native.parent / "skyroads-dos"
    sys.exit(verify(build / "simtrace", assets))
