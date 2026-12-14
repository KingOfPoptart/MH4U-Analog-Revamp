#!/usr/bin/env python3
"""Build the patch: compile C/asm, link into code caves, write code.ips.

  python tools/build.py --code <decompressed v1.1 code.bin> [--gcc <arm-none-eabi-gcc>]

The game code is only used to check that every hooked word is the expected one.
Output: build/code.ips (plus build/patch.json for tools/inject.py).
"""
import argparse, json, os, re, shutil, struct, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASE = 0x100000
TEXT_END = 0xDED000
FLAGS = ("-Os -marm -march=armv6k -mtune=mpcore -mfpu=vfp -mfloat-abi=hard -mtp=soft "
         "-ffreestanding -fno-builtin -fno-common -fomit-frame-pointer -ffast-math "
         "-ffunction-sections -fno-unwind-tables -fno-asynchronous-unwind-tables "
         "-Wall -Wextra -Wno-int-to-pointer-cast").split()

def branch(src, dst, link):
    off = (dst - src - 8) >> 2
    if not -0x800000 <= off < 0x800000:
        sys.exit(f"branch out of range {src:x}->{dst:x}")
    return (0xEB000000 if link else 0xEA000000) | (off & 0xFFFFFF)

def ips(records):
    out = bytearray(b"PATCH")
    for addr, data in sorted(records):
        off = addr - BASE
        while data:
            n = min(len(data), 0xFFFF)
            if off == 0x454F46:
                sys.exit("record offset collides with the IPS EOF marker")
            out += off.to_bytes(3, "big") + n.to_bytes(2, "big") + data[:n]
            off += n
            data = data[n:]
    return bytes(out + b"EOF")

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--code", default=os.environ.get("MH4U_CODE"))
    ap.add_argument("--gcc", default=os.environ.get("ARM_GCC") or shutil.which("arm-none-eabi-gcc"))
    ap.add_argument("--no-code-check", action="store_true",
                    help="build without the game code; hooked words are not checked")
    ap.add_argument("--parts", default="camera,menu")
    a = ap.parse_args()
    if not a.gcc or not (a.code or a.no_code_check):
        sys.exit("need --code (or MH4U_CODE) and --gcc (or ARM_GCC)")
    code = None if a.no_code_check else Path(a.code).read_bytes()
    word = lambda x: struct.unpack_from("<I", code, x - BASE)[0]
    out = ROOT / "build"
    out.mkdir(exist_ok=True)

    objs, hooks = [], []
    for part in a.parts.split(","):
        d = ROOT / "src" / part
        for f in sorted(d.glob("*.[cS]")):
            o = out / f"{part}_{f.name}.o"
            subprocess.check_call([a.gcc, *FLAGS, "-c", str(f), "-o", str(o)])
            objs.append(str(o))
        for line in (d / "hooks.txt").read_text().splitlines():
            t = line.split("#")[0].split()
            if t:
                hooks.append((int(t[0], 16), int(t[1], 16), t[2], t[3]))

    elf = out / "patch.elf"
    subprocess.check_call([a.gcc, "-nostdlib", "-nostartfiles", "-Wl,-n,-z,max-page-size=4,--gc-sections,--no-warn-rwx-segments",
                           *(f"-Wl,-u,{h[3]}" for h in hooks if h[2] in ("b", "bl")),
                           "-T", str(ROOT / "src" / "patch.ld"), *objs, "-lgcc", "-o", str(elf)])
    tool = lambda n: re.sub(r"gcc(-[\d.]+)?(\.exe)?$", n + r"\2", a.gcc)
    syms = {}
    for l in subprocess.check_output([tool("nm"), str(elf)], text=True).splitlines():
        p = l.split()
        if len(p) == 3:
            syms[p[2]] = int(p[0], 16)

    recs = []
    caves = [(int(o, 16), int(o, 16) + int(n, 16)) for o, n in re.findall(
        r"ORIGIN = (0x\w+), LENGTH = (0x\w+)", (ROOT / "src" / "patch.ld").read_text())]
    raw = elf.read_bytes()
    phoff, = struct.unpack_from("<I", raw, 28)
    phes, phn = struct.unpack_from("<HH", raw, 42)
    for i in range(phn):
        typ, off, va, _, fs, ms = struct.unpack_from("<6I", raw, phoff + i * phes)
        if typ == 1 and fs:
            if fs != ms:
                sys.exit("patch must not use .bss: use the fixed state area")
            if not any(lo <= va and va + fs <= hi for lo, hi in caves):
                sys.exit(f"segment {va:x}+{fs:x} is outside the code caves")
            recs.append((va, raw[off:off + fs]))
            print(f"  segment {va:08x} +{fs:#x}")
    for addr, orig, kind, val in hooks:
        if code and word(addr) != orig:
            sys.exit(f"{addr:x}: expected {orig:08x}, game has {word(addr):08x} (wrong version?)")
        new = int(val, 16) if kind == "word" else branch(addr, syms[val], kind == "bl")
        recs.append((addr, struct.pack("<I", new)))
    (out / "code.ips").write_bytes(ips(recs))
    (out / "patch.json").write_text(json.dumps({"records": [[x, y.hex()] for x, y in recs], "symbols": syms}))
    print(f"build/code.ips: {len(hooks)} hooks, {sum(len(y) for _, y in recs)} bytes")

if __name__ == "__main__":
    main()
