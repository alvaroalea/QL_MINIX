/*
 * Bresenham line (after Uhler's portable version), for memory bitmaps and the screen.
 * func is used with the source pixel set: set, clear, invert (or nothing).
 */
#include "screen.h"

#define TOP	001
#define BOTTOM	002
#define LEFT	004
#define RIGHT	010
#define CROSS(x,y) \
	  ((x) < 0 ? LEFT : (x) >= (dest->wide) ? RIGHT : 0) + \
	  ((y) < 0 ? TOP : (y) >= (dest->high) ? BOTTOM : 0)

void bit_line(dest, x0, y0, x1, y1, func)
register BITMAP *dest;
int x0, y0, x1, y1;
int func;
{
  register unsigned char *dst;
  register unsigned char bit;
  register int count, err, rincr, rdecr;
  long d_incr;
  int dx, dy, temp, a, b, dual = 0, pl = 0, xstep;

  /* clip (Cohen-Sutherland; products in long, int is 16 bits) */
  {
	register int cross0 = CROSS(x0, y0);
	register int cross1 = CROSS(x1, y1);

	while (cross0 || cross1) {
		int cross, x, y;

		if (cross0 & cross1) return;
		cross = cross0 != 0 ? cross0 : cross1;
		if (cross & (LEFT | RIGHT)) {
			int edge = (cross & LEFT) ? 0 : dest->wide - 1;

			y = y0 + (int) ((long) (y1 - y0) * (edge - x0) / (x1 - x0));
			x = edge;
		} else {
			int edge = (cross & TOP) ? 0 : dest->high - 1;

			x = x0 + (int) ((long) (x1 - x0) * (edge - y0) / (y1 - y0));
			y = edge;
		}
		if (cross == cross0) { x0 = x; y0 = y; cross0 = CROSS(x, y); }
		else { x1 = x; y1 = y; cross1 = CROSS(x, y); }
	}
  }

  x0 += dest->x0; y0 += dest->y0;
  x1 += dest->x0; y1 += dest->y0;

  /* always draw left to right */
  if (x1 < x0) {
	temp = x1, x1 = x0, x0 = temp;
	temp = y1, y1 = y0, y0 = temp;
  }
  dx = x1 - x0;
  dy = y1 - y0;

  d_incr = ql_stride(dest);
  xstep = ql_step(dest);
  dst = ql_addr(dest, x0, y0);
  bit = 0x80 >> (x0 & 7);
  if (IS_SCREEN(dest)) {
	int planes = dest->deviceinfo ? ((struct qldev *) dest->deviceinfo)->planes : 3;

	if (planes == 3) dual = 1;
	else if (planes == 2) pl = 1;
  }
  dst += pl;
  if (dy <= 0) d_incr = -d_incr, dy = -dy;

  a = QL_OPBIT(func, 1, 0);
  b = QL_OPBIT(func, 1, 1);
  if (a == 0 && b == 1) return;		/* leaves the pixels as they are */

#define XMOVE { bit >>= 1; if (bit == 0) { bit = 0x80; dst += xstep; } }
#define YMOVE dst += d_incr

#define STEP(dx,dy,xmove,ymove,op) {		\
    rincr = ((dx) - (dy)) << 1;			\
    rdecr = -((dy) << 1);			\
    err = (dx) + rdecr;				\
    for (count = (dx); count >= 0; count--) {	\
	op;					\
	xmove;					\
	if (err < 0) { ymove; err += rincr; }	\
	else err += rdecr;			\
    } }

#define PLOT(stmt1, stmt2)							\
  if (dx > dy) { STEP(dx, dy, XMOVE, YMOVE, if (dual) { stmt1; stmt2; } else stmt1) }	\
  else { STEP(dy, dx, YMOVE, XMOVE, if (dual) { stmt1; stmt2; } else stmt1) }

  if (a && b) {			/* set */
	PLOT(*dst |= bit, dst[1] |= bit)
  } else if (!a && !b) {	/* clear */
	PLOT(*dst &= ~bit, dst[1] &= ~bit)
  } else {			/* invert */
	PLOT(*dst ^= bit, dst[1] ^= bit)
  }
}
