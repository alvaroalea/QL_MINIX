/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * qdos.c - the system is QDOS: the start, the keys, the names and the files. Only
 * calls that all the ROMs have. The screen and the mouse are the ones of GSX_rext */
#include "cad.h"

extern long q_trap(int n, long *r);
extern int q_find(void);
extern void q_idle(void), q_mouse(int *r);

char sys_os[] = "QDOS";
int sys_dirw = 24;
char *memlo, *memtop;
int DOS_ERR;

static long con, q_mode, q_disp;        /* channel of the keys; the screen as it was */

/* a call: d1, d2, d3, a0, a1. What it returns is in qr: d0-d3, a0-a3 */
static long qr[8];
static long qcall(int trap, int op, long d1, long d2, int d3, long a0, long a1)
{
        qr[0] = op; qr[1] = d1; qr[2] = d2; qr[3] = d3;
        qr[4] = a0; qr[5] = a1;
        return q_trap(trap, qr);
}

/* ---- names. A name without a device gets the default one of Toolkit II (DATA_USE), or flp1_.
 * The dots become "_". The extension is what follows the last one, if it is known */
typedef struct { int n; char s[62]; } QSTR;
static char *exts[] = { "DXF", "DWG", "SCR", "PLT", "SHX", "PAT", "FNT", "TXT", "TMP", 0 };

static int isdev(char *s)               /* length of flp1_, or n1_flp1_; 0 = there is none */
{
        int k = 0, i;

        if (up_(s[0]) == 'N' && s[1] > '0' && s[1] <= '9' && s[2] == '_') k = 3;
        for (i = 0; i < 3; i++) if (up_(s[k + i]) < 'A' || up_(s[k + i]) > 'Z') return 0;
        return s[k + 3] > '0' && s[k + 3] <= '9' && s[k + 4] == '_' ? k + 5 : 0;
}

/* the default device and directory of the data, or of the programs */
static void defdir(char *b, int prog)
{
        char *sv, *p;
        int n;

        qcall(1, 0, 0L, 0L, 0, 0L, 0L);         /* MT.INF: the system variables */
        sv = (char *) qr[4];
        p = *(char **) (sv + (prog ? 0xAC : 0xB0));
        n = p > sv && p < *(char **) (sv + 0x20) && !((long) p & 1) ? *(int *) p : 0;   /* (in the RAM) */
        if (n < 5 || n > 32) { scpy(b, "flp1_", 6); return; }
        scpy(b, p + 2, n + 1);
}

static void qname(QSTR *q, char *name, int prog)
{
        char *p;

        q->s[0] = 0;
        if (!isdev(name)) defdir(q->s, prog);
        p = q->s + slen(q->s);
        scpy(p, name, 61 - (int) (p - q->s));
        for (; *p; p++) if (*p == '.') *p = '_';
        q->n = slen(q->s);
}

static char *ext_(char *s)
{
        char *p = s + slen(s);
        int i;

        if (p - s < 5 || (p[-4] != '_' && p[-4] != '.')) return p;
        for (i = 0; exts[i]; i++) if (!scmpi(p - 3, exts[i])) return p - 4;
        return p;
}

int hasext(char *name) { return *ext_(name); }
int isext(char *name, char *ext) { char *p = ext_(name); return *p && !scmpi(p + 1, ext + 1); }

char *addext(char *name, char *ext)
{
        static char b[FNLEN];
        char *p;

        scpy(b, name, FNLEN - 4);
        p = ext_(b);
        if (!*p) scpy(p, ext, 5);
        for (; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
        *ext_(b) = '_';
        return b;
}

void chgext(char *name, char *ext) { *ext_(name) = 0; scpy(name, addext(name, ext), FNLEN); }

void sys_base(char *d, char *name)
{
        scpy(d, name + isdev(name), 32);
        *ext_(d) = 0;
        upper(d);
}

void sys_tmp(char *tmp, char *name)
{
        int k = isdev(name);

        scpy(tmp, name, k + 1);
        scpy(tmp + k, "cadsave_tmp", 12);
}

/* ---- files. A handle is 1-NFIL */
#define NFIL 4
static long chan[NFIL + 1];

static int fopen_(char *name, int mode, int prog)
{
        QSTR q;
        int h;

        DOS_ERR = 1;
        for (h = 1; chan[h]; h++) if (h == NFIL) return 0;
        qname(&q, name, prog);
        if (qcall(2, 1, -1L, 0L, mode, (long) &q, 0L)) return 0;
        chan[h] = qr[4];
        DOS_ERR = 0;
        return h;
}

static int notdev;                      /* the last one was with the programs */
int sys_open(char *name)
{
        int h = fopen_(name, 1, 0);

        notdev = 0;
        if (DOS_ERR && !isdev(name)) {
                h = fopen_(name, 1, 1);
                notdev = !DOS_ERR;
        }
        return h;
}

void sys_where(char *name)
{
        QSTR q;

        if (!notdev) return;
        qname(&q, name, 1);
        scpy(name, q.s, FNLEN);
}

int dos_create(char *name, int a)
{
        dos_delete(name);
        return fopen_(name, 2, 0);
}

/* what is written goes to the disk now: an error is seen here */
int dos_close(int h)
{
        long e;

        do e = qcall(3, 65, 0L, 0L, -1, chan[h], 0L); while (e == -1);  /* FS.FLUSH */
        DOS_ERR = e && e != -15 && e != -19;    /* (a device can be without it) */
        qcall(2, 2, 0L, 0L, 0, chan[h], 0L);
        chan[h] = 0;
        return 0;
}

int dos_delete(char *name)
{
        QSTR q;

        qname(&q, name, 0);
        DOS_ERR = qcall(2, 4, -1L, 0L, 0, (long) &q, 0L) != 0;
        return 0;
}

long dos_read(int h, int n, char *b)
{
        long e = qcall(3, 3, 0L, (long) n, -1, chan[h], (long) b);

        DOS_ERR = e && e != -10;                /* the end of the file */
        return DOS_ERR ? 0L : qr[1] & 0xFFFFL;
}

long dos_write(int h, int n, char *b)
{
        DOS_ERR = qcall(3, 7, 0L, (long) n, -1, chan[h], (long) b) != 0;
        return DOS_ERR ? 0L : (long) n;
}

/* FS.RENAME wants the new name with its device (Toolkit II, Trump Card). Without
 * Toolkit II there is no such call: a copy */
int dos_rename(char *old, char *new)
{
        static char b[512];
        QSTR q;
        long n;
        int h, w, k;

        if (!(h = fopen_(old, 0, 0))) return 0;
        qname(&q, new, 0);
        n = qcall(3, 74, 0L, 0L, -1, chan[h], (long) &q);
        if (n != -15 && n != -19) {
                dos_close(h);
                if (n) DOS_ERR = 1;
                return 0;
        }
        if (!(w = fopen_(new, 2, 0))) { dos_close(h); DOS_ERR = 1; return 0; }
        while ((n = dos_read(h, 512, b)) > 0) if (!dos_write(w, (int) n, b)) break;
        k = DOS_ERR;
        dos_close(w);
        k |= DOS_ERR;
        dos_close(h);
        if (k) dos_delete(new); else dos_delete(old);
        DOS_ERR = k;
        return 0;
}

/* ---- lists of files */
static int dirh, dirall;
static char dirpat[FNLEN];

static int wild_(char *p, char *s)
{
        for (; *p; p++, s++) {
                if (*p == '*') {
                        while (*p == '*') p++;
                        for (;; s++) { if (wild_(p, s)) return 1; if (!*s) return 0; }
                }
                if (!*s || (*p != '?' && up_(*p) != up_(*s))) return 0;
        }
        return !*s;
}

int sys_next(char *n)
{
        char h[64];
        int k;

        while (dirh && dos_read(dirh, 64, h) == 64) {
                k = *(int *) (h + 14);
                if (!*(long *) h || k <= 0 || k > 36) continue;         /* (deleted) */
                scpy(n, h + 16, k + 1);
                if (dirall ? wild_(dirpat, n) : isext(n, ".DXF") || isext(n, ".DWG")) return 1;
        }
        if (dirh) dos_close(dirh);
        dirh = 0;
        return 0;
}

/* spec: flp1_*_dxf, *plan*, flp2_ ... */
int sys_dir(char *spec, char *n)
{
        char d[FNLEN];
        int k = spec ? isdev(spec) : 0;

        if (dirh) dos_close(dirh);
        d[0] = 0;
        if (k) scpy(d, spec, k + 1); else defdir(d, 0);
        dirall = spec != 0;
        if (spec) scpy(dirpat, spec[k] ? spec + k : "*", FNLEN);
        for (k = 0; spec && dirpat[k]; k++) if (dirpat[k] == '.') dirpat[k] = '_';
        dirh = fopen_(d, 4, 0);
        return sys_next(n);
}

/* ---- the plotter: SER2, as in CP/M. A character waits here until the port takes it */
static long ser;
static int serc = -1;

int lst_ok()
{
        static QSTR q;

        if (!ser) {
                scpy(q.s, "ser2", 5); q.n = 4;
                if (qcall(2, 1, -1L, 0L, 0, (long) &q, 0L)) return 0;
                ser = qr[4];
        }
        if (serc >= 0 && !qcall(3, 5, (long) serc, 0L, 0, ser, 0L)) serc = -1;
        return serc < 0;
}

void lst_out(int c) { serc = c & 255; lst_ok(); }

/* ---- keys: scan code << 8 | character, as the ones of GEM */
static int shift;
static long nokey = -1;                 /* there was none in this tick */

static void mouse()
{
        int m[3];

        q_mouse(m);
        mbut |= m[2];
        if (!m[0] && !m[1]) return;
        mx += m[0]; my += m[1];
        if (mx < 0) mx = 0; else if (mx >= scrw) mx = scrw - 1;
        if (my < 0) my = 0; else if (my >= scrh) my = scrh - 1;
}

int k_get()
{
        static int cur[4] = { 0x4B00, 0x4D00, 0x4800, 0x5000 };         /* left right up down */
        int c;

        if (k_ticks() == nokey) return 0;
        mouse();
        for (;;) {
                if (qcall(3, 1, 0L, 0L, 0, con, 0L)) { nokey = k_ticks(); return 0; }
                c = (int) qr[1] & 255;
                if (c == 10) return 13;
                if (c == 0xC2) return 8;                        /* CTRL + left: delete */
                if (c >= 0xC0 && c < 0xE0) {                    /* bits: ALT, CTRL, SHIFT */
                        shift = (c & 4 ? 2 : 0) | (c & 2 ? 4 : 0) | (c & 1 ? 8 : 0);
                        return cur[c >> 3 & 3];
                }
                if (c >= 0xE8 && c < 0xFC && !(c & 3)) return ((c - 0xE8) >> 2) + 0x3B << 8;
                if (c < 128) return c;
        }
}

int k_shift() { return shift; }
void k_idle() { q_idle(); mouse(); }

void k_bell()
{
        static char snd[] = { 10, 8, 0, 0, 0xAA, 0xAA, 20, 20, 0, 0, 0x88, 0x13, 0, 0, 1, 0 };

        qr[0] = 17; qr[7] = (long) snd;         /* MT.IPCOM */
        q_trap(1, qr);
}

/* ---- the start and the end */
static void say(char *s)
{
        qcall(3, 7, 0L, (long) slen(s), -1, con, (long) s);
}

static void leave()
{
        if (con) qcall(2, 2, 0L, 0L, 0, con, 0L);
        qcall(1, 16, q_mode, q_disp, 0, 0L, 0L);
}

/* arg: channels (a word and their numbers), and the string of EX prog;"string" */
int sys_init(char *arg, char *n)
{
        static QSTR q;
        int k, gx = q_find();

        k = *(int *) arg;
        n[0] = 0;
        if (k >= 0 && k < 16) {
                arg += 2 + 4 * k;
                k = *(int *) arg;
                if (k > 0 && k < FNLEN - 5) scpy(n, arg + 2, k + 1);
        }
        qcall(1, 16, -1L, -1L, 0, 0L, 0L);              /* MT.DMODE: as it is, and mode 4 */
        q_mode = qr[1]; q_disp = qr[2];
        qcall(1, 16, 0L, -1L, 0, 0L, 0L);
        scpy(q.s, "con_512x256a0x0", 16); q.n = 15;
        if (qcall(2, 1, -1L, 0L, 0, (long) &q, 0L)) return 0;
        con = qr[4];
        qcall(3, 32, 0L, 0L, -1, con, 0L);              /* clear */
        if (gx) {
                qcall(1, 6, 0L, 0L, 0, 0L, 0L);         /* all, but some for the buffers of the disks: */
                qr[1] -= qr[1] > 1000000L ? 100000L : 24000L;           /* 24K, or 100K if there is plenty */
                memtop = (char *) (qr[1] & ~15L);
                if ((long) memtop >= 150000L && !qcall(1, 24, (long) memtop, -1L, 0, 0L, 0L)) {
                        memlo = (char *) qr[4];
                        memtop += (long) memlo;
                        return 1;
                }
                say("CAD needs more memory: 640K at least.");
        } else say("CAD needs GSX_rext: LRESPR flp1_GSX_rext, before it.");
        qcall(3, 1, 0L, 0L, 250, con, 0L);              /* (5 seconds, or a key) */
        leave();
        return 0;
}

void sys_end()
{
        long t = k_ticks() + 100;

        if (ser) {
                while (!lst_ok() && k_ticks() < t) k_idle();
                qcall(2, 2, 0L, 0L, 0, ser, 0L);
        }
        qcall(1, 25, 0L, 0L, 0, (long) memlo, 0L);
        leave();
}
