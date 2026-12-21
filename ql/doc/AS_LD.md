# `as` and `ld` for Minix/QL

Native assembler and linker (2026-12-20).  The C compiler (`cc`, `cpp`, `c68`,
`as68`) is described in `TOOLCHAIN.md`; this file covers vasm (`as`) and `ld`.

## `as` = trimmed vasm (`ql/vasm/`)

vasm 2.0g (Volker Barthelmann, Frank Wille), reduced to: cpu m68k (68000
instruction table, see below), `std` syntax (GNU as flavour, always `-gas` +
`%reg` names, so it reads `gcc -S` output) and one output module,
`output_minix.c`, written for this project (from `output_tos.c`).

* `as [-o out] file.s` -> relocatable Minix a.out (header 48, `struct reloc`,
  8 character symbols, only globals are written).  `-Fminixexe` writes a
  complete executable (GEMDOS relocation table, as `ql/tools/mkexe.py` does),
  `-stack=N` sets its stack+heap, `-s` strips symbols.
* All sections are folded into one text, data and bss (`.rodata`, `.text.*`,
  `.note*` -> text; `.bss*`, `.comm` -> bss; the rest -> data).
* Build: `ql/build_as.sh` -> `build/bin/as`.  Host test build: `make -C vasm`
  (-> `/tmp/vasm-host/as`).
* `vasm/mkopcodes.py` filters vasm's mnemonic table (2845 entries) to the ones a
  68000 can run (307).  `-68020` keeps 438: **+5.4 KB** only, so 68020/030
  support is cheap if it is wanted later (the code is already there).

Removed/stubbed: other cpus, syntaxes and formats, listing, DWARF, the
Devpac/PhxAss options and `OPT` directives, vobjdump.  Not removed (too tangled
in `expr.c`/`cpu.c`): macros, `hugeint`, the optimizer (needed to size branches).

### Size

| | bytes |
|---|---|
| full vasmm68k_std, host x86-64 | 1,064,000 |
| first trimmed build (`-Os -mshort`) | 182,000 |
| now (`build/bin/as`) | 168,000 (text 145 K, data 15 K, bss 4 K) |

### Memory (the real limit)

vasm keeps the whole program as linked lists in RAM: about **15x the size of the
`.s` file** (cal.s, 16 KB, needs ~250 KB; sort.s, 55 KB, ~800 KB).  `as` must be
linked with a big heap (`ASSTACK=480000 ./build_as.sh`) and so needs a QL with
1 MB or more (Gold Card, sQLux `RAMTOP = 1536`).  On a 640 KB machine only small
files can be assembled.  A streaming one-pass assembler would be needed for that.

### gcc -mshort traps found while porting vasm (useful for any other port)

* `*(s-1)` after `s++` becomes `s + 65535`: build with `-fno-tree-forwprop`.
* `1<<n` with n >= 16, `-0x8000` (unsigned!), `64*1024`, `0x10000` table sizes:
  all 16-bit `int` overflows.  `symbol.h` flags, hash table sizes (`-D` in
  build_as.sh), `SRCREADINC` were fixed.
* `tolower()`/`toupper()` of this libc are macros with a global temporary:
  unusable twice in one expression (`mytolower` in `minix_compat/stubs.c`).
* `realloc(NULL, n)` crashes; `vsprintf` calls a `vfprintf` that does not exist
  (`error.c` uses `_doprintf`).
* no `<stdint.h>`, `SEEK_*`: `vasm/minix_compat/`.
* Symbols are cut to 8 characters (a.out.h); a warning is printed.

## `ld` (`ql/ld/ld.c`)

`ld [-o out] [-s] [-S stack] [-u sym] [-L dir] file.o ... [-lc | lib.a]`

Links the objects of `as` and `ar` archives (ACK format, magic 0177545 or
0177454; `__.SYMDEF` is skipped; members are pulled in while they define
something undefined) into a Minix executable (header `04 10 03 01`, text, data,
symbols, GEMDOS relocation table).  `crtso.o` has to be the first file.  Defines
`_etext`, `_edata`, `_end`.  Errors: undefined/multiply defined symbols, 8/16 bit
absolute relocations of non-absolute symbols.  Build: `ql/build_ld.sh` (12 KB).

* `ql/tools/mkar.py lib.a *.o` makes such archives on the host (or use Minix `ar`).
* `ql/build_native.sh` builds `crtso.o` and `libc.a` in this format
  (gcc -S + as); `libc.a` = 76 KB.  `libgcc` is *not* available in this format
  (no soft float, no 32 bit mul/div helpers other than `rt/lgcc.s`).

## Tested

* Host: `gcc -S` of sed, sort, tar, cp, diff, ls ... assemble; `echo`, `cal`,
  `sort`, `wc` linked by `ld` run correctly in Minix (sQLux).
* In Minix: `as` assembles `.s` files; see TODO.md for what is still pending.
