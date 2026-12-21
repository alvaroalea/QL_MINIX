/* fpfmt.c - %e %f %g for _doprintf (see doprintf.c), integer arithmetic only.
 *
 * The double is taken apart into sign, mantissa M (53 bits) and binary exponent E; value = M * 2^E.
 * Its exact decimal expansion is built with a small bignum in base 10000 (M * 2^E for E >= 0,
 * M * 5^-E / 10^-E otherwise), then rounded (round half to even on the exact value, like glibc)
 * at the wanted decimal position.  No floating point operation is used, so printf does not drag
 * the soft-float package into every program, and the result is exact for any precision.
 *
 * Frame: about 1.3 KB while a float is being printed.  Precision is limited to 1100 digits.
 * Test on a host with: cc -std=gnu89 -O2 -DFPFMT_TEST fpfmt.c -lm && ./a.out 300000 (compares with the C library). */
#ifdef FPFMT_TEST
#include <stdint.h>
#include <stdio.h>
typedef uint32_t u32;
#define HI(u) ((u).w[1])		/* little endian host */
#define LO(u) ((u).w[0])
#else
#include <lib.h>
#include <stdio.h>
typedef unsigned long u32;
#define HI(u) ((u).w[0])		/* big endian 68000 */
#define LO(u) ((u).w[1])
#endif

#define FL_MINUS 1
#define FL_PLUS  2
#define FL_SPACE 4
#define FL_ALT   8
#define FL_ZERO  16

#define NLIMB 200			/* 800 digits: 53 bit mantissa * 5^1074 has 767 */
#define NDIG  810
#define MAXPREC 1100

union dbl { double d; u32 w[2]; };

/* the decimal digits of the (rounded) value: dig[0..len) are '0'..'9', the decimal point is
 * after dp digits (dp <= 0: leading zeros after the point; dp > len: trailing zeros).  len == 0 is zero. */
struct num {
	char *dig;
	int len;
	int dp;
};

static char fdig(n, i)
struct num *n;
int i;
{
	return (i >= 0 && i < n->len) ? n->dig[i] : '0';
}

/* bignum *= m (m <= 15625) */
static int bmul(a, n, m)
unsigned short *a;
int n;
unsigned m;
{
	u32 carry = 0, t;
	int i;

	for (i = 0; i < n; i++) {
		t = (u32) a[i] * m + carry;
		a[i] = (unsigned short) (t % 10000);
		carry = t / 10000;
	}
	while (carry != 0 && n < NLIMB) {
		a[n++] = (unsigned short) (carry % 10000);
		carry /= 10000;
	}
	return n;
}

/* exact decimal digits of M * 2^e into dig (dig[0] is left free for a carry), returns the digit
 * count in *len and the position of the decimal point in *dp */
static void expand(mh, ml, e, dig, len, dp)
u32 mh, ml;
int e;
char *dig;
int *len, *dp;
{
	unsigned short a[NLIMB];
	int n = 0, i, k, nd;
	u32 c[4], r, t;
	char *p;

	/* M -> base 10000, by long division of the 64 bit value in 16 bit chunks */
	c[0] = mh >> 16; c[1] = mh & 0xFFFFUL; c[2] = ml >> 16; c[3] = ml & 0xFFFFUL;
	for (;;) {
		r = 0;
		for (i = 0; i < 4; i++) {
			t = (r << 16) | c[i];
			c[i] = t / 10000;
			r = t % 10000;
		}
		a[n++] = (unsigned short) r;
		if ((c[0] | c[1] | c[2] | c[3]) == 0) break;
	}
	k = 0;
	if (e >= 0) {
		while (e >= 13) { n = bmul(a, n, 8192); e -= 13; }
		if (e > 0) n = bmul(a, n, 1 << e);
	} else {
		k = -e;
		while (k >= 6) { n = bmul(a, n, 15625); k -= 6; }
		if (k > 0) { t = 1; for (i = 0; i < k; i++) t *= 5; n = bmul(a, n, (unsigned) t); }
		k = -e;
	}
	while (n > 1 && a[n - 1] == 0) n--;
	/* limbs -> digits */
	p = dig;
	t = a[n - 1];
	{
		char tmp[5];
		int j = 0;
		do { tmp[j++] = '0' + (int) (t % 10); t /= 10; } while (t);
		while (j) *p++ = tmp[--j];
	}
	for (i = n - 2; i >= 0; i--) {
		t = a[i];
		p[3] = '0' + (int) (t % 10); t /= 10;
		p[2] = '0' + (int) (t % 10); t /= 10;
		p[1] = '0' + (int) (t % 10); t /= 10;
		p[0] = '0' + (int) t;
		p += 4;
	}
	nd = (int) (p - dig);
	/* strip trailing zeros of the digit string (they do not change the value) */
	while (nd > 1 && dig[nd - 1] == '0') nd--;
	*len = nd;
	*dp = (e >= 0) ? (int) (p - dig) : (int) (p - dig) - k;
}

/* round the digit string of n so that only `cut' digits are kept (cut may be <= 0).  Returns
 * with len == 0 when everything is rounded away.  dig[cut] must be writable. */
static void roundto(n, cut)
struct num *n;
int cut;
{
	int up, i;
	char *d = n->dig;

	if (cut >= n->len) return;
	if (cut < 0) { n->len = 0; return; }
	if (cut == 0) {
		up = d[0] > '5';
		if (d[0] == '5') {
			for (i = 1; i < n->len; i++) if (d[i] != '0') { up = 1; break; }
			/* exactly one half: round to even, the digit before is an implicit 0 */
		}
		if (up) { d[0] = '1'; n->len = 1; n->dp++; } else n->len = 0;
		return;
	}
	up = d[cut] > '5';
	if (d[cut] == '5') {
		for (i = cut + 1; i < n->len; i++) if (d[i] != '0') { up = 1; break; }
		if (!up) up = (d[cut - 1] & 1);		/* tie: to even */
	}
	n->len = cut;
	if (up) {
		for (i = cut - 1; i >= 0; i--) {
			if (d[i] == '9') d[i] = '0';
			else { d[i]++; break; }
		}
		if (i < 0) {			/* 99..9 -> 100..0: the kept digits are all '0' now */
			d[0] = '1';		/* (no d[-1]: gcc -mshort turns that into an index of +65535) */
			d[cut] = '0';
			n->len = cut + 1;
			n->dp++;
		}
	}
}

#ifdef FPFMT_TEST
#define OUT(c) putc((c), iop)
#else
#define OUT(c) putc((c), iop)
#endif

static void pad(iop, c, n)
FILE *iop;
int c, n;
{
	while (n-- > 0) OUT(c);
}

int _fpfmt(iop, x, conv, width, prec, flags)
FILE *iop;
double x;
int conv, width, prec, flags;
{
	union dbl u;
	char buf[NDIG + 2];
	struct num n;
	int neg, expo, upper, style, ints, fracs, i, total, special = 0;
	int exp10 = 0, ex;
	u32 mh, ml, ef;
	char sign = 0;
	const char *sp = 0;

	u.d = x;
	neg = (HI(u) >> 31) != 0;
	ef = (HI(u) >> 20) & 0x7FF;
	upper = (conv == 'E' || conv == 'G' || conv == 'F');
	if (conv == 'F' || conv == 'E' || conv == 'G') conv += 'a' - 'A';
	if (neg) sign = '-'; else if (flags & FL_PLUS) sign = '+'; else if (flags & FL_SPACE) sign = ' ';
	if (prec < 0) prec = 6;
	if (prec > MAXPREC) prec = MAXPREC;

	if (ef == 0x7FF) {			/* inf, nan */
		special = 1;
		if ((HI(u) & 0xFFFFFUL) | LO(u)) sp = upper ? "NAN" : "nan";
		else sp = upper ? "INF" : "inf";
		total = 3 + (sign != 0);
		if (!(flags & FL_MINUS)) pad(iop, ' ', width - total);
		if (sign) OUT(sign);
		while (*sp) OUT(*sp++);
		if (flags & FL_MINUS) pad(iop, ' ', width - total);
		return(width > total ? width : total);
	}

	mh = HI(u) & 0xFFFFFUL;
	ml = LO(u);
	if (ef == 0) ex = -1074;		/* zero and denormals */
	else { mh |= 0x100000UL; ex = (int) ef - 1075; }
	n.dig = buf + 1;
	if ((mh | ml) == 0) { n.dig[0] = '0'; n.len = 0; n.dp = 1; }
	else expand(mh, ml, ex, n.dig, &n.len, &n.dp);

	/* choose the style and round */
	style = conv;
	if (conv == 'f') {
		roundto(&n, n.dp + prec);
		fracs = prec;
	} else if (conv == 'e') {
		if (n.len) { roundto(&n, prec + 1); exp10 = n.dp - 1; }
		fracs = prec;
	} else {				/* g */
		int p = prec == 0 ? 1 : prec;
		if (n.len) {
			roundto(&n, p);
			exp10 = n.dp - 1;
		} else exp10 = 0;
		if (exp10 < -4 || exp10 >= p) { style = 'e'; fracs = p - 1; }
		else { style = 'f'; fracs = p - 1 - exp10; }
		if (!(flags & FL_ALT)) {	/* %g drops trailing zeros */
			int first = (style == 'e') ? 1 : n.dp + 0;	/* index of the first fraction digit */
			if (style == 'e') {
				while (fracs > 0 && fdig(&n, fracs) == '0') fracs--;
			} else {
				while (fracs > 0 && fdig(&n, n.dp + fracs - 1) == '0') fracs--;
			}
			(void) first;
		}
	}
	if (n.len == 0) n.dp = 1;

	/* layout */
	if (style == 'f') ints = n.dp > 0 ? n.dp : 1;
	else ints = 1;
	total = (sign != 0) + ints + ((fracs > 0 || (flags & FL_ALT)) ? 1 : 0) + fracs;
	if (style == 'e') {
		ex = exp10 < 0 ? -exp10 : exp10;
		total += 2 + (ex >= 100 ? 3 : 2);
	}
	if (!(flags & FL_MINUS) && !(flags & FL_ZERO)) pad(iop, ' ', width - total);
	if (sign) OUT(sign);
	if (!(flags & FL_MINUS) && (flags & FL_ZERO)) pad(iop, '0', width - total);
	if (style == 'f') {
		for (i = 0; i < ints; i++) OUT(n.dp > 0 ? fdig(&n, i) : '0');
		if (fracs > 0 || (flags & FL_ALT)) OUT('.');
		for (i = 0; i < fracs; i++) OUT(fdig(&n, n.dp + i));
	} else {
		OUT(n.len ? fdig(&n, 0) : '0');
		if (fracs > 0 || (flags & FL_ALT)) OUT('.');
		for (i = 1; i <= fracs; i++) OUT(n.len ? fdig(&n, i) : '0');
		OUT(upper ? 'E' : 'e');
		OUT(exp10 < 0 ? '-' : '+');
		if (ex >= 100) OUT('0' + ex / 100);
		OUT('0' + (ex / 10) % 10);
		OUT('0' + ex % 10);
	}
	if (flags & FL_MINUS) pad(iop, ' ', width - total);
	(void) expo; (void) special;
	return(width > total ? width : total);
}

#ifdef FPFMT_TEST
/* host test: compare with the C library for many values and formats.  cc -O2 -DFPFMT_TEST fpfmt.c -lm */
#include <stdlib.h>
#include <string.h>
#include <math.h>
static uint64_t seed = 88172645463325252ULL;
static uint64_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return seed; }
int main(int argc, char **argv)
{
	long i, bad = 0, n = argc > 1 ? atol(argv[1]) : 200000;
	static const char convs[] = "efgEFG";
	static const char *fl[] = { "", "-", "+", " ", "#", "0", "-+", "+0", "#0", " 0", "-#" };
	for (i = 0; i < n; i++) {
		union { double d; uint64_t u; } v;
		char spec[32], want[2048], got[2048];
		int w = rnd() % 4 == 0 ? (int) (rnd() % 30) : 0, p = (int) (rnd() % 20), conv = convs[rnd() % 6];
		const char *f = fl[rnd() % 11];
		int flags = 0, k;
		FILE *m;
		switch (rnd() % 6) {
		case 0: v.u = rnd(); break;
		case 1: v.d = (double) (int64_t) (rnd() % 2000000) / 1000.0 - 1000; break;
		case 2: v.d = (double) (rnd() % 1000) / 8; break;
		case 3: v.d = ldexp((double) (rnd() % 100000), (int) (rnd() % 80) - 40); break;
		case 4: v.d = (double) (int64_t) (rnd() % 1000000000) * 1e-5; break;
		default: v.d = (double) (rnd() % 5) * pow(10, (int) (rnd() % 40) - 20); break;
		}
		if (rnd() % 50 == 0) v.u = (rnd() % 2 ? 0x7FF0000000000000ULL : 0xFFF0000000000000ULL);
		if (rnd() % 50 == 0) v.d = 0.0 * (rnd() % 2 ? -1 : 1);
		if (strchr(f, '-')) flags |= FL_MINUS;
		if (strchr(f, '+')) flags |= FL_PLUS;
		if (strchr(f, ' ')) flags |= FL_SPACE;
		if (strchr(f, '#')) flags |= FL_ALT;
		if (strchr(f, '0')) flags |= FL_ZERO;
		snprintf(spec, sizeof spec, "%%%s%d.%d%c", f, w, p, conv);
		snprintf(want, sizeof want, spec, v.d);
		m = fmemopen(got, sizeof got, "w");
		_fpfmt(m, v.d, conv, w, p, flags);
		k = (int) ftell(m); fclose(m);
		got[k] = 0;
		if (strcmp(want, got) != 0) {
			if (++bad < 15) printf("BAD %s %a: want [%s] got [%s]\n", spec, v.d, want, got);
		}
	}
	printf("%ld tests, %ld bad\n", n, bad);
	return bad != 0;
}
#endif
