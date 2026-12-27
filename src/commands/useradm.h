/* useradm.h - common part of adduser, deluser, addgroup and delgroup (Minix/QL)
 *
 * Only root can use them.  /etc/passwd and /etc/group are read whole, changed
 * in memory and replaced through a temporary file; /etc/pwtemp is also the lock
 * that passwd(1) respects.
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#define PASSWD	"/etc/passwd"
#define GROUP	"/etc/group"
#define TEMP	"/etc/pwtemp"
#define MAXFILE	8000
#define FIRSTID	100		/* first uid and gid given to a new entry */
#define NAMELEN	8

static char buf[MAXFILE + 256];
static int locked;

static void die(a, b)
char *a, *b;
{
  fprintf(stderr, "%s: %s%s%s\n", PROG, a, b ? ": " : "", b ? b : "");
  if (locked) unlink(TEMP);
  exit(1);
}

static void begin()
{
  int fd;

  if (geteuid() != 0) die("only root can do that", (char *) 0);
  signal(SIGINT, SIG_IGN);
  signal(SIGQUIT, SIG_IGN);
  signal(SIGHUP, SIG_IGN);
  if (access(TEMP, 0) == 0) die("busy, try again later (or remove)", TEMP);
  umask(0);
  if ((fd = creat(TEMP, 0600)) < 0) die("cannot create", TEMP);
  close(fd);
  locked = 1;
}

/* Read a file into buf[], always ending in a newline. */
static void load(name)
char *name;
{
  int fd, n;

  if ((fd = open(name, O_RDONLY)) < 0) die("cannot open", name);
  n = read(fd, buf, MAXFILE);
  close(fd);
  if (n < 0) die("cannot read", name);
  if (n == MAXFILE) die("too big", name);
  if (n > 0 && buf[n - 1] != '\n') buf[n++] = '\n';
  buf[n] = 0;
}

/* Replace a file with the contents of buf[]. */
static void store(name)
char *name;
{
  int fd, n;

  n = strlen(buf);
  if ((fd = open(TEMP, O_WRONLY)) < 0 || write(fd, buf, n) != n)
	die("cannot write", TEMP);
  close(fd);
  chmod(TEMP, 0644);
  if (unlink(name) < 0 || link(TEMP, name) < 0) die("cannot replace", name);
  unlink(TEMP);
  if ((fd = creat(TEMP, 0600)) >= 0) close(fd);	/* still locked */
}

static void end()
{
  unlink(TEMP);
  locked = 0;
}

/* The line of NAME in buf[], or 0. */
static char *find(name)
char *name;
{
  char *p;
  int n = strlen(name);

  for (p = buf; *p; p++) {
	if (strncmp(p, name, n) == 0 && p[n] == ':') return(p);
	if ((p = strchr(p, '\n')) == (char *) 0) break;
  }
  return((char *) 0);
}

/* Field N (0 = the name) of a line; it ends in ':' or '\n'. */
static char *field(p, n)
char *p;
int n;
{
  while (n > 0) {
	if (*p == '\n' || *p == 0) return(p);
	if (*p++ == ':') n--;
  }
  return(p);
}

/* Is ID used in field 2 of some line? */
static int idused(id)
int id;
{
  char *p;

  for (p = buf; *p; p++) {
	if (atoi(field(p, 2)) == id) return(1);
	if ((p = strchr(p, '\n')) == (char *) 0) break;
  }
  return(0);
}

/* Remove N characters at p, or insert the string s at p. */
static void cut(p, n)
char *p;
int n;
{
  char *q = p + n;

  while ((*p++ = *q++) != 0) ;
}

static void insert(p, s)
char *p, *s;
{
  int n = strlen(s), i;

  if (strlen(buf) + n >= MAXFILE) die("file too big", (char *) 0);
  for (i = strlen(p); i >= 0; i--) p[i + n] = p[i];
  for (i = 0; i < n; i++) p[i] = s[i];
}

static void checkname(s)
char *s;
{
  char *p;

  if (*s < 'a' || *s > 'z') die("names start with a lower case letter", s);
  if (strlen(s) > NAMELEN) die("name longer than 8 characters", s);
  for (p = s; *p; p++)
	if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
	      *p == '_' || *p == '-')) die("bad character in name", s);
}

/* A field must not break the format of the file. */
static void checkfield(s)
char *s;
{
  if (strchr(s, ':') || strchr(s, '\n')) die("':' is not allowed", s);
}

static int number(s, max)
char *s;
int max;
{
  long n = 0;
  char *p;

  for (p = s; *p >= '0' && *p <= '9' && n <= max; p++) n = n * 10 + *p - '0';
  if (p == s || *p || n > max) die("bad number", s);
  return((int) n);
}

/* First free id from FIRSTID on, in buf[]. */
static int newid(max)
int max;
{
  int id;

  for (id = FIRSTID; id <= max; id++) if (!idused(id)) return(id);
  die("no free id", (char *) 0);
  return(-1);
}

/* USER in the member list of the group line p: its position, or 0. */
static char *member(p, user)
char *p, *user;
{
  int n = strlen(user);

  p = field(p, 3);
  while (*p && *p != '\n') {
	if (strncmp(p, user, n) == 0 && (p[n] == ',' || p[n] == '\n')) return(p);
	while (*p && *p != ',' && *p != '\n') p++;
	if (*p == ',') p++;
  }
  return((char *) 0);
}

/* Remove USER from the group line p; returns 0 if it was not there. */
static int unmember(p, user)
char *p, *user;
{
  char *m;
  int n = strlen(user);

  if ((m = member(p, user)) == (char *) 0) return(0);
  if (m[n] == ',') cut(m, n + 1);
  else if (*(m + -1) == ',') cut(m + -1, n + 1);
  else cut(m, n);
  return(1);
}
