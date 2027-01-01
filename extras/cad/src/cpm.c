/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * cpm.c - the system is CP/M-68K: the start, the names and where the files are.
 * The dos_ functions are in cpmlib.s of QL_CPM68K, the rest in cpm.s */
#include "cad.h"

extern int m_ok(void), m_load(char *fcb);
extern void m_guard(void), m_end(void);
extern void k_mode(int on), con_reset(void), con_puts(char *s);
extern int dos_sdta(char *b), dos_sfirst(char *n, int a), dos_snext(void);
extern char bigbuf[];

char sys_os[] = "CP/M-68K";
int sys_dirw = 13;
char *memlo;
static int progdrv, f_drv;      /* drive of the program (1 = A:, 0 = current); of the last file, if it was there */
static char dta[64];

/* arg: the basepage */
int sys_init(char *arg, char *n)
{
        static char fcb[36];
        char *p = arg + 0x81;
        int k;

        k = m_ok();
        if (k == 0) { con_puts("CAD needs a newer BIOS: start CP/M from the current cpm68k_boot.img.\r\n$"); return 0; }
        if (k == 2) { con_puts("CAD cannot run inside GEM.\r\n$"); return 0; }
        progdrv = arg[0x24];
        if (progdrv < 0 || progdrv > 16) progdrv = 0;
        for (k = 0; k < 11; k++) fcb[k + 1] = "MOUSE   SYS"[k];
        fcb[0] = progdrv;
        m_guard();
        if (!m_load(fcb)) {
                fcb[0] = -1;
                m_load(fcb);
        }
        memlo = bigbuf;
        if (memtop - memlo < 120000L) {         /* v_init takes 68K at least; the rest, for the drawing */
                m_end();
                con_puts("CAD needs more memory: 640K of RAM (a TPA of 440K).\r\n$");
                return 0;
        }
        k_mode(1);
        while (*p == ' ' || *p == '\t') p++;
        for (k = 0; *p > ' ' && k < 20; ) n[k++] = *p++;
        if (p > arg + 0x81 + (uc) arg[0x80]) k = 0;
        n[k] = 0;
        return 1;
}

void sys_end()
{
        k_mode(0);
        m_end();
        con_reset();
}

/* ---- names: NAME.EXT, in capitals; ext only if it has none */
char *addext(char *name, char *ext)
{
        static char b[24];
        char *p = b, *s = name;
        int n = 0, dot = 0;

        if (s[0] && s[1] == ':') { *p++ = *s++; *p++ = *s++; }
        for (; *s && p < b + 18; s++) {
                if (*s == '.') { dot = 1; n = 0; *p++ = *s; }
                else if (n < (dot ? 3 : 8)) { *p++ = *s; n++; }
        }
        *p = 0;
        if (!dot) scpy(p, ext, 5);
        upper(b);
        return b;
}

static char *dot(char *s) { while (*s && *s != '.') s++; return s; }

int hasext(char *name) { return *dot(name); }
int isext(char *name, char *ext) { return !scmpi(dot(name), ext); }
void chgext(char *name, char *ext) { *dot(name) = 0; scpy(name, addext(name, ext), FNLEN); }

void sys_base(char *d, char *name)
{
        if (name[0] && name[1] == ':') name += 2;
        scpy(d, name, 32);
        *dot(d) = 0;
        upper(d);
}

void sys_tmp(char *tmp, char *name)
{
        int k = name[1] == ':' ? 2 : 0;

        bcopy_(tmp, name, 2L);
        scpy(tmp + k, "CADSAVE.$$$", 13);
}

/* ---- files */
static void setdrv(char *b, char *name, int d) { b[0] = '@' + d; b[1] = ':'; scpy(b + 2, name, 20); }

int sys_open(char *name)
{
        char b[24];
        int h;

        f_drv = 0;
        h = dos_open(name, 0);
        if (DOS_ERR && name[1] != ':' && progdrv) {
                setdrv(b, name, progdrv);
                h = dos_open(b, 0);
                if (!DOS_ERR) f_drv = progdrv;
        }
        return h;
}

void sys_where(char *name)
{
        char b[24];

        if (!f_drv) return;
        setdrv(b, name, f_drv);
        scpy(name, b, FNLEN);
}

static int gotdir(char *n)
{
        if (DOS_ERR) return 0;
        scpy(n, dta + 30, 14);
        return 1;
}

int sys_dir(char *spec, char *n)
{
        char b[FNLEN];

        scpy(b, spec ? spec : "*.D*", FNLEN);
        upper(b);
        dos_sdta(dta);
        dos_sfirst(b, 0);
        return gotdir(n);
}

int sys_next(char *n) { dos_snext(); return gotdir(n); }
