/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * edit.c - the commands that change what is drawn
 *
 * Nothing is changed in its place: what is edited dies and a copy of it, already
 * changed, is born, so U is only a number (db.c). */
#include "cad.h"

/* the selected i-th one is now n: it is on the screen in place of the old one */
void ed_put(int i, ENT *n)
{
        e_kill(sel[i]);
        sel[i] = n;
        e_show(n);
}

static int ed_base(char *q, double *b)
{
        if (select_((ENT ***) 0) < 1) return 0;
        return getpt(q, (double *) 0, b) == G_PT;
}

static void ed_all(TR *t, int keep)
{
        int i;
        ENT *n;

        for (i = 0; i < nsel; i++) {
                if (!(n = e_dup(sel[i]))) return;
                xform(n, t);
                if (keep) e_show(n); else ed_put(i, n);
                if (u_key()) return;
        }
}

ui ooplev;                      /* what OOPS brings back: erased by this command */
void c_erase()
{
        int i;

        if (select_((ENT ***) 0) < 1) return;
        for (i = 0; i < nsel; i++) e_kill(sel[i]);
        ooplev = ulev;
}

void c_oops()
{
        ENT *e, *n;
        char *end = aend;
        ui l = ooplev;

        if (!l || l > ulev) return;
        for (e = (ENT *) arena; (char *) e < end; e = NEXT(e)) {
                if (!e->type || e->type == T_BLOCK || e->died != l || e->born >= l) continue;
                if (!(n = e_dup(e))) return;
                e_show(n);
        }
        ooplev = 0;
}

static void ed_move(int copy)
{
        double b[3], p[3];
        TR t;
        int k, mult = 0;

        if (select_((ENT ***) 0) < 1) return;
        k = getpt(copy ? "\n<Base point or displacement>/Multiple: " : "\nBase point or displacement: ", (double *) 0, b);
        if (copy && k == G_STR && kw("Multiple")) {
                mult = 1;
                k = getpt("\nBase point: ", (double *) 0, b);
        }
        if (k != G_PT) return;
        do {
                k = getpt("\nSecond point of displacement: ", b, p);
                if (k == G_NUL && !mult) tr_move(&t, b[0], b[1]);
                else if (k != G_PT) return;
                else tr_move(&t, p[0] - b[0], p[1] - b[1]);
                ed_all(&t, copy);
        } while (mult);
}
void c_move() { ed_move(0); }
void c_copy() { ed_move(1); }

void c_rotate()
{
        double b[3], a, r;
        TR t;
        int k;

        if (!ed_base("\nBase point: ", b)) return;
        k = getang("\n<Rotation angle>/Reference: ", b, &a);
        if (k == G_STR && kw("Reference")) {
                r = 0.0;
                if (getang("\nReference angle <0>: ", (double *) 0, &r) == G_CAN) return;
                k = getang("\nNew angle: ", b, &a);
                a -= r;
        }
        if (k != G_PT) return;
        tr_rot(&t, b[0], b[1], a);
        ed_all(&t, 0);
}

void c_scale()
{
        double b[3], a, r;
        TR t;
        int k;

        if (!ed_base("\nBase point: ", b)) return;
        k = getdist("\n<Scale factor>/Reference: ", b, &a);
        if (k == G_STR && kw("Reference")) {
                r = 1.0;
                if (getdist("\nReference length <1>: ", (double *) 0, &r) == G_CAN || r <= 0.0) return;
                k = getdist("\nNew length: ", b, &a);
                a /= r;
        }
        if (k != G_PT) return;
        if (a <= 0.0) { pr("\nValue must be positive and nonzero."); return; }
        tr_scale(&t, b[0], b[1], a);
        ed_all(&t, 0);
}

void c_mirror()
{
        double p[3], q[3];
        TR t;
        int k;

        if (!ed_base("\nFirst point of mirror line: ", p)) return;
        if (getpt("\nSecond point: ", p, q) != G_PT) return;
        if (p[0] == q[0] && p[1] == q[1]) return;
        if ((k = getkw("\nDelete old objects? <N> ", "Yes No")) == G_CAN) return;
        tr_mirror(&t, p, q);
        ed_all(&t, k != 1);
}

/* ---- STRETCH: the points inside the window move */
static double stx, sty_, stw[4];
static int stp(double *p)
{
        if (p[0] < stw[0] || p[0] > stw[2] || p[1] < stw[1] || p[1] > stw[3]) return 0;
        p[0] += stx; p[1] += sty_;
        return 1;
}

void c_stretch()
{
        double b[3], p[3], *d, q[2], m[2], h;
        int i, k, n;
        ENT *e;
        VERT *v;
        PRIM a;
        TR t;

        pr("\nSelect objects to stretch by window...");
        wasx = 0;
        winp[0] = winp[1] = -1e30; winp[2] = winp[3] = 1e30;
        if (select_((ENT ***) 0) < 1) return;
        for (i = 0; i < 4; i++) stw[i] = winp[i];
        if (getpt("\nBase point: ", (double *) 0, b) != G_PT) return;
        if (getpt("\nNew point: ", b, p) != G_PT) return;
        stx = p[0] - b[0]; sty_ = p[1] - b[1];
        tr_move(&t, stx, sty_);
        for (i = 0; i < nsel; i++) {
                if (!(e = e_dup(sel[i]))) return;
                d = D(e);
                n = 0;
                switch (e->type) {
                case T_LINE: n = stp(d); n += stp(d + 3); break;
                case T_SOLID: case T_FACE: for (k = 0; k < 4; k++) n += stp(d + 3 * k); break;
                case T_HATCH:
                        for (k = 0; k < e->a; k++) n += stp(d + k + k);
                        if (e->b && n == e->a) { HP(e)->x += stx; HP(e)->y += sty_; }
                        break;
                case T_PLINE: for (v = V(e), k = 0; k < e->a; k++, v++) n += stp(&v->x); break;
                case T_ARC:
                        q[0] = d[0] + d[3] * cos(RAD(d[4])); q[1] = d[1] + d[3] * sin(RAD(d[4]));
                        m[0] = d[0] + d[3] * cos(RAD(d[5])); m[1] = d[1] + d[3] * sin(RAD(d[5]));
                        h = tan(RAD(norm(d[5] - d[4]) / 4.0));
                        n = stp(q); n += stp(m);
                        if (n == 2) { d[0] += stx; d[1] += sty_; }
                        else if (n) {           /* the same bulge between the new ends */
                                bulge2arc(q[0], q[1], m[0], m[1], h, &a);
                                d[0] = a.cx; d[1] = a.cy; d[3] = a.r;
                                d[4] = a.a0; d[5] = norm(a.a0 + a.a1);
                        }
                        break;
                case T_DIM: n = dm_stretch(e, stp, &t); break;
                default:
                        q[0] = d[0]; q[1] = d[1];
                        if ((n = stp(q)) != 0) xform(e, &t);
                }
                if (n) ed_put(i, e); else e_drop(e);
        }
}

/* ---- ARRAY */
void c_array()
{
        double p[3], q[3], b[3], dr = 0.0, dc = 0.0, an = 360.0, st;
        int k, nr = 1, nc = 1, i, j, m, n0, rot;
        TR t, t2;
        ENT *e;

        if ((n0 = select_((ENT ***) 0)) < 1) return;
        k = getkw("\nRectangular or Polar array (R/P): ", "Rectangular Polar");
        if (k == 1) {
                if (getint("\nNumber of rows (---) <1>: ", &nr) == G_CAN) return;
                if (getint("\nNumber of columns (|||) <1>: ", &nc) == G_CAN) return;
                if (nr < 1 || nc < 1 || (nr == 1 && nc == 1)) { pr("\nOne-element array, nothing to do."); return; }
                if (nr > 1) {
                        k = getln("\nUnit cell or distance between rows (---): ", 0, (double *) 0, p);
                        if (k == G_STR && isnum(ibuf)) { char *s = ibuf; dr = str2d(&s); }
                        else {
                                if (k == G_STR && parsept(ibuf, p)) k = G_PT;
                                if (k != G_PT || getrect("\nOther corner: ", p, q) != G_PT) return;
                                dr = q[1] - p[1]; dc = q[0] - p[0];
                        }
                }
                if (nc > 1 && dc == 0.0 && getdist("\nDistance between columns (|||): ", (double *) 0, &dc) != G_PT) return;
                for (i = 0; i < nr; i++) for (j = 0; j < nc; j++) {
                        if (!i && !j) continue;
                        tr_move(&t, j * dc, i * dr);
                        ed_all(&t, 1);
                        if (cancelled) return;
                }
                return;
        }
        if (k != 2) return;
        if (getpt("\nCenter point of array: ", (double *) 0, p) != G_PT) return;
        nr = 0;
        if (getint("\nNumber of items: ", &nr) != G_PT || nr < 2) return;
        if (getang("\nAngle to fill (+=ccw, -=cw) <360>: ", p, &an) == G_CAN || an == 0.0) return;
        if ((k = getkw("\nRotate objects as they are copied? <Y> ", "Yes No")) == G_CAN) return;
        rot = k != 2;
        st = fabs(an) >= 360.0 ? an / nr : an / (nr - 1);
        for (i = 1; i < nr; i++) {
                tr_rot(&t, p[0], p[1], st * i);
                if (rot) ed_all(&t, 1);
                else for (m = 0; m < nsel; m++) {       /* only its first point turns */
                        if (!(e = e_dup(sel[m]))) return;
                        b[0] = D(e)[0]; b[1] = D(e)[1];
                        q[0] = t.a * b[0] + t.b * b[1] + t.tx; q[1] = t.c * b[0] + t.d * b[1] + t.ty;
                        tr_move(&t2, q[0] - b[0], q[1] - b[1]);
                        xform(e, &t2);
                        e_show(e);
                }
                if (cancelled) return;
        }
}

/* ---- a line, arc, circle or polyline as a way with a length: position u, where the
 * whole part is the piece and the rest how much of it (0 to og_n) */
static int og_n, og_closed;

static int og_open(ENT *e)
{
        og_closed = 0;
        og_n = 1;
        switch (e->type) {
        case T_LINE: case T_ARC: return 1;
        case T_CIRCLE: og_closed = 1; return 1;
        case T_PLINE:
                if (e->b & 16 || e->a < 2) return 0;
                og_closed = e->b & 1;
                og_n = og_closed ? e->a : e->a - 1;
                return 1;
        }
        return 0;
}

/* piece k. The result: 1 it goes the other way round (from its end) */
static int og_seg(ENT *e, int k, PRIM *p)
{
        VERT *v, *w;
        double *d = D(e);

        if (e->type != T_PLINE) { prims(e, p, 1); return 0; }
        v = V(e) + k;
        w = k + 1 == e->a ? V(e) : v + 1;
        if (v->bu != 0.0) { bulge2arc(v->x, v->y, w->x, w->y, v->bu, p); return v->bu < 0.0; }
        p->arc = 0;
        p->x0 = v->x; p->y0 = v->y; p->x1 = w->x; p->y1 = w->y;
        return 0;
}

static void og_pt(ENT *e, double u, double *q)
{
        PRIM p;
        int k = (int) u, rev;
        double f;

        if (k >= og_n) k = og_closed ? k - og_n : og_n - 1;
        f = u - (int) u;
        if (!og_closed && u >= og_n) f = 1.0;
        rev = og_seg(e, k, &p);
        if (p.arc) {
                f = RAD(p.a0 + p.a1 * (rev ? 1.0 - f : f));
                q[0] = p.cx + p.r * cos(f); q[1] = p.cy + p.r * sin(f);
        } else {
                q[0] = p.x0 + f * (p.x1 - p.x0); q[1] = p.y0 + f * (p.y1 - p.y0);
        }
}

/* where in piece p is the point */
static double og_frac(PRIM *p, int rev, double x, double y)
{
        double dx, dy, l;

        if (p->arc) {
                l = norm(ang(x - p->cx, y - p->cy) - p->a0);
                if (l > p->a1) l = l - p->a1 > 360.0 - l ? 0.0 : p->a1;
                l /= p->a1;
        } else {
                dx = p->x1 - p->x0; dy = p->y1 - p->y0;
                l = dx * dx + dy * dy;
                if (l == 0.0) return 0.0;
                l = ((x - p->x0) * dx + (y - p->y0) * dy) / l;
                l = l < 0.0 ? 0.0 : l > 1.0 ? 1.0 : l;
        }
        return rev ? 1.0 - l : l;
}

static double og_u(ENT *e, double *pt)
{
        PRIM p;
        double q[2], d, best = 1e30, u = 0.0;
        int k, rev;

        for (k = 0; k < og_n; k++) {
                rev = og_seg(e, k, &p);
                d = nearest(&p, pt[0], pt[1], q);
                if (d < best) { best = d; u = k + og_frac(&p, rev, q[0], q[1]); }
        }
        return u;
}

/* a new one, as e from u0 to u1 (u1 can be after the start in a closed one) */
static ENT *og_piece(ENT *e, double u0, double u1)
{
        ENT *n;
        double *d = D(e), *o, q[2], f0, f1, w;
        VERT *v, *s;
        int k, k1, c;

        if (u1 - u0 < 1e-9) return 0;
        switch (e->type) {
        case T_LINE:
                if (!(n = e_dup(e))) return 0;
                o = D(n);
                for (k = 0; k < 3; k++) {
                        if (u0 > 0.0) o[k] = d[k] + u0 * (d[k + 3] - d[k]);
                        if (u1 < 1.0) o[k + 3] = d[k] + u1 * (d[k + 3] - d[k]);
                }
                return n;
        case T_ARC: case T_CIRCLE:
                if (!(n = e_new(T_ARC, 48L))) return 0;
                e_like(n, e);
                o = D(n);
                for (k = 0; k < 4; k++) o[k] = d[k];
                w = e->type == T_CIRCLE ? 360.0 : norm(d[5] - d[4]);
                f0 = e->type == T_CIRCLE ? 0.0 : d[4];
                o[4] = norm(f0 + u0 * w);
                o[5] = u1 == 1.0 && e->type == T_ARC ? d[5] : norm(f0 + u1 * w);
                return n;
        }
        k = (int) u0;                           /* polyline */
        k1 = (int) u1;
        if (u1 == k1) k1--;
        if (!(n = e_new(T_PLINE, (k1 - k + 2) * (long) sizeof(VERT)))) return 0;
        e_like(n, e);
        n->b = e->b & ~1;
        n->a = k1 - k + 2;
        s = V(n);
        for (c = k; c <= k1; c++, s++) {
                v = V(e) + (c >= og_n ? c - og_n : c);
                *s = *v;
                f0 = c == k ? u0 - k : 0.0;
                f1 = c == k1 ? u1 - k1 : 1.0;
                if (f0 > 0.0) { og_pt(e, (double) (c >= og_n ? c - og_n : c) + f0, q); s->x = q[0]; s->y = q[1]; }
                w = (double) v->w1 - (double) v->w0;
                s->w0 = v->w0 + w * f0; s->w1 = v->w0 + w * f1;
                if (v->bu != 0.0 && f1 - f0 < 1.0) s->bu = tan((f1 - f0) * atan(v->bu));
        }
        *s = *(VERT *) ((long) s - (long) sizeof(VERT));       /* (GCC with int of 16 bits spoils s[-1]) */
        s->bu = 0.0;
        w = u1 > og_n ? u1 - og_n : u1;
        og_pt(e, w, q);
        s->x = q[0]; s->y = q[1];
        return n;
}

/* what is left of e without the part u0-u1 */
static void og_cut(ENT *e, double u0, double u1)
{
        ENT *a = 0, *b = 0;

        if (og_closed) {
                if (u1 < u0) u1 += og_n;
                if (u1 - u0 >= og_n) return;
                if (u1 >= og_n) a = og_piece(e, u1 - og_n, u0);
                else a = og_piece(e, u1, u0 + og_n);
        } else {
                if (u0 > 1e-9) a = og_piece(e, 0.0, u0);
                if (u1 < og_n - 1e-9) b = og_piece(e, u1, (double) og_n);
        }
        e_kill(e);
        if (a) e_show(a);
        if (b) e_show(b);
}

void c_break()
{
        double p[3], q[3], u, w;
        ENT *e;
        int k;

        if (!(e = pickone("\nSelect object: ", p))) return;
        if (!og_open(e)) { pr("\nCannot break that entity."); return; }
        k = getpt("\nEnter second point (or F for first point): ", (double *) 0, q);
        if (k == G_STR && kw("First")) {
                if (getpt("\nEnter first point: ", (double *) 0, p) != G_PT) return;
                k = getpt("\nEnter second point: ", (double *) 0, q);
        }
        if (k != G_PT) return;                  /* (@ is the first one) */
        u = og_u(e, p); w = og_u(e, q);
        if (og_closed) {
                if (fabs(u - w) < 1e-9) { pr("\nIt must be broken at two points."); return; }
        } else if (w < u) { double t = u; u = w; w = t; }
        og_cut(e, u, w);
}

/* ---- TRIM and EXTEND */
#define MAXCE MAXPB
#define ce pbuf
static int nce;

static int ed_edges(char *q)
{
        int i;

        pr(q);
        if (select_((ENT ***) 0) < 1) return 0;
        for (i = nce = 0; i < nsel && nce < MAXCE; i++) nce += prims(sel[i], ce + nce, MAXCE - nce);
        return nce;
}

void c_trim()
{
        double p[3], o[4], u, c, lo, hi, mn, mx_;
        ENT *e;
        PRIM s;
        int i, j, k, rev, any;

        if (!ed_edges("\nSelect cutting edge(s)...")) return;
        while ((e = pickone("\nSelect object to trim: ", p)) != 0) {
                if (!og_open(e)) { pr("\nCannot trim this entity."); continue; }
                u = og_u(e, p);
                lo = -1.0; hi = 1e9;
                mn = 1e9; mx_ = -1.0;
                any = 0;
                for (k = 0; k < og_n; k++) {
                        rev = og_seg(e, k, &s);
                        for (i = 0; i < nce; i++) for (j = isect(&s, ce + i, o, 0) - 1; j >= 0; j--) {
                                c = k + og_frac(&s, rev, o[j + j], o[j + j + 1]);
                                if (!og_closed && (c < 1e-7 || c > og_n - 1e-7)) continue;
                                any = 1;
                                if (c <= u && c > lo) lo = c;
                                if (c > u && c < hi) hi = c;
                                if (c < mn) mn = c;
                                if (c > mx_) mx_ = c;
                        }
                }
                if (!any) { pr("\nEntity does not intersect an edge."); continue; }
                if (og_closed) {
                        if (mx_ - mn < 1e-7) { pr("\nCircle must intersect twice."); continue; }
                        if (lo < 0.0) lo = mx_;
                        if (hi > 1e8) hi = mn;
                } else {
                        if (lo < 0.0) lo = 0.0;
                        if (hi > 1e8) hi = og_n;
                }
                og_cut(e, lo, hi);
        }
}

void c_extend()
{
        double p[3], o[4], u, t, best, q[2], dx, dy, l, *d;
        ENT *e, *n;
        PRIM s;
        VERT *v;
        int i, j, k, end, rev;

        if (!ed_edges("\nSelect boundary edge(s)...")) return;
        while ((e = pickone("\nSelect object to extend: ", p)) != 0) {
                if (!og_open(e) || og_closed) { pr("\nCannot extend this entity."); continue; }
                u = og_u(e, p);
                end = u > og_n / 2.0;
                k = end ? og_n - 1 : 0;
                rev = og_seg(e, k, &s);
                if (s.arc && e->type == T_PLINE) { pr("\nCannot extend this entity."); continue; }
                best = 1e30;
                for (i = 0; i < nce; i++) for (j = isect(&s, ce + i, o, 1) - 1; j >= 0; j--) {
                        if (s.arc) {
                                t = ang(o[j + j] - s.cx, o[j + j + 1] - s.cy);
                                t = end ? norm(t - s.a0 - s.a1) : norm(s.a0 - t);
                                if (t < 1e-6 || t > 360.0 - s.a1 - 1e-6) continue;
                        } else {
                                dx = s.x1 - s.x0; dy = s.y1 - s.y0;
                                l = dx * dx + dy * dy;
                                t = ((o[j + j] - s.x0) * dx + (o[j + j + 1] - s.y0) * dy) / l;
                                t = end ? t - 1.0 : -t;
                                if (t < 1e-9) continue;
                        }
                        if (t < best) { best = t; q[0] = o[j + j]; q[1] = o[j + j + 1]; }
                }
                if (best > 1e29) { pr("\nEntity does not intersect an edge."); continue; }
                if (!(n = e_dup(e))) return;
                d = D(n);
                if (e->type == T_LINE) { d[end * 3] = q[0]; d[end * 3 + 1] = q[1]; }
                else if (e->type == T_ARC) d[4 + end] = ang(q[0] - s.cx, q[1] - s.cy);
                else { v = V(n) + (end ? n->a - 1 : 0); v->x = q[0]; v->y = q[1]; }
                e_kill(e);
                e_show(n);
        }
}

/* ---- FILLET and CHAMFER */
double filrad = 0.0, chama = 0.0, chamb = 0.0;

/* e ends at f now, on the side where it was not picked. 0 = it is not a line or arc */
static ENT *ed_endat(ENT *e, double *pt, double *f)
{
        ENT *n;
        double *d, a, b, u, w;
        int k;

        if (e->type != T_LINE && e->type != T_ARC) return 0;
        if (!(n = e_dup(e))) return 0;
        d = D(n);
        if (e->type == T_LINE) {
                a = (d[0] - f[0]) * (pt[0] - f[0]) + (d[1] - f[1]) * (pt[1] - f[1]);
                b = (d[3] - f[0]) * (pt[0] - f[0]) + (d[4] - f[1]) * (pt[1] - f[1]);
                k = a > b ? 3 : 0;              /* the other one stays */
                d[k] = f[0]; d[k + 1] = f[1];
        } else {
                w = norm(d[5] - d[4]);
                u = norm(ang(f[0] - d[0], f[1] - d[1]) - d[4]);
                a = norm(ang(pt[0] - d[0], pt[1] - d[1]) - d[4]);
                if (u <= w) k = a < u ? 5 : 4;
                else k = u - w < 360.0 - u ? 5 : 4;
                d[k] = norm(u + D(e)[4]);
        }
        return n;
}

/* the corners of a polyline: round (d1 = radius) or cut */
static void ed_corners(ENT *e, int cham, double d1, double d2)
{
        ENT *n;
        VERT *v, *s, *a, *b;
        double ux, uy, wx, wy, l1, l2, c, t1, t2, half, x;
        int k, m, cnt = 0;

        if (e->type != T_PLINE || e->b & 16 || d1 <= 0.0) return;
        m = e->a;
        if (!(n = e_new(T_PLINE, m * 2L * sizeof(VERT)))) return;
        e_like(n, e);
        n->b = e->b;
        s = V(n);
        for (k = 0; k < m; k++) {
                v = V(e) + k;
                *s++ = *v;
                if (!(e->b & 1) && (k == 0 || k == m - 1)) continue;
                a = k ? v - 1 : V(e) + m - 1;
                b = k == m - 1 ? V(e) : v + 1;
                if (a->bu != 0.0 || v->bu != 0.0) continue;
                ux = a->x - v->x; uy = a->y - v->y; wx = b->x - v->x; wy = b->y - v->y;
                l1 = hyp(ux, uy); l2 = hyp(wx, wy);
                if (l1 == 0.0 || l2 == 0.0) continue;
                ux /= l1; uy /= l1; wx /= l2; wy /= l2;
                c = ux * wx + uy * wy;
                x = ux * wy - uy * wx;
                if (fabs(x) < 1e-9) continue;
                half = atan2(fabs(x), c) / 2.0;         /* half of the angle */
                if (cham) { t1 = d1; t2 = d2; }
                else t1 = t2 = d1 / tan(half);
                if (t1 > l1 || t2 > l2) continue;
                s[-1].x = v->x + ux * t1; s[-1].y = v->y + uy * t1;
                s[-1].bu = 0.0;
                s[-1].w1 = v->w0;
                if (!cham) s[-1].bu = (x > 0.0 ? -1.0 : 1.0) * tan((PI / 2.0 - half) / 2.0);
                *s = *v;
                s->x = v->x + wx * t2; s->y = v->y + wy * t2;
                s++;
                cnt++;
        }
        n->a = s - V(n);
        n->size = (char *) s - (char *) n;
        aend = (char *) s;
        if (!cnt) { e_drop(n); pr("\n0 lines were changed"); return; }
        e_kill(e);
        e_show(n);
        pr(cham ? "\n%d lines were chamfered" : "\n%d lines were filleted", cnt);
}

void c_fillet()
{
        double a[3], b[3], c[2], f[2], g[2], o[4], a0, da;
        ENT *e, *h, *n, *m, *r;
        PRIM p, q;
        int k;

        e = pickone("Polyline/Radius/<Select two objects>: ", a);
        if (!e) {
                if (!ibuf[0] || cancelled) return;
                k = kw("Polyline Radius");
                if (k == 2) {
                        pr("\nEnter fillet radius <%f>: ", filrad);
                        getdist("", (double *) 0, &filrad);
                } else if (k == 1 && (e = pickone("\nSelect 2D polyline: ", a)) != 0) ed_corners(e, 0, filrad, 0.0);
                return;
        }
        if (!(h = pickone("\nSelect second object: ", b)) || h == e) return;
        if (prim1(e, a, &p) < 0 || prim1(h, b, &q) < 0) return;
        if (e->type == T_PLINE || h->type == T_PLINE) { pr("\nUse the Polyline option for a polyline."); return; }
        if (filrad <= 0.0) {
                if ((k = isect(&p, &q, o, 3)) == 0) { pr("\nEntities do not meet."); return; }
                if (k == 2 && hyp(o[2] - a[0], o[3] - a[1]) < hyp(o[0] - a[0], o[1] - a[1])) { o[0] = o[2]; o[1] = o[3]; }
                f[0] = g[0] = o[0]; f[1] = g[1] = o[1];
        } else {
                if (!tanc(&p, a, &q, b, filrad, c)) { pr("\nNo valid fillet with radius %f", filrad); return; }
                footof(&p, c, f);
                footof(&q, c, g);
        }
        n = ed_endat(e, a, f);
        m = ed_endat(h, b, g);
        if (n) { e_kill(e); e_show(n); }
        if (m) { e_kill(h); e_show(m); }
        if (filrad <= 0.0) return;
        a0 = ang(f[0] - c[0], f[1] - c[1]);
        da = norm(ang(g[0] - c[0], g[1] - c[1]) - a0);
        if (da > 180.0) { a0 = norm(a0 + da); da = 360.0 - da; }
        if ((r = mkarc(c[0], c[1], filrad, a0, da)) != 0) {
                if (e->lay == h->lay) e_like(r, e);
                e_show(r);
        }
}

void c_chamfer()
{
        double a[3], b[3], o[4], f[2], g[2], l;
        ENT *e, *h, *n, *m;
        PRIM p, q;
        int k;

        e = pickone("Polyline/Distances/<Select first line>: ", a);
        if (!e) {
                if (!ibuf[0] || cancelled) return;
                k = kw("Polyline Distances");
                if (k == 2) {
                        pr("\nEnter first chamfer distance <%f>: ", chama);
                        k = getdist("", (double *) 0, &chama);
                        if (k == G_CAN) return;
                        if (k == G_PT) chamb = chama;
                        pr("\nEnter second chamfer distance <%f>: ", chamb);
                        getdist("", (double *) 0, &chamb);
                } else if (k == 1 && (e = pickone("\nSelect 2D polyline: ", a)) != 0) ed_corners(e, 1, chama, chamb);
                return;
        }
        if (!(h = pickone("\nSelect second line: ", b)) || h == e) return;
        if (e->type != T_LINE || h->type != T_LINE) { pr("\nChamfer requires 2 lines."); return; }
        prim1(e, a, &p); prim1(h, b, &q);
        if (!isect(&p, &q, o, 3)) { pr("\nLines are parallel"); return; }
        l = hyp(a[0] - o[0], a[1] - o[1]);
        if (l == 0.0) return;
        f[0] = o[0] + chama * (a[0] - o[0]) / l; f[1] = o[1] + chama * (a[1] - o[1]) / l;
        footof(&p, f, f);                       /* (it was not picked exactly on it) */
        l = hyp(b[0] - o[0], b[1] - o[1]);
        if (l == 0.0) return;
        g[0] = o[0] + chamb * (b[0] - o[0]) / l; g[1] = o[1] + chamb * (b[1] - o[1]) / l;
        footof(&q, g, g);
        n = ed_endat(e, a, f);
        m = ed_endat(h, b, g);
        if (!n || !m) return;
        e_kill(e); e_show(n);
        e_kill(h); e_show(m);
        if (hyp(f[0] - g[0], f[1] - g[1]) > 1e-9) {
                if (!(n = e_line(f[0], f[1], g[0], g[1]))) return;
                if (e->lay == h->lay) e_like(n, e);
                e_show(n);
        }
}

/* ---- OFFSET */
static double ofd;
static double ed_side(PRIM *p, int rev, double *q)      /* > 0: q is to its left */
{
        double s;

        if (p->arc) s = p->r - hyp(q[0] - p->cx, q[1] - p->cy);
        else s = (p->x1 - p->x0) * (q[1] - p->y0) - (p->y1 - p->y0) * (q[0] - p->x0);
        return rev ? -s : s;
}

/* piece p, moved r to the left of its direction. 0 = nothing is left of it */
static int ed_shift(PRIM *p, int rev, double r)
{
        double dx, dy, l;

        if (p->arc) {
                l = rev ? p->r + r : p->r - r;
                if (l <= 0.0) return 0;
                p->x0 = p->cx + (p->x0 - p->cx) * l / p->r; p->y0 = p->cy + (p->y0 - p->cy) * l / p->r;
                p->x1 = p->cx + (p->x1 - p->cx) * l / p->r; p->y1 = p->cy + (p->y1 - p->cy) * l / p->r;
                p->r = l;
                return 1;
        }
        dx = p->x1 - p->x0; dy = p->y1 - p->y0;
        l = hyp(dx, dy);
        if (l == 0.0) return 0;
        dx = dx / l * r; dy = dy / l * r;
        p->x0 -= dy; p->x1 -= dy; p->y0 += dx; p->y1 += dx;
        return 1;
}

static ENT *ed_offset(ENT *e, double r)
{
        ENT *n = e_dup(e);
        PRIM p, q;
        double *d, o[4];
        VERT *v;
        int k, m, rp, rq, h, j;

        if (!n) return 0;
        d = D(n);
        if (e->type != T_PLINE) {
                og_seg(e, 0, &p);
                if (!ed_shift(&p, 0, r)) { e_drop(n); return 0; }
                if (p.arc) d[3] = p.r;
                else { d[0] = p.x0; d[1] = p.y0; d[3] = p.x1; d[4] = p.y1; }
                return n;
        }
        m = e->a;
        v = V(n);
        for (k = 0; k < m; k++, v++) {          /* each vertex: where its two pieces meet */
                j = k ? k - 1 : og_closed ? m - 1 : -1;
                h = k < og_n ? k : -1;
                if (j >= 0) { rp = og_seg(e, j, &p); if (!ed_shift(&p, rp, r)) { e_drop(n); return 0; } }
                if (h >= 0) { rq = og_seg(e, h, &q); if (!ed_shift(&q, rq, r)) { e_drop(n); return 0; } }
                if (j < 0) { v->x = q.x0; v->y = q.y0; continue; }
                if (h < 0) { v->x = p.x1; v->y = p.y1; continue; }
                /* (x0, y0 is always the first vertex: bulge2arc) */
                rp = isect(&p, &q, o, 3);
                if (rp == 2 && hyp(o[2] - q.x0, o[3] - q.y0) < hyp(o[0] - q.x0, o[1] - q.y0)) { o[0] = o[2]; o[1] = o[3]; }
                if (!rp) { o[0] = q.x0; o[1] = q.y0; }
                v->x = o[0]; v->y = o[1];
        }
        v = V(n);
        for (k = 0; k < og_n; k++) {            /* the arcs keep their centre */
                if (v[k].bu == 0.0) continue;
                rp = og_seg(e, k, &p);
                h = k + 1 == m ? 0 : k + 1;
                o[0] = ang(v[k].x - p.cx, v[k].y - p.cy);
                o[1] = ang(v[h].x - p.cx, v[h].y - p.cy);
                v[k].bu = rp ? -tan(RAD(norm(o[0] - o[1]) / 4.0)) : tan(RAD(norm(o[1] - o[0]) / 4.0));
        }
        return n;
}

void c_offset()
{
        double p[3], q[3], b[3], r;
        ENT *e, *n;
        PRIM s;
        int k, thru = ofd <= 0.0, rev;

        if (thru) pr("Offset distance or Through <Through>: ");
        else pr("Offset distance or Through <%f>: ", ofd);
        k = getdist("", (double *) 0, &r);
        if (k == G_CAN) return;
        if (k == G_STR) { if (!kw("Through")) return; thru = 1; ofd = 0.0; }
        if (k == G_PT) { if (r <= 0.0) { pr("\nValue must be positive and nonzero."); return; } ofd = r; thru = 0; }
        while ((e = pickone("\nSelect object to offset: ", p)) != 0) {
                if (!og_open(e)) { pr("\nCannot offset that entity."); continue; }
                if (getpt(thru ? "\nThrough point: " : "\nSide to offset? ", (double *) 0, q) != G_PT) return;
                k = (int) og_u(e, q);
                if (k >= og_n) k = og_n - 1;
                rev = og_seg(e, k, &s);
                r = ofd;
                if (thru) {
                        footof(&s, q, b);
                        r = hyp(q[0] - b[0], q[1] - b[1]);
                }
                if (r == 0.0) continue;
                if (ed_side(&s, rev, q) < 0.0) r = -r;
                if (!(n = ed_offset(e, r))) { pr("\nNo parallel curve at that offset."); continue; }
                e_show(n);
        }
}

/* ---- EXPLODE */
static void ed_expblk(ENT *e)
{
        ENT *b = block[e->a].e, *r, *end, *n;
        double *d = D(e), o[2], x[2], y[2];
        TR t1, t2, t3, t4, t5;

        if (!b) return;
        if (e->b > 1 || e->c > 1 || fabs(fabs(d[3]) - fabs(d[4])) > 1e-9 * fabs(d[3])) {
                pr("\nX, Y, and Z scale factors must be equal, and MINSERT cannot be exploded.");
                return;
        }
        o[0] = o[1] = x[1] = y[0] = 0.0;
        x[0] = y[1] = 1.0;
        tr_move(&t1, -D(b)[0], -D(b)[1]);
        tr_scale(&t2, 0.0, 0.0, fabs(d[3]));
        tr_rot(&t4, 0.0, 0.0, d[6]);
        tr_move(&t5, d[0], d[1]);
        end = NEXT(b);
        for (r = (ENT *) (D(b) + 3); r < end; r = NEXT(r)) {
                if (!r->type) continue;
                if (!(n = e_dup(r))) return;
                xform(n, &t1);
                if (t2.s != 1.0) xform(n, &t2);
                if (d[3] < 0.0) { tr_mirror(&t3, o, y); xform(n, &t3); }
                if (d[4] < 0.0) { tr_mirror(&t3, o, x); xform(n, &t3); }
                if (d[6] != 0.0) xform(n, &t4);
                xform(n, &t5);
                if (n->col == 255) n->col = e->col;
                if (n->lt == 255) n->lt = e->lt;
                e_show(n);
                if (cancelled) return;
        }
        e_kill(e);
}

void c_explode()
{
        double p[3];
        ENT *e, *n;
        PRIM s;
        int k;

        if (!(e = pickone("Select block reference, polyline, dimension, or hatch: ", p))) return;
        if (e->type == T_INSERT) { ed_expblk(e); return; }
        if (e->type == T_HATCH) { h_explode(e, 1); return; }
        if (e->type == T_DIM) {
                ENT *in;
                for (in = DIM0(e); in < NEXT(e); in = NEXT(in)) {
                        if (!(n = e_dup(in))) return;
                        dm_free(n, e);
                        e_show(n);
                }
                e_kill(e);
                return;
        }
        if (e->type != T_PLINE || !og_open(e)) { pr("\nCannot explode that entity."); return; }
        for (k = 0; k < og_n; k++) {
                og_seg(e, k, &s);
                if (s.arc) n = mkarc(s.cx, s.cy, s.r, s.a0, s.a1);
                else n = e_line(s.x0, s.y0, s.x1, s.y1);
                if (!n) return;
                e_like(n, e);
                e_show(n);
        }
        if (V(e)->w0 != 0.0) pr("\nExploding this polyline has lost width information.");
        e_kill(e);
}

/* ---- DIVIDE and MEASURE */
static double og_len(ENT *e, int k)
{
        PRIM p;

        og_seg(e, k, &p);
        return p.arc ? p.r * RAD(p.a1) : hyp(p.x1 - p.x0, p.y1 - p.y0);
}

static void ed_marks(ENT *e, double st, int n, double from)
{
        int k = 0;
        double l = og_len(e, 0), at = from, q[2];
        ENT *m;

        while (n-- > 0) {
                at += st;
                while (at > l && k < og_n - 1) { at -= l; l = og_len(e, ++k); }
                if (at > l * 1.000001) return;
                og_pt(e, k + at / l, q);
                if (!(m = e_new(T_POINT, 24L))) return;
                D(m)[0] = q[0]; D(m)[1] = q[1];
                e_show(m);
                if (u_key()) return;
        }
}

static double og_total(ENT *e)
{
        double t = 0.0;
        int k;

        for (k = 0; k < og_n; k++) t += og_len(e, k);
        return t;
}

void c_divide()
{
        double p[3];
        int n = 0;
        ENT *e;

        if (!(e = pickone("Select object to divide: ", p))) return;
        if (!og_open(e)) { pr("\nCannot divide that entity."); return; }
        if (getint("\nNumber of segments: ", &n) != G_PT || n < 2) return;
        if (og_closed) ed_marks(e, og_total(e) / n, n, 0.0);
        else ed_marks(e, og_total(e) / n, n - 1, 0.0);
}

void c_measure()
{
        double p[3], r;
        ENT *e;

        if (!(e = pickone("Select object to measure: ", p))) return;
        if (!og_open(e)) { pr("\nCannot measure that entity."); return; }
        if (getdist("\nSegment length: ", (double *) 0, &r) != G_PT || r <= 0.0) return;
        r = dmax(r, og_total(e) / 5000.0);
        ed_marks(e, r, (int) (og_total(e) / r + 1e-6), 0.0);
}

/* ---- CHANGE and CHPROP */
static void ed_props(char *what)
{
        int k, i, col = -1, lt = -1, lay = -1;
        char n[34];
        ENT *e;

        for (;;) {
                k = getkw(what, "Color LAyer LType Elevation Thickness");
                if (k == G_CAN) return;
                if (!k) break;
                if (k == 1) { if (getcol("\nNew color <BYLAYER>: ", &col) == G_CAN) return; }
                else if (k == 3) { if (getlt("\nNew linetype <BYLAYER>: ", &lt) == G_CAN) return; }
                else if (k == 2) {
                        i = getstr("\nNew layer: ", n, 32);
                        if (i == G_CAN) return;
                        if (i == G_STR && (lay = lay_find(n)) < 0) { upper(n); pr("\nCannot find layer %s.", n); }
                } else pr("\nOnly 2D here.");
        }
        if (col < 0 && lt < 0 && lay < 0) return;
        for (i = 0; i < nsel; i++) {
                if (!(e = e_dup(sel[i]))) return;
                if (col >= 0) e->col = col;
                if (lt >= 0) e->lt = lt;
                if (lay >= 0) e->lay = lay;
                ed_put(i, e);
        }
}

void c_chprop()
{
        if (select_((ENT ***) 0) < 1) return;
        ed_props("\nChange what property (Color/LAyer/LType) ? ");
}

void c_change()
{
        double p[3], q[3], *d, v;
        int k, i;
        ENT *e, *n;

        if (select_((ENT ***) 0) < 1) return;
        k = getpt("\nProperties/<Change point>: ", (double *) 0, p);
        if (k == G_STR && kw("Properties")) { ed_props("\nChange what property (Color/LAyer/LType) ? "); return; }
        if (k == G_CAN || k == G_STR) return;
        for (i = 0; i < nsel; i++) {
                e = sel[i];
                if (e->type != T_LINE && e->type != T_CIRCLE && e->type != T_TEXT && e->type != T_INSERT
                        && e->type != T_ATTDEF) continue;
                if (!(n = e_dup(e))) return;
                d = D(n);
                if (e->type == T_LINE && k == G_PT) {
                        int a = hyp(d[0] - p[0], d[1] - p[1]) > hyp(d[3] - p[0], d[4] - p[1]) ? 3 : 0;
                        d[a] = p[0]; d[a + 1] = p[1];
                        if (ortho) {            /* the other end keeps it straight */
                                if (fabs(d[0] - d[3]) < fabs(d[1] - d[4])) d[a] = d[3 - a];
                                else d[a + 1] = d[4 - a];
                        }
                } else if (e->type == T_CIRCLE) {
                        if (k == G_PT) v = hyp(d[0] - p[0], d[1] - p[1]);
                        else if (getdist("\nEnter circle radius: ", d, &v) != G_PT) v = d[3];
                        if (v > 0.0) d[3] = v;
                } else if (e->type == T_TEXT || e->type == T_ATTDEF) {
                        char *s = (char *) (d + 9), t[120];
                        TR m;
                        int r = k;
                        q[0] = p[0]; q[1] = p[1];
                        if (k == G_NUL) r = getpt("\nEnter text insertion point: ", (double *) 0, q);
                        if (r == G_PT) {
                                double *o = n->a || n->b ? d + 7 : d;
                                tr_move(&m, q[0] - o[0], q[1] - o[1]);
                                xform(n, &m);
                        }
                        pr("\nNew height <%f>: ", d[3]);
                        getdist("", d, &d[3]);
                        pr("\nNew rotation angle <%a>: ", d[4]);
                        getang("", d, &d[4]);
                        if (e->type == T_ATTDEF) {
                                if (!cancelled && !(n = att_chg(n))) return;
                                if (cancelled) { e_drop(n); return; }
                                ed_put(i, n);
                                continue;
                        }
                        pr("\nNew text <%s>: ", s);
                        t[0] = 0;
                        if (!cancelled && getln("", I_STR, (double *) 0, (double *) 0) == G_STR) {
                                scpy(t, ibuf, 120);
                                n->size = (sizeof(ENT) + 72L + slen(t) + 4) & ~3L;
                                if ((char *) n + n->size + 8 < atop) { scpy(s, t, 120); aend = (char *) NEXT(n); }
                        }
                        t_just(n);
                } else if (e->type == T_INSERT) {
                        TR m;
                        if (k == G_PT) {
                                tr_move(&m, p[0] - d[0], p[1] - d[1]);
                                xform(n, &m);           /* with its attributes */
                                d[0] = p[0]; d[1] = p[1];
                        }
                        v = d[6];
                        pr("\nNew rotation angle <%a>: ", v);
                        if (getang("", d, &v) == G_PT) {
                                tr_rot(&m, d[0], d[1], v - d[6]);
                                p[0] = d[0]; p[1] = d[1];
                                xform(n, &m);
                                d[0] = p[0]; d[1] = p[1]; d[6] = v;
                        }
                }
                if (cancelled) { e_drop(n); return; }
                ed_put(i, n);
        }
}

/* ---- PEDIT */
/* the lines and arcs of the selection that go on from the ends of the polyline e */
static ENT *ed_join(ENT *e)
{
        VERT *jv = pv;
        int n = 0, i, k, any, cnt = 0, at;
        PRIM p;
        double x, y, tol, b;
        ENT *s;

        for (k = 0; k < e->a && n < MAXPV - 10; k++) jv[n++] = V(e)[k];
        do {
                any = 0;
                for (i = 0; i < nsel; i++) {
                        s = sel[i];
                        if (!s || s == e || !vis(s) || (s->type != T_LINE && s->type != T_ARC)) continue;
                        prims(s, &p, 1);
                        for (at = 0; at < 2; at++) {            /* at its end, at its start */
                                x = at ? jv[0].x : jv[n - 1].x; y = at ? jv[0].y : jv[n - 1].y;
                                tol = 1e-6 * (1.0 + fabs(x) + fabs(y));
                                b = p.arc ? tan(RAD(p.a1 / 4.0)) : 0.0;
                                if (fabs(p.x0 - x) < tol && fabs(p.y0 - y) < tol) { x = p.x1; y = p.y1; }
                                else if (fabs(p.x1 - x) < tol && fabs(p.y1 - y) < tol) { x = p.x0; y = p.y0; b = -b; }
                                else continue;
                                if (n >= MAXPV - 2) break;
                                if (at) {
                                        for (k = n; k > 0; k--) jv[k] = jv[k - 1];
                                        jv[0].x = x; jv[0].y = y; jv[0].bu = -b;
                                        jv[0].w1 = jv[0].w0;
                                } else {
                                        jv[n] = jv[n - 1];
                                        jv[n - 1].bu = b;
                                        jv[n].x = x; jv[n].y = y; jv[n].bu = 0.0;
                                }
                                n++;
                                cnt++;
                                e_kill(s);
                                any = 1;
                                break;
                        }
                }
        } while (any);
        pr("\n%d segments added to polyline", cnt);
        if (!cnt) return e;
        k = n > 3 && hyp(jv[0].x - jv[n - 1].x, jv[0].y - jv[n - 1].y) < 1e-6 * (1.0 + fabs(jv[0].x) + fabs(jv[0].y));
        if (!(s = mkpline(jv, k ? n - 1 : n, k))) return e;
        e_like(s, e);
        e_kill(e);
        e_show(s);
        return s;
}

/* tangent arcs through the vertices, two for each piece (Fit curve) */
static ENT *ed_fit(ENT *e)
{
        ENT *n;
        VERT *v = V(e), *s, *a, *b;
        double t0, t1, c, l, al, be, x, y, g;
        int k, m = e->a;
        static double dir[200];

        if (m < 3 || m > 200) return 0;
        for (k = 0; k < m; k++) {               /* the direction at each one: of the circle through 3 */
                a = k ? v + k - 1 : e->b & 1 ? v + m - 1 : v;
                b = k < m - 1 ? v + k + 1 : e->b & 1 ? v : v + k;
                if (a == v + k || b == v + k) { dir[k] = ang(b->x - a->x, b->y - a->y); continue; }
                t0 = ang(v[k].x - a->x, v[k].y - a->y); t1 = ang(b->x - v[k].x, b->y - v[k].y);
                c = norm(t1 - t0);
                if (c > 180.0) c -= 360.0;
                l = hyp(v[k].x - a->x, v[k].y - a->y);
                dir[k] = norm(t0 + c * l / (l + hyp(b->x - v[k].x, b->y - v[k].y)));
        }
        if (!(n = e_new(T_PLINE, m * 2L * sizeof(VERT)))) return 0;
        e_like(n, e);
        n->b = e->b | 2;
        s = V(n);
        for (k = 0; k < m; k++) {
                *s = v[k];
                s->bu = 0.0;
                if (k == m - 1 && !(e->b & 1)) { s++; break; }
                b = k == m - 1 ? v : v + k + 1;
                x = b->x - v[k].x; y = b->y - v[k].y;
                l = hyp(x, y);
                c = ang(x, y);
                al = norm(dir[k] - c); if (al > 180.0) al -= 360.0;
                be = norm(c - dir[k == m - 1 ? 0 : k + 1]); if (be > 180.0) be -= 360.0;
                /* two arcs that meet at the direction (be - al) / 2 from the chord:
                 * their chords are the same, at (al + be) / 4 from it */
                al = RAD(al); be = RAD(be);
                g = (al + be) / 4.0;
                x = l / (2.0 * cos(g));
                s->bu = tan((be - 3.0 * al) / 8.0);
                s[1] = v[k];
                s++;
                t0 = RAD(c) + g;
                s->x = v[k].x + x * cos(t0); s->y = v[k].y + x * sin(t0);
                s->bu = tan((al - 3.0 * be) / 8.0);
                s++;
        }
        n->a = s - V(n);
        n->size = (char *) s - (char *) n;
        aend = (char *) s;
        return n;
}

static void ed_x(double *p)
{
        long q[2];
        int x, y;

        v_wpt(p, q);
        if (q[0] < WX0 + 4 || q[0] > WX1 - 4 || q[1] < WY0 + 4 || q[1] > WY1 - 4) return;
        x = (int) q[0]; y = (int) q[1];
        s_xline(x - 4, y - 3, x + 4, y + 3);
        s_xline(x - 4, y + 3, x + 4, y - 3);
}

static ENT *ed_vertex(ENT *e)
{
        int at = 0, k, r = 1, i;
        double p[3], w;
        ENT *n;
        VERT *v;

        for (;;) {
                v = V(e) + at;
                p[0] = v->x; p[1] = v->y; p[2] = 0.0;
                ed_x(p);
                k = getkw(r == 1 ? "\nNext/Previous/Insert/Move/Delete/Width/eXit <N>: "
                        : "\nNext/Previous/Insert/Move/Delete/Width/eXit <P>: ",
                        "Next Previous Insert Move Delete Width X");
                ed_x(p);
                if (k == G_CAN || k == 7) return e;
                if (!k) k = r;
                if (k == 1) { r = 1; if (++at == e->a) at = 0; continue; }
                if (k == 2) { r = 2; if (at-- == 0) at = e->a - 1; continue; }
                if (k == 3 || k == 4) {
                        w = 0.0;
                        if (getpt(k == 3 ? "\nEnter location of new vertex: " : "\nEnter new location: ", p, p) != G_PT) continue;
                }
                if (k == 6 && getdist("\nEnter width of the segment: ", p, &w) != G_PT) continue;
                if (k == 5 && e->a < 3) continue;
                if (!(n = e_new(T_PLINE, (e->a + 1) * (long) sizeof(VERT)))) return e;
                e_like(n, e);
                n->b = e->b;
                for (i = 0; i < e->a; i++) {
                        if (k == 5 && i == at) continue;
                        v = V(n) + n->a++;
                        *v = V(e)[i];
                        if (i != at) continue;
                        if (k == 4) { v->x = p[0]; v->y = p[1]; }
                        if (k == 6) v->w0 = v->w1 = w;
                        if (k == 3) {
                                v->bu = 0.0;
                                v[1] = *v;
                                v[1].x = p[0]; v[1].y = p[1];
                                n->a++;
                        }
                }
                n->size = (char *) (V(n) + n->a) - (char *) n;
                aend = (char *) NEXT(n);
                e_kill(e);
                e_show(n);
                e = n;
                if (at >= e->a) at = 0;
        }
}

void c_pedit()
{
        double p[3], w;
        ENT *e, *n;
        PRIM s;
        VERT v2[2];
        int k, i, was;

        if (!(e = pickone("Select polyline: ", p))) return;
        if (e->type == T_LINE || e->type == T_ARC) {
                k = getkw("\nEntity selected is not a polyline.  Do you want to turn it into one? <Y> ", "Yes No");
                if (k == G_CAN || k == 2) return;
                prims(e, &s, 1);
                bzero_((char *) v2, (long) sizeof(v2));
                v2[0].x = s.x0; v2[0].y = s.y0; v2[1].x = s.x1; v2[1].y = s.y1;
                if (s.arc) v2[0].bu = tan(RAD(s.a1 / 4.0));
                if (!(n = mkpline(v2, 2, 0))) return;
                e_like(n, e);
                e_kill(e);
                e_show(n);
                e = n;
        }
        if (e->type != T_PLINE || e->b & 16) { pr("\nObject selected is not a polyline"); return; }
        for (;;) {
                was = e->b & 1;
                k = getkw(was ? "\nOpen/Join/Width/Edit vertex/Fit curve/Decurve/eXit <X>: "
                        : "\nClose/Join/Width/Edit vertex/Fit curve/Decurve/eXit <X>: ",
                        "Close Open Join Width Edit Fit Decurve X");
                if (k == G_CAN || !k || k == 8) return;
                if (k == 5) { e = ed_vertex(e); if (cancelled) return; continue; }
                if (k == 3) {
                        if (was) { pr("\nIt is closed."); continue; }
                        if (select_((ENT ***) 0) < 1) { if (cancelled) return; continue; }
                        n = e;
                        e = ed_join(e);
                        for (i = 0; i < nsel; i++) if (vis(sel[i])) v_hilite(sel[i], 0);
                        sel_off();
                        continue;
                }
                if (k == 4 && getdist("\nEnter new width for all segments: ", (double *) 0, &w) != G_PT) continue;
                if (k == 6) { if (!(n = ed_fit(e))) continue; }
                else {
                        if (!(n = e_dup(e))) return;
                        if (k == 1) n->b |= 1;
                        if (k == 2) n->b &= ~1;
                        for (i = 0; i < n->a; i++) {
                                if (k == 4) V(n)[i].w0 = V(n)[i].w1 = w;
                                if (k == 7) V(n)[i].bu = 0.0;
                        }
                }
                e_kill(e);
                e_show(n);
                e = n;
        }
}
