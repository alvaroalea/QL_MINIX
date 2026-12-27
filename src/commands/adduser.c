/* adduser - add a user (Minix/QL)
 *
 *	adduser [-n] [-u uid] [-g group] [-d home] [-s shell] [-c "full name"] NAME
 *
 * Defaults: first free uid from 100, group "users", home /home/NAME, /bin/sh.
 * Creates the home directory with a .profile and runs passwd to set the
 * password (not with -n: the account then has none).
 */
#define PROG "adduser"
#include "useradm.h"

static char profile[] =
"PATH=:/bin:/usr/bin:/usr/games\nexport PATH\n";

static void usage()
{
  fprintf(stderr, "Usage: adduser [-n] [-u uid] [-g group] [-d home] [-s shell] [-c \"full name\"] name\n");
  exit(1);
}

int main(argc, argv)
int argc;
char *argv[];
{
  char *name, *group = "users", *home = 0, *shell = "/bin/sh", *full = "";
  char homebuf[32], prof[80], line[256], *p, *q;
  int i, fd, gid, uid = -1, nopw = 0;
  struct stat st;

  for (i = 1; i < argc && argv[i][0] == '-'; i++) {
	if (strcmp(argv[i], "-n") == 0) { nopw = 1; continue; }
	if (argv[i][1] == 0 || argv[i][2] != 0 || i + 1 >= argc) usage();
	switch (argv[i][1]) {
	    case 'u': uid = number(argv[++i], 32000);	break;
	    case 'g': group = argv[++i];		break;
	    case 'd': home = argv[++i];			break;
	    case 's': shell = argv[++i];		break;
	    case 'c': full = argv[++i];			break;
	    default:  usage();
	}
  }
  if (i != argc - 1) usage();
  name = argv[i];
  checkname(name);
  if (!home) { sprintf(homebuf, "/home/%s", name); home = homebuf; }
  if (strlen(home) > 60 || strlen(shell) > 60 || strlen(full) > 60)
	die("argument too long", (char *) 0);
  checkfield(home); checkfield(shell); checkfield(full);

  begin();
  load(GROUP);
  if ((p = find(group)) == (char *) 0) die("no such group (see addgroup)", group);
  gid = atoi(field(p, 2));
  load(PASSWD);
  if (find(name)) die("the user already exists", name);
  if (uid < 0) uid = newid(32000);
  else if (idused(uid)) die("uid in use", (char *) 0);

  if (home == homebuf && stat("/home", &st) < 0) mkdir("/home", 0755);
  if (stat(home, &st) < 0) {
	if (mkdir(home, 0755) < 0) die("cannot create", home);
	chown(home, uid, gid);
	sprintf(prof, "%s/.profile", home);
	if ((fd = creat(prof, 0644)) >= 0) {
		write(fd, profile, sizeof(profile) - 1);
		close(fd);
		chown(prof, uid, gid);
	}
  } else
	fprintf(stderr, "adduser: %s already exists, left as it is\n", home);

  sprintf(line, "%s::%d:%d:%s:%s:%s\n", name, uid, gid, full, home, shell);
  q = buf + strlen(buf);
  insert(q, line);
  store(PASSWD);
  end();
  printf("%s: uid %d, group %s (%d), home %s\n", name, uid, group, gid, home);
  if (nopw) exit(0);
  fflush(stdout);
  signal(SIGINT, SIG_DFL);
  signal(SIGQUIT, SIG_DFL);
  signal(SIGHUP, SIG_DFL);
  execl("/bin/passwd", "passwd", name, (char *) 0);
  execl("/usr/bin/passwd", "passwd", name, (char *) 0);
  fprintf(stderr, "adduser: cannot run passwd: %s has no password\n", name);
  exit(1);
}
