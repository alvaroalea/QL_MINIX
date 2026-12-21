#!/usr/bin/env python3
"""Create a Minix `ar` archive (the ACK format: magic 0177545, 26 byte headers).

usage: mkar.py lib.a obj.o ...        (members are stored without ranlib table)
Header: name[14], date (2 words, each little endian, high word first), uid, gid,
mode (little endian short), size (same layout as date).  Read by ql/ld."""
import os, struct, sys, time


def put4(v):
    return struct.pack("<HH", (v >> 16) & 0xFFFF, v & 0xFFFF)


def main():
    out, members = sys.argv[1], sys.argv[2:]
    with open(out, "wb") as f:
        f.write(struct.pack("<H", 0o177545))
        for p in members:
            data = open(p, "rb").read()
            name = os.path.basename(p).encode()[:14]
            f.write(name.ljust(14, b"\0"))
            f.write(put4(int(time.time())))
            f.write(bytes([0, 0]))
            f.write(struct.pack("<H", 0o644))
            f.write(put4(len(data)))
            f.write(data)
            if len(data) & 1:
                f.write(b"\0")


main()
