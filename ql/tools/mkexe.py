#!/usr/bin/env python3
"""Link a Minix/QL user program and wrap it in a Minix a.out header.

usage: mkexe.py OUT [-s STACKBYTES] OBJ...     (crtso.o first, libc.a, libgcc last)

Links twice (base 0 and 0x10000) with ql/user.ld and diffs the flat binaries to
find the 32-bit absolute addresses (relocations), written after the image in
the GEMDOS format that mm/exec.c:relocate() reads.  Header = 8 longs
(src/mm/exec.c): magic 0x04100301, 0x20, text, data, bss, 0, total, 0.
"""
import os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
LDS = os.path.join(HERE, "..", "user.ld")
LD, OBJCOPY, NM = "m68k-linux-gnu-ld", "m68k-linux-gnu-objcopy", "m68k-linux-gnu-nm"


def link(objs, base, tmp):
    elf = os.path.join(tmp, "a%x.elf" % base)
    subprocess.check_call([LD, "-T", LDS, "--defsym", "BASE=%d" % base, "-o", elf] + objs,
                          stderr=subprocess.DEVNULL)
    binf = elf + ".bin"
    subprocess.check_call([OBJCOPY, "-O", "binary", elf, binf])
    syms = {}
    for line in subprocess.check_output([NM, elf]).decode().split("\n"):
        p = line.split()
        if len(p) == 3:
            syms[p[2]] = int(p[0], 16)
    return open(binf, "rb").read(), syms


def main():
    args = sys.argv[1:]
    out = args.pop(0)
    stack = 0x3000
    if args[0] == "-s":
        stack = int(args[1], 0)
        del args[:2]
    with tempfile.TemporaryDirectory() as tmp:
        a, sa = link(args, 0, tmp)
        b, sb = link(args, 0x10000, tmp)
        if os.environ.get("MKEXE_KEEP"):      # base 0 ELF with symbols, to map a crash pc to a function
            import shutil
            shutil.copy(os.path.join(tmp, "a0.elf"), out + ".elf")
    assert len(a) == len(b)
    etext, edata, end = sa["_etext"], sa["_edata"], sa["_end"]
    relocs = []
    i = 0
    while i + 4 <= len(a):
        va = struct.unpack(">I", a[i:i + 4])[0]
        vb = struct.unpack(">I", b[i:i + 4])[0]
        if vb - va == 0x10000:
            relocs.append(i)
            i += 4
        else:
            i += 2
    # pad so that text+data is a multiple of 2 (longs are 2-aligned anyway)
    body = bytearray(a)
    if len(body) % 2:
        body.append(0)
    text = etext
    data = len(body) - text          # initialised data (file image beyond text)
    bss = end - len(a)
    if bss < 0:
        bss = 0
    total = len(a) + bss + stack
    total = (total + 3) & ~3
    hdr = struct.pack(">8L", 0x04100301, 0x20, text, data, bss, 0, total, 0)
    rel = bytearray()
    if relocs:
        rel += struct.pack(">L", relocs[0])
        prev = relocs[0]
        for r in relocs[1:] + [None]:
            if r is None:
                rel.append(0)
                break
            d = r - prev
            while d > 254:
                rel.append(1)
                d -= 254
            rel.append(d)
            prev = r
    else:
        rel += struct.pack(">L", 0)
    with open(out, "wb") as f:
        f.write(hdr)
        f.write(body)
        f.write(rel)
    os.chmod(out, 0o755)


main()
