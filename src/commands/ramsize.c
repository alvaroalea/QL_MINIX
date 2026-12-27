/* ramsize - size of the RAM disk (Minix/QL)
 *
 *	ramsize		print the size of /dev/ram in blocks of 1 KB
 *	ramsize -q	print nothing
 *
 * The exit status is 0 if there is a RAM disk, 1 if its size is 0 (see /etc/rc).
 * The size is fixed at boot: ram=NN in the options of qlboot.
 */
#include <sys/types.h>
#include <fcntl.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#define RAM	"/dev/ram"
#define MAXBLK	16384		/* MAX_RAM in fs/main.c */

static char buf[1024];

int main(argc, argv)
int argc;
char *argv[];
{
  int fd, lo, hi, mid;
  char num[8], *p;

  if (argc > 2 || (argc == 2 && strcmp(argv[1], "-q") != 0)) {
	write(2, "Usage: ramsize [-q]\n", 20);
	exit(2);
  }
  if ((fd = open(RAM, O_RDONLY)) < 0) {
	write(2, "ramsize: cannot open /dev/ram\n", 30);
	exit(2);
  }

  /* blocks below lo can be read, block hi can not */
  lo = 0;
  hi = MAXBLK;
  while (lo < hi) {
	mid = lo + (hi - lo) / 2;
	if (lseek(fd, (off_t) mid * 1024L, SEEK_SET) >= 0 &&
	    read(fd, buf, sizeof(buf)) == sizeof(buf))
		lo = mid + 1;
	else
		hi = mid;
  }
  close(fd);

  if (argc == 1) {
	p = num + sizeof(num) - 1;
	*p = '\n';
	mid = lo;
	do *--p = '0' + mid % 10; while ((mid /= 10) != 0);
	write(1, p, (int) (num + sizeof(num) - p));
  }
  exit(lo == 0);
}
