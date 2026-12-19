# `de` and `mdb`: what they are and what they imply (not ported yet)

Both programs are in `src/commands/de` and `src/commands/mdb`. Neither is built
or installed. This note explains what each one does and what porting it means.

## de - Minix disk editor (Terrence Holm, 1989)

An interactive, full-screen editor for a **Minix file system on a block
device**: it shows the super block, bit maps, i-nodes, directories and raw
blocks (as words, bytes, ASCII, map), lets you change any word, search a device
for a string, and recover deleted files (`de -r file`: find the old i-node,
follow its zone numbers, write the blocks to a new file).

What it needs from the system:
- a block device it can `open`/`lseek`/`read`/`write` (here `/dev/fm0`,
  `/dev/fm1`..., later `/dev/fdN` and `/dev/sdN`), which means **it would
  already work on the `fmX` devices**; only direct floppy/hard-disk access
  (step 5 of the device plan) is missing for real disks;
- the terminal: `ioctl(TIOCGETP/TIOCSETP/TIOCSETC)` raw mode (supported) and
  termcap cursor addressing (`/etc/termcap`, entry `minix`, now provided);
- file system layout: V1 (same as ours). Recovery relies on two small kernel/FS
  changes described in `de/README` (i-node numbers kept in directory entries,
  i-nodes not zeroed on unlink). Those `fs/path.c` and `fs/inode.c` changes are
  not applied here, so only `de -r` would be limited, not the editor.

Risks: it writes to a device with no safety net (a wrong write can destroy the
root file system) and it is only useful with an unmounted device. It is not
hardware dependent in the sense of `mdb`; the pending part is deciding how it
is used with `fdX`/`sdX`.

## mdb - Minix debugger (Bruce D. Szablak)

A symbolic debugger in the style of `adb`: it starts (or attaches to the
children of) a program, sets breakpoints, single-steps, shows and changes
registers/memory, disassembles (`mdbdis.c` is a **68000 disassembler**, so that
part is reusable as it is) and prints symbols from the a.out symbol table.

It is built on the `ptrace(2)` system call. `ptrace` lets one process (the
debugger) control another (the tracee):
1. the tracee calls `ptrace(T_OK)` (or the debugger forks and execs it) and
   stops with a signal at every event;
2. the debugger reads/writes the tracee's text and data (`T_GETINS`, `T_GETDATA`,
   `T_SETINS`, `T_SETDATA`), its **process table entry** (`T_GETUSER`,
   `T_SETUSER`: registers, PC, SR) and resumes it (`T_RESUME`, `T_STEP`,
   `T_EXIT`);
3. single-stepping sets the CPU **trace bit** in the saved status register
   (`TRACEBIT` 0x8000 on the 68000), so the CPU takes a trace exception after
   each instruction, which the kernel turns into `SIGTRAP`/stop for the tracee;
4. breakpoints: `mdb` writes a 32-bit word `0xA000xxxx` over the instruction
   (`BREAK()` in mdb.c): a **Line-A opcode** (vector 10) carrying the
   original 16 bits, and restores it when hit.

What exists in this tree: `mm/trace.c` (`do_trace`, `TRACED` flag), `kernel/system.c`
(`SYS_TRACE`, `TRACEBIT` for the 68000) and the library call `ptrace`. They came
with Minix-ST and compile, but **have never been exercised on the QL**.

What porting it to the QL implies:
- `struct proc` / the saved register frame in `mdb/user.h` has to match the
  QL kernel's `proc.h` byte for byte (mdb reads registers through
  `T_GETUSER` with offsets into the process table).
- The trace exception (68000 vector 9) is delivered through QDOS' MT.TRAPV
  table. `qlmpx.s` hooks only 7 slots for the Minix job (0 address error,
  1 illegal, 2 divide by zero, 3 CHK, 4 TRAPV, 5 privilege violation,
  6 trace); in `qlmain.c` `trap()` the table `vecsig[]` is indexed with these
  slot numbers but is written with the Atari vector numbers, so the trace
  slot (6) currently ends as SIGILL instead of SIGTRAP: to be fixed.
- Line-A (vector 10) is **not** one of the hooked slots, so `mdb`'s breakpoint
  word would take the ROM's own vector and kill the job. The breakpoint has
  to be changed to something that is hooked, e.g. the illegal instruction
  `0x4AFC` (slot 1) mapped to SIGTRAP when the process is traced, or a
  TRAP instruction handled through the TRAP #n vectors (those are free:
  QDOS reserves #0..#4, Minix uses #5).
- The saved SR (with the trace bit) has to survive the syscall and the 50 Hz
  preemption paths per process, and the kernel must clear T on every entry
  (the 68000 does that when it takes an exception, but our own code paths
  that return with `rte` must be checked).
- On a 68020 (Super Gold Card) the exception frames differ (format word);
  another thing to verify on real hardware.
- `fork` without MMU (shadow fork): a traced child shares addresses with its
  parent, so the debugger must not rely on separate address spaces when it
  reads the tracee's memory (`T_GETDATA` goes through `umap`, so it is fine,
  but memory protection against the tracee overwriting the debugger does not
  exist).
- The text segment is in RAM; there is no write protection, so breakpoints
  are easy, but a wild write corrupts them as well.

Effort: small if `ptrace` works (it is mostly the user.h layout and the
SIGTRAP path), larger if the trace exception path needs fixing. Needs
testing in sQLux first (it implements the 68000 trace bit) and then on real
hardware (68008 / 68020).
