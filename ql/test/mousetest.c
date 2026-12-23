/* mousetest [seconds [device]]: reads /dev/mouse (QIMI; or /dev/qimsi, /dev/thor) for some seconds (default 10) and prints each
 * 3 byte packet as "P left right dx dy", then the totals "SUM dx dy". dy > 0 is up. */
#include <sys/types.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

int main(argc, argv)
int argc;
char **argv;
{
	unsigned char b[3 * 8];
	int fd, n, i, left, right;
	long sx = 0, sy = 0, end;

	fd = open(argc > 2 ? argv[2] : "/dev/mouse", O_RDONLY);
	if (fd < 0) { printf("cannot open the mouse\n"); return 1; }
	end = (long) time((time_t *) 0) + (argc > 1 ? atoi(argv[1]) : 10);
	printf("ready\n");
	fflush(stdout);
	while ((long) time((time_t *) 0) < end) {
		n = read(fd, b, sizeof(b));
		if (n < 0) {
			if (errno != EAGAIN) { printf("read error %d\n", errno); break; }
			continue;
		}
		for (i = 0; i + 3 <= n; i += 3) {
			left = !(b[i] & 4);
			right = !(b[i] & 1);
			printf("P %d %d %d %d\n", left, right, (int) (signed char) b[i + 1], (int) (signed char) b[i + 2]);
			sx += (signed char) b[i + 1];
			sy += (signed char) b[i + 2];
		}
	}
	printf("SUM %ld %ld\n", sx, sy);
	close(fd);
	return 0;
}
