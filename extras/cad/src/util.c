/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * util.c - strings, numbers to and from text, small mathematics */
#include "cad.h"

int slen(char *s) { char *p = s; while (*p) p++; return p - s; }

int scmp(char *a, char *b)
{
        while (*a && *a == *b) { a++; b++; }
        return (uc) *a - (uc) *b;
}

int up_(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

int sncmpi(char *a, char *b, int n)
{
        while (n-- > 0) {
                if (up_(*a) != up_(*b)) return 1;
                if (!*a) return 0;
                a++; b++;
        }
        return 0;
}

int scmpi(char *a, char *b) { return sncmpi(a, b, 32000); }

void scpy(char *d, char *s, int max)
{
        while (--max > 0 && *s) *d++ = *s++;
        *d = 0;
}

void upper(char *s) { for (; *s; s++) *s = up_(*s); }

void bcopy_(char *d, char *s, long n)
{
        long *p = (long *) d, *q = (long *) s;

        for (; n >= 4; n -= 4) *p++ = *q++;
        d = (char *) p; s = (char *) q;
        while (n-- > 0) *d++ = *s++;
}

void bzero_(char *d, long n)
{
        long *p = (long *) d;

        for (; n >= 4; n -= 4) *p++ = 0;
        d = (char *) p;
        while (n-- > 0) *d++ = 0;
}

static double p10tab[] = { 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
        1e12, 1e13, 1e14, 1e15 };
double p10(int n)
{
        double r;

        if (n < 0) return 1.0 / p10(-n);
        if (n < 16) return p10tab[n];
        for (r = p10tab[15], n -= 15; n > 15; n -= 15) r *= p10tab[15];
        return r * p10tab[n];
}

/* number at *pp, which goes on to the character after it. The digits are put
 * together in longs: only two or three operations with doubles */
double str2d(char **pp)
{
        register char *p = *pp;
        register ul v = 0;
        ul hi = 0;
        int neg = 0, nd = 0, dec = 0, dot = 0, ex = 0, eneg = 0, z = 0, add = 0, k;
        double r;

        while (*p == ' ') p++;
        if (*p == '-') { neg = 1; p++; }
        else if (*p == '+') p++;
        for (;; p++) {
                if (*p == '.') { if (dot) break; dot = 1; continue; }
                if (*p < '0' || *p > '9') break;
                if (*p == '0' && dot) { z++; continue; }        /* they may be the last */
                for (k = dot ? z + 1 : 1; k > 0; k--) {
                        if (nd == 18) { if (!dot) ex++; add = 0; continue; }
                        add = 1;
                        if (nd == 9) { hi = v; v = 0; }
                        v = v * 10;
                        if (nd || k == 1) nd++;
                        if (dot) dec++;
                }
                z = 0;
                if (add) v += *p - '0';
                if (!v && !hi) nd = 0;
        }
        if (*p == 'e' || *p == 'E') {
                p++;
                if (*p == '-') { eneg = 1; p++; }
                else if (*p == '+') p++;
                for (k = 0; *p >= '0' && *p <= '9'; p++) if (k < 1000) k = k * 10 + *p - '0';
                ex += eneg ? -k : k;
        }
        *pp = p;
        r = (double) (long) v;
        if (hi) r += (double) (long) hi * p10(nd - 9);
        ex -= dec;
        if (ex > 250) ex = 250;                 /* (p10 of more is not a number) */
        if (ex < -250) ex = -250;
        if (ex < 0) r /= p10(-ex);
        else if (ex > 0) r *= p10(ex);
        return neg ? -r : r;
}

int isnum(char *s)
{
        int n = 0;

        if (*s == '-' || *s == '+') s++;
        for (; (*s >= '0' && *s <= '9') || *s == '.'; s++) if (*s != '.') n++;
        if (n && (*s == 'e' || *s == 'E')) {
                s++;
                if (*s == '-' || *s == '+') s++;
                while (*s >= '0' && *s <= '9') s++;
        }
        return n && !*s;
}

char *fmti(char *b, long v)
{
        char t[12];
        int n = 0;
        ul u = v < 0 ? -v : v;

        if (v < 0) *b++ = '-';
        if (u < 100000000L) {
                digs8(t, (long) u);
                for (; n < 7 && t[n] == '0'; n++) ;
                while (n < 8) *b++ = t[n++];
                *b = 0;
                return b;
        }
        do { t[n++] = '0' + (int) (u % 10); u /= 10; } while (u);
        while (n) *b++ = t[--n];
        *b = 0;
        return b;
}

/* v with prec decimals (0-8). Returns the end */
char *fmtd(char *b, double v, int prec)
{
        char *s = b, *q, t[8];
        double ip, sc;
        long f, l;
        double h;
        int k;

        if (v < 0.0) { *b++ = '-'; v = -v; }
        if (v > 1e15) { *b++ = '*'; *b = 0; return b; }
        sc = p10(prec);
        v += 0.5 / sc;
        if (v < 2147483647.0) {
                f = (long) v;
                b = fmti(b, f);
                f = (long) ((v - (double) f) * sc);
        }
        else {
                ip = floor(v);
                f = (long) ((v - ip) * sc);
                h = floor(ip / 1e9);
                l = (long) (ip - h * 1e9);
                b = fmti(b, (long) h);
                for (k = 8; k >= 0; k--) { b[k] = '0' + (int) (l % 10); l /= 10; }
                b += 9;
        }
        if (prec) {
                *b++ = '.';
                digs8(t, f);
                for (k = 8 - prec; k < 8; ) *b++ = t[k++];
        }
        *b = 0;
        if (*s == '-') {                        /* -0.0000 */
                for (q = s + 1; *q == '0' || *q == '.'; q++) ;
                if (!*q) { for (q = s; (*q = q[1]) != 0; q++) ; b--; }
        }
        return b;
}

/* %s %d (int) %l (long) %f (double, luprec decimals) %a (angle) %c %% */
extern int luprec, auprec;
int fmtf(char *b, char *f, int *ap)
{
        char *o = b, *s;

        for (; *f; f++) {
                if (*f != '%') { *b++ = *f; continue; }
                switch (*++f) {
                case 's':
                        for (s = *(char **) ap; *s; ) *b++ = *s++;
                        ap += 2;
                        break;
                case 'd': b = fmti(b, (long) *ap++); break;
                case 'l': b = fmti(b, *(long *) ap); ap += 2; break;
                case 'f': b = fmtd(b, *(double *) ap, luprec); ap += 4; break;
                case 'a': b = fmtd(b, *(double *) ap, auprec); ap += 4; break;
                case 'c': *b++ = *ap++; break;
                default: *b++ = *f;
                }
        }
        *b = 0;
        return b - o;
}

void pr(char *fmt, ...)
{
        char b[400];

        fmtf(b, fmt, (int *) ((char **) &fmt + 1));
        u_puts(b);
}

double hyp(double x, double y) { return sqrt(x * x + y * y); }
double dmin(double a, double b) { return a < b ? a : b; }
double dmax(double a, double b) { return a > b ? a : b; }

/* 0 <= a < 360 */
double norm(double a)
{
        if (a < 0.0 || a >= 360.0) {
                a -= floor(a / 360.0) * 360.0;
                if (a >= 360.0) a -= 360.0;
        }
        return a;
}

/* direction in degrees. The right ones are exact */
double ang(double x, double y)
{
        if (y == 0.0) return x < 0.0 ? 180.0 : 0.0;
        if (x == 0.0) return y < 0.0 ? 270.0 : 90.0;
        return norm(DEG(atan2(y, x)));
}
