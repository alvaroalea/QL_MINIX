# Native C development system for Minix/QL

Everything runs **inside Minix** (2026-12-20): `cc hello.c` produces a QL
executable.  The pieces come from `~/src/xtc68` (C68 cross compiler for QDOS,
Sozobon `jas` assembler) except `ld`, `cc` and the Minix object output, which are
ours.  The Minix sources in `src/` are untouched.

```
cc -> cpp -> c68 -> as68 -> ld  (+ /usr/lib/{crtso.o,c68rt.o,libc.a})
```

| tool | what | source | size |
|---|---|---|---|
| `cpp` | GNU cccp 1.39 | `xtc68/cpp` | 47 KB |
| `c68` | C68 4.5 compiler, m68k + ACK output only, soft float | `xtc68/c68` | 141 KB |
| `as68` | Sozobon jas, ACK syntax, writes Minix a.out objects | `xtc68/as68` | 30 KB |
| `ld` | links objects and `ar` archives into a Minix executable | `ld/ld.c` | 12 KB |
| `cc` | driver, in C: `cc [-c -S -E -o -D -I -U -l] file.c/.s/.o` | `devel/cc.c` (old sh version: `devel/cc.sh`) | 9 KB |
| `as` | trimmed vasm, GNU syntax (reads `gcc -S`), see `AS_LD.md` | `vasm` | 168 KB |

`as68` replaces `as` for the compiler: it is 5x smaller and needs far less RAM
(vasm: 15x the source size).  vasm stays for gas syntax / host-side builds.

Build: `./build_devel.sh` (calls `build_{as68,ld,cpp,c68,native}.sh`, needs the
host `make -C vasm` first for the gas-syntax runtime files) and then `mkwin`
as usual: `mkusr.sh` copies `build/devel` to `/usr/include` and `/usr/lib`.
`xtc68/qld` was looked at and dropped: it links QDOS SROFF objects, `ld` does the
Minix job in 12 KB.

## Conventions between the pieces

* **c68** runs with `-int=16` (what `cc` passes): 16 bit `int`, 32 bit long and
  pointers.  Arguments are pushed right to left, caller pops, result in `d0`,
  `d3-d7/a3-a5` are preserved (same as the gcc `-mshort` libc).  Pointers come
  back in `d0` and `a0`: the gcc libc sets both.
* **Symbols**: as68 drops one leading `_` (c68/ACK write `_main`, the gcc built
  libc has `main`) and keeps 8 characters.  Hand written helpers therefore need
  an extra underscore (`___mulsi3` is `__mulsi3`), see `rt/as68/c68rt.s`.
* **`rt/as68/c68rt.s`**: `.Xlmul .Xldiv .Xlrem .Xuldiv .Xulrem .Xulmul` and the
  `.Xas*` assignment forms; they pop their own operands and call `lgcc.s`.
* **Floating point** (`float`/`double`, no `long double`: it is a `double`):
  c68 turns every FP operator into a call to a plain C function (`xtc68/c68/expr.c`,
  `FP_CALL = en_fcall`: arguments right to left, caller pops, `double` in
  `d0/d1`, `float` in `d0`), named in `gen68k.h` (`_dfadd _dfsub _dfmul _dfdiv
  _dfneg _dfltodf _dfutodf _dftol _dftoul _sftodf _dftosf _sfadd ...`, post
  inc/dec `_dfinc`, `op=` forms `_asdfadd ...`: address first, then value).
  They are `rt/softdf.c` built with `-DC68FP` (names renamed by macros, at most
  8 characters) and live in `libc.a`, so only programs that use them pay the
  ~6 KB.  Comparisons are the exception: c68 pushes the two operand addresses,
  calls `.Xdfcmp`/`.Xsfcmp` and branches on the flags of `left - right`;
  `rt/as68/c68fp.s` does that on top of `_dfcmp`/`_sfcmp`.
  c68 itself is built with `RVAL = double` and the same `softdf.c` (its
  constant folding and literal parsing need it); `FTOL` in `chdr.h` handles
  `(unsigned long)3e9`.  c68 reads literals with the libc `strtod` (exact; the
  old digit by digit code was a few bits off) and `9.9e+999` (`HUGE_VAL`) is +inf.
* **libc floating point** (`ql/lib/`, new files; `src/` is untouched):
  `fpfmt.c` (`%e %f %g %E %G`, flags `- + space # 0`, width, `*`, precision,
  exact integer arithmetic, correctly rounded, inf/nan), `doprintf.c` (copy of
  the Minix one, replaces it; `_doprintn` returns the count, `_doprintf` is
  the old void wrapper), `vfprintf.c` (`vfprintf`, `vprintf`), `strtod.c`
  (`strtod`, `atof`; inf/nan, ERANGE; exact up to 1-2 ulp), `math.c` (whole
  `<math.h>`, one object per function so only what is called gets linked;
  ~1-3 ulp except `pow` ~26 ulp; no NaN, no denormals).  Everything is built
  with gcc by `build_native.sh`; `rt/c68fp.sed` renames the gcc soft-float
  libcalls in the `.s` to the C68FP names.  Cost: every program that uses
  `printf` links `fpfmt.o` (~3.4 KB).  `%.f` means precision 0, `%.0s` prints
  nothing, `%lX` is upper case hex and `%x` lower case.
* `tools/gen_fptest.py` writes `build/devel/test/fp2.c` (about 1200 checks of
  printf/strtod/math against Python); it is built on the PC with the native
  chain and run in Minix.  Traps found: gcc `-mshort` indexes `p[-1]` with
  `+65535`; a function used before it is declared is `int` (declare all of
  `math.c` first); a K&R call `f(x, 0)` pushes a 16 bit `0` (write `0UL`).
* **ld** gives programs `stack+heap = -S` (default 12 KB; `cc` uses more).
  `_etext/_edata/_end` are addresses: `brksize` needs a relocation entry or
  `malloc` fails with ENOMEM (this was a real bug).
* `/usr/include` is a copy of `src/include` (ANSI mode: `__STDC__` is on, so
  the headers declare prototypes; without them `long` arguments to libc
  functions are passed wrongly).  Minix headers need `<sys/types.h>` first.

## Not there yet

* libc is still built on the host (gcc + vasm); self-hosting `libc.a` with
  `cc` is the next step, then `make` based rebuild of commands inside Minix;
* external symbols are 8 significant characters (a.out limit);
* `time cc ...` hangs (the Minix `time` command), use `date` before and after.
* Memory: `c68` is linked with 90 KB of heap+stack (`C68STACK`), `as68` with
  120 KB (`ASSTACK`): a 9 KB `.s` with many doubles needs more than 60 KB in
  as68.  Run at RAMTOP 1024 (917 KB, 545 KB free); 768 does not fit c68.
* The Minix `sh` dies ("out of string space", then a fault) on `continue` in
  a `while` loop (hit with the first version of `cc -S`): the old `devel/cc.sh` used
  `if/else` instead.  Running `cc` from a script with `| head` also crashed
  `sh` once, typed commands are fine.

## Porting notes (gcc `-mshort`, 16 bit int): traps hit while doing this

* **gcc -Os miscompiles `yyvsp[-2].x`**: `moveq #11,d0; not.w d0` then a `.l`
  index (= +65524).  Use `-O1` for `cpp` (and any yacc output).
* K&R calls (`-U__STDC__`) pass a `long` where the libc takes `unsigned`: use
  prototypes (no `-U__STDC__`) or cast.  `calloc(size,1)` with a long size
  allocated 0 bytes in as68.
* printf `%d`/`%x` with long arguments (`SIZE`, `UVAL` in c68): `%ld`.  The
  compiler can find them: declare the printf-like functions with
  `__attribute__((format(printf,..)))` and build with `-Wformat`.
* Minix `printf` prints hex in upper case (as68 accepts it).
* `int` constants over 15 bits (`0xFFFE`) turn negative in `int` variables.
* **Big files (> 32 KB), found with `ed.c` (41 KB)**:
  * `read()` returns a 16 bit `int`: a read of more than 32 KB returns < 0 (read in 16 KB pieces).
  * a pointer difference has 16 bit type, and `ptr + long`, `ptr[long]` and `ptr + unsigned` use only the low
    16 bits sign extended (`movea.w`).  `cccp.c` uses `PD(a,b)` / `PA(p,n)` (long difference / offset); in
    `src/lib/ansi/malloc.c` the block arithmetic needed `(long)` casts (blocks over 32 KB overlapped others,
    "assert failed in lib/malloc.c").  Anything that handles buffers over 32 KB needs the same care.
  * `printf("%zd")` is not understood by the Minix libc (printed `zd`, so `__STDC__` was `zd` and `ansi.h`
    chose K&R prototypes): use `%ld` with a cast.
  * cpp keeps source and output in single buffers: limit 64 KB each (clear error message); `cc` runs a
    `chmem`ed copy of cpp (30000 + 2.5 x size) and of c68 (60000 + 7 x size of the .i) for big sources.
    Verified: `ed.c` -> cpp output identical to the PC build (`cmp`), c68 rc=0.
* `MKEXE_KEEP=1 tools/mkexe.py` keeps `<out>.elf` (symbols) to map a crash pc to a function.
* The 64 column console cuts messages: do not read a truncated message as a bug.

## Checks

* as68: 36 ACK `.s` files (`src/lib/atari`, kernel) assemble to the same bytes
  on the host and inside Minix.
* Floating point: `build/devel/test/fp1.c` (35 checks: + - * /, unary -,
  comparisons, `++ -- += -= *= /=`, float, conversions to and from long and
  unsigned long, literals `1e3 2.5e-1 3.14159`, a Newton square root) compiles
  with `cc` inside Minix and every result matches.
* c68 inside Minix gives the same assembler as the host for `cal.c` (9 KB).
* `cc` inside Minix builds `hello.c` (printf, recursion), `cal.c`, `wc.c`,
  `echo.c`, and 25 other commands built on the host pipeline give the same
  output as the gcc ones (`build/devel/test/cmp.sh`: cat head tail wc sort uniq
  cut tr cmp comm od factor basename echo sum rev fold paste pr strings sed grep
  expr ed).

## cc driver and memory

* `cc` is a C program (`devel/cc.c`, built by `build_cc.sh`, 9 KB): the shell version kept a second
  53 KB `sh` resident.  `C68MEM=bytes` runs c68 from a `chmem`ed copy, `CCSTACK=bytes` sets the stack of the
  result.  Traps: K&R functions called with fewer arguments than parameters read garbage from the stack, and
  `NULL`/`0` as a pointer argument is 16 bits (use `(char *)0`).
* Memory needed (1024 KB machine is the supported minimum): c68 205 KB, cpp 120 KB, as68 155 KB, ld 75 KB
  (total image sizes).  At 768 KB c68 does not start; see `TODO.md`.
