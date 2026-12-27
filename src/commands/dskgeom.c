/* dskgeom - geometry of the sector devices /dev/fdN and /dev/sdN (Minix/QL)
 *
 *	dskgeom				list the devices that have a geometry
 *	dskgeom DEV			the same for DEV, reading it (this finds the
 *					geometry of a QubIDE partition, sdN)
 *	dskgeom DEV C H S [BASE]	cylinders, heads, sectors per track and the
 *					number of the first sector (default: 1 on
 *					fdN, 0 on sdN); the device is read-only
 *	dskgeom DEV -w | -r		allow / forbid writing
 *
 * DEV is fdN, sdN or /dev/...  A mounted device is refused.  The work is done
 * by the kernel through /dev/qlctl.
 */
#include <sys/types.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#define CTL	"/dev/qlctl"
#define MTAB	"/etc/mtab"

extern int errno;
static char buf[2049];

static void die(a, b)
char *a, *b;
{
  fprintf(stderr, "dskgeom: %s%s%s\n", a, b ? ": " : "", b ? b : "");
  exit(1);
}

static void usage()
{
  fprintf(stderr, "Usage: dskgeom [DEV | DEV C H S [BASE] | DEV -w | DEV -r]\n");
  exit(1);
}

static int slurp(name)
char *name;
{
  int fd, n;

  if ((fd = open(name, O_RDONLY)) < 0) return(-1);
  n = read(fd, buf, 2048);
  close(fd);
  if (n < 0) n = 0;
  buf[n] = 0;
  return(n);
}

static int mounted(dev)
char *dev;
{
  char want[16], *p;

  if (slurp(MTAB) <= 0) return(0);
  sprintf(want, "/dev/%s ", dev);
  for (p = buf; p != (char *) 0 && *p; ) {
	if (strncmp(p, want, strlen(want)) == 0) return(1);
	if ((p = strchr(p, '\n')) != (char *) 0) p++;
  }
  return(0);
}

static void list(dev)
char *dev;				/* only this one, or 0 = all */
{
  char m[4], d[4], *p;
  int v[4];
  long n;

  if (slurp(CTL) < 0) die(CTL, strerror(errno));
  printf("dev  cyls heads sectors first mode  blocks\n");
  for (p = strtok(buf, "\n"); p; p = strtok((char *) 0, "\n")) {
	if (p[1] != 'd') continue;
	if (sscanf(p, "%3s %d %d %d %d %3s", d, &v[0], &v[1], &v[2], &v[3], m) != 6) continue;
	if (dev && strcmp(d, dev) != 0) continue;
	n = (long) v[0] * v[1] * v[2];
	if (d[0] == 's') n -= v[3];		/* the QDOS map */
	printf("%-4s %4d %5d %7d %5d %-4s %7ld\n", d, v[0], v[1], v[2], v[3], m, n / 2);
  }
  exit(0);
}

int main(argc, argv)
int argc;
char *argv[];
{
  char cmd[64], *dev;
  int fd, i, v[4];

  if (argc == 1) list((char *) 0);
  dev = argv[1];
  if (strncmp(dev, "/dev/", 5) == 0) dev += 5;
  if ((dev[0] != 'f' && dev[0] != 's') || dev[1] != 'd' || dev[2] < '0' ||
      dev[2] > (dev[0] == 'f' ? '3' : '7') || dev[3] != 0)
	die("not fd0-3 or sd0-7", argv[1]);
  if (argc == 2) {
	sprintf(cmd, "/dev/%s", dev);
	if ((fd = open(cmd, O_RDONLY)) < 0 || read(fd, buf, 1024) != 1024)
		die(cmd, strerror(errno));
	close(fd);
	list(dev);
  }
  if (mounted(dev)) die("device is mounted, umount it first", dev);

  if (argc == 3) {
	if (strcmp(argv[2], "-w") == 0) sprintf(cmd, "%s rw", dev);
	else if (strcmp(argv[2], "-r") == 0) sprintf(cmd, "%s ro", dev);
	else usage();
  } else if (argc == 5 || argc == 6) {
	for (i = 0; i < 3; i++)
		if ((v[i] = atoi(argv[2 + i])) <= 0) die("bad number", argv[2 + i]);
	v[3] = argc == 6 ? atoi(argv[5]) : (dev[0] == 'f');
	sprintf(cmd, "%s %d %d %d %d", dev, v[0], v[1], v[2], v[3]);
  } else
	usage();

  if ((fd = open(CTL, O_WRONLY)) < 0) die(CTL, strerror(errno));
  if (write(fd, cmd, strlen(cmd)) < 0) die(cmd, strerror(errno));
  close(fd);
  exit(0);
}
