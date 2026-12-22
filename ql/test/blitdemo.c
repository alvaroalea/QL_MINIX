/* blitdemo [planes]: draws on the real screen through libbitblit/ql (bit_open("/dev/vdu")).
 * Lines, memory->screen blits at odd x offsets with several operations, an overlapping
 * screen->screen copy, a circle made of points; shows it for 6 s and gives the console back.
 * MGRPLANES=g|r|gr (default gr) selects the planes. */
#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <mgr/bitblit.h>

#define SET 0xF
#define CLR 0x0
#define COPY 0xC
#define XOR 0x6
#define OR 0xE
#define INV 0x5

int main(argc, argv)
int argc;
char **argv;
{
	BITMAP *scr, *icon, *win;
	int i, x, y;

	if ((scr = bit_open("/dev/vdu")) == 0) { printf("cannot open the screen\n"); return 1; }
	printf("screen %d x %d, depth %d\n", BIT_WIDE(scr), BIT_HIGH(scr), BIT_DEPTH(scr));
	fflush(stdout);
	bit_grafscreen();
	bit_blit(scr, 0, 0, 512, 256, CLR, 0, 0, 0);

	/* frame and a fan of lines */
	bit_line(scr, 0, 0, 511, 0, SET); bit_line(scr, 511, 0, 511, 255, SET);
	bit_line(scr, 511, 255, 0, 255, SET); bit_line(scr, 0, 255, 0, 0, SET);
	for (i = 0; i < 512; i += 16) bit_line(scr, 256, 128, i, 0, SET);
	for (i = 0; i < 256; i += 16) bit_line(scr, 256, 128, 511, i, SET);
	for (i = 0; i < 512; i += 32) bit_line(scr, 256, 128, i, 255, XOR);

	/* an icon in memory: a 32x32 face from points and lines */
	icon = bit_alloc(32, 32, 0, 1);
	bit_blit(icon, 0, 0, 32, 32, CLR, 0, 0, 0);
	{	/* circle of radius 14 (midpoint algorithm) */
		int cx = 16, cy = 16, d = 1 - 14;

		x = 14; y = 0;
		while (x >= y) {
			bit_point(icon, cx + x, cy + y, SET); bit_point(icon, cx - x, cy + y, SET);
			bit_point(icon, cx + x, cy - y, SET); bit_point(icon, cx - x, cy - y, SET);
			bit_point(icon, cx + y, cy + x, SET); bit_point(icon, cx - y, cy + x, SET);
			bit_point(icon, cx + y, cy - x, SET); bit_point(icon, cx - y, cy - x, SET);
			y++;
			if (d < 0) d += 2 * y + 1; else { x--; d += 2 * (y - x) + 1; }
		}
	}
	bit_line(icon, 10, 11, 10, 14, SET); bit_line(icon, 21, 11, 21, 14, SET);
	bit_line(icon, 9, 21, 12, 24, SET); bit_line(icon, 12, 24, 19, 24, SET); bit_line(icon, 19, 24, 22, 21, SET);

	/* the icon at odd offsets with different operations */
	for (i = 0; i < 6; i++) {
		static const int ops[6] = {COPY, OR, XOR, COPY, XOR, OR};
		bit_blit(scr, 20 + 37 * i + (i & 1), 30 + 3 * i, 32, 32, ops[i], icon, 0, 0);
	}
	bit_blit(scr, 20, 100, 32, 32, XOR, icon, 0, 0);	/* twice: disappears... */
	bit_blit(scr, 20, 100, 32, 32, XOR, icon, 0, 0);
	bit_blit(scr, 60, 100, 32, 32, COPY, icon, 0, 0);

	/* a window (sub-bitmap) with its own coordinates */
	win = bit_create(scr, 300, 150, 150, 80);
	bit_blit(win, 0, 0, 150, 80, CLR, 0, 0, 0);
	bit_line(win, 0, 0, 149, 79, SET); bit_line(win, 0, 79, 149, 0, SET);
	bit_blit(win, 5, 5, 32, 32, COPY, icon, 0, 0);
	bit_blit(win, 100, 50, 80, 60, COPY, icon, 0, 0);	/* clipped by the window */
	bit_blit(win, 40, 20, 100, 50, COPY, win, 0, 0);	/* overlapping copy in the window */

	/* screen to screen: copy a strip 5 pixels to the right (overlapping, byte unaligned) */
	bit_blit(scr, 105, 160, 150, 40, COPY, scr, 100, 20);
	bit_blit(scr, 100, 205, 200, 8, INV, 0, 0, 0);
	bit_destroy(win);
	bit_destroy(icon);
	sleep(6);
	bit_destroy(scr);	/* gives the screen back to the text console */
	printf("done\n");
	return 0;
}
