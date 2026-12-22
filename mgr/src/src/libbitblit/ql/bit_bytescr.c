/* scroll a rectangle (x,y,wide,high: absolute position, byte aligned columns) up by delta rows */
#include <string.h>
#include "screen.h"

void bit_bytescroll(map, x, y, wide, high, delta)
BITMAP *map;
int x, y, wide, high, delta;
{
  long stride = ql_stride(map);
  int step = ql_step(map);
  register unsigned char *dst = ql_addr(map, x & ~7, y);
  register unsigned char *src = dst + stride * delta;
  register int n = (((x & 7) + wide) >> 3) * step;	/* bytes in a row of the rectangle (aligned columns, as in the other ports) */
  register int rows = high - delta;

  while (rows-- > 0) {
	memcpy(dst, src, n);
	dst += stride;
	src += stride;
  }
}
