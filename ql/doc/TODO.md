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

- `/dev/rtc` (major 9) and `qlrtc [-s|-w]`: the QL clock through `MT.RCLCK`/`MT.SCLCK`
  (`qd_rtc_get/set` in `src/kernel/qlqdos.c`, shared by `/dev/rtc` and `init_clock`).
  `init_clock` sets Minix' date from the QL clock at boot. The ST-only parts of
  `clock.c` (MFP timer) are under `MACHINE == ATARI`.
- `date` is built with `-O0` (`-O2` gave "Date: bad conversion", the `-mshort` miscompile below).

- `/dev/qdos` (major 10) and `qdos` (`-d[lR]`, `-r`, `-w`): copy files between Minix and
  QDOS through QDOS calls (`do_qdos` in `src/kernel/qlio.c`; `fs/device.c:ql_close`
  tells the task when the last descriptor is closed, so a dying process does not leave
  the channel open). Checked in sQLux with `flp1_`: directory, text, and a binary copy
  identical to the original.

## qdos: pending

- Recursive listing (`-R`) is written but not tested: sQLux's `flp1_` has no
  sub-directories. Check on a real `win1_`/SMSQ with sub-directories how QDOS names the
  entries (it assumes `NAME_` opens the sub-directory).
- Only one transfer at a time (a second `qdos` gets "cannot open").
- No delete/rename/mkdir, no wildcards, no copy of QDOS file headers (type, dataspace,
  dates): executable QDOS files are copied as plain data.
- Direct sector access (reading a QDOS disk without QDOS, or a disk QDOS cannot mount)
  is not needed for this and stays in step 5.
- `mkminixfs.py` has no hard links, so `qdosdir`/`qdosread`/`qdoswrite` are not in the
  images (`ln` them by hand). Could be added to `mkminixfs.py`.

## Clock: keeping the time across reboots (later)

`MT.SCLCK` only sets the QDOS clock. A Minerva MK I (the hardware) and a Gold
Card do not keep it across a reboot, so `qlrtc -w` should also write the real RTC
when there is one:
- Minerva MK II (hardware RTC, I2C): detect it and write the time through I2C.
- Gold Card / Super Gold Card: write the RTC registers (memory-mapped accesses).
- Original ZX8302: the counter is written by `MT.SCLCK`; check whether it needs the
  special write sequence when we bypass QDOS.
- Probably a `qlrtc -w` option or a second `/dev/rtc` command, with a detection step
  so nothing is written to hardware that is not there.

## Other ST leftovers (decide)

`src/kernel/clock.c` no longer touches the ST hardware on the QL, but other files
still come from ST-Minix (`st*.c` names, `stclock/`, `stterm/`, `atari/`); see the
`MACHINE == ATARI` / `MACHINE == QL` conditionals in `src/include/minix/config.h`.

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

- **Fixed 2026-12-19: `free()` in libc was broken.** `NextSlot(p)` = `*(p - PTRSIZE)` was
  compiled by GCC `-mshort` as `p + 65532` (pointer minus a 16-bit `size_t` becomes a
  zero-extended offset), so every `free()` followed by `malloc()` aborted with "assert failed in
  lib/malloc.c" (found with `mref`, which closes and reopens files). The macro now uses
  `(long)` arithmetic. Everything linking libc was rebuilt.
- GCC `-mshort`: the same fold in other forms (`p[-1]`, `*(p - 1)`, `*--p`) is avoided in the new
  multi-file programs with `-fno-tree-forwprop` (`build_dir.sh`) plus manual fixes in `mined2.c`
  (`previous()` macro) and `nroff/low.c`. `ed` (in the root `/bin`) had one such site
  (`*(src - 2)` in the `[a-z]` range code): it is now built with `-fno-tree-forwprop`.
- `cdiff` was crashing (SIGILL) because it ran out of stack/heap with the default 12 KB; fixed with
  the stack table in `build_cmds.sh`. Other 8086-era programs may need the same.

## Memory and RAM disk

- RAM disk: `bp_ramsize` is 0 today. Allow choosing the size from `qlboot`
  (`ram=NN`), and in `rc` do `mkfs /dev/ram N` + `mount /dev/ram /tmp`.
  Free memory after boot: 286 KB (MINIX = 371 KB).
- If `NR_BUFS` has to go above 48: add another chunk in `src/fs/buf.h` and
  `src/fs/main.c` (32,767-byte limit per object with `-mshort`).
- Requested simultaneous mounts: root, usr, RAM, one fd and one hard disk. 48
  cache blocks are enough (about 19 are pinned with a 64 MB partition); measure
  the real performance.

## Self-hosting: compile Minix on the QL itself (pending, 2026-12-21)

State: `cc` (cpp -> c68 -> as68 -> ld) works inside Minix at 1024 KB, including floating point and big
sources (ed.c, 41 KB: cpp and c68 OK; as68 + link of the full ed.c still to be confirmed, it takes over an hour
in sQLux).  Missing to rebuild everything on the QL:
- [ ] Confirm `cc -c ed.c` + `cc -o edx ed.o` end to end (as68/ld with 58 KB of .s), and time it.
- [ ] `ar` (create/replace/list archives) in C for Minix; today `libc.a` is built on the PC with `tools/mkar.py`.
- [ ] `make` for Minix (the tree has no Makefiles in use: `build*.sh` are host shell scripts).
- [ ] Rebuild libc (`ql/lib` + `src/lib`) and some commands on the target and compare with the PC objects.
- [ ] Kernel, mm, fs, init built on the target (they need gcc `-mshort`-like 16 bit int semantics from c68 `-int=16`,
      check assembler files `qlmpx.s`, `qlsys.s`, `lgcc.s`, which use GNU `as` syntax: port to as68/vasm syntax).
- [ ] Boot image on the QL: own `ld` with base address + flat binary + relocations, and `mkimage` in C
      (replaces `tools/mkimage.py` + host ld/objcopy), plus the `qlboot` loader build.
- [ ] 768 KB machines: c68 does not start (needs ~190 KB contiguous); split front/back end, `-Os`, `BLKLEN` 1 KB.
- [ ] Speed: compiling in sQLux is very slow for big files; look for hot spots (profile c68).
- [ ] Audit other code over 32 KB for gcc `-mshort` pointer truncation (kermit, sed, mined, compress, indent,
      more, sz, fsck, kernel/system.c): `PD`/`PA` style casts, `read()`/`write()` in <= 16 KB pieces.

## Images and formats

- `minix_720.img`: root of 480 blocks (`FLOPPYBLOCKS` in `rootcmds.sh`) with `FLOPPYCMDS` = `ROOTCMDS`
  (now with `sed`) + `cal mref whatsnew`; 27 sectors of the disk are left free. It has no `/usr`.
  The WIN image puts every command not in the root `/bin` into `/usr/bin` (about 150 files), plus
  `/usr/lib/dictionary`, `/usr/man/man1`, `/usr/tmp`, `/usr/adm` (`mkusr.sh`).
- Image naming: floppy disks raw images are`.img` and they are created with `qltools`; hard disk partitions images are QXL format written as `.win` with `qxltool` 

## Programs for `/usr`: status (2026-12-19)

Built by `ql/build_usr.sh` (single files with `build_cmds.sh`, the shell, the
scripts with `build_scripts.sh`, the multi-file programs with `build_dir.sh`),
installed by `ql/mkusr.sh` into `/usr` of the WIN image. All tested in sQLux
only. Run `ql/tools/chk65536.sh file.c` on new sources (see DEVEL.md,
"GCC -mshort").

Done and tested:
- `cal`, `mref`, `whatsnew` (also in the 720 KB floppy: root of 480 blocks, with
  `sed`).
- Scripts: `true`, `whereis`, `spell` (needs `/usr/lib/dictionary`, made by
  `mkdict.sh`, words of up to 8 letters, 260 KB), `svclog`, `fixbin` (reduced
  for the QL: no chmem, no Atari/PC parts).
- `make`, `ar`, `m4`, `patch`, `nroff`, `indent`, `bawk`, `ic`, `mined`, `elvis`
  (with `ctags`, `ref`, `virecover`), `kermit` (`connect` on `/dev/tty1` works against a host echo),
  `rz`/`sz` (ZMODEM both ways tested against lrzsz; see SERIAL.md).
- `/etc/termcap` (entry `minix`/`ql`, 64x32) so `elvis`, `mined`, `ic`, `man`
  and `nroff` can use the screen.
- `man` reads `/usr/man/man1` (the original path); pages are the
  text files `ql/doc/man/*.txt`, packed by `ql/mkman.py`.

Known problems / to do:
- `nroff`: the last paragraph is only printed after a break (end the text with
  `.br`); no macro package (`/usr/lib/tmac/tmac.an` is not in the sources), so
  `-man` does not work.
- `spell` takes a long time (comm reads the whole dictionary; the QL file
  access is slow). A smaller or faster dictionary would help.
- `kermit`: file transfer (`send`/`receive`) not tested (no kermit on the host, only
  `connect`); the lock directory `/usr/spool/uucp` is created by `mkusr.sh`.
- Serial on real hardware (and at 19200 baud) is untested; the sQLux pty is unthrottled.
- Stack+heap room of every command is a table in `build_cmds.sh` /
  `build_dir.sh` (what `fixbin` did with `chmem`): measure and tune. Low-memory
  machines (640 KB) may not be able to run two big programs at once
  (`cdiff` + `diff` failed with 55 KB each).
- `de`: ported (2026-12-19), works on `/dev/fmX`; built with `de_align.h` (struct tchars alignment, see DEVEL.md). `de -r` untested/limited. `mdb`: not ported yet, see `DE_MDB.md`.
- `atari/`, `stclock/`, `stterm/`: Atari ST specific, still undecided (drop them).
- Native C compiler (2026-12-20, see `TOOLCHAIN.md`): `cc` = cpp + c68 + as68 +
  ld work inside Minix (`/usr/include`, `/usr/lib/{crtso.o,libc.a,c68rt.o}`
  installed by `mkusr.sh` from `build_devel.sh`).  Floating point works in the
  language (soft float, `rt/softdf.c`) and in libc (`%f`, strtod, atof,
  vfprintf, `<math.h>`); missing: a libc built by `cc` itself (it is built on the host), `/usr/src` and a
  `make` run that rebuilds the commands inside Minix, 8 character symbols,
  RAM check on 640 KB machines (c68 needs about 250 KB free).
- Only the commands built before the 2026-12-19 `malloc` fix were run with the old
  `free()`; everything was rebuilt, but a full regression run of every command
  has not been done.

## Documentation and repository

- `README.md` now documents the devices, `qlboot` options, `fmap`, `mkdisk.sh`
  and `mkwin`. The findings (big-endian bitmaps, 32 KB per-object limit, the
  `-O2` problem in `df`) still have to be added to `ql/doc/DEVEL.md`.
- Project memory: device plan in
  `~/.claude/projects/-home-alvaro-src-QL-MINIX/memory/project_block_device_plan.md`.
- Self hosting of the boot image (goal: build toolchain and Minix on the QL itself): `tools/mkimage.py`
  (QMX3 image for `qlboot`) and `tools/mkexe.py` use the host GNU ld/objcopy.  Needed: own `ld` able to link at a
  given base (`-T`/`-Ttext`) and write a flat binary + relocations, and a small `mkimage` in C (or sh + helper)
  that joins kernel, mm, fs, init.  `qlboot` itself does not change.
- c68 memory at RAMTOP 768 (2026-12-21; 289 KB free after boot, `update` 13 KB, `sh` 53 KB, `cc` 20 KB resident):
  c68 = 128 KB text + 4 KB data + 13 KB bss + heap/stack.  Done: `out68k_q` (QMAC output) removed under `MINIX`
  (-5 KB); `cc` is now a C program (`devel/cc.c`, `build_cc.sh`; the old script is `devel/cc.sh`) so the second
  `sh` is gone; `C68MEM=bytes cc ...` runs a `chmem`ed copy of c68.  Measured: from the login `sh` c68 runs with
  30000..60000 (hello), with 90000 it does not start; under `cc` even 45000 does not start (needs ~190 KB
  contiguous, about 170 KB is free).  So 768 KB is NOT enough for c68 as it is; 1024 KB works (default 90000).
  Big sources (ed.c, 41 KB) now go through cpp and c68 at 1024 KB: causes were `read()` >32 KB, malloc sign
  extension (`src/lib/ansi/malloc.c`, 2 lines), 16 bit pointer differences/offsets (`PD`/`PA` in cccp.c) and
  `%zd`; `cc` sizes the heap of cpp and c68 from the source size (see `TOOLCHAIN.md`).  Other sources over
  32 KB in the tree (kermit, sed, mined, compress, indent, more, sz, fsck, kernel/system.c) and every command
  built before the malloc fix keep the old libc until rebuilt (`build.sh`).
  Next if 768 KB matters: split c68 into front/back end processes (~60 KB less code each, needs the expression
  trees written to a file between passes), `-Os`, `BLKLEN` 4 KB -> 1 KB.
