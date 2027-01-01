/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * minix.c - the system is Minix/QL, and the screen a window of MGR: gsx_go draws there
 * what view.c asks from GSX. All goes by the terminal of the window: the drawing as
 * escape sequences, and from there come the keys, the mouse and the changes of the window.
 * Built by tools/build_minix.py, this file with GCC (int of 16 bits) and the rest with c68; see also
 * ql/doc/CAD.md in QL_MINIX. With GCC what is added to a pointer, and the difference of two, have 16 bits.
 * Nothing here uses malloc or stdio: the free memory is one piece, and it is the drawing's */
#include <sys/types.h>
#include <sys/times.h>
#include <sgtty.h>
#include <fcntl.h>
#include <unistd.h>
#include <mgr/window.h>
#undef ESC
#undef SRC
#undef DST
#include "cad.h"

#define LIB "/usr/lib/cad/"             /* fonts, patterns and drawings */
#define STACK 16000L                    /* what is left for the stack */

extern char *brksize;
extern char *getenv();
extern void ql_sleep_ticks(int n);      /* (of the library of MGR for the QL) */

char sys_os[] = "Minix";
int sys_dirw = 14;
char *memlo, *memtop;
int DOS_ERR;

/* ---- to MGR: ESC numbers letter */
static char ob[1024];
static int on;

static void flush()
{
        char *p = ob;
        int n;

        while (on > 0) {
                n = write(1, p, on);
                if (n < 0) { if (errno == EINTR) continue; break; }
                p += n; on -= n;
        }
        on = 0;
}

static void put(int c)
{
        ob[on++] = c;
        if (on == sizeof ob) flush();
}

static void num(int v)
{
        char b[6];
        int n = 0;
        ui u = v;

        if (v < 0) { put('-'); u = -v; }
        do { b[n++] = '0' + u % 10; u /= 10; } while (u);
        while (n) put(b[--n]);
}

static int a[8];                        /* the numbers of the next one */
static void esc(int c, int n)
{
        int i;

        put(27);
        for (i = 0; i < n; i++) { if (i) put(','); num(a[i]); }
        put(c);
}

static void esc1(int c, int v) { a[0] = v; esc(c, 1); }

/* with a string after it: k numbers (in a) and its length */
static void escs(int c, int k, char *s)
{
        a[k] = slen(s);
        esc(c, k + 1);
        while (*s) put(*s++);
}

/* ---- from MGR: the keys as they are, and after PRE what is not a key: a space and the answer
 * to a question, or our name for an event (sys_init) */
#define PRE 30
static int kq[32], kh, kt;              /* the keys: scan code << 8 | character */
static int active = 1;                  /* our window has the keyboard */
static int mpend;                       /* the mouse has been asked for, and there is no answer yet */
static int lx = -1, ly, bdr;            /* where it was; the edge of the window counts for it */
static int ans[4], got;                 /* the last 4 numbers of the other answers */
static int st;                          /* 1 after PRE, 2 in a line, 3 after ESC, 4 after ESC [ */
static long stt;
static char ln[60];
static int nln, quiet;

static void key(int k)
{
        if (((kh + 1) & 31) != kt) { kq[kh] = k; kh = (kh + 1) & 31; }
}

static long now()
{
        struct tms t;

        return times(&t);
}

static void mouseat(int x, int y)
{
        x -= bdr; y -= bdr;
        if (x == lx && y == ly) return;         /* (then the cursor keys can move it) */
        lx = x; ly = y;
        quiet = 0;
        if (x < 0 || y < 0 || x >= scrw || y >= scrh) return;
        mx = x; my = y;
}

/* a whole line that is not keys */
static void line()
{
        char *p = ln + 1;
        int v[4], n = 0, i, s;

        for (i = 0; i < 4; i++) v[i] = 0;
        while (*p) {
                for (s = 0; *p == ' '; p++) ;
                if (*p == '-') { s = 1; p++; }
                if (*p >= '0' && *p <= '9') {
                        if (n == 4) { for (i = 0; i < 3; i++) v[i] = v[i + 1]; n = 3; }
                        for (v[n] = 0; *p >= '0' && *p <= '9'; p++) v[n] = v[n] * 10 + *p - '0';
                        if (s) v[n] = -v[n];
                        n++;
                }
                while (*p && *p != ' ') p++;    /* (the name of the machine, or of a font) */
        }
        switch (ln[0]) {
        case ' ':
                if (mpend) { mpend = 0; if (n >= 2) mouseat(v[0], v[1]); break; }
                for (i = 0; i < 4; i++) ans[i] = v[i];
                got = 1;
                break;
        case '1': case '2':
                if (n >= 2) { lx = -1; mouseat(v[0], v[1]); }
                mbut |= ln[0] == '1' ? 1 : 2;
                break;
        case 'S': case 'R': winch = 1; break;
        case 'A': active = 1; quiet = 0; break;
        case 'D': active = 0; break;
        }
}

static void input(int c)
{
        static int arrow[4] = { 0x4800, 0x5000, 0x4D00, 0x4B00 };       /* A up, B down, C right, D left */

        switch (st) {
        case 1:
                st = 0;
                if (c == PRE) return;
                nln = 0;
                st = 2;                 /* and: */
        case 2:
                if (c == '\n') { ln[nln] = 0; st = 0; line(); }
                else if (nln < sizeof ln - 1) ln[nln++] = c;
                return;
        case 3:
                if (c == '[') { st = 4; return; }
                key(27);
                st = 0;
                break;
        case 4:
                if (c >= 'A' && c <= 'D') key(arrow[c - 'A']);
                if (c >= '@') st = 0;
                return;
        }
        if (c == PRE) st = 1;
        else if (c == 27) { st = 3; stt = now(); }
        else if (c < 128) key(c == 10 ? 13 : c);
}

/* what has come, without waiting. 0 = nothing */
static int pump()
{
        static uc b[64];
        int n = 0, i;

        if (ioctl(0, FIONREAD, (struct sgttyb *) &n) < 0 || n <= 0) {
                if (st == 3 && now() - stt > 5) { st = 0; key(27); }    /* only ESC: no arrow */
                return 0;
        }
        n = read(0, (char *) b, n > sizeof b ? sizeof b : n);
        for (i = 0; i < n; i++) input(b[i]);
        return n > 0;
}

/* a question to MGR, and its answer in ans. 0 = there was none in 5 seconds */
static int ask(int what)
{
        long t = now();

        got = 0;
        esc1(E_GETINFO, what);
        flush();
        while (!got) {
                if (pump()) continue;
                if (now() - t > 250) { mpend = 0; return 0; }
                ql_sleep_ticks(1);
        }
        return 1;
}

/* each of them is a message to another task: while the CAD works, only some times */
static int gskip, tskip;

int k_get()
{
        if (kh == kt && --gskip <= 0) {
                gskip = 4;
                flush();
                while (pump()) ;
        }
        if (kh == kt) return 0;
        {
                int k = kq[kt];
                kt = (kt + 1) & 31;
                return k;
        }
}

long k_ticks()
{
        static long t;

        if (--tskip <= 0) { tskip = 8; t = now(); }
        return t;
}

/* Minix does not say if SHIFT is down: an arrow that is kept down goes faster */
int k_shift()
{
        static long t;
        static int n;
        long u = now();

        n = u - t < 12 ? n + 1 : 0;
        t = u;
        return n > 5 ? 2 : 0;
}

/* MGR says nothing when the mouse moves, so it is asked: less if it does not move, and never if the
 * window is not the active one */
void k_idle()
{
        int n;

        if (mpend && ++mpend > 100) mpend = 0;          /* (the answer has been lost) */
        if (!mpend && active) { esc1(E_GETINFO, G_MOUSE2); mpend = 1; }
        flush();
        if (quiet < 100) quiet++;
        for (n = !active ? 10 : quiet > 50 ? 4 : 1; n; n--) {
                ql_sleep_ticks(1);
                while (pump()) ;
                if (kh != kt || mbut || winch) break;
        }
        gskip = tskip = 0;
}

void k_bell() { put(7); }

/* ---- the functions of GSX that view.c uses. The colour is paper (0) or ink, and the mode says what
 * is done with it; the letter is always with its paper */
static int *co, *ii, *pi, *io, *po;
static int mode = 1, lcol = 1, tcol = 1, fcolr = 1, lpat = -1;  /* (fcol is of view.c) */
static int fw = 8, fh = 8, func = -1;

static void setf(int col)               /* the function of MGR for lines and areas */
{
        int f = mode == 3 ? 6 : col ? 15 : 0;

        if (f != func) esc1(E_BITBLT, func = f);
}

static int px(int v) { return (int) ((long) v * scrw >> 15); }
static int py(int v) { return scrh - 1 - (int) ((long) v * scrh >> 15); }

static void seg(int x0, int y0, int x1, int y1)
{
        a[0] = x0; a[1] = y0; a[2] = x1; a[3] = y1;
        esc(E_LINE, 4);
}

static void box(int x, int y, int w, int h)
{
        a[0] = x; a[1] = y; a[2] = w; a[3] = h;
        esc(E_BITBLT, 4);
}

/* a line of dashes: MGR has none, so each dash is a line. The pattern goes on in the next one */
static ui lrot;
static void dashes(int x0, int y0, int x1, int y1)
{
        int dx = abs(x1 - x0), dy = abs(y1 - y0), sx = x1 < x0 ? -1 : 1, sy = y1 < y0 ? -1 : 1;
        int n = dx > dy ? dx : dy, e = n >> 1, in = 0, bx = 0, by = 0, ex = 0, ey = 0, i;

        for (i = 0; i <= n; i++) {
                if (lrot & 0x8000) { if (!in) { bx = x0; by = y0; in = 1; } ex = x0; ey = y0; }
                else if (in) { seg(bx, by, ex, ey); in = 0; }
                if (i == n) break;              /* (the last point is the first of the next one) */
                lrot = lrot << 1 | lrot >> 15;
                if (dx > dy) { x0 += sx; if ((e -= dy) < 0) { e += dx; y0 += sy; } }
                else { y0 += sy; if ((e -= dx) < 0) { e += dy; x0 += sx; } }
        }
        if (in) seg(bx, by, ex, ey);
}

static void poly(int n)
{
        int x, y, x1, y1, i;

        setf(lcol);
        lrot = lpat;
        x = px(pi[0]); y = py(pi[1]);
        for (i = 1; i < n; i++, x = x1, y = y1) {
                x1 = px(pi[i + i]); y1 = py(pi[i + i + 1]);
                if (lpat != -1) dashes(x, y, x1, y1);
                else if (i == 1) seg(x, y, x1, y1);
                else { a[0] = x1; a[1] = y1; esc(E_LINE, 2); }  /* from where it is */
        }
}

/* an area, row by row: where its edges cross the row, in pairs. The same again in the next
 * row is only one box. And its edge as lines, as GSX does */
static void area(int n)
{
        static int q[300], c[150];
        int i, j, k, y, y0 = 32767, y1 = -1, bx = 0, bw = 0, bh = 0;

        if (n > 149) n = 149;
        for (i = 0; i < n; i++) {
                q[i + i] = px(pi[i + i]);
                q[i + i + 1] = y = py(pi[i + i + 1]);
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
        }
        q[n + n] = q[0]; q[n + n + 1] = q[1];
        setf(fcolr);
        for (y = y0; y < y1; y++) {
                for (i = k = 0; i < n; i++) {
                        int *p = q + i + i, xa = p[0], ya = p[1], xb = p[2], yb = p[3], x;
                        if ((ya <= y) == (yb <= y)) continue;
                        x = xa + (int) ((long) (xb - xa) * (y - ya) / (yb - ya));
                        for (j = k++; j > 0 && c[j - 1] > x; j--) c[j] = c[j - 1];
                        c[j] = x;
                }
                if (bh && k == 2 && c[0] == bx && c[1] - c[0] + 1 == bw) { bh++; continue; }
                if (bh) box(bx, y - bh, bw, bh);
                bh = 0;
                if (k == 2) { bx = c[0]; bw = c[1] - c[0] + 1; bh = 1; }
                else for (i = 0; i + 1 < k; i += 2) box(c[i], y, c[i + 1] - c[i] + 1, 1);
        }
        if (bh) box(bx, y1 - bh, bw, bh);
        for (i = 0; i < n; i++) {
                int *p = q + i + i;
                if (!i) seg(p[0], p[1], p[2], p[3]);
                else { a[0] = p[2]; a[1] = p[3]; esc(E_LINE, 2); }
        }
}

static int ndc(int v, int all) { return (int) ((((long) v << 15) + (all >> 1)) / all); }

void gsx_go(long *pb)
{
        static int pat[8] = { -1, -1, 0xFFF0, 0xCCCC, 0xFE38, 0xFF00, 0xF888, 0xF0F0 };
        int i, n, x, y;

        co = (int *) pb[0]; ii = (int *) pb[1]; pi = (int *) pb[2]; io = (int *) pb[3]; po = (int *) pb[4];
        n = co[1];
        switch (co[0]) {
        case 1:                                 /* open, and again when the window changes */
                x = 512; y = 256;
                if (ask(G_COORDS)) { x = ans[2]; y = ans[3]; }
                if (x < 200) x = 200;           /* (less has no sense: a part is not seen) */
                if (y < 80) y = 80;
                io[0] = x - 1; io[1] = y - 1;
                io[3] = 470; io[4] = 700;       /* the pixel of the QL in mode 4 */
                io[10] = 1;
                po[1] = 1;
                break;
        case 2: flush(); break;
        case 3:
                setf(mode = 0);
                box(0, 0, scrw, scrh);
                mode = 1;
                break;
        case 6: if (n > 1) poly(n); break;
        case 7:
                setf(1);
                for (i = 0; i < n; i++) { x = px(pi[i + i]); y = py(pi[i + i + 1]); box(x, y, 1, 1); }
                break;
        case 8:
                a[0] = px(pi[0]);
                a[1] = py(pi[1]) + 2;           /* the cell is over it; base line: see 12 */
                esc(E_MOVE, 2);
                if (!tcol) esc(E_STANDOUT, 0);
                for (i = 0; i < co[3]; i++) put(ii[i] < 32 || ii[i] > 126 ? ' ' : ii[i]);
                if (!tcol) esc(E_STANDEND, 0);
                break;
        case 9: if (n > 2) area(n); break;
        case 11:
                x = px(pi[0]); y = py(pi[3]);
                setf(fcolr);
                box(x, y, px(pi[2]) - x + 1, py(pi[1]) - y + 1);
                break;
        case 12:
                po[1] = ndc(fh - 2, scrh);
                po[2] = ndc(fw, scrw); po[3] = ndc(fh, scrh);
                break;
        case 15: lpat = pat[ii[0] & 7]; break;
        case 17: lcol = ii[0]; break;
        case 21:                                /* 1, the one of MGR; 2, ours */
                esc1(E_FONT, ii[0] == 2 ? 92 : 0);
                if (ask(G_FONT) && ans[0] > 3 && ans[1] > 3) { fw = ans[0]; fh = ans[1]; }
                io[0] = ii[0];
                break;
        case 22: tcol = ii[0]; break;
        case 25: fcolr = ii[0]; break;
        case 32: io[0] = mode = ii[0]; break;
        case 109:                               /* only from the window to the window */
                io[0] = 2;
                if (*(long *) *(long *) (co + 7) || *(long *) *(long *) (co + 9)) break;
                x = px(pi[0]); y = py(pi[1]);
                a[0] = px(pi[4]); a[1] = py(pi[5]);
                a[2] = px(pi[2]) - x + 1; a[3] = py(pi[3]) - y + 1;
                a[4] = x; a[5] = y;
                esc1(E_BITBLT, func = 12);      /* (esc1 changes a[0]) */
                a[0] = px(pi[4]);
                esc(E_BITBLT, 6);
                break;
        case 119:
                a[0] = 92;
                escs(E_FONT, 1, LIB "5x8.fnt");
                io[0] = 1;
                break;
        }
}

/* ---- names. Minix has 14 letters, and capitals are not the same as small letters: a file is looked
 * for as it was typed, then in small letters, and then with the files of the program */
static char *base(char *s)
{
        char *p = s;

        for (; *s; s++) if (*s == '/') p = s + 1;
        return p;
}

static char *dot(char *s)
{
        char *p = 0;

        for (s = base(s); *s; s++) if (*s == '.') p = s;
        return p ? p : s;
}

static void lower(char *s) { for (; *s; s++) if (*s >= 'A' && *s <= 'Z') *s += 32; }

int hasext(char *name) { return *dot(name); }
int isext(char *name, char *ext) { return !scmpi(dot(name), ext); }

char *addext(char *name, char *ext)
{
        static char b[FNLEN];
        char *p;

        scpy(b, name, FNLEN - 4);
        p = dot(b);
        if (!*p) {
                if (slen(base(b)) > 10) base(b)[10] = 0;
                p = b + slen(b);
                scpy(p, ext, 5);
                lower(p);
        }
        return b;
}

void chgext(char *name, char *ext) { *dot(name) = 0; scpy(name, addext(name, ext), FNLEN); }

void sys_base(char *d, char *name)
{
        scpy(d, base(name), 32);
        *dot(d) = 0;
        upper(d);
}

void sys_tmp(char *tmp, char *name)
{
        int k = (int) (base(name) - name);

        scpy(tmp, name, k + 1);
        scpy(tmp + k, "cadsave.tmp", 12);
}

/* ---- files */
static int result(int h) { DOS_ERR = h < 0; return DOS_ERR ? 0 : h; }

int sys_open(char *name)
{
        char b[FNLEN + 16];
        int h = open(name, O_RDONLY);

        if (h < 0) {
                scpy(b, name, FNLEN);
                lower(base(b));
                h = open(b, O_RDONLY);
        }
        if (h < 0 && base(name) == name) {
                scpy(b, LIB, 16);
                scpy(b + slen(b), name, FNLEN);
                lower(b);
                h = open(b, O_RDONLY);
        }
        return result(h);
}

void sys_where(char *name) { }          /* SAVE writes here, not with the files of the program */

int dos_create(char *name, int mode) { return result(creat(name, 0666)); }
int dos_close(int h) { DOS_ERR = close(h) < 0; return 0; }
int dos_delete(char *name) { DOS_ERR = unlink(name) < 0; return 0; }
int dos_rename(char *old, char *new) { DOS_ERR = rename(old, new) < 0; return 0; }

long dos_read(int h, int n, char *b)
{
        n = read(h, b, n);
        DOS_ERR = n < 0;
        return n < 0 ? 0L : (long) n;
}

long dos_write(int h, int n, char *b)
{
        int k = write(h, b, n);

        DOS_ERR = k != n;
        return k < 0 ? 0L : (long) k;
}

/* ---- lists of files: a directory is a file, with entries of a number and 14 letters */
static int dirh = -1, dirall;
static char dirpat[FNLEN];

static int wild_(char *p, char *s)
{
        for (; *p; p++, s++) {
                if (*p == '*') {
                        while (*p == '*') p++;
                        for (;; s++) { if (wild_(p, s)) return 1; if (!*s) return 0; }
                }
                if (!*s || (*p != '?' && *p != *s)) return 0;
        }
        return !*s;
}

int sys_next(char *n)
{
        struct { ui ino; char s[14]; } e;

        while (dirh >= 0 && read(dirh, (char *) &e, 16) == 16) {
                if (!e.ino || e.s[0] == '.') continue;
                bcopy_(n, e.s, 14L);
                n[14] = 0;
                if (dirall ? wild_(dirpat, n) : isext(n, ".DXF") || isext(n, ".DWG")) return 1;
        }
        if (dirh >= 0) close(dirh);
        dirh = -1;
        return 0;
}

/* spec: *.dxf, /usr/lib/cad/ ... */
int sys_dir(char *spec, char *n)
{
        char d[FNLEN];
        int k = spec ? (int) (base(spec) - spec) : 0;

        if (dirh >= 0) close(dirh);
        scpy(d, ".", 2);
        if (k) scpy(d, spec, k + 1);
        dirall = spec != 0;
        if (spec) scpy(dirpat, spec[k] ? spec + k : "*", FNLEN);
        dirh = open(d, O_RDONLY);
        return sys_next(n);
}

/* ---- the plotter: /dev/lp, in pieces */
static int lp = -1, nlp;
static char lpb[64];

static void lpflush() { if (nlp) write(lp, lpb, nlp); nlp = 0; }

int lst_ok()
{
        if (lp < 0) lp = open("/dev/lp", O_WRONLY);
        return lp >= 0;
}

void lst_out(int c)
{
        lpb[nlp++] = c;
        if (nlp == sizeof lpb || c == '\n') lpflush();
}

/* ---- the start and the end */
static struct sgttyb tty0;

static int fail(char *s)
{
        write(2, s, slen(s));
        return 0;
}

static void event(int e, char *s) { a[0] = e; escs(E_EVENT, 1, s); }

/* arg: in Minix, argv */
int sys_init(char *arg, char *n)
{
        char **av = (char **) arg, *t = getenv("TERM");
        struct sgttyb s;

        n[0] = 0;
        if (av[1]) scpy(n, av[1], FNLEN - 5);
        if (!t || sncmpi(t, "mgr", 3) || ioctl(0, TIOCGETP, &tty0) < 0 || !isatty(1))
                return fail("CAD needs a window of MGR: type mgrstart, and cad in a window.\n");
        memlo = (char *) (((long) brksize + 15) & ~15L);
        memtop = (char *) (((long) &s - STACK) & ~15L);
        if ((long) memtop - (long) memlo < 120000L || brk(memtop))      /* (for GCC the difference has 16 bits) */
                return fail("CAD needs more memory: chmem =300000 /usr/bin/cad, or close other programs.\n");
        s = tty0;
        s.sg_flags = (s.sg_flags | RAW) & ~(ECHO | CRMOD | CBREAK);
        ioctl(0, TIOCSETP, &s);
        esc1(E_PUSH, P_MENU | P_EVENT | P_FONT | P_CURSOR | P_FLAGS | P_TEXT | P_BITOP | P_CLEAR);
        esc1(E_SETMODE, M_ABS);
        esc1(E_SETMODE, M_NOWRAP);
        a[0] = M_DUPKEY; a[1] = PRE;
        esc(E_SETMODE, 2);
        esc1(E_SETCURSOR, CS_INVIS);
        event(1, "\0361%p\n");                  /* the button that MGR leaves to the programs; both */
        event(2, "\0362%p\n");
        event(5, "\036S\n");                    /* another size */
        event(6, "\036R\n");                    /* all has to be drawn again */
        event(7, "\036A\n");
        event(8, "\036D\n");
        if (ask(G_SYSTEM)) bdr = ans[2];        /* (name) width, height, edge, planes */
        return 1;
}

void sys_end()
{
        if (lp >= 0) { lpflush(); close(lp); }
        ask(G_ID);                              /* what was on its way is not for the shell */
        esc(E_POP, 0);
        put(12);
        flush();
        ioctl(0, TIOCSETP, &tty0);
}
