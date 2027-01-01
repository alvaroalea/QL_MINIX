/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * dim.c - dimensions: DIM, DIM1 and the DIM... variables
 *
 * A T_DIM has the points it measures, the text that was typed (nothing = the measure) and,
 * inside it, its picture: lines, arrows and texts, with the layer and the colour of the
 * dimension. When its points move the picture is made again (dm_regen), with the variables
 * as they are then, as Release 10 did. In the DXF the picture is a block *D (dxf.c) */
#include "cad.h"

/* the variables: numbers, integers, texts. The names, in this order */
char *dmn[] = {
        "$DIMSCALE", "$DIMASZ", "$DIMEXO", "$DIMDLI", "$DIMEXE", "$DIMTXT", "$DIMCEN", "$DIMTSZ", "$DIMTP", "$DIMTM",
        "$DIMLFAC", "$DIMALTF", "$DIMRND", "$DIMDLE", "$DIMTVP",
        "$DIMASO", "$DIMSHO", "$DIMTOL", "$DIMLIM", "$DIMTIH", "$DIMTOH", "$DIMSE1", "$DIMSE2", "$DIMTAD", "$DIMZIN",
        "$DIMALT", "$DIMALTD", "$DIMTOFL", "$DIMSAH", "$DIMTIX", "$DIMSOXD",
        "$DIMBLK", "$DIMBLK1", "$DIMBLK2", "$DIMPOST", "$DIMAPOST" };
static double dimv0[NDV] = { 1.0, 0.18, 0.0625, 0.38, 0.18, 0.18, 0.09, 0.0, 0.0, 0.0, 1.0, 25.4, 0.0, 0.0, 0.0 };
static int dimi0[NDI] = { 1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0 };
double dimv[NDV];
int dimi[NDI];
char dims_[NDS][32];
#define SCA dimv[0]
#define ASZ (dimv[1] * SCA)
#define EXO (dimv[2] * SCA)
#define DLI (dimv[3] * SCA)
#define EXE (dimv[4] * SCA)
#define CEN (dimv[6] * SCA)
#define TSZ (dimv[7] * SCA)
#define TP dimv[8]
#define TM dimv[9]
#define LFAC dimv[10]
#define ALTF dimv[11]
#define RND dimv[12]
#define DLE (dimv[13] * SCA)
#define TVP dimv[14]
#define ASO dimi[0]
#define TOL dimi[2]
#define LIM dimi[3]
#define TIH dimi[4]
#define TOH dimi[5]
#define SE(k) dimi[6 + (k)]
#define TAD dimi[8]
#define ZIN dimi[9]
#define ALT dimi[10]
#define ALTD dimi[11]
#define TOFL dimi[12]
#define SAH dimi[13]
#define TIX dimi[14]
#define SOXD dimi[15]
#define POST dims_[3]
#define APOST dims_[4]
extern int luprec, auprec;

static double dml[14];          /* the last linear one, for BASELINE and CONTINUE */
static int dmlk;

/* the points of the DXF inside D(e) */
#define P10 d
#define P11 (d + 2)
#define P13 (d + 4)
#define P14 (d + 6)
#define P15 (d + 8)
#define P16 (d + 10)
#define DANG d[12]
#define DLEN d[13]

void dm_reset()
{
        bcopy_((char *) dimv, (char *) dimv0, (long) sizeof(dimv));
        bcopy_((char *) dimi, (char *) dimi0, (long) sizeof(dimi));
        bzero_((char *) dims_, (long) sizeof(dims_));
        dmlk = 0;
}

/* which one is it? With or without its $. -1 = none */
int dm_find(char *n)
{
        int i;

        if (*n == '$') n++;
        for (i = 0; i < NDV + NDI + NDS; i++) if (!scmpi(n, dmn[i] + 1)) return i;
        return -1;
}

/* the value, as text (header of the DXF) */
void dm_set(int i, char *s)
{
        double v;

        if (i < 0) return;
        if (i >= NDV + NDI) { scpy(dims_[i - NDV - NDI], s, 32); return; }
        v = str2d(&s);
        if (i < NDV) dimv[i] = v; else dimi[i - NDV] = (int) v;
}

/* is it as in a new drawing? */
int dm_isdef(int i)
{
        if (i < NDV) return dimv[i] == dimv0[i];
        i -= NDV;
        return i < NDI ? dimi[i] == dimi0[i] : !dims_[i - NDI][0];
}

static void dm_show(int i)
{
        if (i < NDV) pr("%f", dimv[i]);
        else if (i < NDV + NDI) pr("%d", dimi[i - NDV]);
        else pr("%s", dims_[i - NDV - NDI]);
}

void dm_list()
{
        int i;

        for (i = 0; i < NDV + NDI + NDS && !cancelled; i++) { pr("\n%s\t", dmn[i] + 1); dm_show(i); u_more(); }
}

/* SETVAR of one of them. 0 = it is not */
int dm_var(char *n)
{
        int i = dm_find(n), v;
        double d;

        if (i < 0) return 0;
        pr("\nNew value for %s <", dmn[i] + 1);
        dm_show(i);
        if (i < NDV) {
                d = dimv[i];
                if (getnum(">: ", &d) != G_PT) return 1;
                if (d < 0.0 && i != 6 && i != 14 && i != 9 && i != 8) pr("\nValue must be positive.");
                else if (d == 0.0 && (i == 0 || i == 10)) pr("\nValue must be nonzero.");
                else { dimv[i] = d; modified = 1; }
        } else if (i < NDV + NDI) {
                v = dimi[i - NDV];
                if (getint(">: ", &v) == G_PT && v >= 0) { dimi[i - NDV] = v; modified = 1; }
                if (ALTD > 8) ALTD = 8;
        } else {
                pr("> (. for none)");
                if (getln(": ", I_STR, (double *) 0, (double *) 0) != G_STR) return 1;
                dm_set(i, scmp(ibuf, ".") ? ibuf : "");
                modified = 1;
        }
        return 1;
}

/* ---- the pieces: of the dimension that is being made or, for LEADER and CENTER, of the drawing */
static int dmin_, dmbad;

static ENT *dm_put(ENT *e)
{
        if (!e) { dmbad = 1; return e; }
        if (dmin_) { e->lay = 0; e->col = e->lt = 255; }
        else e_show(e);
        return e;
}

static void dl_(double x0, double y0, double x1, double y1)
{
        if (!dmbad) dm_put(e_line(x0, y0, x1, y1));
}

static void dm_cs(double a, double *c, double *s)
{
        a = norm(a);
        if (a == 0.0) { *c = 1.0; *s = 0.0; }
        else if (a == 90.0) { *c = 0.0; *s = 1.0; }
        else if (a == 180.0) { *c = -1.0; *s = 0.0; }
        else if (a == 270.0) { *c = 0.0; *s = -1.0; }
        else { *c = cos(RAD(a)); *s = sin(RAD(a)); }
}

/* ---- the line of the dimension: its origin and its direction; the gap from g0 to g1 */
static double lo_[2], lc_, ls_, g0_, g1_;

/* a point of the drawing: how far along that direction, and how high over it. And back */
static double dalong(double *p) { return p[0] * lc_ + p[1] * ls_; }
static double dhigh(double *p) { return p[1] * lc_ - p[0] * ls_; }
static void dxy(double *o, double x, double h) { o[0] = x * lc_ - h * ls_; o[1] = x * ls_ + h * lc_; }

/* the point at r from o in the direction a */
static void dpol(double *q, double *o, double r, double a)
{
        double c, s;

        dm_cs(a, &c, &s);
        q[0] = o[0] + r * c; q[1] = o[1] + r * s;
}

/* the block of the arrow k (0 or 1), -1 = the usual one */
static int dm_blk(int k)
{
        char *n = SAH ? dims_[1 + k] : dims_[0];

        if (!*n || (k = blk_find(n)) < 0 || !block[k].e) return -1;
        return k;
}

/* arrow with the point in x, y, that comes from the direction a (degrees) */
static void arrow(double x, double y, double a, int k)
{
        ENT *e;
        double *d, c, s, l = ASZ, w = l / 6.0;

        if (dmbad || l <= 0.0) return;
        k = dm_blk(k);
        if (!(e = e_new(k < 0 ? T_SOLID : T_INSERT, k < 0 ? 96L : 72L))) { dmbad = 1; return; }
        d = D(e);
        if (k >= 0) {
                d[0] = x; d[1] = y; d[3] = d[4] = d[5] = l; d[6] = norm(a);
                e->a = k; e->b = e->c = 1;
        } else {
                dm_cs(a, &c, &s);
                d[0] = x - l * c - w * s; d[1] = y - l * s + w * c;
                d[3] = x - l * c + w * s; d[4] = y - l * s - w * c;
                d[6] = d[9] = x; d[7] = d[10] = y;
        }
        dm_put(e);
}

/* ---- the text: one line and, after it, two small ones (tolerances, limits) */
static char dmt[300], dmup[34], dmlo[34];
static double dth, dtw, dtws, dtW, dtH; /* height; widths; the box of all */

static char *dm_num(char *b, double v, int prec)
{
        char *p, *q;

        if (RND > 0.0) v = floor(v / RND + 0.5) * RND;
        p = fmtd(b, v, prec);
        if (ZIN & 8 && prec > 0) { while (p[-1] == '0') p--; if (p[-1] == '.') p--; }
        *p = 0;
        if (ZIN & 4) {
                q = b + (*b == '-');
                if (q[0] == '0' && q[1] == '.') { for (; *q; q++) *q = q[1]; p--; }
        }
        return p;
}

/* the measure: pre, the number, what follows. Angles: an */
static void dm_meas(char *b, double v, char *pre, int an)
{
        char *p, *q;
        int k = an ? auprec : luprec;

        dmup[0] = dmlo[0] = 0;
        if (!an) v *= LFAC;
        for (q = POST; *q && !(q[0] == '<' && q[1] == '>'); q++) ;
        if (*q && !an) { for (p = POST; p < q; ) *b++ = *p++; q += 2; }
        else q = POST;
        scpy(b, pre, 10);
        p = b + slen(b);
        if (LIM) {
                dm_num(dmup, v + TP, k); dm_num(dmlo, v - TM, k);
        } else {
                p = dm_num(p, v, k);
                if (TOL) {
                        if (TP == TM) { scpy(p, "%%p", 4); p = dm_num(p + 3, TP, k); }
                        else {
                                dmup[0] = '+'; dm_num(dmup + 1, TP, k);
                                dmlo[0] = '-'; dm_num(dmlo + 1, TM, k);
                        }
                }
        }
        if (an) scpy(p, "%%d", 4); else scpy(p, q, 32);
        if (ALT && !an) {
                p += slen(p);
                *p++ = ' '; *p++ = '[';
                p = dm_num(p, v * ALTF, ALTD);
                scpy(p, APOST, 32);
                p += slen(p);
                *p++ = ']'; *p = 0;
        }
}

static double dm_w(char *s)
{
        ENT *e;
        double w;

        if (!*s || dmbad) return 0.0;
        if (!(e = mktext(0.0, 0.0, dth, 0.0, s, 0, 0))) { dmbad = 1; return 0.0; }
        w = v_textw(e);
        e_drop(e);
        return w;
}

static void dm_size()
{
        dth = style[csty].h > 0.0 ? style[csty].h : dimv[5] * SCA;
        dtw = dm_w(dmt);
        dtws = dmax(dm_w(dmup), dm_w(dmlo));
        if (dtws > 0.0 && dtw > 0.0) dtw += dth * 0.3;
        dtW = dtw + dtws;
        dtH = dtws > 0.0 ? dth * 2.5 : dth;
}

/* the text of e, that measures v */
static void dm_text(ENT *e, double v, char *pre, int an)
{
        static char m[140];
        char *u = (char *) (D(e) + 14), *p, *q;

        dm_meas(m, v, pre, an);
        if (!*u) scpy(dmt, m, 140);
        else {
                for (p = u, q = dmt; *p && !(p[0] == '<' && p[1] == '>') && q < dmt + 140; ) *q++ = *p++;
                *q = 0;
                if (p[0] == '<' && p[1] == '>') {
                        scpy(q, m, 140);
                        q += slen(q);
                        scpy(q, p + 2, (int) (dmt + 256 - q));
                } else {
                        if (*p) scpy(q, p, 116);
                        dmup[0] = dmlo[0] = 0;
                }
                if (!scmp(dmt, " ")) dmt[0] = 0;
        }
        dm_size();
}

static void dm_t1(char *s, double *p, double along, double up, double rot)
{
        double q[2];

        if (!*s || dmbad) return;
        dpol(q, p, along, rot);
        dpol(q, q, up, rot + 90.0);
        dm_put(mktext(q[0], q[1], dth, rot, s, 4, 0));
}

/* it is drawn with its centre in p */
static void dm_txt(double *p, double rot)
{
        double w;

        w = dtw - (dtws > 0.0 && dtw > 0.0 ? dth * 0.3 : 0.0);
        dm_t1(dmt, p, (w - dtW) / 2.0, 0.0, rot);
        w = (dtW - dtws) / 2.0;
        dm_t1(dmup, p, w, dth * 0.75, rot);
        dm_t1(dmlo, p, w, -dth * 0.75, rot);
}

/* the box of the text, turned dl degrees from the line: half of what it takes along the line and
 * across it, and half of the gap that the line needs */
static double dal, dac, dga;
static void dm_box(double dl)
{
        double c, s;

        dm_cs(dl, &c, &s);
        c = fabs(c); s = fabs(s);
        dal = (c * dtW + s * dtH) / 2.0;
        dac = (s * dtW + c * dtH) / 2.0;
        dga = c > 0.1 ? dtW / 2.0 / c : 1e9;
        if (s > 0.1) dga = dmin(dga, dtH * 0.5 / s);
        dga += dth * 0.4;
        if (dtW == 0.0) dal = dac = dga = 0.0;
}

/* a direction in which a text can be read from below or from the right */
static double readable(double a)
{
        a = norm(a);
        return a > 90.0001 && a < 270.0001 ? norm(a + 180.0) : a;
}

static void dm_seg0(double a, double b)
{
        if (b - a > 1e-9 * (fabs(a) + fabs(b))) dl_(lo_[0] + a * lc_, lo_[1] + a * ls_, lo_[0] + b * lc_, lo_[1] + b * ls_);
}

static void dm_seg(double a, double b)
{
        if (g1_ <= a || g0_ >= b || g1_ <= g0_) { dm_seg0(a, b); return; }
        dm_seg0(a, g0_);
        dm_seg0(g1_, b);
}

static void dm_arr(double x, double a, int k) { arrow(lo_[0] + x * lc_, lo_[1] + x * ls_, a, k); }

/* 0 horizontal, vertical or rotated, 1 aligned */
static void dm_lin(ENT *e)
{
        double *d = D(e), dir, pa, pb, h, v, t, q, ta, a, rot, sd, lo, hi, m, sg, cut[2], x, a_[2], b_[2];
        int k, tick = TSZ > 0.0, fits, ai, brk, user = e->b & 128, out = 0, first;

        dir = (e->b & 7) == 1 ? ang(P14[0] - P13[0], P14[1] - P13[1]) : DANG;
        dm_cs(dir, &lc_, &ls_);
        pa = dalong(P13); pb = dalong(P14);
        h = dhigh(P10);
        v = fabs(pb - pa);
        sd = pb < pa ? -1.0 : 1.0;
        first = pb < pa;                        /* which one is at the lower end */
        lo = dmin(pa, pb); hi = dmax(pa, pb);
        dxy(P10, pb, h);
        dxy(lo_, 0.0, h);
        for (k = 0; k < 2; k++) {               /* extension lines */
                double *o = P13 + k + k;
                x = k ? pb : pa;
                t = dhigh(o);
                if (SE(k) || fabs(h - t) <= EXO) continue;
                sg = h < t ? -1.0 : 1.0;
                dxy(a_, x, t + sg * EXO);
                dxy(b_, x, h + sg * EXE);
                dl_(a_[0], a_[1], b_[0], b_[1]);
        }
        dm_text(e, v, "", 0);
        ta = tick ? TSZ : ASZ;
        a = readable(dir);
        m = (pa + pb) / 2.0;
        rot = TIH ? 0.0 : a;
        dm_box(rot - dir);
        fits = 2.0 * (dga + ta) <= v;
        if (user) { t = dalong(P11); q = dhigh(P11) - h; }
        else {
                out = !fits && !TIX;            /* out, after the second one */
                if (out) { rot = TOH ? 0.0 : a; dm_box(rot - dir); }
                q = 0.0;
                if (fabs(norm(rot - a + 1.0) - 1.0) < 0.01) q = TAD ? dtH / 2.0 + dth * 0.5 : TVP * dth;
                if (fabs(norm(dir - a + 1.0) - 1.0) > 1.0) q = -q;      /* above, when it is read */
                t = out ? pb + sd * (ta * 2.5 + dal) : m;
                dxy(P11, t, h + q);
        }
        brk = dtW > 0.0 && fabs(q) < dac;
        ai = tick || (user ? v >= 2.0 * ta + (brk && fabs(t - m) < v / 2.0 ? 2.0 * dga : ta * 0.5) : fits);
        g0_ = 1.0; g1_ = 0.0;
        if (brk) { g0_ = t - dga; g1_ = t + dga; }
        for (k = 0; k < 2; k++) cut[k] = tick || dm_blk(k ^ first) < 0 ? 0.0 : ASZ;
        if (ai) {
                x = tick ? DLE : 0.0;
                dm_seg(lo + cut[0] - x, hi - cut[1] + x);
                x = brk ? t - sd * dga : t + sd * dal;                  /* and as far as the text */
                if (out || (user && brk && fabs(t - m) > v / 2.0)) {
                        if (t > hi) dm_seg0(hi, x > hi ? (user ? t - dga : x) : hi);
                        else dm_seg0(x < lo ? (user ? t + dga : x) : lo, lo);
                }
        } else {
                if (TOFL) dm_seg(lo, hi);
                if (!SOXD) {
                        x = lo - 2.0 * ta;
                        if (t < lo && !brk && out) x = t - dal;
                        else if (t < lo && brk && user) x = dmin(x, t + dga);
                        dm_seg(x, lo - cut[0]);
                        x = hi + 2.0 * ta;
                        if (t > hi && !brk && out) x = t + dal;
                        else if (t > hi && brk && user) x = dmax(x, t - dga);
                        dm_seg(hi + cut[1], x);
                }
        }
        if (tick) for (k = 0; k < 2; k++) {
                dxy(a_, k ? hi : lo, h);
                dpol(b_, a_, -TSZ, dir + 45.0);
                dpol(a_, a_, TSZ, dir + 45.0);
                dl_(b_[0], b_[1], a_[0], a_[1]);
        } else if (ai || !SOXD) {
                dm_arr(lo, ai ? dir + 180.0 : dir, first);
                dm_arr(hi, ai ? dir : dir + 180.0, !first);
        }
        dm_txt(P11, rot);
        bcopy_((char *) dml, (char *) d, (long) sizeof(dml));
        DANG = dml[12] = norm(dir);
        dmlk = 1;
}

/* 3 diameter, 4 radius */
static void dm_rad(ENT *e)
{
        double *d = D(e), cx, cy, r, a, c, s, w, x, y, rot, sg, q, t, cut;
        int dia = (e->b & 7) == 3, user = e->b & 128, in, brk;

        cx = P10[0]; cy = P10[1];
        if (dia) { cx = (cx + P15[0]) / 2.0; cy = (cy + P15[1]) / 2.0; }
        r = hyp(P15[0] - cx, P15[1] - cy);
        a = ang(P15[0] - cx, P15[1] - cy);
        dm_cs(a, &c, &s);
        dm_text(e, dia ? r * 2.0 : r, dia ? "%%c" : "R", 0);
        lo_[0] = cx; lo_[1] = cy; lc_ = c; ls_ = s;
        in = user ? hyp(P11[0] - cx, P11[1] - cy) < r : TIX;
        rot = (in ? TIH : TOH) ? 0.0 : readable(a);
        dm_box(rot - a);
        w = DLEN > 0.0 ? DLEN : ASZ * 2.0;
        sg = c < 0.0 ? -1.0 : 1.0;
        x = P15[0] + w * c; y = P15[1] + w * s;         /* the end of the leader */
        if (!user) {
                t = in ? (dia ? 0.0 : (r - ASZ) / 2.0) : r + w + dga;
                P11[0] = cx + t * c; P11[1] = cy + t * s;
                if (!in && rot == 0.0) { P11[0] = x + sg * (ASZ * 1.5 + dtW / 2.0); P11[1] = y; }
        }
        t = dalong(P11) - dalong(lo_);
        q = dhigh(P11) - dhigh(lo_);
        brk = in && dtW > 0.0 && fabs(q) < dac;
        g0_ = 1.0; g1_ = 0.0;
        if (brk) { g0_ = t - dga; g1_ = t + dga; }
        cut = dm_blk(1) < 0 ? 0.0 : ASZ;
        dm_seg(dia ? cut - r : 0.0, r - cut);
        dm_arr(r, a, 1);
        if (dia) dm_arr(-r, a + 180.0, 0);
        if (!in) {
                if (rot != 0.0) {
                        if (user && fabs(q) >= dac) dl_(P15[0], P15[1], P11[0] - c * dga, P11[1] - s * dga);
                        else dm_seg0(r, t - dga);
                } else {
                        if (user) {
                                sg = P11[0] < P15[0] ? -1.0 : 1.0;
                                x = P11[0] - sg * (ASZ * 1.5 + dtW / 2.0); y = P11[1];
                        }
                        dl_(P15[0], P15[1], x, y);
                        if (dtW > 0.0) dl_(x, y, x + sg * ASZ, y);
                }
        }
        dm_txt(P11, rot);
}

static void dm_arc(double *o, double r, double a, double da)
{
        if (da > 1e-6 && !dmbad) dm_put(mkarc(o[0], o[1], r, a, da));
}

/* 2 between two lines, 5 a centre and two points */
static void dm_ang(ENT *e)
{
        double *d = D(e), o[4], *l, r, t0, t1, tl, da, g, x, ta = ASZ, tm, c, s, rot, q, len, a_[2];
        PRIM p, p2;
        int k, user = e->b & 128, ai, brk, three = (e->b & 7) == 5;

        p.arc = p2.arc = 0;
        p.x0 = P13[0]; p.y0 = P13[1]; p.x1 = P14[0]; p.y1 = P14[1];
        p2.x0 = P15[0]; p2.y0 = P15[1]; p2.x1 = P10[0]; p2.y1 = P10[1];
        if (three) {
                l = P10;
                o[0] = P15[0]; o[1] = P15[1];
                t0 = ang(P13[0] - o[0], P13[1] - o[1]); t1 = ang(P14[0] - o[0], P14[1] - o[1]);
        } else {
                l = P16;
                if (!isect(&p, &p2, o, 3)) { dmbad = 1; pr("\nLines are parallel."); return; }
                t0 = ang(p.x1 - p.x0, p.y1 - p.y0); t1 = ang(p2.x1 - p2.x0, p2.y1 - p2.y0);
        }
        r = hyp(l[0] - o[0], l[1] - o[1]);
        if (r <= 0.0) { dmbad = 1; return; }
        tl = ang(l[0] - o[0], l[1] - o[1]);
        da = norm(t1 - t0);
        k = 0;                                  /* 1: t0 is now of the second line */
        if (da > 180.0) { t0 = t1; da = 360.0 - da; k = 1; }
        if (!inarc(tl, t0, da)) {               /* one of the other three angles */
                if (three) { t0 = norm(t0 + da); da = 360.0 - da; k = !k; }
                else if (inarc(tl, t0 + 180.0, da)) t0 = norm(t0 + 180.0);
                else {
                        t0 = norm(t0 + da + (inarc(tl, t0 + da, 180.0 - da) ? 0.0 : 180.0));
                        da = 180.0 - da;
                        k = !k;
                }
        }
        for (ai = 0; ai < 2; ai++) {            /* extension lines, if the arc is not on the line */
                double *u = three ? P13 + (ai ^ k) * 2 : (ai ^ k) ? P15 : P13, *w = three ? u : (ai ^ k) ? P10 : P14;
                dm_cs(ai ? t0 + da : t0, &lc_, &ls_);
                x = dmax(dalong(u), dalong(w)) - dalong(o) + EXO;
                if (SE(ai ^ k) || r <= x) continue;
                lo_[0] = o[0]; lo_[1] = o[1];
                dm_seg0(x, r + EXE);
        }
        dm_text(e, da, "", 1);
        len = r * RAD(da);
        tm = user ? ang(P11[0] - o[0], P11[1] - o[1]) : t0 + da / 2.0;
        rot = TIH ? 0.0 : readable(tm - 90.0);
        dm_box(rot - tm + 90.0);
        ai = len >= 2.4 * ta;
        if (user) q = hyp(P11[0] - o[0], P11[1] - o[1]) - r;
        else {
                q = 0.0;
                dm_cs(tm, &c, &s);
                if (dtW > 0.0 && 2.0 * (dga + ta) > len && !TIX) q = dac + dth * 0.5;
                else if (!TIH || (rot == 0.0 && c == 0.0)) {
                        q = TAD ? dtH / 2.0 + dth * 0.5 : TVP * dth;
                        if (s * cos(RAD(rot)) - c * sin(RAD(rot)) < 0.0) q = -q;
                }
                dpol(P11, o, r + q, tm);
        }
        brk = dtW > 0.0 && fabs(q) < dac && inarc(tm, t0, da);
        if (brk) {
                g = DEG(dga / r);
                x = norm(tm - t0);
                dm_arc(o, r, t0, x - g);
                dm_arc(o, r, tm + g, da - x - g);
        } else dm_arc(o, r, t0, da);
        if (!ai && !SOXD) {
                g = DEG(2.0 * ta / r);
                dm_arc(o, r, t0 - g, g);
                dm_arc(o, r, t0 + da, g);
        }
        for (k = 0; k < 2; k++) {
                tl = k ? t0 + da : t0;
                dpol(a_, o, r, tl);
                arrow(a_[0], a_[1], (k != 0) == ai ? tl + 90.0 : tl - 90.0, k);
        }
        dm_txt(P11, rot);
}

/* ---- the entity */
/* a new one, without its picture yet; s = its text */
ENT *dm_new(int type, char *s)
{
        ENT *e = e_new(T_DIM, 112L + slen(s) + 1);

        if (!e) return 0;
        e->b = type;
        e->c = (int) (e->size - sizeof(ENT));
        scpy((char *) (D(e) + 14), s, 256);
        return e;
}

/* its picture, made again: e has to be the last one of the drawing. 0 = it cannot be */
int dm_regen(ENT *e)
{
        aend = (char *) DIM0(e);
        dmin_ = 1; dmbad = 0;
        switch (e->b & 7) {
        case 0: case 1: dm_lin(e); break;
        case 2: case 5: dm_ang(e); break;
        case 3: case 4: dm_rad(e); break;
        }
        dmin_ = 0;
        e->size = aend - (char *) e;
        return !dmbad;
}

/* a piece that comes out of the dimension o */
void dm_free(ENT *e, ENT *o)
{
        if (!e->lay) e->lay = o->lay;
        if (e->col == 255) e->col = o->col;
        if (e->lt == 255) e->lt = o->lt;
}

/* a new one is ready: with DIMASO off only its pieces stay */
static void dm_end(ENT *e)
{
        ENT o, *n;

        if (!dm_regen(e)) { e_drop(e); return; }
        if (ASO) { e_show(e); return; }
        o = *e;
        n = DIM0(e);
        bcopy_((char *) e, (char *) n, (long) (aend - (char *) n));
        aend -= (char *) n - (char *) e;
        for (; (char *) e < aend; e = NEXT(e)) { dm_free(e, &o); e_show(e); }
}

/* the same dimension, with another text (0: its own). Without picture */
static ENT *dm_copy(ENT *o, char *s)
{
        ENT *e = dm_new(o->b, s ? s : (char *) (D(o) + 14));

        if (!e) return 0;
        bcopy_((char *) D(e), (char *) D(o), 112L);
        e_like(e, o);
        return e;
}

/* STRETCH: mv moves a point if it is in the window. How many have moved; e is the last one */
int dm_stretch(ENT *e, int (*mv)(), TR *t)
{
        static uc pts[6] = { 0x0D, 0x0D, 0x3D, 0x11, 0x11, 0x1D };      /* which ones: bit 0 = 10, 1 = 11, 2 = 13... */
        double *d = D(e);
        int k, n = 0, all = 0, tx, m = (e->b & 7) > 5 ? 0x0D : pts[e->b & 7];
        ENT *in;

        tx = (*mv)(P11);
        for (k = 0; k < 6; k++) if (m >> k & 1) { all++; n += (*mv)(d + k + k); }
        if (!n && !tx) return 0;
        if (n == all || (e->b & 7) > 5) {
                if (!tx) { P11[0] += t->tx; P11[1] += t->ty; }
                for (in = DIM0(e); in < NEXT(e); in = NEXT(in)) xform(in, t);
                return 1;
        }
        if (!n) e->b |= 128;                    /* only the text */
        dm_regen(e);
        return 1;
}

/* ---- the commands. The text: "" = the measure */
static char dmut[122];
static int dimtext(double v, char *pre, int an)
{
        static char t[140];
        int k, l = LIM;

        LIM = 0;
        dm_meas(t, v, pre, an);
        LIM = l;
        pr("\nDimension text <%s>: ", t);
        k = getln("", I_STR, (double *) 0, (double *) 0);
        if (k == G_CAN) return 0;
        dmut[0] = 0;
        if (k == G_STR) scpy(dmut, ibuf, 120);
        return 1;
}

/* mode 1 horizontal, 2 vertical, 3 aligned, 4 rotated */
static void dimlin(int mode)
{
        double a[3], b[3], l[3], dir = 0.0, *d;
        ENT *e;
        PRIM p;
        int k;

        if (mode == 4 && getang("\nDimension line angle <0>: ", (double *) 0, &dir) == G_CAN) return;
        k = getpt("\nFirst extension line origin or RETURN to select: ", (double *) 0, a);
        if (k == G_NUL) {
                if (!(e = pickone("\nSelect line, arc, or circle: ", l)) || prim1(e, l, &p) < 0) return;
                if (p.arc && p.a1 >= 360.0) {
                        a[0] = p.cx - p.r; b[0] = p.cx + p.r; a[1] = b[1] = p.cy;
                        if (mode == 2) { a[0] = b[0] = p.cx; a[1] = p.cy - p.r; b[1] = p.cy + p.r; }
                } else { a[0] = p.x0; a[1] = p.y0; b[0] = p.x1; b[1] = p.y1; }
        } else {
                if (k != G_PT) return;
                if (getpt("\nSecond extension line origin: ", a, b) != G_PT) return;
        }
        if (getpt("\nDimension line location: ", b, l) != G_PT) return;
        if (mode == 2) dir = 90.0;
        if (mode == 3) dir = ang(b[0] - a[0], b[1] - a[1]);
        dm_cs(dir, &lc_, &ls_);
        if (!dimtext(fabs(dalong(b) - dalong(a)), "", 0)) return;
        if (!(e = dm_new(mode == 3, dmut))) return;
        d = D(e);
        for (k = 0; k < 2; k++) { P10[k] = l[k]; P13[k] = a[k]; P14[k] = b[k]; }
        DANG = norm(dir);
        dm_end(e);
}

/* BASELINE: from the first origin of the last one, farther. CONTINUE: from its second one */
static void dimnext(int cont)
{
        double p[3], *d, h, lo, hi, t;
        ENT *e, *o = 0;
        int k;

        if (ASO) {
                dmlk = 0;
                EACH(e) if (e->type == T_DIM && (e->b & 7) < 2) o = e;
        }
        if (o) { bcopy_((char *) dml, (char *) D(o), (long) sizeof(dml)); dmlk = 1; }
        k = dmlk ? getpt("\nSecond extension line origin or RETURN to select: ", dml + (cont ? 6 : 4), p) : G_NUL;
        if (k == G_NUL) {
                e = pickone(cont ? "\nSelect continued dimension: " : "\nSelect base dimension: ", p);
                if (!e) return;
                if (e->type != T_DIM || (e->b & 7) > 1) { pr("\nIt is not a linear dimension."); return; }
                bcopy_((char *) dml, (char *) D(e), (long) sizeof(dml));
                dmlk = 1;
                dm_cs(dml[12], &lc_, &ls_);     /* the extension line nearest to where it was picked */
                t = dalong(p);
                lo = fabs(t - dalong(dml + 4)); hi = fabs(t - dalong(dml + 6));
                if (cont ? lo < hi : hi < lo) for (k = 4; k < 6; k++) { t = dml[k]; dml[k] = dml[k + 2]; dml[k + 2] = t; }
                k = getpt("\nSecond extension line origin: ", dml + (cont ? 6 : 4), p);
        }
        if (k != G_PT) return;
        dm_cs(dml[12], &lc_, &ls_);
        h = dhigh(dml);
        d = dml + (cont ? 6 : 4);
        lo = dalong(dml + 4); hi = dalong(dml + 6); t = dalong(dml + 2);
        if (!cont || (t - lo) * (t - hi) > 0.0)         /* (the last one has its text where this one goes) */
                h += h < dhigh(d) ? -DLI : DLI;
        if (!dimtext(fabs(dalong(p) - dalong(d)), "", 0)) return;
        lo = d[0]; hi = d[1];
        if (!(e = dm_new(0, dmut))) return;
        d = D(e);
        P13[0] = lo; P13[1] = hi; P14[0] = p[0]; P14[1] = p[1];
        dxy(P10, 0.0, h);
        DANG = dml[12];
        dm_end(e);
}

static void dimrad(int dia)
{
        double pt[3], a, *d;
        ENT *e;
        PRIM p;

        if (!(e = pickone("\nSelect arc or circle: ", pt))) return;
        if (prim1(e, pt, &p) < 0 || !p.arc) { pr("\nObject selected is not a circle or arc"); return; }
        if (!dimtext(dia ? p.r * 2.0 : p.r, dia ? "%%c" : "R", 0)) return;
        a = ang(pt[0] - p.cx, pt[1] - p.cy);
        if (!(e = dm_new(dia ? 3 : 4, dmut))) return;
        d = D(e);
        dpol(P15, &p.cx, p.r, a);
        dpol(P10, &p.cx, dia ? -p.r : 0.0, a);
        dm_end(e);
}

static void dimcen()
{
        double pt[3], m = CEN, r;
        ENT *e;
        PRIM p;
        int k;

        if (!(e = pickone("\nSelect arc or circle: ", pt)) || prim1(e, pt, &p) < 0 || !p.arc) return;
        if (m == 0.0) return;
        r = p.r - m;                            /* (m < 0: lines, a little longer than the circle) */
        m = fabs(m);
        dl_(p.cx - m, p.cy, p.cx + m, p.cy);
        dl_(p.cx, p.cy - m, p.cx, p.cy + m);
        if (CEN < 0.0 && r > m * 2.0) for (k = -1; k < 2; k += 2) {
                dl_(p.cx + k * m * 2.0, p.cy, p.cx + k * r, p.cy);
                dl_(p.cx, p.cy + k * m * 2.0, p.cx, p.cy + k * r);
        }
}

static void dimang()
{
        double a[3], b[3], l[3], o[4], *d;
        ENT *e, *f;
        PRIM p, q;

        if (!(e = pickone("\nSelect first line: ", a)) || prim1(e, a, &p) < 0) return;
        if (!(f = pickone("\nSecond line: ", b)) || prim1(f, b, &q) < 0) return;
        if (p.arc || q.arc || !isect(&p, &q, o, 3)) { pr("\nLines are parallel."); return; }
        if (getpt("\nEnter dimension line arc location: ", o, l) != G_PT) return;
        if (!(e = dm_new(2, ""))) return;
        d = D(e);
        P13[0] = p.x0; P13[1] = p.y0; P14[0] = p.x1; P14[1] = p.y1;
        P15[0] = q.x0; P15[1] = q.y0; P10[0] = q.x1; P10[1] = q.y1;
        P16[0] = l[0]; P16[1] = l[1];
        if (!dm_regen(e)) { e_drop(e); return; }        /* (to know the angle) */
        pr("\nDimension text <%s>: ", dmt);
        bcopy_((char *) dml, (char *) d, 112L);
        dmlk = 0;
        e_drop(e);
        if (getln("", I_STR, (double *) 0, (double *) 0) == G_CAN) return;
        if (!(e = dm_new(2, ibuf))) return;
        bcopy_((char *) D(e), (char *) dml, 112L);
        dm_end(e);
}

static void dimlea()
{
        double a[3], b[3], w;
        int n = 0;

        if (getpt("\nLeader start: ", (double *) 0, a) != G_PT) return;
        while (getpt("\nTo point: ", a, b) == G_PT) {
                if (!n++) arrow(a[0], a[1], ang(a[0] - b[0], a[1] - b[1]), 1);
                w = b[0] - a[0];
                dl_(a[0], a[1], b[0], b[1]);
                a[0] = b[0]; a[1] = b[1];
        }
        if (!n || cancelled) return;
        if (getln("\nDimension text: ", I_STR, (double *) 0, (double *) 0) != G_STR) return;
        scpy(dmt, ibuf, 256);
        dmup[0] = dmlo[0] = 0;
        dm_size();
        w = w < 0.0 ? -1.0 : 1.0;
        dl_(a[0], a[1], a[0] + w * ASZ, a[1]);
        a[0] += w * (ASZ * 1.5 + dtW / 2.0);
        dm_txt(a, 0.0);
}

/* 1 HOMETEXT, 2 NEWTEXT, 3 UPDATE: what is selected, made again */
static void dimredo(int what)
{
        int i;
        ENT *e;

        if (what == 2) {
                if (getln("\nEnter new dimension text: ", I_STR, (double *) 0, (double *) 0) == G_CAN) return;
                scpy(dmut, ibuf, 120);
        }
        if (select_((ENT ***) 0) < 1) return;
        for (i = 0; i < nsel; i++) {
                if (sel[i]->type != T_DIM || (sel[i]->b & 7) > 5) continue;
                if (!(e = dm_copy(sel[i], what == 2 ? dmut : (char *) 0))) return;
                if (what == 1) e->b &= ~128;
                if (!dm_regen(e)) { e_drop(e); continue; }
                ed_put(i, e);
        }
}

static void dimsty()
{
        char n[18];
        int k;

        pr("\nNew text style <%s>: ", style[csty].name);
        if (getstr("", n, 16) != G_STR) return;
        for (k = 0; k < nsty; k++) if (!scmpi(style[k].name, n)) { csty = k; modified = 1; return; }
        pr("\nUnknown style: use STYLE to create it.");
}

extern int setvar(char *n);
static void dim(int one)
{
        int k;

        for (;;) {
                k = getln("\nDim: ", 0, (double *) 0, (double *) 0);
                if (k == G_CAN) return;
                if (k == G_NUL) { if (one) return; continue; }
                u_new();                        /* U: one dimension */
                dmbad = dmin_ = 0;
                switch (kw("HORizontal VERtical ALIgned ROTated RADius DIAmeter ANGular LEAder CENter EXIT REDraw UNDo BASeline CONtinue HOMetext NEWtext UPDate STAtus STYle U")) {
                case 1: dimlin(1); break;
                case 2: dimlin(2); break;
                case 3: dimlin(3); break;
                case 4: dimlin(4); break;
                case 5: dimrad(0); break;
                case 6: dimrad(1); break;
                case 7: dimang(); break;
                case 8: dimlea(); break;
                case 9: dimcen(); break;
                case 10: return;
                case 11: v_redraw(); break;
                case 12: case 20: u_step(-1); break;
                case 13: dimnext(0); break;
                case 14: dimnext(1); break;
                case 15: dimredo(1); break;
                case 16: dimredo(2); break;
                case 17: dimredo(3); break;
                case 18: u_text(); dm_list(); break;
                case 19: dimsty(); break;
                default: if (!setvar(ibuf)) pr("\nUnknown command.");
                }
                cancelled = 0;
                if (one) return;
        }
}
void c_dim() { dim(0); }
void c_dim1() { dim(1); }
