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
- With an old QL_ACad, without `tools/build_minix.py`, the image goes without CAD; it is not an error.
- `qcc` (xtc68) has to be in the `PATH`: QL_ACad compiles with it.
- The CAD is not in the floppy (no room).

## What QL_ACad gives

`build_cad.sh` runs its `tools/build_minix.py` with two variables:

| | |
|---|---|
| `MINIX` | the directory of QL_MINIX |
| `CADOUT` | where the result goes (`ql/build/cad`) |

It leaves in `$CADOUT/usr` what goes to `/usr`: `bin/cad`, and `lib/cad` with the letters, the patterns, the
drawings and the sheets. It compiles `src/minix.c` with GCC and the rest with c68 (with an `int` of 16 bits GCC also
cuts the pointers of a big drawing), and links with `ql/tools/mgrcc`, which needs the libraries of
`ql/build_usr.sh`.

## Memory

A program gets its memory when it starts, and it cannot grow: 326 KB of program and 384 KB for the stack and the
drawing (`CADHEAP=0x60000` by default; give another to `build_cad.sh`), in one piece. With `RAMTOP` 1024 it says
*not enough memory*; with 2048 it works (`ql/minixcad.ini`).

## Tests

    MINIX=$PWD CADOUT=$PWD/ql/build/cad SQLUX_DIR=~/src/sQLux-mcp python3 extras/cad/test/test_minix.py [NAME...]

2027-01-01, QL_ACad 4f01e5f: COLUMBIA, PLATE, DWG and PLOT are right (the others were not run here), and
`cad columbia` in the image of `mkwin` draws it. Only in sQLux, not in a real QL.
