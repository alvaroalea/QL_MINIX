/* The few <math.h> functions the Minix 1.5 libc lacks (it only has sin and cos).
 * Plain series, accuracy ~1e-12: enough for games.  Soft-float on the 68000, so keep them short. */
#include <math.h>

#define LN2 0.69314718055994531
#define PI  3.14159265358979324

double fabs(double x) { return x < 0 ? -x : x; }

double floor(double x)
{
	double r;
	if (x >= 1e9 || x <= -1e9) return x;		/* already integral at this magnitude (long range) */
	r = (double) (long) x;
	return r > x ? r - 1 : r;
}
double ceil(double x) { double f = floor(x); return f < x ? f + 1 : f; }

double ldexp(double x, int e)
{
	while (e > 0) { x *= 2; e--; }
	while (e < 0) { x *= 0.5; e++; }
	return x;
}
double frexp(double x, int *e)
{
	int n = 0;
	if (x == 0) { *e = 0; return 0; }
	while (fabs(x) >= 1) { x *= 0.5; n++; }
	while (fabs(x) < 0.5) { x *= 2; n--; }
	*e = n;
	return x;
}
double fmod(double x, double y)
{
	double q;
	if (y == 0) return 0;
	q = x / y;
	q = q < 0 ? ceil(q) : floor(q);
	return x - q * y;
}
double modf(double x, double *ip)
{
	double i = x < 0 ? ceil(x) : floor(x);
	*ip = i;
	return x - i;
}

double sqrt(double x)
{
	double g;
	int i, e;
	if (x <= 0) return 0;
	/* scale to [0.5,1) so that the start value is good, then Newton */
	g = frexp(x, &e);
	if (e & 1) { g *= 2; e--; }
	{
		double r = 0.5 + 0.5 * g;
		for (i = 0; i < 6; i++) r = 0.5 * (r + g / r);
		return ldexp(r, e / 2);
	}
}

double exp(double x)
{
	double r, t, s;
	int n, i;
	if (x > 700) return HUGE_VAL;
	if (x < -700) return 0;
	n = (int) (x / LN2 + (x < 0 ? -0.5 : 0.5));
	r = x - n * LN2;			/* |r| <= ln2/2 */
	s = t = 1;
	for (i = 1; i < 14; i++) { t *= r / i; s += t; }
	return ldexp(s, n);
}

double log(double x)
{
	double m, z, z2, s, t;
	int e, i;
	if (x <= 0) return -HUGE_VAL;
	m = frexp(x, &e);			/* x = m * 2^e, m in [0.5,1) */
	if (m < 0.70710678118654752) { m *= 2; e--; }
	z = (m - 1) / (m + 1);			/* log m = 2 atanh z */
	z2 = z * z;
	s = 0; t = z;
	for (i = 1; i < 30; i += 2) { s += t / i; t *= z2; }
	return 2 * s + e * LN2;
}
double log10(double x) { return log(x) / 2.30258509299404568; }

double pow(double x, double y)
{
	int neg = 0;
	if (y == 0) return 1;
	if (x == 0) return 0;
	if (x < 0) {
		if (y != floor(y)) return 0;
		neg = fmod(y, 2) != 0;
		x = -x;
	}
	x = exp(y * log(x));
	return neg ? -x : x;
}

double atan(double x)
{
	double s, t, z2;
	int i, inv = 0, neg = 0;
	if (x < 0) { neg = 1; x = -x; }
	if (x > 1) { inv = 1; x = 1 / x; }
	x = x / (1 + sqrt(1 + x * x));		/* atan x = 2 atan(x / (1 + sqrt(1+x^2))) twice: |x| <= 0.1989 */
	x = x / (1 + sqrt(1 + x * x));
	z2 = x * x; s = 0; t = x;
	for (i = 1; i < 16; i += 2) { s += t / i; t = -t * z2; }
	s *= 4;
	if (inv) s = PI / 2 - s;
	return neg ? -s : s;
}
double atan2(double y, double x)
{
	if (x == 0) return y > 0 ? PI / 2 : (y < 0 ? -PI / 2 : 0);
	if (x > 0) return atan(y / x);
	return y >= 0 ? atan(y / x) + PI : atan(y / x) - PI;
}
double tan(double x) { return sin(x) / cos(x); }
