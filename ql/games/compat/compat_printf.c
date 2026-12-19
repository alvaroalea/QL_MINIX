/* printf family with %e %f %g for the BSD games.  The libc _doprintf is built without
 * floating point (it prints '?'), and putting soft-float in it would grow every command,
 * so the games get their own: compat.h maps printf, fprintf, sprintf, vfprintf... to ql_*. */
#define COMPAT_PLAIN_PRINTF
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <math.h>

struct sink { FILE *f; char *buf; int n; };

static void put(struct sink *s, int c)
{
	if (s->buf) *s->buf++ = c; else putc(c, s->f);
	s->n++;
}

/* digits of a non-negative double that is an integer value < 1e15, most significant first */
static int digits(double r, char *out)
{
	char tmp[24];
	int n = 0, i;
	if (r < 1) { out[0] = '0'; return 1; }
	while (r >= 1 && n < 20) {
		double q = floor(r / 10);
		tmp[n++] = '0' + (int) (r - q * 10);
		r = q;
	}
	for (i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
	return n;
}

/* fixed notation with prec decimals; returns length */
static int fmt_f(char *o, double x, int prec, int alt)
{
	char d[24];
	int n, k = 0, i;
	double scale = 1;
	for (i = 0; i < prec; i++) scale *= 10;
	n = digits(floor(x * scale + 0.5), d);
	while (n <= prec) { memmove(d + 1, d, n); d[0] = '0'; n++; }	/* leading zeros so that there is an integer digit */
	for (i = 0; i < n - prec; i++) o[k++] = d[i];
	if (prec || alt) o[k++] = '.';
	for (; i < n; i++) o[k++] = d[i];
	o[k] = 0;
	return k;
}

/* decimal exponent of x (x > 0) after rounding to nd significant digits; mant gets the nd digits */
static int sci_digits(double x, int nd, char *mant)
{
	int e = 0, n, i;
	double m = x, r;
	if (x == 0) { for (i = 0; i < nd; i++) mant[i] = '0'; return 0; }
	while (m >= 10) { m /= 10; e++; }
	while (m < 1) { m *= 10; e--; }
	for (i = 1; i < nd; i++) m *= 10;
	r = floor(m + 0.5);
	{
		double lim = 1;
		for (i = 1; i < nd; i++) lim *= 10;
		if (r >= lim * 10) { r /= 10; e++; r = floor(r + 0.5); }
	}
	n = digits(r, mant);
	while (n < nd) mant[n++] = '0';
	return e;
}

static int fmt_e(char *o, double x, int prec, int alt, int up)
{
	char m[24];
	int e, k = 0, i;
	if (prec > 15) prec = 15;
	e = sci_digits(x, prec + 1, m);
	o[k++] = m[0];
	if (prec || alt) o[k++] = '.';
	for (i = 1; i <= prec; i++) o[k++] = m[i];
	o[k++] = up ? 'E' : 'e';
	o[k++] = e < 0 ? '-' : '+';
	if (e < 0) e = -e;
	if (e >= 100) o[k++] = '0' + e / 100;
	o[k++] = '0' + (e / 10) % 10;
	o[k++] = '0' + e % 10;
	o[k] = 0;
	return k;
}

static int fmt_g(char *o, double x, int prec, int alt, int up)
{
	char m[24];
	int e, k, i;
	if (prec == 0) prec = 1;
	if (prec > 15) prec = 15;
	e = x == 0 ? 0 : sci_digits(x, prec, m);
	if (e < -4 || e >= prec) k = fmt_e(o, x, prec - 1, alt, up);
	else k = fmt_f(o, x, prec - 1 - e, alt);
	if (!alt) {		/* strip trailing zeros of the fraction */
		char *p = o, *exp = 0;
		for (i = 0; i < k; i++) if (o[i] == 'e' || o[i] == 'E') { exp = o + i; break; }
		if (memchr(o, '.', exp ? exp - o : k)) {
			char *end = exp ? exp : o + k, *q = end;
			while (q[-1] == '0') q--;
			if (q[-1] == '.') q--;
			if (exp) { memmove(q, exp, k - (exp - o) + 1); k = (q - o) + (k - (exp - o)); }
			else { *q = 0; k = q - o; }
		}
		(void) p;
	}
	return k;
}

int ql_vfmt(struct sink *s, const char *f, va_list ap)
{
	char buf[64], num[40];
	while (*f) {
		int left = 0, zero = 0, plus = 0, space = 0, alt = 0, width = 0, prec = -1, lng = 0;
		int c, len, i, neg;
		const char *str;
		if (*f != '%') { put(s, *f++); continue; }
		f++;
		for (;; f++) {
			if (*f == '-') left = 1; else if (*f == '0') zero = 1; else if (*f == '+') plus = 1;
			else if (*f == ' ') space = 1; else if (*f == '#') alt = 1; else break;
		}
		if (*f == '*') { width = va_arg(ap, int); f++; if (width < 0) { left = 1; width = -width; } }
		else while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
		if (*f == '.') {
			f++; prec = 0;
			if (*f == '*') { prec = va_arg(ap, int); f++; }
			else while (*f >= '0' && *f <= '9') prec = prec * 10 + *f++ - '0';
		}
		while (*f == 'l' || *f == 'h' || *f == 'L') { if (*f == 'l') lng = 1; f++; }
		c = *f++;
		neg = 0;
		str = buf;
		switch (c) {
		case 0: return s->n;
		case '%': put(s, '%'); continue;
		case 'c': buf[0] = va_arg(ap, int); len = 1; zero = 0; break;
		case 's':
			str = va_arg(ap, const char *);
			if (str == 0) str = "(null)";
			len = strlen(str);
			if (prec >= 0 && len > prec) len = prec;
			zero = 0;
			break;
		case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'p': {
			unsigned long u;
			int base = c == 'o' ? 8 : (c == 'u' || c == 'd' || c == 'i') ? 10 : 16;
			if (c == 'd' || c == 'i') {
				long v = lng ? va_arg(ap, long) : (long) va_arg(ap, int);
				if (v < 0) { neg = 1; u = 0UL - (unsigned long) v; } else u = v;
			} else if (c == 'p') { u = (unsigned long) va_arg(ap, void *); lng = 1; }
			else u = lng ? va_arg(ap, unsigned long) : (unsigned long) va_arg(ap, unsigned);
			i = 40;
			do { int d = u % base; num[--i] = d < 10 ? '0' + d : (c == 'X' ? 'A' : 'a') + d - 10; u /= base; } while (u);
			while (40 - i < prec) num[--i] = '0';
			if (alt && base == 16 && num[i] != '0') { num[--i] = c == 'X' ? 'X' : 'x'; num[--i] = '0'; }
			if (neg) num[--i] = '-'; else if (plus && base == 10) num[--i] = '+'; else if (space && base == 10) num[--i] = ' ';
			str = num + i; len = 40 - i;
			if (prec >= 0) zero = 0;
			break;
		}
		case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': {
			double x = va_arg(ap, double);
			if (x < 0) { neg = 1; x = -x; }
			if (prec < 0) prec = 6;
			len = 0;
			if (neg) buf[len++] = '-'; else if (plus) buf[len++] = '+'; else if (space) buf[len++] = ' ';
			if (c == 'f' || c == 'F') len += fmt_f(buf + len, x, prec, alt);
			else if (c == 'e' || c == 'E') len += fmt_e(buf + len, x, prec, alt, c == 'E');
			else len += fmt_g(buf + len, x, prec, alt, c == 'G');
			break;
		}
		default: put(s, '%'); put(s, c); continue;
		}
		if (zero && !left) {		/* zero padding goes after the sign */
			int sg = (str[0] == '-' || str[0] == '+' || str[0] == ' ');
			if (sg) { put(s, str[0]); str++; len--; width--; }
			for (i = len; i < width; i++) put(s, '0');
			for (i = 0; i < len; i++) put(s, str[i]);
			continue;
		}
		if (!left) for (i = len; i < width; i++) put(s, ' ');
		for (i = 0; i < len; i++) put(s, str[i]);
		if (left) for (i = len; i < width; i++) put(s, ' ');
	}
	return s->n;
}

int ql_vfprintf(FILE *f, const char *fmt, va_list ap)
{
	struct sink s;
	s.f = f; s.buf = 0; s.n = 0;
	return ql_vfmt(&s, fmt, ap);
}
int ql_vsprintf(char *b, const char *fmt, va_list ap)
{
	struct sink s;
	int n;
	s.f = 0; s.buf = b; s.n = 0;
	n = ql_vfmt(&s, fmt, ap);
	*s.buf = 0;
	return n;
}
int ql_vprintf(const char *fmt, va_list ap) { return ql_vfprintf(stdout, fmt, ap); }
int ql_printf(const char *fmt, ...) { va_list ap; int n; va_start(ap, fmt); n = ql_vfprintf(stdout, fmt, ap); va_end(ap); return n; }
int ql_fprintf(FILE *f, const char *fmt, ...) { va_list ap; int n; va_start(ap, fmt); n = ql_vfprintf(f, fmt, ap); va_end(ap); return n; }
int ql_sprintf(char *b, const char *fmt, ...) { va_list ap; int n; va_start(ap, fmt); n = ql_vsprintf(b, fmt, ap); va_end(ap); return n; }

/* ---- reading doubles (libc scanf has no %f/%lf) ---- */
double atof(const char *s)
{
	double v = 0, scale = 1;
	int neg = 0, e = 0, eneg = 0, seen = 0;
	while (*s == ' ' || *s == '\t') s++;
	if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
	while (*s >= '0' && *s <= '9') { v = v * 10 + (*s++ - '0'); seen = 1; }
	if (*s == '.') {
		s++;
		while (*s >= '0' && *s <= '9') { v = v * 10 + (*s++ - '0'); scale *= 10; seen = 1; }
	}
	if (seen && (*s == 'e' || *s == 'E')) {
		s++;
		if (*s == '-') { eneg = 1; s++; } else if (*s == '+') s++;
		while (*s >= '0' && *s <= '9') e = e * 10 + (*s++ - '0');
		while (e-- > 0) { if (eneg) scale *= 10; else v *= 10; }
	}
	v /= scale;
	return neg ? -v : v;
}
/* like scanf("%lf", d): returns 1, 0 (no number) or EOF */
int ql_scan_double(double *d)
{
	char b[40];
	int c, n = 0;
	fflush(stdout);
	do c = getc(stdin); while (c == ' ' || c == '\t' || c == '\n');
	if (c == EOF) return EOF;
	while (n < 39 && ((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E')) {
		b[n++] = c;
		c = getc(stdin);
	}
	if (c != EOF) ungetc(c, stdin);
	b[n] = 0;
	if (n == 0 || (n == 1 && !(b[0] >= '0' && b[0] <= '9'))) return 0;
	*d = atof(b);
	return 1;
}
