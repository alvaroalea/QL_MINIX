/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * db.c - the drawing in memory: entities, layers, blocks, undo */
#include "cad.h"

char *arena, *aend, *atop;      /* start, end of what is used, limit */
ui ulev, umax;
int modified;                   /* since it was saved */
static int utouch;              /* this command has changed something */

LAYER *layer;
BLOCK *block;
STYLE *style;
VIEW *view;
int nlay, nblk, nsty, nview;
int clay, ccol, clt, csty;      /* current ones, for new entities */
ENT *inblk;                     /* the block being defined */
double insbase[3];              /* base point of the drawing, when it is inserted in another */

/* the line types of ACAD.LIN with the ones of GSX that are most like them */
LTYPE ltype[NLT] = {
        { "CONTINUOUS", "Solid line", 1, "" },
        { "DASHED", "__ __ __ __ __ __ __ __ __ __ __", 5, "0.5,-0.25" },
        { "HIDDEN", "_ _ _ _ _ _ _ _ _ _ _ _ _ _ _ _", 7, "0.25,-0.125" },
        { "CENTER", "____ _ ____ _ ____ _ ____ _ ____", 4, "1.25,-0.25,0.25,-0.25" },
        { "PHANTOM", "_____ _ _ _____ _ _ _____ _ _ __", 6, "1.25,-0.25,0.25,-0.25,0.25,-0.25" },
        { "DOT", ". . . . . . . . . . . . . . . . .", 3, "0.0,-0.25" },
        { "DASHDOT", "__ . __ . __ . __ . __ . __ . __", 4, "0.5,-0.25,0.0,-0.25" },
        { "BORDER", "__ __ . __ __ . __ __ . __ __ . _", 2, "0.5,-0.25,0.5,-0.25,0.0,-0.25" },
        { "DIVIDE", "__ . . __ . . __ . . __ . . __ .", 6, "0.5,-0.25,0.0,-0.25,0.0,-0.25" }
};

int vis(ENT *e)
{
        return e->type && e->type != T_BLOCK && e->born <= ulev && !(e->died && e->died <= ulev);
}

ENT *more(ENT *e)
{
        for (e = NEXT(e); (char *) e < aend; e = NEXT(e))
                if (vis(e)) return e;
        return 0;
}

ENT *first()
{
        ENT *e = (ENT *) arena;

        if (arena >= aend) return 0;
        return vis(e) ? e : more(e);
}

/* a command starts */
void u_new() { utouch = 0; }

/* the first change of a command: what was undone cannot be redone */
void u_touch()
{
        ENT *e, *last = 0;

        modified = 1;
        if (utouch) return;
        utouch = 1;
        if (umax > ulev) {
                for (e = (ENT *) arena; (char *) e < aend; e = NEXT(e)) {
                        if (e->type == T_BLOCK) { last = e; continue; }
                        if (e->born > ulev) e->type = T_DEAD;
                        else {
                                if (e->died > ulev) e->died = 0;
                                last = e;
                        }
                }
                aend = last ? (char *) NEXT(last) : arena;
        }
        umax = ++ulev;
}

/* back (-1) or forward (1): 0 = there is no more */
int u_step(int dir)
{
        ENT *e;
        int was, is;
        ui to;

        if (dir < 0 ? ulev == 0 : ulev >= umax) return 0;
        to = ulev + dir;
        for (e = (ENT *) arena; (char *) e < aend; e = NEXT(e)) {
                was = vis(e);
                ulev = to;
                is = vis(e);
                if (was && !is) v_kill(e);
                else if (is && !was) v_log(e);
                ulev = to - dir;
        }
        ulev = to;
        modified = 1;
        return 1;
}

int room(long n)
{
        while (aend + n > atop) if (!v_dlfree()) return 0;
        return 1;
}

ENT *e_new(int type, long bytes)
{
        ENT *e;

        if (!inblk) u_touch();
        e = (ENT *) aend;
        bytes = (bytes + sizeof(ENT) + 3) & ~3L;
        if (!room(bytes)) {
                pr("\n** Out of memory **");
                return 0;
        }
        bzero_((char *) e, bytes);
        e->size = bytes;
        e->type = type;
        e->born = inblk ? 0 : ulev;
        e->lay = clay;
        e->col = ccol;
        e->lt = clt;
        aend += bytes;
        return e;
}

/* forget the last one */
void e_drop(ENT *e) { aend = (char *) e; }

void e_like(ENT *e, ENT *o)
{
        e->lay = o->lay; e->col = o->col; e->lt = o->lt;
}

/* a copy, to be changed: it is a new one */
ENT *e_dup(ENT *o)
{
        ENT *e = e_new(o->type, o->size - sizeof(ENT));
        ui b;

        if (!e) return 0;
        b = e->born;
        bcopy_((char *) e, (char *) o, o->size);
        e->born = b;
        e->died = 0;
        e->fl = 0;
        return e;
}

ENT *e_line(double x0, double y0, double x1, double y1)
{
        ENT *e = e_new(T_LINE, 48L);
        double *d;

        if (!e) return 0;
        d = D(e);
        d[0] = x0; d[1] = y0; d[3] = x1; d[4] = y1;
        return e;
}

void e_kill(ENT *e)
{
        u_touch();
        v_kill(e);
        e->died = ulev;
        e->fl &= ~F_SEL;
}

/* on the screen */
void e_show(ENT *e) { v_log(e); }

int lay_find(char *n)
{
        int i;

        for (i = 0; i < nlay; i++) if (!scmpi(layer[i].name, n)) return i;
        return -1;
}

int lay_get(char *n)
{
        int i = lay_find(n);

        if (i >= 0) return i;
        if (nlay == MAXLAY) return 0;
        bzero_((char *) &layer[nlay], (long) sizeof(LAYER));
        scpy(layer[nlay].name, n, 32);
        upper(layer[nlay].name);
        layer[nlay].col = 7;
        layer[nlay].lt = 1;
        return nlay++;
}

int blk_find(char *n)
{
        int i;

        for (i = 0; i < nblk; i++) if (!scmpi(block[i].name, n)) return i;
        return -1;
}

int blk_get(char *n)
{
        int i = blk_find(n);

        if (i >= 0) return i;
        if (nblk == MAXBLK) return -1;
        scpy(block[nblk].name, n, 32);
        upper(block[nblk].name);
        block[nblk].e = 0;
        return nblk++;
}

/* is e an INSERT of k, or has it one inside, at any depth? */
int ent_uses(ENT *e, int k, int lev)
{
        ENT *in;

        if (e->type == T_INSERT) return e->a == k || blk_uses(e->a, k, lev + 1);
        if (e->type == T_DIM) for (in = DIM0(e); in < NEXT(e); in = NEXT(in)) if (ent_uses(in, k, lev)) return 1;
        return 0;
}

/* does the block in have k inside, at any depth? */
int blk_uses(int in, int k, int lev)
{
        ENT *e = block[in].e, *end;

        if (!e) return 0;
        if (lev > 20) return 1;
        end = NEXT(e);
        for (e = (ENT *) (D(e) + 3); e < end; e = NEXT(e))
                if (ent_uses(e, k, lev)) return 1;
        return 0;
}

int lt_find(char *n)
{
        int i;

        for (i = 0; i < NLT; i++) if (!scmpi(ltype[i].name, n)) return i;
        return -1;
}

int sty_get(char *n)
{
        int i;

        for (i = 0; i < nsty; i++) if (!scmpi(style[i].name, n)) return i;
        if (nsty == MAXSTY) return -1;
        scpy(style[nsty].name, n, 16);
        upper(style[nsty].name);
        scpy(style[nsty].font, "SIMPLEX", 14);
        style[nsty].h = style[nsty].ob = 0.0;
        style[nsty].wf = 1.0;
        style[nsty].shx = 0;
        return nsty++;
}

/* ---- when there is little memory: what is dead goes away for good, and with it all that U
 * could undo. Between two commands. While it lasts, the new place of a record is in born and
 * died, that will be 0 */
#define FWD(e) (*(long *) &(e)->born)

ENT *e_fwd(ENT *e) { return (ENT *) FWD(e); }

static int alive(ENT *e) { return e->type == T_BLOCK ? block[e->a].e == e : vis(e); }

int packed;                             /* it has been said */

/* 0 = it was not worth it: less than min bytes */
int db_pack(long min)
{
        ENT *e, *n;
        long dead = 0, k, *p, *q;
        char *to = arena;
        int i, j;

        for (e = (ENT *) arena; (char *) e < aend; e = NEXT(e)) if (!alive(e)) dead += e->size;
        if (dead < min) return 0;
        for (e = (ENT *) arena; (char *) e < aend; e = NEXT(e)) {
                if (!alive(e)) { e->type = T_DEAD; FWD(e) = 0; continue; }
                FWD(e) = (long) to;
                to += e->size;
        }
        v_remap();
        for (i = j = 0; i < nprev; i++) if (e_fwd(sel[i])) sel[j++] = e_fwd(sel[i]);
        nprev = j;
        for (i = 0; i < nblk; i++) if (block[i].e) block[i].e = e_fwd(block[i].e);
        for (e = (ENT *) arena; (char *) e < aend; e = n) {
                n = NEXT(e);
                q = (long *) FWD(e);
                if (!q) continue;
                FWD(e) = 0;
                k = e->size >> 2;
                for (p = (long *) e; k--; ) *q++ = *p++;
        }
        aend = to;
        ulev = umax = 0;
        ooplev = 0;
        return 1;
}

/* an empty drawing */
void db_new()
{
        aend = arena;
        v_dlnew();
        ulev = umax = 0;
        modified = utouch = packed = 0;
        nlay = nblk = nsty = nview = 0;
        clay = ccol = clt = csty = 0;
        inblk = 0;
        lay_get("0");
        sty_get("STANDARD");
        dm_reset();
        dlok = 0;
        nsel = nprev = 0;
}
