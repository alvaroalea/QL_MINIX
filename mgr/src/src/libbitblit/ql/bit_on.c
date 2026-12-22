#include "screen.h"

/* the value (0 or 1) of pixel x,y of bp, or 0 if it is outside the bitmap */
int bit_on(bp, x, y)
register BITMAP *bp;
int x, y;
{
  unsigned char *p;
  int pl = 0;

  if (x < 0 || x >= BIT_WIDE(bp) || y < 0 || y >= BIT_HIGH(bp))
	return 0;
  x += bp->x0;
  y += bp->y0;
  p = ql_addr(bp, x, y);
  if (IS_SCREEN(bp) && bp->deviceinfo && ((struct qldev *) bp->deviceinfo)->planes == 2)
	pl = 1;
  return (p[pl] >> (7 - (x & 7))) & 1;
}
