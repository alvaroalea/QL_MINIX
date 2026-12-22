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

#define ROPFUNC(name, EXPR)						\
static void name(j)							\
register struct job *j;							\
{									\
  register unsigned char *dp, *sp;					\
  register int k, d, s, m, v, nd = j->nd, ds = j->dstep;		\
  int ss = j->sstep, sb = j->sb, ns = j->ns, dual = j->dual;		\
  int rows = j->rows, last = nd - 1, step, k0;				\
  unsigned char *drow = j->dst, *srow = j->src;				\
  unsigned lm = j->lmask, rm = j->rmask;				\
									\
  if (j->rtl) { k0 = last; step = -1; } else { k0 = 0; step = 1; }	\
  while (rows-- > 0) {							\
    dp = drow; sp = srow;						\
    for (k = k0; k >= 0 && k <= last; k += step) {			\
	d = dp[(long) k * ds];						\
	SRCBYTE(sp, ss, k, sb, ns, s);					\
	v = (EXPR) & 0xFF;						\
	m = 0xFF;							\
	if (k == 0) m &= lm;						\
	if (k == last) m &= rm;						\
	if (m != 0xFF) v = (v & m) | (d & ~m);				\
	dp[(long) k * ds] = (unsigned char) v;				\
	if (dual) dp[(long) k * ds + 1] = (unsigned char) v;		\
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
  (*rops[op])(&j);
}
