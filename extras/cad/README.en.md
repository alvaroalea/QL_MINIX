# CAD for the Sinclair QL: 2D drawing in the style of AutoCAD Release 10

[![English](https://img.shields.io/badge/Language-English-blue)](README.en.md)
[![Español](https://img.shields.io/badge/Language-Español-red)](README.md)

A drawing program for the **Sinclair QL**, in C with the critical parts in assembly language. The same
program runs on three systems:

- **QDOS**: `CAD_exe`.
- **CP/M-68K**, with [QL_CPM68K](https://github.com/alvaroalea/QL_CPM68K): `CAD.68K`.
- **Minix**, in a window of MGR, with [QL_MINIX](https://github.com/alvaroalea/QL_MINIX): `cad`.

QDOS and CP/M need a QL with 640K of RAM or more. On Minix it is tested with 1920K for now.

The commands, their prompts and their options are those of AutoCAD 10. It contains no Autodesk code and
has no connection with that company.

> **Status:** it works in emulators; **not tested on a real QL**. What is left to do is in
> [`TODO.md`](TODO.md) (in Spanish).

## Screenshots

<table>
<tr>
<td align="center"><img src="docs/img/columbia.png" width="384" alt="COLUMBIA, the orbiter seen from above"><br><sub>COLUMBIA</sub></td>
<td align="center"><img src="docs/img/ql-zoom.png" width="384" alt="QL, the keys and the Sinclair logo in the isometric view"><br><sub>QL, zoom on the isometric view</sub></td>
</tr>
<tr>
<td align="center" colspan="2"><img src="docs/img/house.png" width="384" alt="HOUSE, the plan of a house"><br><sub>HOUSE</sub></td>
</tr>
</table>

## Starting it on QDOS

With the `acad-qdos.img` disk in `FLP1_`, `BOOT` starts the program. It works with the JS and Minerva
ROMs. Toolkit II is not needed, but if it is there `DATA_USE` and `PROG_USE` are honoured, and you can
type `EW flp1_CAD_exe;"house"`.

| On the disk | |
|---|---|
| `BOOT` | loads the resident part, selects the mouse and starts the CAD |
| `GSX_rext` | GSX and mouse, resident. It can also be loaded with `LRESPR` |
| `CAD_exe` | the program |
| `5x8_fnt`, `SIMPLEX_shx`, `COMPLEX_shx`, `ACAD_pat` | fonts and hatch patterns |
| `*_dxf`, `*_scr` | drawings, the scripts that make them and the ISO sheets |

The mouse cannot be detected: it is selected on line 150 of `BOOT` with `MOUSE_QIMSI`, `MOUSE_QIMI`,
`MOUSE_THOR`, `MOUSE_ICE` or `MOUSE_OFF`. Files are called `flp1_name_dxf`. Use ESC to cancel: QDOS
keeps CTRL+C for itself.

`BOOT` is copied as it is from [`qdos/BOOT`](qdos/BOOT): edit it there and run `make qdos` again, or on
the disk itself from SuperBASIC. It prints what it is loading, to see where it stops if something fails.

The name of a drawing can be passed with Toolkit II, and with Minerva even without it. Otherwise the JS ROM ignores it.

## Starting it on CP/M-68K

    B:
    CAD              main menu
    CAD COLUMBIA     opens COLUMBIA.DXF or, if there is none, COLUMBIA.DWG

You have to boot from the current `build/cpm68k_boot.img` of QL_CPM68K: a BIOS older than the loadable
mouse drivers gives *CAD needs a newer BIOS*. It does not run inside GEM.

It needs 640K of RAM (a TPA of 440K). That leaves 79K for the drawing, less than on QDOS: `QL.DXF` does not fit, and
needs 768K. To save memory no copy of the screen is kept, and it is redrawn when you come back from the text (F1).

If your mouse is not the QIMI, copy its driver once: `PIP B:MOUSE.SYS=B:SER1MICR.MOU` (also `QIMSI`, `SER2MICR`, `SER1MSYS`,
`SER2MSYS`).

## Starting it on Minix

Inside a window of MGR:

    cad              main menu
    cad columbia     opens columbia.dxf or, if there is none, columbia.dwg

- **Window**: the CAD fills the one it has, and adapts when its size changes or it is uncovered. The centre of the
  drawing is kept. With less than 200x80 pixels a part is not seen.
- **Mouse**: the left button belongs to MGR (menus and windows). In the CAD the **right** one picks a point, and **both
  together** are ENTER.
- **Keyboard**: the Minix kernel does not deliver F1 to F5. Use `^T` (text/drawing), `^D` (coordinates), `^G` (grid), `^O` (ortho)
  and `^B` (snap). A cursor key that is held down goes faster, without SHIFT.
- **Colours**: only two. Layers are told apart by their linetype; the colour number is kept.
- **Files**: in small letters. Those that are not in the current directory are looked for in `/usr/lib/cad`, where the
  fonts, hatch patterns, drawings and ISO sheets are.
- **Memory**: the program takes 326K, and another 384K are for the stack and the drawing. It is fixed: change it when
  building, with `CADHEAP`.

## The drawings on the disk

`COLUMBIA`, `PLATE`, `HOUSE` and `QL`, which on CP/M is on another disk, `cadql.img`. The `.SCR` files are the commands that make them (`SCRIPT`). On QDOS
the names have `_` instead of the dot. On CP/M, `MOUSE.SYS` and `*.MOU` are the mouse drivers. On both
disks, `SIMPLEX` and `COMPLEX` are the vector fonts: sans serif and serif.

`COLUMBIA.DXF` is the orbiter seen from above, with the cabin on the right: a homage to the drawing of
the early versions of AutoCAD. **It is neither a copy nor a tracing** of that one: it was drawn from
scratch for this disk, with the public dimensions of the orbiter (length 122.17 feet, wingspan 78.06,
payload bay 60) and the details by eye. It is distributed under the licence of the project.

## ISO sheets

Six scripts put a standard sheet in a new drawing, all of it in the layer `SHEET`:

| | Landscape | Portrait |
|---|---|---|
| A4 | `ISOA4L` | `ISOA4P` |
| A3 | `ISOA3L` | `ISOA3P` |
| A2 | `ISOA2L` | `ISOA2P` |

Use them with `SCRIPT ISOA3L`. They have the edge of the sheet, the frame, the trimming and centring marks and
the grid reference of ISO 5457, and a 180 mm title block like the one of ISO 7200. The title block is the
block `TITLE` and its data are attributes: the script ends asking for them (ENTER keeps the proposed value).
Change them later with `ATTEDIT Y TITLE * *`, picking the title block.

- They are in millimetres of paper, at 1:1. For a drawing at 1:2, after the script:
  `SCALE W 0,0 594,420  0,0 2` (with the size of the sheet) and `SETVAR DIMSCALE 2`, and plot with the scale `1=2`.
- They leave the dimensions ready as in ISO 129: text of 3.5 mm over the line and along it, up to 2 decimals and
  no zeros at the end.
- The scripts are written by `tools/mksheets.py`.

`QL.DXF` is an example on A2, at 1:2: the Sinclair QL in front view, plan, side view and isometric, all in 2D.
The overall size (472 x 138 x 46 mm) is the published one; the details were taken by eye from photographs. It
is written by `tools/mkql.py`. `SCRIPT QL` shows it being drawn, but on a standard QL it takes about 12 minutes.

- The keys are blocks with their legend as an attribute (`LEGEND`): one key, a multiple `COPY`, and `ATTEDIT`
  gives each one its letter. The slot of the Microdrives and the Sinclair logo are blocks too.
- The logo is made of lines, from [Sinclair.svg](https://commons.wikimedia.org/wiki/File:Sinclair.svg) of
  Wikimedia Commons (public domain). It is a trademark of its owners.
- It takes 87K of the 116K there are for drawing on a QL with 640K, on QDOS. The rest is for the display list.

![The Sinclair QL on an A2 sheet](docs/img/ql.png)

## Usage

- The 5x8 font is `5X8.FNT`, a GEM font that the CAD loads into GSX (function 119) and removes on exit.
  If the file is missing, or GSX cannot load it, the console font is used: fewer columns fit, and the
  drawing area and the menu adapt (long menus end in `more...`). The main menu always uses the
  console font.
- At the bottom, two command lines in 5x8 letters; on the right, the screen menu; at the top, the
  layer, the modes and the coordinates.
- Mouse: left button, point; right button, ENTER. Without a mouse, the cursor keys move the cross (with
  SHIFT, faster) and ENTER picks.
- Points: `x,y`, `@dx,dy`, `@dist<angle`, `@`. Object snap modes: `END MID CEN NOD QUA INT INS PER TAN
  NEA`, `NON` (none), and `OSNAP` to leave them on.
- The space bar is ENTER, and ENTER alone repeats the last command. ESC cancels (and `^C` too on CP/M).
- F1 text/drawing, F2 coordinates, F3 grid, F4 ortho, F5 snap.
- `'ZOOM`, `'PAN`, `'REDRAW`, `'VIEW`, `'SETVAR` and `'HELP` can be used inside another command.

**Drawing:** POINT LINE CIRCLE ARC PLINE DONUT POLYGON ELLIPSE SOLID TRACE TEXT DTEXT HATCH
BASE BLOCK WBLOCK INSERT MINSERT ATTDEF DIM DIM1.
**Editing:** ERASE OOPS MOVE COPY ROTATE SCALE MIRROR STRETCH ARRAY OFFSET FILLET CHAMFER TRIM
EXTEND BREAK EXPLODE CHANGE CHPROP PEDIT DIVIDE MEASURE ATTEDIT U UNDO REDO.
**View:** ZOOM PAN REDRAW REGEN VIEW VPOINT PLAN FILL QTEXT ATTDISP.
**Settings:** LAYER COLOR LINETYPE LTSCALE STYLE LIMITS UNITS SNAP GRID ORTHO OSNAP APERTURE BLIPMODE SETVAR.
**Plotting:** PLOT.
**Inquiry and files:** LIST DBLIST DIST ID AREA STATUS HELP SAVE END QUIT NEW DXFIN DXFOUT
SCRIPT DELAY FILES ATTEXT.

## Blocks in files

Each part is a normal DXF, which can also be opened as a drawing.

| | |
|---|---|
| `WBLOCK part` and ENTER at the block name | asks for the base point and the objects, writes them and erases them (`OOPS` brings them back) |
| `WBLOCK part BLOCK` | writes a block of the drawing; with `=`, the one named like the file |
| `WBLOCK other *` | writes the whole drawing without the layers, blocks and styles it does not use |
| `INSERT part` | if there is no block with that name, it looks for it in `part.DXF` |
| `INSERT block=file`, `INSERT part=` | reads the file even if the block exists, and changes it in the whole drawing |
| `BASE` | the point by which this drawing is held when inserted in another one (`$INSBASE`) |

Layers, styles and inner blocks that already exist in the drawing stay as they are. A DWG has to be
opened first and saved as DXF. `U` removes what was inserted, but does not undo the change of a block.

## Attributes

They are texts that a block asks for when it is inserted.

1. `ATTDEF` defines each one: modes (I invisible, C constant, V verify, P preset), tag, prompt, default value
   and place, as in `TEXT`.
2. `BLOCK` takes it into the block with the other objects. They are asked in the order they were selected.
3. `INSERT` asks for the values. With `SETVAR ATTREQ 0` it does not ask, and uses the defaults.

- `ATTEDIT` changes value, position, height, angle, style, layer or colour, one at a time; or, answering `N` to
  the first question, a piece of text in all the ones that match. You pick the blocks, not the attributes.
- `ATTDISP`: show all (`ON`), none (`OFF`) or according to the mode of each one (`Normal`).
- `ATTEXT` writes a list to a `.TXT` file, separated by commas (`C`) or in columns (`S`). The template is another
  `.TXT` with a field per line, like `BL:NAME C012000` (12 letters) or `PRICE N008002` (a number 8 wide with 2
  decimals). `BL:X BL:Y BL:Z BL:NUMBER BL:LAYER BL:ORIENT BL:XSCALE BL:YSCALE BL:ZSCALE` are valid too,
  and `BL:LEVEL`, which is always 1.
  Without a template you get the name, the position and all the attributes, with a first line of titles.
  Blocks inside another block are not listed.

## Dimensions

`DIM` stays at `Dim:` until `EXIT`; `DIM1` makes just one. Three letters of each command are enough:

| | |
|---|---|
| `HOR` `VER` `ALI` `ROT` | horizontal, vertical, aligned, rotated |
| `BAS` `CON` | another one from the same origin as the last one, or following it; ENTER lets you choose which |
| `RAD` `DIA` `ANG` | radius, diameter, angle between two lines |
| `LEA` `CEN` | arrow with a text, centre mark |
| `HOM` `NEW` `UPD` | put the text back in its place, change it, redo the dimension with the current variables |
| `STA` `STY` `RED` `UND` `EXIT` | list the variables, choose the font, redraw, undo, leave |

![Kinds of dimensions](docs/img/dims.png)

- **They are associative:** each one is an object that keeps the points it measures. With `STRETCH`, `SCALE`,
  `ROTATE` or `MIRROR` it is measured and drawn again. It has to be in the selection, as in AutoCAD.
- If only the text is in the window of `STRETCH`, the text moves.
- For the text, ENTER keeps the measure and `<>` puts it inside another one: `<> typ`. A typed number stays fixed.
- `EXPLODE` breaks it into lines, arrows and text. With `DIMASO` at 0 they are separate from the start.
- The `DIM...` variables are those of AutoCAD 10: change them at `Dim:` or with `SETVAR`; they are saved in the
  drawing. The most useful one is `DIMSCALE`, which enlarges text and arrows. A dot clears the ones that are text.
- Tolerances with `DIMTOL` or `DIMLIM`, `DIMTP` and `DIMTM`; other units with `DIMALT`; ticks instead of arrows with
  `DIMTSZ`; your own arrows with a block in `DIMBLK`.
- A dimension is redone with the variables of that moment, also when it comes from another program.

## Hatches

`HATCH` asks for the pattern, the scale, the angle and the objects of the boundary, as AutoCAD 10 does.

- **Patterns**: the ones of `ACAD.PAT` (`ACAD_pat` on QDOS), a text file in the format of AutoCAD. The one on the disk was
  written here, with the most common ones (`ANSI31` to `ANSI38`, `BRICK`, `DOTS`, `NET`, `HONEY`...). You can replace it.
  `?` lists them.
- **Scale**: the patterns are in inches. For a drawing in millimetres, 25.4.
- **`U`**: lines at the distance and angle you give, single or crossed.
- **`SOLID`**: filled. It is the only one painted by GSX, because it is much faster.
- **Holes**: a boundary inside another one is a hole, and one inside that is filled again. With `,O` after the name only the
  outermost area is filled, and with `,I` holes are ignored.
- **Texts**: if you select them too, the lines do not go over them.
- **`*` before the name**: leaves separate lines. `EXPLODE` does the same later.
- **In the DXF** they are a block `*X` with the lines, as in AutoCAD 10, so that any program shows them. Some comments let
  them be read here as hatches again. Drawings with the old GSX patterns open with similar lines.

## PLOT

It draws on an **HPGL** plotter, through `LST:` or into a `.PLT` file. It asks the same as AutoCAD 10:
what to plot (Display, Extents, Limits, View, Window), to a file or not, units, origin, size,
rotation, pen width, number of pens and scale (`1=50`, or `F` to fit). The answers are kept for the
next PLOT, until you leave the program.

- On QDOS the plotter is on SER2 (not tested), and the files end in `_plt`. What follows about `LST:`
  is for CP/M. On Minix it is `/dev/lp` (not tested), and the files end in `.plt`.
- `LST:` is SER2 at 9600 baud. Change it with `SERCFG` before starting the CAD. If the plotter holds
  the transmission, the program waits; `^C` cancels and lifts the pen.
- **With a serial mouse on SER2** you have to plot to a file, or move `LST:` to SER1. Besides, with an
  8049 (no Hermes) a serial mouse on either port leaves the output at 1200 baud.
- A file can be sent later with `PIP LST:=PLATE.PLT`, or opened on a PC with an HPGL viewer.
- Colour 1 uses pen 1, colour 2 pen 2, and so on. With a single pen, everything uses it.
- The sizes (A4, A3, A and B) are close to what a desktop plotter can reach. You can give another one,
  up to 800 mm. The origin is the bottom left corner of the plotter; large ones have it in the centre.
- Areas are filled with lines one pen width apart. Hatches are the same lines of the drawing. It only
  uses IN, SP, PU, PD and LT.

## Formats

- ASCII **DXF**: reads and writes. It writes like AutoCAD 10 (AC1006), and also reads the ones of later
  releases if it knows their entities.
- Release 10 **DWG** (AC1006): **read only**; SAVE writes it as DXF. DWG files of other versions are
  rejected with a message.
- Dimensions are written as `DIMENSION`, with their picture in a block `*D`, as AutoCAD does.
- Whatever is not understood is counted and reported on loading. In a DWG, that includes attribute definitions.

The DWG format is not published. With a real Release 10 drawing, which is not included, only the
tables, blocks, INSERT, lines and 3D faces could be checked. LINE, ARC, CIRCLE, TEXT, POLYLINE and the
other 2D entities have only been tested with a DWG made here (`test/mkdwg.py`), not with one from
AutoCAD. Each record carries its size, and any that does not match is skipped.

## Differences from other CAD programs

- It only draws and edits in 2D. The 3D of a file is kept and can be **viewed** with VPOINT, without
  hidden line removal.
- `DIM` does not have the commands that came after Release 10 (ORDINATE, TEDIT, OBLIQUE, dimension styles). DIMSHO
  is kept, but does nothing.
- A hatch keeps its boundary, not its lines: it takes little memory, and it adapts when the part is stretched.
- The line types are those of GSX: their dashes do not change with the scale. `LTSCALE` only says so.
- WBLOCK and INSERT of a file use DXF, not DWG.
- ATTEXT does not have the DXF option, and there is no DDATTE.
- The free memory is for the drawing, and the limits also grow with it. `STATUS` shows the ones of each machine.
  With a new drawing, on QDOS, by total RAM:

  | | 640K | 3968K | 15232K |
  |---|---|---|---|
  | Free for the drawing | 116K | 3.3 MB | 14.2 MB |
  | Blocks / layers / styles | 120 / 64 / 8 | 662 / 250 / 64 | 2555 / 250 / 64 |
  | Selected objects | 1400 | 7915 | 30000 |
  | Segments in `TRIM`, `HATCH` or `AREA` | 400 | 1123 | 3647 |
  | Points in the boundary of a hatch | 370 | 670 | 1720 |

  The free memory includes the list of what is on the screen. If the drawing needs that room it takes it, and then
  redrawing is slower.
- When memory is low, what was erased is dropped between commands, and `U` only undoes the last ones. It says so
  the first time.
- There is no SHAPE, PRPLOT, SKETCH, PURGE, RENAME, TIME, SELECT, MULTIPLE, ISOPLANE, AutoLISP, or Spline in PEDIT.
- The screen has 4 colours: the others are drawn with the nearest one. The number is kept.

## Building

[QL_CPM68K](https://github.com/alvaroalea/QL_CPM68K) is needed, for QDOS too: the tools, `libgem`, GSX,
the mouse drivers and the emulator for the tests come from it. You also need what it needs: `qcc`
(xtc68) and `vasmm68k_mot`. It is looked for next to this project, in `../QL_CPM68K`; if it is
somewhere else, say so with the `CPM68K` variable.

    make qdos                   # build/qdos/acad-qdos.img, 720K disk that starts with BOOT
    make                        # build/cad.img, a CP/M disk for B:, and cadql.img, with the drawing of the QL
    make test-qdos              # QDOS tests, in sQLux (../sQLux-mcp or SQLUX_DIR)
    make test                   # CP/M tests, in qlemu (builds QL_CPM68K first)
    make minix                  # build/minix/usr, what goes to /usr on Minix
    make test-minix             # Minix tests, in sQLux
    make CPM68K=~/somewhere/else

`make test` needs a Minerva ROM, in the `QLROM` variable.

Minix does not need QL_CPM68K, but it does need [QL_MINIX](https://github.com/alvaroalea/QL_MINIX) already built, in
`../QL_MINIX` or in the `MINIX` variable, with its GCC. Its `ql/build_cad.sh` puts the CAD in the image. The tests use a
copy of that image (`ql/build/minix.win`, or the `WIN` variable).

QL_CPM68K carries a copy of this project in `extras/cad` (`git subtree`). There it is built with
`make cad`, which leaves the disk in `build/cad/cad.img`. Changes are made here.

## Speed (CP/M, in the emulator)

Loading `CAD.68K` takes about 30 seconds.

| | Opening (read and draw) | `REGEN` |
|---|---|---|
| `COLUMBIA`, 140 entities | 12 s | 3 s |
| `QL`, 714 entities | 111 s (27 to read) | 84 s |

## Sources

- `src/cpm.c` and `src/cpm.s`, `src/qdos.c` and `src/qdos.s`, or `src/minix.c` and `src/minixrt.s`: everything that depends on the system
  (startup, memory, keyboard, names, files and plotter). The interface is in `src/cad.h`. The choice
  is made at build time.
- `gsxq/`: `GSX_rext`. It uses `src/gsx.s`, the GSX of the QL_CPM68K BIOS, unchanged, and the mouse
  routines of QL_GEM and QL_CPM68K. There is nothing of the CAD in it: other programs can use it as described in
  `gsxq/qdos.inc`. The input functions of GSX (28 to 31) are not there.
- `src/minix.c` also stands in for GSX: it turns its functions into orders for MGR. It is the only file compiled with GCC; the
  rest goes through c68, as on the other two systems. `src/minixrt.s` joins them.
- `src/view.c`: the view and everything that goes to the screen, always through GSX.
- `src/cadasm.s`: point transformation and clipping.
  `src/cadfp.s`: IEEE double precision floating point. `fonts/font5x8.inc` is the 5x8 font of
  X Window (public domain), with three characters changed.
- `src/*.c`: `cmds` (commands and menu), `ui` (dialogue), `view` (view), `db` (drawing and undo),
  `geom`, `draw`, `edit`, `attr`, `hatch`, `dim`, `dxf`, `dwg`, `plot`, `util`.
- Fonts: *The Hershey Fonts were originally created by Dr. A. V. Hershey while working at the
  U. S. National Bureau of Standards*, in the JHF format of
  [hershey-fonts](https://github.com/kamalmostafa/hershey-fonts). `tools/mkshx.py` converts them to SHX.

## Licence

**GNU GPL v2 or later** (see [`LICENSE`](LICENSE)), except `gsxq/gsxrext.s` and the `GSX_rext` made from
it, which are **GPL v3**. The fonts keep their own (above).
