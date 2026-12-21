#include <lib.h>
#include <stdarg.h>
#include <stdio.h>

/* Minix/QL copy of src/lib/other/doprintf.c, with:
 *	%e %f %g %E %F %G (fpfmt.c: integer arithmetic only, exact),
 *	the flags - + space # 0 in any order, %i, the h modifier, a negative * width,
 *	and %.f meaning precision 0 (and %.0s printing nothing).
 * Option left from the original: NO_LONGD makes %d and %ld/%D equal.
 */

#define	MAXDIG		11	/* 32 bits in radix 8 */

#define	PUTC(c, f)	(nout++, putc(c, f))

extern int _fpfmt();	/* (FILE *, double, conv, width, prec, flags): returns the number of characters */

PRIVATE _PROTOTYPE( char *_itoa, (char *p, unsigned num, int radix));
#ifndef NO_LONGD
PRIVATE _PROTOTYPE( char *ltoa, (char *p, unsigned long num, int radix));
#endif

PRIVATE char *_itoa(p, num, radix)
register char *p;
register unsigned int num;
register radix;
{
  register i;
  register char *q;

  q = p + MAXDIG;
  do {
        i = (int) (num % radix);
        i += '0';
        if (i > '9') i += 'A' - '0' - 10;
        *--q = i;
  } while (num = num / radix);
  i = p + MAXDIG - q;
  do
        *p++ = *q++;
  while (--i);
  return(p);
}

#ifndef NO_LONGD
PRIVATE char *ltoa(p, num, radix)
register char *p;
register unsigned long num;
register radix;
{
  register i;
  register char *q;

  q = p + MAXDIG;
  do {
	i = (int) (num % radix);
	i += '0';
	if (i > '9') i += 'A' - '0' - 10;
	*--q = i;
  } while (num = num / radix);
  i = p + MAXDIG - q;
  do
	*p++ = *q++;
  while (--i);
  return(p);
}

#endif

#define	GETARG(typ)	va_arg(args, typ)

int _dprintn(iop, fmt, argsfix)
FILE *iop;
_CONST register char *fmt;
va_list argsfix;
{
  char buf[MAXDIG + 1];		/* +1 for sign */
  register char *p;
  register char *s;
  register c;
  register i;
  register short width;
  register short ndigit;
  register ndfnd;
  register ljust;
  register zfill;
  register hasprec;
  register lower;
  register fl;			/* flags for _fpfmt: 1 '-', 2 '+', 4 ' ', 8 '#', 16 '0' */
#ifndef NO_LONGD
  register lflag;
  register long l;
#endif
  register int *args = (int *) argsfix;
  long nout = 0;

  for (;;) {
	c = *fmt++;
	if (c == 0) return(nout);
	if (c != '%') {
		PUTC(c, iop);
		continue;
	}
	p = buf;
	s = buf;
	ljust = 0;
	zfill = ' ';
	fl = 0;
	for (;;) {
		c = *fmt;
		if (c == '-') { ljust++; fl |= 1; }
		else if (c == '+') fl |= 2;
		else if (c == ' ') fl |= 4;
		else if (c == '#') fl |= 8;
		else if (c == '0') { zfill = '0'; fl |= 16; }
		else break;
		fmt++;
	}
	for (width = 0;;) {
		c = *fmt++;
		if (c >= '0' && c <= '9')
			c -= '0';
		else if (c == '*') {
			c = GETARG(int);
			if (c < 0) {
				c = -c;
				if (ljust == 0) { ljust++; fl |= 1; }
			}
		}
		else
			break;
		width *= 10;
		width += c;
	}
	ndfnd = 0;
	ndigit = 0;
	hasprec = 0;
	lower = 0;
	if (c == '.') {
		hasprec = 1;
		for (;;) {
			c = *fmt++;
			if (c >= '0' && c <= '9')
				c -= '0';
			else if (c == '*')
				c = GETARG(int);
			else
				break;
			ndigit *= 10;
			ndigit += c;
			ndfnd++;
		}
	}
#ifndef NO_LONGD
	lflag = 0;
#endif
	if (c == 'h') {
		if (*fmt) c = *fmt++;
	} else if (c == 'l' || c == 'L') {
#ifndef NO_LONGD
		lflag++;
#endif
		if (*fmt) c = *fmt++;
	}
	switch (c) {
	    case 'X':
#ifndef NO_LONGD
		lflag++;
#endif
	    case 'x':
		lower = (c == 'x');
		c = 16;
		goto oxu;
	    case 'U':
#ifndef NO_LONGD
		lflag++;
#endif
	    case 'u':
		c = 10;
		goto oxu;
	    case 'O':
#ifndef NO_LONGD
		lflag++;
#endif
	    case 'o':
		c = 8;
  oxu:
#ifndef NO_LONGD
		if (lflag) {
			p = ltoa(p, (unsigned long)GETARG(long), c);
			break;
		}
#endif
		p = _itoa(p, (unsigned int)GETARG(int), c);
		break;
	    case 'D':
#ifndef NO_LONGD
		lflag++;
#endif
	    case 'i':
	    case 'd':
#ifndef NO_LONGD
		if (lflag) {
			if ((l = GETARG(long)) < 0) {
				*p++ = '-';
				l = -l;
			} else if (fl & 2) *p++ = '+';
			else if (fl & 4) *p++ = ' ';
			p = ltoa(p, (unsigned long)l, 10);
			break;
		}
#endif
		if ((i = GETARG(int)) < 0) {
			*p++ = '-';
			i = -i;
		} else if (fl & 2) *p++ = '+';
		else if (fl & 4) *p++ = ' ';
		p = _itoa(p, (unsigned int)i, 10);
		break;
	    case 'e':
	    case 'E':
	    case 'f':
	    case 'F':
	    case 'g':
	    case 'G':
		nout += _fpfmt(iop, GETARG(double), c, (int) width, hasprec ? (int) ndigit : -1, fl);
		continue;
	    case 'c':
		zfill = ' ';
		*p++ = GETARG(int);
		break;
	    case 's':
		zfill = ' ';
		if ((s = GETARG(char *)) == 0) s = "(null)";
		if (!hasprec) ndigit = 32767;
		for (p = s; *p && --ndigit >= 0; p++);
		break;
	    default:	*p++ = c;	  		break;
	}
	if (lower) for (ndfnd = 0; s + ndfnd < p; ndfnd++) if (s[ndfnd] >= 'A' && s[ndfnd] <= 'F') s[ndfnd] += 'a' - 'A';
	i = p - s;
	if ((width -= i) < 0) width = 0;
	if (ljust == 0) width = -width;
	if (width < 0) {
		if ((*s == '-' || *s == '+' || *s == ' ') && zfill == '0') {
			PUTC(*s++, iop);
			i--;
		}
		do
			PUTC(zfill, iop);
		while (++width != 0);
	}
	while (--i >= 0) PUTC(*s++, iop);
	while (width) {
		PUTC(zfill, iop);
		width--;
	}
  }
}

/* the header declares void _doprintf(); printf and fprintf use it, vfprintf wants the count */
void _doprintf(iop, fmt, argsfix)
FILE *iop;
_CONST char *fmt;
va_list argsfix;
{
  _dprintn(iop, fmt, argsfix);
}
