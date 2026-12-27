# Minix/QL: development notes

## Findings on the ST port
- fork() without MMU = "shadowing" (`src/kernel/stshadow.c`): the child keeps
  the parent's addresses; images are swapped in RAM (`flipclicks`) on context
  switch. exec relocates the binary at load time (`src/mm/exec.c`, GEMDOS
  relocation table, longs only). MM/FS are hardware independent.
- Hardware-specific: kernel `st*.c`, `stmpx.s`, `stdskclks.s`, `rs232.c`,
  `lib/atari/*.s` (ACK EM runtime helpers + crt/sendrec/catchsig/setjmp).
- Syscalls use `trap #0` (lib/atari/sendrec.s). On QDOS TRAP #0 = enter
  supervisor mode, so the syscall stub must be redesigned.

## Decisions
1. I/O through QDOS ROM (traps #2/#3): keyboard, serial, storage.
   Own code for console (framebuffer 0x20000), clock, scheduler, memory.
2. Root FS = Minix FS inside a QDOS file (loopback image) accessed with
   FS.POSTN/IO.FSTRG; `qdosdir/qdosread/qdoswrite` tools for QDOS media.
3. Code must be plain 68000 (68008/Gold Card) with the exception frame
   isolated so 68020 (SGC) can be supported (format word, MOVE SR priv.).
4. Minix runs as a QDOS job; 50 Hz tick from the QDOS poll list
   (MT.LPOLL), not from vector patching (QL vectors are in ROM).
5. Toolchain: gcc m68k cross (`-m68000 -ffreestanding -std=gnu89`) + GNU as.
   Drops the ~35 ACK EM runtime helper files in lib/atari.

## Phases
1. QDOS job "hello" on sQLux (vasm), print to framebuffer.
2. Kernel skeleton: context switch, tick, console.
3. Block driver on QDOS file; MM/FS/init/sh.
4. qdos* tools, serial, national keyboards.
5. Hardware variants (SGC 68020), real-hardware testing.

## References
1. Atari ST port of Minix 1,5, forked in the repository from https://github.com/EmmanuelKasper/minix-st-1.5
2. Original Minix 1.5 source code, available here: https://github.com/vatsalj17/unix-history-archive/tree/main/Minix1.5
3. Macintosh port of Minix 1.5, available here: https://github.com/macminix/MacMinix
4. Comodore Amiga port of Minix 1.5, not used but available here: https://aminet.net/misc/os/Minix_Amiga.tgz 

## Dev environment (verified 2026-12-17)
- Toolchain: `~/qdos-gcc16/bin` (GCC 16.2, `qdos-gcc`). Link workaround until
  the libc.a index is fixed: `-Wl,-u,.GXLMUL -Wl,-u,__MT_IPCOM`.
- Emulator: `~/src/sQLux-mcp/build/sqlux` (not the toolchain's copy).
- Tests: `ql/tools/qtest.py --cwd <dir with sqlux.ini> --shot x.png --mem 0x20000:16`
  starts a private headless sQLux through its MCP bridge, never touches the
  session's own instance.
- Phase 1 done: `ql/phase1` (hello job drawing into the framebuffer, booted
  from a host directory mapped as FLP1 via `boot` BASIC file).

## Phase 2 findings (verified on Minerva 1.98 and JS, sQLux)
- **Syscall entry = TRAP #5..#15 via MT.TRAPV** (`trap #1`, d0=7, d1=-1 for the
  current job, a1=table). Vector for TRAP #n is read from `a1 + 0x0c + 4*n`
  (so `a1 = &vec[0] - 0x20` for TRAP #5). The table is **per job**: poking
  sysvar $50 directly is undone by the scheduler. The handler runs in
  supervisor mode (SR=$2000) on the QDOS supervisor stack, stacked frame is a
  normal 68000 one, and ends with `rte`. `trap #0` stays free for QDOS.
  => all Minix processes live in ONE QDOS job; Minix's `trap #0` becomes
  `trap #5` in `lib/*/sendrec.s` and the kernel entry.
- **Tick**: MT.LPOLL (`trap #1`, d0=28, a0=link block {next, routine}) calls
  the routine at 50 Hz (measured 49.6/s). Link block must stay in memory.
- **Constraint**: QDOS traps compute the sysvar base as `sp & 0xFFFF8000`, so
  they must be called with SP inside the 32 KB block at $28000. Any Minix
  task stack elsewhere needs a switch back to the QDOS supervisor stack
  around QDOS I/O calls.
- Experiments: `ql/phase2/trap5.c`, `ql/phase2/poll.c`
  (run with `ql/tools/qtest.py`, `--ini js.ini` for the original ROM).

## Phase 2c: toy kernel with preemption (verified, Minerva 1.98 + JS)
`ql/phase2/toy/` (`toy.c`, `gen_procs.py` -> `procs.inc`; run with
`toy.ini`/`toyjs.ini`). Three user-mode processes with private stacks,
syscall + yield through TRAP #5, round-robin; 0 register errors and 0 CCR
errors over ~400 preemptions (each process continuously checks d3-d7,a2-a5
and the condition codes).

How preemption works (all QDOS-ROM independent):
- QDOS interrupt handler and traps derive the sysvar base from SP, so Minix
  code must run in USER mode (SSP = QDOS supervisor stack) and the kernel on
  that stack; supervisor-mode tasks with private stacks are impossible.
- The MT.LPOLL routine (50 Hz) acts only if: our job is current (`sv+$64`),
  no preempt pending, the frame at `base-6` has S=0 and the word before the
  stacked PC is not `trap #5` (a trap frame is also at `base-6`; that test
  tells it apart from an interrupt frame, errors only skip a tick).
  It then rewrites the stacked PC to `pstub` and records PC/SR.
- `pstub` (user mode) pushes d0 on the user stack and does `trap #5` with
  d0=-1; the kernel pops d0, restores PC and CCR from the saved values and
  reschedules. The preempted process sees no difference.
- Kernel entry `k5` saves d0-a6+USP on the QDOS stack, calls C
  `kernel(frame*)` which copies frames in/out of the proc table, restores,
  `rte`. This is the shape `stmpx.s` has to take.

## Kernel port analysis (src/kernel, Minix-ST 1.5)
- **int is 16 bits** in the ST port (`sendrec.s`: `move.w 4(sp),d1; move.l
  6(sp),a0`). Keep it: smaller/faster on the 8-bit-bus 68008. Needs a compiler
  with `-mshort`. qdos-gcc 16 REFUSES it ("QDOS R1 requires ... 32-bit int"),
  so kernel/mm/fs/libc/commands are built with a generic ELF `m68k-linux-gnu-gcc`
  (`-m68000 -mshort -std=gnu89 -ffreestanding -fno-pic`) and `ld`/`objcopy`;
  qdos-gcc/vasm remain for the QDOS-side boot loader job.
  (On this host only `cpp-12-m68k-linux-gnu` is installed; cc1 is missing:
  `sudo apt install gcc-m68k-linux-gnu`.)
- ST kernel structure to adapt: `stmpx.s` (save/restart + vector table) ->
  new `qlmpx.s`; `stmain.c` main() builds proc table from `sizes[]`;
  tasks run in S-mode with their own stacks (psw 0x2200): impossible here
  (see phase 2c) -> tasks run in USER mode in the same job; `lock()/unlock()/
  restore()` (privileged SR ops) become a `nopreempt` flag honoured by the
  poll routine; missed ticks are replayed on the next kernel entry.
- `proc[]` starts with `struct stackframe_s` (d0-a6, sp, pc, psw): matches the
  toy kernel frame idea; `restart` must force user mode (psw & 0xff).
- Boot image: `tools/build.c` concatenates kernel+mm+fs+init and relocates
  them for load address 0 using the GEMDOS reloc tables. For QL the image
  is loaded at a runtime address: keep the reloc list in the image and let
  the QDOS loader job add the base. Replace `tools/boot.s` by that loader.
- QDOS services (disk image file, keyboard, serial) are reached from tasks via
  a new kernel call that switches to the QDOS supervisor stack, executes the
  QDOS trap, and returns (ERR.NC -> retry/yield).

## Status: kernel boots (milestone 1, 2026-12-18)
`ql/build.sh` builds everything; `ql/tools/runminix.py [ini] [png] [secs]`
boots it in a private headless sQLux and prints the dummy counters.
Verified on Minerva 1.98 (768 KB, 4 MB) and JS (640 KB).

What runs: the real Minix 1.5 kernel (proc.c, system.c, clock.c, tty.c,
memory.c, ... unchanged except for `MACHINE == QL` conditions) with its tasks
(TTY, clock, sys, mem, printer stub, floppy, winchester stub, idle) in user
mode inside one QDOS job; 3 dummy "mm/fs/init" programs (ql/dummy) get
scheduled by Minix priorities: mm/fs block in receive(ANY), init is preempted
at 50 Hz.  New files: `src/kernel/{qlmpx.s,qlsys.s,qlmain.c,qlvdu.c,qlutil.c,
qlstub.c,ql.ld}`, `ql/boot/qlboot.c` (QDOS loader job), `ql/tools/mkimage.py`
(image packer with relocation by double-link diff), `ql/dummy/dummy.c`.

Build/compile gotchas found:
- gcc (m68k, even with -m68000 -mstrict-align) MERGES byte stores into
  misaligned long stores -> address error on 68000.  Always use
  `-fno-store-merging`.  Also `-fno-ivopts` (ICE with -mshort) and
  `-std=gnu89 -mshort -ffreestanding -fno-pic`.
- K&R code needs FORWARD prototypes before use (static after implicit decl).
- QDOS libc.a index defect: link with `-Wl,-u,` for .GXLMUL __MT_IPCOM
  __FS_FLUSH __FS_POS __IO_SBYTE.
- Console: 64x32 text with font8 on the mode-4 screen (qlvdu.c).
- qlmpx.s has a small trace (ql_tr, ql_ring) useful with ql/tools/peek.py
  (reads kernel symbols from the running emulator; image base is printed by
  qlboot).

## Status: boots to a login/shell (milestone 2, 2026-12-18)
`ql/build.sh` (kernel + image + `disk_minix/`), `ql/build_lib.sh`,
`ql/build_cmds.sh name...`, `ql/build_sh.sh` (sh, -O0) and `ql/mkroot.sh`
(builds `disk_minix/minix_root`, a Minix V1 file system in a QDOS file).
Run with `sqlux -f ql/minix.ini` (maps `ql/disk_minix` as flp1; `boot` there
does `EXEC flp1_qlboot`; options go in the BASIC variable `M$`).  About 14 s later: banner, `/etc/rc`, `login:`;
`root` (no password) gives `# `.  Verified: ls, cat, echo, pwd, fork/exec/wait,
sbrk, disk reads from the QDOS file, console I/O, and serial ports.

I/O design (`src/kernel/qlio.c`, replaces the FLOPPY task slot):
- disk: `/dev/fm0` = QDOS file `<prefix>minix_root`, `fm1` = `<prefix>minix_usr`
  (read/written with IO.FSTRG/IO.SSTRG + FS.POSAB).  Since 2026-12-23 `/dev/fdN` and
  `/dev/sdN` are whole floppies and QubIDE partitions by sectors (`do_sect`, see `TODO.md`).
- console: `qlvdu.c` draws 64x32 text straight into screen memory.  Keys are
  read from QDOS' keyboard queue: the task points SV_KEYQ (0x2804C) at a
  private 64-byte queue and pops codes from it on every tick (QDOS inserts
  them there).  Channel-based input (`IO.FBYTE` on a CON channel) only ever
  delivered the first key, and KEYROW over IPC is far too slow.
- serial: `ser1`/`ser2` are opened at their first use as `ser<n>[o|e]ir` (ignore handshake,
  raw; `h` with `stty cts`, it stalls when the line is not wired; a parity letter `n` is a bad name) and
  polled with IO.FBYTE/IO.SBYTE on every tick; baud via `MT.BAUD`.  Tested
  with sQLux `SER1 = <pty>`: output and input both work.

Gotchas found on the way (all fixed; keep in mind for new code):
- **The libgcc of m68k-linux-gnu is 68020 code** (`bsr.l`, `mulu.l`...).  Use
  `ql/rt/lgcc.s` (`__mulsi3 __udivsi3 __umodsi3 __divsi3 __modsi3`), linked
  into libc.a and before libgcc for the kernel.  Symptom: garbage `%d`.
- `va_arg` as in the old `stdarg.h` produced 16-bit index arithmetic with
  -mshort; `stdarg.h` now uses a statement expression.  `printk.c` was rewritten.
- `-fno-tree-scev-cprop` (truncates long pointers to 16 bits in loops);
  `phys_copy`, `zeroclicks`, `flipclicks` are assembly (`qlsys.s`).
- User programs must keep `_end` (initial break) 4-aligned (`user.ld`): an odd
  `sbrk` result made `execve` store longs at an odd address; QDOS kills the
  job on the address error and the machine just looks hung (ticks stop).
- `restart` must clear `ql_nopreempt` on kernel exit (only kernel call 5 keeps
  it), otherwise the poll routine stops preempting after the first `unhold()`.
- `sh` miscompiles at -O1/-O2 (cause unknown); it is built at -O0.  The other
  commands are built at -O2 and work.
- CPU exceptions are hooked (`exc_setup`/`excgen` in `qlmpx.s`): the ROM's
  common exception code (0x1b2 in Minerva 1.98) jumps through the MT.TRAPV
  table, whose first 7 slots are address error, illegal, divide by zero, CHK,
  TRAPV, privilege violation and trace (TRAP #5.. follow).  A fault in user
  mode of the Minix job becomes SIGBUS/SIGILL/SIGFPE for the guilty process
  (`ql_exc` -> `trap()`); the shell survives (`ql/test/bad.c`).  Faults in any
  other job, or in supervisor mode, go to the ROM's default path, located at
  start-up by pattern (`tst.l 80(a6)/bne` after the stubs' common entry); only
  checked on Minerva 1.98.  Bus errors and wild jumps that stay in RAM are not
  caught (vector 2 is ignored by the ROM).  All user programs are built with
  -mstrict-align.

Not done yet / ideas: 68020 (Super Gold Card) exception frames are untested on
real hardware; BASIC (job 0) still sees keystrokes; qdos host-side tools.  `root` has no password in
`rootfs/etc/passwd` on purpose.

## Porting more commands (2026-12-19)

Scripts: `build_usr.sh` builds all of `/usr/bin` (single files, `sh`, the scripts,
the multi-file programs); `mkusr.sh` fills `/usr`; `mkwin` calls it. `mkdisk.sh` builds the
floppy with `FLOPPYCMDS`/`FLOPPYBLOCKS` from `rootcmds.sh`. Test harness: `tools/runcmds.py`
(boots a WIN image in a private sQLux, logs in, runs commands, prints the console;
`SERPTY=1` connects `ser1` to a host pty, see `SERIAL.md`).

GCC -mshort pitfalls found while porting (check every new source):
- `sizetype` is 16 bits and zero-extended: `p - n`, `p[-1]`, `*--p` can be compiled as
  `p + 65536 - n`. **Compile always with `tools/mcc`** (all the `build*.sh` do): it adds
  `-fno-tree-forwprop -fno-tree-pre`, which remove most cases, and makes the compilation fail
  if one is left. Fix by integer arithmetic: `*(char *)((long)p - 1L)`. `mcc` sees constant
  offsets only: a table of more than 32767 bytes from `malloc` needs long arithmetic in every
  access (`htabof` in `compress.c`).
- `mcc` also gives `-fwrapv -fno-strict-aliasing`: code of 1990 expects both.
- Prototypes are off (`-U__STDC__`): an undeclared function returns a 16 bit `int`, which cuts
  pointers and longs (`strerror`, `ctime`, `realloc`, `popen`), and arguments are not converted
  (a `0` for a pointer or a `long`, a `sizeof` for a `long`): declare and cast.
- After changing the compiler options or libc run `test/regress.py` (about 4 minutes).
- An object (array/struct) larger than 32767 bytes does not compile ("exceeds maximum object
  size"): `mref` NSYMS, `whatsnew` HEAP_LINES, `nroff` MACBUF were reduced.
- `df`, `dd`, `more`, `readfs`, `fmap` and `date` are built with `-O0` (`build_cmds.sh`): the same fold
  broke them at `-O2`, e.g. `df` did not split the `mtab` line.
- Minix file systems made on the PC need their bitmaps in the 68000's big-endian word order
  (`tools/mkminixfs.py`); with the other order zones in use are allocated again.
- What is added to a pointer is cut to 16 bits, even if it is a `long`: `(char *) p + (long) n` is
  wrong from 32 KB on. Add as longs and cast at the end: `(char *) ((long) p + n)` (see `cp_mess`
  in `src/kernel/proc.c`).
- Names that clash with libc functions silently link to the program's variable:
  `whatsnew` had `char *index[]` (renamed `lineindex`), `cal` had a static function used before
  its definition.
- Per-program stack+heap room (what `chmem =N` did on the 8086) is `-s BYTES` of
  `tools/mkexe.py`; see the tables in `build_cmds.sh` and `build_dir.sh`. A program that runs
  out gets NULL from `malloc`/`sbrk` and may crash far from the cause.
- Forking a big program and then exec'ing another big one can fail with "not found" when memory
  is fragmented (289 KB free after boot): keep the stack sizes moderate.
- Serial input: `rs_poll()` must not read from QDOS when the TTY buffers are nearly full
  (bytes read and not queued are lost).

### `de` port notes (2026-12-19)

- `build_dir.sh de`; stack 0xA000 (its state record is 17.6 KB and lives on the stack).
- GCC `-mshort` gives `struct tchars` (6 chars) alignment 1, puts `saved_chars` at an odd
  address and copies it with a 32-bit move: address error (SIGBUS) at `Set_Term`. Fixed
  without touching the source: `ql/de_align.h` (`-include`) forces `aligned(2)`.
  Look for this class (odd `movel` of a char-only struct) if another program dies in
  start-up code with `sig=10`.
- The QL keyboard sent ENTER as `\n`; raw-mode programs (CRMOD off) such as `de` wait for
  `\r`. `kbd_key()` in `qlio.c` now sends `\r` (as the ST keyboard did); in cooked mode
  CRMOD turns it back into `\n`.
- Manual pages are installed in `/usr/man` (the original `man.c` path), not `/usr/share/man`.

## BSD games (2026-12-19)

Source: `BSDGames/` (git subtree of vattam/BSDGames) and, for curses, `2.11bsd/usr.lib/libcurses` (subtree of bsdimp/2.11bsd).
Build: `ql/build_games.sh [game...]` (no arguments = default list) puts binaries in `build/games/`, data in `build/games.lib/`;
`mkusr.sh` copies them to `/usr/games` and `/usr/games/lib`, so `./mkwin 16 2 12` rebuilds the image.
Everything under `BSDGames/` and `2.11bsd/` is patched under `#ifdef QLMINIX` only; the shims live in `ql/games/compat/`
(`compat.h` is force-included; `libgames.a` = err/random/strftime/strtod/tcgetattr/math/printf with floats/...; `ql/rt/softdf.c` = soft double for the 68000).

Working: adventure, hack, trek, robots, atc, tetris, worm, rain, snake, battlestar, mille, cribbage, hangman, monop, backgammon, wump, fish, quiz,
arithmetic bcd caesar morse number pig ppt pom random primes. Not ported: gomoku (board > 32 KB object), sail, phantasia, canfield, boggle (not tried), hunt (network), dab (C++).

Things to know:
- **Console is 64x32**: hack, atc, robots, battlestar, mille, cribbage want 80x24. Use a serial terminal and `TERM=ansi80`
  (termcap entry added in rootfs/etc/termcap), or accept the wrapping on the console.
- **hack needs RAM**: with `RAMTOP=768` the largest free hole is 289 KB and hack needs about 230 KB plus fragmentation: use `minixwin1m.ini` (RAMTOP=1024).
- Minix libc has no `vfprintf`, float printf/scanf, `sigaction`, `poll`, `select`, `fcntl(F_GETFD)`, `setvbuf` etc.: stubs/replacements in compat.
- `size_t` is 16 bits: any unprototyped call such as `malloc(n*sizeof x)` passes a long and the callee reads its high half (0).
  Include `<stdlib.h>`/`<string.h>` so the arguments are converted (this broke the first curses build: `newwin` got `malloc(0)`).
- Objects are limited to 32767 bytes and the `brk` heap to about 32 KB (`MAX_PAGES` / `size_ok` in mm overflow 16 bits). Not changed (src/ untouched).
- Minix `ctype.h` `tolower`/`toupper` macros use a global temporary: never two in one expression.
- The Minix clock used to start in 1970 (adventure's save-time check was adapted); now `init_clock` (`src/kernel/clock.c`) takes the date from the QL clock, so it starts at the QDOS date.

## Non-blocking tty and 85-column console (2026-12-19)

- **Non-blocking tty read** (`src/kernel/tty.c`, `do_read`, QL only): FS already passes `O_NONBLOCK` to the tty task in `TTY_FLAGS`;
  when there is no input (cooked mode: no complete line) the read now returns `EAGAIN` instead of suspending.
  `fcntl(fd, F_SETFL, O_NONBLOCK)` works; the flag lives in the open file description, so it is shared with the parent shell:
  a program must restore it on exit (see `ql/games/test/nbtest.c`). Tested in the emulator by an agent: PASS.
- **Selectable console font** (`src/kernel/qlvdu.c`, `qlfnt6.c`): 64 columns with the 8x8 font (default, byte aligned, fast) or
  85 columns with a 6x8 font (cells are not byte aligned: `blit6`, `CELL6_GET/PUT`; slower). Switch with `ESC [ ? 3 h` (85) and
  `ESC [ ? 3 l` (64), DECCOLM style, or with the command `cols 85` / `cols 64` (`ql/test/cols.c`). The screen is cleared on a switch.
  `TERM=minix85` (termcap entry in `rootfs/etc/termcap`, co#85 li#32) tells curses about the wide mode.
  The 6x8 font is the public-domain X11 5x8 font plus one blank column: `ql/tools/mkfont6.py > src/kernel/qlfnt6.c`.
  `ql/tools/shotpng.py` renders a screen dump (32 KB from 0x20000) to PNG for looking at the console.
- `/dev/kmem` starts at the kernel image and `ps` reads `/etc/psdatabase` (made by `ql/tools/mkpsdb.py`).

Real-time games (tetris, worm, rain, snake): `compat.c` has `poll()` on stdin (non-blocking read peek, `QL_POLL_READ` makes
`read` go through `ql_read` so the peeked byte is not lost), `usleep()` and `gettimeofday()` with 1/50 s resolution. Minix 1.5
has no timer: `times()` returns 0, so they busy-wait on the process' own CPU ticks (tms_utime+tms_stime). `keypad`, `curs_set` and
`baudrate` are no-op macros in `compat.h`. Use `cols 85` + `TERM=minix85` for these (they want 80x24).
- **HZ is 50 on the QL** (`src/include/minix/const.h`): the QDOS frame poll that drives the clock runs at 50 Hz, but the ST value 60 was
  still used, so `date`, `sleep`, `alarm` and the times ran 20% slow. Fixed; checked against the host clock (63 s of Minix time in 63.2 s).
