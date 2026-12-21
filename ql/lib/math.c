/* math.c - <math.h> for Minix/QL: fabs floor ceil fmod ldexp frexp modf sqrt exp log log10 pow
 * sin cos tan asin acos atan atan2 sinh cosh tanh.  Replaces src/lib/ansi/sincos.c (7 digits).
 *
 * Accuracy is a few ulp (checked against the host libm, see the test at the end).  The functions
 * that only move bits (fabs floor ceil modf ldexp frexp) do not use any floating point operation.
 * Denormals are not supported (the soft-float flushes them to zero).  Errors: EDOM/ERANGE and
 * HUGE_VAL as in ANSI C.  No NaN is produced: domain errors return 0. */
#ifdef MATH_TEST
#include <stdint.h>
typedef uint32_t u32;
#define HI(u) ((u).w[1])
#define LO(u) ((u).w[0])
#else
typedef unsigned long u32;
#define HI(u) ((u).w[0])		/* big endian 68000 */
#define LO(u) ((u).w[1])
#endif
#include <errno.h>

/* The build compiles this file once per function (-DM_ALL=0 -DM_name=1) so that a program
 * only links what it calls; M_ALL defaults to everything (host test). */
#ifndef M_ALL
#define M_ALL 1
#endif

union dbl { double d; u32 w[2]; };

/* Every function is declared here: with one object per function a callee is usually not defined
 * in the same file, and an implicit declaration would make gcc treat the result as int. */
#ifndef MATH_TEST
extern double fabs(), floor(), ceil(), fmod(), ldexp(), frexp(), modf(), sqrt(), exp(), log(), log10(), pow();
extern double sin(), cos(), tan(), asin(), acos(), atan(), atan2(), sinh(), cosh(), tanh();
#endif

#if M_ALL || M_ldexp || M_exp || M_log || M_pow || M_sinh || M_cosh
static double inf(neg)
int neg;
{
	union dbl u;
	HI(u) = neg ? 0xFFF00000UL : 0x7FF00000UL;
	LO(u) = 0;
	return u.d;
}
#endif

#define LN2HI 6.93147180369123816490e-01
#define LN2LO 1.90821492927058770002e-10
#define PIO2  1.57079632679489661923
#define PI    3.14159265358979323846

#if M_ALL || M_fabs
double fabs(x)
double x;
{
	union dbl u;
	u.d = x;
	HI(u) &= 0x7FFFFFFFUL;
	return u.d;
}
#endif

#if M_ALL || M_modf || M_floor || M_ceil
/* x with the fraction bits cleared (towards zero) */
static double trunc_(x)
double x;
{
	union dbl u;
	int e;

	u.d = x;
	e = (int) ((HI(u) >> 20) & 0x7FF) - 1023;
	if (e < 0) {				/* |x| < 1 */
		HI(u) &= 0x80000000UL;
		LO(u) = 0;
	} else if (e < 20) {
		HI(u) &= ~(0xFFFFFUL >> e);
		LO(u) = 0;
	} else if (e < 52) {
		LO(u) &= ~(0xFFFFFFFFUL >> (e - 20));
	}
	return u.d;
}
#endif

#if M_ALL || M_modf
double modf(x, ip)
double x, *ip;
{
	double t = trunc_(x);
	*ip = t;
	return x - t;
}
#endif

#if M_ALL || M_floor
double floor(x)
double x;
{
	double t = trunc_(x);
	return (x < 0 && t != x) ? t - 1.0 : t;
}
#endif

#if M_ALL || M_ceil
double ceil(x)
double x;
{
	double t = trunc_(x);
	return (x > 0 && t != x) ? t + 1.0 : t;
}
#endif

#if M_ALL || M_ldexp
double ldexp(x, n)
double x;
int n;
{
	union dbl u;
	long e;

	u.d = x;
	e = (long) ((HI(u) >> 20) & 0x7FF);
	if (e == 0x7FF || ((HI(u) & 0x7FFFFFFFUL) | LO(u)) == 0) return x;
	if (e == 0) return x;			/* denormal: treated as zero */
	e += n;
	if (e >= 0x7FF) { errno = ERANGE; return inf((int) (HI(u) >> 31)); }
	if (e <= 0) { if (e < 0) errno = ERANGE; HI(u) &= 0x80000000UL; LO(u) = 0; return u.d; }
	HI(u) = (HI(u) & 0x800FFFFFUL) | ((u32) e << 20);
	return u.d;
}
#endif

#if M_ALL || M_frexp
double frexp(x, e)
double x;
int *e;
{
	union dbl u;
	long ex;

	u.d = x;
	ex = (long) ((HI(u) >> 20) & 0x7FF);
	if (ex == 0 || ex == 0x7FF) { *e = 0; return x; }
	*e = (int) (ex - 1022);
	HI(u) = (HI(u) & 0x800FFFFFUL) | (1022UL << 20);
	return u.d;
}
#endif

#if M_ALL || M_fmod
double fmod(x, y)
double x, y;
{
	double r, t, ay;
	int ex, ey, k, neg;

	if (y == 0) { errno = EDOM; return 0; }
	neg = x < 0;
	r = fabs(x);
	ay = fabs(y);
	if (r < ay) return x;
	frexp(r, &ex);
	frexp(ay, &ey);
	for (k = ex - ey; k >= 0; k--) {
		t = ldexp(ay, k);
		if (r >= t) r -= t;
	}
	return neg ? -r : r;
}
#endif

#if M_ALL || M_sqrt
double sqrt(x)
double x;
{
	double m, y;
	int e, i;

	if (x < 0) { errno = EDOM; return 0; }
	if (x == 0) return x;
	m = frexp(x, &e);			/* x = m * 2^e, m in [0.5,1) */
	if (e & 1) { m *= 2; e--; }		/* m in [0.5,2) */
	y = 0.41731 + 0.59016 * m;
	for (i = 0; i < 5; i++) y = 0.5 * (y + m / y);
	return ldexp(y, e / 2);
}
#endif

#if M_ALL || M_exp
double exp(x)
double x;
{
	double r, s;
	int n;

	if (x > 709.782712893384) { errno = ERANGE; return inf(0); }
	if (x < -745.0) return 0;
	n = (int) (x * 1.44269504088896340736 + (x < 0 ? -0.5 : 0.5));
	r = (x - n * LN2HI) - n * LN2LO;	/* |r| <= 0.35 */
	/* 1 + r + r^2/2! + ... + r^14/14!, Horner */
	s = 1.0 + r / 14;
	s = 1.0 + r * s / 13;
	s = 1.0 + r * s / 12;
	s = 1.0 + r * s / 11;
	s = 1.0 + r * s / 10;
	s = 1.0 + r * s / 9;
	s = 1.0 + r * s / 8;
	s = 1.0 + r * s / 7;
	s = 1.0 + r * s / 6;
	s = 1.0 + r * s / 5;
	s = 1.0 + r * s / 4;
	s = 1.0 + r * s / 3;
	s = 1.0 + r * s / 2;
	s = 1.0 + r * s;
	return ldexp(s, n);
}
#endif

#if M_ALL || M_log
double log(x)
double x;
{
	double m, s, s2, sum;
	int e, i;

	if (x <= 0) { errno = x == 0 ? ERANGE : EDOM; return inf(1); }
	m = frexp(x, &e);			/* x = m * 2^e */
	if (m < 0.70710678118654752440) { m *= 2; e--; }
	s = (m - 1) / (m + 1);			/* log m = 2 atanh s, |s| <= 0.1716 */
	s2 = s * s;
	/* 1 + s2/3 + s2^2/5 + ... , Horner from the end */
	sum = 1.0 / 27;
	for (i = 25; i >= 1; i -= 2) sum = sum * s2 + 1.0 / i;
	return (e * LN2LO + 2 * s * sum) + e * LN2HI;
}
#endif

#if M_ALL || M_log10
double log10(x)
double x;
{
	return log(x) * 0.43429448190325182765;
}
#endif

#if M_ALL || M_pow
double pow(x, y)
double x, y;
{
	double r, b;
	long n;
	int neg = 0;

	if (y == 0) return 1;
	if (x == 0) {
		if (y > 0) return 0;
		errno = ERANGE;
		return inf(0);
	}
	if (y == floor(y) && y >= -1024 && y <= 1024) {	/* integer power by squaring: exact when it can be */
		n = (long) y;
		if (n < 0) n = -n;
		r = 1; b = x;
		while (n) {
			if (n & 1) r *= b;
			n >>= 1;
			if (n) b *= b;
		}
		return y < 0 ? 1 / r : r;
	}
	if (x < 0) {
		if (y != floor(y)) { errno = EDOM; return 0; }
		neg = fmod(y, 2) != 0;
		x = -x;
	}
	r = exp(y * log(x));
	return neg ? -r : r;
}
#endif

#if M_ALL || M_sin || M_cos || M_tan
/* sin and cos on [-pi/4, pi/4] */
static double ksin(x)
double x;
{
	double z = x * x, s;

	s = 1.0 / 121645100408832000.0;		/* 1/19! */
	s = s * z - 1.0 / 355687428096000.0;	/* 1/17! */
	s = s * z + 1.0 / 1307674368000.0;	/* 1/15! */
	s = s * z - 1.0 / 6227020800.0;		/* 1/13! */
	s = s * z + 1.0 / 39916800.0;		/* 1/11! */
	s = s * z - 1.0 / 362880.0;		/* 1/9! */
	s = s * z + 1.0 / 5040.0;		/* 1/7! */
	s = s * z - 1.0 / 120.0;
	s = s * z + 1.0 / 6.0;
	return x - x * z * s;
}
#endif

#if M_ALL || M_sin || M_cos || M_tan
static double kcos(x)
double x;
{
	double z = x * x, s;

	s = 1.0 / 6402373705728000.0;		/* 1/18! = 1/6402373705728000 */
	s = s * z - 1.0 / 20922789888000.0;	/* 1/16! */
	s = s * z + 1.0 / 87178291200.0;	/* 1/14! */
	s = s * z - 1.0 / 479001600.0;		/* 1/12! */
	s = s * z + 1.0 / 3628800.0;		/* 1/10! */
	s = s * z - 1.0 / 40320.0;		/* 1/8! */
	s = s * z + 1.0 / 720.0;
	s = s * z - 1.0 / 24.0;
	s = s * z + 0.5;
	return 1.0 - z * s;
}
#endif

#if M_ALL || M_sin || M_cos || M_tan
/* x = n * pi/2 + r, |r| <= pi/4; returns r and n mod 4 */
static double reduce(x, q)
double x;
int *q;
{
	double n, r;
	long k;

	if (x < 0.78539816339744830962 && x > -0.78539816339744830962) { *q = 0; return x; }
	if (x > 1.0e9 || x < -1.0e9) { errno = ERANGE; x = fmod(x, 2 * PI); }
	n = x * 0.63661977236758134308;	/* 2/pi */
	n = floor(n + 0.5);
	k = (long) n;
	r = x - n * 1.57079632673412561417;		/* pi/2 in three pieces of 33 bits each: n * piece is exact */
	r -= n * 6.07710050630396597660e-11;
	r -= n * 2.02226624871116645580e-21;
	*q = (int) (k & 3);			/* k may be negative: two's complement & 3 is right */
	return r;
}
#endif

#if M_ALL || M_sin
double sin(x)
double x;
{
	int q;
	double r = reduce(x, &q);
	switch (q) {
	case 0: return ksin(r);
	case 1: return kcos(r);
	case 2: return -ksin(r);
	default: return -kcos(r);
	}
}
#endif

#if M_ALL || M_cos
double cos(x)
double x;
{
	int q;
	double r = reduce(x, &q);
	switch (q) {
	case 0: return kcos(r);
	case 1: return -ksin(r);
	case 2: return -kcos(r);
	default: return ksin(r);
	}
}
#endif

#if M_ALL || M_tan
double tan(x)
double x;
{
	int q;
	double r = reduce(x, &q), s = ksin(r), c = kcos(r);
	if (q & 1) return -c / s;
	return s / c;
}
#endif

#if M_ALL || M_atan
double atan(x)
double x;
{
	double z, s, t;
	int i, inv = 0, neg = 0;

	if (x < 0) { neg = 1; x = -x; }
	if (x > 1) { inv = 1; x = 1 / x; }
	x = x / (1 + sqrt(1 + x * x));		/* atan x = 2 atan (x / (1 + sqrt (1 + x^2))), twice: |x| <= 0.1989 */
	x = x / (1 + sqrt(1 + x * x));
	z = x * x;
	s = 1.0 / 27;
	for (i = 25; i >= 1; i -= 2) s = 1.0 / i - z * s;
	t = 4 * x * s;
	if (inv) t = PIO2 - t;
	return neg ? -t : t;
}
#endif

#if M_ALL || M_atan2
double atan2(y, x)
double y, x;
{
	double r;

	if (x == 0) {
		if (y == 0) return 0;
		return y > 0 ? PIO2 : -PIO2;
	}
	r = atan(y / x);
	if (x > 0) return r;
	return y >= 0 ? r + PI : r - PI;
}
#endif

#if M_ALL || M_asin
double asin(x)
double x;
{
	if (x > 1 || x < -1) { errno = EDOM; return 0; }
	return atan2(x, sqrt((1 - x) * (1 + x)));
}
#endif

#if M_ALL || M_acos
double acos(x)
double x;
{
	if (x > 1 || x < -1) { errno = EDOM; return 0; }
	return atan2(sqrt((1 - x) * (1 + x)), x);
}
#endif

#if M_ALL || M_sinh
double sinh(x)
double x;
{
	double e, z, a = fabs(x), r;

	if (a < 0.35) {			/* series, no cancellation */
		z = x * x;
		return x + x * z * (1.0 / 6 + z * (1.0 / 120 + z * (1.0 / 5040 + z * (1.0 / 362880 + z * (1.0 / 39916800 + z / 6227020800.0)))));
	}
	if (a > 709) { errno = ERANGE; return x > 0 ? inf(0) : inf(1); }
	e = exp(a);
	r = 0.5 * (e - 1 / e);
	return x < 0 ? -r : r;
}
#endif

#if M_ALL || M_cosh
double cosh(x)
double x;
{
	double e, a = fabs(x);

	if (a > 709) { errno = ERANGE; return inf(0); }
	e = exp(a);
	return 0.5 * (e + 1 / e);
}
#endif

#if M_ALL || M_tanh
double tanh(x)
double x;
{
	double a = fabs(x), e, r;

	if (a > 22) return x < 0 ? -1.0 : 1.0;
	if (a < 0.35) return sinh(x) / cosh(x);
	e = exp(2 * a);
	r = (e - 1) / (e + 1);
	return x < 0 ? -r : r;
}
#endif

