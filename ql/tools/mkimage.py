#!/usr/bin/env python3
"""Build the Minix/QL boot image (replaces src/tools/build.c).

usage: mkimage.py OUT KERNEL_LD COMP ...   where COMP = name:obj1,obj2,... ;
components in order: kernel, mm, fs, init.  Each component is linked twice
(at 0 and at 0x10000) with src/kernel/ql.ld, the two flat binaries are diffed
to find every 32-bit absolute address (relocation), and everything is
concatenated, each part padded to 256-byte clicks.  Image file layout:

  "QMX3", u32 loadlen, u32 memlen, u32 nrelocs, u32 rootname_off, u32 fm_off, u32 bootparam_off,
  blob[loadlen], u32 reloc[nrelocs]

Relocation: *(u32*)(base+off) += base.  kernel's sizes[] is patched.
"""
import os, struct, subprocess, sys

LD = "m68k-linux-gnu-ld"
OBJCOPY = "m68k-linux-gnu-objcopy"
NM = "m68k-linux-gnu-nm"
CLICK = 256


def link(ldscript, objs, base, out):
    subprocess.check_call([LD, "-T", ldscript, "--defsym", "BASE=%d" % base, "-o", out] + objs)
    binf = out + ".bin"
    subprocess.check_call([OBJCOPY, "-O", "binary", out, binf])
    syms = {}
    for line in subprocess.check_output([NM, out]).decode().split("\n"):
        p = line.split()
        if len(p) == 3:
            syms[p[2]] = int(p[0], 16)
    return open(binf, "rb").read(), syms


def component(ldscript, objs, workdir, name, off):
    a, sa = link(ldscript, objs, off, os.path.join(workdir, name + "0.elf"))
    b, sb = link(ldscript, objs, off + 0x10000, os.path.join(workdir, name + "1.elf"))
    assert len(a) == len(b), "layout depends on base?!"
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
    text = sa["ql_etext"] - off
    end = sa["ql_end"] - off
    assert text % CLICK == 0 and end % CLICK == 0
    data = bytearray(a)
    data += bytes(text + (end - text) - len(data)) if end > len(data) else b""
    return data[:end], relocs, text // CLICK, (end - text) // CLICK, len(a), sa


def main():
    out, ld = sys.argv[1], sys.argv[2]
    comps = [c.split(":") for c in sys.argv[3:]]
    work = os.path.dirname(os.path.abspath(out))
    blob = bytearray()
    relocs = []
    sizes = []
    loadlen = 0
    ksyms = None
    for name, objs in comps:
        d, r, tc, dc, flen, syms = component(ld, objs.split(","), work, name, len(blob))
        off = len(blob)
        relocs += [off + x for x in r]
        if name == "kernel":
            ksyms = syms
        sizes.append((tc, dc))
        blob += d
    # patch kernel sizes[]: kernel text,data  mm text,data  fs ...  init ...
    so = ksyms["sizes"]
    tab = struct.pack(">8H", 0x526F, 0, 0, 0, 0, 0, 0, 0)
    flat = [x for p in sizes[1:4] for x in p]
    tab = struct.pack(">8H", sizes[0][0], sizes[0][1], *flat, *([0] * (6 - len(flat))))[:16]
    blob[so:so + 16] = tab
    # blob is fully materialised (bss zeroed): load all of it
    loadlen = len(blob)
    hdr = b"QMX3" + struct.pack(">IIIIII", loadlen, len(blob), len(relocs), ksyms["ql_rootname"],
                                 ksyms["ql_fm"], ksyms["boot_parameters"])
    with open(out, "wb") as f:
        f.write(hdr)
        f.write(blob)
        f.write(struct.pack(">%dI" % len(relocs), *relocs))
    print("image %d bytes, %d relocations, sizes(clicks)=%s" % (len(blob), len(relocs), sizes))


main()
