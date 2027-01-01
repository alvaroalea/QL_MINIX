/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * view.c - the view and the entities on it, with GSX
 *
 * All goes the same way: point (doubles) -> pixel (xf_pt), segment -> v_seg.
 * v_seg draws it, or looks if it is in a window (vmode), so picking, extents and
 * drawing are the same code. What is drawn is also kept in a list of
 * pixels (the "display list"), with the entity it comes from: REDRAW, the
 * highlighting and the picking use the list, and only a regeneration goes
 * through the doubles again. */
#include "cad.h"

double vcx, vcy, vsc;           /* centre in the plane of the view, pixels per unit */
double vdir[3], vax[3], vay[3]; /* where it is seen from; axes of the screen */
double lim[4] = { 0.0, 0.0, 12.0, 9.0 };
double textsz = 0.2, gridsp[2], snapsp[2];
int plan, grid, snap, ortho, fill = 1, qtext, blips = 1;
VM vm0;

int fcol = -1, flt;             /* colour and line type for all, if fcol >= 0 */
int vbad;                       /* something was too far away */
int dlok, dlfull;               /* the list is the screen; it did not fit */
static int dlog;                /* what is drawn goes to it */
static int *dl;
static long dln, dlmax, dl0max;
static int bcol, blt;           /* of the polyline in vbuf */
static int gcol = -1, glt = -1, gfst = -1, gfcol = -1;   /* what GSX has now */

static int gc[16], gi[HCOL + 2], gp[520], go[64], gq[32];
static long gpb[5];

static void gsx(int op, int sub, int np, int ni)
{
        gc[0] = op; gc[1] = np; gc[3] = ni; gc[5] = sub;
        gpb[0] = (long) gc; gpb[1] = (long) gi; gpb[2] = (long) gp;
        gpb[3] = (long) go; gpb[4] = (long) gq;
        gsx_go(gpb);
}

static void gsx1(int op, int v) { gi[0] = v; gsx(op, 0, 0, 1); }

/* the colours here: 0 black, 1 white, 2 red, 3 green. In GSX white is 7, or the
 * highest one if there are less (monochrome: 1, and all are white) */
static int gcolour[4] = { 0, 7, 1, 2 };

/* writing mode: 1 replace, 2 transparent, 3 XOR. GSX may have only the first */
static int gwm, hasinv, hasxor;
static void wm(int m) { if (m != gwm) gsx1(32, gwm = m); }

/* ---- the screen and its letters. GSX has font 1, the one of the console, and
 * ours (5X8.FNT, a font of GEM) is given to it with the function of GEM 119.
 * A GSX without it does nothing, and then all is done with font 1 */
double asp;
int wx1, wy0, wy1;
int cw, chh, tcols, trows, cmdy, menx, menn;
static int minch;               /* lowest letter, coordinates of GSX */
static int fnum = 1;            /* the font of the drawing screen */
static int fbig;                /* the one of the console is in use */
static int base1, gtcol;        /* from the top of the cell to the base line */
static int fnt[512];

static void loadfnt()
{
        int n = go[10];         /* fonts that there are */

        if (!f_open("5X8.FNT")) return;
        if (f_read((char *) fnt, 1024) > 88) {
                *(long *) (gc + 7) = (long) fnt;
                go[0] = 0;
                gsx(119, 0, 0, 1);
                if (go[0] > 0) fnum = n + 1;
        }
        f_close_r();
}

/* pixels of a size of GSX */
static int gsize(int v, int all) { return (int) (((long) v * all + 16384L) >> 15); }

/* the letter: big, the one of the console, or ours */
void v_font(int big)
{
        int n = big ? 1 : fnum, h;

        fbig = big;
        go[0] = 0;
        gsx1(21, n);
        if (go[0] != n) fnum = 1;
        gp[0] = 0; gp[1] = minch;
        gsx(12, 0, 1, 0);
        h = gsize(gq[1], scrh);
        cw = gsize(gq[2], scrw); chh = gsize(gq[3], scrh);
        base1 = chh - 1 - (chh - h) * 2 / 3;
        tcols = scrw / cw; if (tcols > HCOL) tcols = HCOL;
        trows = scrh / chh; if (trows > HROW) trows = HROW;
        cmdy = scrh - chh - chh;
}

/* where the things are, with the letter in use */
void v_layout()
{
        wy0 = chh + 1;
        wy1 = cmdy - 2;
        wx1 = ((scrw - MENW * cw - 1) & ~15) - 1;
        menx = wx1 + 2;
        menn = (wy1 - wy0) / chh;
}

/* ---- copies with the function 109 of GEM (vro_cpyfm). A GSX without it does
 * nothing: hascopy = 0, and the screen is drawn again when it is needed */
typedef struct { long addr; int w, h, wdw, std, planes, r[3]; } MFDB;
static MFDB mscr, mmem;                 /* the screen; its copy */
static int hascopy, planes;             /* 2 = only from the screen to the screen (minix.c) */
static void gpts(int *p, int n);

static void cpy(MFDB *from, MFDB *to, int x0, int y0, int x1, int y1, int dy)
{
        int p[8];

        p[0] = p[4] = x0; p[2] = p[6] = x1;
        p[1] = y0; p[3] = y1; p[5] = y0 + dy; p[7] = y1 + dy;
        gpts(p, 4);
        *(long *) (gc + 7) = (long) from;
        *(long *) (gc + 9) = (long) to;
        gi[0] = 3;
        gsx(109, 0, 4, 1);
}

/* memory for a copy of the screen, 0 = there cannot be one, or the drawing needs it more (CP/M with 640K):
 * then the screen is drawn again after the text */
static long savesize()
{
        long n = (long) ((scrw + 15) >> 4) * 2 * planes * scrh;

        return hascopy == 1 && n <= 32768L && memtop - memlo >= 180000L ? n : 0;
}

int s_save()
{
        if (!mmem.addr) return 0;
        cpy(&mscr, &mmem, 0, 0, scrw - 1, scrh - 1, 0);
        return 1;
}

int s_rest()
{
        if (!mmem.addr) return 0;
        cpy(&mmem, &mscr, 0, 0, scrw - 1, scrh - 1, 0);
        return 1;
}

static void what_gsx()
{
        int t[16], i;

        go[0] = 0; gsx1(32, 2); hasinv = go[0] == 2;
        go[0] = 0; gsx1(32, 3); hasxor = go[0] == 3;
        gsx1(32, gwm = 1);
        mmem.addr = (long) t;                   /* 16 pixels of the screen, black */
        mmem.w = 16; mmem.h = mmem.wdw = 1;
        hascopy = go[0] = 0;                    /* (as many planes as it takes) */
        for (planes = 4; planes; planes--) {
                for (i = 0; i < 16; i++) t[i] = 0x5A5A;
                mscr.planes = mmem.planes = planes;
                cpy(&mscr, &mmem, 0, 0, 15, 0, 0);
                if (t[0] != 0x5A5A) { hascopy = 1; break; }
        }
        if (!hascopy && go[0] == 2) hascopy = 2;
        mmem.addr = 0;
        mmem.w = scrw; mmem.h = scrh; mmem.wdw = (scrw + 15) >> 4;
}

/* open workstation: the screen in black */
static void wopen()
{
        int i;

        for (i = 0; i < 10; i++) gi[i] = 1;
        gsx(1, 0, 0, 10);
        scrw = go[0] + 1; scrh = go[1] + 1;
        asp = (double) go[3] / (double) go[4];
        minch = gq[1];
}

/* the screen is a window, and it has another size: the same drawing in it. The list is no longer good */
void v_size()
{
        int b = fbig;
        double w = WX1 - WX0, h = WY1 - WY0;

        wopen();
        v_font(0);
        v_layout();
        vsc *= dmin((WX1 - WX0) / w, (WY1 - WY0) / h);
        v_set();
        dlok = 0;
        if (b) v_font(1);
}

void v_open()
{
        wopen();
        loadfnt();
        what_gsx();
        gsx1(18, 1);
        gcol = glt = gfst = gfcol = gtcol = -1;
        v_font(0);
        v_layout();
}

void v_close()
{
        if (fnum > 1) gsx(120, 0, 0, 1);
        gsx(2, 0, 0, 0);
}

/* pixels to the coordinates of GSX: n points of p in gp */
static void gpts(int *p, int n)
{
        register int *q = gp;

        if (scrw == 512 && scrh == 256) {
                while (n--) { *q++ = *p++ << 6; *q++ = (255 - *p++) << 7; }
                return;
        }
        while (n--) {
                *q++ = (int) ((((long) *p++ << 15) + scrw - 1) / scrw);
                *q++ = (int) ((((long) (scrh - 1 - *p++) << 15) + scrh - 1) / scrh);
        }
}

static void gpoly(int *p, int n, int col, int lt)
{
        if (lt != glt) gsx1(15, glt = lt);
        if (col != gcol) { gsx1(17, gcolour[col]); gcol = col; }
        gpts(p, n);
        gsx(6, 0, n, 0);
}

static void gline(int *p, int n, int col, int lt) { wm(1); gpoly(p, n, col, lt); }

/* a line in XOR: twice, nothing */
void s_xline(int x0, int y0, int x1, int y1)
{
        int p[4];

        if (!hasxor) return;
        wm(3);
        p[0] = x0; p[1] = y0; p[2] = x1; p[3] = y1;
        gpoly(p, 2, 1, 1);
}

/* cross hair of the size of the drawing area, XOR */
void s_cross(int x, int y)
{
        s_xline(WX0, y, WX1, y);
        s_xline(x, WY0, x, WY1);
}

/* the areas are always solid */
static void gfattr(int col)
{
        if (gfst) { gfst = 0; gsx1(23, 1); }
        if (col != gfcol) { gsx1(25, gcolour[col]); gfcol = col; }
}

static void gfill(int *p, int n, int col)
{
        wm(1);
        gfattr(col);
        gpts(p, n);
        gsx(9, 0, n, 0);
}

static void bar(int x0, int y0, int x1, int y1, int col)
{
        int p[4];

        wm(1);
        gfattr(col);
        p[0] = x0; p[1] = y1; p[2] = x1; p[3] = y0;
        gpts(p, 2);
        gsx(11, 1, 2, 0);
}

void s_clear() { gsx(3, 0, 0, 0); }

/* all the screen, n lines up. 0 = it cannot be done */
int s_scroll(int n)
{
        if (!hascopy) return 0;
        cpy(&mscr, &mscr, 0, n, scrw - 1, scrh - 1, -n);
        bar(0, scrh - n, scrw - 1, scrh - 1, 0);
        return 1;
}

/* n characters (blanks after the end of s), top left corner of the first cell.
 * att 1: black on white, or red if GSX cannot write without the paper */
void s_text(int x, int y, char *s, int n, int att)
{
        int p[2], c = 1;
        register int i, *q;

        if (n <= 0) return;
        if (att) {
                if (hasinv) {
                        c = 0;
                        bar(x, y, x + n * cw - 1, y + chh - 1, 1);
                } else c = 2;
        }
        wm(c ? 1 : 2);
        if (c != gtcol) { gsx1(22, gcolour[c]); gtcol = c; }
        for (i = n, q = gi; i--; ) *q++ = *s ? *s++ : ' ';
        p[0] = x; p[1] = y + base1;
        gpts(p, 1);
        gsx(8, 0, 1, n);
}

/* ---- "WAIT", over the menu, and something that turns: while the screen is drawn, or looked through,
 * if it takes more than a moment */
static int busy, busyn;
static long busyt;

void v_tick()
{
        static char b[] = "WAIT /", c[] = "/-\\|";
        long t;

        if (!busy) return;
        t = k_ticks();
        if (t - busyt < 10 && t >= busyt) return;
        busyt = t;
        b[5] = c[busyn++ & 3];
        s_text(scrw - 6 * cw, 0, b, 6, 0);
}

void v_busy(int on)
{
        if (on) {
                if (!busy++) { busyn = 0; busyt = k_ticks(); }
                if (textscr || plotting) busy = 0;
        } else if (busy && !--busy && busyn) s_text(scrw - 6 * cw, 0, "", 6, 0);
}

/* ---- the display list: words.
 * entity:   $8000 | 1 cut by the edge | 2 erased, address.l
 * polyline: line type << 10 | colour << 8 | points, x, y ...
 * area:     $2000 | colour << 8 | points, x, y ...
 * It is at the top of the free memory, just over it (atop), and it moves: if it is full and there is
 * plenty of memory it takes twice as much, and when the drawing needs it, it gives back what it does
 * not use, and at last everything (then the screen is drawn from the drawing: slower) */
static void dlmove(char *to)
{
        int *p = dl, *q = (int *) to;
        long k = dln;

        if (q < p) while (k--) *q++ = *p++;
        else for (p += k, q += k; k--; ) *--q = *--p;
        dl = (int *) to;
        atop = to;
}

static int dlgrow()
{
        if ((char *) dl != atop || !dlmax || atop - aend < dlmax * 4 + 60000L) return 0;
        dlmove(atop - dlmax * 2);
        dlmax += dlmax;
        return 1;
}

/* empty, as big as at the start, or what there is */
void v_dlnew()
{
        long n;

        if ((char *) dl != atop) return;        /* (dwg.c has something there) */
        atop += dlmax * 2;
        n = (atop - aend - 500L) / 2;
        dlmax = n < 1000 ? 0 : n > dl0max ? dl0max : n & ~1L;
        atop -= dlmax * 2;
        dl = (int *) atop;
        dln = 0;
        dlok = 0;
}

/* the drawing needs memory. 0 = there was none to give */
int v_dlfree()
{
        long k = dlok ? dlmax - dln : 0;

        if ((char *) dl != atop || !dlmax) return 0;
        if (k > 1000) {
                k = (k - 200) & ~1L;
                dlmax -= k;
                dlmove(atop + k * 2);
                return 1;
        }
        atop += dlmax * 2;
        dl = (int *) atop;
        dlmax = dln = 0;
        if (dlok) { dlok = 0; dlfull = 1; }
        return 1;
}

static void dlput(int tag, int *p, int n)
{
        int *q;

        if (!dlog || !dlok) return;
        if (dln + n + n + 1 > dlmax && !dlgrow()) { dlok = 0; dlfull = 1; return; }
        q = dl + dln;
        *q++ = tag;
        for (n += n; n > 0; n--) *q++ = *p++;
        dln = q - dl;
}

void v_flush()
{
        int n = vn;

        if (!n) return;
        vn = 0;
        if (plotting) { pl_poly(vbuf, n, blt); return; }
        dlput(blt << 10 | bcol << 8 | n, vbuf, n);
        gline(vbuf, n, bcol, blt);
}

static void attr(int col, int lt)
{
        if (fcol >= 0) { col = fcol; if (flt) lt = flt; }
        if (col != bcol || lt != blt) { v_flush(); bcol = col; blt = lt; }
}

static long dlfind(ENT *e)
{
        register int *p = dl, *q = dl + dln;
        int hi = (int) ((long) e >> 16), lo = (int) (long) e;

        while (p < q) {
                if (*p < 0) {
                        if (p[1] == hi && p[2] == lo && !(*p & 2)) return p - dl;
                        p += 3;
                } else p += ((*p & 255) << 1) + 1;
        }
        return -1;
}

/* the records are going to move (db_pack): the list has where they will be */
void v_remap()
{
        int *p = dl, *q = dl + dln;
        long e;

        if (!dlok) { dln = 0; return; }
        while (p < q) {
                if (*p < 0) {
                        e = *p & 2 ? 0L : (long) e_fwd((ENT *) ((long) p[1] << 16 | (ui) p[2]));
                        if (!e) *p |= 2;
                        p[1] = (int) (e >> 16); p[2] = (int) e;
                        p += 3;
                } else p += ((*p & 255) << 1) + 1;
        }
}

/* draws an entity of the list from p; col, lt: -1 its own. Returns the next */
static int *dlplay(int *p, int col, int lt)
{
        int *q = dl + dln, n, c, t;

        while (p < q && *p >= 0) {
                t = *p++;
                n = t & 255;
                c = col < 0 ? t >> 8 & 3 : col;
                if (t & 0x2000) gfill(p, n, c);
                else gline(p, n, c, lt < 0 ? t >> 10 & 7 : lt);
                p += n + n;
        }
        return p;
}

static void dlskip(int **pp)
{
        int *p = *pp, *q = dl + dln;

        while (p < q && *p >= 0) p += ((*p & 255) << 1) + 1;
        *pp = p;
}

/* ---- matrices */
static void xc_set(XC *x, double v)
{
        union { double d; ul w[2]; } u;

        u.d = v;
        if (v == 0.0) { x->m = 0; return; }
        x->m = 0x80000000UL | u.w[0] << 11 | u.w[1] >> 21;
        x->e = 2076 - (int) (u.w[0] >> 20 & 0x7FF);
        x->s = (u.w[0] & 0x80000000UL) ? -1 : 0;
}

static void vm_fix(VM *m)
{
        int i;
        double f, t;

        for (i = 0; i < 6; i++) xc_set(&m->x.c[i], fabs(m->c[i]) < 1e-12 ? 0.0 : m->c[i]);
        for (i = 0; i < 2; i++) {
                t = m->t[i] + 0.5;
                if (fabs(t) > 1e9) t = 1e9;
                f = floor(t);
                m->x.t[i + i] = (long) f;
                m->x.t[i + i + 1] = (long) ((t - f) * 1073741824.0) << 2;
        }
}

static void vm_view(VM *m, double sx, double sy)
{
        int i;

        for (i = 0; i < 3; i++) {
                m->c[i + i] = vax[i] * sx;
                m->c[i + i + 1] = -vay[i] * sy;
        }
}

/* the view has changed */
void v_set()
{
        if (vsc < 1e-9) vsc = 1e-9;
        if (vsc > 1e7) vsc = 1e7;
        vm_view(&vm0, vsc, vsc * ASP);
        vm0.t[0] = WCX - vcx * vsc;
        vm0.t[1] = WCY + vcy * vsc * ASP;
        vm_fix(&vm0);
}

/* it is seen from the direction x, y, z */
void v_dir(double x, double y, double z)
{
        double l = sqrt(x * x + y * y + z * z), h;

        if (l == 0.0) { z = l = 1.0; }
        x /= l; y /= l; z /= l;
        h = hyp(x, y);
        if (h < 1e-6) { x = y = 0.0; z = z < 0.0 ? -1.0 : 1.0; }
        vdir[0] = x; vdir[1] = y; vdir[2] = z;
        plan = h < 1e-6 && z > 0.0;
        if (h < 1e-6) { vax[0] = 1.0; vax[1] = 0.0; }
        else { vax[0] = -y / h; vax[1] = x / h; }
        vax[2] = 0.0;
        vay[0] = -z * vax[1];
        vay[1] = z * vax[0];
        vay[2] = x * vax[1] - y * vax[0];
}

/* identity: the segments in units of the drawing (geom.c) */
void v_ident(VM *m)
{
        bzero_((char *) m, (long) sizeof(VM));
        m->c[0] = m->c[3] = 1.0;
}

/* o: matrix outside. n = the one inside of the INSERT e, column i, row j */
void v_insert(VM *o, VM *n, ENT *e, int i, int j)
{
        double *d = D(e), *b = D(block[e->a].e);
        double co, si, x, y;
        int k;

        co = 1.0; si = 0.0;
        if (d[6] == 90.0) { co = 0.0; si = 1.0; }
        else if (d[6] == 180.0) co = -1.0;
        else if (d[6] == 270.0) { co = 0.0; si = -1.0; }
        else if (d[6] != 0.0) { co = cos(RAD(d[6])); si = sin(RAD(d[6])); }
        x = d[0]; y = d[1];
        if (i) { x += i * d[7] * co; y += i * d[7] * si; }
        if (j) { x -= j * d[8] * si; y += j * d[8] * co; }
        for (k = 0; k < 2; k++) {
                n->c[k] = (o->c[k] * co + o->c[k + 2] * si) * d[3];
                n->c[k + 2] = (o->c[k + 2] * co - o->c[k] * si) * d[4];
                n->c[k + 4] = o->c[k + 4] * d[5];
                n->t[k] = o->t[k] + o->c[k] * x + o->c[k + 2] * y + o->c[k + 4] * d[2]
                        - n->c[k] * b[0] - n->c[k + 2] * b[1] - n->c[k + 4] * b[2];
        }
}

void v_wpt(double *p, long *out) { xf_pt(p, &vm0.x, out); }

/* pixel -> point of the plane z = 0 */
void v_unproj(int px, int py, double *p)
{
        double a = vcx + (px - WCX) / vsc, b = vcy - (py - WCY) / (vsc * ASP), det;

        p[2] = 0.0;
        det = vax[0] * vay[1] - vax[1] * vay[0];
        if (plan || fabs(det) < 0.02) { p[0] = a; p[1] = b; return; }
        p[0] = (a * vay[1] - b * vax[1]) / det;
        p[1] = (b * vax[0] - a * vay[0]) / det;
}

/* ---- areas: clip the polygon p (n points, longs) and fill it */
static long fa[MAXFP * 2 + 20], fb[MAXFP * 2 + 20];

static long cross_(long a0, long b0, long a1, long b1, long e)
{
        long db = b1 - b0;

        if (a0 > -20000 && a0 < 20000 && a1 > -20000 && a1 < 20000
            && b0 > -20000 && b0 < 20000 && b1 > -20000 && b1 < 20000)
                return a0 + (a1 - a0) * (e - b0) / db;
        return a0 + (long) ((double) (a1 - a0) * (double) (e - b0) / (double) db);
}

void v_fillpoly(long *p, int n, int col)
{
        long *s, *d, *o, *q, *t, edge;
        int side, k, m, ax, in0, in1, ip[MAXFP * 2 + 20];

        if (n > MAXFP) n = MAXFP;
        if (fcol >= 0) col = fcol;
        if (vmode != VM_DRAW) {
                for (k = 0; k < n; k++) v_seg(p + k + k, p + (k + 1 == n ? 0 : k + k + 2));
                return;
        }
        v_flush();
        bcopy_((char *) fa, (char *) p, n * 8L);
        s = fa; d = fb;
        for (side = 0; side < 4 && n; side++) {
                ax = side & 1;                  /* x, y, x, y */
                edge = side < 2 ? vwin[ax] : vwin[ax + 2];
                m = 0;
                o = d;
                for (k = 0; k < n; k++) {
                        q = s + k + k;
                        t = s + (k + 1 == n ? 0 : k + k + 2);
                        in0 = side < 2 ? q[ax] >= edge : q[ax] <= edge;
                        in1 = side < 2 ? t[ax] >= edge : t[ax] <= edge;
                        if (m > MAXFP + 6) break;
                        if (in0) { *o++ = q[0]; *o++ = q[1]; m++; }
                        else vclip = 1;
                        if (in0 != in1) {
                                o[ax] = edge;
                                o[1 - ax] = cross_(q[1 - ax], q[ax], t[1 - ax], t[ax], edge);
                                o += 2;
                                m++;
                        }
                }
                n = m;
                o = s; s = d; d = o;
        }
        if (n < 2) return;
        for (k = 0; k < n + n; k++) ip[k] = (int) s[k];
        if (plotting) { pl_fill(ip, n); return; }
        dlput(0x2000 | col << 8 | n, ip, n);
        gfill(ip, n, col);
}

/* ---- entities. The matrix, and what BYBLOCK and layer 0 mean now */
static VM *cm;
static int plev, pcol, plt, depth;

static void seg3(double *a, double *b)
{
        long p[2], q[2];

        if (xf_pt(a, &cm->x, p) | xf_pt(b, &cm->x, q)) { vbad = 1; return; }
        v_seg(p, q);
}

static void loop4(double *d, int hid)
{
        long p[8];
        int bad = 0, k;

        for (k = 0; k < 4; k++, d += 3) bad |= xf_pt(d, &cm->x, p + k + k);
        if (bad) { vbad = 1; return; }
        for (k = 0; k < 4; k++)
                if (!(hid & 1 << k)) v_seg(p + k + k, p + (k == 3 ? 0 : k + k + 2));
}

/* arc of radius r round c, from a0, a1 degrees more: an ellipse in pixels,
 * c + u cos + v sin */
static void arc3(double *c, double r, double a0, double da)
{
        double u0, u1, w0, w1, m;
        long o[2], p[2], q[2], lu0, lu1, lw0, lw1;
        ui a;
        ul st, acc;
        int n, k, co, si, big;

        if (xf_pt(c, &cm->x, o)) { vbad = 1; return; }
        u0 = cm->c[0] * r; u1 = cm->c[1] * r;
        w0 = cm->c[2] * r; w1 = cm->c[3] * r;
        m = dmax(dmax(fabs(u0), fabs(u1)), dmax(fabs(w0), fabs(w1)));
        n = m < 3.0 ? 8 : m < 8.0 ? 16 : m < 25.0 ? 24 : m < 70.0 ? 40 : m < 200.0 ? 64 : m < 800.0 ? 120 : 240;
        if (da < 0.0) { a0 += da; da = -da; }
        n = (int) (n * da / 360.0) + 1;
        if (n < 2) n = 2;
        big = m > 8000.0;
        if (!big) {
                lu0 = (long) (u0 * 16.0); lu1 = (long) (u1 * 16.0);
                lw0 = (long) (w0 * 16.0); lw1 = (long) (w1 * 16.0);
        }
        acc = (ul) (norm(a0) * 11930464.7) + 32768;     /* 32 bits = a turn */
        st = (ul) (da * 11930464.7 / n);
        if (da >= 360.0) st = 0xFFFFFFFFUL / n + 1;
        for (k = 0; k <= n; k++, acc += st) {
                a = (ui) (acc >> 16);
                co = isin(a + 16384);
                si = isin(a);
                if (!big) {
                        q[0] = o[0] + ((((lu0 * co) >> 2) + ((lw0 * si) >> 2) + 32768) >> 16);
                        q[1] = o[1] + ((((lu1 * co) >> 2) + ((lw1 * si) >> 2) + 32768) >> 16);
                } else {
                        double dc = co / 16384.0, ds = si / 16384.0;
                        u0 = cm->c[0] * r * dc + cm->c[2] * r * ds;
                        u1 = cm->c[1] * r * dc + cm->c[3] * r * ds;
                        if (fabs(u0) > 5e8 || fabs(u1) > 5e8) { vbad = 1; return; }
                        q[0] = o[0] + (long) u0;
                        q[1] = o[1] + (long) u1;
                }
                if (k) v_seg(p, q);
                p[0] = q[0]; p[1] = q[1];
        }
}

/* one segment of a polyline with width, as an area */
static void wide(double *a, double *b, double w0, double w1, int col)
{
        double l = hyp(b[0] - a[0], b[1] - a[1]), nx, ny, q[3];
        long p[8];
        int k, bad = 0;

        if (l == 0.0) return;
        nx = -(b[1] - a[1]) / (l + l);
        ny = (b[0] - a[0]) / (l + l);
        for (k = 0; k < 4; k++) {
                double *o = k == 0 || k == 3 ? a : b, w = k == 0 || k == 3 ? w0 : w1;
                if (k > 1) w = -w;
                q[0] = o[0] + nx * w; q[1] = o[1] + ny * w; q[2] = o[2];
                bad |= xf_pt(q, &cm->x, p + k + k);
        }
        if (bad) { vbad = 1; return; }
        if (fill && plan) v_fillpoly(p, 4, bcol);
        else for (k = 0; k < 4; k++) v_seg(p + k + k, p + (k == 3 ? 0 : k + k + 2));
}

static void pline(ENT *e)
{
        VERT *v = V(e), *w;
        int n = e->a, k, j, m, i;
        PRIM p;

        if (e->b & 16) {                        /* mesh of c x d2 */
                for (i = 0; i < e->c; i++) for (j = 0; j < e->d2; j++) {
                        k = i * e->d2 + j;
                        if (k >= n) return;
                        if (j + 1 < e->d2 && k + 1 < n) seg3(&v[k].x, &v[k + 1].x);
                        else if (e->b & 32) seg3(&v[k].x, &v[i * e->d2].x);
                        if (i + 1 < e->c && k + e->d2 < n) seg3(&v[k].x, &v[k + e->d2].x);
                        else if (e->b & 1) seg3(&v[k].x, &v[j].x);
                }
                return;
        }
        m = e->b & 1 ? n : n - 1;
        for (k = 0; k < m; k++, v++) {
                w = k + 1 == n ? V(e) : v + 1;
                if (v->bu == 0.0) {
                        if (v->w0 != 0.0 || v->w1 != 0.0) wide(&v->x, &w->x, (double) v->w0, (double) v->w1, 0);
                        else seg3(&v->x, &w->x);
                        continue;
                }
                bulge2arc(v->x, v->y, w->x, w->y, v->bu, &p);
                if (v->w0 != 0.0 || v->w1 != 0.0) {
                        double a[3], b[3], t, s, dw;
                        j = (int) (p.a1 / 10.0) + 2;
                        if (j < 0) j = -j;
                        dw = ((double) v->w1 - (double) v->w0) / j;
                        a[0] = v->x; a[1] = v->y; a[2] = b[2] = v->z;
                        for (i = 1; i <= j; i++) {
                                t = RAD(v->bu < 0.0 ? p.a0 + p.a1 - p.a1 * i / j : p.a0 + p.a1 * i / j);
                                s = v->w0 + dw * i;
                                b[0] = p.cx + p.r * cos(t); b[1] = p.cy + p.r * sin(t);
                                wide(a, b, s - dw, s, 0);
                                a[0] = b[0]; a[1] = b[1];
                        }
                } else {
                        double c[3];
                        c[0] = p.cx; c[1] = p.cy; c[2] = v->z;
                        arc3(c, p.r, p.a0, p.a1);
                }
        }
}

/* ---- text: SHX fonts */
typedef struct { char *p; char name[14]; int above; int off[130]; } FONT;
#define MAXFONT 6
static FONT font[MAXFONT];
static int nfont;

static int le(uc *p) { return p[0] | p[1] << 8; }

/* loads the font of a style: 0 = there is no such file (the first one is used) */
int v_loadshx(STYLE *s)
{
        char n[20], *p, *base;
        uc *t;
        int i, h, cnt, c;
        long len, o;
        FONT *f;

        s->shx = (char *) font;
        for (i = 0; i < nfont; i++) if (!scmpi(font[i].name, s->font)) { s->shx = (char *) &font[i]; return 1; }
        if (nfont == MAXFONT) return 0;
        scpy(n, s->font, 9);
        h = f_open(addext(n, ".SHX"));
        if (!h) {                               /* the ones of other releases */
                if (scmp(s->font, "COMPLEX") && nfont) {
                        if (!sncmpi(n, "ROMANC", 6) || !sncmpi(n, "ROMANT", 6) || !sncmpi(n, "ROMAND", 6)
                            || !sncmpi(n, "TRIPLEX", 7) || !sncmpi(n, "TIMES", 5)) {
                                STYLE t2;
                                t2 = *s;
                                scpy(t2.font, "COMPLEX", 14);
                                v_loadshx(&t2);
                                s->shx = t2.shx;
                        }
                }
                return 0;
        }
        for (len = 0; (c = f_getc()) >= 0; len++) {     /* over the free memory */
                if (aend + len + len + 16 > atop && !v_dlfree()) { f_close_r(); return 0; }
                aend[len] = c;
        }
        f_close_r();
        if (len < 40 || sncmpi(aend, "AUTOCAD-86 SHAPES", 17)) return 0;
        len = (len + 3) & ~3L;
        dlmove(atop - len);                     /* (under the list) */
        base = atop + dlmax * 2;
        for (o = len; (o -= 4) >= 0; ) *(long *) (base + o) = *(long *) (aend + o);
        f = &font[nfont++];
        bzero_((char *) f, (long) sizeof(FONT));
        scpy(f->name, s->font, 14);
        for (p = base; *p != 26; p++) ;
        t = (uc *) p + 1;
        cnt = le(t + 4);
        t += 6;
        o = (char *) t + cnt * 4L - base;
        f->p = base;
        for (i = 0; i < cnt; i++, t += 4) {
                c = le(t);
                if (c < 130 && c >= 0) f->off[c] = (int) o;
                o += le(t + 2);
        }
        p = f->p + f->off[0];
        while (*p++) ;
        f->above = f->off[0] ? (uc) *p : 0;
        if (f->above < 1) f->above = 21;
        s->shx = (char *) f;
        return 1;
}

/* pen: 1/8 of unit. px = o + (x ux + y vx) >> tsh */
static long tux, tuy, tvx, tvy, to0, to1;
static int tsh, tx, ty, tpen, tnum, tden, tdraw;
static long tlast[2];
static int octx[16] = { 2, 2, 2, 1, 0, -1, -2, -2, -2, -2, -2, -1, 0, 1, 2, 2 };

static void tmove(int dx, int dy)
{
        long p[2];

        tx += dx * 8 * tnum / tden;
        ty += dy * 8 * tnum / tden;
        if (!tdraw) return;
        p[0] = to0 + ((tx * tux + ty * tvx) >> tsh);
        p[1] = to1 + ((tx * tuy + ty * tvy) >> tsh);
        if (tpen) v_seg(tlast, p);
        tlast[0] = p[0]; tlast[1] = p[1];
}

static void shape(FONT *f, int c, int lev)
{
        uc *p;
        int stx[4], sty_[4], sp = 0, b, n, a, dx, dy, k, s;
        static int skip;

        if (c < 0 || c > 129 || !f->off[c]) {
                if (c == ' ' || !f->off['?']) { tx += 128; return; }
                c = '?';
        }
        p = (uc *) f->p + f->off[c];
        while (*p++) ;
        skip = 0;
        while ((b = *p++) != 0) {
                if (skip) {                     /* code 14: only for vertical text */
                        skip = 0;
                        switch (b) {
                        case 3: case 4: case 7: case 10: p++; if (b == 10) p++; continue;
                        case 8: p += 2; continue;
                        case 12: p += 3; continue;
                        case 11: p += 5; continue;
                        case 9: while (p[0] || p[1]) p += 2; p += 2; continue;
                        case 13: while (p[0] || p[1]) p += 3; p += 2; continue;
                        default: continue;
                        }
                }
                switch (b) {
                case 1: tpen = 1; break;
                case 2: tpen = 0; break;
                case 3: tden *= *p++; break;
                case 4: tnum *= *p++; break;
                case 5: if (sp < 4) { stx[sp] = tx; sty_[sp++] = ty; } break;
                case 6:
                        if (sp) {
                                k = tpen; tpen = 0;
                                tx = stx[--sp]; ty = sty_[sp];
                                tmove(0, 0);
                                tpen = k;
                        }
                        break;
                case 7: if (lev < 3) shape(f, *p, lev + 1); p++; break;
                case 8:
                        dx = (signed char) p[0]; dy = (signed char) p[1];
                        p += 2;
                        tmove(dx, dy);
                        break;
                case 9:
                        while (p[0] || p[1]) {
                                tmove((signed char) p[0], (signed char) p[1]);
                                p += 2;
                        }
                        p += 2;
                        break;
                case 10: case 11:               /* octants: radius, sign start number */
                        if (b == 11) p += 3;    /* (the offsets are not used) */
                        n = *p++;
                        a = (signed char) *p++;
                        s = a < 0 ? -1 : 1;
                        a = a < 0 ? -a : a;
                        k = a & 7;
                        if (!k) k = 8;
                        a = (a >> 4) * 2;
                        for (k += k; k > 0; k--) {      /* steps of 22.5 degrees */
                                ui a0 = a * 4096, a1 = (a + s) * 4096;
                                dx = (int) (((long) n * (isin(a1 + 16384) - isin(a0 + 16384))) >> 11);
                                dy = (int) (((long) n * (isin(a1) - isin(a0))) >> 11);
                                dx = dx * tnum / tden; dy = dy * tnum / tden;
                                tx += dx; ty += dy;
                                tmove(0, 0);
                                a += s;
                        }
                        break;
                case 12:                        /* arc with bulge: as its chord */
                        tmove((signed char) p[0], (signed char) p[1]);
                        p += 3;
                        break;
                case 13:
                        while (p[0] || p[1]) {
                                tmove((signed char) p[0], (signed char) p[1]);
                                p += 3;
                        }
                        p += 2;
                        break;
                case 14: skip = 1; break;
                default:
                        if (b > 15) {           /* length, direction in 16ths */
                                n = b >> 4;
                                k = b & 15;
                                tx += n * 4 * octx[k] * tnum / tden;
                                ty += n * 4 * octx[(k + 12) & 15] * tnum / tden;
                                tmove(0, 0);
                        }
                }
        }
}

static void tstr(ENT *e, FONT *f)
{
        uc *s = (uc *) txtof(e);
        int c;

        tx = ty = tpen = 0;
        while ((c = *s++) != 0) {
                if (c == '%' && *s == '%') {
                        c = s[1] | 32;
                        if (c == 'd') c = 127;
                        else if (c == 'p') c = 128;
                        else if (c == 'c') c = 129;
                        else if (c == 'u' || c == 'o') c = 0;
                        else if (s[1] == '%') c = '%';
                        else { s++; continue; }
                        s += 2;
                        if (!c) continue;
                }
                tnum = tden = 1;
                tpen = 0;
                if (tdraw) tmove(0, 0);
                shape(f, c, 0);
        }
}

/* length of a text along its line */
double v_textw(ENT *e)
{
        STYLE *s = &style[e->sty];
        FONT *f;

        if (!s->shx) v_loadshx(s);
        f = (FONT *) s->shx;
        if (!f->p) return 0.0;
        tdraw = 0;
        tstr(e, f);
        return tx * D(e)[3] * D(e)[5] / (8.0 * f->above);
}

/* the start of a text that is not to the left, from its other point */
void t_just(ENT *e)
{
        double *d = D(e), w, co, si, dy;
        int ju = e->a;

        if (!ju && !e->b) return;
        if (ju == 3 || ju == 5) return;         /* aligned, fit: the start is good */
        w = v_textw(e);
        co = cos(RAD(d[4])); si = sin(RAD(d[4]));
        w = ju == 1 || ju == 4 ? w / 2.0 : ju == 2 ? w : 0.0;
        dy = ju == 4 || e->b == 2 ? d[3] / 2.0 : e->b == 3 ? d[3] : 0.0;
        d[0] = d[7] - w * co + dy * si;
        d[1] = d[8] - w * si - dy * co;
}

static void text(ENT *e)
{
        double *d = D(e), k, co, si, tn, x, y, u[4], m;
        long o[2], q[2];
        STYLE *s = &style[e->sty];
        FONT *f;
        int i;

        if (!s->shx) v_loadshx(s);
        f = (FONT *) s->shx;
        if (!f->p || xf_pt(d, &cm->x, o)) return;
        co = 1.0; si = 0.0;
        if (d[4] != 0.0) { co = cos(RAD(d[4])); si = sin(RAD(d[4])); }
        tn = d[6] != 0.0 ? tan(RAD(d[6])) : 0.0;
        k = d[3] / f->above;
        x = co * k * d[5]; y = si * k * d[5];
        u[0] = cm->c[0] * x + cm->c[2] * y; u[1] = cm->c[1] * x + cm->c[3] * y;
        x = (co * tn - si) * k; y = (co + si * tn) * k;
        u[2] = cm->c[0] * x + cm->c[2] * y; u[3] = cm->c[1] * x + cm->c[3] * y;
        for (m = 0.0, i = 0; i < 4; i++) m = dmax(m, fabs(u[i]));
        if (vmode != VM_EXT && (qtext || m * f->above < 3.0)) {
                m = slen(txtof(e)) * 16.0;      /* too small: a line */
                if (m * dmax(fabs(u[0]), fabs(u[1])) > 1e8) return;
                q[0] = o[0] + (long) (u[0] * m); q[1] = o[1] + (long) (u[1] * m);
                v_seg(o, q);
                return;
        }
        for (tsh = 13; tsh > 1 && m > 58.0; tsh -= 3) m /= 8.0;
        k = (double) (1L << tsh) / 8.0;
        tux = (long) (u[0] * k); tuy = (long) (u[1] * k);
        tvx = (long) (u[2] * k); tvy = (long) (u[3] * k);
        to0 = o[0]; to1 = o[1];
        tdraw = 1;
        tstr(e, f);
}

static int qcols[8] = { 1, 2, 1, 3, 3, 3, 2, 1 };       /* red yellow green cyan blue magenta */
int aci2ql(int c)
{
        if (c < 8) return qcols[c];
        if (c < 10 || c > 249) return 1;
        c = c / 10;                             /* hue, 1 = red, in 24 steps */
        return c < 4 || c > 21 ? 2 : c < 6 ? 1 : 3;
}

static ui vcount;
void v_ent(ENT *e)
{
        LAYER *l;
        int lay, col, lt, s0, s1, s2, i, j, k;
        VM *o, n;
        double *d = D(e);
        ENT *in, *end;

        v_tick();
        if (e->type == T_ATTDEF && depth) {     /* in a block only the constant ones are seen */
                if (!(e->c & AF_CON) || !attmode || (e->c & AF_INV && attmode < 2)) return;
        } else if (e->type == T_ATTRIB && (!attmode || (e->c & AF_INV && attmode < 2))) return;
        lay = e->lay || plev < 0 ? e->lay : plev;
        l = &layer[lay];
        if ((l->off && e->type != T_INSERT && e->type != T_DIM) || l->frz) return;
        col = e->col == 0 ? l->col : e->col == 255 ? pcol : e->col;
        lt = e->lt == 0 ? l->lt : e->lt == 255 ? plt : e->lt;
        if (e->type == T_INSERT) {
                in = block[e->a].e;
                if (!in || depth > 8) return;
                if (!(++vcount & 7) && u_key()) return;
                s0 = plev; s1 = pcol; s2 = plt; o = cm;
                end = NEXT(in);
                for (i = 0; i < (e->b > 1 ? e->b : 1); i++) for (j = 0; j < (e->c > 1 ? e->c : 1); j++) {
                        plev = lay; pcol = col; plt = lt;
                        v_insert(o, &n, e, i, j);
                        vm_fix(&n);
                        cm = &n;
                        depth++;
                        for (in = (ENT *) (D(block[e->a].e) + 3); in < end; in = NEXT(in)) {
                                if (cancelled) break;
                                if (in->type) v_ent(in);
                        }
                        depth--;
                        if (ATT0(e) >= NEXT(e)) continue;       /* its attributes: where the block is */
                        n = *o;
                        if (i || j) {
                                double co = cos(RAD(d[6])), si = sin(RAD(d[6])), x, y;
                                x = i * d[7] * co - j * d[8] * si; y = i * d[7] * si + j * d[8] * co;
                                for (k = 0; k < 2; k++) n.t[k] += o->c[k] * x + o->c[k + 2] * y;
                                vm_fix(&n);
                        }
                        for (in = ATT0(e); in < NEXT(e); in = NEXT(in)) v_ent(in);
                }
                cm = o; plev = s0; pcol = s1; plt = s2;
                return;
        }
        if (e->type == T_DIM) {
                s0 = plev; s1 = pcol; s2 = plt;
                plev = lay; pcol = col; plt = lt;
                depth++;
                for (in = DIM0(e); in < NEXT(e) && !cancelled; in = NEXT(in)) v_ent(in);
                depth--;
                plev = s0; pcol = s1; plt = s2;
                return;
        }
        if (e->type == T_TEXT || e->type >= T_ATTDEF) lt = 1;          /* always continuous */
        if (plotting) {                         /* only the ones of this pen */
                k = pl_pen(col);
                plmask |= 1 << k;
                if (k != plpen) return;
        }
        attr(aci2ql(col), ltype[lt ? lt - 1 : 0].gsx);
        switch (e->type) {
        case T_POINT: {
                long p[2], a[2], b[2];
                if (xf_pt(d, &cm->x, p)) break;
                for (k = 0; k < 2; k++) {
                        a[0] = b[0] = p[0]; a[1] = b[1] = p[1];
                        a[k]--; b[k]++;
                        v_seg(a, b);
                }
                break;
        }
        case T_LINE: seg3(d, d + 3); break;
        case T_CIRCLE: arc3(d, d[3], 0.0, 360.0); break;
        case T_ARC: arc3(d, d[3], d[4], d[5] > d[4] ? d[5] - d[4] : d[5] - d[4] + 360.0); break;
        case T_TEXT: case T_ATTDEF: case T_ATTRIB: text(e); break;
        case T_FACE: loop4(d, e->a); break;
        case T_SOLID: {
                long p[8];
                static int ord[4] = { 0, 1, 3, 2 };
                for (k = i = 0; k < 4; k++) i |= xf_pt(d + ord[k] * 3, &cm->x, p + k + k);
                if (i) { vbad = 1; break; }
                if (fill && plan) v_fillpoly(p, 4, bcol);
                else for (k = 0; k < 4; k++) v_seg(p + k + k, p + (k == 3 ? 0 : k + k + 2));
                break;
        }
        case T_PLINE: pline(e); break;
        case T_HATCH: h_draw(e, cm, bcol); break;
        }
}

static void top(ENT *e)
{
        cm = &vm0;
        plev = -1; pcol = 7; plt = 1; depth = 0;
        v_ent(e);
}

/* for plot.c: with the matrix and the window that it has put */
void v_fix0() { vm_fix(&vm0); }
void v_top(ENT *e) { top(e); v_flush(); }

static void drawwin()
{
        vwin[0] = WX0; vwin[1] = WY0; vwin[2] = WX1; vwin[3] = WY1;
        vmode = VM_DRAW;
}

/* draws it, and it goes to the list */
void v_log(ENT *e)
{
        long at = dln;

        if (dlok) {
                if (dln + 3 > dlmax && !dlgrow()) { dlok = 0; dlfull = 1; }
                else {
                        dl[dln] = (int) 0x8000;
                        dl[dln + 1] = (int) ((long) e >> 16);
                        dl[dln + 2] = (int) (long) e;
                        dln += 3;
                }
        }
        drawwin();
        vclip = 0;
        dlog = 1;
        top(e);
        v_flush();
        dlog = 0;
        if (dlok) {
                if (vclip) dl[at] |= 1;
        }
}

/* out of the screen: in black */
void v_kill(ENT *e)
{
        long k = dlok ? dlfind(e) : -1;

        if (dlok) {
                if (k < 0) return;
                dlplay(dl + k + 3, 0, 1);
                dl[k] |= 2;
                return;
        }
        drawwin();
        fcol = 0; flt = 1;
        top(e);
        v_flush();
        fcol = -1;
}

/* what is selected is shown with dots */
void v_hilite(ENT *e, int on)
{
        long k = dlok ? dlfind(e) : -1;

        if (dlok) {
                if (k >= 0) dlplay(dl + k + 3, -1, on ? 3 : -1);
                return;
        }
        if (on) return;
        drawwin();
        top(e);
        v_flush();
}

/* for a moment, not in the list */
void v_temp(ENT *e, int black)
{
        drawwin();
        if (black) { fcol = 0; flt = 1; }
        top(e);
        v_flush();
        fcol = -1;
}

void v_frame()
{
        int p[4];

        s_clear();
        p[0] = 0; p[2] = scrw - 1;
        p[1] = p[3] = WY0 - 1; gline(p, 2, 1, 1);
        p[1] = p[3] = WY1 + 1; gline(p, 2, 1, 1);
        p[0] = p[2] = WX1 + 1; p[1] = WY0; gline(p, 2, 1, 1);
}

void v_grid()
{
        double x, y, x0, y0, gx = gridsp[0], gy = gridsp[1], a[3], b[3];
        long p[2];
        int n = 0, k, gr[200];

        if (!grid || !plan) return;
        if (gx == 0.0) gx = snapsp[0];
        if (gy == 0.0) gy = snapsp[1];
        if (gx <= 0.0 || gy <= 0.0) return;
        if (gx * vsc < 5.0 || gy * vsc * ASP < 4.0) { pr("\nGrid too dense to display"); return; }
        v_unproj(WX0, WY1, a);
        v_unproj(WX1, WY0, b);
        for (k = 0; k < 2; k++) { a[k] = dmax(a[k], lim[k]); b[k] = dmin(b[k], lim[k + 2]); }
        x0 = floor(a[0] / gx + 0.999) * gx;
        y0 = floor(a[1] / gy + 0.999) * gy;
        gsx1(20, gcolour[1]);
        wm(1);
        a[2] = 0.0;
        for (y = y0; y <= b[1] + gy * 0.01; y += gy) for (x = x0; x <= b[0] + gx * 0.01; x += gx) {
                a[0] = x; a[1] = y;
                if (xf_pt(a, &vm0.x, p) || p[0] < WX0 || p[0] > WX1 || p[1] < WY0 || p[1] > WY1) continue;
                gr[n + n] = (int) p[0];
                gr[n + n + 1] = (int) p[1];
                if (++n == 100) { gpts(gr, n); gsx(7, 0, n, 0); n = 0; }
        }
        if (n) { gpts(gr, n); gsx(7, 0, n, 0); }
}

void v_regen()
{
        ENT *e;

        v_set();
        v_busy(1);
        bar(WX0, WY0, WX1, WY1, 0);
        dln = 0;
        if (dlmax < dl0max) v_dlnew();
        dlok = 1;
        dlfull = 0;
        v_grid();
        EACH(e) {
                v_log(e);
                if (!(++vcount & 7)) u_key();
                if (cancelled) { dlok = 0; break; }
        }
        v_busy(0);
}

void v_redraw()
{
        int *p, t;

        if (!dlok) { v_regen(); return; }
        v_busy(1);
        bar(WX0, WY0, WX1, WY1, 0);
        v_grid();
        for (p = dl; p < dl + dln; ) {
                t = *p;
                p += 3;
                if (t & 2) dlskip(&p);
                else p = dlplay(p, -1, -1);
                v_tick();
        }
        v_busy(0);
}

/* extents in the plane of the view: x0 y0 x1 y1. 0 = nothing */
int v_ext(double *box)
{
        static double sc[4] = { 4096.0, 64.0, 1.0, 0.015625 };
        VM sv;
        ENT *e;
        int k, any = 0;

        v_busy(1);
        sv = vm0;
        for (k = 0; k < 4; k++) {
                vext[0] = vext[1] = 0x7FFFFFFFL;
                vext[2] = vext[3] = 0x80000001L;
                vm_view(&vm0, sc[k], -sc[k]);
                vm0.t[0] = vm0.t[1] = 0.0;
                vm_fix(&vm0);
                vmode = VM_EXT;
                vbad = 0;
                EACH(e) {
                        top(e);
                        if (vbad || cancelled) break;
                }
                if (!vbad) break;
        }
        vmode = VM_DRAW;
        vm0 = sv;
        v_busy(0);
        if (cancelled) return 0;
        if (vext[2] >= vext[0]) {
                any = 1;
                if (k > 3) k = 3;
                box[0] = vext[0] / sc[k]; box[1] = vext[1] / sc[k];
                box[2] = vext[2] / sc[k]; box[3] = vext[3] / sc[k];
        }
        return any;
}

/* entities in the window x0 y0 x1 y1 (pixels). VM_HIT: that touch it, VM_WIN: inside
 * and all of them on the screen */
int v_pick(int x0, int y0, int x1, int y1, int mode, ENT **out, int max)
{
        int *p, *q, t, n = 0, k, any;
        long a[2], b[2];
        ENT *e;

        v_flush();
        if (!dlok && !dlfull) v_regen();
        vwin[0] = x0 < x1 ? x0 : x1; vwin[2] = x0 < x1 ? x1 : x0;
        vwin[1] = y0 < y1 ? y0 : y1; vwin[3] = y0 < y1 ? y1 : y0;
        vmode = mode;
        if (!dlok) {
                v_busy(1);
                EACH(e) {
                        vhit = 0;
                        top(e);
                        if (mode == VM_HIT ? vhit : !vhit) if (n < max) out[n++] = e;
                }
                v_busy(0);
                vmode = VM_DRAW;
                return n;
        }
        for (p = dl, q = dl + dln; p < q; ) {
                t = *p;
                e = (ENT *) ((long) p[1] << 16 | (ui) p[2]);
                p += 3;
                if (t & 2 || (mode == VM_WIN && t & 1)) { dlskip(&p); continue; }
                vhit = any = 0;
                while (p < q && *p >= 0) {
                        any = 1;
                        k = *p & 255;
                        p++;
                        if (vhit) { p += k + k; continue; }
                        a[0] = p[0]; a[1] = p[1];
                        while (--k > 0) {
                                p += 2;
                                b[0] = p[0]; b[1] = p[1];
                                v_seg(a, b);
                                a[0] = b[0]; a[1] = b[1];
                        }
                        p += 2;
                }
                if (any && (mode == VM_HIT ? vhit : !vhit) && n < max) out[n++] = e;
        }
        vmode = VM_DRAW;
        return n;
}

/* from lo, with 640K or less, to hi: one more for each d bytes that are free over that */
int maxsel, maxpick, maxpb, maxpv, maxos, maxblk, maxlay, maxsty, maxview;
static int vlim(long d, int lo, int hi)
{
        long n = memtop - memlo - 230000L;

        n = n > 0 ? lo + n / d : lo;
        return n > hi ? hi : (int) n;
}

/* room for n things of size s, with zeros */
static char *vroom(int n, int s)
{
        char *p = arena;
        long l = ((long) n * s + 3) & ~3L;

        bzero_(p, l);
        arena += l;
        return p;
}

/* the memory: the tables, about a twentieth, and all the rest for the drawing, with
 * a fifth of it for the list (40000 at most) while it does not need it */
void v_init()
{
        long n = (memtop - memlo - 66000L) / 5;

        if (n > 40000L) n = 40000L;
        n &= ~3L;
        dl0max = n / 2;
        arena = memlo;
        if ((n = savesize()) != 0) { mmem.addr = (long) arena; arena += n; }
        maxsel = vlim(500L, 1400, 30000); 
        maxpb = vlim(4500L, 400, 8000); maxpv = (int) ((long) maxpb * sizeof(PRIM) / sizeof(VERT)) - 1;
        maxos = vlim(25000L, 160, 2000);
        maxblk = vlim(6000L, 120, 4000); maxlay = vlim(5000L, 64, 250);
        maxsty = vlim(20000L, 8, 64); maxview = vlim(20000L, 12, 100);
        sel = (ENT **) vroom(maxsel, 4);
        pbuf = (PRIM *) vroom(maxpb, sizeof(PRIM)); ospb = (PRIM *) vroom(maxos, sizeof(PRIM));
        pickv = (ENT **) pbuf;                  /* (what is selected comes before its segments) */
        maxpick = maxpb > 1700 ? 30000 : (int) (maxpb * (long) sizeof(PRIM) / 4);
        block = (BLOCK *) vroom(maxblk, sizeof(BLOCK)); layer = (LAYER *) vroom(maxlay, sizeof(LAYER));
        style = (STYLE *) vroom(maxsty, sizeof(STYLE)); view = (VIEW *) vroom(maxview, sizeof(VIEW));
        wmb = (uc *) vroom(maxblk, 1); wml = (uc *) vroom(maxlay, 1); wms = (uc *) vroom(maxsty, 1);
        dwbm = (int *) vroom(maxblk, 4);
        aend = arena;
        atop = (char *) ((long) memtop & ~3L);
        dl = (int *) atop;
        dlmax = 0;
        v_dlnew();
        v_dir(0.0, 0.0, 1.0);
        vsc = 20.0;
}

/* with the one of the list, that is given when it is needed */
long freemem() { return atop - aend + ((char *) dl == atop ? dlmax * 2 : 0L); }

int v_fontok() { return nfont > 0; }
