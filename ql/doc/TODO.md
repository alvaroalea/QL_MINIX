# Minix/QL: pending work

Status as of 2026-12-18. Everything marked as done has been tested **only in
sQLux** (Minerva 1.98 and the JS ROM); nothing has been tested on a real QL yet.

## Done (summary)

- 720 KB floppy image: `ql/mkdisk.sh` -> `ql/build/minix_720.img`.
- WIN hard disk: `ql/mkwin TOTAL_MB ROOT_MB USR_MB [out.win]`
  (the `QLBOOT_ARGS` variable passes options to `qlboot`).
- Shorter boot banner (`src/mm/main.c`).
- `mkminixfs.py`: bitmaps written in the 68000's big-endian word order. Before
  this, zones that were in use got reused and `/etc/mtab` failed.
- `/etc/mtab` is filled by `rc` with `printroot`; `df` is built with `-O0`.
- Step 1: `/dev/fm0..fm15` (major 7) = block devices mapped to QDOS files.
  Default root = `fm0`.
- Step 2: `qlboot` accepts `root=fmN`, `fmN=FILE` and the image name (image
  header `QMX3`).
- Step 3: `/dev/qlctl` (major 8) and the `fmap` utility (`fmap`, `fmap N FILE`,
  `fmap -d N`, `fmap -q N`).
- Step 4: `rc` mounts `/dev/fm1` on `/usr` when it is mapped.
- `NR_SUPERS` = 8, `NR_BUFS` = 48, `NR_BUF_HASH` = 64 (cache data in 3 chunks of
  16 blocks, `src/fs/buf.h`).
- `tools/type.py` types `_ > < | " * ? : $` and capital letters.

## Step 5: direct sector access (next)

### /dev/fd0..fd3 (major 2), drives `flp1_`..`flp4_`
- Open `flp1_*D2D` (512 bytes, double density; `H` high density, `E` extended).
- `IO.POSAB` position = `track<<16 | side<<8 | sector`. **On floppies the sector
  number starts at 1** (IDs 1..9, Trump Card source `tc_disk_access.s`); side
  0/1; tracks 0..79. To be checked on the Gold Card (`gc_flp.s`) and on real
  disks.
- Transfers: one sector per call, `D2` exactly equal to the sector size.
- Preconfigured geometry 80/2/9 (720 KB). A 1 KB block = 2 sectors and can cross
  a track boundary (9 sectors per track): convert sector by sector.
- The drive **cannot have QDOS files open** (`err.fdiu` otherwise). This clashes
  with `fmX` mapped to files on the same `flpN_` (including a root on `flp1_`).
  Detect it and return a clear error.
- Start **read-only** until explicitly configured.

### /dev/sd0..sd7 (major 3), `win1_`..`win8_`
- QubIDE: `win1_*W` opens a **partition**, not the whole disk (the whole disk is
  only reachable through the alien mode `*Wtthsd`). Sector 0..16 (the driver adds
  1), up to 16 heads, 17 sectors per track, cylinders relative to the partition.
- Check whether DV3 hard disks (Q40, Q68, CF) use `*D2D` instead of `*W`.
- Major 3 is currently a `fake_task` (`winchester_task` in `qlmain.c`): it has to
  be routed to the `FLOPPY` task (as was done for majors 7 and 8), otherwise it
  hangs.
- QubIDE `$dd` flag: devices with swapped bytes (alien); decide whether to
  support it.
- Start read-only (a wrong geometry can destroy QDOS partitions).

### Geometry utility
- Set cylinders/heads/sectors and sector base for `fdX` and `sdX` through
  `/dev/qlctl` (extend the text protocol). Sector base: 1 on floppies, 0 on
  QubIDE.
- A way to switch to read-write.

### Testing
- `TRUMP` branch of `~/src/sQLux` (already built): emulates the Trump Card with
  the real ROM. Test `fdX` end to end. `devel` also has hardware-level emulation.
- The current sQLux MCP build does not implement `*D`/`*W`.
- Optional: implement `*D` in mainline sQLux.
- Test on a real QL: read a 720 KB floppy first, then write.

## Improvements to what is already done

- `qlboot`: `root=` only accepts `fmN`; add `fdN`/`sdN` with step 5.
- `qlboot`: error messages go to the QDOS window, not to the Minix screen. The
  message for an invalid option has not been seen; check it.
- `qlboot`: consider a configuration file as an alternative to arguments.
- Two `fmX` pointing at the same file: today the exclusive open prevents it, but
  the error is a generic `EIO`. Detect it and report it properly.
- `fmap`: the kernel does not know what is mounted; the check relies on
  `/etc/mtab` (it can be bypassed by writing straight to `/dev/qlctl`). Consider
  a check in `fs`.
- `mount`: report failures better (today "not a valid file system" even when the
  real problem is that the mapped file does not exist).
- `ioctl` on block devices returns `ENOTTY` in `fs`; not needed now, but it
  limits future options.
- `printroot` looks for the root among the `/dev` nodes; with `fdX`/`sdX` their
  nodes will have to be created in `nodes.txt`.

## Known bugs

- **Minerva does not boot Minix in the user's emulator, while the JS ROM does.**
  Diagnosis from the user (not verified by me yet): Minerva needs TK2, and
  programs compiled with C read their command-line parameters incorrectly. With
  the JS ROM that works by accident; with Minerva + TK2 it works correctly; with
  Minerva alone the parameters pointer ends up at an address that makes it fail.
  To do: stop depending on the C startup code's `argc`/`argv` in `qlboot` (read
  the QDOS job parameters explicitly and validate them), and check every
  qdos-gcc program for the same problem. In sQLux it boots with both ROMs, so
  the failing case has to be reproduced with plain Minerva and no TK2.
- ~~`/bin/grep` crashes with a bus error~~ **Fixed.** Cause: at `-O2` GCC's
  bswap pass merges the two byte loads of `NEXT(p)` in `regexp.c` (`regtail`)
  into `movew %a0@(1),%d0`, an odd-address word access (address error on the
  68000; `-mstrict-align` does not stop it). Fix: `-fno-expensive-optimizations`
  in `build_lib.sh`/`build_cmds.sh`. `build.sh`, `build_sys.sh`, `build_sh.sh`
  now all have it (GCC 14.2, `-mshort`).
- **GCC 14 `-mshort` miscompile in `-ftree-ch`**: `*++p` after `p = buf-1` becomes
  `buf+65536` (65535+1 not wrapped to the 16-bit sizetype); broke `sed`'s
  `cmdline()` (no command compiled). Fix: `-fno-tree-ch` in all build scripts.
  The same fold also happens in `forwprop` (`mp[-1]` after `mp++` -> `mp+65536`, broke
  `df` `getname`), but `-fno-tree-forwprop` breaks `malloc` (`p - PTRSIZE`, size_t is
  16 bit), so `df|dd|more|readfs` (asm shows `moveq #1,dN; swap dN` / `+65536`) are built
  with `-O0` instead (`build_cmds.sh`). Check new commands with a grep of the `-S` output.
  `sed.c` also needed forward `static` declarations (and `memcmp` renamed
  `sedmemcmp`). Other miscompiles may exist; GCC 12 untested.
- Building with `-O2` breaks `df` (`getname` does not split the `mtab` line).
  Avoided with `-O0` (`build_cmds.sh`, list `df|fmap`). The responsible
  optimization has not been found; other commands may have similar problems.
- "`cat /etc/mtab` fails the first time" in the user's emulator: this was the
  bitmap bug (already fixed). **Confirm in their emulator** with a fresh WIN.
- `ls -l /etc` was not displayed properly in the test output; check it.

## Memory and RAM disk

- RAM disk: `bp_ramsize` is 0 today. Allow choosing the size from `qlboot`
  (`ram=NN`), and in `rc` do `mkfs /dev/ram N` + `mount /dev/ram /tmp`.
  Free memory after boot: 286 KB (MINIX = 371 KB).
- If `NR_BUFS` has to go above 48: add another chunk in `src/fs/buf.h` and
  `src/fs/main.c` (32,767-byte limit per object with `-mshort`).
- Requested simultaneous mounts: root, usr, RAM, one fd and one hard disk. 48
  cache blocks are enough (about 19 are pinned with a 64 MB partition); measure
  the real performance.

## Images and formats

- `minix_720.img`: root of 450 blocks without `sed` (`FLOPPYCMDS` in `rootcmds.sh`); the 520-block root does not fit. The WIN image puts every command not in the root `/bin` into `/usr/bin` (94 files).
  Shrink the root or drop commands if space is needed.
- The WIN `/usr` is empty; decide what goes in it (binaries, `/usr/include`).
- The user's example `./mkwin 8 2 12` does not fit (2+12 > 8); the script
  rejects it.
- Image naming: floppy disks are `.img`; WIN files are written as `.win` (the
  user's choice in the conversation). Confirm whether they should be `.img` too.
- Old disks (with `/dev/fd0` and `/dev/fd1`) must be regenerated: the root is
  now `/dev/fm0`.

## Documentation and repository

- **Nothing is committed.** Uncommitted changes: `ql/boot/qlboot.c`,
  `ql/build_cmds.sh`, `ql/mkroot.sh`, `ql/mkdisk.sh`, `ql/mkwin`,
  `ql/minixwin.ini`, `ql/rootfs/etc/rc`, `ql/rootfs/nodes.txt`,
  `ql/tools/mkimage.py`, `ql/tools/mkminixfs.py`, `ql/tools/type.py`,
  `src/commands/mount.c`, `src/commands/fmap.c`, `src/fs/*`,
  `src/include/minix/{boot.h,config.h}`, `src/kernel/{qlio.c,system.c}`,
  `src/mm/main.c`, `ql/doc/TODO.md`, `ql/doc/DEVEL.md`, `README.md`.
- `QL-PORT.md` was renamed to `README.md`; the development notes moved to
  `ql/doc/DEVEL.md`.
- `README.md` now documents the devices, `qlboot` options, `fmap`, `mkdisk.sh`
  and `mkwin`. The findings (big-endian bitmaps, 32 KB per-object limit, the
  `-O2` problem in `df`) still have to be added to `ql/doc/DEVEL.md`.
- Project memory: device plan in
  `~/.claude/projects/-home-alvaro-src-QL-MINIX/memory/project_block_device_plan.md`.
