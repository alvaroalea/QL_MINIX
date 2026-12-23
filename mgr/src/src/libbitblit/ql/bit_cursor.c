/*
 * The mouse pointer on the QL screen without the general bit_blit.
 *
 * MGR draws the pointer by saving the 16x16 pixels under it, ORing the image of the
 * pointer and clearing its mask (four bit_blit calls per move: save, OR, NAND, and restore
 * later).  Here the same is done on the words of the screen: a 16 pixel wide area covers
 * three columns of 8 pixels, a column is one word (the green and the red plane byte), so
 * the background is saved and restored as 16 x 3 words, and the new bytes are computed
 * from the image and mask rows shifted by x & 7.  The result is the one of the general
 * code (it reads the green plane and writes the same byte in both planes).
 *
 * ql_mouse_on returns 0 when it cannot do it (not both planes, a partly outside pointer,
 * an icon that is not a plain 16 x 32 bitmap): the caller then uses bit_blit.
 */
#include "ql.h"

static unsigned short saved[16][3];
static unsigned short *where;		/* screen words of the area saved, 0 = nothing saved */

int ql_mouse_on(scr, x, y, icon)
BITMAP *scr, *icon;
int x, y;
{
  struct qldev *dv;
  register unsigned short *p, *sv;
  register unsigned char *ip, *mp;
  register unsigned long v, m;
  register unsigned d, n, h, l;
  long istr;
  int sx, row;

  if (where || !scr || !icon || !IS_SCREEN(scr) || IS_SCREEN(icon)) return 0;
  dv = (struct qldev *) scr->deviceinfo;
  if (!dv || dv->planes != 3) return 0;
  if (BIT_WIDE(icon) < 16 || BIT_HIGH(icon) < 32 || icon->x0 || icon->y0) return 0;
  if (x < 0 || y < 0 || x + 16 > BIT_WIDE(scr) || y + 16 > BIT_HIGH(scr)) return 0;
  x += scr->x0; y += scr->y0;
  p = (unsigned short *) ((char *) scr->data + (long) y * dv->stride + (long) (x >> 3) * 2);
  if ((long) p & 1 || dv->stride & 1) return 0;
  sx = x & 7;
  istr = bit_linesize(icon->primary->wide, 1);
  ip = (unsigned char *) icon->data;
  mp = ip + 16 * istr;
  sv = &saved[0][0];
  where = p;
  for (row = 0; row < 16; row++) {
	/* 24 bits: 3 bytes (int is 16 bits on Minix/QL: shift longs) */
	v = (((unsigned long) ip[0] << 16) | ((unsigned long) ip[1] << 8)) >> sx;
	m = (((unsigned long) mp[0] << 16) | ((unsigned long) mp[1] << 8)) >> sx;
	ip += istr; mp += istr;
	sv[0] = p[0]; sv[1] = p[1]; sv[2] = p[2];
	sv += 3;
	h = (unsigned) (v >> 16); l = (unsigned) v;
	d = p[0] >> 8;
	n = ((d | h) & ~(unsigned) (m >> 16)) & 0xFF;
	p[0] = (n << 8) | n;
	d = p[1] >> 8;
	n = ((d | (l >> 8)) & ~(((unsigned) m) >> 8)) & 0xFF;
	p[1] = (n << 8) | n;
	d = p[2] >> 8;
	n = ((d | l) & ~(unsigned) m) & 0xFF;
	p[2] = (n << 8) | n;
	p = (unsigned short *) ((char *) p + dv->stride);
  }
  return 1;
}

/* put back what ql_mouse_on saved; 0 if it had not drawn the pointer */
int ql_mouse_off(scr)
BITMAP *scr;
{
  register unsigned short *p = where, *sv = &saved[0][0];
  register long stride;
  register int row;

  if (!p) return 0;
  stride = ((struct qldev *) scr->deviceinfo)->stride;
  for (row = 0; row < 16; row++) {
	p[0] = sv[0]; p[1] = sv[1]; p[2] = sv[2];
	sv += 3;
	p = (unsigned short *) ((char *) p + stride);
  }
  where = 0;
  return 1;
}
