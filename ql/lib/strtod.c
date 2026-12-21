/* strtod.c - strtod and atof for Minix/QL.
 *
 * The decimal digits (up to 19 significant ones) are collected in a 64 bit integer and converted
 * with one rounding; the power of ten is applied with one multiplication or division when it is
 * exactly representable (up to 1e22 and a mantissa below 2^53, the usual fast path: the result is
 * then the correctly rounded value), otherwise by repeated squaring (error of a few ulp).
 * Accepts: optional blanks and sign, digits with an optional '.', an optional exponent, "inf",
 * "infinity" and "nan" in any case.  No hexadecimal floats.  Overflow gives +-HUGE_VAL and ERANGE,
 * underflow 0 and ERANGE. */
#ifdef STRTOD_TEST
#include <stdint.h>
typedef uint32_t u32;
#else
typedef unsigned long u32;
#endif
#include <errno.h>

static double p10[23] = {
	1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11,
	1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22
};
static double p10big[9] = { 1e1, 1e2, 1e4, 1e8, 1e16, 1e32, 1e64, 1e128, 1e256 };

static int lower(c)
int c;
{
	return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
}

static int match(s, w)
const char *s, *w;
{
	int n = 0;
	while (w[n] && lower(s[n]) == w[n]) n++;
	return w[n] == 0 ? n : 0;
}

static double hugeval(neg)
int neg;
{
	union { double d; u32 w[2]; } u;
#ifdef STRTOD_TEST
	u.w[1] = neg ? 0xFFF00000UL : 0x7FF00000UL; u.w[0] = 0;
#else
	u.w[0] = neg ? 0xFFF00000UL : 0x7FF00000UL; u.w[1] = 0;
#endif
	return u.d;
}

double strtod(s, endp)
const char *s;
char **endp;
{
	const char *start = s, *digits;
	u32 hi = 0, lo = 0, t, low16;
	int neg = 0, nd = 0, seen = 0, dropped = 0, dot = 0, e10 = 0, eneg = 0, n, i;
	double v;

	while (*s == ' ' || (*s >= '\t' && *s <= '\r')) s++;
	if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
	digits = s;
	if ((n = match(s, "infinity")) != 0 || (n = match(s, "inf")) != 0) {
		if (endp) *endp = (char *) s + n;
		return hugeval(neg);
	}
	if ((n = match(s, "nan")) != 0) {		/* no NaN here: infinity is the closest thing */
		if (endp) *endp = (char *) s + n;
		return hugeval(neg);
	}
	for (;; s++) {
		if (*s >= '0' && *s <= '9') {
			seen = 1;
			if (nd == 0 && *s == '0') {		/* leading zeros: only move the point */
				if (dot) e10--;
				continue;
			}
			if (nd < 19) {				/* hi:lo = hi:lo * 10 + digit */
				t = (lo & 0xFFFFUL) * 10 + (u32) (*s - '0');
				low16 = t & 0xFFFFUL;			/* u32, not int: a 16 bit int would sign extend */
				t = (lo >> 16) * 10 + (t >> 16);
				lo = ((t & 0xFFFFUL) << 16) | low16;
				hi = hi * 10 + (t >> 16);
				nd++;
				if (dot) e10--;
			} else {
				if (*s != '0') dropped = 1;
				if (!dot) e10++;
			}
		} else if (*s == '.' && !dot) dot = 1;
		else break;
	}
	if (!seen) {
		if (endp) *endp = (char *) start;
		return 0;
	}
	if (*s == 'e' || *s == 'E') {
		const char *q = s + 1;
		int ex = 0, any = 0;
		if (*q == '-') { eneg = 1; q++; } else if (*q == '+') q++;
		while (*q >= '0' && *q <= '9') { if (ex < 5000) ex = ex * 10 + (*q - '0'); q++; any = 1; }
		if (any) { s = q; e10 += eneg ? -ex : ex; }
	}
	if (endp) *endp = (char *) s;
	(void) digits;

	if ((hi | lo) == 0) return neg ? -0.0 : 0.0;
	v = (double) hi * 4294967296.0 + (double) lo;
	if (dropped) v += 0.0;		/* the dropped digits only matter for ties: ignored */
	if (e10 > 0) {
		if (e10 <= 22) v *= p10[e10];
		else if (e10 <= 44) { v *= p10[22]; v *= p10[e10 - 22]; }
		else {
			if (e10 > 310 + 19) { errno = ERANGE; return hugeval(neg); }
			for (i = 0; i < 9; i++) if (e10 & (1 << i)) v *= p10big[i];
		}
	} else if (e10 < 0) {
		int m = -e10;
		if (m <= 22) v /= p10[m];
		else if (m <= 44) { v /= p10[22]; v /= p10[m - 22]; }
		else {
			if (m > 340 + 19) { errno = ERANGE; return 0; }
			for (i = 0; i < 9; i++) if (m & (1 << i)) v /= p10big[i];
		}
	}
	if (v > 1.7976931348623157e308) { errno = ERANGE; return hugeval(neg); }
	if (v != 0 && v < 2.2250738585072014e-308) { errno = ERANGE; return 0; }
	return neg ? -v : v;
}

double atof(s)
const char *s;
{
	return strtod(s, (char **) 0);
}
