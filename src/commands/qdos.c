/* qdos - move files between Minix and QDOS file systems (Minix/QL)
 *
 * Like tos on the Atari ST: one program, three functions, chosen by the option
 * or by the name it is called with (ln qdos qdosdir ...).
 *
 *	qdosdir [-lR] [NAME]	list a QDOS directory (default flp1_)
 *	qdos -d[lR] [NAME]
 *	qdosread NAME		copy the QDOS file NAME to the standard output
 *	qdos -r NAME
 *	qdoswrite NAME		copy the standard input to the QDOS file NAME
 *	qdos -w NAME		(an existing file is replaced)
 *
 * NAME is a QDOS name: flp1_file, win1_dir_file, ram1_x...  Options:
 *	l: long listing (size, type, date)
 *	R: list the sub-directories recursively
 * QDOS text files use NL as line end, like Minix: no conversion is needed.
 * The work is done by the kernel through /dev/qdos (only one transfer at a time).
 */
#include <sys/types.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#define DEV		"/dev/qdos"
#define DIRENT		64
#define QDOS_TO_UNIX	283996800L	/* 1 Jan 1961 -> 1 Jan 1970 */
#define T_DIR		255

static char *prog;
static int longfmt, recursive;

static void die(a, b)
char *a, *b;
{
  fprintf(stderr, "%s: %s%s%s\n", prog, a, b ? ": " : "", b ? b : "");
  exit(1);
}

static void usage()
{
  fprintf(stderr, "usage: qdosdir [-lR] [NAME]\n       qdosread NAME\n       qdoswrite NAME\n       qdos -d[lR] [NAME] | -r NAME | -w NAME\n");
  exit(1);
}

/* Open /dev/qdos and give it a command ("r NAME", "w NAME" or "d NAME"). */
static int session(op, name)
int op;
char *name;
{
  char cmd[64];
  int fd;

  if (strlen(name) > 48) die("name too long", name);
  cmd[0] = op;
  cmd[1] = ' ';
  strcpy(cmd + 2, name);
  if ((fd = open(DEV, O_RDWR)) < 0) die("cannot open", DEV);
  if (write(fd, cmd, strlen(cmd)) < 0) {
	close(fd);
	die(name, "cannot open (not found, in use or bad name)");
  }
  return(fd);
}

static long lget(p)
unsigned char *p;
{
  return(((long) p[0] << 24) | ((long) p[1] << 16) | ((long) p[2] << 8) | p[3]);
}

/* Read exactly n bytes (or until the end): the kernel may return less. */
static int readfull(fd, buf, n)
int fd, n;
char *buf;
{
  int got, r;

  for (got = 0; got < n; got += r) {
	r = read(fd, buf + got, n - got);
	if (r < 0) die("read error", (char *) NULL);
	if (r == 0) break;
  }
  return(got);
}

static void list(name, first)
char *name;
int first;
{
  unsigned char e[DIRENT];
  char *sub[64], nm[48], full[64];
  int fd, n, i, len, nsub;
  long size, t;
  char *nl;

  fd = session('d', name);
  if (!first) printf("\n%s\n", name);
  else if (recursive) printf("%s\n", name);
  nsub = 0;
  n = 0;
  while (readfull(fd, (char *) e, DIRENT) == DIRENT) {
	len = (e[14] << 8) | e[15];
	if (len <= 0 || len > 36) continue;	/* the directory's own header, deleted files */
	memcpy(nm, e + 16, len);
	nm[len] = 0;
	size = lget(e);
	if (e[5] != T_DIR && size >= DIRENT) size -= DIRENT;	/* QDOS counts the header */
	if (longfmt) {
		t = lget(e + 52) - QDOS_TO_UNIX;
		nl = ctime(&t);
		printf("%c %7ld %.12s %s\n", e[5] == T_DIR ? 'd' : '-', size, nl + 4, nm);
	} else
		printf("%s\n", nm);
	if (recursive && e[5] == T_DIR && nsub < 64) {
		sub[nsub] = (char *) malloc(len + 2);
		if (sub[nsub]) { strcpy(sub[nsub], nm); nsub++; }
	}
  }
  close(fd);
  for (i = 0; i < nsub; i++) {
	/* a sub-directory is listed as NAME_ (the names already include the path) */
	if (strlen(sub[i]) < 46) {
		strcpy(full, sub[i]);
		strcat(full, "_");
		list(full, 0);
	}
	free(sub[i]);
  }
}

static void do_read(name)
char *name;
{
  char buf[1024];
  int fd, n;

  fd = session('r', name);
  while ((n = read(fd, buf, sizeof(buf))) > 0)
	if (write(1, buf, n) != n) die("write error", (char *) NULL);
  if (n < 0) die("read error", name);
  close(fd);
}

static void do_write(name)
char *name;
{
  char buf[1024];
  int fd, n;

  fd = session('w', name);
  while ((n = read(0, buf, sizeof(buf))) > 0)
	if (write(fd, buf, n) != n) die("write error (disk full?)", name);
  if (close(fd) < 0) die("close error", name);
}

int main(argc, argv)
int argc;
char *argv[];
{
  char *p, *a, *name;
  int op;

  p = strrchr(argv[0], '/');
  prog = p ? p + 1 : argv[0];
  op = 0;
  if (strcmp(prog, "qdosdir") == 0) op = 'd';
  else if (strcmp(prog, "qdosread") == 0) op = 'r';
  else if (strcmp(prog, "qdoswrite") == 0) op = 'w';
  argc--; argv++;
  if (op == 0) {			/* qdos -d|-r|-w ... */
	if (argc < 1 || argv[0][0] != '-' || argv[0][1] == 0) usage();
	op = argv[0][1];
	if (op != 'd' && op != 'r' && op != 'w') usage();
	for (a = argv[0] + 2; *a; a++) {
		if (op == 'd' && *a == 'l') longfmt = 1;
		else if (op == 'd' && *a == 'R') recursive = 1;
		else usage();
	}
	argc--; argv++;
  } else {
	while (argc > 0 && argv[0][0] == '-' && argv[0][1] != 0) {
		if (op != 'd') usage();
		for (a = argv[0] + 1; *a; a++) {
			if (*a == 'l') longfmt = 1;
			else if (*a == 'R') recursive = 1;
			else usage();
		}
		argc--; argv++;
	}
  }
  name = argc > 0 ? argv[0] : (char *) NULL;
  if (argc > 1) usage();
  switch (op) {
    case 'd': list(name ? name : "flp1_", 1); break;
    case 'r': if (!name) usage(); do_read(name); break;
    case 'w': if (!name) usage(); do_write(name); break;
  }
  return(0);
}
