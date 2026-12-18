/* Phase 1: smallest QDOS job that proves we can toolchain -> sQLux -> screen.
 * Draws a frame and a pattern straight into the mode 4 framebuffer. */
#define SCREEN ((volatile unsigned short *)0x20000)
#define WPL 64 /* words per line in mode 4 (512 px, 2 bits/px) */

int main(void)
{
	int x, y;

	for (y = 0; y < 256; y++)
		for (x = 0; x < WPL; x++) {
			unsigned short v = 0;
			if (y < 4 || y >= 252 || x == 0 || x == WPL - 1)
				v = 0xFFFF;                   /* white frame  */
			else if (y > 100 && y < 150)
				v = (x & 1) ? 0xFF00 : 0x00FF; /* coloured bar */
			SCREEN[y * WPL + x] = v;
		}
	for (;;) ;
}
