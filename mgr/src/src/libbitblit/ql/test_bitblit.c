/*
 * Test of the QL libbitblit against a model that works pixel by pixel.
 * Builds on the host (gcc, any int size) and for Minix/QL (-mshort):
 *   test_bitblit [iterations [seed [cursor]]]     (cursor: only the pointer test)
 * Checks bit_blit (every operation, clipping, sub-bitmaps, overlapping source and
 * destination, memory/screen combinations and the three plane selections), bit_point,
 * bit_on, bit_line, bit_bytescroll and that nothing outside the bitmaps is touched.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ql.h"

#define NPRIM 3
#define CANARY 16

static unsigned long rnd_state = 12345;
static int rnd(n)
int n;
{
  rnd_state = rnd_state * 1103515245UL + 12345UL;
  return (int) ((rnd_state >> 16) % (unsigned long) n);
}

/* a primary bitmap with its guard bytes, and the model of its pixels */
struct prim {
  BITMAP bm;
  unsigned char *raw;		/* start of the allocation (guard bytes first) */
  long size;			/* bytes of the bitmap data */
  int w, h;
  unsigned char *model;		/* w*h pixels, 0/1 */
  unsigned char *saved;		/* copy of the raw data before an operation */
};
static struct prim prims[NPRIM];
/* static storage: the Minix heap is small and its malloc is fragile */
static unsigned char rawpool[NPRIM][2048] __attribute__((aligned(4))), modelpool[NPRIM][3500], savedpool[NPRIM][2048];
static unsigned char tmppool[90 * 70 + 1];
static struct qldev dev;
static long fails;
static int planes;
static int check_other = 1;	/* bit_bytescroll moves both planes: the unused one is not left alone */

static long mstride(p)
struct prim *p;
{
  return p->bm.type == _SCREEN ? dev.stride : ((p->w + 15) & ~15) >> 3;
}

/* pixel as the model of the memory layout says */
static int rget(p, x, y)
struct prim *p;
int x, y;
{
  unsigned char *d = (unsigned char *) p->bm.data + (long) y * mstride(p);

  if (p->bm.type == _SCREEN) {
	d += (long) (x >> 3) * 2 + (planes == 2 ? 1 : 0);
	return (*d >> (7 - (x & 7))) & 1;
  }
  d += x >> 3;
  return (*d >> (7 - (x & 7))) & 1;
}

static void rput(p, x, y, v)
struct prim *p;
int x, y, v;
{
  unsigned char *d = (unsigned char *) p->bm.data + (long) y * mstride(p);
  unsigned char m = 0x80 >> (x & 7);
  int i, n, first;

  if (p->bm.type == _SCREEN) {
	d += (long) (x >> 3) * 2;
	first = planes == 2 ? 1 : 0;
	n = planes == 3 ? 2 : 1;
	for (i = 0; i < n; i++) {
		if (v) d[first + i] |= m; else d[first + i] &= ~m;
	}
	return;
  }
  d += x >> 3;
  if (v) *d |= m; else *d &= ~m;
}

static void fill(p)
struct prim *p;
{
  int x, y;

  /* random content; for the screen both planes get a random value too, so that
   * "the other plane is left alone" can be checked */
  for (y = 0; y < p->h; y++)
	for (x = 0; x < p->w; x++) rput(p, x, y, rnd(2));
  if (p->bm.type == _SCREEN) {
	long i;
	unsigned char *d = (unsigned char *) p->bm.data;

	for (y = 0; y < p->h; y++)
		for (x = 0; x < (p->w + 7) / 8; x++) {
			i = (long) y * dev.stride + (long) x * 2;
			if (planes == 1) d[i + 1] = (unsigned char) rnd(256);
			if (planes == 2) d[i] = (unsigned char) rnd(256);
		}
  }
}

static void snapshot(p)
struct prim *p;
{
  int x, y;

  memcpy(p->saved, p->bm.data, (size_t) p->size);
  for (y = 0; y < p->h; y++)
	for (x = 0; x < p->w; x++) p->model[(long) y * p->w + x] = (unsigned char) rget(p, x, y);
}

static void fail(what, p, x, y)
char *what;
struct prim *p;
int x, y;
{
  if (fails++ < 10) printf("FAIL %s prim %d pixel %d,%d (planes %d)\n", what, (int) (p - prims), x, y, planes);
}

/* compare the pixels with the model, and the guard bytes, and (screen) the unused plane */
static void verify(what)
char *what;
{
  int i, x, y;
  long k;
  unsigned char *g;

  for (i = 0; i < NPRIM; i++) {
	struct prim *p = &prims[i];

	for (y = 0; y < p->h; y++)
		for (x = 0; x < p->w; x++)
			if (rget(p, x, y) != p->model[(long) y * p->w + x]) { fail(what, p, x, y); goto next; }
	g = p->raw;
	for (k = 0; k < CANARY; k++)
		if (g[k] != 0xA5 || g[CANARY + p->size + k] != 0xA5) { fail("guard bytes", p, 0, 0); break; }
	if (p->bm.type == _SCREEN && planes != 3 && check_other) {	/* the plane that is not used is untouched */
		int off = planes == 1 ? 1 : 0;

		for (y = 0; y < p->h; y++)
			for (x = 0; x < (p->w + 7) / 8; x++) {
				k = (long) y * dev.stride + (long) x * 2 + off;
				if (((unsigned char *) p->bm.data)[k] != p->saved[k]) { fail("other plane", p, x * 8, y); goto next; }
			}
	}
	if (p->bm.type == _SCREEN && planes == 3) {	/* both planes written alike where something changed */
		for (y = 0; y < p->h; y++)
			for (x = 0; x < (p->w + 7) / 8; x++) {
				k = (long) y * dev.stride + (long) x * 2;
				if (((unsigned char *) p->bm.data)[k] != ((unsigned char *) p->bm.data)[k + 1] &&
				    (((unsigned char *) p->bm.data)[k] != p->saved[k] || ((unsigned char *) p->bm.data)[k + 1] != p->saved[k + 1])) {
					fail("planes differ", p, x * 8, y); goto next;
				}
			}
	}
next: ;
  }
}

static void mkprim(i, w, h, screen)
int i, w, h, screen;
{
  struct prim *p = &prims[i];
  long n;

  p->w = w; p->h = h;
  n = screen ? (long) (h - 1) * dev.stride + (long) ((w + 7) / 8) * 2 : (long) ((w + 15) & ~15) / 8 * h;
  if (screen) n = (long) h * dev.stride;
  p->size = n;
  if (n + 2 * CANARY > 2048 || (long) w * h > 3500) { printf("test bitmap too big\n"); exit(2); }
  p->raw = rawpool[i];
  p->saved = savedpool[i];
  p->model = modelpool[i];
  memset(p->raw, 0xA5, (size_t) (n + 2 * CANARY));
  memset(p->raw + CANARY, 0, (size_t) n);
  p->bm.data = (DATA *) (p->raw + CANARY);
  p->bm.primary = &p->bm;
  p->bm.x0 = p->bm.y0 = 0;
  p->bm.wide = w; p->bm.high = h;
  p->bm.depth = 1;
  p->bm.type = screen ? _SCREEN : _STATIC;
  p->bm.cache = 0; p->bm.color = 0; p->bm.id = 0;
  p->bm.deviceinfo = screen ? (void *) &dev : (void *) 0;
}

/* a random (sub-)bitmap; returns its primary through *pp */
static BITMAP *pick(pp)
struct prim **pp;
{
  struct prim *p = &prims[rnd(NPRIM)];
  BITMAP *b;
  int x, y, w, h;

  *pp = p;
  if (rnd(3) == 0) return &p->bm;
  x = rnd(p->w); y = rnd(p->h);
  w = 1 + rnd(p->w - x); h = 1 + rnd(p->h - y);
  b = bit_create(&p->bm, x, y, w, h);
  return b ? b : &p->bm;
}

static void release(b, p)
BITMAP *b;
struct prim *p;
{
  if (b != &p->bm) free(b);
}

static int needsrc(op)
int op;
{
  return QL_OPBIT(op, 0, 0) != QL_OPBIT(op, 1, 0) || QL_OPBIT(op, 0, 1) != QL_OPBIT(op, 1, 1);
}

/* the model of bit_blit */
static void ref_blit(dp, dm, dx, dy, w, h, op, sp, sm, sx, sy)
struct prim *dp, *sp;
BITMAP *dm, *sm;
int dx, dy, w, h, op, sx, sy;
{
  int x, y, ax, ay, bx, by, s, d;
  unsigned char *tmp;

  if (sm && !needsrc(op)) sm = 0;
  tmp = tmppool;
  /* read the source first: the result must be as if it had been copied */
  for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
		s = 1;
		if (sm) {
			ax = sx + x; ay = sy + y;
			if (ax < 0 || ay < 0 || ax >= sm->wide || ay >= sm->high) { tmp[(long) y * w + x] = 2; continue; }
			s = sp->model[(long) (ay + sm->y0) * sp->w + ax + sm->x0];
		}
		tmp[(long) y * w + x] = (unsigned char) s;
	}
  for (y = 0; y < h; y++)
	for (x = 0; x < w; x++) {
		s = tmp[(long) y * w + x];
		bx = dx + x; by = dy + y;
		if (s == 2 || bx < 0 || by < 0 || bx >= dm->wide || by >= dm->high) continue;
		bx += dm->x0; by += dm->y0;
		d = dp->model[(long) by * dp->w + bx];
		dp->model[(long) by * dp->w + bx] = (unsigned char) QL_OPBIT(op, s, d);
	}
}

static void test_blit(iter)
int iter;
{
  int it, i;

  for (it = 0; it < iter; it++) {
	struct prim *dp, *sp;
	BITMAP *dm, *sm;
	int dx, dy, w, h, sx, sy, op;

	for (i = 0; i < NPRIM; i++) { fill(&prims[i]); snapshot(&prims[i]); }
	dm = pick(&dp);
	if (rnd(5) == 0) { sm = dm; sp = dp; }	/* the same bitmap: overlapping */
	else if (rnd(8) == 0) sm = 0, sp = 0;
	else sm = pick(&sp);
	if (sm && sm != dm && sp == dp && rnd(2)) {	/* the same primary, different windows */
		release(sm, sp);
		sm = pick(&sp);
		if (sp != dp) { release(sm, sp); sm = dm; sp = dp; }
	}
	w = rnd(90); h = rnd(70);
	dx = rnd(dm->wide + 40) - 20; dy = rnd(dm->high + 40) - 20;
	sx = sm ? rnd(sm->wide + 40) - 20 : 0; sy = sm ? rnd(sm->high + 40) - 20 : 0;
	if (sm == dm && rnd(2)) { sx = dx + rnd(9) - 4; sy = dy + rnd(5) - 2; }	/* near: real overlap */
	if (rnd(3) == 0) {	/* small and inside both bitmaps: what drawing a character looks like */
		w = 1 + rnd(8); h = 1 + rnd(12);
		if (w > dm->wide) w = dm->wide;
		if (h > dm->high) h = dm->high;
		if (sm && w > sm->wide) w = sm->wide;
		if (sm && h > sm->high) h = sm->high;
		dx = rnd(dm->wide - w + 1); dy = rnd(dm->high - h + 1);
		if (sm) { sx = rnd(sm->wide - w + 1); sy = rnd(sm->high - h + 1); }
	}
	op = rnd(16);
	if (rnd(10) == 0) op |= 0x30;	/* the colour bits are ignored */

	{
		BITMAP *rsm = sm;
		int rop = op & 0xf;

		if (!sm) {	/* a missing source is all ones */
			static char nsrc[16] = { 0, 0, 0, 0, 5, 5, 5, 5, 10, 10, 10, 10, 15, 15, 15, 15 };
			rop = nsrc[rop];
		}
		ref_blit(dp, dm, dx, dy, w, h, rop, sp, rsm, sx, sy);
	}
	bit_blit(dm, dx, dy, w, h, op, sm, sx, sy);
	verify("bit_blit");
	if (sm && sm != dm) release(sm, sp);
	release(dm, dp);
	if (fails > 10) return;
  }
}

static void test_points(iter)
int iter;
{
  int it, i;

  for (it = 0; it < iter; it++) {
	struct prim *p;
	BITMAP *b;
	int x, y, op, r, d, want;

	for (i = 0; i < NPRIM; i++) { fill(&prims[i]); snapshot(&prims[i]); }
	b = pick(&p);
	x = rnd(b->wide + 6) - 3; y = rnd(b->high + 6) - 3;
	op = rnd(16);
	r = bit_point(b, x, y, op);
	if (x < 0 || y < 0 || x >= b->wide || y >= b->high) {
		if (r != -1) fail("bit_point outside", p, x, y);
	} else {
		int ax = x + b->x0, ay = y + b->y0;

		d = p->model[(long) ay * p->w + ax];
		want = QL_OPBIT(op, 1, d);
		p->model[(long) ay * p->w + ax] = (unsigned char) want;
		if (r != want) fail("bit_point result", p, x, y);
	}
	if (bit_on(b, x, y) != (x < 0 || y < 0 || x >= b->wide || y >= b->high ? 0 : p->model[(long) (y + b->y0) * p->w + x + b->x0]))
		fail("bit_on", p, x, y);
	verify("bit_point");
	release(b, p);
	if (fails > 10) return;
  }
}

/* the model of a line: Bresenham as in the original, on the model array.  Lines that
 * cross the edge of the bitmap are only checked not to disturb anything else. */
static void ref_line(p, b, x0, y0, x1, y1, op)
struct prim *p;
BITMAP *b;
int x0, y0, x1, y1, op;
{
  int dx, dy, sx, sy, err, e2, a = QL_OPBIT(op, 1, 0), c = QL_OPBIT(op, 1, 1), d, ax, ay;

  if (x1 < x0) { int t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
  dx = x1 - x0; dy = y1 - y0; sx = 1; sy = dy < 0 ? -1 : 1; if (dy < 0) dy = -dy;
  /* the classic error accumulation of bit_line (dx > dy: x major) */
  if (dx > dy) {
	int err2 = dx - 2 * dy, cnt;

	for (cnt = dx, err = err2; cnt >= 0; cnt--) {
		ax = x0 + b->x0; ay = y0 + b->y0;
		d = p->model[(long) ay * p->w + ax];
		p->model[(long) ay * p->w + ax] = (unsigned char) QL_OPBIT(op, 1, d);
		x0 += sx;
		if (err < 0) { y0 += sy; err += ((dx - dy) << 1); } else err += -(dy << 1);
	}
  } else {
	int err2 = dy - 2 * dx, cnt;

	for (cnt = dy, err = err2; cnt >= 0; cnt--) {
		ax = x0 + b->x0; ay = y0 + b->y0;
		d = p->model[(long) ay * p->w + ax];
		p->model[(long) ay * p->w + ax] = (unsigned char) QL_OPBIT(op, 1, d);
		y0 += sy;
		if (err < 0) { x0 += sx; err += ((dy - dx) << 1); } else err += -(dx << 1);
	}
  }
  (void) a; (void) c; (void) e2;
}

static void test_lines(iter)
int iter;
{
  int it, i, x, y;

  for (it = 0; it < iter; it++) {
	struct prim *p;
	BITMAP *b;
	int x0, y0, x1, y1, op, inside;

	for (i = 0; i < NPRIM; i++) { fill(&prims[i]); snapshot(&prims[i]); }
	b = pick(&p);
	inside = rnd(4) != 0;
	if (inside) {
		x0 = rnd(b->wide); y0 = rnd(b->high); x1 = rnd(b->wide); y1 = rnd(b->high);
	} else {
		x0 = rnd(b->wide + 40) - 20; y0 = rnd(b->high + 40) - 20;
		x1 = rnd(b->wide + 40) - 20; y1 = rnd(b->high + 40) - 20;
	}
	op = rnd(16);
	if (inside) ref_line(p, b, x0, y0, x1, y1, op);
	bit_line(b, x0, y0, x1, y1, op);
	if (inside) verify("bit_line");
	else {
		/* outside pixels of this bitmap and the other bitmaps must not change */
		for (i = 0; i < NPRIM; i++) {
			struct prim *q = &prims[i];

			for (y = 0; y < q->h; y++)
				for (x = 0; x < q->w; x++) {
					int in = q == p && x >= b->x0 && y >= b->y0 && x < b->x0 + b->wide && y < b->y0 + b->high;

					if (!in && rget(q, x, y) != q->model[(long) y * q->w + x]) { fail("line outside", q, x, y); goto done; }
				}
		}
	done:	;
		{ unsigned char *g; long k;
		  for (i = 0; i < NPRIM; i++) { g = prims[i].raw; for (k = 0; k < CANARY; k++) if (g[k] != 0xA5 || g[CANARY + prims[i].size + k] != 0xA5) fail("line guard", &prims[i], 0, 0); } }
	}
	release(b, p);
	if (fails > 10) return;
  }
}

/* byte aligned scroll of the screen (as scroll() does with MGR_ALIGN) */
static void test_scroll(iter)
int iter;
{
  int it, i, x, y;
  struct prim *p = &prims[2];	/* the screen */

  for (it = 0; it < iter; it++) {
	int bx, by, bw, bh, delta;

	for (i = 0; i < NPRIM; i++) { fill(&prims[i]); snapshot(&prims[i]); }
	bx = rnd(p->w / 8) * 8; by = rnd(p->h);
	bw = 8 * (1 + rnd(p->w / 8 - bx / 8)); bh = 1 + rnd(p->h - by);
	delta = 1 + rnd(bh);
	if (delta > bh) delta = bh;
	for (y = 0; y < bh - delta; y++)
		for (x = bx; x < bx + bw; x++)
			p->model[(long) (by + y) * p->w + x] = p->model[(long) (by + y + delta) * p->w + x];
	bit_bytescroll(&p->bm, bx, by, bw, bh, delta);
	check_other = 0;
	verify("bit_bytescroll");
	check_other = 1;
	if (fails > 10) return;
  }
}

/* the pointer: ql_mouse_on / ql_mouse_off against the general blits MGR used before
 * (OR the image, clear the mask) */
extern int ql_mouse_on(), ql_mouse_off();
static unsigned char iconpool[64];
static unsigned char cursorbuf[2048];

static void test_cursor(iter)
int iter;
{
  struct prim *p = &prims[2];
  BITMAP icon;
  int it, i, x, y, inside, r;

  icon.data = (DATA *) iconpool; icon.primary = &icon; icon.x0 = icon.y0 = 0;
  icon.wide = 16; icon.high = 32; icon.depth = 1; icon.type = _STATIC;
  icon.cache = 0; icon.color = 0; icon.id = 0; icon.deviceinfo = 0;
  for (it = 0; it < iter; it++) {
	fill(p); snapshot(p);
	for (i = 0; i < 64; i++) iconpool[i] = (unsigned char) (rnd(3) ? rnd(256) : 0);
	x = rnd(p->w + 20) - 10; y = rnd(p->h + 20) - 10;
	if (rnd(2)) { x = rnd(p->w - 15); y = rnd(p->h - 15); }
	inside = x >= 0 && y >= 0 && x + 16 <= p->w && y + 16 <= p->h;
	r = ql_mouse_on(&p->bm, x, y, &icon);
	if (planes != 3 || !inside) {
		if (r || memcmp(p->bm.data, p->saved, (size_t) p->size)) fail("cursor refused", p, x, y);
		continue;
	}
	if (!r) { fail("cursor not drawn", p, x, y); continue; }
	memcpy(cursorbuf, p->bm.data, (size_t) p->size);
	memcpy(p->bm.data, p->saved, (size_t) p->size);
	bit_blit(&p->bm, x, y, 16, 16, 0xE, &icon, 0, 0);
	bit_blit(&p->bm, x, y, 16, 16, 0x2, &icon, 0, 16);
	if (memcmp(p->bm.data, cursorbuf, (size_t) p->size)) fail("cursor drawing", p, x, y);
	memcpy(p->bm.data, cursorbuf, (size_t) p->size);
	if (ql_mouse_on(&p->bm, x, y, &icon)) fail("cursor drawn twice", p, x, y);
	if (!ql_mouse_off(&p->bm) || memcmp(p->bm.data, p->saved, (size_t) p->size)) fail("cursor restore", p, x, y);
	if (ql_mouse_off(&p->bm)) fail("cursor off twice", p, x, y);
	if (fails > 10) return;
  }
}

int main(argc, argv)
int argc;
char **argv;
{
  int iter = argc > 1 ? atoi(argv[1]) : 2000;
  int pl, n = 0;

  if (argc > 2) rnd_state = (unsigned long) atol(argv[2]);
  dev.stride = 44;	/* not the real 128: the stride is a parameter */
  for (pl = 1; pl <= 3; pl++) {
	int i;

	planes = dev.planes = pl;
	mkprim(0, 53, 31, 0);
	mkprim(1, 33, 37, 0);
	mkprim(2, 75, 41, 1);
	if (argc > 3) { test_cursor(iter); printf("planes %d: %ld failures so far\n", pl, fails); continue; }
	test_blit(iter);
	test_points(iter / 4);
	test_lines(iter / 2);
	test_scroll(iter / 8);
	test_cursor(iter / 4);
	n += iter + iter / 4 + iter / 2 + iter / 8;
	printf("planes %d: %ld failures so far\n", pl, fails);
  }
  printf("bit_size(512,256,1)=%d bit_size(33,3,1)=%d\n", bit_size(512, 256, 1), bit_size(33, 3, 1));
  printf("%s (%d checks)\n", fails ? "FAILED" : "PASS", n);
  return fails ? 1 : 0;
}
