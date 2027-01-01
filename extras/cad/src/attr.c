/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * attr.c - attributes: texts that a block asks for when it is inserted
 *
 * T_ATTDEF is what ATTDEF draws and BLOCK takes. An INSERT has its T_ATTRIBs inside its own
 * record, after its numbers, already in their place in the drawing (as in a DXF): they move
 * and die with it. Both begin as a T_TEXT, and their strings follow one another. */
#include "cad.h"

int attmode = 1, attreq = 1;            /* ATTMODE: 0 none, 1 normal, 2 also the invisible ones */

static char *skip0(char *s) { while (*s++) ; return s; }
char *att_tag(ENT *e) { return skip0((char *) (D(e) + 9)); }
char *att_prm(ENT *e) { return skip0(att_tag(e)); }

/* what is seen of a text: of a definition, its tag, or its value if it is constant */
char *txtof(ENT *e) { return e->type == T_ATTDEF && !(e->c & AF_CON) ? att_tag(e) : (char *) (D(e) + 9); }

/* a new one like the text e, which can be the last record, just dropped. The strings cannot be in it */
ENT *att_mk(ENT *e, int type, char *val, char *tag, char *prm)
{
        static ENT h;
        static double d[9];
        long l = slen(val) + 1;
        char *s;

        h = *e;
        bcopy_((char *) d, (char *) D(e), 72L);
        if (!(e = e_new(type, 72L + l + slen(tag) + 1 + slen(prm) + 1))) return 0;
        e_like(e, &h);
        e->sty = h.sty; e->a = h.a; e->b = h.b; e->c = h.c; e->d2 = h.d2;
        bcopy_((char *) D(e), (char *) d, 72L);
        s = (char *) (D(e) + 9);
        scpy(s, val, 256);
        scpy(s + l, tag, 32);
        scpy(att_prm(e), prm, 100);
        return e;
}

ENT *att_nth(ENT *ins, int n)
{
        ENT *a, *end = NEXT(ins);

        for (a = ATT0(ins); a < end; a = NEXT(a)) if (!n--) return a;
        return 0;
}

/* another value for an attribute of ins, which is the last record */
static int att_val(ENT *ins, ENT *a, char *val)
{
        char tag[34];
        long k, *p, *q, n;

        scpy(tag, att_tag(a), 32);
        n = (sizeof(ENT) + 72L + slen(val) + 1 + slen(tag) + 2 + 3) & ~3L;
        k = n - a->size;
        if (!room((long) k)) { pr("\n** Out of memory **"); return 0; }
        p = (long *) NEXT(a);
        q = (long *) aend;
        k >>= 2;
        if (k > 0) while (q > p) { q--; q[k] = *q; }
        else if (k < 0) for (; p < q; p++) p[k] = *p;
        k <<= 2;
        aend += k;
        ins->size += k;
        a->size = n;
        bzero_((char *) (D(a) + 9), n - sizeof(ENT) - 72L);
        scpy((char *) (D(a) + 9), val, 256);
        scpy(att_tag(a), tag, 32);
        t_just(a);
        return 1;
}

/* ---- INSERT asks for them */
#define MAXATT 64
#define ABUF 4096
extern char wbuf[];                     /* of dxf.c: there is no file open now */
#define abuf wbuf
static char *aval[MAXATT];
static int abn;

static char *akeep(char *s)
{
        char *p = abuf + abn;
        int n = slen(s) + 1;

        if (abn + n > ABUF) return "";
        abn += n;
        return scpy(p, s, 256), p;
}

#define EACHDEF(k, d, end) for (d = (ENT *) (D(block[k].e) + 3), end = NEXT(block[k].e); d < end; d = NEXT(d)) \
        if (d->type == T_ATTDEF && !(d->c & AF_CON))

/* 0 = cancelled */
int att_ask(int k)
{
        ENT *d, *end;
        int n = 0, i, pass, r, any = 0;
        char *p;

        abn = 0;
        EACHDEF(k, d, end) if (n < MAXATT) aval[n++] = akeep((char *) (D(d) + 9));
        if (!attreq) return 1;
        for (pass = 0; pass < 2; pass++) {
                i = 0;
                r = 0;
                EACHDEF(k, d, end) {
                        if (i == n) break;
                        if (d->c & (pass ? AF_VER : AF_PRE) ? !pass : pass) { i++; continue; }
                        if (!r++) pr(pass ? "\nVerify attribute values" : "\nEnter attribute values");
                        p = att_prm(d);
                        pr("\n%s", *p ? p : att_tag(d));
                        if (*aval[i]) pr(" <%s>", aval[i]);
                        any = getln(": ", I_STR, (double *) 0, (double *) 0);
                        if (any == G_CAN) return 0;
                        if (any == G_STR) aval[i] = akeep(ibuf);
                        i++;
                }
        }
        return 1;
}

/* the ones that were asked, inside ins, which is the last record */
void att_put(ENT *ins)
{
        ENT *d, *end, *a;
        double *q = D(ins), *b = D(block[ins->a].e), *x, o[2], v[2], sx = fabs(q[3]), sy = fabs(q[4]);
        int n = 0;
        TR t;

        EACHDEF(ins->a, d, end) {
                if (n == MAXATT) return;
                if (!(a = att_mk(d, T_ATTRIB, aval[n++], att_tag(d), ""))) return;
                ins->size += a->size;
                x = D(a);
                tr_move(&t, -b[0], -b[1]);
                xform(a, &t);
                x[0] *= sx; x[1] *= sy; x[7] *= sx; x[8] *= sy;
                x[3] *= sy;
                if (sx != sy) x[5] *= sx / sy;
                o[0] = o[1] = 0.0;
                v[0] = 0.0; v[1] = 1.0;
                if (q[3] < 0.0) { tr_mirror(&t, o, v); xform(a, &t); }
                v[0] = 1.0; v[1] = 0.0;
                if (q[4] < 0.0) { tr_mirror(&t, o, v); xform(a, &t); }
                if (q[6] != 0.0) { tr_rot(&t, 0.0, 0.0, q[6]); xform(a, &t); }
                tr_move(&t, q[0], q[1]);
                xform(a, &t);
                t_just(a);
        }
}

/* ---- ATTDEF */
static int atf;                         /* the modes stay for the next one */

void c_attdef()
{
        static char v[258], pm[102];
        char tg[34], c, *s;
        double p[3], q[3];
        int k, ju;
        ENT *e;

        for (;;) {
                pr("Attribute modes -- Invisible:%s  Constant:%s", atf & AF_INV ? "Y" : "N", atf & AF_CON ? "Y" : "N");
                pr("  Verify:%s  Preset:%s", atf & AF_VER ? "Y" : "N", atf & AF_PRE ? "Y" : "N");
                k = getln("\nEnter (ICVP) to change, RETURN when done: ", 0, (double *) 0, (double *) 0);
                if (k == G_CAN) return;
                if (k == G_NUL) break;
                for (s = ibuf; *s; s++) {
                        c = up_(*s);
                        if (c == 'I') atf ^= AF_INV; else if (c == 'C') atf ^= AF_CON;
                        else if (c == 'V') atf ^= AF_VER; else if (c == 'P') atf ^= AF_PRE;
                }
                pr("\n");
        }
        k = getstr("\nAttribute tag: ", tg, 32);
        if (k == G_CAN) return;
        if (k == G_NUL) { pr("\nTag cannot be null."); return; }
        upper(tg);
        pm[0] = v[0] = 0;
        if (!(atf & AF_CON)) {
                k = getln("\nAttribute prompt: ", I_STR, (double *) 0, (double *) 0);
                if (k == G_CAN) return;
                if (k == G_STR) scpy(pm, ibuf, 100);
        }
        k = getln(atf & AF_CON ? "\nAttribute value: " : "\nDefault attribute value: ", I_STR, (double *) 0, (double *) 0);
        if (k == G_CAN) return;
        if (k == G_STR) scpy(v, ibuf, 256);
        pr("\n");
        if (!tx_ask(p, q, &ju)) return;
        if (!(e = tx_make(p, q, ju, atf & AF_CON ? v : tg))) return;
        e->c = atf;
        e_drop(e);
        if ((e = att_mk(e, T_ATTDEF, v, tg, pm)) != 0) e_show(e);
}

/* CHANGE: the strings of n, the last record, already with its new place. The new one, 0 = cancelled */
ENT *att_chg(ENT *n)
{
        static char v[258], pm[102];
        char tg[34];

        scpy(v, (char *) (D(n) + 9), 256);
        scpy(tg, att_tag(n), 32);
        scpy(pm, att_prm(n), 100);
        e_drop(n);                              /* (nothing else is made until it is there again) */
        n = att_mk(n, T_ATTDEF, v, tg, pm);
        if (!n) return 0;
        pr("\nNew tag <%s>: ", tg);
        if (getstr("", tg, 32) == G_STR) upper(tg);
        if (!cancelled) {
                pr("\nNew prompt <%s>: ", pm);
                if (getln("", I_STR, (double *) 0, (double *) 0) == G_STR) scpy(pm, ibuf, 100);
        }
        if (!cancelled) {
                pr("\nNew default value <%s>: ", v);
                if (getln("", I_STR, (double *) 0, (double *) 0) == G_STR) scpy(v, ibuf, 256);
        }
        if (cancelled) return n;
        e_drop(n);
        if ((n = att_mk(n, T_ATTDEF, v, tg, pm)) != 0) t_just(n);
        return n;
}

/* ---- ATTDISP */
void c_attdisp()
{
        int k;

        pr("Normal/ON/OFF <%s>: ", attmode == 0 ? "OFF" : attmode == 1 ? "Normal" : "ON");
        k = getkw("", "Normal ON OFF");
        if (k < 1) return;
        attmode = k == 1 ? 1 : k == 2 ? 2 : 0;
        modified = 1;
        v_regen();
}

/* ---- ATTEDIT */
/* * and ?, without a difference between capitals and small letters */
static int amatch(char *p, char *s)
{
        for (; *p; p++, s++) {
                if (*p == '*') {
                        while (*p == '*') p++;
                        for (;; s++) { if (amatch(p, s)) return 1; if (!*s) return 0; }
                }
                if (!*s || (*p != '?' && up_(*p) != up_(*s))) return 0;
        }
        return !*s;
}

/* the first old in s is now new; without old, new goes in front. 0 = it is not there */
static int subst(char *s, char *old, char *new)
{
        static char b[258];
        int i, k, n = slen(old);

        for (i = 0; ; i++) {
                for (k = 0; k < n && s[i + k] == old[k]; k++) ;
                if (k == n) break;
                if (!s[i]) return 0;
        }
        scpy(b, s, i + 1);
        scpy(b + i, new, 256 - i);
        k = slen(b);
        scpy(b + k, s + i + n, 256 - k);
        scpy(s, b, 256);
        return 1;
}

static int askstr(char *q, char *b)
{
        int k = getln(q, I_STR, (double *) 0, (double *) 0);

        if (k == G_CAN) return 0;
        b[0] = 0;
        if (k == G_STR) scpy(b, ibuf, 256);
        return 1;
}

static char aold[258], anew[258], acur[258];

/* the attribute j of the selected i. 0 = cancelled */
static int attone(int i, int j)
{
        ENT *a, *n;
        double p[3], v, *d;
        int k, x;
        char s[34];
        TR t;

        for (;;) {
                a = att_nth(sel[i], j);
                d = D(a);
                pr("\n%s = \"%s\"", att_tag(a), (char *) (d + 9));
                k = getkw("\nValue/Position/Height/Angle/Style/Layer/Color/Next <N>: ",
                        "Value Position Height Angle Style Layer Color Next");
                if (k == G_CAN) return 0;
                if (k == 0 || k == 8) return 1;
                scpy(acur, (char *) (d + 9), 256);
                switch (k) {
                case 1:
                        x = getkw("\nChange or Replace? <R>: ", "Change Replace");
                        if (x == G_CAN) return 0;
                        if (x != 1) { if (!askstr("\nNew attribute value: ", acur)) return 0; }
                        else {
                                if (!askstr("\nString to change: ", aold) || !askstr("\nNew string: ", anew)) return 0;
                                if (!subst(acur, aold, anew)) { pr("\nIt is not there."); continue; }
                        }
                        break;
                case 2:
                        if (a->a || a->b) d += 7;
                        if (getpt("\nEnter text insertion point: ", (double *) 0, p) != G_PT) continue;
                        tr_move(&t, p[0] - d[0], p[1] - d[1]);
                        break;
                case 3:
                        v = d[3];
                        pr("\nNew height <%f>: ", v);
                        if (getdist("", d, &v) != G_PT || v <= 0.0) continue;
                        break;
                case 4:
                        v = d[4];
                        pr("\nNew rotation angle <%a>: ", v);
                        if (getang("", d, &v) != G_PT) continue;
                        break;
                case 5:
                        if (getstr("\nNew text style: ", s, 16) != G_STR) continue;
                        for (x = 0; x < nsty; x++) if (!scmpi(style[x].name, s)) break;
                        if (x == nsty) { upper(s); pr("\nUnknown text style %s.", s); continue; }
                        break;
                case 6:
                        if (getstr("\nNew layer: ", s, 32) != G_STR) continue;
                        if ((x = lay_find(s)) < 0) { upper(s); pr("\nCannot find layer %s.", s); continue; }
                        break;
                case 7:
                        x = -1;
                        if (getcol("\nNew color <BYLAYER>: ", &x) == G_CAN) return 0;
                }
                if (cancelled) return 0;
                if (!(n = e_dup(sel[i]))) return 0;
                a = att_nth(n, j);
                d = D(a);
                switch (k) {
                case 1: if (!att_val(n, a, acur)) { e_drop(n); return 0; } break;
                case 2: xform(a, &t); break;
                case 3: d[3] = v; break;
                case 4: d[4] = norm(v); break;
                case 5: a->sty = x; break;
                case 6: a->lay = x; break;
                case 7: a->col = x; break;
                }
                if (k > 2 && k < 6) t_just(a);
                ed_put(i, n);
        }
}

void c_attedit()
{
        char bs[34], ts[34];
        static char vs[258];
        ENT *a, *n;
        int one, k, i, j, cnt = 0, done = 0;

        if ((k = getkw("Edit attributes one at a time? <Y> ", "Yes No")) == G_CAN) return;
        one = k != 2;
        scpy(bs, "*", 2); scpy(ts, "*", 2);
        if (getstr("\nBlock name specification <*>: ", bs, 32) == G_CAN) return;
        if (getstr("\nAttribute tag specification <*>: ", ts, 32) == G_CAN) return;
        if (!askstr("\nAttribute value specification <*>: ", vs)) return;
        if (!vs[0]) scpy(vs, "*", 2);
        if (!one && (!askstr("\nString to change: ", aold) || !askstr("\nNew string: ", anew))) return;
        pr("\nSelect the blocks of the attributes.\n");
        if (select_((ENT ***) 0) < 1) return;
        for (i = 0; i < nsel; i++) {
                if (sel[i]->type != T_INSERT || !amatch(bs, block[sel[i]->a].name)) continue;
                for (j = 0; (a = att_nth(sel[i], j)) != 0; j++) {
                        if (!amatch(ts, att_tag(a)) || !amatch(vs, (char *) (D(a) + 9))) continue;
                        cnt++;
                        if (one) { if (!attone(i, j)) return; continue; }
                        scpy(acur, (char *) (D(a) + 9), 256);
                        if (!subst(acur, aold, anew)) continue;
                        if (!(n = e_dup(sel[i]))) return;
                        if (!att_val(n, att_nth(n, j), acur)) { e_drop(n); return; }
                        ed_put(i, n);
                        done++;
                }
        }
        if (!cnt) pr("\nNo attributes match.");
        else if (!one) pr("\n%d attributes changed.", done);
}

/* ---- ATTEXT: a line for each block, with the fields of a template:
 *   BL:NAME C012000    letters, 12 wide
 *   PRICE   N008002    a number, 8 wide, 2 decimals
 * Without a template, the name, the place and all the attributes that there are */
typedef struct { char n[32]; int num, w, d; } FLD;
#define MAXFLD 32
static FLD fld[MAXFLD];
static int nfld;
static char *blf[] = { "BL:NAME", "BL:X", "BL:Y", "BL:Z", "BL:LAYER", "BL:ORIENT", "BL:XSCALE", "BL:YSCALE", "BL:ZSCALE",
        "BL:NUMBER", "BL:LEVEL", 0 };

static void addfld(char *n, int num, int w, int d)
{
        int i;

        for (i = 0; i < nfld; i++) if (!scmpi(fld[i].n, n)) return;
        if (nfld == MAXFLD) return;
        scpy(fld[nfld].n, n, 32);
        fld[nfld].num = num; fld[nfld].w = w; fld[nfld++].d = d;
}

static int digs3(char *s)
{
        int i, v = 0;

        for (i = 0; i < 3; i++) { if (s[i] < '0' || s[i] > '9') return -1; v = v * 10 + s[i] - '0'; }
        return v;
}

/* 0 = it is wrong */
static int template(char *name)
{
        char b[82], *p, *q;
        int c, n, line = 0, w, d;

        if (!f_open(name)) { pr("\nCan't open file %s.", name); return 0; }
        do {
                for (n = 0; (c = f_getc()) >= 0 && c != 26 && c != '\n'; ) if (c != 13 && n < 80) b[n++] = c == 9 ? ' ' : c;
                b[n] = 0;
                line++;
                for (p = b; *p == ' '; p++) ;
                if (!*p) continue;
                for (q = p; *q && *q != ' '; q++) ;
                if (*q) *q++ = 0;
                while (*q == ' ') q++;
                w = d = -1;
                if (slen(q) > 6) { w = digs3(q + 1); d = digs3(q + 4); }
                if ((up_(*q) != 'C' && up_(*q) != 'N') || w < 1 || w > 255 || d < 0 || d > 8) {
                        pr("\nInvalid field specification in line %d of the template.", line);
                        f_close_r();
                        return 0;
                }
                addfld(p, up_(*q) == 'N', w, d);
        } while (c >= 0 && c != 26);
        f_close_r();
        return nfld;
}

static void fput(char *s) { while (*s) f_putc(*s++); }

/* a field. 0 = it did not fit */
static int putfld(FLD *f, char *s, int sdf)
{
        int n = slen(s), k;

        if (!sdf && !f->num) {
                f_putc('\'');
                for (k = 0; k < n && k < f->w; k++) { if (s[k] == '\'') f_putc('\''); f_putc(s[k]); }
                f_putc('\'');
                return n <= f->w;
        }
        if (f->num) for (k = n; k < f->w; k++) f_putc(' ');
        for (k = 0; k < n && k < f->w; k++) f_putc(s[k]);
        if (!f->num) for (; k < f->w; k++) f_putc(' ');
        return n <= f->w;
}

void c_attext()
{
        char t[FNLEN], o[FNLEN], b[40], *s, *q;
        double v;
        ENT *e, *a;
        int sdf, k, i, n = 0, cut = 0, any, own = 0;

        k = getkw("CDF or SDF attribute extract? <C>: ", "Cdf Sdf");
        if (k == G_CAN) return;
        sdf = k == 2;
        if ((k = getstr("\nTemplate file <all of them>: ", t, FNLEN)) == G_CAN) return;
        nfld = 0;
        if (k == G_STR) {
                scpy(t, addext(t, ".TXT"), FNLEN);
                if (!template(t)) return;
        } else {
                own = 1;
                addfld("BL:NAME", 0, 16, 0); addfld("BL:X", 1, 12, 4); addfld("BL:Y", 1, 12, 4);
                EACH(e) if (e->type == T_INSERT) for (i = 0; (a = att_nth(e, i)) != 0; i++) addfld(att_tag(a), 0, 24, 0);
                if (nfld == 3) { pr("\nThere are no attributes."); return; }
        }
        k = getstr("\nExtract file name: ", o, FNLEN);
        if (k != G_STR) return;
        scpy(o, addext(o, ".TXT"), FNLEN);
        if (!own && !scmpi(o, t)) { pr("\nThat is the template."); return; }
        if (!f_create(o)) { pr("\n** Cannot write the file (disk full?) **"); return; }
        if (own) {                              /* what each field is */
                for (k = 0; k < nfld; k++) {
                        FLD h;
                        h = fld[k];
                        h.num = 0;
                        if (k && !sdf) f_putc(',');
                        putfld(&h, h.n, sdf);
                }
                fput("\r\n");
        }
        EACH(e) {
                if (e->type != T_INSERT) continue;
                for (i = any = 0; (a = att_nth(e, i)) != 0; i++)
                        for (k = 0; k < nfld; k++) if (!scmpi(fld[k].n, att_tag(a))) any = 1;
                if (!any) continue;
                n++;
                for (k = 0; k < nfld; k++) {
                        if (k && !sdf) f_putc(',');
                        s = 0;
                        v = 0.0;
                        for (i = 0; blf[i]; i++) if (!scmpi(blf[i], fld[k].n)) break;
                        if (!blf[i]) {
                                s = "";
                                for (i = 0; (a = att_nth(e, i)) != 0; i++) if (!scmpi(fld[k].n, att_tag(a))) s = (char *) (D(a) + 9);
                                if (fld[k].num) { q = s; v = str2d(&q); s = 0; }
                        } else if (i == 0) s = block[e->a].name;
                        else if (i == 4) s = layer[e->lay].name;
                        else v = i < 4 ? D(e)[i - 1] : i == 5 ? D(e)[6] : i < 9 ? D(e)[i - 3] : i == 9 ? (double) n : 1.0;
                        if (!s) { fmtd(b, v, fld[k].d); s = b; }
                        if (!putfld(&fld[k], s, sdf)) cut++;
                }
                fput("\r\n");
        }
        if (!f_close()) { pr("\n** Cannot write the file (disk full?) **"); dos_delete(o); return; }
        pr("\n%d records in extract file %s.", n, o);
        if (cut) pr("  %d fields did not fit.", cut);
}
