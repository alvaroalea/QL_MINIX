#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
mksheets.py - writes the scripts of the ISO sheets, sheets/ISOA*.SCR

A4, A3 and A2, landscape (L) and portrait (P), all in the layer SHEET, in mm of paper:

  ISO 5457   the edge of the trimmed sheet, the frame (0.7 mm; 20 mm at the left and
             10 at the other sides), centring marks, grid reference and trimming marks
  ISO 129    the variables of the dimensions
  ISO 7200   a title block 180 mm wide, at the bottom right corner

The title block is the block TITLE, with its data as attributes. Its INSERT is the last
command: the script ends there, and the CAD asks for them.
sheet() is also used by mkql.py, with a scale and the values.
"""
import os

CAD = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# trimmed size, and fields of the grid reference
SIZES = {'A4': (297, 210, 6, 4), 'A3': (420, 297, 8, 6), 'A2': (594, 420, 12, 8)}
LETTERS = 'ABCDEFGHJKLMNPQRSTUVWXYZ'    # no I, no O
TB_W, TB_H = 180, 36

# the title block: x, y, width, height, label, key of the value
# (the keys are the tags; PROMPTS, in the order they are asked)
CELLS = [
    (0, 27, 45, 9, 'Responsible dept.', 'dept'), (45, 27, 45, 9, 'Technical reference', 'ref'),
    (90, 27, 45, 9, 'Created by', 'by'), (135, 27, 45, 9, 'Approved by', 'ok'),
    (0, 0, 60, 27, 'Legal owner', 'owner'), (60, 9, 75, 18, 'Title', 'title'),
    (135, 18, 45, 9, 'Document type', 'type'), (135, 9, 45, 9, 'Drawing number', 'number'),
    (60, 0, 25, 9, 'Scale', 'scale'), (85, 0, 25, 9, '', ''), (110, 0, 25, 9, 'Size', 'size'),
    (135, 0, 8, 9, 'Rev.', 'rev'), (143, 0, 25, 9, 'Date', 'date'), (168, 0, 12, 9, 'Sheet', 'sheet'),
]
PROMPTS = [('title', 'Title', ''), ('number', 'Drawing number', ''), ('type', 'Document type', ''),
           ('owner', 'Legal owner', ''), ('by', 'Created by', ''), ('ok', 'Approved by', ''),
           ('dept', 'Responsible department', ''), ('ref', 'Technical reference', ''), ('date', 'Date', ''),
           ('rev', 'Revision', ''), ('scale', 'Scale', '1:1'), ('sheet', 'Sheet', '1/1')]
# dimensions as in ISO 129: text of 3.5 mm over the line and along it, without zeros at the end
DIMS = (('TXT', 3.5), ('ASZ', 3.5), ('EXO', 1), ('EXE', 2), ('DLI', 8), ('CEN', 2), ('TIH', 0), ('TOH', 0), ('TAD', 1),
        ('TOFL', 1), ('ZIN', 8))
TAGS = {'ok': 'APPROVED', 'by': 'CREATED', 'type': 'DOCTYPE'}


def num(v):
    s = '%.2f' % v
    s = s.rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


class Script:
    """the commands, with all the lengths multiplied by k"""
    def __init__(self, k=1):
        self.k, self.out = k, []

    def __call__(self, s):
        self.out.append(s)

    def p(self, x, y):
        return num(x * self.k) + ',' + num(y * self.k)

    def line(self, *pts):
        self('LINE ' + ' '.join(self.p(*q) for q in pts) + ' ')

    def pline(self, pts, w=0, close=False):
        w = num(w * self.k)
        self('PLINE %s W %s %s %s %s' % (self.p(*pts[0]), w, w, ' '.join(self.p(*q) for q in pts[1:]),
                                        'C' if close else ''))

    def rect(self, x0, y0, x1, y1, w=0):
        self.pline([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], w, True)

    def fill(self, x0, y0, x1, y1):
        self('SOLID %s %s %s %s ' % (self.p(x0, y0), self.p(x1, y0), self.p(x0, y1), self.p(x1, y1)))

    def circle(self, x, y, r):
        self('CIRCLE %s %s' % (self.p(x, y), num(r * self.k)))

    def text(self, x, y, h, s, just='', rot=0):
        self('TEXT %s%s %s %s %s' % (just + ' ' if just else '', self.p(x, y), num(h * self.k), num(rot), s))

    def write(self, path):
        with open(path, 'w') as f:
            f.write('\n'.join(self.out) + '\n')


def sheet(s, size, portrait, values=None):
    """the commands of a sheet. It leaves the layer 0 as the current one. Without values,
    INSERT is left asking for them"""
    w, h, nw, nh = SIZES[size]
    if portrait:
        w, h, nw, nh = h, w, nh, nw
    x0, y0, x1, y1 = 20, 10, w - 10, h - 10             # the frame
    s('BLIPMODE OFF')
    s('LIMITS 0,0 ' + s.p(w, h))
    s('LAYER N SHEET C GREEN SHEET S SHEET ')
    s('ZOOM A')
    s('STYLE STANDARD SIMPLEX 0 1 0')
    s('UNITS 2 0')
    for n, v in DIMS + ((('SCALE', s.k),) if s.k != 1 else ()):
        s('SETVAR DIM%s %s' % (n, v))
    title(s, x1 - TB_W, y0, size)       # (first, while there is nothing else to select)
    s.rect(0, 0, w, h)
    # trimming marks: two rectangles of 10 x 5 in each corner
    for sx, ex in ((1, 0), (-1, w)):
        for sy, ey in ((1, 0), (-1, h)):
            s.fill(ex, ey, ex + 10 * sx, ey + 5 * sy)
            s.fill(ex, ey + 5 * sy, ex + 5 * sx, ey + 10 * sy)
    s.rect(x0, y0, x1, y1, 0.7)
    # grid reference: 5 mm around the frame, fields of 50 mm from the centring marks.
    # A4 has it only at the top and at the right
    a4 = size == 'A4'
    if a4:
        s.pline([(x0, y1 + 5), (x1 + 5, y1 + 5), (x1 + 5, y0)])
    else:
        s.rect(x0 - 5, y0 - 5, x1 + 5, y1 + 5)

    def fields(n, length, lo, hi):
        cuts = [length / 2 + 50 * i for i in range(1 - n // 2, n // 2)]
        e = [lo] + cuts + [hi]
        return cuts, [(a + b) / 2 for a, b in zip(e, e[1:])]
    cuts, mid = fields(nw, w, x0, x1)
    for y in [y1 + 2.5] + ([] if a4 else [y0 - 2.5]):
        for x in cuts:
            if x != w / 2:
                s.line((x, y - 2.5), (x, y + 2.5))
        for i, x in enumerate(mid):
            s.text(x, y, 3.5, str(i + 1), 'M')
    cuts, mid = fields(nh, h, y0, y1)
    for x in [x1 + 2.5] + ([] if a4 else [x0 - 2.5]):
        for y in cuts:
            if y != h / 2:
                s.line((x - 2.5, y), (x + 2.5, y))
        for i, y in enumerate(reversed(mid)):
            s.text(x, y, 3.5, LETTERS[i], 'M')
    # centring marks: from the border of the grid to 10 mm inside the frame
    for a, b in (((x0 - 5, h / 2), (x0 + 10, h / 2)), ((x1 + 5, h / 2), (x1 - 10, h / 2)),
                 ((w / 2, y1 + 5), (w / 2, y1 - 10)), ((w / 2, y0 - 5), (w / 2, y0 + 10))):
        if not (b == (w / 2, y0 + 10) and w / 2 > x1 - TB_W):    # (over the title block it stops at the frame)
            s.pline([a, b], 0.7)
        else:
            s.pline([a, (w / 2, y0)], 0.7)
    s('LAYER S 0 ')
    s('INSERT TITLE %s 1  0' % s.p(x1 - TB_W, y0))
    if values is not None:
        s('\n'.join(values.get(k, '') for k, _, _ in PROMPTS))


def title(s, x, y, size):
    """the block TITLE, drawn at x, y"""
    def attr(key, mode, just, px, py, h):
        what = {k: (p, d) for k, p, d in PROMPTS}
        tag = TAGS.get(key, key.upper())
        if key == 'size':
            s('ATTDEF %s %s %s' % (mode, tag, size))
        else:
            s('ATTDEF %s %s %s' % (mode, tag, what[key][0]))
            s(what[key][1])
        s('%s%s %s 0' % (just and just + ' ', s.p(px, py), num(h * s.k)))

    place = {}
    s.pline([(x, y), (x, y + TB_H), (x + TB_W, y + TB_H)], 0.7)
    for a, b in (((0, 27), (180, 27)), ((60, 9), (180, 9)), ((135, 18), (180, 18)), ((60, 0), (60, 27)),
                 ((135, 0), (135, 36)), ((45, 27), (45, 36)), ((90, 27), (90, 36)), ((85, 0), (85, 9)),
                 ((110, 0), (110, 9)), ((143, 0), (143, 9)), ((168, 0), (168, 9))):
        s.line((x + a[0], y + a[1]), (x + b[0], y + b[1]))
    for cx, cy, w, h, label, key in CELLS:
        if label:
            s.text(x + cx + 1, y + cy + h - 2.6, 1.8, label)
        if key in ('title', 'owner'):
            place[key] = ('M', x + cx + w / 2, y + cy + (h - 3) / 2, 5)
        elif key:
            place[key] = ('', x + cx + 1.5, y + cy + 1.6, 2.2 if key in ('date', 'sheet', 'rev') else 3.5)
    # first angle projection: a cone from the side, and from its small end
    cx, cy = x + 91.5, y + 4.5
    s.pline([(cx - 4, cy - 1.5), (cx + 3, cy - 3), (cx + 3, cy + 3), (cx - 4, cy + 1.5)], 0, True)
    s.circle(cx + 10.5, cy, 3)
    s.circle(cx + 10.5, cy, 1.5)
    attr('size', 'C ', *place['size'])
    for i, (key, _, _) in enumerate(PROMPTS):
        attr(key, '' if i else 'C ', *place[key])       # (C again: the mode goes back)
    s('BLOCK TITLE %s W %s %s ' % (s.p(x, y), s.p(x - 2, y - 1), s.p(x + TB_W + 2, y + TB_H + 2)))


def main():
    d = os.path.join(CAD, 'sheets')
    os.makedirs(d, exist_ok=True)
    for size in SIZES:
        for c in 'LP':
            s = Script()
            sheet(s, size, c == 'P')
            s.write(os.path.join(d, 'ISO%s%s.SCR' % (size, c)))


if __name__ == '__main__':
    main()
