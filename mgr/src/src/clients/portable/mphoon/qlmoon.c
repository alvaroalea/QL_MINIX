/* qlmoon.c: the picture of smallmoon.c at half its size (240x194), because the original
 * (480x388) does not fit in the 512x256 screen of the QL.  A dot is set if at least two of the
 * four dots it replaces are.  The bitmap is reduced where it is. */
#include "smallmoon.xbm"

static int dot(line, x)
unsigned char *line;
int x;
{
	return (line[x >> 3] >> (x & 7)) & 1;	/* X11 bitmap: the first dot is bit 0 */
}

void getbitmap(w, h, bits, cx, cy, r)
int *w, *h;
char **bits;
int *cx, *cy, *r;
{
	unsigned char *from, *to;
	int x, y, i, c;

	from = to = (unsigned char *) verycheapmoon_bits;
	for (y = 0; y < verycheapmoon_height / 2; y++) {
		for (x = 0; x < verycheapmoon_width / 2; x += 8) {
			c = 0;
			for (i = 0; i < 8; i++)
				if (dot(from, 2 * (x + i)) + dot(from, 2 * (x + i) + 1) +
				    dot(from + verycheapmoon_width / 8, 2 * (x + i)) +
				    dot(from + verycheapmoon_width / 8, 2 * (x + i) + 1) >= 2)
					c |= 1 << i;
			*to++ = c;
		}
		from += verycheapmoon_width / 4;
	}
	*w = verycheapmoon_width / 2;
	*h = verycheapmoon_height / 2;
	*bits = (char *) verycheapmoon_bits;
	*cx = 144;
	*cy = 95;
	*r = 95;
}
