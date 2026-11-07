#!/usr/bin/env python3
"""Static scan of the unpacked SKYROADS.EXE (capstone, 16-bit).

usage: scan.py [SKYROADS_UNPACKED.EXE] [--out DIR]

The shipped EXE is DIET-compressed; unpack it first (deark -m diet). Writes to
--out (default native/re/out/, git-ignored):

  skyroads.asm      linear disassembly of the code segment with function headers
  skyroads.funcs    function table: address, size, callers, callees, strings, ints, ports
  skyroads.strings  every string in the data segment with the functions that reference it

Layout facts (see NOTES.md): one code segment at CS=0, entry 0000:61F3, data
segment DS = CS + 0x676 paragraphs, so a data offset d is image offset d + 0x6760.
"""
import os
import re
import struct
import sys
from collections import defaultdict

try:
    import capstone
except ImportError:
    sys.exit("needs the capstone python module (pip install capstone)")

DS_PARA = 0x676
CODE_END = 0x6767  # first byte of the data segment in the image (0x6760) rounded to the last ret


def load(path):
    d = open(path, "rb").read()
    hdr = struct.unpack_from("<2sHHHHHHHHHHHHH", d, 0)
    assert hdr[0] in (b"MZ", b"ZM")
    img = d[hdr[4] * 16:]
    return img, hdr


def main():
    args = sys.argv[1:]
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
    if "--out" in args:
        i = args.index("--out")
        out = args[i + 1]
        del args[i:i + 2]
    path = args[0] if args else os.path.join(os.path.dirname(os.path.abspath(__file__)), "SKYROADS_UNPACKED.EXE")
    img, hdr = load(path)
    os.makedirs(out, exist_ok=True)
    ds = DS_PARA * 16
    data = img[ds:]

    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_16)
    md.detail = True
    ins = list(md.disasm(img[:CODE_END], 0))
    by_addr = {i.address: i for i in ins}

    # Function starts: call targets plus 'enter' prologues plus the entry point.
    starts = {hdr[11]}
    for i in ins:
        if i.mnemonic == "enter":
            starts.add(i.address)
        if i.mnemonic == "call" and i.op_str.startswith("0x"):
            starts.add(int(i.op_str, 16))
    starts = sorted(s for s in starts if s in by_addr)

    def func_of(addr):
        lo, hi = 0, len(starts) - 1
        while lo < hi:
            mid = (lo + hi + 1) // 2
            if starts[mid] <= addr:
                lo = mid
            else:
                hi = mid - 1
        return starts[lo] if starts and starts[0] <= addr else None

    # Strings in the data segment.
    strings = {}
    for m in re.finditer(rb"[\x20-\x7e]{4,}\x00", data):
        strings[m.start()] = m.group()[:-1].decode()

    callers = defaultdict(set)
    callees = defaultdict(set)
    fstrings = defaultdict(set)
    fints = defaultdict(set)
    fports = defaultdict(set)
    fdata = defaultdict(set)
    ax = None
    dx = None
    for i in ins:
        f = func_of(i.address)
        if i.mnemonic == "call" and i.op_str.startswith("0x"):
            t = int(i.op_str, 16)
            callers[t].add(f)
            callees[f].add(t)
        if i.mnemonic == "mov" and i.op_str.startswith("ax, 0x"):
            ax = int(i.op_str[4:], 16)
        if i.mnemonic == "mov" and i.op_str.startswith("ah, 0x"):
            ax = (int(i.op_str[4:], 16) << 8) | ((ax or 0) & 0xFF)
        if i.mnemonic == "mov" and i.op_str.startswith("dx, 0x"):
            dx = int(i.op_str[4:], 16)
        if i.mnemonic == "int":
            n = int(i.op_str, 16)
            fints[f].add((n, (ax >> 8) if ax is not None else None, i.address))
        if i.mnemonic in ("in", "out"):
            port = dx if "dx" in i.op_str else int(i.op_str.split(",")[0 if i.mnemonic == "out" else 1].strip(), 16)
            fports[f].add((i.mnemonic, port))
        for op in i.operands:
            if op.type == capstone.x86.X86_OP_IMM and i.mnemonic in ("push", "mov", "cmp", "lea"):
                v = op.imm & 0xFFFF
                if v in strings:
                    fstrings[f].add(v)
            if op.type == capstone.x86.X86_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
                fdata[f].add(op.mem.disp & 0xFFFF)

    with open(os.path.join(out, "skyroads.asm"), "w") as a:
        for i in ins:
            if i.address in starts:
                a.write("\n; ---- func_%04x  callers: %s\n" % (
                    i.address, " ".join("%04x" % c for c in sorted(x for x in callers[i.address] if x is not None))))
            note = ""
            if i.mnemonic in ("push", "mov", "cmp") and i.operands:
                for op in i.operands:
                    if op.type == capstone.x86.X86_OP_IMM and (op.imm & 0xFFFF) in strings:
                        note = "  ; \"%s\"" % strings[op.imm & 0xFFFF]
            a.write("%04x  %-18s %s %s%s\n" % (i.address, i.bytes.hex(), i.mnemonic, i.op_str, note))

    with open(os.path.join(out, "skyroads.funcs"), "w") as fo:
        fo.write("# addr  size  callers  callees  | ints | ports | strings\n")
        for k, s in enumerate(starts):
            e = starts[k + 1] if k + 1 < len(starts) else CODE_END
            ints = " ".join("int%02x/ah=%s" % (n, "%02x" % ah if ah is not None else "?") for n, ah, _ in sorted(fints[s], key=lambda t: t[2]))
            ports = " ".join("%s%03x" % (m, p) for m, p in sorted(fports[s]))
            strs = " | ".join('"%s"' % strings[v] for v in sorted(fstrings[s]))
            fo.write("%04x %5d  callers=%d callees=%s  %s  %s  %s\n" % (
                s, e - s, len(callers[s]), ",".join("%04x" % c for c in sorted(callees[s])), ints, ports, strs))

    with open(os.path.join(out, "skyroads.strings"), "w") as so:
        for off, s in sorted(strings.items()):
            refs = sorted(f for f, vs in fstrings.items() if off in vs and f is not None)
            so.write("%04x (img %05x) %-40s %s\n" % (off, off + ds, '"%s"' % s, " ".join("func_%04x" % r for r in refs)))

    print("%d instructions, %d functions, %d strings -> %s" % (len(ins), len(starts), len(strings), out))


if __name__ == "__main__":
    main()
