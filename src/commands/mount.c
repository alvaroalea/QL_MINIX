/* mount - mount a file system		Author: Andy Tanenbaum */

#include <errno.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#define BUFSIZE 1024

extern int errno;
char *mounttable = "/etc/mtab";
char buffer[BUFSIZE];

main(argc, argv)
int argc;
char *argv[];
{
  int ro, fd;

  if (argc == 1) list();
  if (argc < 3 || argc > 4) usage();
  if (argc == 4 && (*argv[3] != '-' || *(argv[3] + 1) != 'r')) usage();
  ro = (argc == 4 ? 1 : 0);
  if (mount(argv[1], argv[2], ro) < 0) {
	explain(argv[1], argv[2]);
	exit(1);
  }
  std_err(argv[1]);
  std_err(" mounted\n");
  /* Create the table if it does not exist yet (e.g. /etc/rc could not). */
  if ((fd = open(mounttable, O_RDWR)) < 0 &&
      (fd = creat(mounttable, 0644)) < 0) {
	std_err("mount: cannot update ");
	std_err(mounttable);
	std_err("\n");
	exit(1);
  }
  lseek(fd, 0L, SEEK_END);	/* seek to EOF */
  write(fd, argv[1], strlen(argv[1]));
  write(fd, " is mounted on ", 15);
  write(fd, argv[2], strlen(argv[2]));
  write(fd, "\n", 1);
  exit(0);
}


complain(what, why)
char *what, *why;
{
  std_err("mount: ");
  std_err(what);
  std_err(": ");
  std_err(why);
  std_err("\n");
  exit(1);
}


/* Is there a line for dev in the mount table? */
int in_table(dev)
char *dev;
{
  int fd, n, l;
  char *p;

  if ((fd = open(mounttable, O_RDONLY)) < 0) return(0);
  n = read(fd, buffer, BUFSIZE - 1);
  close(fd);
  if (n <= 0) return(0);
  buffer[n] = 0;
  l = strlen(dev);
  for (p = buffer; *p; p++) {
	if (strncmp(p, dev, l) == 0 && p[l] == ' ') return(1);
	while (*p && *p != '\n') p++;
	if (*p == 0) break;
  }
  return(0);
}


/* mount(2) failed: find out if the reason is in the device or in the directory. */
explain(dev, dir)
char *dev, *dir;
{
  struct stat sd, sm;
  int fd, n, err, bad, major;

  err = errno;
  if (err == EPERM) complain(dev, "only the super-user can mount");
  if (stat(dev, &sd) < 0) complain(dev, strerror(errno));
  if ((sd.st_mode & S_IFMT) != S_IFBLK) complain(dev, "not a block device");
  if (in_table(dev)) complain(dev, "already mounted");
  if (stat(dir, &sm) < 0) complain(dir, strerror(errno));

  /* Can the device be read? */
  bad = 0;
  if ((fd = open(dev, O_RDONLY)) < 0) bad = errno;
  else {
	n = read(fd, buffer, BUFSIZE);
	if (n < 0) bad = errno;
	close(fd);
	if (n == 0) complain(dev, "the device is empty (size 0)");
  }
  major = (sd.st_rdev >> 8) & 0xFF;
  if (bad == ENXIO && major == 7) complain(dev, "not mapped to a QDOS file (see fmap)");
  if (bad == ENOENT && major == 7) complain(dev, "its QDOS file does not exist (see fmap)");
  if (bad == ENOENT) complain(dev, "no disk, or QDOS does not have that drive");
  if (bad == EBUSY) complain(dev, "in use by QDOS");
  if (bad) complain(dev, strerror(bad));

  if (err == EINVAL) complain(dev, "not a valid file system (mkfs makes one)");
  if (err == EBUSY) complain(dir, "directory in use, or something is already mounted on it");
  if (err == ENOTDIR) complain(dir, "not a directory");
  if (err == ENFILE) complain(dev, "too many file systems mounted");
  complain(dev, strerror(err));
}


list()
{
  int fd, n;

  fd = open(mounttable, O_RDONLY);
  if (fd < 0) {
	std_err("mount: cannot open ");
	std_err(mounttable);
	std_err("\n");
	exit(1);
  }
  n = read(fd, buffer, BUFSIZE);
  write(1, buffer, n);
  exit(0);
}


usage()
{
  std_err("Usage: mount special name [-r]\n");
  exit(1);
}
