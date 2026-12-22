/* vdutest [die]: test of /dev/vdu (screen ownership for MGR).
 * Reads the screen description, switches the console off, draws a pattern straight into the
 * QL framebuffer (green plane, red plane, both), waits 5 s and gives the screen back.
 * With "die" it exits without giving it back: the kernel must restore the console by itself. */
#include <sys/types.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static long num(s, key)
char *s, *key;
{
	char *p = strstr(s, key);

	return p ? atol(p + strlen(key)) : -1L;
}

int main(argc, argv)
int argc;
char **argv;
{
	char info[100];
	unsigned char *base, *p;
	long stride, w, h;
	int fd, n, x, y, d;

	if ((fd = open("/dev/vdu", O_RDWR)) < 0) { perror("/dev/vdu"); return 1; }
	n = read(fd, info, sizeof(info) - 1);
	if (n <= 0) { perror("read"); return 1; }
	info[n] = 0;
	write(1, info, n);
	base = (unsigned char *) num(info, "base=");
	stride = num(info, "stride=");
	w = num(info, "width=");
	h = num(info, "height=");
	fflush(stdout);

	if (write(fd, "graphics", 8) != 8) { perror("graphics"); return 1; }
	printf("this text must not appear on the screen\n");
	fflush(stdout);
	/* a pixel group is a word: green byte, red byte; bit 7 = leftmost pixel */
	for (y = 0; y < h; y++) {
		p = base + y * stride;
		for (x = 0; x < w / 8; x++) {
			if (y < 4 || y >= h - 4 || x == 0 || x == w / 8 - 1) d = 3;	/* frame: white */
			else if (y < h / 3) d = 1;					/* green band */
			else if (y < 2 * h / 3) d = 2;					/* red band */
			else d = ((x + y / 8) & 1) ? 3 : 0;				/* checker, white */
			p[2 * x] = (d & 1) ? ((y / 8) & 1 ? 0xAA : 0xFF) : 0;
			p[2 * x + 1] = (d & 2) ? ((y / 8) & 1 ? 0xAA : 0xFF) : 0;
		}
	}
	sleep(5);
	if (argc > 1 && strcmp(argv[1], "die") == 0) return 0;
	write(fd, "text", 4);
	close(fd);
	printf("back in text mode\n");
	return 0;
}
