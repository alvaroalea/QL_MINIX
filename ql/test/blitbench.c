/* blitbench: times the operations MGR does most (CPU ticks of 1/50 s, so every
 * test repeats until it has run for about 2 s).  Draws on the real screen. */
#include <sys/types.h>
#include <sys/times.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <mgr/bitblit.h>

extern void bit_bytescroll();
extern int ql_mouse_on(), ql_mouse_off();
static long now() { struct tms t; times(&t); return (long) t.tms_utime + (long) t.tms_stime; }

#define RUN(name, body) { long t0 = now(), n = 0, dt; \
	do { int i; for (i = 0; i < 50; i++) { body; } n += 50; } while ((dt = now() - t0) < 100); \
	printf("%-34s %6ld.%02ld ms/op\n", name, dt * 20 / n, (dt * 2000 / n) % 100); fflush(stdout); }

int main(argc, argv)
int argc; char **argv;
{
	BITMAP *scr, *glyph, *win;
	char *buf;

	if ((scr = bit_open("/dev/vdu")) == 0) { printf("no screen\n"); return 1; }
	glyph = bit_alloc(8, 8, 0, 1);
	bit_blit(glyph, 0, 0, 8, 8, 0xC, glyph, 0, 0);
	bit_grafscreen();
	bit_blit(scr, 0, 0, 512, 256, 0, 0, 0, 0);
	win = bit_create(scr, 8, 8, 480, 192);
	if (argc > 1) {	/* blitbench char: only the character blit, for the profiler */
		int i; for (i = 0; i < 400; i++) bit_blit(scr, 44, 40, 8, 8, 0xC, glyph, 0, 0);
		bit_textscreen(); printf("done\n"); return 0;
	}
	printf("MGR blit benchmark\n");
	RUN("bit_blit clipped away (overhead)", bit_blit(scr, 700, 40, 8, 8, 0xC, glyph, 0, 0));
	RUN("char 8x1 mem->screen (1 row)", bit_blit(scr, 40, 40, 8, 1, 0xC, glyph, 0, 0));
	RUN("char 8x8 mem->screen (SRC)", bit_blit(scr, 40, 40, 8, 8, 0xC, glyph, 0, 0));
	RUN("char 8x8 mem->screen (SRC, x+4)", bit_blit(scr, 44, 40, 8, 8, 0xC, glyph, 0, 0));
	RUN("char 8x8 mem->screen (XOR)", bit_blit(scr, 43, 40, 8, 8, 0x6, glyph, 0, 0));
	RUN("window scroll 8 rows (bytescroll)", bit_bytescroll(scr, 8, 8, 480, 192, 8));
	RUN("window scroll 8 rows (bit_blit)", bit_blit(win, 0, 0, 480, 184, 0xC, win, 0, 8));
	RUN("clear window (CLR)", bit_blit(win, 0, 0, 480, 192, 0, 0, 0, 0));
	{ BITMAP *icon = bit_alloc(16, 32, 0, 1), *save = bit_alloc(16, 16, 0, 1);
	  bit_blit(icon, 0, 0, 16, 16, 0xF, 0, 0, 0); bit_blit(icon, 3, 3, 9, 9, 0x0, 0, 0, 0);
	  bit_blit(icon, 0, 16, 16, 16, 0xF, 0, 0, 0);
	  RUN("pointer on+off, general blits", { bit_blit(save, 0, 0, 16, 16, 0xC, scr, 101, 100); bit_blit(scr, 101, 100, 16, 16, 0xE, icon, 0, 0); bit_blit(scr, 101, 100, 16, 16, 0x2, icon, 0, 16); bit_blit(scr, 101, 100, 16, 16, 0xC, save, 0, 0); });
	  RUN("pointer on+off, ql_mouse_on/off", { ql_mouse_on(scr, 101, 100, icon); ql_mouse_off(scr); }); }
	RUN("cursor 16x16 XOR (screen)", bit_blit(scr, 100, 100, 16, 16, 0x6, scr, 100, 100));
	RUN("copy 100x50 screen->screen (rows differ)", bit_blit(scr, 205, 100, 100, 50, 0xC, scr, 20, 108));
	RUN("copy 100x50 screen->screen", bit_blit(scr, 200, 100, 100, 50, 0xC, scr, 20, 100));
	bit_textscreen();
	return 0;
}
