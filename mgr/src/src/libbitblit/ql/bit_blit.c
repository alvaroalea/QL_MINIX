/*
 * bit_blit for the QL (see ql.h).  One byte of a row holds 8 pixels; a row of the
 * destination is produced byte by byte from the source bytes shifted so that they
 * line up with it.  Source and destination may be memory bitmaps or the screen
 * (the screen is read from one plane and written to the selected planes); memory
 * and screen differ only in the distance between bytes (1 or 2) and in the
 * "dual" flag that writes the byte to both planes.
 *
 * One function per raster operation is generated from the same body (ROPFUNC).
 */
#include <stdio.h>
#include <string.h>
#include "ql.h"

struct job {
  unsigned char *dst, *src;	/* first byte of the first row to do (see 'up') */
  long dstr, sstr;		/* bytes from a row to the next one to do (negative when going up) */
  int dstep, sstep;		/* bytes between the 8-pixel groups */
  int dual;			/* write dst[1] too (both planes of the screen) */
  int nd, ns;			/* bytes per row in dst, and of the source that matter */
  int sb;			/* (source bit offset) - (destination bit offset), -7..7 */
  int rows;
  int rtl;			/* go from the last byte of a row to the first one */
  unsigned char lmask, rmask;	/* pixels of the first / last byte that are written */
};

static unsigned char ones[1] = { 0xFF };

/* the next 8 source pixels that line up with destination byte k of a row */
#define SRCBYTE(sp, ss, k, sb, ns, out)					\
  { register int a_, b_;						\
    if ((sb) >= 0) {							\
	a_ = (k) < (ns) ? sp[(long) (k) * (ss)] : 0;			\
	b_ = (k) + 1 < (ns) ? sp[(long) ((k) + 1) * (ss)] : 0;		\
	(out) = (sb) ? (((a_ << (sb)) | (b_ >> (8 - (sb)))) & 0xFF) : a_;	\
    } else {								\
	a_ = (k) >= 1 && (k) - 1 < (ns) ? sp[(long) ((k) - 1) * (ss)] : 0;	\
	b_ = (k) < (ns) ? sp[(long) (k) * (ss)] : 0;			\
	(out) = ((a_ << (8 + (sb))) | (b_ >> -(sb))) & 0xFF;		\
    } }

/* The rows are done in chunks of CH destination bytes: the source bytes that line up
 * with them are first fetched into a small buffer (or read in place when no shifting or
 * stepping is needed), then the operation runs over the chunk.  Only the first and the
 * last byte of a row need a mask. */
#define CH 64

static void fetch(sp, ss, ns, sb, k0, len, buf)
unsigned char *sp;
int ss, ns, sb, k0, len;
unsigned char *buf;
{
  unsigned char tmp[CH + 2];	/* source bytes k0-1 .. k0+len, zero outside the row */
  register unsigned char *p, *t = tmp;
  register int i, lo = k0 - 1, hi = k0 + len;	/* source indexes wanted */
  register int a_, b_;

  if (sb == 0) lo = k0, hi = k0 + len - 1;
  else if (sb > 0) lo = k0, hi = k0 + len;	/* uses k and k+1 */
  else lo = k0 - 1, hi = k0 + len - 1;		/* uses k-1 and k */
  /* gather: walk the row with a pointer (no multiplications) */
  p = sp + (long) (lo < 0 ? 0 : lo) * ss;
  for (i = lo; i <= hi; i++) {
	if (i >= 0 && i < ns) { *t++ = *p; p += ss; }
	else *t++ = 0;
  }
  t = tmp;
  if (sb == 0) {
	for (i = 0; i < len; i++) *buf++ = *t++;
  } else if (sb > 0) {		/* t[i] = source k0+i, t[i+1] = source k0+i+1 */
	for (i = 0; i < len; i++, t++) *buf++ = (unsigned char) (((t[0] << sb) | (t[1] >> (8 - sb))) & 0xFF);
  } else {			/* t[i] = source k0+i-1, t[i+1] = source k0+i */
	for (i = 0; i < len; i++, t++) *buf++ = (unsigned char) (((t[0] << (8 + sb)) | (t[1] >> -sb)) & 0xFF);
  }
}

#define ROPFUNC(name, EXPR)						\
static void name(j)							\
register struct job *j;							\
{									\
  register unsigned char *dp, *p;					\
  register int i, d, s, v, ds = j->dstep;				\
  unsigned char buf[CH], *drow = j->dst, *srow = j->src;		\
  int nd = j->nd, ss = j->sstep, sb = j->sb, ns = j->ns, dual = j->dual;	\
  int rows = j->rows, k0, len, c, nchunks = (nd + CH - 1) / CH;		\
  int direct = (sb == 0 && ss == 1 && !j->rtl);				\
  unsigned lm = j->lmask, rm = j->rmask, m;				\
									\
  while (rows-- > 0) {							\
    for (c = 0; c < nchunks; c++) {					\
	k0 = (j->rtl ? nchunks - 1 - c : c) * CH;			\
	len = nd - k0 < CH ? nd - k0 : CH;				\
	if (direct && k0 + len <= ns) p = srow + k0;			\
	else { fetch(srow, ss, ns, sb, k0, len, buf); p = buf; }	\
	dp = drow + (long) k0 * ds;					\
	i = 0;								\
	if (k0 == 0) {		/* first byte of the row */		\
	    m = lm; if (nd == 1) m &= rm;				\
	    d = dp[0]; s = p[0];					\
	    v = (EXPR) & 0xFF;						\
	    if (m != 0xFF) v = (v & m) | (d & ~m);			\
	    dp[0] = (unsigned char) v;					\
	    if (dual) dp[1] = (unsigned char) v;			\
	    i = 1; dp += ds;						\
	}								\
	for (; i < len - (k0 + len == nd); i++, dp += ds) {		\
	    d = dp[0]; s = p[i];					\
	    v = (EXPR) & 0xFF;						\
	    dp[0] = (unsigned char) v;					\
	    if (dual) dp[1] = (unsigned char) v;			\
	}								\
	if (k0 + len == nd && i < len) {	/* last byte of the row */	\
	    d = dp[0]; s = p[i];					\
	    v = (EXPR) & 0xFF;						\
	    if (rm != 0xFF) v = (v & rm) | (d & ~rm);			\
	    dp[0] = (unsigned char) v;					\
	    if (dual) dp[1] = (unsigned char) v;			\
	}								\
    }									\
    drow += j->dstr; srow += j->sstr;					\
  }									\
}

/* d = destination, s = source */
ROPFUNC(rop0,  0)
ROPFUNC(rop1,  ~(d | s))
ROPFUNC(rop2,  d & ~s)
ROPFUNC(rop3,  ~s)
ROPFUNC(rop4,  ~d & s)
ROPFUNC(rop5,  ~d)
ROPFUNC(rop6,  d ^ s)
ROPFUNC(rop7,  ~(d & s))
ROPFUNC(rop8,  d & s)
ROPFUNC(rop9,  ~(d ^ s))
ROPFUNC(rop10, d)
ROPFUNC(rop11, d | ~s)
ROPFUNC(rop12, s)
ROPFUNC(rop13, ~d | s)
ROPFUNC(rop14, d | s)
ROPFUNC(rop15, 0xFF)

static void (*rops[16])() = {
  rop0, rop1, rop2, rop3, rop4, rop5, rop6, rop7,
  rop8, rop9, rop10, rop11, rop12, rop13, rop14, rop15
};

/* no source needed: the operation only depends on the destination */
static char nsrc[16] = {	/* fold no source cases (a missing source is all ones) */
  0, 0, 0, 0,
  0xf & ~DST, 0xf & ~DST, 0xf & ~DST, 0xf & ~DST,
  0xf & DST, 0xf & DST, 0xf & DST, 0xf & DST,
  0xf, 0xf, 0xf, 0xf
};


#ifdef QL_ASM
extern void ql_copyrows(), ql_fillrows(), ql_shiftrows();

/* Whole bytes of aligned rows without a shift: copy (SRC), clear and set go through the
 * 68000 row routines; the partly covered first and last byte of a row go through the
 * general code.  Returns 0 when the job is not of that kind. */
static int fastpath(j, op, src_map, dst_map)
register struct job *j;
int op;
BITMAP *src_map, *dst_map;
{
  int step = j->dstep, lo, hi;
  long n, rows = j->rows;
  unsigned char *d, *s = 0;
  struct job e;

  if (op != 0 && op != 0xF && op != 0xC) return 0;
  if (op == 0xC) {
	if (!src_map || j->sb || j->sstep != step) return 0;
	if (IS_SCREEN(dst_map) != IS_SCREEN(src_map)) return 0;
	if (IS_SCREEN(dst_map) &&
	    (!j->dual || !src_map->deviceinfo || ((struct qldev *) src_map->deviceinfo)->planes != 3))
		return 0;
  } else if (IS_SCREEN(dst_map) && !j->dual) return 0;

  lo = j->lmask != 0xFF;
  hi = j->nd > 1 && j->rmask != 0xFF;
  if ((lo || hi) && src_map && src_map->data == dst_map->data) {
	/* The first and last byte of each row are done before the middle: in the same bitmap
	 * that is only right when the source is in the same columns (a vertical move).  When
	 * the columns differ a byte written first may still be needed as source. */
	long diff = j->src - j->dst, stride = j->dstr < 0 ? -j->dstr : j->dstr;

	if (diff < 0) diff = -diff;
	if (stride == 0 || diff % stride) return 0;
  }
  if (lo) {			/* first byte of the row: general code, one column */
	e = *j; e.nd = e.ns = 1; e.rmask = e.lmask;
	(*rops[op])(&e);
  }
  if (hi) {
	e = *j; e.nd = e.ns = 1; e.lmask = e.rmask;
	e.dst += (long) (j->nd - 1) * step;
	if (op == 0xC) e.src += (long) (j->nd - 1) * step;
	(*rops[op])(&e);
  }
  n = (long) (j->nd - lo - hi) * step;
  if (n <= 0) return 1;
  d = j->dst + (long) lo * step;
  if (op == 0xC) s = j->src + (long) lo * step;
  if (op == 0xC) {
	if (!(((long) d | (long) s | n | j->dstr | j->sstr) & 1)) ql_copyrows(d, s, n, rows, j->dstr, j->sstr);
	else while (rows-- > 0) { memcpy(d, s, (unsigned) n); d += j->dstr; s += j->sstr; }
  } else {
	long pat = op ? -1L : 0L;
	if (!(((long) d | n | j->dstr) & 1)) ql_fillrows(d, pat, n, rows, j->dstr);
	else while (rows-- > 0) { memset(d, op ? 0xFF : 0, (unsigned) n); d += j->dstr; }
  }
  return 1;
}
#endif

#ifdef QL_ASM
/* The bulk of MGR's drawing is text: one character (at most 8 pixels wide) from a memory
 * bitmap (the font) onto the screen, with both planes written.  This does it without the
 * general set-up (a call of the general code costs about as much as drawing ten rows).
 * Returns 0 when the job is anything else, or is clipped. */
static int glyph(dst_map, xd, yd, w, h, op, src_map, xs, ys)
register BITMAP *dst_map, *src_map;
int xd, yd, w, h, op, xs, ys;
{
  register unsigned char *dp, *sp;
  register unsigned v, s, d, m, n;
  unsigned m0, m1, o0, o1, o2, o3, sx0, dx0;
  long dstr, sstr;
  int two;

  if (w < 1 || w > 8 || h < 1 || xd < 0 || yd < 0 || xs < 0 || ys < 0) return 0;
  if (xd + w > BIT_WIDE(dst_map) || yd + h > BIT_HIGH(dst_map)) return 0;
  if (xs + w > BIT_WIDE(src_map) || ys + h > BIT_HIGH(src_map)) return 0;
  if (!dst_map->deviceinfo || ((struct qldev *) dst_map->deviceinfo)->planes != 3) return 0;
  xd += dst_map->x0; yd += dst_map->y0;
  xs += src_map->x0; ys += src_map->y0;
  dstr = ((struct qldev *) dst_map->deviceinfo)->stride;
  sstr = bit_linesize(src_map->primary->wide, 1);
  dp = (unsigned char *) dst_map->data + (long) yd * dstr + (long) (xd >> 3) * 2;
  sp = (unsigned char *) src_map->data + (long) ys * sstr + (long) (xs >> 3);
  sx0 = xs & 7; dx0 = xd & 7;
  m = (0xFF00 << (8 - w)) & 0xFF00;		/* the w pixels, left justified in 16 bits */
  m >>= dx0;					/* where they land in the two destination bytes */
  m0 = m >> 8; m1 = m & 0xFF;
  two = m1 != 0;
  o0 = (op & 1) ? 0xFF : 0; o1 = (op & 2) ? 0xFF : 0;
  o2 = (op & 4) ? 0xFF : 0; o3 = (op & 8) ? 0xFF : 0;
  while (h-- > 0) {
	v = (unsigned) sp[0] << 8;
	if (sx0 + w > 8) v |= sp[1];
	v = (v << sx0) & 0xFF00;		/* source pixels, left justified */
	v >>= dx0;
	s = v >> 8; d = dp[0];
	n = ((o0 & ~s & ~d) | (o1 & ~s & d) | (o2 & s & ~d) | (o3 & s & d)) & 0xFF;
	n = (d & ~m0) | (n & m0);
	dp[0] = dp[1] = (unsigned char) n;
	if (two) {
		s = v & 0xFF; d = dp[2];
		n = ((o0 & ~s & ~d) | (o1 & ~s & d) | (o2 & s & ~d) | (o3 & s & d)) & 0xFF;
		n = (d & ~m1) | (n & m1);
		dp[2] = dp[3] = (unsigned char) n;
	}
	dp += dstr; sp += sstr;
  }
  return 1;
}
#endif

void bit_blit(dst_map, x_dst, y_dst, wide, high, op, src_map, x_src, y_src)
BITMAP *dst_map;
int x_dst, y_dst, wide, high, op;
BITMAP *src_map;
int x_src, y_src;
{
  struct job j;
  long xd, yd, xs = 0, ys = 0, w, h, t;
  int dx0, sx0, same, up;
  long dstr, sstr = 0;
  unsigned char *dbase;

  if (dst_map == (BITMAP *) 0) return;
#ifdef QL_ASM
  if (src_map && wide <= 8 && IS_SCREEN(dst_map) && !IS_SCREEN(src_map) &&
      glyph(dst_map, x_dst, y_dst, wide, high, op & 0xf, src_map, x_src, y_src)) return;
#endif
  if (!src_map)
	op = 0xf & nsrc[op & 0xf];	/* a NULL source is all ones */
  else if ((op & 0xf) == (0xf & DST) || (op & 0xf) == 0 || (op & 0xf) == 0xf || (op & 0xf) == (0xf & ~DST))
	src_map = BIT_NULL;		/* does not look at the source */
  op &= 0xf;
  if (op == (0xf & DST)) return;	/* nothing to do */

  /* clipping: work with the rectangle in the destination, mapped to the source */
  w = wide; h = high;
  xd = x_dst; yd = y_dst;
  if (w < 0) { xd += w; w = -w; }
  if (h < 0) { yd += h; h = -h; }
  if (src_map) { xs = x_src; ys = y_src; }
  if (xd < 0) { xs -= xd; w += xd; xd = 0; }
  if (yd < 0) { ys -= yd; h += yd; yd = 0; }
  if (src_map) {
	if (xs < 0) { xd -= xs; w += xs; xs = 0; }
	if (ys < 0) { yd -= ys; h += ys; ys = 0; }
	if ((t = xs + w - BIT_WIDE(src_map)) > 0) w -= t;
	if ((t = ys + h - BIT_HIGH(src_map)) > 0) h -= t;
  }
  if ((t = xd + w - BIT_WIDE(dst_map)) > 0) w -= t;
  if ((t = yd + h - BIT_HIGH(dst_map)) > 0) h -= t;
  if (w < 1 || h < 1) return;

  xd += dst_map->x0; yd += dst_map->y0;
  if (src_map) { xs += src_map->x0; ys += src_map->y0; }

  /* destination: bytes per row, first and last byte masks */
  j.dstep = ql_step(dst_map);
  dstr = ql_stride(dst_map);
  dbase = ql_addr(dst_map, (int) xd, (int) yd);
  j.dual = 0;
  if (IS_SCREEN(dst_map)) {
	int pl = dst_map->deviceinfo ? ((struct qldev *) dst_map->deviceinfo)->planes : 3;

	if (pl == 2) dbase++;		/* red plane only */
	else if (pl == 3) j.dual = 1;
  }
  dx0 = (int) (xd & 7);
  j.nd = (int) (((xd + w - 1) >> 3) - (xd >> 3) + 1);
  j.lmask = 0xFF >> dx0;
  j.rmask = 0xFF << (7 - (int) ((xd + w - 1) & 7));
  if (j.nd == 1) { j.lmask &= j.rmask; j.rmask = j.lmask; }
  j.rows = (int) h;

  /* source */
  if (src_map) {
	j.sstep = ql_step(src_map);
	sstr = ql_stride(src_map);
	j.src = ql_addr(src_map, (int) xs, (int) ys);
	if (IS_SCREEN(src_map) && src_map->deviceinfo &&
	    ((struct qldev *) src_map->deviceinfo)->planes == 2)
		j.src++;		/* the red plane is the one that is drawn */
	sx0 = (int) (xs & 7);
	j.ns = (int) (((xs + w - 1) >> 3) - (xs >> 3) + 1);
	j.sb = sx0 - dx0;
  } else {
	j.src = ones; j.sstep = 0; sstr = 0;
	j.ns = j.nd + 1;
	j.sb = 0;
  }

  /* direction: if source and destination are the same memory, do not overwrite
   * what is still to be read */
  same = src_map && src_map->data == dst_map->data;
  j.rtl = 0;
  up = 0;
  if (same) {
	if (yd > ys) up = 1;
	else if (yd == ys && xd > xs) j.rtl = 1;
  }
  if (up) {
	dbase += dstr * (h - 1);
	if (src_map) j.src += sstr * (h - 1);
	j.dstr = -dstr; j.sstr = -sstr;
  } else {
	j.dstr = dstr; j.sstr = sstr;
  }
  j.dst = dbase;
#ifdef QL_ASM
  if (op == 0xC && j.sb && j.dual && src_map && j.ns <= 72) {	/* shifted copy to the screen */
	ql_shiftrows(j.dst, j.src, (long) j.nd, (long) j.ns, (long) j.sb, (long) j.rows, j.dstr, j.sstr,
		     (long) j.sstep, (long) j.lmask, (long) j.rmask, (long) j.rtl);
	return;
  }
  if (!j.rtl && fastpath(&j, op, src_map, dst_map)) return;
#endif
  (*rops[op])(&j);
}
