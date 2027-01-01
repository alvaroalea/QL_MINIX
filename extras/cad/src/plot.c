/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * plot.c - PLOT: the drawing as HPGL, to LST: or to a file
 *
 * The entities go the same way as to the screen (view.c), with a matrix in units of
 * the plotter (1/40 mm, y upwards) and the paper as the window: v_flush and
 * v_fillpoly come here when "plotting" is on. Only IN, SP, PU, PD and LT are
 * used, that any plotter has: the areas are filled with lines, as wide as the pen.
 * There is a pass for each pen, so that they are changed only once. */
#include "cad.h"

#define UMM 40.0                /* units of the plotter in a mm */
#define MAXMM 800.0             /* (int coordinates) */

int plotting, plpen, plmask;    /* plpen 0: only to see which pens there are */
static int pltolst, plerr, pllt, plx, ply, pldown;
static long plvec;

/* what is asked is kept for the next time */
static int plfile, plmm = 1, plrot, plnpen = 8, plfit = 1;
static double plorg[2], plsize[2] = { 270.0, 190.0 }, plwid = 0.25, plnum = 1.0, plden = 1.0;

typedef struct { char *n; double w, h; } PAPER;
static PAPER papers[] = { { "A4", 270.0, 190.0 }, { "A3", 400.0, 270.0 },
        { "A", 254.0, 190.5 }, { "B", 406.4, 254.0 }, { 0, 0.0, 0.0 } };

long labs_(long v) { return v < 0 ? -v : v; }

/* a colour of AutoCAD -> its pen */
int pl_pen(int col) { return col < 1 ? 1 : (col - 1) % plnpen + 1; }

static void pl_c(int c)
{
        int n;

        if (plerr) return;
        if (!pltolst) { f_putc(c); return; }
        for (n = 0; !lst_ok(); ) {              /* a byte takes 1 ms: no k_idle() here, */
                if (++n < 100) continue;        /* or the plotter holds us */
                n = 0;
                if (u_key()) { plerr = 1; return; }
        }
        lst_out(c);
}

static void pl_s(char *s) { while (*s) pl_c(*s++); }

static void pl_xy(int x, int y)
{
        char b[16], *p;

        p = fmti(b, (long) x);
        *p++ = ',';
        fmti(p, (long) y);
        pl_s(b);
}

static void pl_end() { pl_s(";\r\n"); }

/* the pen goes up to x, y, if it is not there */
static void pl_up(int x, int y)
{
        if (x == plx && y == ply) return;
        pl_s("PU"); pl_xy(x, y); pl_end();
        plx = x; ply = y;
}

/* types of line of GSX (db.c) -> LT of HPGL: pattern, length in % of the diagonal */
static char *pllts[8] = { "LT", "LT", "LT6,3", "LT1,1", "LT4,3", "LT2,2", "LT5,4", "LT2,1" };
static void pl_lt(int lt)
{
        if (lt == pllt) return;
        pllt = lt;
        pl_s(pllts[lt & 7]);
        pl_end();
}

/* a polyline, of v_flush */
void pl_poly(int *p, int n, int lt)
{
        int k;

        if (!plpen || plerr) return;
        pl_lt(lt);
        pl_up(p[0], p[1]);
        pl_s("PD");
        for (k = 1; k < n; k++) {
                p += 2;
                if (k > 1) pl_s(k % 10 == 1 ? ";\r\nPD" : ",");
                pl_xy(p[0], p[1]);
                plvec++;
        }
        pl_end();
        plx = p[0]; ply = p[1];
}

static void pl_seg(int x0, int y0, int x1, int y1)
{
        int b[4];
        long d0 = labs_((long) x0 - plx) + labs_((long) y0 - ply);
        long d1 = labs_((long) x1 - plx) + labs_((long) y1 - ply);

        if (d1 < d0) { b[0] = x1; b[1] = y1; b[2] = x0; b[3] = y0; }
        else { b[0] = x0; b[1] = y0; b[2] = x1; b[3] = y1; }
        pl_poly(b, 2, 1);
}

/* the distance between the lines that fill an area: the width of the pen */
int pl_wide()
{
        int w = (int) (plwid * UMM);

        return w < 2 ? 2 : w;
}

/* an area, of v_fillpoly: already cut to the paper, and without holes (see hatch.c) */
#define PLX 40
void pl_fill(int *p, int n)
{
        int x[PLX], k, j, m, t, *a, *b, y, lo = 32767, hi = -32767, st = pl_wide();

        if (!plpen || plerr) return;
        for (k = 0; k < n; k++) {
                a = p + k + k;
                b = k + 1 == n ? p : a + 2;
                pl_seg(a[0], a[1], b[0], b[1]);
                if (a[1] < lo) lo = a[1];
                if (a[1] > hi) hi = a[1];
        }
        for (y = lo / st * st; y <= hi; y += st) {
                if (plerr || u_key()) return;
                m = 0;
                for (k = 0; k < n; k++) {
                        a = p + k + k;
                        b = k + 1 == n ? p : a + 2;
                        if ((a[1] <= y) == (b[1] <= y) || m == PLX) continue;
                        t = a[0] + (int) (((long) b[0] - a[0]) * ((long) y - a[1]) / ((long) b[1] - a[1]));
                        for (j = m++; j && x[j - 1] > t; j--) x[j] = x[j - 1];
                        x[j] = t;
                }
                for (k = 0; k + 1 < m; k += 2) pl_seg(x[k], y, x[k + 1], y);
        }
}

/* ---- the dialogue */
static double plu(double mm) { return plmm ? mm : mm / 25.4; }
static char *plun() { return plmm ? "Millimeters" : "Inches"; }

/* p = plane of the view, of the point of the drawing (or of the window) q */
static void pl_proj(double *q, double *p)
{
        p[0] = q[0] * vax[0] + q[1] * vax[1] + q[2] * vax[2];
        p[1] = q[0] * vay[0] + q[1] * vay[1] + q[2] * vay[2];
}

static void pl_box(double *b, double *p, int first_)
{
        int k;

        for (k = 0; k < 2; k++) {
                if (first_ || p[k] < b[k]) b[k] = p[k];
                if (first_ || p[k] > b[k + 2]) b[k + 2] = p[k];
        }
}

/* "a,b" in ibuf */
static int pl_two(double *v)
{
        char *p = ibuf;
        double a, b;

        a = str2d(&p);
        if (p == ibuf || *p != ',') return 0;
        ibuf[0] = 0;
        p++;
        if (!isnum(p)) return 0;
        b = str2d(&p);
        v[0] = plmm ? a : a * 25.4;
        v[1] = plmm ? b : b * 25.4;
        return 1;
}

static int pl_yes(char *q, int *v)
{
        int k;

        pr("\n%s <%s>: ", q, *v ? "Y" : "N");
        k = getkw("", "Yes No");
        if (k == G_CAN) return 0;
        if (k > 0) *v = k == 1;
        return 1;
}

static void pl_show()
{
        double a[2];

        a[0] = plu(plsize[0]); a[1] = plu(plsize[1]);
        pr("\n\nPlot will be written to %s", plfile ? "a selected file" : "LST:");
        pr("\nSizes are in %s", plun());
        pr("\nPlot origin is at (%f,", plu(plorg[0])); pr("%f)", plu(plorg[1]));
        pr("\nPlotting area is %f wide by ", a[0]); pr("%f high", a[1]);
        pr("\nPlot is %srotated 90 degrees", plrot ? "" : "NOT ");
        pr("\nPen width is %f.  Number of pens: %d (color 1 = pen 1, 2 = 2 ...)", plu(plwid), plnpen);
        if (plfit) pr("\nPlot will be scaled to fit available area");
        else { pr("\nScale is %f=", plu(plnum)); pr("%f", plden); }
}

static int pl_ask()
{
        double v[2], x;
        PAPER *p;
        int k;
        char *s;

        if (!pl_yes("Write the plot to a file?", &plfile)) return 0;
        pr("\nSize units (Inches or Millimeters) <%s>: ", plmm ? "M" : "I");
        k = getkw("", "Inches Millimeters");
        if (k == G_CAN) return 0;
        if (k > 0 && plmm != (k == 2)) { plmm = k == 2; plfit = 1; }
        for (;;) {
                pr("\nPlot origin in %s <", plun());
                pr("%f,", plu(plorg[0])); pr("%f>: ", plu(plorg[1]));
                k = getln("", 0, (double *) 0, (double *) 0);
                if (k == G_CAN) return 0;
                if (k == G_NUL) break;
                if (pl_two(v) && v[0] >= 0.0 && v[1] >= 0.0 && v[0] < MAXMM && v[1] < MAXMM) {
                        plorg[0] = v[0]; plorg[1] = v[1];
                        break;
                }
                pr("\nInvalid point.");
        }
        pr("\n\nStandard values for plotting size\n\n  Size     Width    Height");
        for (p = papers; p->n; p++) { pr("\n  %s        ", p->n); pr("%f  ", plu(p->w)); pr("%f", plu(p->h)); }
        for (;;) {
                pr("\n\nEnter the Size or Width,Height (in %s) <", plun());
                pr("%f,", plu(plsize[0])); pr("%f>: ", plu(plsize[1]));
                k = getln("", 0, (double *) 0, (double *) 0);
                if (k == G_CAN) return 0;
                if (k == G_NUL) break;
                for (p = papers; p->n; p++) if (!scmpi(p->n, ibuf)) break;
                if (p->n) { plsize[0] = p->w; plsize[1] = p->h; break; }
                if (pl_two(v) && v[0] > 1.0 && v[1] > 1.0 && v[0] <= MAXMM && v[1] <= MAXMM) {
                        plsize[0] = v[0]; plsize[1] = v[1];
                        break;
                }
                pr("\nInvalid size (up to %f).", plu(MAXMM));
        }
        if (!pl_yes("Rotate 2D plots 90 degrees clockwise?", &plrot)) return 0;
        pr("\nPen width <%f>: ", plu(plwid));
        k = getnum("", &x);
        if (k == G_CAN) return 0;
        if (k == G_PT) { if (!plmm) x *= 25.4; if (x >= 0.05 && x <= 5.0) plwid = x; else pr("\nInvalid width, not changed."); }
        k = plnpen;
        pr("\nNumber of pens (1 to 8) <%d>: ", plnpen);
        if (getint("", &k) == G_CAN) return 0;
        if (k >= 1 && k <= 8) plnpen = k;
        pr("\n\nSpecify scale by entering:");
        for (;;) {
                pr("\nPlotted %s=Drawing Units or Fit or ? <", plun());
                if (plfit) pr("F>: "); else { pr("%f=", plu(plnum)); pr("%f>: ", plden); }
                k = getln("", 0, (double *) 0, (double *) 0);
                if (k == G_CAN) return 0;
                if (k == G_NUL) return 1;
                if (kw("Fit") == 1) { plfit = 1; return 1; }
                if (ibuf[0] == '?') {
                        pr("\n1=50 plots 50 units of the drawing in 1 of the paper.  Fit: as large as it can be.");
                        continue;
                }
                s = ibuf;
                x = str2d(&s);
                if (s != ibuf && *s == '=' && x > 0.0 && isnum(s + 1)) {
                        s++;
                        v[0] = str2d(&s);
                        if (v[0] > 0.0) { plnum = plmm ? x : x * 25.4; plden = v[0]; plfit = 0; return 1; }
                }
                pr("\nInvalid scale.");
        }
}

/* the drawing in b (plane of the view), sc mm for a unit, w x h mm */
static void pl_do(double *b, double sc, double w, double h)
{
        VM sv;
        ENT *e;
        int k, pen, mask;
        double u = sc * UMM;

        sv = vm0;
        for (k = 0; k < 3; k++) {
                vm0.c[k + k] = (plrot ? vay[k] : vax[k]) * u;
                vm0.c[k + k + 1] = (plrot ? -vax[k] : vay[k]) * u;
        }
        vm0.t[0] = plorg[0] * UMM - (plrot ? b[1] : b[0]) * u;
        vm0.t[1] = plorg[1] * UMM + (plrot ? b[2] : -b[1]) * u;
        v_fix0();
        vwin[0] = (long) (plorg[0] * UMM + 0.5); vwin[1] = (long) (plorg[1] * UMM + 0.5);
        vwin[2] = vwin[0] + (long) (w * UMM + 1.0); vwin[3] = vwin[1] + (long) (h * UMM + 1.0);
        vmode = VM_DRAW;
        plerr = 0; plvec = 0; pllt = -1; plx = ply = -1;
        plotting = 1;
        plmask = 0;
        plpen = 0;                              /* which pens? */
        EACH(e) { v_top(e); if (cancelled) break; }
        mask = plmask;
        pl_s("IN;\r\n");
        for (pen = 1; pen <= 8 && !cancelled && !plerr; pen++) {
                if (!(mask & 1 << pen)) continue;
                plpen = pen;
                pr("\nPen %d ...", pen);
                pl_s("PU;SP"); pl_c('0' + pen); pl_end();
                pllt = plx = ply = -1;
                EACH(e) {
                        v_top(e);
                        if (plerr || u_key()) break;
                }
        }
        plotting = 0;
        vm0 = sv;
        v_set();
}

void c_plot()
{
        static double bx[4];
        double p[3], q[3], a[2], w, h, sc, aw, ah, sdir[3], sv[3];
        char n[FNLEN], n2[FNLEN];
        int k, i, view_ = -1, chg = 0, err;
        long t;

        k = getkw("What to plot -- Display, Extents, Limits, View, or Window <D>: ", "Display Extents Limits View Window");
        if (k == G_CAN) return;
        for (i = 0; i < 3; i++) sdir[i] = vdir[i];
        sv[0] = vcx; sv[1] = vcy; sv[2] = vsc;
        p[2] = q[2] = 0.0;
        if (k == 4) {
                if (getstr("\nView name: ", n, 16) != G_STR) return;
                upper(n);
                for (i = 0; i < nview; i++) if (!scmp(view[i].name, n)) view_ = i;
                if (view_ < 0) { pr("\nCannot find view %s.", n); return; }
        } else if (k == 5) {
                if (getpt("\nFirst corner: ", (double *) 0, p) != G_PT) return;
                if (getrect("  Other corner: ", p, q) != G_PT) return;
        }
        u_text();
        pl_show();
        if (!pl_yes("\nDo you want to change anything?", &chg)) return;
        if (chg && !pl_ask()) return;

        if (view_ >= 0) {
                v_dir(view[view_].dir[0], view[view_].dir[1], view[view_].dir[2]);
                vcx = view[view_].x; vcy = view[view_].y;
                vsc = (WY1 - WY0) / (view[view_].h * ASP);
                v_set();
        }
        switch (k) {
        case 2: if (!v_ext(bx)) { if (!cancelled) pr("\nThere is nothing to plot."); goto out; } break;
        case 3:
                for (i = 0; i < 4; i++) {
                        p[0] = lim[i & 1 ? 2 : 0]; p[1] = lim[i & 2 ? 3 : 1];
                        pl_proj(p, a);
                        pl_box(bx, a, !i);
                }
                break;
        case 5: pl_proj(p, a); pl_box(bx, a, 1); pl_proj(q, a); pl_box(bx, a, 0); break;
        default:
                w = (WX1 - WX0) / (vsc + vsc); h = (WY1 - WY0) / ((vsc + vsc) * ASP);
                bx[0] = vcx - w; bx[2] = vcx + w; bx[1] = vcy - h; bx[3] = vcy + h;
        }
        w = plrot ? bx[3] - bx[1] : bx[2] - bx[0];
        h = plrot ? bx[2] - bx[0] : bx[3] - bx[1];
        aw = dmin(plsize[0], MAXMM - plorg[0]);
        ah = dmin(plsize[1], MAXMM - plorg[1]);
        if (w <= 0.0 && h <= 0.0) { pr("\nInvalid window."); goto out; }
        if (plfit) {
                sc = 1e30;
                if (w > 0.0) sc = aw / w;
                if (h > 0.0) sc = dmin(sc, ah / h);
        } else sc = plnum / plden;
        w = dmin(w * sc, aw); h = dmin(h * sc, ah);
        pr("\nEffective plotting area:  %f wide by ", plu(w)); pr("%f high", plu(h));

        if (plfile) {
                scpy(n, dwgname[0] ? dwgname : "PLOT", FNLEN);
                chgext(n, ".PLT");
                pr("\nEnter file name for plot <%s>: ", n);
                k = getstr("", n2, FNLEN);
                if (k == G_CAN) goto out;
                if (k == G_STR) scpy(n, addext(n2, ".PLT"), FNLEN);
                if (!f_create(n)) { pr("\n** Cannot write the file (disk full?) **"); goto out; }
        } else {
                pr("\nPosition paper in plotter.\nPress RETURN to continue or S to Stop: ");
                k = getkw("", "Stop");
                if (k != G_NUL) goto out;
        }
        pltolst = !plfile;
        pl_do(bx, sc, w, h);
        err = plerr || cancelled;
        if (pltolst && err) {                   /* the pen is left up, if the plotter wants */
                for (t = k_ticks() + 250; !lst_ok() && k_ticks() < t; ) k_idle();
                if (lst_ok()) { cancelled = 0; plerr = 0; pl_s(";PU;SP0;\r\n"); cancelled = 1; }
                else pr("\n** The plotter does not answer: its pen can be down **");
        } else pl_s("PU;SP0;\r\n");
        if (plfile && (!f_close() || err)) {
                dos_delete(n);
                if (!err) { pr("\n** Cannot write the file (disk full?) **"); goto out; }
        }
        if (err) pr("\nPlot cancelled.");
        else pr("\nPlot complete.  %l vectors.", plvec);
out:
        v_dir(sdir[0], sdir[1], sdir[2]);
        vcx = sv[0]; vcy = sv[1]; vsc = sv[2];
        v_set();
        if (textscr && !scripting) pr("\n(F1: drawing)");
}
