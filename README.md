# Minix 1.5 → Sinclair QL

[![English](https://img.shields.io/badge/Language-English-blue)](README.md)
[![Español](https://img.shields.io/badge/Language-Español-red)](README.es.md)

Base: Minix-ST 1.5 (`src/`), 68000, no MMU. Target: QL (68008), Gold Card,
Super Gold Card (68020), sQLux. 640 KB – 4 MB RAM.

**Precompiled images:** the Releases section of this repository provides two
ready-to-use images: a 720 KB floppy disk image with a limited version of the
system, and a 16 MB QXL.WIN image with a more complete distribution.


## Building and running

```
ql/build.sh                 # kernel + image + ql/disk_minix/
ql/build_usr.sh             # every command (single files, sh, scripts, make, elvis, kermit...) -> ql/build/bin
sqlux -f ql/minix.ini       # boots from flp1 = ql/disk_minix (EXEC flp1_qlboot)
ql/mkdisk.sh                # pack disk_minix/ into build/minix_720.img (720 KB QDOS floppy)
ql/mkwin TOTAL ROOT USR     # QXL.WIN hard-disk image build/minix.win (sizes in MiB)
sqlux -f ql/minixwin.ini    # boots from win1 = build/minix.win
```

Log in as **`root`, which has no password** (on purpose: type the name at `login:`
and press Enter), or as `user`, password `resu`.

## MGR (graphical windows)

The `QL_MINIX/mgr/` tree holds a port of the MGR window system (plan, design
and phase notes in `mgr/MGR4QL_MINIX.md`). It is in the QXL.WIN image
(`/usr/bin/mgr`, `/usr/bin/mgrstart`, fonts/icons/menus in `/usr/mgr`), not in
the floppy.

Requirements: a mouse (QIMI, QIMSI, Thor or serial, see "Choosing the mouse";
in sQLux `MOUSE = QIMI`, `QIMSI` or `THOR`, with no Pointer Environment)
and **at least 896 KB of RAM** (the server needs ~164 KB; it does not fit in
640 KB). At most 8 windows.

```
ql/build_usr.sh                 # also builds mgr, libbitblit, libmgr and the clients
ql/mkwin 16 2 12                # rebuild build/minix.win with MGR included
sqlux -f ql/minixmgr.ini        # win1 = build/minix.win, 1 MB RAM, QIMI mouse
```

Log in as `root` and run:

```
mgrstart                        # = mgrstart mgr -s /etc/mgrrc : one 60x24 window with /bin/sh
mgrstart -s /etc/mgrrc2         # two windows
mgrstart -s /etc/mgrrc6         # one 85x30 window with the 6x8 font (TERM=mgr85)
```

Every window starts `/bin/login` (set `MGRSHELL=/bin/sh` to skip it, or use `shell` in the startup file); `login` keeps the `TERM` it receives, so it stays `mgr`. `mgrstart` switches the text console off (`/dev/vdu`) and restores it when
MGR exits. **Right** button: system menu on the background (`new window`, `redraw`, `quit`) / raise a
window; **left** button: the button of the program in the window; middle button: the menu
of the program (with a two-button mouse such as QIMI, press **both buttons at once**). The original
MGR has left and right the other way round: `map 0 1 2 3 4 5 6 7` in the startup file.
DEL (CTRL+right) ends a client. Inside a window `TERM=mgr` (see `/etc/termcap`), so
`vi`/`elvis` work.

Nearly all the original clients that make sense on a QL are included, about 80: demos
(`mgreyes`, `hilbert`, `ico`, `mphoon`...), clocks, icon and bitmap browsers and editors
(`browse`, `pilot`, `zoom`, `mgrsketch`), screen capture (`screendump`, `snap`, `mgrmag`),
window tools (`mnew`, `mvi`, `mless`, `ify`, `close`), mail icons, font and image converters,
printer filters and the game `mgrbd`. See `man mgrclients`, `man mgrtools` and
`man mgricons`; the ones left out and why are in section 17 of `mgr/MGR4QL_MINIX.md`.

Test programs: `blitbench` (drawing speed), `test_bitblit`,
`ptytest`, `mousetest`, `vdutest`. Timing tests need `SPEED = 1.0` (as in
`minixmgr.ini`); use `SPEED = 0` for quick functional tests.

### CAD

[QL_ACad](https://github.com/alvaroalea/QL_ACad), a 2D CAD with its own project, is integrated as one more program
for MGR: `ql/build_usr.sh` brings it to `extras/cad` (`git subtree`) and builds it, and `ql/mkwin` puts it in the
image. In a window of MGR, `cad` opens the main menu and `cad columbia` a sample drawing (`/usr/lib/cad`).
**It does not fit in 1 MB of RAM**; it works with 2 MB (`sqlux -f ql/minixcad.ini`). How to use it is in
[extras/cad/README.en.md](extras/cad/README.en.md). It is developed there, not here: see
[ql/doc/CAD.md](ql/doc/CAD.md).

### Choosing the mouse

The kernel has the drivers of the three QL mice, so **the same image works
with any of them**; MGR chooses by name, and only the chosen one is touched (the
others have no interrupt server and no hardware access; they share the same
512-byte ring; the three together cost about 770 bytes of kernel code).

| type (`-M`) | hardware | device | sQLux |
|---|---|---|---|
| `qimi` (default) | QJump QIMI interface, interrupts | `/dev/mouse` | `MOUSE = QIMI` |
| `qimsi` | QIMSI PS/2 interface in the ROM port (`$FED0-$FEDF`), polled | `/dev/qimsi` | `MOUSE = QIMSI` (replaces `ROMPORT`) |
| `thor` | CST Thor mouse port (MC6821 PIA at `$FE040`), interrupts | `/dev/thor` | `MOUSE = THOR` (needs `RAMTOP` below 1016: use 896) |
| `microsoft`, `mousesystems3`, `mousesystems5`, `mmseries`, `logitech` | serial mouse (MGR's original protocols), 1200 baud, raw | `/dev/tty1` (ser1; `-m /dev/tty2` for ser2) | `SER1 = <host device>` |

```
mgrstart                          # QIMI
mgrstart -M qimsi                 # QIMSI (options of mgr go after mgrstart)
mgrstart -M thor -s /etc/mgrrc2
MGRMOUSE=qimsi mgrstart           # the same through the environment (-M wins)
MGRSAVER=10 mgrstart              # screen saver (stars) after 10 idle minutes
mgrstart -M mousesystems3         # serial mouse on ser1
mgrstart -M mousesystems3 -m /dev/tty2
```

`-m` gives the device and `-M` the protocol. Only one mouse is active at a
time (opening another one gives `EBUSY`). The QL serial lines are 8 bits: the
Mouse Systems protocols (8 data bits) are the ones that fit; the Microsoft one
(7 bits) is accepted but the line cannot be set to 7 bits. The serial and Thor
mice have only been tried in sQLux (the Thor button wiring and the edge of the
pulses are not known: left = PA3, right = PA4 and a rising edge are assumed);
the QIMI is the one tried most. Test: `mousetest [seconds [device]]`, e.g.
`mousetest 10 /dev/qimsi`.

## Boot: how it is defined

QDOS loads nothing by itself: a `boot` file runs `EXEC <dev>_qlboot`.
`qlboot` is a normal QDOS job that finds `minix_img` on the same device,
loads and relocates it in the common heap and jumps to it; from then on that
job is Minix. Options go in the SuperBASIC variable `M$`, set before the EXEC:

```
10 M$="root=fm1 fm0=win1_a fm1=win1_b [image]"
20 EXEC flp1_qlboot
```

The variable works with any ROM, with or without Toolkit II. The EXEC parameter
string (`EXEC flp1_qlboot;"..."`) is no longer read. `M$` holds up to 255
characters; without it, or empty, the defaults are used.

| Option | Meaning |
|---|---|
| `root=fmN` | `/dev/fmN` is the root file system (default `fm0`); also `fdN` and `sdN` |
| `fmN=NAME` | map `/dev/fmN` to the QDOS file `NAME` (N = 0..15) |
| `ram=NN` | RAM disk of NN KB, formatted and mounted on `/tmp` at boot (default 0: none) |
| `NAME` | anything without `=` is the name of the Minix image to load |

Defaults: `fm0` = `<dev>minix_root`, `fm1` = `<dev>minix_usr` (only if that
file exists), where `<dev>` is the device `minix_img` was found on.
`mkwin` writes the `boot` file and honours `QLBOOT_ARGS`, e.g.
`QLBOOT_ARGS='root=fm1 fm1=win1_minix_root' ql/mkwin 16 2 12`.

After the kernel starts, `/etc/rc` writes `/etc/mtab` and mounts `/dev/fm1`
on `/usr` if it is mapped. If there is a RAM disk (`ram=NN`) it also formats
`/dev/ram` and mounts it on `/tmp`; its contents are lost at power off.
`ramsize` prints its size. `qlboot` refuses a size that leaves less than 160 KB
for programs: with `RAMTOP` 768 the limit is about 90 KB; MGR and the compiler
need much more free memory.

`/etc/rc` also checks and repairs `/usr` with `fsck -a` before mounting it, and
starts `update`, which does a `sync` every 30 seconds. The root file system is
not repaired at boot.

**Before a reset or switching off run `shutdown`** and wait for its message:
Minix keeps modified blocks in memory and without it the last changes are lost
and the file systems can be damaged. `shutdown -f` (fast, root only) also makes
`/etc/nofsck`, which the next boot removes, skipping `fsck`.

## Block and control devices

| Device | Type | Major | Status | Description |
|---|---|---|---|---|
| `/dev/fm0`..`fm15` | block | 7 | working | a QDOS file used as a Minix V1 file system (loopback). Works on emulators; not tested on a real QL yet. Served by the FLOPPY task slot (`src/kernel/qlio.c`). |
| `/dev/qlctl` | char | 8 | working | text control of the fm mappings: reading lists them, writing `fmN NAME` maps and `fmN` unmaps (`fmap`); it also has the geometry and write permission of `fd` and `sd` (`dskgeom`). |
| `/dev/rtc` | char | 9 | working | the QL clock (QDOS `MT.RCLCK`/`MT.SCLCK`): reading gives the time as decimal Unix seconds, writing sets it. Used by `qlrtc`. |
| `/dev/qdos` | char | 10 | working | QDOS files through QDOS calls (one channel at a time, closed when the descriptor is closed): write `r NAME`, `w NAME` or `d NAME` to open, then read/write the data (a directory reads as raw 64-byte QDOS headers). Used by `qdos`. |
| `/dev/vdu` | char | 11 | working | the screen for graphics programs (MGR): reading gives `row= col= base= stride= width= height= planes= mode= gfx=` (decimal; the QL screen is plain RAM at `base`, 512x256, 2 bit planes interleaved by bytes); writing `graphics` switches the text console off and clears the screen, `text` brings it back. The console is restored by itself when the last descriptor is closed (also if the process dies) and on a kernel panic. Test: `vdutest [die]`. |
| `/dev/mouse`, `/dev/qimsi`, `/dev/thor` | char | 12 (minors 0, 1, 2) | working | the QL mice: QIMI (needs `MOUSE = QIMI` in sQLux or a real QIMI, and no Pointer Environment), QIMSI (PS/2, ROM port, read by polling when the device is read or polled) and Thor (MC6821 PIA). Only one can be open at a time (`EBUSY`). For QIMI and Thor the first access links an external interrupt server (MT.LXINT), the last close removes it. Reads return 3-byte Mouse Systems style packets: `0x80 \| 4 if left up \| 1 if right up \| 2`, dx, dy (signed bytes, dy > 0 = up), steps summed up to 127 per packet. A read with nothing new fails with `EAGAIN` (poll; the QIMI raises no interrupt for the buttons, so they are sampled at each read). Write `reset` to empty the queue. Test: `mousetest [seconds [device]]`. |
| `/dev/ttypN`, `/dev/ptypN` (N = 0..7) | char | 4 (minors 3..10) and 13 (minors 32..39) | working | pseudo terminals (`NR_PTYS` in `tty.h`). The slave is an ordinary tty line (cooked/raw/cbreak, echo, DEL/`^\` signals, `stty`); a terminal emulator holds the master. Master reads block, or fail with `EAGAIN` with `O_NONBLOCK`; a read returns 0 (EOF) once the last descriptor of the slave is closed; closing the master sends SIGHUP to the slave's group; a master can be open only once (a second open fails with `EBUSY`). A process becomes the controlling process of a slave with the new `setsid()` system call (call 62) followed by `open()`. `ioctl(fd, FIONREAD, &n)` (new, ttys, ptys and `/dev/mouse`) gives the bytes that can be read at once. `ql/mgr/compat/select.c` builds `select()` on it. Test: `ptytest [vi]`. |
| `/dev/fd0`..`fd3` | block | 2 | working | the whole floppy in `flp1_`..`flp4_` by sectors (QDOS `*D2D`), 720K: 80 cylinders, 2 heads, 9 sectors; read-only until `dskgeom fdN -w`. Tested with the Trump Card ROM in sQLux. |
| `/dev/sd0`..`sd7` | block | 3 | working | the QubIDE partition linked as `win1_`..`win8_` by sectors (`*W`); the geometry is read from the partition header at the first access; read-only until `dskgeom sdN -w`. Works with the QubIDE ROM and with QubATA; tested with QubIDE 1.56 and QubATA 3.11 on an emulated IDE disk. |

`fd` and `sd` open the QDOS unit for each request (sector position
`cyl<<16|head<<8|sector`, IO.POSAB; a byte position with QubATA, the kernel finds out
which one), so the unit must have no open QDOS files
(`EBUSY` otherwise) but is free for QDOS in between. A Trump Card started with a
disk in drive 1, or a QubIDE with a bootable partition, call themselves `mdv`: that
name is tried too. They need the floppy/IDE hardware (or its emulation): the disks
that sQLux maps to host files have no `*D`/`*W`.
None of this has been tested on a real QL yet.

### dskgeom

```
dskgeom                      list the fd and sd devices that have a geometry
dskgeom sd0                  read the device and show it (finds the QubIDE geometry)
dskgeom fd0 40 2 9 [1]       set cylinders, heads, sectors [first sector]
dskgeom fd0 -w  |  -r        allow / forbid writing
```
Example, a Minix file system on a floppy: `dskgeom fd0 -w`, `mkfs /dev/fd0 720`,
`mount /dev/fd0 /mnt`. On a partition use `mkfs /dev/sd0 BLOCKS` with the number of
blocks that `dskgeom sd0` shows in its last column (at most 65535).

**`mkfs` on `/dev/sdN` destroys the QDOS files of that partition**, so use a
partition only for Minix, and do not write QDOS files on it later. `/dev/sdN` starts after
the QDOS header and map of the partition (its first sector is the `first` column), so they
stay valid and the partition can still be linked after a reset; for QDOS its directory is
rubbish. With big partitions the driver needs a lot of QDOS memory for their maps (about
4 bytes per block), taken before Minix starts and not available to it. Bigger blocks (`WIN_FORMAT`
in QubATA) make the map smaller.

To keep Minix inside QDOS files use `/dev/fmN` instead, on a partition that you have not
given to `/dev/sdN`: `M$="fm0=win1_minix_root fm1=win1_minix_usr"`. Both can
share a disk (`win1_` with files, `win2_` as `/dev/sd1`). What is written to `fmN` reaches
the disk about one second later: wait a moment after `sync` before switching off.

`root=fdN` or `root=sdN` in the `qlboot` options uses one of them as root (writable).

Notes:
- `/dev/ram` exists but its size is 0 for now.
- The root (`fm0` by default, device 0x700) cannot be remapped; a device that
  is mounted is refused too.
- `mount dev dir [-r]` mounts read-only with `-r`.  Up to 8 file systems can
  be mounted at once.
- Old disks that used `/dev/fd0`/`fd1` for the QDOS files must be regenerated
  (the nodes are now `fm`).

### fmap

```
fmap                  list the mappings
fmap N FILE           /dev/fmN is the QDOS file FILE (e.g. flp1_disk_img)
fmap -d N             remove the mapping
fmap -q N             exit 0 if /dev/fmN is mapped, 1 if not (used by /etc/rc)
```
`N` may be `N`, `fmN` or `/dev/fmN`. Example: `fmap 2 win1_data` then
`mount /dev/fm2 /mnt`.

## Users

Minix has users and groups (kernel, `login`, `passwd`, `su`, `id`, `chown`, `chgrp`).
The images come with `root` (without a password on purpose; `passwd` sets one if you want it) and `user`, password
`resu`, group `users`, home `/home/user`, with `/usr/games` in its `PATH`.

```
adduser [-n] [-u uid] [-g group] [-d home] [-s shell] [-c "name"] NAME
deluser [-r] NAME            -r: remove the home directory too
addgroup [-g gid] GROUP      new group;  addgroup USER GROUP: put USER in it
delgroup GROUP               remove it;  delgroup USER GROUP: take USER out
groups [NAME]                groups of a user
newgrp [GROUP]               go on with another group (a process has only one)
```
Owners and modes of the files in the images are in `ql/rootfs/nodes.txt` and
`ql/usrperms.txt` (`path p mode uid gid`).

`who` and `users` show who is logged in (also in the MGR windows) and `last` the history,
kept in `/usr/adm/wtmp`. That file only grows: empty it with `>/usr/adm/wtmp`.

## System version (`uname`)

`uname -a` prints `Minix ql 1.5 27Dec26 m68000 5380c223`: system, node, release, build date,
machine and git commit of the sources (with a `+` if they had uncommitted changes). The data
are in `minix_img` (new system call 63, `uname()`), so they are right even if only the
system is rebuilt. `ql/build_sys.sh` sets the date and the commit.

## Console size (`cols`)

The console has two sizes, chosen at run time:

```
cols 64      64x32, 8x8 font (default, faster)
cols 85      85x32, 6x8 font (more text, about 1.5x slower to draw)
```
`cols` just sends `ESC [ ? 3 l` (64) or `ESC [ ? 3 h` (85) to the console, so
it can also be done with `echo` from a script. Programs that read
`/etc/termcap` need to match: `TERM=minix` for 64 columns, `TERM=minix85` for
85. The games that want 80x24 (hack, atc...) are best played with `cols 85`
and `TERM=minix85`.

Set the variable with `TERM=minix85 export TERM` (one command, no `;`). The
Minix `sh` currently loses unexported variables after `;` or `&&` (it seems to
run each part in a new shell), so `TERM=minix85; export TERM` does not change
`TERM`.

## Moving files to and from QDOS: qdos

`qdos` copies files between Minix and any QDOS file system (flp, win, ram...,
the same names QDOS uses: `flp1_file`, `win1_dir_file`). It goes through QDOS
itself, so it needs no sector access and works on every device QDOS can read.

```
qdos -dl [NAME]      list a QDOS directory (default flp1_); l = long, R = recursive
qdos -r NAME         copy the QDOS file NAME to the standard output
qdos -w NAME         copy the standard input to the QDOS file NAME (replaces it)
```

Example: `qdos -r flp1_notes_txt >/tmp/notes`, `qdos -w win1_copy </bin/ls`.
If you make links (`ln /bin/qdos /bin/qdosdir`, `qdosread`, `qdoswrite`) the
program acts as that function, like `tosdir`/`tosread`/`toswrite` on the ST;
the images do not contain them. There is no conversion: QDOS text uses the
same NL as Minix.

## Clock

Minix reads the QL clock when it boots, so `date` starts with the QDOS date
(the QL clock has no time zone; Minix shows it as is). `date MMDDYYhhmm` sets
only the Minix clock. To synchronise both clocks:

```
qlrtc                show the QL clock and the Minix clock
qlrtc -s             set the Minix clock from the QL clock
qlrtc -w             write the Minix clock to the QL clock (MT.SCLCK)
```

`MT.SCLCK` sets the QDOS clock only: on a Minerva MK I (hardware) or a Gold
Card it is not kept across a reboot (see `ql/doc/TODO.md`).

## Serial ports

`/dev/tty1` = QDOS `ser1`, `/dev/tty2` = `ser2`. `stty` sets the speed, the
parity and the handshake at any moment, and the setting stays until the next
`stty` or reboot:

```
stty 9600 cts </dev/tty1      # send only while the other end allows it (ser1h)
stty -cts </dev/tty1          # ignore the handshake line (ser1i, the default)
```

A QL has one baud rate for both lines; with a **Hermes** in place of the 8049 the
kernel gives each line its own (to send at two speeds at once, Minerva is also
needed). `kermit` and ZMODEM (`rz`/`sz`) work on them.

**Printer**: `/dev/lp` is `ser1`, so `lpr FILE` prints there. Set the line first, for
example in `/etc/rc`: `stty 9600 cts </dev/lp`. For a printer on `ser2`:
`rm /dev/lp; ln /dev/tty2 /dev/lp`. A system installed before this change must replace
its old `/dev/lp` (`rm /dev/lp; ln /dev/tty1 /dev/lp`).

See [ql/doc/SERIAL.md](ql/doc/SERIAL.md) for the signals of the connectors, the
limits and the evaluation of direct access with a Hermes.

## What is in `/usr` (WIN image)

`/usr/bin` all the other commands (`make`, `ar`, `m4`, `patch`, `nroff`,
`indent`, `bawk`, `ic`, `mined`, `elvis`/`vi`, `kermit`, `rz`, `sz`, `cal`, `mref`,
`whatsnew`, `spell`, `whereis`...), `/usr/lib/dictionary` (for `spell`),
`/usr/man/man1` (read it with `man NAME`; `man intro` is a quick guide),
`/usr/tmp` (used by `elvis`), `/usr/adm`. `/etc/termcap` describes the 64x32
console (`TERM=minix`). `mdb` is not ported (`de` is):
[ql/doc/DE_MDB.md](ql/doc/DE_MDB.md).

## Image tools

| Tool | Purpose |
|---|---|
| `ql/mkroot.sh [BLOCKS [out]]` | build a root Minix FS from `ql/rootfs` (`nodes.txt` lists the device nodes) |
| `ql/tools/mkminixfs.py` | create a Minix V1 file system from a directory (max 64 MiB) |
| `ql/mkdisk.sh` | 720 KB QDOS floppy image `build/minix_720.img` (root of `FLOPPYBLOCKS` blocks, commands in `FLOPPYCMDS`, see `rootcmds.sh`) |
| `ql/mkwin T R U` | QXL.WIN of T MiB with root R and `/usr` U (needs R+U+1 <= T) |
| `ql/mkusr.sh DEST` | build the contents of `/usr` (used by `mkwin`): commands, dictionary, man pages |
| `ql/mkman.py DEST` | pack `ql/doc/man/*.txt` into the archive read by `man` |
| `ql/tools/type.py`, `ql/tools/runcmds.py` | type text into the emulator and print the console (tests; `runcmds.py` can also connect `ser1` to a host pty) |
| `ql/tools/mcc` | the compiler of every `build*.sh`: GCC with the options Minix needs, fails on `-mshort` pointer miscompiles |
| `ql/test/regress.py [-r RAMTOP] [test...]` | regression run of the commands in a private sQLux |
| `ql/tools/chk65536.sh file.c` | find GCC `-mshort` pointer miscompiles in a source file |

Disk images use the `.img` extension.

More: [ql/doc/DEVEL.md](ql/doc/DEVEL.md) (findings, decisions, status) and
[ql/doc/TODO.md](ql/doc/TODO.md) (pending).
