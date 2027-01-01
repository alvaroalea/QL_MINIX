/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * dwg.c - reads the drawings of AutoCAD Release 10 (DWG, AC1006). Only reads: SAVE
 * writes DXF.
 *
 * The header has the places of the entities and the blocks, and 5 tables (size and number
 * of records, flags, place): blocks, layers, styles, line types, views. An entity is
 *   type.b flags.b size.w layer.w options.w, colour.b (flag 1), line type.b (flag 2),
 *   elevation.d (4), thickness.d (8), handle (32), and its data: little endian, IEEE doubles.
 * LINE and FACE in 3D, INSERT, BLOCK and the tables were checked with a real drawing. The
 * other entities come from what is known of the format; as each one has its size,
 * what does not have the right one is not drawn: it is counted, and the user is told. */
#include "cad.h"

static uc *dw, *dp, *de;        /* the file; the entity: where it goes, its end */
static int dbad, dnflat, dcnt, dover;
static int lmap[256], smap[64];
static int *bmap;
int *dwbm;
static int dnl, dns, dnb;

static int d_w(uc *p) { return p[0] | p[1] << 8; }
static long d_l(uc *p) { return (long) (ui) d_w(p + 2) << 16 | (ui) d_w(p); }

static double d_dbl(uc *p)
{
        double r;
        register uc *q = (uc *) &r + 8;
        register int i;

        for (i = 0; i < 8; i++) *--q = *p++;
        if ((d_w(p - 2) & 0x7FF0) == 0x7FF0) { dover = 1; return 0.0; }        /* not a number */
        return r;
}

static double rd_()
{
        if (dp + 8 > de) { dover = 1; return 0.0; }
        dp += 8;
        return d_dbl(dp - 8);
}
static int rb_() { if (dp >= de) { dover = 1; return 0; } return *dp++; }
static int rw_() { if (dp + 2 > de) { dover = 1; return 0; } dp += 2; return d_w(dp - 2); }

static void rs_(char *b, int max)       /* text: length.w and characters */
{
        int n = rw_(), k;

        if (n < 0 || n > de - dp) { dover = 1; n = 0; }
        for (k = 0; k < n; k++) if (k < max - 1) b[k] = dp[k];
        b[n < max ? n : max - 1] = 0;
        dp += n;
}

/* line type k of the drawing: one of ours + 1; 0 = it is not known */
static uc *ltb;
static int ltr, ltc;
static void d_name();
static int d_lt(int k)
{
        char n[34];

        if (k < 0 || k >= ltc) return 0;
        d_name(n, ltb + (long) k * ltr);
        return lt_find(n) + 1;
}

/* the centre of a view is from its target: here, from the origin */
static void d_center(VIEW *w, double *t)
{
        double s[3];
        int k;

        for (k = 0; k < 3; k++) s[k] = vdir[k];
        v_dir(w->dir[0], w->dir[1], w->dir[2]);
        for (k = 0; k < 3; k++) { w->x += t[k] * vax[k]; w->y += t[k] * vay[k]; }
        v_dir(s[0], s[1], s[2]);
}

/* the name is after the flags. (An odd address: bcopy_ cannot be used) */
static void d_name(char *b, uc *r) { scpy(b, (char *) r + 1, 32); }

/* what is left can only be the direction of the extrusion. 0 = the size is wrong */
static int d_end()
{
        double x, y, z;

        if (!dover && de - dp == 24) {
                x = rd_(); y = rd_(); z = rd_();
                if (z <= 0.0 || fabs(x) > 1e-6 || fabs(y) > 1e-6) dnflat++;
        }
        return !dover && dp == de;
}

static void d_p3(double *v) { v[0] = rd_(); v[1] = rd_(); rd_(); }      /* a point; its z is not used */

/* the entities from p to end, or to ENDBLK. 0 = no memory */
static int d_ents(uc *p, uc *end, double *base)
{
        ENT *e, *a, *b, *pl = 0, *ins = 0;
        long len;
        double *d, z, v[12], dz, ta;
        VERT *w;
        int t, f, op, lay, col, lt, i, n, k, k_ = 0;
        double pw0 = 0.0, pw1 = 0.0;
        static char s[258], tag[258];

        while (p + 8 <= end) {
                t = p[0]; f = p[1]; n = d_w(p + 2); lay = d_w(p + 4); op = d_w(p + 6);
                if (n < 8 || n > end - p) { dbad++; return 1; }
                dp = p + 8; de = p += n;
                dover = 0;
                if (t >= 128) continue;                 /* erased */
                if (t == 13) return 1;
                if (!(++dcnt & 63) && u_key()) return 1;
                if (pl && t != 20) pl = 0;
                if (t == 12) { base[0] = rd_(); base[1] = rd_(); continue; }
                if (t != 16) ins = 0;
                if (t == 17 || t == 24) continue;       /* SEQEND, VIEWPORT */
                if (t == 15) { dbad++; continue; }      /* (ATTDEF: how it is written is not known) */
                lay = lay >= 0 && lay < dnl ? lmap[lay] : 0;
                col = f & 1 ? rb_() : 0;
                if (col == 0 && f & 1) col = 255;
                lt = f & 2 ? rb_() : 0;                 /* (of the table: only if it is known) */
                lt = f & 2 ? (lt == 255 ? 255 : d_lt(lt)) : 0;
                z = 0.0;
                if (f & 4 && t != 21 && t != 22) z = rd_();
                if (f & 8) rd_();
                if (f & 32) { i = rb_(); while (i--) rb_(); }
                e = 0;
                switch (t) {
                case 1: case 21:                        /* LINE, 3D line */
                case 9: case 11: case 22:               /* TRACE, SOLID, 3DFACE */
                        i = t == 1 || t == 21 ? 2 : 4;
                        if (t < 20) k = de - dp >= i * 24 ? 3 : 2;
                        else k = f & 4 ? 2 : 3;
                        for (n = 0; n < i; n++) {
                                v[3 * n] = rd_(); v[3 * n + 1] = rd_();
                                v[3 * n + 2] = k == 3 ? rd_() : z;
                        }
                        n = op;
                        k = t == 22 && de - dp == 2 ? rw_() : 0;        /* hidden edges */
                        if (!d_end()) goto bad;
                        if (!(e = e_new(i == 2 ? T_LINE : t == 22 ? T_FACE : T_SOLID, i * 24L))) return 0;
                        bcopy_((char *) D(e), (char *) v, i * 24L);
                        e->a = t == 9 ? 1 : k;
                        break;
                case 2: case 3: case 8:                 /* POINT, CIRCLE, ARC */
                        i = t == 2 ? 2 : t == 3 ? 3 : 5;
                        for (n = 0; n < i; n++) v[n] = rd_();
                        if (t != 2 && !d_end()) goto bad;
                        if (dover) goto bad;
                        if (!(e = e_new(t == 2 ? T_POINT : t == 3 ? T_CIRCLE : T_ARC, t == 2 ? 24L : t == 3 ? 32L : 48L))) return 0;
                        d = D(e);
                        d[0] = v[0]; d[1] = v[1]; d[2] = z;
                        if (t != 2) d[3] = v[2];
                        if (t == 8) { d[4] = norm(DEG(v[3])); d[5] = norm(DEG(v[4])); }
                        break;
                case 7: case 16:                        /* TEXT, ATTRIB */
                        v[0] = rd_(); v[1] = rd_(); v[2] = rd_();
                        v[3] = 0.0; v[4] = 1.0; v[5] = v[6] = v[7] = 0.0;
                        rs_(s, 256);
                        if (t == 16) {
                                rs_(tag, 256);
                                i = rb_();
                                if (op & 1) rw_();
                                if (i & 1 && !ins) continue;    /* invisible */
                                k_ = i & 15;
                                op = op >> 1 & 0x7FFF;
                        }
                        if (op & 1) v[3] = DEG(rd_());
                        if (op & 2) v[4] = rd_();
                        if (op & 4) v[5] = DEG(rd_());
                        k = op & 8 ? rb_() : 0;
                        if (op & 16) rb_();
                        i = op & 32 ? rb_() : 0;
                        if (op & 64) { v[6] = rd_(); v[7] = rd_(); }
                        if (op & 128) { if (rd_() != 0.0) dnflat++; rd_(); rd_(); }
                        n = op & 256 ? rb_() : 0;
                        if (dover || dp != de) goto bad;
                        if (!(e = e_new(T_TEXT, 72L + slen(s) + 1))) return 0;
                        d = D(e);
                        d[0] = v[0]; d[1] = v[1]; d[2] = z; d[3] = v[2]; d[4] = norm(v[3]); d[5] = v[4]; d[6] = v[5];
                        d[7] = v[6]; d[8] = v[7];
                        e->a = i; e->b = n;
                        e->sty = k < dns ? smap[k] : 0;
                        scpy((char *) (d + 9), s, 256);
                        if (t == 16 && ins) {           /* it goes inside its INSERT */
                                e->lay = lay; e->col = col; e->lt = lt; e->c = k_;
                                e_drop(e);
                                tag[31] = 0;
                                if (!(a = att_mk(e, T_ATTRIB, s, tag, ""))) return 0;
                                ins->size += a->size;
                                continue;
                        }
                        break;
                case 14:                                /* INSERT */
                        k = rw_();
                        v[0] = rd_(); v[1] = rd_();
                        v[2] = v[3] = v[4] = 1.0; v[5] = v[6] = v[7] = 0.0;
                        if (op & 1) v[2] = rd_();
                        if (op & 2) v[3] = rd_();
                        if (op & 4) v[5] = DEG(rd_());
                        if (op & 8) v[4] = rd_();
                        i = op & 16 ? rw_() : 0;
                        n = op & 32 ? rw_() : 0;
                        if (op & 64) v[6] = rd_();
                        if (op & 128) v[7] = rd_();
                        if (!d_end() || k < 0 || k >= dnb || bmap[k] < 0) goto bad;
                        if (!(e = e_new(T_INSERT, 72L))) return 0;
                        d = D(e);
                        d[0] = v[0]; d[1] = v[1]; d[2] = z;
                        d[3] = v[2]; d[4] = v[3]; d[5] = v[4]; d[6] = norm(v[5]); d[7] = v[6]; d[8] = v[7];
                        e->a = bmap[k]; e->b = i; e->c = n;
                        ins = e;
                        break;
                case 23:                                /* DIMENSION: its picture is a block */
                        k = rw_();
                        if (dover || k < 0 || k >= dnb || bmap[k] < 0) goto bad;
                        bzero_((char *) v, (long) sizeof(v));
                        dz = 0.0;
                        d_p3(v); v[2] = rd_(); v[3] = rd_();
                        if (op & 1) { rd_(); rd_(); }
                        i = op & 2 ? rb_() : 0;
                        s[0] = 0;
                        if (op & 4) rs_(s, 256);
                        if (op & 8) d_p3(v + 4);
                        if (op & 16) d_p3(v + 6);
                        if (op & 32) d_p3(v + 8);
                        if (op & 64) { v[10] = rd_(); v[11] = rd_(); }
                        if (op & 128) dz = rd_();
                        ta = op & 256 ? DEG(rd_()) : 0.0;
                        if (op & 512) rd_();
                        if (op & 1024) rd_();
                        if (d_end()) {
                                b = block[bmap[k]].e;
                                if (!(e = dm_new(i & ~32, s))) return 0;
                                bcopy_((char *) D(e), (char *) v, 96L);
                                D(e)[12] = norm(ta); D(e)[13] = dz;
                                if (!b) {               /* (inside a block that comes before) */
                                        if ((i & 7) < 6) dm_regen(e);
                                        break;
                                }
                                len = (char *) NEXT(b) - (char *) (D(b) + 3);
                                if (!room(len)) { pr("\n** Out of memory **"); return 0; }
                                bcopy_(aend, (char *) (D(b) + 3), len);
                                aend += len; e->size += len;
                                b->type = T_DEAD;
                                block[bmap[k]].e = 0;
                                break;
                        }
                        /* it is not as expected: only its picture */
                        if (!(e = e_new(T_INSERT, 72L))) return 0;
                        D(e)[3] = D(e)[4] = D(e)[5] = 1.0;
                        e->a = bmap[k];
                        break;
                case 19:                                /* POLYLINE */
                        i = op & 1 ? rb_() : 0;
                        pw0 = op & 2 ? rd_() : 0.0;
                        pw1 = op & 4 ? rd_() : 0.0;
                        if (op & 8) { if (rd_() != 0.0) dnflat++; rd_(); rd_(); }
                        k = op & 16 ? rw_() : 0;
                        n = op & 32 ? rw_() : 0;
                        if (op & 64) rw_();
                        if (op & 128) rw_();
                        if (op & 256) rw_();
                        if (dover || dp != de) goto bad;
                        if (!(pl = e = e_new(T_PLINE, 0L))) return 0;
                        e->b = i; e->c = k; e->d2 = n;
                        v[8] = z;
                        break;
                case 20:                                /* VERTEX */
                        if (!pl) continue;              /* (of one that was not understood) */
                        v[0] = rd_(); v[1] = rd_();
                        v[2] = op & 1 ? rd_() : pw0;
                        v[3] = op & 2 ? rd_() : pw1;
                        v[4] = op & 4 ? rd_() : 0.0;
                        i = op & 8 ? rb_() : 0;
                        if (op & 16) rd_();
                        if (dover || dp != de) { e_drop(pl); pl = 0; goto bad; }
                        if (i & 16) continue;           /* control point */
                        if (!room((long) sizeof(VERT))) { pr("\n** Out of memory **"); return 0; }
                        w = (VERT *) aend;
                        w->x = v[0]; w->y = v[1]; w->z = f & 4 ? z : v[8]; w->bu = v[4]; w->w0 = v[2]; w->w1 = v[3];
                        aend += sizeof(VERT);
                        pl->size += sizeof(VERT);
                        pl->a++;
                        continue;
                default: goto bad;
                }
                e->lay = lay; e->col = col; e->lt = lt;
                continue;
bad:            dbad++;
        }
        return 1;
}

/* reads a drawing. 0 = no such file, or it is not one that it knows */
int dwg_load(char *name)
{
        uc *r, *tb[5];
        long len, n, eo, ee, bo, be, dir;
        int rs[5], rn_[5], i, k, ok = 1;
        char nm[34];
        ENT *e, *b;
        double v[3], base[3];
        char *top;
        LAYER *l;

        if (!f_open(name)) return 0;
        db_new();
        u_new();
        v_dlfree();                             /* (all: the list is not in use) */
        top = atop;
        dw = (uc *) aend;                       /* over the free memory, and then to its top */
        for (len = 0; ; len += n) {
                if ((char *) dw + len + 16384 > atop) { f_close_r(); pr("\n** Out of memory **"); return 0; }
                if ((n = f_read((char *) dw + len, 16384)) <= 0) break;
        }
        f_close_r();
        if (len < 0x60 || sncmpi((char *) dw, "AC", 2)) { pr("\nIt is not a DWG file."); return 0; }
        if (sncmpi((char *) dw, "AC1006", 6)) {
                bcopy_(nm, (char *) dw, 6L);
                nm[6] = 0;
                pr("\nThis DWG is of another release (%s): only the ones of Release 10 (AC1006) can be read.", nm);
                return 0;
        }
        n = (len + 3) & ~3L;
        atop -= n;
        for (eo = n; (eo -= 4) >= 0; ) *(long *) (atop + eo) = *(long *) ((char *) dw + eo);
        dw = (uc *) atop;
        eo = d_l(dw + 0x14); ee = d_l(dw + 0x18); bo = d_l(dw + 0x1C);
        be = bo + (d_l(dw + 0x20) & 0xFFFFFFL);
        k = be > len;
        if (k) be = len;
        if (eo < 0 || eo > ee || ee > len || bo < 0 || bo > len) goto broken;
        if (k) pr("\n** The file is cut: its end is missing **");
        for (i = 0; i < 5; i++) {
                r = dw + 0x2C + 10 * i;
                rs[i] = d_w(r); rn_[i] = d_w(r + 2);
                n = d_l(r + 6);
                if (rn_[i] < 0 || rs[i] < 33 || n < 0 || n + (long) rs[i] * rn_[i] > len) goto broken;
                tb[i] = dw + n;
        }
        if (rs[0] < 37 || rs[1] < 37 || rs[2] < 130 || rs[4] < 115) goto broken;
        dbad = dnflat = dcnt = 0;
        bmap = dwbm;
        ltb = tb[3]; ltr = rs[3]; ltc = rn_[3];
        dnl = rn_[1] > 256 ? 256 : rn_[1];
        for (i = 0; i < dnl; i++) {
                r = tb[1] + (long) i * rs[1];
                d_name(nm, r);
                k = lmap[i] = lay_get(nm);
                l = &layer[k];
                l->frz = r[0] & 1;
                k = d_w(r + 33);
                l->off = k < 0;
                l->col = k < 0 ? -k : k ? k : 7;
                k = d_lt(d_w(r + 35));
                l->lt = k ? k : 1;
        }
        dns = rn_[2] > 64 ? 64 : rn_[2];
        for (i = 0; i < dns; i++) {
                r = tb[2] + (long) i * rs[2];
                d_name(nm, r);
                k = sty_get(nm);
                smap[i] = k < 0 ? 0 : k;
                if (k < 0) continue;
                style[k].h = d_dbl(r + 33);
                style[k].wf = d_dbl(r + 41);
                if (style[k].wf <= 0.0) style[k].wf = 1.0;
                style[k].ob = DEG(d_dbl(r + 49));
                scpy(nm, (char *) r + 66, 33);
                rfont(style[k].font, nm);
                style[k].shx = 0;
        }
        dnb = rn_[0] > MAXBLK * 2 ? MAXBLK * 2 : rn_[0];
        for (i = 0; i < dnb; i++) { d_name(nm, tb[0] + (long) i * rs[0]); bmap[i] = blk_get(nm); }
        for (i = 0; i < rn_[4] && nview < MAXVIEW - 1; i++) {
                VIEW *w = &view[nview];
                r = tb[4] + (long) i * rs[4];
                d_name(nm, r);
                if (!nm[0]) continue;
                nview++;
                scpy(w->name, nm, 16);
                w->h = d_dbl(r + 33); w->x = d_dbl(r + 41); w->y = d_dbl(r + 49);
                for (k = 0; k < 3; k++) { w->dir[k] = d_dbl(r + 65 + 8 * k); base[k] = d_dbl(r + 91 + 8 * k); }
                d_center(w, base);
                if (w->h <= 0.0) nview--;
        }
        for (i = 0; ok && i < dnb && !cancelled; i++) {
                if (bmap[i] < 0 || block[bmap[i]].e) continue;
                n = d_l(tb[0] + (long) i * rs[0] + 33) & 0xFFFFFFL;
                if (bo + n >= be) continue;
                if (!(b = e_new(T_BLOCK, 24L))) { ok = 0; break; }
                b->a = bmap[i]; b->lay = 0;
                inblk = b;
                base[0] = base[1] = 0.0;
                ok = d_ents(dw + bo + n, dw + be, base);
                D(b)[0] = base[0]; D(b)[1] = base[1];
                b->size = aend - (char *) b;
                inblk = 0;
                block[b->a].e = b;
        }
        if (ok && !cancelled) ok = d_ents(dw + eo, dw + ee, base);
        v[0] = v[1] = 0.0; v[2] = 1.0;                  /* where it was seen from */
        for (dir = len - 150; dir > 0; dir--) if (dw[dir] == '*' && !sncmpi((char *) dw + dir, "*ACTIVE", 7)) break;
        if (dir > 0) for (k = 0; k < 3; k++) v[k] = d_dbl(dw + dir + 88 + 8 * k);
        v_dir(v[0], v[1], v[2]);
        atop = top;
        vsc = 0.0;                                      /* (0: all of it, see cmds.c) */
        for (e = (ENT *) arena; (char *) e < aend; e = NEXT(e)) e->born = 0;
        ulev = umax = 0;
        modified = 0;
        pr("\n%d entities read.", dcnt);
        if (dbad) pr("  %d not understood, skipped.", dbad);
        if (dnflat) pr("  %d are not in the X-Y plane: drawn as if they were.", dnflat);
        return 1;
broken: atop = top;
        pr("\nThe DWG file is damaged.");
        return 0;
}
