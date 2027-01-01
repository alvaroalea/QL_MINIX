#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Alvaro Alea
"""
mkql.py - writes samples/QL.SCR: the Sinclair QL at 1:2 on an ISO A2 sheet

Front view, plan and left side view (first angle projection), and an isometric drawing,
all flat (2D). They come from one model made of boxes, and here the hidden lines are
taken away. The case is 472 x 138 x 46 mm; the details are by eye, from photographs.

The keys are blocks, and their legend is an attribute (LEGEND). The normal ones are one INSERT
copied with COPY Multiple, and then ATTEDIT gives each one its letter; the wide ones, an INSERT
that is told its legend. The slot of a Microdrive, with its light, is another block, and so is the Sinclair logo: outlines, not a text, from Sinclair.svg of Wikimedia
Commons (public domain), with the size and place that it has in the photograph.

The model is in real mm, so the dimensions are the real ones; the sheet is twice its size.
"""
import math
import os

import mksheets
from mksheets import CAD, Script, num

EPS = 1e-3
C30 = math.cos(math.pi / 6)

# ---- the model: x from the left, y from the front, z up
Z1, ZT, ZK, ZM = 20, 38, 43, 46          # lower case, top, keys, Microdrives
P = 18.7                                # from key to key


def px(x):                              # from a photograph 1246 x 360
    return (x - 22) * 472 / 1246


def py(y):
    return (380 - y) * 138 / 360


ROWS = [(py(143.5), py(97)), (py(192), py(145)), (py(241), py(195)), (py(291), py(245)), (py(341), py(294))]
ROWS = [(ROWS[0][0] + P * -i, ROWS[0][0] + P * -i + P - 0.7) for i in range(5)]
X0 = px(124)


def keys():
    """(x0, x1, row, legend)"""
    r = [(px(55), px(104), i, 'F%d' % (i + 1)) for i in range(5)]

    def run(row, x, names):
        for n in names:
            w = P
            if isinstance(n, tuple):
                n, w = n
            r.append((x, x + w - 0.5, row, n))
            x += w
        return x
    e = X0 + 14.5 * P                   # the right edge of the rows 2 to 5
    run(0, X0, ['ESC'] + list('1234567890-=~\\'))
    x = run(1, X0, [('TABULATE', 1.5 * P)] + list('QWERTYUIOP[]'))
    x = run(2, X0, [('CAPS LOCK', 1.75 * P)] + list("ASDFGHJKL;'"))
    x = run(3, X0, [('SHIFT', 2.25 * P)] + list('ZXCVBNM,./'))
    r.append((x, e - 0.5, 3, 'SHIFT'))
    x = run(4, X0, [('CTRL', 1.75 * P), 'left', 'right', ('', 7 * P), 'up', 'down'])
    r.append((x, e - 0.5, 4, 'ALT'))
    return r


KEYS = keys()
EX = (X0 + 12.75 * P, X0 + 13.5 * P, X0 + 14.5 * P - 0.5)       # ENTER is an L in the rows 2 and 3
BOXES = [
    (10, 448, 8, 130, 0, Z1),           # lower case
    (0, 325, 0, 138, Z1, ZT),           # upper case, with the keyboard
    (325, 458, 0, 138, Z1, 27),         # the step in front of the Microdrives
    (325, 458, 128, 138, 27, ZT),       # and behind them
    (325, 448, 16, 128, 27, ZM),        # Microdrives
    (448, 472, 15, 128, 24, ZM),        # the end with ribs
    (px(55), px(104) - 0.5, ROWS[4][0], ROWS[0][1], ZT, ZK),
]
for i, (a, b) in enumerate(ROWS):
    BOXES.append((X0, X0 + (15 if i == 0 else 14.5) * P - 0.5, a, b if i == 0 else b + 0.7, ZT, ZK))


def details():
    """lines on the faces: (points, layer)"""
    r = []

    for y in (47, 94, 143, 193, 242, 291, 344):         # the grooves
        y = py(y)
        r.append(([(0, y, ZT), (325, y, ZT)], 'DETAIL'))
        if 16 < y < 127:
            r.append(([(325, y, ZM), (448, y, ZM)], 'DETAIL'))
    for i in range(22):                                 # the ribs
        y = 20 + 5 * i
        r.append(([(449.5, y, ZM), (472, y, ZM), (472, y, 24)], 'DETAIL'))
    for i in range(24):                                 # the vents
        r.append(([(328 + 5 * i, 132, ZT), (328 + 5 * i, 138, ZT)], 'DETAIL'))
    r.append(([(11.5, 4, ZT), (14, 4, ZT), (14, 11, ZT), (11.5, 11, ZT), (11.5, 4, ZT)], 'DETAIL'))  # power
    for x0, x1, row, n in KEYS:                         # between the keys, in front
        y = ROWS[row][0]
        if x0 > X0 + 1:
            r.append(([(x0 - 0.25, y, ZT), (x0 - 0.25, y, ZK)], 'KEYS'))
    for i in range(4):
        for x in (px(55), ):
            r.append(([(x, ROWS[i][0] - 0.35, ZT), (x, ROWS[i][0] - 0.35, ZK)], 'KEYS'))
    return r


# ---- views: direction to the viewer, and the projection
VIEWS = {
    'front': ((0, -1, 0), lambda p: (p[0], p[2])),
    'plan': ((0, 0, 1), lambda p: (p[0], p[1])),
    'left': ((-1, 0, 0), lambda p: (138 - p[1], p[2])),
    'iso': ((1, -1, 1), lambda p: ((p[0] + p[1]) * C30, p[2] + (p[1] - p[0]) / 2)),
}


def inside(p):
    return any(a < p[0] < b and c < p[1] < d and e < p[2] < f for a, b, c, d, e, f in BOXES)


def hidden(p, v):
    """is there something between p and the viewer?"""
    for b in BOXES:
        t0, t1 = 2 * EPS, 1e9
        for i in range(3):
            lo, hi = b[2 * i] + EPS, b[2 * i + 1] - EPS
            if v[i] == 0:
                if not lo < p[i] < hi:
                    t1 = -1
            else:
                a, c = sorted(((lo - p[i]) / v[i], (hi - p[i]) / v[i]))
                t0, t1 = max(t0, a), min(t1, c)
        if t1 > t0:
            return True
    return False


def is_edge(p, axis):
    """an edge of the whole: not where two boxes make one flat face"""
    u, w = [i for i in range(3) if i != axis]
    q = []
    for du, dw in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        r = list(p)
        r[u] += du * EPS / 2
        r[w] += dw * EPS / 2
        q.append(inside(r))
    n = sum(q)
    return n in (1, 3) or (n == 2 and q[0] == q[2])


def seen(a, b, ok):
    """the pieces of a-b where ok(point)"""
    n = max(2, int(math.dist(a, b) / 0.9))

    def at(t):
        return tuple(x + (y - x) * t for x, y in zip(a, b))

    def edge(t0, t1):                   # ok(t0) != ok(t1)
        s = ok(at(t0))
        for _ in range(24):
            m = (t0 + t1) / 2
            if ok(at(m)) == s:
                t0 = m
            else:
                t1 = m
        return (t0 + t1) / 2
    ts = [(i + 0.5) / n for i in range(n)]
    st = [ok(at(t)) for t in ts]
    r, start = [], 0.0 if st[0] else None
    for i in range(1, n):
        if st[i] != st[i - 1]:
            t = edge(ts[i - 1], ts[i])
            if st[i]:
                start = t
            else:
                r.append((at(start), at(t)))
                start = None
    if start is not None:
        r.append((at(start), at(1.0)))
    return r


def project(view):
    """{layer: [(x0, y0, x1, y1)]} without what is hidden"""
    v, f = VIEWS[view]
    lines = {}

    def add(layer, a, b):
        a, b = f(a), f(b)
        if math.dist(a, b) > 0.05:
            lines.setdefault(layer, []).append((a, b))
    for k, b in enumerate(BOXES):
        for axis in range(3):
            u, w = [i for i in range(3) if i != axis]
            for cu in b[2 * u:2 * u + 2]:
                for cw in b[2 * w:2 * w + 2]:
                    p = [0, 0, 0]
                    p[u], p[w] = cu, cw
                    cuts = sorted({b[2 * axis], b[2 * axis + 1]} |
                                  {c for o in BOXES for c in o[2 * axis:2 * axis + 2] if b[2 * axis] < c < b[2 * axis + 1]})
                    for lo, hi in zip(cuts, cuts[1:]):
                        p[axis] = lo
                        a = tuple(p)
                        p[axis] = hi
                        for s in seen(a, tuple(p), lambda q: is_edge(q, axis) and not hidden(q, v)):
                            add('KEYS' if k > 5 else 'CASE', *s)
    for pts, layer in details():
        if layer == 'DETAIL' and view in ('front', 'left'):
            continue                    # (on the top: from there they are its edge)
        for a, b in zip(pts, pts[1:]):
            for s in seen(a, b, lambda q: not hidden(q, v)):
                add(layer, *s)
    return {l: merge(s) for l, s in lines.items()}


def merge(segs):
    """one line for the pieces that are in the same one"""
    lines = {}
    for (x0, y0), (x1, y1) in segs:
        a = math.atan2(y1 - y0, x1 - x0) % math.pi
        if math.pi - a < 1e-4:
            a = 0.0
        c, s = math.cos(a), math.sin(a)
        d = round(y0 * c - x0 * s, 2)
        for key in ((round(a, 3), d), (round(a, 3), round(d + 0.01, 2)), (round(a, 3), round(d - 0.01, 2))):
            if key in lines:
                break
        else:
            key = (round(a, 3), d)
            lines[key] = (c, s, y0 * c - x0 * s, [])
        lines[key][3].append(sorted((x0 * c + y0 * s, x1 * c + y1 * s)))
    r = []
    for c, s, d, iv in lines.values():
        iv.sort()
        out = [iv[0][:]]
        for a, b in iv[1:]:
            if a <= out[-1][1] + 0.06:
                out[-1][1] = max(b, out[-1][1])
            else:
                out.append([a, b])
        r += [((a * c - d * s, a * s + d * c), (b * c - d * s, b * s + d * c)) for a, b in out if b - a > 0.6]
    return r


# ---- the drawing
def cap(x0, x1, y0, y1, r=4):
    """the outline of a long key, with round corners"""
    pts = []
    for cx, cy, a in ((x1 - r, y0 + r, -90), (x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180)):
        for i in range(4):
            t = math.radians(a + 30 * i)
            pts.append((cx + r * math.cos(t), cy + r * math.sin(t)))
    return pts


ARROWS = {'left': (-1, 0), 'right': (1, 0), 'up': (0, 1), 'down': (0, -1)}
MDV = (334, 390)                        # the slots of the Microdrives, at y = 16, z = 30


def box(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


# the letters, as in the SVG: y goes down
LOGO = [
    [(8.9, 78.2), (8.9, 67.6), (91.4, 67.6), (91.4, 55.6), (8.9, 55.6), (8.9, 23.4), (102.6, 23.4), (102.6, 33.9),
     (20.1, 33.9), (20.1, 45.1), (102.6, 45.1), (102.6, 78.2)],                                         # s
    box(109.4, 23.4, 120.6, 78.2), box(109.4, 6.9, 120.6, 17.4),                                        # i
    [(126.7, 78.2), (126.7, 23.4), (220.4, 23.4), (220.4, 78.2), (209.2, 78.2), (209.2, 33.9), (137.9, 33.9),
     (137.9, 78.2)],                                                                                    # n
    [(226.4, 78.2), (226.4, 23.4), (320.2, 23.4), (320.2, 33.9), (237.7, 33.9), (237.7, 67.7), (320.2, 67.7),
     (320.2, 78.2)],                                                                                    # c
    box(327.7, 6.9, 338.9, 78.2),                                                                       # l
    [(344.9, 23.4), (438.7, 23.4), (438.7, 78.2), (344.9, 78.2), (344.9, 45.9), (427.4, 45.9), (427.4, 33.9),
     (344.9, 33.9)], box(356.2, 55.6, 427.4, 67.6),                                                     # a
    box(445.4, 23.4, 456.7, 78.2), box(445.4, 6.9, 456.7, 17.4),                                        # i
    [(463.5, 78.2), (463.5, 23.4), (557.2, 23.4), (557.2, 33.9), (474.7, 33.9), (474.7, 78.2)],         # r
]
LOGO_AT = (px(54.4), py(89))
LOGO_K = (px(270) - px(54.4)) / (557.2 - 8.9)


def height(n):
    """of the legend"""
    return 2.5 if len(n) > 2 else 3.5 if len(n) == 2 else 6


def wide(x0, x1):
    """the block of a long key: its width in 1/100 of a key"""
    return 'KEY%d' % round((x1 - x0 + 0.5) / P * 100)


def blocks(s, iso, by):
    """the ones of a view, made one after another in the empty drawing, and erased by BLOCK"""
    f = VIEWS['iso' if iso else 'plan'][1]
    k, rot, sfx, bx = (C30, 330, 'I', 500) if iso else (1, 0, '', 300)
    h = (P - 0.7) / 2

    def at(x, y):
        a, b = f((x, y, 0))
        return bx + a, by + b

    def block(name, legend=None, size=6):
        if legend is not None:
            s('LAYER S TEXT ')
            s('ATTDEF  LEGEND Legend')
            s(legend)
            s('M %s %s %d' % (s.p(bx, by), num(size * k), rot))
            s('LAYER S 0 ')
        s('BLOCK %s %s W %s %s ' % (name + sfx, s.p(bx, by), s.p(bx - 150, by - 150), s.p(bx + 150, by + 150)))
    # (what is in the layer 0 is drawn with the one of the INSERT)
    s('LAYER S 0 ')
    s('STYLE %s SIMPLEX 0 1 %d' % (('ISO', 30) if iso else ('STANDARD', 0)))
    w, r = (P - 0.5) / 2, 7.4
    s.pline([at(-w, -h), at(w, -h), at(w, h), at(-w, h)], 0, True)
    if iso:
        s('ELLIPSE C %s %s %s' % (s.p(bx, by), s.p(bx + r * math.sqrt(1.5), by), num(r * math.sqrt(0.5))))
    else:
        s.circle(bx, by, r)
    block('KEY', '1')
    done = set()
    for x0, x1, row, n in KEYS:
        w = (x1 - x0) / 2
        if x1 - x0 < P or wide(x0, x1) in done:
            continue
        done.add(wide(x0, x1))
        s.pline([at(-w, -h), at(w, -h), at(w, h), at(-w, h)], 0, True)
        s.pline([at(*p) for p in cap(1.5 - w, w - 1.5, 2 - h, h - 2)], 0, True)
        block(wide(x0, x1), '', 2.5)
    a, b, c, y0, y1, y2 = enter()
    s.pline([at(*p) for p in ((a, y0), (c, y0), (c, y1), (b, y1), (b, y2), (a, y2))], 0, True)
    s.pline([at(*p) for p in ((a + 2, y0 + 2), (c - 1.5, y0 + 2), (c - 1.5, y1 - 2), (b + 1.5, y1 - 2),
                              (b + 1.5, y2 - 2), (a + 2, y2 - 2))], 0, True)
    block('ENTER', 'ENTER', 2.5)
    for q in LOGO:
        q = [((x - 8.9) * LOGO_K, (78.2 - y) * LOGO_K) for x, y in q]
        if not iso:
            s.pline([at(*p) for p in q], 0, True)
            continue
        for p, e in zip(q, q[1:] + q[:1]):              # (the keys are higher, and hide a part)
            p, e = [(LOGO_AT[0] + x, LOGO_AT[1] + y, ZT) for x, y in (p, e)]
            for c, d in seen(p, e, lambda z: not hidden(z, VIEWS['iso'][0])):
                if math.dist(c, d) > 0.05:
                    s.line(*[at(z[0] - LOGO_AT[0], z[1] - LOGO_AT[1]) for z in (c, d)])
    block('LOGO')
    f = VIEWS['iso' if iso else 'front'][1]
    for x0, x1, z1 in ((0, 45, 10), (48, 51, 3)):
        q = [f(p) for p in ((x0, 0, 0), (x1, 0, 0), (x1, 0, z1), (x0, 0, z1))]
        s.pline([(bx + x, by + y) for x, y in q], 0, True)
    block('MDV')


def enter():
    """ENTER is an L in the rows 2 and 3: its corners, from the centre of its legend"""
    (y0, _), (y2, y1) = ROWS[2], ROWS[1]
    cx, cy = enter_at()
    return [v - cx for v in EX] + [v - cy for v in (y0, y1, y2)]


def enter_at():
    return (EX[0] + EX[2]) / 2, ROWS[2][0] + P / 2 - 0.3


def draw(s, view, ox, oy):
    v, f = VIEWS[view]
    iso = view == 'iso'

    def put(x, y, z=ZK):
        a, b = f((x, y, z))
        return ox + a, oy + b
    sfx, k = ('I', C30) if iso else ('', 1)
    if view in ('front', 'iso'):
        s('LAYER S CASE ')
        a, b = [s.p(*put(x, 16, 30)) for x in MDV]
        s('INSERT MDV%s %s 1  0' % (sfx, a))
        s('COPY L  %s %s' % (a, b))
    if view in ('plan', 'iso'):         # (first: ATTEDIT needs memory for the old ones)
        keyboard(s, sfx, k, put, ox, oy, iso)
    for layer, segs in project(view).items():
        s('LAYER S %s ' % layer)
        for a, b in segs:
            s.line((ox + a[0], oy + a[1]), (ox + b[0], oy + b[1]))


def keyboard(s, sfx, k, put, ox, oy, iso):
    s('LAYER S KEYS ')
    one = []                            # the normal keys: where, and legend
    for x0, x1, row, n in KEYS:
        y0, y1 = ROWS[row]
        cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
        if x1 - x0 < P:
            one.append((s.p(*put(cx, cy)), '' if n in ARROWS else n))
        else:
            s('INSERT %s %s 1  0' % (wide(x0, x1) + sfx, s.p(*put(cx, cy))))
            s(n)
        if n in ARROWS:
            dx, dy = ARROWS[n]
            s.pline([put(cx - 4 * dx, cy - 4 * dy), put(cx + 4 * dx, cy + 4 * dy)])
            s.pline([put(cx + dx * 1 + dy * 3, cy + dy * 1 + dx * 3), put(cx + 4 * dx, cy + 4 * dy),
                     put(cx + dx * 1 - dy * 3, cy + dy * 1 - dx * 3)])
    s('INSERT ENTER%s %s 1  0' % (sfx, s.p(*put(*enter_at()))))
    s('')
    # one key, its copies, and the legend of each one, in the same order
    s('INSERT KEY%s %s 1  0' % (sfx, one[0][0]))
    s('')
    s('COPY L  M %s %s ' % (one[0][0], ' '.join(p for p, _ in one)[len(one[0][0]) + 1:]))
    s('ATTEDIT Y KEY%s LEGEND *' % sfx)
    s('W %s %s ' % (s.p(ox - 5, oy - 240 if iso else oy - 5), s.p(ox + 540, oy + 145)))
    for _, n in one:
        s(('H %s ' % num(height(n) * k) if height(n) != 6 else '') + 'V  ' + n)
        s('')
    s('LAYER S TEXT ')
    s('INSERT LOGO%s %s 1  0' % (sfx, s.p(*put(*LOGO_AT, ZT))))
    s('TEXT F %s %s %s QL' % (s.p(*put(433, 36, ZM)), s.p(*put(446, 36, ZM)), num(8.5 * k)))


def main():
    s = Script()
    out = Script(2)
    mksheets.sheet(out, 'A2', False, {
        'title': 'SINCLAIR QL', 'owner': 'QL_ACad', 'type': 'General view', 'number': 'QL-001', 'scale': '1:2',
        'rev': 'A', 'date': '2026-12-30', 'sheet': '1/1', 'by': 'QL.SCR'})
    # the blocks go first, while the drawing is empty
    n = [i for i, l in enumerate(out.out) if l == 'ZOOM A'][0] + 1
    head, tail = out.out[:n], out.out[n:]
    s('LAYER N CASE,KEYS,DETAIL,TEXT,DIMS C GREEN KEYS,DIMS C RED DETAIL S 0 ')
    blocks(s, False, 400)
    blocks(s, True, 400)
    s('STYLE STANDARD SIMPLEX 0 1 0')
    s('LAYER S SHEET ')
    made, s.out = s.out, []
    fx, fy = 120, 690                   # where the views are
    s('STYLE ISO SIMPLEX 0 1 30')
    draw(s, 'iso', 130, 40 + 472 / 2)
    s('STYLE STANDARD SIMPLEX 0 1 0')
    draw(s, 'plan', fx, 470)
    draw(s, 'front', fx, fy)
    draw(s, 'left', 720, fy)
    s('STYLE STANDARD SIMPLEX 0 1 0')
    s('LAYER S DIMS ')
    s('DIM HOR %s %s %s\n' % (s.p(fx, fy + ZT), s.p(fx + 325, fy + ZM), s.p(fx + 160, fy + 64)))
    s('BAS %s\n' % s.p(fx + 472, fy + ZM))
    s('VER %s %s %s\n' % (s.p(fx + 10, fy), s.p(fx + 325, fy + ZM), s.p(fx - 35, fy + 20)))
    s('HOR %s %s %s\n' % (s.p(720, fy + ZT), s.p(858, fy + ZT), s.p(790, fy + 80)))
    s('VER %s %s %s\n' % (s.p(fx, 470), s.p(fx, 608), s.p(fx - 35, 530)))
    s('EXIT')
    s('LAYER S TEXT ')
    y = 560
    for h, t in ((14, 'Sinclair QL, 1984'), (8, 'Motorola 68008 at 7.5 MHz'), (8, '128K of RAM, 48K of ROM'),
                 (8, 'Two Microdrives'), (8, 'Overall: 472 x 138 x 46 mm'), (6, 'The details are by eye, from photographs.'),
                 (6, 'All dimensions in mm.')):
        s.text(760, y, h, t)
        y -= 22
    s('LAYER S 0 ')
    s('ZOOM A')
    s.out = head + made + tail + s.out
    s.write(os.path.join(CAD, 'samples', 'QL.SCR'))


if __name__ == '__main__':
    main()
