/* fmap - map /dev/fmN to a QDOS file (Minix/QL)
 *
 *	fmap			list the mappings
 *	fmap N FILE		/dev/fmN is now the QDOS file FILE (e.g. flp1_disk_img)
 *	fmap -d N		remove the mapping of /dev/fmN
 *	fmap -q N		exit status 0 if /dev/fmN is mapped, 1 if not (for /etc/rc)
 *
 * N may also be written fmN or /dev/fmN.  A device that is mounted (or is the
 * root) is refused: umount it first.  The work is done by the kernel through
 * /dev/qlctl.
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

static void die(a, b)
char *a, *b;
{
  fprintf(stderr, "fmap: %s%s%s\n", a, b ? ": " : "", b ? b : "");
  exit(1);
}

/* "3", "fm3" or "/dev/fm3" -> 3, or -1 */
static int devnum(s)
char *s;
{
  int i;

  if (strncmp(s, "/dev/", 5) == 0) s += 5;
  if (strncmp(s, "fm", 2) == 0) s += 2;
  if (*s < '0' || *s > '9') return(-1);
  i = atoi(s);
  if (i > 15) return(-1);
  return(i);
}

/* Is /dev/fmN the root or mounted, according to /etc/mtab? */
static int busy(n)
int n;
{
  static char buf[1025];
  char want[16], *p;
  int fd, len, wl;

  sprintf(want, "/dev/fm%d", n);
  wl = strlen(want);

  if ((fd = open(MTAB, O_RDONLY)) < 0) return(0);
  len = read(fd, buf, 1024);
  close(fd);
  if (len <= 0) return(0);
  buf[len] = 0;
  for (p = buf; p < buf + len; ) {
	if (strncmp(p, want, wl) == 0 && p[wl] == ' ') return(1);
	while (*p && *p != '\n') p++;
	if (*p) p++;
  }
  return(0);
}

static void send(cmd, file)
char *cmd, *file;
{
  int fd;

  if ((fd = open(CTL, O_WRONLY)) < 0) die(CTL, strerror(errno));
  if (write(fd, cmd, strlen(cmd)) < 0) {
	switch (errno) {
	case EPERM:  die("the root device cannot be changed", (char *) 0);
	case ENOENT: die(file, "QDOS does not find that file");
	case EBUSY:  die(file, "in use by another QDOS program");
	case EEXIST: die(file, "already mapped, see fmap");
	case EINVAL: die(file, "bad QDOS name");
	case EROFS:  die(file, "write protected");
	case EIO:    die(file, "QDOS cannot open it");
	}
	die(file, strerror(errno));
  }
  close(fd);
}

int main(argc, argv)
int argc;
char *argv[];
{
  char cmd[128], line[1024];
  int n, fd, len;

  if (argc == 1) {
	if ((fd = open(CTL, O_RDONLY)) < 0) die(CTL, strerror(errno));
	while ((len = read(fd, line, sizeof line - 1)) > 0) {
		char *p, *e;

		/* only the fm lines: dskgeom lists fd and sd */
		line[len] = 0;
		for (p = line; *p; p = e) {
			for (e = p; *e && *e != '\n'; e++) ;
			if (*e) e++;
			if (p[1] == 'm') write(1, p, (int) (e - p));
		}
	}
	exit(0);
  }
  if (strcmp(argv[1], "-q") == 0 && argc == 3) {
	char want[8];
	char *p;

	if ((n = devnum(argv[2])) < 0) die("bad device number", argv[2]);
	sprintf(want, "fm%d ", n);
	if ((fd = open(CTL, O_RDONLY)) < 0) exit(1);
	len = read(fd, line, sizeof line - 1);
	if (len <= 0) exit(1);
	line[len] = 0;
	for (p = line; p < line + len; ) {
		if (strncmp(p, want, strlen(want)) == 0) exit(0);
		while (*p && *p != '\n') p++;
		if (*p) p++;
	}
	exit(1);
  }
  if (strcmp(argv[1], "-d") == 0 && argc == 3) {
	if ((n = devnum(argv[2])) < 0) die("bad device number", argv[2]);
	if (busy(n)) die("device is mounted, umount it first", argv[2]);
	sprintf(cmd, "fm%d", n);
	send(cmd, argv[2]);
	exit(0);
  }
  if (argc != 3) {
	fprintf(stderr, "Usage: fmap [N FILE | -d N | -q N]\n");
	exit(1);
  }
  if ((n = devnum(argv[1])) < 0) die("bad device number", argv[1]);
  if (strlen(argv[2]) > 39) die("file name too long", argv[2]);
  if (busy(n)) die("device is mounted, umount it first", argv[1]);
  sprintf(cmd, "fm%d %s", n, argv[2]);
  send(cmd, argv[2]);
  exit(0);
}
