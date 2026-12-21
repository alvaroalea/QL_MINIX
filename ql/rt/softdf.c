/* softdf.c - IEEE double soft-float helpers (+ - * /, compare, int conversions) for the plain 68000.
 * The libgcc shipped with m68k-linux-gnu is built for the 68020/68881 and cannot run on a QL (see lgcc.s),
 * and it has no 68000 soft-float either.  This is a small replacement: round-to-nearest-even,
 * denormals are flushed to zero, NaN/Inf are only handled in the obvious cases.
 * Written with 32-bit pieces only (no long long), so it needs nothing from libgcc but __mulsi3.
 * Test on a host with: cc -DSOFTDF_TEST -m32 softdf.c   (compares against the host's FPU). */
#ifdef SOFTDF_TEST
#include <stdint.h>
typedef uint32_t u32;
typedef int32_t s32;
#else
typedef unsigned long u32;
typedef long s32;
#endif

#ifdef C68FP
/* Entry points as c68 (Minix/QL) calls them: plain C functions, args pushed right to left,
 * caller pops, double returned in d0/d1.  Names are at most 8 characters (a.out symbol length). */
#define __adddf3 _dfadd
#define __subdf3 _dfsub
#define __muldf3 _dfmul
#define __divdf3 _dfdiv
#define __negdf2 _dfneg
#define __floatsidf _dfltodf
#define __floatunsidf _dfutodf
#define __fixdfsi _dftol
#define __fixunsdfsi _dftoul
#define __extendsfdf2 _sftodf
#define __truncdfsf2 _dftosf
#define __addsf3 _sfadd
#define __subsf3 _sfsub
#define __mulsf3 _sfmul
#define __divsf3 _sfdiv
#define __negsf2 _sfneg
#define __floatsisf _sfltosf
#define __floatunsisf _sfutosf
#define __fixsfsi _sftol
#define __fixunssfsi _sftoul
#endif

typedef struct { u32 h, l; } P;		/* 64-bit unsigned value: h = bits 63..32, l = bits 31..0 */
typedef union { double d; struct { u32 hi, lo; } w; } D;	/* big endian on the 68000 */
#ifdef SOFTDF_TEST
#define HI(x) (x).w.lo	/* little-endian host: swap */
#define LO(x) (x).w.hi
#else
#define HI(x) (x).w.hi
#define LO(x) (x).w.lo
#endif

static P pmk(u32 h, u32 l) { P r; r.h = h; r.l = l; return r; }
static P pshl(P a, int n)
{
	if (n <= 0) return a;
	if (n >= 32) { a.h = a.l << (n - 32); a.l = 0; }
	else { a.h = (a.h << n) | (a.l >> (32 - n)); a.l <<= n; }
	return a;
}
static P pshr(P a, int n)
{
	if (n <= 0) return a;
	if (n >= 32) { a.l = a.h >> (n - 32); a.h = 0; }
	else { a.l = (a.l >> n) | (a.h << (32 - n)); a.h >>= n; }
	return a;
}
/* shift right keeping a sticky bit (bit 0 set if any 1 was shifted out) */
static P pshrs(P a, int n)
{
	P lost;
	if (n <= 0) return a;
	if (n >= 64) return pmk(0, (a.h | a.l) != 0);
	lost = pshl(a, 64 - n);
	a = pshr(a, n);
	if (lost.h | lost.l) a.l |= 1;
	return a;
}
static P padd(P a, P b) { P r; r.l = a.l + b.l; r.h = a.h + b.h + (r.l < a.l); return r; }
static P psub(P a, P b) { P r; r.l = a.l - b.l; r.h = a.h - b.h - (a.l < b.l); return r; }
static int pcmp(P a, P b)
{
	if (a.h != b.h) return a.h < b.h ? -1 : 1;
	if (a.l != b.l) return a.l < b.l ? -1 : 1;
	return 0;
}
static int pzero(P a) { return (a.h | a.l) == 0; }

#define NANHI 0x7ff80000UL

static void unpack(D x, int *s, int *e, P *m)
{
	*s = (int) (HI(x) >> 31);
	*e = (int) ((HI(x) >> 20) & 0x7ff);
	m->h = HI(x) & 0xfffffUL;
	m->l = LO(x);
	if (*e) m->h |= 0x100000UL; else *e = 0;
}
static D mkd(int s, int e, P m)	/* m has the implicit bit (bit 52) set, or is ignored when e == 0 */
{
	D r;
	HI(r) = ((u32) s << 31) | ((u32) e << 20) | (m.h & 0xfffffUL);
	LO(r) = m.l;
	return r;
}
static D mkzero(int s) { D r; HI(r) = (u32) s << 31; LO(r) = 0; return r; }
static D mkinf(int s) { D r; HI(r) = ((u32) s << 31) | 0x7ff00000UL; LO(r) = 0; return r; }
static D mknan(void) { D r; HI(r) = NANHI; LO(r) = 0; return r; }
static int isnan_(D x) { return ((HI(x) >> 20) & 0x7ff) == 0x7ff && ((HI(x) & 0xfffffUL) | LO(x)); }
static int isinf_(D x) { return ((HI(x) >> 20) & 0x7ff) == 0x7ff && !((HI(x) & 0xfffffUL) | LO(x)); }
static int iszero_(D x) { return ((HI(x) >> 20) & 0x7ff) == 0; }	/* denormals count as zero */

/* m = value * 8 with the leading bit at bit 55; e = biased exponent of the leading bit */
static D rpack(int s, int e, P m)
{
	u32 grs = m.l & 7;
	m = pshr(m, 3);
	if (grs > 4 || (grs == 4 && (m.l & 1))) {
		m = padd(m, pmk(0, 1));
		if (m.h & 0x200000UL) { m = pshr(m, 1); e++; }
	}
	if (e >= 2047) return mkinf(s);
	if (e <= 0) return mkzero(s);
	return mkd(s, e, m);
}

double __adddf3(double xa, double xb)
{
	D a, b, r;
	int sa, sb, ea, eb, d, e, s;
	P ma, mb, m;

	a.d = xa; b.d = xb;
	if (isnan_(a)) return a.d;
	if (isnan_(b)) return b.d;
	if (isinf_(a)) { if (isinf_(b) && (HI(a) ^ HI(b)) >> 31) return mknan().d; return a.d; }
	if (isinf_(b)) return b.d;
	unpack(a, &sa, &ea, &ma); unpack(b, &sb, &eb, &mb);
	if (ea == 0) { if (eb == 0) return mkzero(sa & sb).d; return b.d; }
	if (eb == 0) return a.d;
	if (ea < eb || (ea == eb && pcmp(ma, mb) < 0)) {
		int t; P tm;
		t = sa; sa = sb; sb = t; t = ea; ea = eb; eb = t; tm = ma; ma = mb; mb = tm;
	}
	ma = pshl(ma, 3); mb = pshl(mb, 3);
	d = ea - eb;
	if (d) mb = pshrs(mb, d);
	e = ea; s = sa;
	if (sa == sb) {
		m = padd(ma, mb);
		if (m.h & 0x1000000UL) { m = pshrs(m, 1); e++; }
	} else {
		m = psub(ma, mb);
		if (pzero(m)) return mkzero(0).d;
		while (!(m.h & 0x800000UL)) { m = pshl(m, 1); e--; }
	}
	return rpack(s, e, m).d;
}

double __subdf3(double a, double b)
{
	D y;
	y.d = b;
	HI(y) ^= 0x80000000UL;
	return __adddf3(a, y.d);
}

double __negdf2(double a) { D y; y.d = a; HI(y) ^= 0x80000000UL; return y.d; }

double __muldf3(double xa, double xb)
{
	D a, b;
	int sa, sb, ea, eb, s, e, i, j, k, top;
	P ma, mb, m;
	u32 x[4], y[4], r[8], carry, cur, w0, w1, w2, w3, lost;

	a.d = xa; b.d = xb;
	if (isnan_(a)) return a.d;
	if (isnan_(b)) return b.d;
	s = (int) ((HI(a) ^ HI(b)) >> 31);
	if (isinf_(a) || isinf_(b)) {
		if (iszero_(a) || iszero_(b)) return mknan().d;
		return mkinf(s).d;
	}
	if (iszero_(a) || iszero_(b)) return mkzero(s).d;
	unpack(a, &sa, &ea, &ma); unpack(b, &sb, &eb, &mb);
	x[0] = ma.l & 0xffffUL; x[1] = ma.l >> 16; x[2] = ma.h & 0xffffUL; x[3] = ma.h >> 16;
	y[0] = mb.l & 0xffffUL; y[1] = mb.l >> 16; y[2] = mb.h & 0xffffUL; y[3] = mb.h >> 16;
	for (i = 0; i < 8; i++) r[i] = 0;
	for (i = 0; i < 4; i++) {
		carry = 0;
		for (j = 0; j < 4; j++) {
			cur = r[i + j] + x[i] * y[j] + carry;
			r[i + j] = cur & 0xffffUL;
			carry = cur >> 16;
		}
		r[i + 4] = carry;
	}
	w0 = r[0] | (r[1] << 16); w1 = r[2] | (r[3] << 16); w2 = r[4] | (r[5] << 16); w3 = r[6] | (r[7] << 16);
	top = (w3 >> 9) & 1;		/* bit 105 set? */
	k = top ? 18 : 17;		/* shift right by 32 + k = 50 or 49 -> 56-bit value */
	lost = w0 | (w1 & ((1UL << k) - 1));
	m.l = (w1 >> k) | (w2 << (32 - k));
	m.h = (w2 >> k) | (w3 << (32 - k));
	if (lost) m.l |= 1;
	e = ea + eb - 1023 + top;
	return rpack(s, e, m).d;
}

double __divdf3(double xa, double xb)
{
	D a, b;
	int sa, sb, ea, eb, s, e, i;
	P ma, mb, q, r;

	a.d = xa; b.d = xb;
	if (isnan_(a)) return a.d;
	if (isnan_(b)) return b.d;
	s = (int) ((HI(a) ^ HI(b)) >> 31);
	if (isinf_(a)) { if (isinf_(b)) return mknan().d; return mkinf(s).d; }
	if (isinf_(b)) return mkzero(s).d;
	if (iszero_(b)) { if (iszero_(a)) return mknan().d; return mkinf(s).d; }
	if (iszero_(a)) return mkzero(s).d;
	unpack(a, &sa, &ea, &ma); unpack(b, &sb, &eb, &mb);
	e = ea - eb + 1023;
	if (pcmp(ma, mb) < 0) { ma = pshl(ma, 1); e--; }
	r = ma; q = pmk(0, 0);
	for (i = 0; i < 56; i++) {
		q = pshl(q, 1);
		if (pcmp(r, mb) >= 0) { r = psub(r, mb); q.l |= 1; }
		r = pshl(r, 1);
	}
	if (!pzero(r)) q.l |= 1;
	return rpack(s, e, q).d;
}

/* compare: -1, 0, 1, or 2 when unordered */
static int dcmp(double xa, double xb)
{
	D a, b;
	int sa, sb;
	a.d = xa; b.d = xb;
	if (isnan_(a) || isnan_(b)) return 2;
	if (iszero_(a) && iszero_(b)) return 0;
	sa = (int) (HI(a) >> 31); sb = (int) (HI(b) >> 31);
	if (sa != sb) return sa ? -1 : 1;
	if (HI(a) == HI(b) && LO(a) == LO(b)) return 0;
	if (HI(a) != HI(b)) return ((HI(a) < HI(b)) ^ sa) ? -1 : 1;
	return ((LO(a) < LO(b)) ^ sa) ? -1 : 1;
}
int __eqdf2(double a, double b) { return dcmp(a, b) != 0; }
int __nedf2(double a, double b) { return dcmp(a, b) != 0; }
int __ltdf2(double a, double b) { int c = dcmp(a, b); return c == 2 ? 1 : c; }
int __ledf2(double a, double b) { int c = dcmp(a, b); return c == 2 ? 1 : c; }
int __gtdf2(double a, double b) { int c = dcmp(a, b); return c == 2 ? -1 : c; }
int __gedf2(double a, double b) { int c = dcmp(a, b); return c == 2 ? -1 : c; }
#ifndef C68FP
int __unorddf2(double a, double b) { return dcmp(a, b) == 2; }
#endif

static D fromu(u32 u, int s)
{
	int n;
	P m;
	if (u == 0) return mkzero(0);
	for (n = 31; !((u >> n) & 1); n--) ;
	m = pshl(pmk(0, u), 52 - n);
	return mkd(s, 1023 + n, m);
}
double __floatsidf(s32 i)
{
	if (i < 0) return fromu(0UL - (u32) i, 1).d;
	return fromu((u32) i, 0).d;
}
double __floatunsidf(u32 u) { return fromu(u, 0).d; }

s32 __fixdfsi(double x)
{
	D a;
	int s, e;
	P m;
	u32 v;
	a.d = x;
	if (isnan_(a)) return 0;
	unpack(a, &s, &e, &m);
	e -= 1023;
	if (e < 0) return 0;
	if (e >= 31) return s ? (s32) 0x80000000UL : (s32) 0x7fffffffUL;
	v = pshr(m, 52 - e).l;
	return s ? -(s32) v : (s32) v;
}
u32 __fixunsdfsi(double x)
{
	D a;
	int s, e;
	P m;
	a.d = x;
	if (isnan_(a)) return 0;
	unpack(a, &s, &e, &m);
	e -= 1023;
	if (s || e < 0) return 0;
	if (e >= 32) return 0xffffffffUL;
	return pshr(m, 52 - e).l;
}

double __extendsfdf2(float f)
{
	union { float f; u32 w; } u;
	u32 w, frac;
	int s, e;
	P m;
	u.f = f; w = u.w;
	s = (int) (w >> 31); e = (int) ((w >> 23) & 0xff); frac = w & 0x7fffffUL;
	if (e == 0) return mkzero(s).d;
	if (e == 255) return (frac ? mknan() : mkinf(s)).d;
	m = pmk(frac >> 3, frac << 29);
	m.h |= 0x100000UL;
	return mkd(s, e - 127 + 1023, m).d;
}
float __truncdfsf2(double x)
{
	D a;
	union { float f; u32 w; } u;
	int s, e;
	P m;
	u32 mant, g;
	a.d = x;
	if (isnan_(a)) { u.w = 0x7fc00000UL; return u.f; }
	if (isinf_(a)) { u.w = ((HI(a) >> 31) << 31) | 0x7f800000UL; return u.f; }
	unpack(a, &s, &e, &m);
	if (e == 0) { u.w = (u32) s << 31; return u.f; }
	e = e - 1023 + 127;
	mant = pshr(m, 29).l;		/* 24 bits with the implicit one */
	g = m.l & 0x1fffffffUL;		/* the 29 dropped bits */
	if (g > 0x10000000UL || (g == 0x10000000UL && (mant & 1))) {
		mant++;
		if (mant & 0x1000000UL) { mant >>= 1; e++; }
	}
	if (e >= 255) u.w = ((u32) s << 31) | 0x7f800000UL;
	else if (e <= 0) u.w = (u32) s << 31;
	else u.w = ((u32) s << 31) | ((u32) e << 23) | (mant & 0x7fffffUL);
	return u.f;
}

/* single precision: do it in double and round once (exact for + - * / since 53 >= 2*24+2) */
#define X(a) __extendsfdf2(a)
float __addsf3(float a, float b) { return __truncdfsf2(__adddf3(X(a), X(b))); }
float __subsf3(float a, float b) { return __truncdfsf2(__subdf3(X(a), X(b))); }
float __mulsf3(float a, float b) { return __truncdfsf2(__muldf3(X(a), X(b))); }
float __divsf3(float a, float b) { return __truncdfsf2(__divdf3(X(a), X(b))); }
float __negsf2(float a) { union { float f; u32 w; } u; u.f = a; u.w ^= 0x80000000UL; return u.f; }
float __floatsisf(s32 i) { return __truncdfsf2(__floatsidf(i)); }
float __floatunsisf(u32 i) { return __truncdfsf2(__floatunsidf(i)); }
s32 __fixsfsi(float a) { return __fixdfsi(X(a)); }
u32 __fixunssfsi(float a) { return __fixunsdfsi(X(a)); }
#ifndef C68FP
int __eqsf2(float a, float b) { return __eqdf2(X(a), X(b)); }
int __nesf2(float a, float b) { return __nedf2(X(a), X(b)); }
int __ltsf2(float a, float b) { return __ltdf2(X(a), X(b)); }
int __lesf2(float a, float b) { return __ledf2(X(a), X(b)); }
int __gtsf2(float a, float b) { return __gtdf2(X(a), X(b)); }
int __gesf2(float a, float b) { return __gedf2(X(a), X(b)); }
int __unordsf2(float a, float b) { return __unorddf2(X(a), X(b)); }
#endif

#ifdef C68FP
/* (the double comparisons keep their gcc names: gcc compiled library code, math.c etc., calls them) */
/* c68 passes the operands of a comparison by reference; c68fp.s turns the result into condition codes.
 * Result: <0, 0, >0 for a<b, a==b, a>b (unordered counts as greater). */
long _dfcmp(double *a, double *b) { int c = dcmp(*a, *b); return c == 2 ? 1 : c; }
long _sfcmp(float *a, float *b) { double x = X(*a), y = X(*b); return _dfcmp(&x, &y); }
/* post increment / decrement: by reference, returns the old value */
double _dfinc(double *p) { double o = *p; *p = __adddf3(o, __floatsidf(1)); return o; }
double _dfdec(double *p) { double o = *p; *p = __subdf3(o, __floatsidf(1)); return o; }
float _sfinc(float *p) { float o = *p; *p = __addsf3(o, __floatsisf(1)); return o; }
float _sfdec(float *p) { float o = *p; *p = __subsf3(o, __floatsisf(1)); return o; }
/* op= : address first, then the value; result is the new value */
double _asdfadd(double *p, double v) { return *p = __adddf3(*p, v); }
double _asdfsub(double *p, double v) { return *p = __subdf3(*p, v); }
double _asdfmul(double *p, double v) { return *p = __muldf3(*p, v); }
double _asdfdiv(double *p, double v) { return *p = __divdf3(*p, v); }
float _assfadd(float *p, float v) { return *p = __addsf3(*p, v); }
float _assfsub(float *p, float v) { return *p = __subsf3(*p, v); }
float _assfmul(float *p, float v) { return *p = __mulsf3(*p, v); }
float _assfdiv(float *p, float v) { return *p = __divsf3(*p, v); }
#endif

#ifdef SOFTDF_TEST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static double rnd(void)
{
	D x;
	int e;
	HI(x) = ((u32) rand() << 16) ^ (u32) rand(); LO(x) = ((u32) rand() << 16) ^ (u32) rand();
	e = (rand() % 200) - 100;
	HI(x) = (HI(x) & 0x800fffffUL) | ((u32) (1023 + e) << 20);
	if (rand() % 8 == 0) LO(x) = 0;
	return x.d;
}
int main(void)
{
	int i, bad = 0;
	for (i = 0; i < 2000000; i++) {
		double a = rnd(), b = rnd(), r, h;
		int k = i % 4;
		if (i % 17 == 0) b = a;
		if (i % 19 == 0) b = -a;
		if (i % 23 == 0) b = a * (1 + 1e-14);
		r = k == 0 ? __adddf3(a, b) : k == 1 ? __subdf3(a, b) : k == 2 ? __muldf3(a, b) : __divdf3(a, b);
		h = k == 0 ? a + b : k == 1 ? a - b : k == 2 ? a * b : a / b;
		if (memcmp(&r, &h, 8) && !(r == 0 && h == 0) && !(isnan(r) && isnan(h))) {
			if (bad++ < 10) printf("op%d %a %a: got %a want %a\n", k, a, b, r, h);
		}
		if ((__ltdf2(a, b) < 0) != (a < b) || (__gtdf2(a, b) > 0) != (a > b) || (__ledf2(a, b) <= 0) != (a <= b) ||
		    (__gedf2(a, b) >= 0) != (a >= b) || (__eqdf2(a, b) == 0) != (a == b)) { if (bad++ < 10) printf("cmp %a %a\n", a, b); }
	}
	for (i = 0; i < 200000; i++) {
		s32 v = (s32) (((u32) rand() << 16) ^ (u32) rand()) >> (rand() % 32);
		double d = (double) v * (rand() % 2 ? 1.0 : 0.37);
		if (__floatsidf(v) != (double) v) { if (bad++ < 10) printf("floatsidf %d\n", (int) v); }
		if (fabs(d) < 2e9 && __fixdfsi(d) != (s32) d) { if (bad++ < 10) printf("fix %a\n", d); }
		if (d >= 0 && d < 4e9 && __fixunsdfsi(d) != (u32) d) { if (bad++ < 10) printf("fixu %a\n", d); }
		if (__floatunsidf((u32) v) != (double) (u32) v) { if (bad++ < 10) printf("floatuns\n"); }
		{ float f = (float) rnd(); if (__extendsfdf2(f) != (double) f) { if (bad++ < 10) printf("ext\n"); } }
		{ double q = rnd(); float f = __truncdfsf2(q), g = (float) q; if (memcmp(&f, &g, 4) && !(f == 0 && g == 0)) { if (bad++ < 10) printf("trunc %a %a %a\n", q, (double) f, (double) g); } }
	}
	for (i = 0; i < 500000; i++) {
		float a = (float) rnd(), b = (float) rnd(), r, h;
		int k = i % 4;
		r = k == 0 ? __addsf3(a, b) : k == 1 ? __subsf3(a, b) : k == 2 ? __mulsf3(a, b) : __divsf3(a, b);
		h = k == 0 ? a + b : k == 1 ? a - b : k == 2 ? a * b : a / b;
		if (memcmp(&r, &h, 4) && !(r == 0 && h == 0) && !(isinf(r) && isinf(h)) && fabs(h) > 1.2e-38) { if (bad++ < 10) printf("sf op%d %a %a got %a want %a\n", k, a, b, r, h); }
	}
	printf("%s (%d)\n", bad ? "FAIL" : "ok", bad);
	return bad != 0;
}
#endif
