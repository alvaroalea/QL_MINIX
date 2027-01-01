/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * geom.c - geometry: the segments and arcs of an entity, where they meet, object
 * snap, and the transformations of the edit commands */
#include "cad.h"

void bulge2arc(double x0, double y0, double x1, double y1, double b, PRIM *p)
{
        double dx = x1 - x0, dy = y1 - y0, k = (1.0 - b * b) / (4.0 * b), f = fabs(b);

        p->arc = 1;
        p->x0 = x0; p->y0 = y0; p->x1 = x1; p->y1 = y1;
        p->cx = (x0 + x1) / 2.0 - dy * k;
        p->cy = (y0 + y1) / 2.0 + dx * k;
        p->r = hyp(dx, dy) * (1.0 + b * b) / (4.0 * f);
        p->a1 = f == 1.0 ? 180.0 : DEG(atan(f)) * 4.0;
        if (b > 0.0) p->a0 = ang(x0 - p->cx, y0 - p->cy);
        else p->a0 = ang(x1 - p->cx, y1 - p->cy);
}

PRIM *pbuf;                     /* for the command that needs it: only one at a time */
PRIM *ospb;                     /* for osnap, which can come in the middle of them */
static PRIM *pout;
static int pmax, pn_;

static PRIM *pnew(int arc)
{
        PRIM *p;

        if (pn_ >= pmax) return 0;
        p = pout + pn_++;
        p->arc = arc;
        return p;
}

/* point through the matrix (0 = none) */
static void mp(VM *m, double x, double y, double *o)
{
        if (!m) { o[0] = x; o[1] = y; return; }
        o[0] = m->c[0] * x + m->c[2] * y + m->t[0];
        o[1] = m->c[1] * x + m->c[3] * y + m->t[1];
}

static void pseg(VM *m, double x0, double y0, double x1, double y1)
{
        PRIM *p = pnew(0);

        if (!p) return;
        mp(m, x0, y0, &p->x0);
        mp(m, x1, y1, &p->x1);
}

static void parc(VM *m, double cx, double cy, double r, double a0, double da)
{
        PRIM *p = pnew(1);
        double k, d;

        if (!p) return;
        mp(m, cx, cy, &p->cx);
        if (m) {
                k = hyp(m->c[0], m->c[1]);
                r *= k;
                d = ang(m->c[0], m->c[1]);
                if (m->c[0] * m->c[3] - m->c[1] * m->c[2] < 0.0) a0 = d - a0 - da;
                else a0 += d;
        }
        p->r = r;
        p->a0 = norm(a0);
        p->a1 = da;
        p->x0 = p->cx + r * cos(RAD(a0)); p->y0 = p->cy + r * sin(RAD(a0));
        p->x1 = p->cx + r * cos(RAD(a0 + da)); p->y1 = p->cy + r * sin(RAD(a0 + da));
}

static void pent(ENT *e, VM *m, int lev)
{
        double *d = D(e);
        VERT *v, *w;
        PRIM a;
        int k, n;

        switch (e->type) {
        case T_LINE: pseg(m, d[0], d[1], d[3], d[4]); break;
        case T_CIRCLE: parc(m, d[0], d[1], d[3], 0.0, 360.0); break;
        case T_ARC: parc(m, d[0], d[1], d[3], d[4], d[5] > d[4] ? d[5] - d[4] : d[5] - d[4] + 360.0); break;
        case T_SOLID: case T_FACE:
                pseg(m, d[0], d[1], d[3], d[4]);
                if (e->type == T_FACE) {
                        pseg(m, d[3], d[4], d[6], d[7]);
                        pseg(m, d[6], d[7], d[9], d[10]);
                        pseg(m, d[9], d[10], d[0], d[1]);
                } else {
                        pseg(m, d[3], d[4], d[9], d[10]);
                        if (d[6] != d[9] || d[7] != d[10]) pseg(m, d[9], d[10], d[6], d[7]);
                        pseg(m, d[6], d[7], d[0], d[1]);
                }
                break;
        case T_HATCH:
                for (k = 0; k < e->a; k++) {
                        n = k + 1 == e->a ? 0 : k + 1;
                        if (!h_bridge(e, n)) pseg(m, d[k + k], d[k + k + 1], d[n + n], d[n + n + 1]);
                }
                break;
        case T_PLINE:
                if (e->b & 16) break;
                n = e->b & 1 ? e->a : e->a - 1;
                for (v = V(e), k = 0; k < n; k++, v++) {
                        w = k + 1 == e->a ? V(e) : v + 1;
                        if (v->bu == 0.0) pseg(m, v->x, v->y, w->x, w->y);
                        else {
                                bulge2arc(v->x, v->y, w->x, w->y, v->bu, &a);
                                parc(m, a.cx, a.cy, a.r, a.a0, a.a1);
                        }
                }
                break;
        case T_DIM: { ENT *in; for (in = DIM0(e); in < NEXT(e); in = NEXT(in)) pent(in, m, lev + 1); break; }
        case T_INSERT: {
                VM o, i;
                ENT *in = block[e->a].e, *end;
                if (!in || lev > 4) break;
                if (m) o = *m; else v_ident(&o);
                v_insert(&o, &i, e, 0, 0);
                end = NEXT(in);
                for (in = (ENT *) (D(in) + 3); in < end; in = NEXT(in)) if (in->type) pent(in, &i, lev + 1);
                break;
        }
        }
}

/* the segments and arcs of e, seen from above: how many */
int prims(ENT *e, PRIM *p, int max)
{
        pout = p; pmax = max; pn_ = 0;
        pent(e, (VM *) 0, 0);
        return pn_;
}

/* is the direction a in the arc? */
int inarc(double a, double a0, double da)
{
        double t = norm(a - a0);

        return da >= 360.0 || t <= da + 1e-7 || t >= 360.0 - 1e-7;
}

static int onprim(PRIM *p, double x, double y)
{
        double dx, dy, t, l;

        if (p->arc) return inarc(ang(x - p->cx, y - p->cy), p->a0, p->a1);
        dx = p->x1 - p->x0; dy = p->y1 - p->y0;
        l = dx * dx + dy * dy;
        if (l == 0.0) return 0;
        t = ((x - p->x0) * dx + (y - p->y0) * dy) / l;
        return t >= -1e-9 && t <= 1.000000001;
}

/* where a and b meet, x y in out: how many (0-2). ext: 1 a can be longer, 2 b too */
int isect(PRIM *a, PRIM *b, double *out, int ext)
{
        double p[4], d, dx, dy, ex, ey, t, h, l, f;
        PRIM *q;
        int n = 0, k, m = 0;

        if (!a->arc && !b->arc) {
                dx = a->x1 - a->x0; dy = a->y1 - a->y0;
                ex = b->x1 - b->x0; ey = b->y1 - b->y0;
                d = dx * ey - dy * ex;
                if (fabs(d) <= 1e-12 * (fabs(dx * ey) + fabs(dy * ex))) return 0;
                t = ((b->x0 - a->x0) * ey - (b->y0 - a->y0) * ex) / d;
                p[0] = a->x0 + t * dx; p[1] = a->y0 + t * dy;
                n = 1;
        } else if (a->arc && b->arc) {
                dx = b->cx - a->cx; dy = b->cy - a->cy;
                l = hyp(dx, dy);
                if (l < 1e-12 || l > (a->r + b->r) * 1.0000000001 || l < fabs(a->r - b->r) * 0.9999999999) return 0;
                t = (l * l + a->r * a->r - b->r * b->r) / (l + l);
                h = a->r * a->r - t * t;
                h = h > 0.0 ? sqrt(h) : 0.0;
                dx /= l; dy /= l;
                p[0] = a->cx + t * dx - h * dy; p[1] = a->cy + t * dy + h * dx;
                p[2] = a->cx + t * dx + h * dy; p[3] = a->cy + t * dy - h * dx;
                n = h == 0.0 ? 1 : 2;
        } else {
                q = a->arc ? a : b;
                { PRIM *s = a->arc ? b : a;
                dx = s->x1 - s->x0; dy = s->y1 - s->y0;
                l = hyp(dx, dy);
                if (l == 0.0) return 0;
                dx /= l; dy /= l;
                ex = q->cx - s->x0; ey = q->cy - s->y0;
                t = ex * dx + ey * dy;
                f = ex * dy - ey * dx;
                h = q->r * q->r - f * f;
                if (h < -1e-9 * q->r * q->r) return 0;
                h = h > 0.0 ? sqrt(h) : 0.0;
                p[0] = s->x0 + (t - h) * dx; p[1] = s->y0 + (t - h) * dy;
                p[2] = s->x0 + (t + h) * dx; p[3] = s->y0 + (t + h) * dy; }
                n = h == 0.0 ? 1 : 2;
        }
        for (k = 0; k < n; k++) {
                if (!(ext & 1) && !onprim(a, p[k + k], p[k + k + 1])) continue;
                if (!(ext & 2) && !onprim(b, p[k + k], p[k + k + 1])) continue;
                out[m + m] = p[k + k]; out[m + m + 1] = p[k + k + 1];
                m++;
        }
        return m;
}

/* the point of p nearest to x, y, in q. The distance */
double nearest(PRIM *p, double x, double y, double *q)
{
        double dx, dy, l, t;

        if (p->arc) {
                dx = x - p->cx; dy = y - p->cy;
                l = hyp(dx, dy);
                if (l == 0.0) { dx = l = 1.0; }
                if (inarc(ang(dx, dy), p->a0, p->a1)) {
                        q[0] = p->cx + dx / l * p->r; q[1] = p->cy + dy / l * p->r;
                } else if (hyp(x - p->x0, y - p->y0) < hyp(x - p->x1, y - p->y1)) { q[0] = p->x0; q[1] = p->y0; }
                else { q[0] = p->x1; q[1] = p->y1; }
        } else {
                dx = p->x1 - p->x0; dy = p->y1 - p->y0;
                l = dx * dx + dy * dy;
                t = l == 0.0 ? 0.0 : ((x - p->x0) * dx + (y - p->y0) * dy) / l;
                if (t < 0.0) t = 0.0;
                if (t > 1.0) t = 1.0;
                q[0] = p->x0 + t * dx; q[1] = p->y0 + t * dy;
        }
        return hyp(x - q[0], y - q[1]);
}

/* circle through three points: 0 = they are in line */
int circ3(double *a, double *b, double *c, double *o, double *r)
{
        double bx = b[0] - a[0], by = b[1] - a[1], cx = c[0] - a[0], cy = c[1] - a[1];
        double d = 2.0 * (bx * cy - by * cx), e, f;

        if (fabs(d) < 1e-12 * (fabs(bx * cy) + fabs(by * cx)) || d == 0.0) return 0;
        e = bx * bx + by * by; f = cx * cx + cy * cy;
        bx = (cy * e - by * f) / d;
        by = ((b[0] - a[0]) * f - cx * e) / d;
        o[0] = a[0] + bx; o[1] = a[1] + by; o[2] = 0.0;
        *r = hyp(bx, by);
        return 1;
}

/* ---- object snap: moves pt to the best point of what is under the aperture */
static double obest, opt[2], ocur[2];
static void ocand(double x, double y)
{
        double d = hyp(x - ocur[0], y - ocur[1]);

        if (d < obest) { obest = d; opt[0] = x; opt[1] = y; }
}

static double lx_(double r, double a) { return r * cos(RAD(a)); }
static double ly_(double r, double a) { return r * sin(RAD(a)); }

int osnap(int mode, double *pt, double *base, int px, int py)
{
        static ENT *t[24];
        PRIM *ps = ospb;
        static int near_[40];
        int n, i, k, m = 0, c, a = aperture / 2, j, r;
        double q[2], reach, o[4], d, l;
        PRIM *p, *s;

        n = v_pick(px - a, py - a, px + a, py + a, VM_HIT, t, 24);
        v_unproj(px, py, ocur);
        obest = 1e30;
        reach = (a + 2) / (vsc * ASP);
        for (i = 0, c = 0; i < n; i++) {
                double *d_ = D(t[i]);
                if (t[i]->type == T_POINT && mode & OS_NOD) ocand(d_[0], d_[1]);
                if ((t[i]->type == T_INSERT || t[i]->type == T_TEXT || t[i]->type == T_ATTDEF) && mode & OS_INS) ocand(d_[0], d_[1]);
                if (t[i]->type == T_DIM && mode & OS_NOD) { ocand(d_[4], d_[5]); ocand(d_[6], d_[7]); }
                k = prims(t[i], ps + c, maxos - c);
                for (j = c, c += k; j < c; j++)
                        if (nearest(ps + j, ocur[0], ocur[1], q) <= reach && m < 40) near_[m++] = j;
        }
        for (i = 0; i < m; i++) {
                p = ps + near_[i];
                if (mode & OS_END && !(p->arc && p->a1 >= 360.0)) { ocand(p->x0, p->y0); ocand(p->x1, p->y1); }
                if (mode & OS_MID && !(p->arc && p->a1 >= 360.0)) {
                        if (!p->arc) ocand((p->x0 + p->x1) / 2.0, (p->y0 + p->y1) / 2.0);
                        else {
                                l = p->a0 + p->a1 / 2.0;
                                ocand(p->cx + lx_(p->r, l), p->cy + ly_(p->r, l));
                        }
                }
                if (mode & OS_CEN && p->arc) {
                        d = nearest(p, ocur[0], ocur[1], q);
                        if (d < obest) { obest = d; opt[0] = p->cx; opt[1] = p->cy; }
                }
                if (mode & OS_QUA && p->arc) for (k = 0; k < 4; k++) if (inarc(k * 90.0, p->a0, p->a1))
                        ocand(p->cx + (k == 0 ? p->r : k == 2 ? -p->r : 0.0), p->cy + (k == 1 ? p->r : k == 3 ? -p->r : 0.0));
                if (mode & OS_INT) for (j = 0; j < i; j++) {
                        s = ps + near_[j];
                        for (k = isect(p, s, o, 0); k > 0; k--) ocand(o[k + k - 2], o[k + k - 1]);
                }
                if (mode & OS_NEA) { nearest(p, ocur[0], ocur[1], q); ocand(q[0], q[1]); }
                if (mode & OS_PER) {
                        double *b = base ? base : lastpt;
                        if (p->arc) {
                                l = hyp(b[0] - p->cx, b[1] - p->cy);
                                if (l > 0.0) for (r = -1; r < 2; r += 2)
                                        ocand(p->cx + r * p->r * (b[0] - p->cx) / l, p->cy + r * p->r * (b[1] - p->cy) / l);
                        } else {
                                double dx = p->x1 - p->x0, dy = p->y1 - p->y0;
                                l = dx * dx + dy * dy;
                                if (l > 0.0) {
                                        l = ((b[0] - p->x0) * dx + (b[1] - p->y0) * dy) / l;
                                        q[0] = p->x0 + l * dx; q[1] = p->y0 + l * dy;
                                        d = nearest(p, ocur[0], ocur[1], o);
                                        if (d < obest) { obest = d; opt[0] = q[0]; opt[1] = q[1]; }
                                }
                        }
                }
                if (mode & OS_TAN && p->arc) {
                        double *b = base ? base : lastpt, dx = b[0] - p->cx, dy = b[1] - p->cy, h;
                        l = dx * dx + dy * dy;
                        if (l > p->r * p->r) {
                                h = p->r * sqrt(l - p->r * p->r) / l;
                                d = p->r * p->r / l;
                                ocand(p->cx + d * dx - h * dy, p->cy + d * dy + h * dx);
                                ocand(p->cx + d * dx + h * dy, p->cy + d * dy - h * dx);
                        }
                }
        }
        if (obest > 1e29) return 0;
        pt[0] = opt[0]; pt[1] = opt[1]; pt[2] = 0.0;
        return 1;
}

/* ---- transformations */
static void tr_id(TR *t)
{
        bzero_((char *) t, (long) sizeof(TR));
        t->a = t->d = t->s = 1.0;
}

void tr_move(TR *t, double x, double y) { tr_id(t); t->tx = x; t->ty = y; }

void tr_rot(TR *t, double x, double y, double deg)
{
        double c = cos(RAD(deg)), s = sin(RAD(deg));

        deg = norm(deg);
        if (deg == 0.0) { c = 1.0; s = 0.0; }
        else if (deg == 90.0) { c = 0.0; s = 1.0; }
        else if (deg == 180.0) { c = -1.0; s = 0.0; }
        else if (deg == 270.0) { c = 0.0; s = -1.0; }
        tr_id(t);
        t->a = t->d = c; t->b = -s; t->c = s;
        t->tx = x - c * x + s * y;
        t->ty = y - s * x - c * y;
        t->rot = deg;
}

void tr_scale(TR *t, double x, double y, double s)
{
        tr_id(t);
        t->a = t->d = t->s = s;
        t->tx = x - s * x; t->ty = y - s * y;
}

void tr_mirror(TR *t, double *p, double *q)
{
        double dx = q[0] - p[0], dy = q[1] - p[1], l = dx * dx + dy * dy, c, s;

        tr_id(t);
        if (l == 0.0) return;
        c = (dx * dx - dy * dy) / l; s = 2.0 * dx * dy / l;
        t->a = c; t->b = s; t->c = s; t->d = -c;
        t->tx = p[0] - c * p[0] - s * p[1];
        t->ty = p[1] - s * p[0] + c * p[1];
        t->mir = 1;
        t->phi = ang(dx, dy);
}

static void trp(TR *t, double *p)
{
        double x = p[0], y = p[1];

        p[0] = t->a * x + t->b * y + t->tx;
        p[1] = t->c * x + t->d * y + t->ty;
}

void xform(ENT *e, TR *t)
{
        double *d = D(e), a, w;
        ENT *in;
        VERT *v;
        int k;

        switch (e->type) {
        case T_LINE: trp(t, d); trp(t, d + 3); d[2] *= t->s; d[5] *= t->s; break;
        case T_POINT: trp(t, d); break;
        case T_CIRCLE: trp(t, d); d[3] *= fabs(t->s); break;
        case T_ARC:
                trp(t, d);
                d[3] *= fabs(t->s);
                if (t->mir) { a = 2.0 * t->phi - d[5]; d[5] = norm(2.0 * t->phi - d[4]); d[4] = norm(a); }
                else { d[4] = norm(d[4] + t->rot); d[5] = norm(d[5] + t->rot); }
                break;
        case T_TEXT: case T_ATTDEF: case T_ATTRIB:
                if (t->mir) {           /* (as MIRRTEXT 0: it can still be read) */
                        w = v_textw(e);
                        a = d[4];
                        if (e->a == 0 && e->b == 0) {
                                if (fabs(cos(RAD(t->phi - a))) < 0.7071) {      /* its end is now the start */
                                        d[0] += w * cos(RAD(a)); d[1] += w * sin(RAD(a));
                                } else {
                                        d[0] -= d[3] * sin(RAD(a)); d[1] += d[3] * cos(RAD(a));
                                }
                        }
                        trp(t, d); trp(t, d + 7);
                        a = norm(2.0 * t->phi - a);
                        if (fabs(cos(RAD(t->phi - d[4]))) < 0.7071) a = norm(a + 180.0);
                        d[4] = a;
                        t_just(e);
                        break;
                }
                trp(t, d); trp(t, d + 7);
                d[3] *= t->s;
                d[4] = norm(d[4] + t->rot);
                break;
        case T_SOLID: case T_FACE:
                for (k = 0; k < 4; k++, d += 3) { trp(t, d); d[2] *= t->s; }
                break;
        case T_HATCH:
                for (k = 0; k < e->a; k++) trp(t, d + k + k);
                if (e->b) {
                        HPAT *h = HP(e);
                        trp(t, &h->x);
                        h->sc *= t->s;
                        if (t->mir) { h->mir = !h->mir; h->ang = norm(2.0 * t->phi - h->ang); }
                        else h->ang = norm(h->ang + t->rot);
                }
                break;
        case T_PLINE:
                for (v = V(e), k = 0; k < e->a; k++, v++) {
                        trp(t, &v->x);
                        if (t->mir) v->bu = -v->bu;
                        if (t->s != 1.0) { v->w0 = v->w0 * t->s; v->w1 = v->w1 * t->s; v->z *= t->s; }
                }
                break;
        case T_INSERT:
                for (in = ATT0(e); in < NEXT(e); in = NEXT(in)) xform(in, t);
                trp(t, d);
                d[2] *= t->s;
                d[3] *= t->s; d[4] *= t->s; d[5] *= t->s; d[7] *= t->s; d[8] *= t->s;
                if (t->mir) { d[4] = -d[4]; d[8] = -d[8]; d[6] = norm(2.0 * t->phi - d[6]); }
                else d[6] = norm(d[6] + t->rot);
                break;
        case T_DIM:                             /* its picture is made again; if it only moves, it moves too */
                for (k = 0; k < 6; k++) trp(t, d + k + k);
                d[13] *= fabs(t->s);
                d[12] = norm(t->mir ? 2.0 * t->phi - d[12] : d[12] + t->rot);
                if ((t->a != 1.0 || t->d != 1.0) && (e->b & 7) < 6 && (char *) NEXT(e) == aend) dm_regen(e);
                else for (in = DIM0(e); in < NEXT(e); in = NEXT(in)) xform(in, t);
                break;
        }
}
