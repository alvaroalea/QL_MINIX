# The CAD (QL_ACad) as a program for MGR

[QL_ACad](https://github.com/alvaroalea/QL_ACad) is a 2D CAD with its own project, also for QDOS and
CP/M-68K. `extras/cad` is a copy of it (a git subtree), as in QL_CPM68K. **All its development is done in
QL_ACad, also the part for Minix**: nothing is changed in `extras/cad`. Here there are only the tools to
build it and what puts it in the WIN image.

    ql/build_usr.sh                       # everything, also the CAD
    ql/build_cad.sh                       # only the CAD: brings what is new in GitHub, and builds it
    CADPULL=0 ql/build_cad.sh             # the one that is in extras/cad
    CADDIR=~/src/QL_ACad ql/build_cad.sh  # a working copy, with its changes without a commit
    ql/mkwin 16 2 12                      # the image, with /usr/bin/cad

- `cad_pull.sh` makes a merge commit in this repository (the first time, it adds `extras/cad`). It does nothing
  if there are changes without a commit.
- While QL_ACad has no `tools/build_minix.py`, the image goes without CAD; it is not an error.
- The CAD is not in the floppy (no room).

## What QL_ACad has to have

**`tools/build_minix.py`**, which `build_cad.sh` runs with two variables:

| | |
|---|---|
| `MINIX` | the directory of QL_MINIX |
| `CADOUT` | where the result goes (`ql/build/cad`) |

It leaves in `$CADOUT/usr` what goes to `/usr`: at least `bin/cad`; fonts, patterns and drawings in, for
example, `lib/cad`. Objects go in `$CADOUT`, out of `usr`. Names have 14 letters at most. It cannot import
`cpm68k.py`, which stops if there is no QL_CPM68K.

The program is made with `$MINIX/ql/tools/mgrcc` (run it without arguments for its options):

    mgrcc -o $CADOUT/usr/bin/cad -O $CADOUT/obj -s 0x38000 -math -I src src/minix.c src/cmds.c ... cadasm.s

It needs the libraries of `ql/build_usr.sh`, run once.

**`src/minix.c`**, the part that depends on the system, instead of `cpm.c`/`cpm.s` or `qdos.c`/`qdos.s`: the
functions under "the system" in `src/cad.h`, and `gsx_go`. There is no GSX here: `gsx_go` has to do the
functions that `view.c` uses, with libmgr (`#include <mgr/mgr.h>`) in a window of MGR.
The keys and the mouse come from the standard input, as events of MGR.

## What is known from a trial

All the sources of QL_ACad d3368c7 (`cadasm.s` too, without `cadfp.s`) compile and link with `mgrcc` and an empty
`minix.c`: some 325 KB.

- **Two lines have to change**, because GCC with `int` of 16 bits turns `p[-1]` into `p[65535]` (`tools/mcc`
  stops there). The same meaning, also good for c68:
  - `src/edit.c:387`: `*s = *(VERT *) ((long) s - (long) sizeof(VERT));`
  - `src/hatch.c:583`: `*(double *) ((long) p - 16L)` and `*(double *) ((long) p - 8L)`
- `cadfp.s` is only for c68 (its names are `.Ydfadd`...). Here floating point is the one of `rt/softdf.c` and libgcc,
  slower. To use it, it needs entries with the names and the arguments of GCC (`__adddf3`, `__muldf3`...).
- `cadasm.s` needs its sine table inside, as `tools/build.py` does.
- `main(int argc, char *arg)`: in Minix the second argument is `char **argv`.
- **Memory**: a program gets its memory when it starts, and it cannot grow later: what `-s` says is for the stack
  and the drawing. `malloc` takes an `unsigned` (64 KB); for one big piece, `brk()` with an address.
  CAD wants 150000 bytes at least, so it takes some 550 KB, in one piece, besides the kernel and MGR.
