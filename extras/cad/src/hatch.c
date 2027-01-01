/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Copyright (C) 2026 Alvaro Alea */
/*
 * hatch.c - HATCH: the patterns of ACAD.PAT, and SOLID.
 *
 * A hatch is its boundary and its pattern, with its scale and angle: the lines are worked out
 * when it is drawn, and so it takes little memory and it is the same everywhere. The boundary is
 * only one polygon, inside by the even-odd rule: a hole is joined to it with a bridge, a side that
 * goes and comes back by the same place and does not count. In that way GSX can fill it too.
 */
#include "cad.h"

/* a side: the lines k0 to k1 - 1 (of v) cut it; u = where, in the first one, and du more in each next */
typedef struct { long k0, k1; double u, du; } HEDGE;
static HEDGE *he;
static double *hx;                      /* the cuts of a line, in order */
static int hn;

/* points of a boundary: they are in the room of OSNAP, that never draws */
int h_max() { return (int) ((long) maxos * sizeof(PRIM) / (sizeof(HEDGE) + sizeof(double))); }

/* is the side k (from the point before) half of a bridge? */
int h_bridge(ENT *e, int k)
{
        long *d = (long *) D(e), *a, *b, *p, *q;
        int j;

        if (!(e->c & 1)) return 0;
        b = d + 4L * k;
        a = k ? b - 4 : d + 4L * (e->a - 1);
        for (j = 0, q = d, p = d + 4L * (e->a - 1); j < e->a; j++, p = q, q += 4)
                if (q[0] == a[0] && p[0] == b[0] && q[1] == a[1] && p[1] == b[1]
                    && q[2] == a[2] && p[2] == b[2] && q[3] == a[3] && p[3] == b[3]) return 1;
        return 0;
}

/* a cut, in its place. The same twice is none */
static int h_put(int n, double x)
{
        int i, k;

        for (i = n; i > 0 && hx[i - 1] > x; i--) ;
        if (i > 0 && hx[i - 1] == x) {
                for (k = i; k < n; k++) hx[k - 1] = hx[k];
                return n - 1;
        }
        for (k = n; k > i; k--) hx[k] = hx[k - 1];
        hx[i] = x;
        return n + 1;
}

static long h_ceil(double v)
{
        long k;

        if (v > 1e9) return 1000000000L;
        if (v < -1e9) return -1000000000L;
        k = (long) v;
        return (double) k < v ? k + 1 : k;
}

/* ---- the lines v = k, for k from w[0] to w[1], one of each st (a power of 2), from u = wu[0] to
 * wu[1]; u = m0 x + m1 y + m2, v = m3 x + m4 y + m5. f does something with each piece */
static int h_scan(ENT *e, double *m, long *w, double *wu, long st, void (*f)())
{
        double *d = D(e), u0, v0, u1, v1, lo, hi, a, b;
        long k, k0, k1, first_ = 0x7FFFFFFFL, last_ = -0x7FFFFFFFL;
        int i, n;
        HEDGE *h;

        if (e->a < 3 || e->a > h_max()) return 0;
        he = h = (HEDGE *) ospb;
        hx = (double *) (he + e->a);
        d += 2L * (e->a - 1);
        u0 = m[0] * d[0] + m[1] * d[1] + m[2]; v0 = m[3] * d[0] + m[4] * d[1] + m[5];
        for (i = 0, d = D(e); i < e->a; i++, d += 2, u0 = u1, v0 = v1) {
                u1 = m[0] * d[0] + m[1] * d[1] + m[2]; v1 = m[3] * d[0] + m[4] * d[1] + m[5];
                if (v0 == v1) continue;
                if (v0 < v1) { lo = v0; hi = v1; a = u0; } else { lo = v1; hi = v0; a = u1; }
                k0 = h_ceil(lo); k1 = h_ceil(hi);
                if (k0 < w[0]) { k0 = w[0]; vclip = 1; }
                if (k1 > w[1] + 1) { k1 = w[1] + 1; vclip = 1; }
                k0 = (k0 + st - 1) & -st;
                if (k0 >= k1) continue;
                b = (u1 - u0) / (v1 - v0);
                h->k0 = k0; h->k1 = k1;
                h->u = a + ((double) k0 - lo) * b;
                h->du = b * (double) st;
                h++;
                if (k0 < first_) first_ = k0;
                if (k1 > last_) last_ = k1;
        }
        hn = (int) (h - he);
        for (k = first_; k < last_; k += st) {
                v_tick();
                if (!((k / st) & 7) && u_key()) return 0;
                for (i = n = 0, h = he; i < hn; i++, h++) if (h->k0 <= k && k < h->k1) {
                        n = h_put(n, h->u);
                        h->u += h->du;
                }
                for (i = 0; i + 1 < n; i += 2) {
                        a = hx[i]; b = hx[i + 1];
                        if (a < wu[0]) { a = wu[0]; vclip = 1; }
                        if (b > wu[1]) { b = wu[1]; vclip = 1; }
                        if (a < b) (*f)(k, a, b);
                }
        }
        return 1;
}

/* ---- a family of lines of the pattern */
static double fdir[2], fnor[2], forg[2], fdx, fper, fsc;
static HFAM *ffam;
static int fnd;
static void (*fout)();                  /* (from, to): the same pointer twice is a dot */

static void f_piece(long k, double a, double b)
{
        double p[3], q[3], t, x, y;

        x = forg[0] + (double) k * fnor[0]; y = forg[1] + (double) k * fnor[1];
        if (plotting && k & 1) { t = a; a = b; b = t; }         /* (the pen goes and comes) */
        p[0] = x + a * fdir[0]; p[1] = y + a * fdir[1];
        q[0] = x + b * fdir[0]; q[1] = y + b * fdir[1];
        p[2] = q[2] = 0.0;
        if (a == b) (*fout)(p, p); else (*fout)(p, q);
}

static void f_line(long k, double a, double b)
{
        double t, l, x, y;
        int i;

        if (!fnd) { f_piece(k, a, b); return; }
        t = (double) k * fdx;
        t += floor((a - t) / fper) * fper;
        while (t < b && !cancelled) for (i = 0; i < fnd; i++) {
                l = ffam->d[i] * fsc;
                if (l < 0.0) { t -= l; continue; }
                x = t; y = t + l;
                t = y;
                if (l == 0.0) { if (x >= a && x <= b) f_piece(k, x, x); continue; }
                if (x < a) x = a;
                if (y > b) y = b;
                if (x < y) f_piece(k, x, y);
        }
}

/* where the window is, seen with m: from lo to hi */
static void h_win(double *m, double (*c)[2], double *lo, double *hi)
{
        int k;
        double t;

        for (k = 0; k < 4; k++) {
                t = m[0] * c[k][0] + m[1] * c[k][1] + m[2];
                if (!k || t < *lo) *lo = t;
                if (!k || t > *hi) *hi = t;
        }
}

/* the lines of the pattern of e, to f. With a matrix, only what is in the window, and no more lines
 * than pixels. 0 = it cannot be */
int h_lines(ENT *e, VM *vm, void (*f)())
{
        HPAT *h = HP(e);
        HFAM *g = (HFAM *) (h + 1);
        double m[6], c[4][2], wu[2], v0, v1, co, si, x, y, dy, det = 0.0, px, py, qx, qy, s = h->sc, fl = h->mir ? -1.0 : 1.0, l;
        long w[2], st;
        int i, k;

        if (e->a > h_max()) return 0;
        if (vm) {
                det = vm->c[0] * vm->c[3] - vm->c[2] * vm->c[1];
                if (fabs(det) < 1e-12) return 0;                /* seen from the side */
                for (k = 0; k < 4; k++) {
                        x = (k == 1 || k == 2 ? vwin[2] + 2.0 : vwin[0] - 2.0) - vm->t[0];
                        y = (k > 1 ? vwin[3] + 2.0 : vwin[1] - 2.0) - vm->t[1];
                        c[k][0] = (vm->c[3] * x - vm->c[2] * y) / det;
                        c[k][1] = (vm->c[0] * y - vm->c[1] * x) / det;
                }
        }
        fout = f; fsc = s;
        co = cos(RAD(h->ang)); si = sin(RAD(h->ang));
#define TURN(o, a, b) { x = (a); y = (b) * fl; (o)[0] = co * x - si * y; (o)[1] = si * x + co * y; }
        for (i = 0; i < h->nf && !cancelled; i++, g++) {
                ffam = g; fnd = g->nd;
                dy = g->dy * s; fdx = g->dx * s;
                if (fabs(dy) < 1e-9) continue;
                px = cos(RAD((double) g->a)); py = sin(RAD((double) g->a));
                TURN(fdir, px, py);
                TURN(fnor, -py * dy, px * dy);
                TURN(forg, g->x * s, g->y * s);
                forg[0] += h->x; forg[1] += h->y;
                m[0] = fdir[0]; m[1] = fdir[1]; m[2] = -(forg[0] * m[0] + forg[1] * m[1]);
                l = dy * dy;
                m[3] = fnor[0] / l; m[4] = fnor[1] / l; m[5] = -(forg[0] * m[3] + forg[1] * m[4]);
                for (k = 0, fper = 0.0; k < fnd; k++) fper += fabs((double) g->d[k]) * s;
                if (fper < 1e-9) fnd = 0;
                w[0] = -1000000000L; w[1] = 1000000000L; wu[0] = -1e30; wu[1] = 1e30;
                st = 1;
                if (vm) {
                        h_win(m, c, wu, wu + 1);
                        h_win(m + 3, c, &v0, &v1);
                        w[0] = h_ceil(v0) - 1; w[1] = h_ceil(v1);
                        if (!plotting) {
                                px = vm->c[0] * fdir[0] + vm->c[2] * fdir[1]; py = vm->c[1] * fdir[0] + vm->c[3] * fdir[1];
                                qx = vm->c[0] * fnor[0] + vm->c[2] * fnor[1]; qy = vm->c[1] * fnor[0] + vm->c[3] * fnor[1];
                                l = hyp(px, py);
                                if (fper * l < 2.0) fnd = 0;
                                l = fabs(px * qy - py * qx) / l;                /* pixels between two lines */
                                while (l < 1.0 && st < 0x100000L) { l += l; st += st; }
                        }
                }
                h_scan(e, m, w, wu, st, f_line);
        }
        return 1;
}

/* ---- SOLID, to f as the four corners of a T_SOLID: from each height with a point to the next */
void h_quads(ENT *e, void (*f)())
{
        double *d = D(e), *ys = (double *) ospb, *xa, *xb, y0, y1, a, b, t, tol, q[12];
        int n = e->a, ny = 0, i, j, k, c;

        if (n > h_max()) return;
        xa = ys + n; xb = xa + n;
        for (i = 0; i < n; i++) {
                t = d[i + i + 1];
                tol = 1e-9 + 1e-12 * fabs(t);
                for (k = ny; k > 0 && ys[k - 1] > t + tol; k--) ;
                if (k > 0 && ys[k - 1] >= t - tol) continue;
                for (j = ny++; j > k; j--) ys[j] = ys[j - 1];
                ys[k] = t;
        }
        bzero_((char *) q, 96L);
        for (j = 0; j + 1 < ny && !cancelled; j++) {
                y0 = ys[j]; y1 = ys[j + 1];
                t = (y0 + y1) / 2.0;
                for (i = c = 0; i < n; i++) {
                        double *p = d + i + i, *r = i ? p - 2 : d + 2L * (n - 1);
                        if ((p[1] < t) == (r[1] < t)) continue;
                        if (p[1] > r[1]) { double *s = p; p = r; r = s; }
                        a = p[0] + (r[0] - p[0]) * (y0 - p[1]) / (r[1] - p[1]);
                        b = p[0] + (r[0] - p[0]) * (y1 - p[1]) / (r[1] - p[1]);
                        for (k = c++; k > 0 && xa[k - 1] + xb[k - 1] > a + b; k--) { xa[k] = xa[k - 1]; xb[k] = xb[k - 1]; }
                        xa[k] = a; xb[k] = b;
                }
                for (k = 0; k + 1 < c; k += 2) {
                        if (xa[k] == xa[k + 1] && xb[k] == xb[k + 1]) continue;
                        q[0] = xa[k]; q[3] = xa[k + 1]; q[6] = xb[k]; q[9] = xb[k + 1];
                        q[1] = q[4] = y0; q[7] = q[10] = y1;
                        (*f)(q);
                }
        }
}

/* ---- on the screen, or on the paper */
static VM *hvm;

static void h_seg(double *a, double *b)
{
        long p[2], q[2];

        if (xf_pt(a, &hvm->x, p)) { vbad = 1; return; }
        if (a == b) { v_seg(p, p); return; }
        if (xf_pt(b, &hvm->x, q)) { vbad = 1; return; }
        v_seg(p, q);
}

static void h_outline(ENT *e)
{
        double a[3], b[3], *d = D(e);
        int k;

        a[2] = b[2] = 0.0;
        a[0] = d[2L * (e->a - 1)]; a[1] = d[2L * (e->a - 1) + 1];
        for (k = 0; k < e->a; k++, d += 2, a[0] = b[0], a[1] = b[1]) {
                b[0] = d[0]; b[1] = d[1];
                if (!h_bridge(e, k)) h_seg(a, b);
        }
}

static long hpen;                       /* the distance between two lines of the filling */
static void h_run(long k, double a, double b)
{
        long p[2], q[2];

        p[0] = (long) (a + 0.5); q[0] = (long) (b + 0.5);
        p[1] = q[1] = k * hpen;
        if (k & 1) v_seg(q, p); else v_seg(p, q);
}

void h_draw(ENT *e, VM *vm, int col)
{
        long *hp = (long *) ospb;
        double m[6], wu[2], q[3], *d = D(e);
        long w[2], *p;
        int k, in = 1;

        hvm = vm;
        if (e->a < 3) return;
        if (e->b) {
                if (vmode > VM_HIT || !h_lines(e, vm, h_seg)) h_outline(e);
                return;
        }
        if (vmode != VM_DRAW || !fill || e->a > h_max()) { h_outline(e); return; }
        q[2] = 0.0;
        if (e->a > MAXFP || plotting) in = 0;
        for (k = 0, p = hp; in && k < e->a; k++, p += 2, d += 2) {
                q[0] = d[0]; q[1] = d[1];
                if (xf_pt(q, &vm->x, p) || p[0] < vwin[0] || p[0] > vwin[2] || p[1] < vwin[1] || p[1] > vwin[3]) in = 0;
        }
        if (in) { v_fillpoly(hp, e->a, col); return; }
        /* GSX would draw also the sides that the window makes: line by line */
        hpen = plotting ? pl_wide() : 1;
        m[0] = vm->c[0]; m[1] = vm->c[2]; m[2] = vm->t[0];
        m[3] = vm->c[1] / hpen; m[4] = vm->c[3] / hpen; m[5] = vm->t[1] / hpen;
        wu[0] = vwin[0]; wu[1] = vwin[2];
        w[0] = vwin[1] / hpen; w[1] = vwin[3] / hpen;
        h_outline(e);
        h_scan(e, m, w, wu, 1L, h_run);
}

/* ---- EXPLODE */
static ENT *hexp;
static int hbad;
static void h_eline(double *a, double *b)
{
        ENT *n;

        if (hbad) return;
        if (a == b) { if ((n = e_new(T_POINT, 24L)) != 0) bcopy_((char *) D(n), (char *) a, 24L); }
        else n = e_line(a[0], a[1], b[0], b[1]);
        if (!n) { hbad = 1; return; }
        e_like(n, hexp);
        n->lt = lt_find("CONTINUOUS") + 1;
        e_show(n);
}

static void h_equad(double *q)
{
        ENT *n;

        if (hbad || !(n = e_new(T_SOLID, 96L))) { hbad = 1; return; }
        bcopy_((char *) D(n), (char *) q, 96L);
        e_like(n, hexp);
        e_show(n);
}

void h_explode(ENT *e, int shown)
{
        hexp = e;
        hbad = 0;
        if (shown) e_kill(e); else e->died = ulev;      /* (its lines go over it) */
        if (e->b) h_lines(e, (VM *) 0, h_eline); else h_quads(e, h_equad);
}

/* ---- the patterns: ACAD.PAT
 * *NAME, what it is
 * angle, x, y, dx, dy, dashes ... */
static int p_line(char *b, int max)     /* 0 = there are no more */
{
        int c, n = 0;

        while ((c = f_getc()) >= 0 && c != 26 && c != '\n') {
                if (c == ';') { while ((c = f_getc()) >= 0 && c != 26 && c != '\n') ; break; }
                if (c != 13 && n < max - 1 && (n || c != ' ')) b[n++] = c;
        }
        b[n] = 0;
        return n || (c >= 0 && c != 26);
}

static int p_name(char *b, char *n)     /* "*NAME, ...": is it n (in capitals)? */
{
        while (*n && (*b >= 'a' && *b <= 'z' ? *b - 32 : *b) == *n) { b++; n++; }
        return !*n && (!*b || *b == ',' || *b == ' ');
}

static void p_fam(HFAM *g, double a, double y)
{
        bzero_((char *) g, (long) sizeof(HFAM));
        g->a = a; g->dy = y;
}

/* the families of the pattern n, in g if it is not 0: how many. -1 = there is not such a pattern */
static int p_read(char *n, HFAM *g)
{
        char b[100], *p;
        double v[5];
        int k, nf = -1;

        if (f_open(addext("ACAD", ".PAT"))) {
                while (p_line(b, 100)) {
                        if (b[0] == '*') { if (nf >= 0) break; if (p_name(b + 1, n)) nf = 0; continue; }
                        if (nf < 0 || !b[0]) continue;
                        if (g) {
                                bzero_((char *) g, (long) sizeof(HFAM));
                                for (p = b, k = 0; *p && k < 11; k++) {
                                        double x;
                                        while (*p == ' ' || *p == ',') p++;
                                        if (!*p) break;
                                        x = str2d(&p);
                                        while (*p && *p != ',') p++;
                                        if (k < 5) v[k] = x; else g->d[k - 5] = x;
                                }
                                for (; k < 5; k++) v[k] = 0.0;
                                g->a = v[0]; g->x = v[1]; g->y = v[2]; g->dx = v[3]; g->dy = v[4];
                                g->nd = k - 5;
                                g++;
                        }
                        nf++;
                }
                f_close_r();
        }
        if (nf < 1 && !scmpi(n, "ANSI31")) { nf = 1; if (g) p_fam(g, 45.0, 0.125); }
        return nf < 1 ? -1 : nf;
}

static void p_list()
{
        char b[100];

        u_text();
        pr("\n  SOLID, filled\n  U, lines at a distance");
        if (!f_open(addext("ACAD", ".PAT"))) { pr("\n  ANSI31, 45 degrees\n** There is no file ACAD.PAT **\n"); return; }
        while (p_line(b, 78)) if (b[0] == '*') { pr("\n  %s", b + 1); u_more(); }
        f_close_r();
        pr("\n");
}

/* the areas of CAD 1: 0 solid, 1-6 and 7-12 the ones of GSX. Similar lines, 0.125 between them */
void h_old(ENT *e, int st)
{
        static uc a[13] = { 0, 0, 45, 45, 45, 0, 45, 90, 0, 45, 135, 0, 45 };
        HPAT *h = HP(e);
        HFAM *g = (HFAM *) (h + 1);

        if (st < 1 || st > 12) return;
        e->b = 1;
        bzero_((char *) h, (long) sizeof(HPAT));
        scpy(h->name, "U", 4);
        h->sc = 1.0;
        h->nf = st == 5 || st == 6 || st > 10 ? 2 : 1;
        p_fam(g, (double) a[st], 0.125);
        if (h->nf > 1) p_fam(g + 1, a[st] + 90.0, 0.125);
}

/* ---- the command */
/* points of p (without the last one) in o, each step degrees in the arcs, rev: from its end */
static int h_flat(PRIM *p, double *o, int max, int rev, double step)
{
        int n, k;
        double a;

        if (!p->arc) {
                if (max < 1) return 0;
                o[0] = rev ? p->x1 : p->x0; o[1] = rev ? p->y1 : p->y0;
                return 1;
        }
        n = (int) (p->a1 / step - 1e-6) + 1;
        if (n > max) n = max;
        for (k = 0; k < n; k++) {
                a = RAD(p->a0 + p->a1 * (rev ? n - k : k) / n);
                *o++ = p->cx + p->r * cos(a);
                *o++ = p->cy + p->r * sin(a);
        }
        return n;
}

int flat(PRIM *p, double *o, int max, int rev) { return h_flat(p, o, max, rev, 10.0); }

#define hpr pbuf
#define HSTEP 7.5                       /* 48 points in a circle: 0.2 % of the radius */
/* the loop at p, of n points; how many others have it inside; in which area it has been put */
typedef struct { double *p; int n, in, used; double x; } HLOOP;

/* a closed line with the pieces hpr[0..n-1]; the used ones get arc = -1. Points, 0 = open */
static int loop1(int n, int s, double *o, int max)
{
        int np = 0, k, rev = 0;
        double x, y, x0, y0, tol;
        PRIM *p = hpr + s;

        if (p->arc && p->a1 >= 360.0) { np = h_flat(p, o, max, 0, HSTEP); p->arc = -1; return np; }
        x0 = p->x0; y0 = p->y0;
        for (;;) {
                np += h_flat(p, o + np + np, max - np, rev, HSTEP);
                x = rev ? p->x0 : p->x1; y = rev ? p->y0 : p->y1;
                p->arc = -1;
                tol = 1e-4 + 1e-6 * (fabs(x) + fabs(y));
                if (fabs(x - x0) < tol && fabs(y - y0) < tol) return np > 2 ? np : 0;
                for (k = 0; k < n; k++) {
                        p = hpr + k;
                        if (p->arc < 0) continue;
                        if (fabs(p->x0 - x) < tol && fabs(p->y0 - y) < tol) { rev = 0; break; }
                        if (fabs(p->x1 - x) < tol && fabs(p->y1 - y) < tol) { rev = 1; break; }
                }
                if (k == n || np >= max) return 0;
        }
}

/* is the first side of a inside b? */
static int h_in(HLOOP *a, HLOOP *b)
{
        double x = (a->p[0] + a->p[2]) / 2.0, y = (a->p[1] + a->p[3]) / 2.0, *p = b->p, *q = b->p + 2L * (b->n - 1);
        int k, in = 0;

        for (k = 0; k < b->n; k++, q = p, p += 2)
                if ((p[1] > y) != (q[1] > y) && x < p[0] + (q[0] - p[0]) * (y - p[1]) / (q[1] - p[1])) in = !in;
        return in;
}

/* the outside ones to one side and the holes to the other, and first the point more to the left */
static void h_turn(HLOOP *l)
{
        double *p = l->p, *q, t, s = 0.0;
        int k, i, n = l->n;

        for (k = 0; k < n; k++) {
                q = p + 2L * (k + 1 == n ? 0 : k + 1);
                s += p[k + k] * q[1] - q[0] * p[k + k + 1];
        }
        if ((s < 0.0) != (l->in & 1)) for (k = 0, i = n - 1; k < i; k++, i--) {
                t = p[k + k]; p[k + k] = p[i + i]; p[i + i] = t;
                t = p[k + k + 1]; p[k + k + 1] = p[i + i + 1]; p[i + i + 1] = t;
        }
        for (k = i = 0; k < n; k++) if (p[k + k] < p[i + i]) i = k;
        l->x = p[i + i];
        while (i--) {
                double x = p[0], y = p[1];
                bcopy_((char *) p, (char *) (p + 2), (n - 1) * 16L);
                p[n + n - 2] = x; p[n + n - 1] = y;
        }
}

static int h_side(double *a, double *b, double *c)
{
        double t = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);

        return t > 0.0 ? 1 : t < 0.0 ? -1 : 0;
}

/* does a side of p (n points) cut the line from a to b? */
static int h_cut(double *p, int n, double *a, double *b)
{
        double *q = p + 2L * (n - 1);
        int s0, s1, k;

        s0 = h_side(a, b, q);
        for (k = 0; k < n; k++, q = p, p += 2, s0 = s1) {
                s1 = h_side(a, b, p);
                if (s0 * s1 < 0 && h_side(q, p, a) * h_side(q, p, b) < 0) return 1;
        }
        return 0;
}

/* the loop l goes into e, with a bridge from the nearest point that sees it */
static void h_join(ENT *e, HLOOP *l)
{
        double *d = D(e), *p, r, s, best, from = -1.0;
        int n = e->a, k, at, tries;

        if (!n) { bcopy_((char *) d, (char *) l->p, l->n * 16L); e->a = l->n; return; }
        for (tries = 0; ; tries++) {
                for (k = 0, at = -1, p = d; k < n; k++, p += 2) {
                        r = p[0] - l->p[0]; s = p[1] - l->p[1];
                        r = r * r + s * s;
                        if (r > from && (at < 0 || r < best)) { at = k; best = r; }
                }
                if (at < 0) { from = -1.0; tries = 1000; continue; }    /* (none: the nearest one, then) */
                if (e->b || tries >= 1000) break;                       /* the bridge of a pattern is not seen */
                if (!h_cut(d, n, l->p, d + at + at) && !h_cut(l->p, l->n, l->p, d + at + at)) break;
                from = best;
        }
        p = d + at + at + 2;
        k = n - at - 1;
        d = p + 2L * l->n + 4;
        while (k--) { d[k + k] = p[k + k]; d[k + k + 1] = p[k + k + 1]; }
        bcopy_((char *) p, (char *) l->p, l->n * 16L);
        d = p + 2L * l->n;
        d[0] = l->p[0]; d[1] = l->p[1];
        d[2] = *(double *) ((long) p - 16L); d[3] = *(double *) ((long) p - 8L);        /* p[-2], p[-1]: see edit.c */
        e->a = n + l->n + 2;
        e->c = 1;
}

static char hname[20] = "ANSI31";
static double hscale = 1.0, hangle, hspace = 1.0;
static int hdouble;

/* the box of the text e, as 4 pieces: the lines do not go over it */
static int h_text(ENT *e, PRIM *p)
{
        double w = v_textw(e), h = D(e)[3], g = h * 0.35, co = cos(RAD(D(e)[4])), si = sin(RAD(D(e)[4])), x, y, c[5][2];
        int k;

        for (k = 0; k < 5; k++) {
                x = k == 1 || k == 2 ? w + g : -g; y = k == 2 || k == 3 ? h + g : -g;
                c[k][0] = D(e)[0] + x * co - y * si; c[k][1] = D(e)[1] + x * si + y * co;
        }
        for (k = 0; k < 4; k++, p++) {
                p->arc = 0;
                p->x0 = c[k][0]; p->y0 = c[k][1]; p->x1 = c[k + 1][0]; p->y1 = c[k + 1][1];
        }
        return 4;
}

static ENT *h_make(long pts, int nf)
{
        ENT *e = e_new(T_HATCH, pts * 16L + (nf ? sizeof(HPAT) + nf * (long) sizeof(HFAM) : 0));

        if (e && nf) e->b = 1;
        return e;
}

void c_hatch()
{
        char b[24], *p, style_ = 'N';
        int k, i, j, n, nl, np, nf = 0, solid, user, expl = 0, open_ = 0;
        long rm, tot;
        double *o, sc, an;
        HLOOP *l, *a;
        HPAT *h;
        HFAM *g;
        ENT *e, *first_;

        for (;;) {
                pr("Pattern (? or name/U,style) <%s>: ", hname);
                k = getstr("", b, 24);
                if (k == G_CAN) return;
                if (k == G_NUL) scpy(b, hname, 20);
                if (b[0] == '?') { p_list(); continue; }
                upper(b);
                for (p = b; *p && *p != ','; p++) ;
                if (*p) { *p++ = 0; if (*p) style_ = *p; }
                p = b;
                if (*p == '*') { expl = 1; p++; }
                solid = !scmp(p, "SOLID"); user = !scmp(p, "U");
                if (style_ != 'N' && style_ != 'O' && style_ != 'I') { pr("\nUnknown style.\n"); style_ = 'N'; continue; }
                if (solid || user || (nf = p_read(p, (HFAM *) 0)) > 0) break;
                pr("\nUnknown pattern name %s.\n", p);
                expl = 0;
        }
        scpy(hname, p, 20);
        if (user) {
                pr("\nAngle for crosshatch lines <%a>: ", hangle);
                if (getang("", (double *) 0, &hangle) == G_CAN) return;
                pr("\nSpacing between lines <%f>: ", hspace);
                if (getdist("", (double *) 0, &hspace) == G_CAN) return;
                if (hspace <= 0.0) { pr("\nIt must be positive."); hspace = 1.0; return; }
                pr("\nDouble hatch area? <%s> ", hdouble ? "Y" : "N");
                if ((k = getkw("", "Yes No")) == G_CAN) return;
                if (k > 0) hdouble = k == 1;
                nf = hdouble ? 2 : 1;
        } else if (!solid) {
                pr("\nScale for pattern <%f>: ", hscale);
                if (getdist("", (double *) 0, &hscale) == G_CAN) return;
                if (hscale <= 0.0) { pr("\nIt must be positive."); hscale = 1.0; return; }
                pr("\nAngle for pattern <%a>: ", hangle);
                if (getang("", (double *) 0, &hangle) == G_CAN) return;
        }
        sc = user ? 1.0 : hscale; an = hangle;
        pr("\n");
        if (select_((ENT ***) 0) < 1) return;
        for (i = n = 0; i < nsel; i++) {
                if (n + 4 > MAXPB) { pr("\nToo many segments: at most %d.", MAXPB); return; }
                if (sel[i]->type == T_TEXT || sel[i]->type == T_ATTDEF) n += h_text(sel[i], hpr + n);
                else n += prims(sel[i], hpr + n, MAXPB - n);
        }
        /* the loops, for a moment at the top of the free memory; the areas will grow from under it */
        for (i = 0, tot = 0; i < n; i++) tot += hpr[i].arc ? (int) (hpr[i].a1 / HSTEP) + 2 : 1;
        if (tot > 30000L) { pr("\nThe boundary has too many points."); return; }
        rm = n * (long) sizeof(HLOOP) + tot * 16L + (nf + 2L) * sizeof(HFAM);
        if (!room(rm + tot * 16L + (n / 3 + 1L) * (sizeof(ENT) + 32L) + sizeof(HPAT) + nf * (long) sizeof(HFAM) + 64)) { pr("\n** Out of memory **"); return; }
        l = (HLOOP *) (((long) atop - rm) & ~3L);
        o = (double *) (l + n);
        for (i = nl = 0; i < n; i++) {
                if (hpr[i].arc < 0) continue;
                if ((np = loop1(n, i, o, (int) tot)) < 3) { open_ = 1; continue; }
                l[nl].p = o; l[nl].n = np; l[nl].in = l[nl].used = 0;
                o += np + np; tot -= np;
                nl++;
        }
        if (!nl) { pr("\nThe boundary is not closed."); return; }
        if (open_) pr("\nSome of the lines are not closed: they do not count.");
        for (i = 0; i < nl; i++) for (j = 0; j < nl; j++) if (i != j && h_in(l + i, l + j)) l[i].in++;
        for (i = 0; i < nl; i++) {
                if ((style_ == 'I' && l[i].in) || (style_ == 'O' && l[i].in > 1)) l[i].used = 1;
                h_turn(l + i);
        }
        g = (HFAM *) o;
        if (user) { p_fam(g, 0.0, hspace); p_fam(g + 1, 90.0, hspace); }
        else if (!solid && p_read(hname, g) != nf) return;
        first_ = 0;
        for (;;) {
                /* a pattern has all the loops; SOLID, one that is an outside, and its holes */
                for (a = 0, i = 0; i < nl; i++) if (!l[i].used && !(l[i].in & 1) && (!a || l[i].x < a->x)) a = l + i;
                if (!a) break;
                for (j = 0, i = np = 0; i < nl; i++) {
                        if (l[i].used) continue;
                        if (l + i != a && solid && (l[i].in != a->in + 1 || !h_in(l + i, a))) continue;
                        l[i].used = 2;
                        np += l[i].n + 2;
                        j++;
                }
                np -= 2;
                if (np > h_max()) { pr("\nThe boundary has %d points: at most %d.", np, h_max()); return; }
                if (!(e = h_make((long) np, nf))) return;
                if (!first_) first_ = e;
                h_join(e, a);
                a->used = 1;
                while (--j) {                   /* from left to right: so there is always a point that sees it */
                        for (a = 0, i = 0; i < nl; i++) if (l[i].used == 2 && (!a || l[i].x < a->x)) a = l + i;
                        h_join(e, a);
                        a->used = 1;
                }
                if (nf) {
                        h = HP(e);
                        scpy(h->name, hname, 20);
                        h->sc = sc; h->ang = an; h->nf = nf;
                        bcopy_((char *) (h + 1), (char *) g, nf * (long) sizeof(HFAM));
                }
        }
        for (e = first_, o = (double *) aend; e && (char *) e < (char *) o; e = NEXT(e)) if (expl) h_explode(e, 0); else e_show(e);
}
