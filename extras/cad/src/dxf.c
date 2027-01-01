/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * dxf.c - files, and the drawings as ASCII DXF
 *
 * It writes what Release 10 wrote (AC1006) and reads also the ones of later releases
 * if their entities are known. What is not known is counted and skipped. A hatched
 * area does not exist in the DXF of then: it is a closed POLYLINE with a comment
 * (group 999) in front, which other programs skip. */
#include "cad.h"

/* ---- reading and writing: one file of each at a time */
#define FBUF 4096
char rbuf[FBUF], wbuf[FBUF];          /* (attr.c uses wbuf when no file is being written) */
static int rh, rn, rp, wh, wn, werr;
extern int luprec, auprec;
static double dorg[2];

int f_open(char *name)
{
        rh = sys_open(name);
        rn = rp = 0;
        return !DOS_ERR;
}

int f_getc()
{
        if (rp >= rn) {
                rn = (int) dos_read(rh, FBUF, rbuf);
                rp = 0;
                if (rn <= 0 || DOS_ERR) { rn = 0; return -1; }
        }
        return (uc) rbuf[rp++];
}

long f_read(char *b, int n)
{
        long k = dos_read(rh, n, b);

        return DOS_ERR ? 0L : k;
}

void f_close_r() { dos_close(rh); }

int f_create(char *name)
{
        wh = dos_create(name, 0);
        wn = werr = 0;
        return !DOS_ERR;
}

static void wflush()
{
        if (!wn) return;
        if (!werr && (dos_write(wh, wn, wbuf) != wn || DOS_ERR)) werr = 1;
        wn = 0;
}

static void wputc(int c)
{
        if (wn == FBUF) wflush();
        wbuf[wn++] = c;
}

int f_close()
{
        wputc(26);
        wflush();
        dos_close(wh);
        if (DOS_ERR) werr = 1;
        return !werr;
}

void f_putc(int c) { wputc(c); }

/* ---- groups */
static int gcode, gagain, ghatch, geof, gwant;  /* gwant: the comments of a hatch too (999, CADH) */
static char gval[258];

static int gline_(char *b, int max)
{
        int c, n = 0;

        while ((c = f_getc()) >= 0 && c != 26 && c != '\n') if (c != 13 && n < max) b[n++] = c;
        while (n && b[n - 1] == ' ') n--;
        b[n] = 0;
        if ((c < 0 || c == 26) && !n) { geof = 1; return 0; }
        return 1;
}

static int rdgrp()
{
        char b[12], *p;
        int neg;

        if (gagain) { gagain = 0; return 1; }
        do {
                if (!gline_(b, 10) || !gline_(gval, 255)) { gcode = 0; scpy(gval, "EOF", 4); if (geof) return 0; }
                for (p = b; *p == ' '; p++) ;
                neg = *p == '-';
                if (neg) p++;
                for (gcode = 0; *p >= '0' && *p <= '9'; p++) gcode = gcode * 10 + *p - '0';
                if (neg) gcode = -gcode;
                if (gcode == 999 && !sncmpi(gval, "CAD HATCH ", 10)) {
                        p = gval + 10;
                        ghatch = (int) str2d(&p) + 1;
                }
        } while (gcode == 999 && !(gwant && !sncmpi(gval, "CADH", 4)));
        return 1;
}

static double gnum() { char *p = gval; return str2d(&p); }

static int gint()
{
        register char *p = gval;
        register int v = 0;
        int neg = 0;

        while (*p == ' ') p++;
        if (*p == '-') { neg = 1; p++; }
        for (; *p >= '0' && *p <= '9'; p++) v = v * 10 + *p - '0';
        return neg ? -v : v;
}

/* the groups of one entity or table entry */
static double gp_[7][3], g4[10], g5[3], g6[3];
static int g7[10], gseen, glay, gcolr, gltyp, gsty_, gfl66;
static char gprm[102], gname[34], gtext[258], gfont[14];

/* C:\\ACAD\\ROMANS.SHX -> ROMANS */
void rfont(char *d, char *s)
{
        char *p, *q = s;

        for (p = s; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') q = p + 1;
        for (p = q; *p && *p != '.'; p++) ;
        *p = 0;
        scpy(d, q, 13);
        upper(d);
}

static void rdent()
{
        int c, i;

        bzero_((char *) gp_, (long) sizeof(gp_));
        bzero_((char *) g4, (long) sizeof(g4));
        bzero_((char *) g7, (long) sizeof(g7));
        g5[0] = g5[1] = g5[2] = 0.0;
        g4[1] = g4[2] = g4[3] = 1.0;
        glay = gcolr = gltyp = gsty_ = gfl66 = gseen = 0;
        gprm[0] = gname[0] = gtext[0] = gfont[0] = 0;
        while (rdgrp()) {
                c = gcode;
                if (c == 0) { gagain = 1; return; }
                if (c >= 10 && c <= 39) {
                        i = c % 10;
                        if (i < 7) gp_[i][c / 10 - 1] = gnum();
                } else if (c >= 40 && c <= 49) { g4[c - 40] = gnum(); gseen |= 1 << (c - 40); }
                else if (c >= 50 && c <= 52) g5[c - 50] = gnum();
                else if (c >= 70 && c <= 79) g7[c - 70] = gint();
                else switch (c) {
                        case 1: scpy(gtext, gval, 256); break;
                        case 2: scpy(gname, gval, 32); break;
                        case 3: scpy(gprm, gval, 100); rfont(gfont, gval); break;
                        case 6:
                                if (!scmpi(gval, "BYLAYER")) gltyp = 0;
                                else if (!scmpi(gval, "BYBLOCK")) gltyp = 255;
                                else gltyp = (i = lt_find(gval)) < 0 ? 2 : i + 1;
                                break;
                        case 7: if ((gsty_ = sty_get(gval)) < 0) gsty_ = 0; break;
                        case 8: glay = lay_get(gval); break;
                        case 38: break;
                        case 62: i = gint(); gcolr = i == 0 ? 255 : i == 256 ? 0 : i; break;
                        case 66: gfl66 = gint(); break;
                        }
        }
        gagain = 1;
}

static void prop(ENT *e) { e->lay = glay; e->col = gcolr; e->lt = gltyp; }

static int nskip, nread;
static char skname[20];

static ENT *vert(ENT *e, double x, double y, double z, double bu, double w0, double w1)
{
        VERT *v = (VERT *) aend;

        if (!room((long) sizeof(VERT))) return 0;
        v->x = x; v->y = y; v->z = z; v->bu = bu; v->w0 = w0; v->w1 = w1;
        aend += sizeof(VERT);
        e->size += sizeof(VERT);
        e->a++;
        return e;
}

/* closed polyline -> hatched area */
static void tohatch(ENT *e, int st)
{
        long n;

        VERT *v = V(e);
        double *d = D(e);
        int k;

        for (k = 0; k < e->a; k++, v++) { *d++ = v->x; *d++ = v->y; }
        e->type = T_HATCH;
        e->b = e->c = 0;
        n = sizeof(HPAT) + 2L * sizeof(HFAM);
        if (st && room(n)) { h_old(e, st); if (e->b) d = (double *) ((char *) d + n); }
        aend = (char *) d;
        e->size = aend - (char *) e;
}

/* the numbers of a hatch: in comments, one after another */
static char *hnp;
static int hnerr;
static double hnum()
{
        double v;

        while (*hnp == ' ' || *hnp == ',') hnp++;
        if (!*hnp) {
                if (hnerr || !rdgrp() || gcode != 999) { if (!hnerr) gagain = 1; hnerr = 1; return 0.0; }
                hnp = gval + 5;
        }
        v = str2d(&hnp);
        while (*hnp && *hnp != ',') hnp++;
        return v;
}

/* after "0 INSERT": it is one of our hatches. Its block has been left out */
static int rhatch()
{
        ENT *e;
        HPAT *h;
        double *d;
        float *f;
        char nm[20];
        int k, i, a, b, c, nf;

        hnerr = 0;
        for (hnp = gval + 5, k = 0; *hnp && *hnp != ',' && k < 19; ) nm[k++] = *hnp++;
        nm[k] = 0;
        a = (int) hnum(); b = (int) hnum(); c = (int) hnum(); nf = (int) hnum();
        if (hnerr || a < 3 || nf < 0 || nf > 500) { a = 0; nf = 0; hnerr = 1; }
        if (!(e = e_new(T_HATCH, a * 16L + (b ? sizeof(HPAT) + nf * (long) sizeof(HFAM) : 0L)))) return 0;
        e->a = a; e->b = b; e->c = c;
        for (k = 0, d = D(e); k < a && !hnerr; k++) { *d++ = hnum(); *d++ = hnum(); }
        if (b) {
                h = HP(e);
                scpy(h->name, nm, 20);
                h->nf = nf;
                h->mir = (int) hnum();
                h->x = hnum(); h->y = hnum(); h->sc = hnum(); h->ang = hnum();
                for (k = 0, f = (float *) (h + 1); k < nf && !hnerr; k++, f += 12) {
                        i = ((HFAM *) f)->nd = (int) hnum();
                        if (i < 0 || i > 6) { hnerr = 1; break; }
                        for (i += 5; i--; ) f[i] = hnum();
                }
        }
        gwant = 0;
        rdent();
        if (hnerr) { nskip++; scpy(skname, "HATCH", 20); e_drop(e); return 1; }
        prop(e);
        return 1;
}

/* TEXT, ATTDEF, ATTRIB: what rdent has read */
static ENT *rtext(int type)
{
        ENT *e;
        double *d;
        int k;

        e = type == T_TEXT ? e_new(T_TEXT, 72L + slen(gtext) + 1)
                : e_new(type, 72L + slen(gtext) + 1 + slen(gname) + 1 + slen(gprm) + 1);
        if (!e) return 0;
        prop(e);
        d = D(e);
        for (k = 0; k < 3; k++) d[k] = gp_[0][k];
        d[3] = g4[0]; d[4] = norm(g5[0]); d[5] = g4[1]; d[6] = g5[1];
        d[7] = gp_[1][0]; d[8] = gp_[1][1];
        e->a = g7[2]; e->b = type == T_TEXT ? g7[3] : g7[4];
        e->sty = gsty_;
        scpy((char *) (d + 9), gtext, 256);
        if (type != T_TEXT) {
                e->c = g7[0]; e->d2 = g7[3];
                scpy(att_tag(e), gname, 32);
                upper(att_tag(e));
                scpy(att_prm(e), gprm, 100);
        }
        return e;
}

/* the blocks *D of the file, dead, in case there is a DIMENSION that wants them: their name is
 * in pad. The dimension has the picture inside, so that it does not take a place in block[] */
#define ISDIM(n) (!sncmpi(n, "*D", 2))
static int dnum() { char *p = gname + 2; return (int) str2d(&p) + 1; }

static ENT *dblk()
{
        ENT *b;
        int k = dnum();

        for (b = (ENT *) arena; (char *) b < aend; b = NEXT(b)) if (b->type == T_DEAD && b->pad == k) return b;
        return 0;
}

static ENT *rdim()
{
        static uc at[6] = { 0, 1, 3, 4, 5, 6 };
        ENT *e, *b = 0;
        long n;
        int k;

        if (gname[0]) {
                if (ISDIM(gname)) b = dblk();
                else if ((k = blk_find(gname)) >= 0) b = block[k].e;
        }
        if (!(e = dm_new(g7[0] & ~32, gtext))) return 0;
        prop(e);
        for (k = 0; k < 6; k++) bcopy_((char *) (D(e) + k + k), (char *) gp_[at[k]], 16L);
        D(e)[12] = norm(g5[0]);
        D(e)[13] = g4[0];
        if (!b) {                               /* (without picture, or not there yet) */
                if ((g7[0] & 7) < 6) dm_regen(e);
                return e;
        }
        n = (char *) NEXT(b) - (char *) (D(b) + 3);
        if (!room(n)) { pr("\n** Out of memory **"); return 0; }
        bcopy_(aend, (char *) (D(b) + 3), n);
        aend += n;
        e->size += n;
        return e;
}

static int entity(char *n)
{
        ENT *e;
        double *d;
        int i, k, h, fl;
        double w0, w1;

        nread++;
        if (!scmp(n, "3DFACE") || !scmp(n, "SOLID") || !scmp(n, "TRACE")) {
                i = n[0];
                rdent();
                if (!(e = e_new(i == '3' ? T_FACE : T_SOLID, 96L))) return 0;
                prop(e);
                bcopy_((char *) D(e), (char *) gp_, 96L);
                e->a = i == '3' ? g7[0] : i == 'T';
                return 1;
        }
        if (!scmp(n, "LINE") || !scmp(n, "3DLINE")) {
                rdent();
                if (!(e = e_new(T_LINE, 48L))) return 0;
                prop(e);
                bcopy_((char *) D(e), (char *) gp_, 48L);
                return 1;
        }
        if (!scmp(n, "POINT") || !scmp(n, "CIRCLE") || !scmp(n, "ARC")) {
                i = n[0] == 'P' ? T_POINT : n[0] == 'C' ? T_CIRCLE : T_ARC;
                rdent();
                if (!(e = e_new(i, i == T_POINT ? 24L : i == T_CIRCLE ? 32L : 48L))) return 0;
                prop(e);
                d = D(e);
                for (k = 0; k < 3; k++) d[k] = gp_[0][k];
                if (i != T_POINT) d[3] = g4[0];
                if (i == T_ARC) { d[4] = g5[0]; d[5] = g5[1]; }
                return 1;
        }
        if (!scmp(n, "TEXT") || !scmp(n, "ATTRIB") || !scmp(n, "ATTDEF")) {
                rdent();
                return rtext(n[3] == 'D' ? T_ATTDEF : T_TEXT) != 0;     /* (an ATTRIB without its INSERT) */
        }
        if (!scmp(n, "DIMENSION")) { rdent(); return rdim() != 0; }
        if (!scmp(n, "INSERT")) {
                ENT *b = 0;
                gwant = 1;
                rdgrp();
                if (gcode == 999) { k = rhatch(); gwant = 0; return k; }
                gwant = 0;
                gagain = 1;
                rdent();
                if (ISDIM(gname)) b = dblk();
                if (!gname[0] || (k = blk_get(gname)) < 0) { nskip++; return 1; }
                if (b && !block[k].e) { b->type = T_BLOCK; b->pad = 0; b->a = k; block[k].e = b; }
                if (!(e = e_new(T_INSERT, 72L))) return 0;
                prop(e);
                d = D(e);
                e->a = k; e->b = g7[0]; e->c = g7[1];
                for (k = 0; k < 3; k++) { d[k] = gp_[0][k]; d[k + 3] = g4[k + 1]; }
                d[6] = norm(g5[0]); d[7] = g4[4]; d[8] = g4[5];
                while (rdgrp() && gcode == 0 && !scmp(gval, "ATTRIB")) {
                        ENT *a;
                        rdent();
                        gprm[0] = 0;
                        if (!(a = rtext(T_ATTRIB))) return 0;
                        e->size += a->size;
                }
                if (gcode == 0 && !scmp(gval, "SEQEND")) rdent(); else gagain = 1;
                return 1;
        }
        if (!scmp(n, "POLYLINE")) {
                h = ghatch; ghatch = 0;
                rdent();
                if (!(e = e_new(T_PLINE, 0L))) return 0;
                prop(e);
                fl = e->b = g7[0] & 0xFF; e->c = g7[1]; e->d2 = g7[2];
                w0 = g4[0]; w1 = gseen & 2 ? g4[1] : 0.0;
                while (rdgrp() && gcode == 0 && !scmp(gval, "VERTEX")) {
                        rdent();
                        if (g7[0] & 16 || fl & 64) continue;    /* control points; polyface */
                        if (!vert(e, gp_[0][0], gp_[0][1], gp_[0][2], gseen & 4 ? g4[2] : 0.0,
                            gseen & 1 ? g4[0] : w0, gseen & 2 ? g4[1] : w1)) {
                                pr("\n** Out of memory **");
                                return 0;
                        }
                }
                if (gcode == 0 && !scmp(gval, "SEQEND")) rdent(); else gagain = 1;
                if (fl & 64) { nskip++; e_drop(e); return 1; }
                if (h) tohatch(e, h - 1);
                return 1;
        }
        if (!scmp(n, "LWPOLYLINE")) {
                VERT *v = 0;
                w0 = 0.0; h = 0;
                if (!(e = e_new(T_PLINE, 0L))) return 0;
                glay = gcolr = gltyp = 0;
                while (rdgrp() && gcode) switch (gcode) {
                        case 8: glay = lay_get(gval); break;
                        case 62: i = gint(); gcolr = i == 0 ? 255 : i == 256 ? 0 : i; break;
                        case 6: gltyp = (i = lt_find(gval)) < 0 ? 0 : i + 1; break;
                        case 70: e->b = gint() & 1; break;
                        case 43: w0 = gnum(); break;
                        case 10: v = (VERT *) aend; if (!vert(e, gnum(), 0.0, 0.0, 0.0, w0, w0)) return 0; break;
                        case 20: if (v) v->y = gnum(); break;
                        case 42: if (v) v->bu = gnum(); break;
                        case 40: if (v) v->w0 = gnum(); break;
                        case 41: if (v) v->w1 = gnum(); break;
                }
                gagain = 1;
                prop(e);
                return 1;
        }
        i = !scmp(n, "SEQEND") || !scmp(n, "VIEWPORT");
        if (!i) { if (!nskip++) scpy(skname, n, 20); }
        rdent();
        return 1;
}

static double fbase[3];         /* $INSBASE of the file */
static int ldblk = -1;          /* all the file goes into this block; -1 = into the drawing */

static void header()
{
        char v[16];
        int k;
        double x;

        v[0] = 0;
        while (rdgrp() && gcode != 0) {
                if (gcode == 9) { scpy(v, gval, 16); continue; }
                if (!scmp(v, "$INSBASE") && gcode >= 10 && gcode < 40) { fbase[gcode / 10 - 1] = gnum(); continue; }
                if (ldblk >= 0) continue;               /* the settings are the ones of the drawing */
                k = gcode / 10 - 1;
                if (gcode >= 10 && gcode < 40) {
                        x = gnum();
                        if (!scmp(v, "$LIMMIN") && k < 2) lim[k] = x;
                        else if (!scmp(v, "$LIMMAX") && k < 2) lim[k + 2] = x;
                        else if (!scmp(v, "$VIEWDIR")) g6[k] = x;
                        else if (!scmp(v, "$VIEWCTR") && k < 2) view[MAXVIEW - 1].dir[k] = x;
                        else if (!scmp(v, "$SNAPUNIT") && k < 2) snapsp[k] = x;
                        else if (!scmp(v, "$GRIDUNIT") && k < 2) gridsp[k] = x;
                } else if (!scmp(v, "$VIEWSIZE")) view[MAXVIEW - 1].h = gnum();
                else if (!scmp(v, "$TEXTSIZE")) textsz = gnum();
                else if (!scmp(v, "$CLAYER")) clay = lay_get(gval);
                else if (!scmp(v, "$SNAPMODE")) snap = gint();
                else if (!scmp(v, "$GRIDMODE")) grid = gint();
                else if (!scmp(v, "$ORTHOMODE")) ortho = gint();
                else if (!scmp(v, "$ATTMODE")) attmode = gint();
                else if (!scmp(v, "$FILLMODE")) fill = gint();
                else if (!scmp(v, "$LUPREC")) luprec = gint();
                else if (!scmp(v, "$AUPREC")) auprec = gint();
                else if (!sncmpi(v, "$DIM", 4)) dm_set(dm_find(v), gval);
        }
        gagain = 1;
}

static void table(char *n)
{
        int k, ol = nlay, os = nsty;
        VIEW *v;

        rdent();
        if (!scmp(n, "LAYER") && gname[0]) {
                k = lay_get(gname);
                if (ldblk >= 0 && nlay == ol) return;   /* the one of the drawing stays */
                layer[k].frz = g7[0] & 1;
                layer[k].off = 0;
                if (gcolr < 0) { layer[k].off = 1; gcolr = -gcolr; }
                layer[k].col = gcolr == 255 || !gcolr ? 7 : gcolr;
                layer[k].lt = gltyp ? gltyp : 1;
        } else if (!scmp(n, "STYLE") && gname[0]) {
                if ((k = sty_get(gname)) < 0 || (ldblk >= 0 && nsty == os)) return;
                style[k].h = g4[0]; style[k].wf = g4[1] == 0.0 ? 1.0 : g4[1]; style[k].ob = g5[0];
                if (gfont[0]) scpy(style[k].font, gfont, 14);
                style[k].shx = 0;
        } else if (ldblk >= 0) return;
        else if (!scmp(n, "VIEW") && nview < MAXVIEW - 1) {
                v = &view[nview++];
                scpy(v->name, gname, 16);
                v->x = gp_[0][0]; v->y = gp_[0][1]; v->h = g4[0];
                for (k = 0; k < 3; k++) v->dir[k] = gp_[1][k];
        } else if (!scmp(n, "VPORT") && !scmpi(gname, "*ACTIVE") && g4[0] > 0.0) {
                if (gp_[6][0] != 0.0 || gp_[6][1] != 0.0 || gp_[6][2] != 0.0) bcopy_((char *) g6, (char *) gp_[6], 24L);
                view[MAXVIEW - 1].dir[0] = gp_[2][0]; view[MAXVIEW - 1].dir[1] = gp_[2][1];
                view[MAXVIEW - 1].h = g4[0];
        }
}

/* reads a drawing. merge: into the one that there is. 0 = no such file */
int dxf_load(char *name, int merge)
{
        ENT *e, *b, *all = 0;
        char n[34];
        int sec = 0, ok = 1, old = clay, bad = 0;
        int nb = nblk, nl = nlay, ns = nsty;
        long at;
        long cnt = 0;

        if (!f_open(name)) return 0;
        if (!merge) db_new();
        u_new();
        if (merge) u_touch();                   /* (what was undone goes away now) */
        at = aend - arena;
        fbase[0] = fbase[1] = fbase[2] = 0.0;
        gagain = ghatch = geof = nskip = nread = 0;
        skname[0] = 0;
        clay = 0;
        view[MAXVIEW - 1].h = 0.0;
        g6[0] = g6[1] = g6[2] = 0.0;
        while (ok && rdgrp()) {
                if (gcode != 0) { if (!cnt && !sec) { bad = 1; break; } continue; }
                scpy(n, gval, 32);
                cnt++;
                if (!scmp(n, "EOF")) break;
                if (!scmp(n, "SECTION")) {
                        rdgrp();
                        sec = !scmp(gval, "HEADER") ? 1 : !scmp(gval, "TABLES") ? 2 : !scmp(gval, "BLOCKS") ? 3
                                : !scmp(gval, "ENTITIES") ? 4 : 5;
                        if (sec == 1) {
                                if (merge && ldblk < 0) { sec = 5; continue; }
                                header();
                        } else if (sec == 4 && ldblk >= 0 && !all) {
                                if (inblk) inblk->size = aend - (char *) inblk;
                                inblk = 0;
                                if (!(all = e_new(T_BLOCK, 24L))) { ok = 0; break; }
                                all->a = ldblk;
                                all->lay = 0;
                                inblk = all;
                        }
                } else if (!scmp(n, "ENDSEC")) sec = 5;
                else if (sec == 2) { if (scmp(n, "TABLE")) table(n); }
                else if (sec == 3) {
                        if (!scmp(n, "BLOCK")) {
                                gwant = 1;
                                rdgrp();
                                gwant = 0;
                                if (gcode == 999) {             /* the lines of a hatch: they are not needed */
                                        while (rdgrp() && (gcode || (scmp(gval, "ENDBLK") && scmp(gval, "EOF")))) ;
                                        gagain = 1;
                                        continue;
                                }
                                gagain = 1;
                                rdent();
                                if (sncmpi(gname, "*M", 2) && sncmpi(gname, "*P", 2) && sncmpi(gname, "$M", 2) && sncmpi(gname, "$P", 2)) {
                                        int dm = ISDIM(gname), k = dm ? 0 : blk_get(gname);
                                        if (k < 0) { nskip++; continue; }
                                        b = e_new(T_BLOCK, 24L);
                                        if (!b) { ok = 0; break; }
                                        bcopy_((char *) D(b), (char *) gp_, 24L);
                                        b->a = k;
                                        b->lay = 0;
                                        inblk = b;
                                        if (dm) b->pad = dnum();
                                        else if (merge && (block[k].e || k == ldblk)) { b->type = T_DEAD; k = -1; }
                                        if (k >= 0 && !dm) block[k].e = b;
                                }
                        } else if (!scmp(n, "ENDBLK")) {
                                rdent();
                                if (inblk) {
                                        inblk->size = aend - (char *) inblk;
                                        if (inblk->pad) inblk->type = T_DEAD;           /* (see dblk) */
                                        else if (inblk->type == T_DEAD) e_drop(inblk);       /* there was one */
                                }
                                inblk = 0;
                        } else if (inblk) ok = entity(n);
                        else rdent();
                } else if (sec == 4) ok = entity(n);
                if (!(cnt & 63)) { if (u_key()) { ok = 0; break; } }
        }
        if (inblk) { inblk->size = aend - (char *) inblk; inblk = 0; }
        f_close_r();
        if (ldblk >= 0 && ok && !all) bad = 1;
        if (bad) pr("\nIt is not an ASCII DXF file.");
        if (ldblk >= 0) {
                clay = old;
                if (ok && !bad && all) {
                        bcopy_((char *) D(all), (char *) fbase, 24L);
                        b = block[ldblk].e;
                        block[ldblk].e = all;
                        if (!blk_uses(ldblk, ldblk, 0)) {
                                if (nskip) pr("\n%d not known (%s), skipped.", nskip, skname[0] ? skname : "-");
                                return 1;
                        }
                        block[ldblk].e = b;
                        pr("\nBlock %s references itself.", block[ldblk].name);
                }
                aend = arena + at;              /* nothing of it stays */
                nblk = nb; nlay = nl; nsty = ns;
                for (nb = 0; nb < nblk; nb++) if ((char *) block[nb].e >= aend) block[nb].e = 0;
                return -1;
        }
        if (!merge) {
                for (e = (ENT *) arena; (char *) e < aend; e = NEXT(e)) e->born = 0;
                db_pack(1L);                    /* (the blocks *D) */
                ulev = umax = 0;
                modified = 0;
                bcopy_((char *) insbase, (char *) fbase, 24L);
                if (g6[0] != 0.0 || g6[1] != 0.0 || g6[2] != 0.0) v_dir(g6[0], g6[1], g6[2]);
                else v_dir(0.0, 0.0, 1.0);
                vsc = 0.0;                      /* (0: all of it, see cmds.c) */
                if (view[MAXVIEW - 1].h > 0.0) {
                        vcx = view[MAXVIEW - 1].dir[0]; vcy = view[MAXVIEW - 1].dir[1];
                        vsc = (WY1 - WY0) / (view[MAXVIEW - 1].h * ASP);
                }
        } else {
                clay = old;
                for (e = (ENT *) (arena + at); (char *) e < aend; e = NEXT(e)) if (vis(e)) e_show(e);
        }
        pr("\n%d entities read.", nread);
        if (nskip) pr("  %d not known (%s), skipped.", nskip, skname[0] ? skname : "-");
        return 1;
}

/* the file is the block k: its header gives the base point, and the layers, styles and
 * blocks that the drawing already has stay as they are. 0 = no such file, -1 = it cannot be */
int dxf_block(char *name, int k)
{
        ldblk = k;
        k = dxf_load(name, 2);
        ldblk = -1;
        return k;
}

/* ---- writing */
static void ws(int code, char *s)
{
        char b[8], *p;
        int n;

        n = fmti(b, (long) code) - b;
        while (n++ < 3) wputc(' ');
        for (p = b; *p; p++) wputc(*p);
        wputc(13); wputc(10);
        while (*s) wputc(*s++);
        wputc(13); wputc(10);
}

static void wi(int code, int v) { char b[8]; fmti(b, (long) v); ws(code, b); }

static void wd(int code, double v)
{
        char b[32], *p = fmtd(b, v, 8);

        while (p[-1] == '0' && p[-2] != '.') p--;
        *p = 0;
        ws(code, b);
}

static void wp(int k, double *d, int z)
{
        wd(10 + k, d[0]); wd(20 + k, d[1]);
        if (z) wd(30 + k, d[2]);
}

static void wprop(char *n, ENT *e)
{
        if (n) ws(0, n);
        ws(8, layer[e->lay].name);
        if (e->col) wi(62, e->col == 255 ? 0 : e->col);
        if (e->lt) ws(6, e->lt == 255 ? "BYBLOCK" : ltype[e->lt - 1].name);
}

static void wp0(int k, double *d) { wp(k, d, 0); wd(30 + k, 0.0); }

static void wdnm(char *b, ENT *e) { scpy(b, e->type == T_DIM ? "*D" : "*X", 4); fmti(b + 2, (long) e->d2); }

/* a hatch: its lines, and in comments what it is */
static char whb[120];
static int whn;
static void whend() { if (whn > 5) { whb[whn] = 0; ws(999, whb); } scpy(whb, "CADH ", 6); whn = 5; }
static void whnum(double v)
{
        char *p = fmtd(whb + whn, v, 8);

        while (p[-1] == '0' && p[-2] != '.') p--;
        if (p[-1] == '0') p -= 2;
        *p++ = ',';
        whn = p - whb;
        if (whn > 80) whend();
}

static void whatch(ENT *e)
{
        double *d = D(e);
        HPAT *h = HP(e);
        float *f;
        int k, i;
        char *p;

        whn = 0; whend();
        for (p = e->b ? h->name : "SOLID"; *p; ) whb[whn++] = *p++;
        whb[whn++] = ',';
        whnum((double) e->a); whnum((double) e->b); whnum((double) e->c); whnum(e->b ? (double) h->nf : 0.0);
        for (k = 0; k < e->a; k++) { whnum(*d++); whnum(*d++); }
        if (e->b) {
                whnum((double) h->mir); whnum(h->x); whnum(h->y); whnum(h->sc); whnum(h->ang);
                for (k = 0, f = (float *) (h + 1); k < h->nf; k++, f += 12) {
                        i = ((HFAM *) f)->nd;
                        whnum((double) i);
                        for (i += 5; i--; ) whnum((double) f[i]);
                }
        }
        whend();
}

static void whprop(char *n) { ws(0, n); ws(8, "0"); wi(62, 0); ws(6, "CONTINUOUS"); }

static void whline(double *a, double *b)
{
        whprop(a == b ? "POINT" : "LINE");
        wp(0, a, 1);
        if (a != b) wp(1, b, 1);
}

static void whquad(double *q)
{
        int k;

        whprop("SOLID");
        for (k = 0; k < 4; k++) wp(k, q + 3 * k, 1);
}

static void went(ENT *e)
{
        double *d = D(e);
        VERT *v;
        ENT *a;
        int k;
        char b[20];

        switch (e->type) {
        case T_POINT: wprop("POINT", e); wp(0, d, 1); break;
        case T_LINE: wprop("LINE", e); wp(0, d, 1); wp(1, d + 3, 1); break;
        case T_CIRCLE: wprop("CIRCLE", e); wp(0, d, 1); wd(40, d[3]); break;
        case T_ARC: wprop("ARC", e); wp(0, d, 1); wd(40, d[3]); wd(50, d[4]); wd(51, d[5]); break;
        case T_SOLID: case T_FACE:
                wprop(e->type == T_FACE ? "3DFACE" : e->a ? "TRACE" : "SOLID", e);
                for (k = 0; k < 4; k++) wp(k, d + 3 * k, 1);
                if (e->type == T_FACE && e->a) wi(70, e->a);
                break;
        case T_TEXT: case T_ATTDEF: case T_ATTRIB:
                wprop(e->type == T_TEXT ? "TEXT" : e->type == T_ATTDEF ? "ATTDEF" : "ATTRIB", e);
                wp(0, d, 1); wd(40, d[3]);
                ws(1, (char *) (d + 9));
                if (e->type == T_ATTDEF) ws(3, att_prm(e));
                if (e->type != T_TEXT) {
                        ws(2, att_tag(e)); wi(70, e->c);
                        if (e->d2) wi(73, e->d2);
                }
                if (d[4] != 0.0) wd(50, d[4]);
                if (d[5] != 1.0) wd(41, d[5]);
                if (d[6] != 0.0) wd(51, d[6]);
                if (e->sty) ws(7, style[e->sty].name);
                if (e->a) wi(72, e->a);
                if (e->a || e->b) wp(1, d + 7, 0);
                break;
        case T_INSERT:
                if (!block[e->a].e) break;
                wprop("INSERT", e);
                if (ATT0(e) < NEXT(e)) wi(66, 1);
                ws(2, block[e->a].name);
                wp(0, d, 1);
                for (k = 0; k < 3; k++) if (d[3 + k] != 1.0) wd(41 + k, d[3 + k]);
                if (d[6] != 0.0) wd(50, d[6]);
                if (e->b > 1) { wi(70, e->b); wd(44, d[7]); }
                if (e->c > 1) { wi(71, e->c); wd(45, d[8]); }
                if (ATT0(e) >= NEXT(e)) break;
                for (a = ATT0(e); a < NEXT(e); a = NEXT(a)) went(a);
                ws(0, "SEQEND"); ws(8, layer[e->lay].name);
                break;
        case T_DIM:
                k = e->b & 7;
                wprop("DIMENSION", e);
                wdnm(b, e); ws(2, b);
                wp0(0, d); wp0(1, d + 2);
                if (k < 3 || k > 4) { wp0(3, d + 4); wp0(4, d + 6); }
                if (k > 1 && k < 6) wp0(5, d + 8);
                if (k == 2) wp0(6, d + 10);
                wi(70, e->b);
                if (*(char *) (d + 14)) ws(1, (char *) (d + 14));
                if (d[13] != 0.0) wd(40, d[13]);
                if (d[12] != 0.0 && !k) wd(50, d[12]);
                break;
        case T_PLINE:
                wprop("POLYLINE", e);
                wi(66, 1);
                if (e->b) wi(70, e->b);
                if (e->c) { wi(71, e->c); wi(72, e->d2); }
                for (v = V(e), k = 0; k < e->a; k++, v++) {
                        ws(0, "VERTEX");
                        ws(8, layer[e->lay].name);
                        wp(0, &v->x, 1);
                        if (v->w0 != 0.0 || v->w1 != 0.0) { wd(40, (double) v->w0); wd(41, (double) v->w1); }
                        if (v->bu != 0.0) wd(42, v->bu);
                }
                ws(0, "SEQEND"); ws(8, layer[e->lay].name);
                break;
        case T_HATCH:
                ws(0, "INSERT");
                whatch(e);
                wprop((char *) 0, e);
                wdnm(b, e); ws(2, b);
                wp0(0, dorg);
                break;
        }
}

/* what has to be written: the blocks, layers and styles in use */
uc *wmb, *wml, *wms;

static void wmark(ENT *e)
{
        ENT *end;

        wml[e->lay] = 1;
        if (e->type == T_DIM) { for (end = DIM0(e); end < NEXT(e); end = NEXT(end)) wmark(end); return; }
        if (e->type == T_TEXT || e->type >= T_ATTDEF) wms[e->sty] = 1;
        if (e->type == T_INSERT) for (end = ATT0(e); end < NEXT(e); end = NEXT(end)) wmark(end);
        if (e->type != T_INSERT || wmb[e->a]) return;
        wmb[e->a] = 1;
        if (!(e = block[e->a].e)) return;
        end = NEXT(e);
        for (e = (ENT *) (D(e) + 3); e < end; e = NEXT(e)) if (e->type) wmark(e);
}

static int wcnt(uc *m, int n) { int k = 0; while (n--) if (m[n]) k++; return k; }

/* the entities of the file, one after another: f does something with each */
static void weach(int what, void (*f)())
{
        ENT *e, *end;
        int i;

        if (what == W_SEL) { for (i = 0; i < nsel; i++) (*f)(sel[i]); }
        else if (what >= 0) {
                e = block[what].e;
                end = NEXT(e);
                for (e = (ENT *) (D(e) + 3); e < end; e = NEXT(e)) if (e->type) (*f)(e);
        } else EACH(e) (*f)(e);
}

/* the picture of a dimension is the block *D, with a number that no block has. Before: the blocks of
 * its arrows */
static void wblk();
static int wdn;
static void wdim(ENT *e)
{
        ENT *in;
        char b[10];

        if (e->type == T_HATCH) {
                do { e->d2 = wdn++; wdnm(b, e); } while (blk_find(b) >= 0);
                ws(0, "BLOCK"); ws(999, "CADH"); ws(8, "0"); ws(2, b); wi(70, 1);
                wp0(0, dorg);
                if (e->b) h_lines(e, (VM *) 0, whline); else h_quads(e, whquad);
                ws(0, "ENDBLK"); ws(8, "0");
                return;
        }
        if (e->type != T_DIM) return;
        for (in = DIM0(e); in < NEXT(e); in = NEXT(in)) if (in->type == T_INSERT) wblk(in->a);
        do { e->d2 = wdn++; wdnm(b, e); } while (blk_find(b) >= 0);
        ws(0, "BLOCK"); ws(8, "0"); ws(2, b); wi(70, 1);
        wp0(0, dorg);
        for (in = DIM0(e); in < NEXT(e); in = NEXT(in)) went(in);
        ws(0, "ENDBLK"); ws(8, "0");
}

/* a block, after the ones that it has inside: a reader can need them defined before */
static void wblk(int i)
{
        ENT *b = block[i].e, *e, *end;

        if (wmb[i] != 1 || !b) return;
        wmb[i] = 2;
        end = NEXT(b);
        for (e = (ENT *) (D(b) + 3); e < end; e = NEXT(e)) if (e->type == T_INSERT) wblk(e->a); else wdim(e);
        ws(0, "BLOCK"); ws(8, "0"); ws(2, block[i].name); wi(70, block[i].name[0] == '*' ? 1 : 0);
        wp(0, D(b), 1);
        for (e = (ENT *) (D(b) + 3); e < end; e = NEXT(e)) went(e);
        ws(0, "ENDBLK"); ws(8, "0");
}

/* the DIM variables: all, if there is a dimension; without them, the ones that are not as usual */
static int wdany;
static void wdhas(ENT *e)
{
        ENT *end;

        if (e->type == T_DIM) wdany = 1;
        if (e->type != T_BLOCK) return;
        end = NEXT(e);
        for (e = (ENT *) (D(e) + 3); e < end; e = NEXT(e)) if (e->type == T_DIM) wdany = 1;
}

static void wdvar(int what)
{
        int i, k;

        wdany = 0;
        weach(what, wdhas);
        for (i = 0; i < nblk; i++) if (wmb[i] && block[i].e) wdhas(block[i].e);
        if (wdany || luprec != 4) { ws(9, "$LUPREC"); wi(70, luprec); }
        if (wdany || auprec) { ws(9, "$AUPREC"); wi(70, auprec); }
        for (i = 0; i < NDV + NDI + NDS; i++) {
                if (!wdany && dm_isdef(i)) continue;
                ws(9, dmn[i]);
                k = i - NDV;
                if (i < NDV) wd(40, dimv[i]);
                else if (k < NDI) wi(70, dimi[k]);
                else ws(k == NDI ? 2 : 1, dims_[k - NDI]);
        }
}

static void wtab(char *n, int c) { ws(0, "TABLE"); ws(2, n); wi(70, c); }
static void wvar(char *n) { ws(9, n); }

int dxf_save(char *name) { return dxf_out(name, W_ALL, insbase); }

/* what: see cad.h. A part has no view: it will be seen whole */
int dxf_out(char *name, int what, double *base)
{
        int i, k, n;
        char *p, *q, b[20];
        double t, x, box[4];
        static char tmp[FNLEN];

        k = what == W_ALL;
        for (i = 0; i < nblk; i++) wmb[i] = k;
        for (i = 0; i < nlay; i++) wml[i] = k;
        for (i = 0; i < nsty; i++) wms[i] = k;
        wml[0] = wms[0] = 1;
        if (what == W_USED) wml[clay] = 1;
        if (!k) weach(what, wmark);
        wdn = 0;
        k = what == W_ALL || what == W_USED;
        /* with another name, until it is all there: a full disk does not spoil the old one */
        sys_tmp(tmp, name);
        if (!f_create(tmp)) return 0;
        ws(0, "SECTION"); ws(2, "HEADER");
        wvar("$ACADVER"); ws(1, "AC1006");
        wvar("$LIMMIN"); wd(10, lim[0]); wd(20, lim[1]);
        wvar("$LIMMAX"); wd(10, lim[2]); wd(20, lim[3]);
        if (base[0] != 0.0 || base[1] != 0.0 || base[2] != 0.0) { wvar("$INSBASE"); wp(0, base, 1); }
        if (k && plan && v_ext(box)) {
                wvar("$EXTMIN"); wd(10, box[0]); wd(20, box[1]);
                wvar("$EXTMAX"); wd(10, box[2]); wd(20, box[3]);
        }
        if (k) {
                wvar("$VIEWCTR"); wd(10, vcx); wd(20, vcy);
                wvar("$VIEWSIZE"); wd(40, (WY1 - WY0) / (vsc * ASP));
        }
        wvar("$VIEWDIR"); wp(0, vdir, 1);
        wvar("$ORTHOMODE"); wi(70, ortho);
        if (attmode != 1) { wvar("$ATTMODE"); wi(70, attmode); }
        wvar("$FILLMODE"); wi(70, fill);
        wvar("$TEXTSIZE"); wd(40, textsz);
        wvar("$SNAPMODE"); wi(70, snap);
        wvar("$SNAPUNIT"); wd(10, snapsp[0]); wd(20, snapsp[1]);
        wvar("$GRIDMODE"); wi(70, grid);
        wvar("$GRIDUNIT"); wd(10, gridsp[0]); wd(20, gridsp[1]);
        wvar("$CLAYER"); ws(8, layer[wml[clay] ? clay : 0].name);
        wdvar(what);
        ws(0, "ENDSEC");
        ws(0, "SECTION"); ws(2, "TABLES");
        wtab("LTYPE", NLT);
        for (i = 0; i < NLT; i++) {
                ws(0, "LTYPE"); ws(2, ltype[i].name); wi(70, 64); ws(3, ltype[i].desc); wi(72, 65);
                for (p = ltype[i].pat, k = 0, t = 0.0; *p; k++) { x = str2d(&p); t += fabs(x); if (*p == ',') p++; }
                wi(73, k); wd(40, t);
                for (p = ltype[i].pat; *p; ) { wd(49, str2d(&p)); if (*p == ',') p++; }
        }
        ws(0, "ENDTAB");
        wtab("LAYER", wcnt(wml, nlay));
        for (i = 0; i < nlay; i++) {
                if (!wml[i]) continue;
                ws(0, "LAYER"); ws(2, layer[i].name); wi(70, layer[i].frz ? 65 : 64);
                wi(62, layer[i].off ? -layer[i].col : layer[i].col);
                ws(6, ltype[layer[i].lt - 1].name);
        }
        ws(0, "ENDTAB");
        wtab("STYLE", wcnt(wms, nsty));
        for (i = 0; i < nsty; i++) {
                if (!wms[i]) continue;
                ws(0, "STYLE"); ws(2, style[i].name); wi(70, 0); wd(40, style[i].h); wd(41, style[i].wf);
                wd(50, style[i].ob); wi(71, 0); wd(42, textsz);
                for (p = style[i].font, q = b; *p; ) *q++ = *p++;
                *q = 0;
                ws(3, b); ws(4, "");
        }
        ws(0, "ENDTAB");
        n = what == W_ALL || what == W_USED ? nview : 0;
        wtab("VIEW", n);
        for (i = 0; i < n; i++) {
                ws(0, "VIEW"); ws(2, view[i].name); wi(70, 0); wd(40, view[i].h); wd(10, view[i].x); wd(20, view[i].y);
                wd(41, view[i].h * 2.0); wp(1, view[i].dir, 1);
        }
        ws(0, "ENDTAB");
        ws(0, "ENDSEC");
        ws(0, "SECTION"); ws(2, "BLOCKS");
        for (i = 0; i < nblk; i++) wblk(i);
        weach(what, wdim);
        ws(0, "ENDSEC");
        ws(0, "SECTION"); ws(2, "ENTITIES");
        weach(what, went);
        ws(0, "ENDSEC");
        ws(0, "EOF");
        if (!f_close()) { dos_delete(tmp); return 0; }
        dos_delete(name);
        dos_rename(tmp, name);
        return !DOS_ERR;
}
