# Minix/QL: pending work

Status as of 2026-12-27. Everything marked as done has been tested **only in
sQLux** (Minerva 1.98 and the JS ROM); nothing has been tested on a real QL yet.

## Done (summary)

- 720 KB floppy image: `ql/mkdisk.sh` -> `ql/build/minix_720.img`.
- WIN hard disk: `ql/mkwin TOTAL_MB ROOT_MB USR_MB [out.win]`
  (the `QLBOOT_ARGS` environment variable passes options to `qlboot`, in `M$`).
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

## Other ST leftovers

`src/kernel/clock.c` no longer touches the ST hardware on the QL, but other files
still come from ST-Minix (`st*.c` names, `stclock/`, `stterm/`, `atari/`); see the
`MACHINE == ATARI` / `MACHINE == QL` conditionals in `src/include/minix/config.h`.

Review of 2026-12-27.  Not compiled, nothing of them is in the images: `stmain`, `stfloppy`,
`stwini`, `stdma`, `stkbd`, `stvdu`, `stdskclk`, `rs232`, `stmpx.s`, `stdskclks.s`, `copy68k.s`, most
`st*.h` and `src/commands/{atari,stclock,stterm}`.  Compiled and needed in spite of the name:
`stshadow` (fork without MMU), `stcon`, `stdmp` (F1-F3 dumps), `stfnt` (8x8 font).  Compiled and
useless on the QL:
- `printer_task`, `winchester_task` (`qlmain.c`): empty tasks, 512 bytes of stack each.  The task
  numbers of `com.h` (and `ps`) count on them.
- `keypad`, `app_mode` (`qlstub.c`): written by `qlvdu.c`, never read.

Removed from the QL kernel on 2026-12-28: `stprint.c` (`/dev/lp` is now `ser1`), the F5 key (debug
output to the printer) and `askdev`/`fastload` (root in the RAM disk loaded from floppies).

## Step 5: direct sector access (done 2026-12-23, emulators only)

`/dev/fd0..3` (major 2) and `/dev/sd0..7` (major 3), `do_sect` in `src/kernel/qlio.c`,
both served by the FLOPPY task; utility `dskgeom`; see README.md. Facts checked with the
real ROMs (Trump Card 2.19 and QubIDE 1.56, both emulated at hardware level):
- `flpN_*D2D`: first sector number 1. `winN_*W`: first sector number 0, relative to the
  partition; header `QLW1`, sectors per track at `$1A` (word), tracks at `$1E` (word),
  heads at `$2A` (byte), sectors per block at `$20`, blocks of the map at `$22` (words).
- QubATA 3.11 takes a byte position in `*W` instead of cylinder/head/sector, and does not
  link a partition whose map is damaged: `/dev/sdN` starts after the map.
- Both cards call themselves `mdv` when they can boot; the kernel tries that name too.
- Test emulator: sQLux `mcp-bridge` (`TRUMPROM`; `QUBIDEROM` and
  `DEVICE = IDEn,file,qubide`).
- `fmN` files on a real disk driver need free QDOS memory (slave blocks: `qlboot` leaves
  64K) and FS.FLUSH (`$41`; `fm_flush` in `qlio.c`, 1 s after a write).

Pending:
- Test on a real QL (floppy read first, then write), Gold Card/SGC (`*D2D`, `*D2H`: HD disks
  need another name, not supported) and other hard disks (Q40, Q68, DV3).
- QubIDE alien mode (`*Wtthsd`, whole disk, swapped bytes): not supported.
- `mkfs` does not know the size of the device: give the number of blocks by hand.
- One QDOS open/close per 1 KB block: measure on real hardware.

## Users (done 2026-12-23)

`adduser`, `deluser`, `addgroup`, `delgroup`, `groups`, `newgrp`; `user`/`resu` in the
images. `crypt()` read past the end of its bit array (the last character of the hash
depended on the stack): fixed. `root` has no password on purpose (see README.md).

Login accounting (2026-12-27): the images have `/etc/utmp` (emptied by `/etc/rc` at boot) and
`/usr/adm/wtmp`, so `who`, `users` and `last` work (they are in `/usr/bin`, not in the floppy).
`init` does not write `utmp` if `wtmp` is missing. `login` enters pseudo terminals with their
real name (`ttypN`), and `mgrstart` records the logout of the MGR windows. `wtmp` only grows:
empty it by hand with `>/usr/adm/wtmp`.

FS (original Minix 1.5): a signal does not interrupt a process blocked reading or writing a
pipe (`do_unpause` in `src/fs/pipe.c`); its handler runs when the pipe moves. `mgrstart` reads
its pipe with `O_NONBLOCK` because of this.

## Improvements to what is already done

- `qlboot`: error messages go to the QDOS window, not to the Minix screen.
- `fmap`: the kernel does not know what is mounted; the check relies on
  `/etc/mtab` (it can be bypassed by writing straight to `/dev/qlctl`). Consider
  a check in `fs`.
- `ioctl` on block devices returns `ENOTTY` in `fs`; not needed now, but it
  limits future options.
- `uname`: the machine is always `m68000`; the kernel could find out a 68020 (Super Gold Card).

## Known bugs

- **Fixed 2026-12-27, found by the regression run and by an audit of all the compiled code:**
  31 files read or wrote 64 KB away (`sed` hung, `fgrep`, `grep`, `ls`, `tar`, `find`, the kernel's
  `printk`...; now `tools/mcc` does not let it happen); `compress` wrote its 36 KB table outside
  its memory and killed the shell; `btoa` made bad files (GCC supposes that a signed integer
  never overflows: `-fwrapv`); `readfs` crashed (it used the FS's `struct buf`, which has only
  pointers in this port); `tsort` lost lines, `sed l` printed nothing, `cmp` failed with pipes,
  `indent` wrote past the end of its line buffer; `fopen` of a 21st file; `umount fm1` removed
  `fm10` from `mtab`; MM killed with "Memory fault" the programs that had filled their memory
  (`adjust` in `src/mm/break.c`), now they can say "out of memory".

- **Fixed 2026-12-27: Minerva without TK2 did not boot Minix.** The C runtime of `qlboot`
  (`_envsetup`, before `main`) copied the TK2 default directories through the pointers at
  `$AC/$B0/$B4` of the system variables; without TK2 they are 0 and the length came from ROM
  address 0 (`$4C02` in Minerva, 3 in JS), smashing the stack. `qlboot` has its own empty
  `_envsetup` and reads its options from the SuperBASIC variable `M$`, not from `argc`/`argv`.
  sQLux always sets those pointers: to reproduce, `POKE_L` 0 to 164012, 164016 and 164020
  before the EXEC. Any other qdos-gcc program for the QDOS side needs the same `_envsetup`.
  **Confirm in the user's emulator.**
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

- RAM disk: done 2026-12-27. `ram=NN` in `M$` sets `bp_ramsize` (default 0); `rc` asks
  `ramsize`, formats `/dev/ram` and mounts it on `/tmp`.
- `sh` said `ls: not found` when there was no memory for the program: MM answers `EAGAIN` and
  the shell went on with the rest of the `PATH`. Now it says `not enough memory`.
- **Fixed 2026-12-27: memory corruption after `fork`.** `cp_mess` (`src/kernel/proc.c`) cut the
  distance to the shadow image to 16 bits, so with a shadow more than 32 KB away the message
  went to other memory. With `ram=88` it hit the cached i-node of `/etc` and nobody could log in.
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
- [ ] `ar` is in `/usr/bin`; check that `ld` accepts the archives it writes (today `libc.a` is built on the PC
      with `tools/mkar.py`).
- [ ] `make` is in `/usr/bin`; write the Makefiles (the tree has none in use: `build*.sh` are host shell scripts).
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

- `minix_720.img`: root of 454 blocks (`FLOPPYBLOCKS` in `rootcmds.sh`) with `FLOPPYCMDS` = `ROOTCMDS`
  without `diff od du wc` (no room since the kernel grew); the disk is full. It has no `/usr`.
  The WIN image puts every command not in the root `/bin` into `/usr/bin` (about 150 files), plus
  `/usr/lib/dictionary`, `/usr/man/man1`, `/usr/tmp`, `/usr/adm` (`mkusr.sh`).
- Image naming: floppy disks raw images are`.img` and they are created with `qltools`; hard disk partitions images are QXL format written as `.win` with `qxltool` 

## Programs for `/usr`: status (2026-12-19)

Built by `ql/build_usr.sh` (single files with `build_cmds.sh`, the shell, the
scripts with `build_scripts.sh`, the multi-file programs with `build_dir.sh`),
installed by `ql/mkusr.sh` into `/usr` of the WIN image. All tested in sQLux
only. `ql/tools/mcc` checks the wrong pointers of GCC (see
DEVEL.md, "GCC -mshort").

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
  text files `ql/doc/man/*.txt` (by hand) and `ql/doc/man/auto/*.txt` (made by `ql/genman.py`
  from the `.6` pages of the BSD games and the comments and usage messages of the Minix
  commands; run it by hand, it needs groff), packed with their index by `ql/mkman.py`.

Known problems / to do:
- `nroff`: no macro package, so `-man` does not work.  Its README announces a
  `tmac.an`, but the 1.5 sources do not have it, and the BSD ones need `.if`, traps and
  diversions, which this nroff lacks.  (Fixed 2026-12-28: a text shorter than one line was not
  printed; bug of the original, the same on a PC.)
- `man`: these have no page nor any documentation to make it from: `banner cat chmem ci clr co
  crc dd df dhrystone echo ed expr fgrep fortune getlf id inodes login lpr nm passwd printenv pwd
  rev sed sh shar size strip stty su sum sync time traverse ttt tty update whoami` (and the test
  programs `test_bitblit cursetest nbtest tickt`).  `genman.py` prints this list.
- `spell` takes a long time (comm reads the whole dictionary; the QL file
  access is slow). A smaller or faster dictionary would help.
- `kermit`: file transfer (`send`/`receive`) not tested (no kermit on the host, only
  `connect`); the lock directory `/usr/spool/uucp` is created by `mkusr.sh`.
- Serial on real hardware (and at 19200 baud) is untested; the sQLux pty is unthrottled.  To
  try on a QL: `stty cts` with a printer; a serial mouse; and with a Hermes, two speeds
  (mouse at 1200 on one port, printer at 9600 on the other), with Minerva and with another ROM.
- Parallel printers: write to a QDOS device (`par`) from the kernel.
- Stack+heap room of every command is a table in `build_cmds.sh` /
  `build_dir.sh` (what `fixbin` did with `chmem`): measure and tune. Low-memory
  machines (640 KB) may not be able to run two big programs at once
  (`cdiff` + `diff` failed with 55 KB each).
- `de`: ported (2026-12-19), works on `/dev/fmX`; built with `de_align.h` (struct tchars alignment, see DEVEL.md). `de -r` untested/limited. `mdb`: not ported yet, see `DE_MDB.md`.
- `atari/`, `stclock/`, `stterm/`: see "Other ST leftovers".
- Native C compiler (2026-12-20, see `TOOLCHAIN.md`): `cc` = cpp + c68 + as68 +
  ld work inside Minix (`/usr/include`, `/usr/lib/{crtso.o,libc.a,c68rt.o}`
  installed by `mkusr.sh` from `build_devel.sh`).  Floating point works in the
  language (soft float, `rt/softdf.c`) and in libc (`%f`, strtod, atof,
  vfprintf, `<math.h>`); missing: a libc built by `cc` itself (it is built on the host), `/usr/src` and a
  `make` run that rebuilds the commands inside Minix, 8 character symbols,
  RAM check on 640 KB machines (c68 needs about 250 KB free).
- Regression run of the commands: `ql/test/regress.py` (tests in `regress_tests.py`; -r 768 for
  a small machine, where the big programs say "not enough memory").  2026-12-27: 205 tests, all
  right with 4 MB.  Not covered: the programs that need a keyboard or the screen (`mined`,
  `elvis` in visual mode, `more`, `getlf`, most games), serial lines and MGR.
- `diff` keeps in memory the lines that differ: more than about 200 in a row is "out of memory".

## MGR clients

- [ ] `calctool` (the calculator of Rich Burridge).  The HOWTO of MGR names it, but among the clients
  "distributed separately": it is not in `mgrsrc` nor in `mgrusr`.  Sources:
  [2.4, 1990](https://ftp.math.utah.edu/pub/mirrors/www.tuhs.org/Unix_Usenet/comp.sources.misc/1990-January/000985.html)
  (comp.sources.misc) and [2.4.9](https://sources.debian.org/src/calctool/2.4.9-10/) (Debian), both with a
  `mgr.c`.  Nothing downloaded nor tried yet.  Before the port:
  - read its license: Debian has it in `non-free`, and this repository is public.  The one of
    [SourceForge](https://sourceforge.net/projects/calctool/) is LGPL, but it is the one of Solaris 8: see if it
    still has `mgr.c`;
  - see if its window fits in 512x256;
  - floating point is done by software (`-math` of `tools/mgrcc`).

## Documentation and repository

- `README.md` now documents the devices, `qlboot` options, `fmap`, `mkdisk.sh`
  and `mkwin`. The findings (big-endian bitmaps, 32 KB per-object limit, the
  `-mshort` miscompiles) are in `ql/doc/DEVEL.md`.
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
