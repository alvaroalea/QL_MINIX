/*
 * set/clear/invert a pixel; returns the pixel afterwards, or -1 outside the bitmap.
 * With the source pixel set, the operation f(1,dst) is: set, clear, invert or nothing.
 */
#include "screen.h"

int bit_point(map, x, y, op)
register BITMAP *map;
register int x, y;
int op;
{
  unsigned char *p, bit;
  int a, b, dual = 0, pl = 0;

  if (x < 0 || x >= BIT_WIDE(map) || y < 0 || y >= BIT_HIGH(map))
	return -1;
  x += map->x0;
  y += map->y0;
  p = ql_addr(map, x, y);
  bit = 0x80 >> (x & 7);
  if (IS_SCREEN(map)) {
	int planes = map->deviceinfo ? ((struct qldev *) map->deviceinfo)->planes : 3;

	if (planes == 3) dual = 1;
	else if (planes == 2) pl = 1;
  }
  p += pl;
  a = QL_OPBIT(op, 1, 0);	/* result for dst = 0 */
  b = QL_OPBIT(op, 1, 1);	/* result for dst = 1 */
  if (a && b) { *p |= bit; if (dual) p[1] |= bit; }
  else if (!a && !b) { *p &= ~bit; if (dual) p[1] &= ~bit; }
  else if (a && !b) { *p ^= bit; if (dual) p[1] ^= bit; }
  return (*p & bit) != 0;
}
