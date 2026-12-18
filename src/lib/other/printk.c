#include <lib.h>

/* printk(fmt, ...): formatted output to putc().
 * Rewritten for gcc (-mshort): the original walked the stack with pointer
 * arithmetic that gcc miscompiles when int is 16 bits.  Supports %d %u %x %o
 * %c %s, the long variants (%ld, %D, %U, %X, %O), field width, '-', '0' and '*'.
 */

#define MAXDIG	12

_PROTOTYPE( void putc, (int ch));	/* user-supplied, should be putk */

static char *numtoa(buf, num, radix)
char *buf;
unsigned long num;
int radix;
{
  /* Convert NUM into digits at the end of BUF; return pointer to first digit. */
  char *q = buf + MAXDIG;
  int i;

  do {
	i = (int) (num % radix);
	i += '0';
	if (i > '9') i += 'A' - '0' - 10;
	*--q = i;
	num = num / radix;
  } while (num != 0);
  return(q);
}

void printk(char *fmt, ...)
{
  __builtin_va_list args;
  char buf[MAXDIG + 2];
  char *s, *p;
  int c, width, ljust, zfill, radix, lflag, neg, len;
  long l;
  unsigned long ul;

  __builtin_va_start(args, fmt);
  for (;;) {
	c = *fmt++;
	if (c == 0) break;
	if (c != '%') {
		putc(c);
		continue;
	}
	ljust = 0;
	zfill = ' ';
	if (*fmt == '-') { fmt++; ljust = 1; }
	if (*fmt == '0') { fmt++; zfill = '0'; }
	width = 0;
	for (;;) {
		c = *fmt++;
		if (c >= '0' && c <= '9') width = width * 10 + (c - '0');
		else if (c == '*') width = __builtin_va_arg(args, int);
		else break;
	}
	lflag = 0;
	if (c == 'l' || c == 'L') {
		lflag = 1;
		if (*fmt) c = *fmt++;
	}
	neg = 0;
	s = buf;
	len = 0;
	switch (c) {
	    case 'D': lflag = 1;
	    case 'd':
		if (lflag) l = __builtin_va_arg(args, long);
		else l = __builtin_va_arg(args, int);
		if (l < 0) { neg = 1; ul = -l; } else ul = l;
		radix = 10;
		goto number;
	    case 'U': lflag = 1;
	    case 'u': radix = 10; goto unsign;
	    case 'X': lflag = 1;
	    case 'x': radix = 16; goto unsign;
	    case 'O': lflag = 1;
	    case 'o': radix = 8;
	    unsign:
		if (lflag) ul = __builtin_va_arg(args, unsigned long);
		else ul = (unsigned int) __builtin_va_arg(args, int);
	    number:
		p = numtoa(buf, ul, radix);
		len = buf + MAXDIG - p;
		s = p;
		if (neg) {
			if (zfill == '0') { putc('-'); width--; }
			else { *--s = '-'; len++; }
		}
		break;
	    case 'c':
		zfill = ' ';
		buf[0] = __builtin_va_arg(args, int);
		s = buf;
		len = 1;
		break;
	    case 's':
		zfill = ' ';
		s = __builtin_va_arg(args, char *);
		if (s == 0) s = "(null)";
		for (len = 0; s[len] != 0; len++) ;
		break;
	    default:
		buf[0] = c;
		s = buf;
		len = 1;
		break;
	}
	width -= len;
	if (!ljust) while (width-- > 0) putc(zfill);
	while (len-- > 0) putc(*s++);
	if (ljust) while (width-- > 0) putc(' ');
  }
  __builtin_va_end(args);
}
