#!/usr/bin/env python3
"""Create a Minix 1.x (V1, 1K blocks, 14-char names, big-endian) file system image.

usage: mkminixfs.py OUT.img BLOCKS INODES DIR [NODES]

DIR is copied recursively (host exec bits -> mode 0755/0644, owner root).
NODES is an optional text file with one device node per line:
    path  c|b  major  minor  octal-mode
or permissions of something that is in DIR (ignored if it is not there):
    path  p  octal-mode  uid  gid
"""
import os, struct, sys, time

BS = 1024
NZ_DIRECT = 7
IPB = BS // 32


class FS:
    def __init__(self, nblocks, ninodes):
        self.nblocks = nblocks
        self.ninodes = ninodes
        self.imap_blocks = (ninodes + 1 + BS * 8 - 1) // (BS * 8)
        self.zmap_blocks = (nblocks + BS * 8 - 1) // (BS * 8)
        self.inode_blocks = (ninodes + IPB - 1) // IPB
        self.first = 2 + self.imap_blocks + self.zmap_blocks + self.inode_blocks
        self.img = bytearray(nblocks * BS)
        self.imap = bytearray(self.imap_blocks * BS)
        self.zmap = bytearray(self.zmap_blocks * BS)
        self.inodes = {}
        self.nextz = self.first
        self.nexti = 1
        self.now = int(time.time())
        self.setbit(self.imap, 0)       # inode 0 unused
        self.setbit(self.zmap, 0)       # zone bit 0 unused (zones are first-1 based)

    @staticmethod
    def setbit(m, b):
        # The 68000 fs scans the maps as big-endian 16-bit words, bit k of a
        # word being 1<<k: bits 0-7 live in the second byte of the pair.
        k = b % 16
        m[(b // 16) * 2 + (0 if k >= 8 else 1)] |= 1 << (k % 8)

    def alloc_inode(self):
        n = self.nexti
        if n > self.ninodes:
            raise SystemExit("out of inodes")
        self.nexti += 1
        self.setbit(self.imap, n)
        return n

    def alloc_zone(self):
        z = self.nextz
        if z >= self.nblocks:
            raise SystemExit("file system full")
        self.nextz += 1
        self.setbit(self.zmap, z - self.first + 1)
        return z

    def write_zone(self, z, data):
        self.img[z * BS:z * BS + len(data)] = data

    def make_inode(self, mode, size, zones, nlinks=1, gid=0, uid=0, rdev=None, mtime=None):
        n = self.alloc_inode()
        z = list(zones) + [0] * (9 - len(zones))
        self.inodes[n] = struct.pack(">HHLLBB9H", mode, uid, size, mtime or self.now, gid, nlinks, *z)
        return n

    def store_data(self, data):
        """Allocate zones for DATA; return the 9-entry zone list."""
        zones = []
        blocks = [data[i:i + BS] for i in range(0, len(data), BS)]
        for b in blocks[:NZ_DIRECT]:
            z = self.alloc_zone()
            self.write_zone(z, b)
            zones.append(z)
        rest = blocks[NZ_DIRECT:]
        zones += [0] * (NZ_DIRECT - len(zones))
        if rest:
            ind = self.alloc_zone()
            ptrs = []
            for b in rest[:BS // 2]:
                z = self.alloc_zone()
                self.write_zone(z, b)
                ptrs.append(z)
            self.write_zone(ind, struct.pack(">%dH" % len(ptrs), *ptrs))
            zones.append(ind)
            rest = rest[BS // 2:]
            if rest:
                dbl = self.alloc_zone()
                dptrs = []
                while rest:
                    ind2 = self.alloc_zone()
                    ptrs = []
                    for b in rest[:BS // 2]:
                        z = self.alloc_zone()
                        self.write_zone(z, b)
                        ptrs.append(z)
                    self.write_zone(ind2, struct.pack(">%dH" % len(ptrs), *ptrs))
                    dptrs.append(ind2)
                    rest = rest[BS // 2:]
                self.write_zone(dbl, struct.pack(">%dH" % len(dptrs), *dptrs))
                zones.append(dbl)
        return zones

    def finish(self, out):
        sb = struct.pack(">6HLH", self.ninodes, self.nblocks, self.imap_blocks,
                         self.zmap_blocks, self.first, 0,
                         (NZ_DIRECT + BS // 2 + (BS // 2) ** 2) * BS, 0x137F)
        self.img[BS:BS + len(sb)] = sb
        o = 2 * BS
        self.img[o:o + len(self.imap)] = self.imap
        o += len(self.imap)
        self.img[o:o + len(self.zmap)] = self.zmap
        o += len(self.zmap)
        for n, raw in self.inodes.items():
            off = o + (n - 1) * 32
            self.img[off:off + 32] = raw
        open(out, "wb").write(self.img)


def dirdata(entries):
    d = b""
    for name, ino in entries:
        d += struct.pack(">H14s", ino, name.encode())
    return d


def build(fs, hostdir, nodes, perms={}):
    # first pass: build an in-memory tree {name: (kind, payload)}
    root = {}

    def insert(path, item):
        parts = [p for p in path.split("/") if p]
        d = root
        for p in parts[:-1]:
            d = d.setdefault(p, {})
            if not isinstance(d, dict):
                raise SystemExit("not a dir: " + p)
        d[parts[-1]] = item

    for dp, dns, fns in os.walk(hostdir):
        rel = os.path.relpath(dp, hostdir)
        base = "" if rel == "." else rel
        for fn in fns:
            full = os.path.join(dp, fn)
            mode = os.stat(full).st_mode
            insert(os.path.join(base, fn),
                   ("f", open(full, "rb").read(), 0o755 if mode & 0o100 else 0o644))
    for dp, dns, fns in os.walk(hostdir):   # ensure empty dirs exist
        for dn in dns:
            rel = os.path.relpath(os.path.join(dp, dn), hostdir)
            d = root
            for p in rel.split("/"):
                d = d.setdefault(p, {})
    for path, kind, major, minor, mode in nodes:
        insert(path, ("n", kind, major, minor, mode))

    def emit(tree, parent, is_root=False, path=""):
        n = fs.alloc_inode()		# our own number first: children refer to it
        entries = [(".", n), ("..", parent if parent else n)]
        nsub = 0
        for name in sorted(tree):
            item = tree[name]
            full = path + name
            if isinstance(item, dict):
                cn = emit(item, n, path=full + "/")
                nsub += 1
                entries.append((name, cn))
            elif item[0] == "f":
                zones = fs.store_data(item[1])
                mode, uid, gid = perms.get(full, (item[2], 0, 0))
                cn = fs.make_inode(0o100000 | mode, len(item[1]), zones, gid=gid, uid=uid,
                                   mtime=fs.now + 1 if name.startswith("._man") else None)	# newer than man1, see mkman.py
                entries.append((name, cn))
            else:
                _, kind, major, minor, mode = item
                fmt = 0o020000 if kind == "c" else 0o060000
                cn = fs.make_inode(fmt | mode, 0, [(major << 8) | minor])
                entries.append((name, cn))
        data = dirdata(entries)
        zones = fs.store_data(data)
        mode, uid, gid = perms.get(path.rstrip("/"), (0o755, 0, 0))
        fs.inodes[n] = struct.pack(">HHLLBB9H", 0o040000 | mode, uid, len(data), fs.now, gid,
                                   2 + nsub, *(zones + [0] * (9 - len(zones))))
        return n

    emit(root, 0, True)


def main():
    out, nblocks, ninodes, hostdir = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4]
    nodes, perms = [], {}
    if len(sys.argv) > 5:
        for line in open(sys.argv[5]):
            line = line.split("#")[0].split()
            if line and line[1] == "p":
                perms[line[0]] = (int(line[2], 8), int(line[3]), int(line[4]))
            elif line:
                nodes.append((line[0], line[1], int(line[2]), int(line[3]), int(line[4], 8)))
    fs = FS(nblocks, ninodes)
    build(fs, hostdir, nodes, perms)
    fs.finish(out)
    print("%s: %d blocks, %d inodes, %d zones used" % (out, nblocks, ninodes, fs.nextz - fs.first))


main()
