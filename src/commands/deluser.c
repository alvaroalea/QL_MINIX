/* deluser - remove a user (Minix/QL)
 *
 *	deluser [-r] NAME	-r: remove the home directory too
 */
#define PROG "deluser"
#include "useradm.h"

int main(argc, argv)
int argc;
char *argv[];
{
  char *name, *p, *q, home[80];
  int i, uid, rflag = 0;
  struct stat st;

  if (argc == 3 && strcmp(argv[1], "-r") == 0) rflag = 1;
  else if (argc != 2 || argv[1][0] == '-') {
	fprintf(stderr, "Usage: deluser [-r] name\n");
	exit(1);
  }
  name = argv[argc - 1];
  begin();
  load(PASSWD);
  if ((p = find(name)) == (char *) 0) die("no such user", name);
  uid = atoi(field(p, 2));
  if (uid == 0) die("not a super-user", name);
  q = field(p, 5);
  for (i = 0; i < 79 && *q != ':' && *q != '\n' && *q; i++) home[i] = *q++;
  home[i] = 0;
  cut(p, (int) (strchr(p, '\n') - p) + 1);
  store(PASSWD);

  load(GROUP);
  for (p = buf, i = 0; *p; p++) {
	i += unmember(p, name);
	if ((p = strchr(p, '\n')) == (char *) 0) break;
  }
  if (i) store(GROUP);
  end();

  if (rflag) {
	/* only a directory of that user, never a system one */
	if (stat(home, &st) < 0 || (st.st_mode & S_IFMT) != S_IFDIR ||
	    st.st_uid != uid || home[0] != '/') {
		fprintf(stderr, "deluser: %s is not a directory of %s, not removed\n", home, name);
		exit(1);
	}
	execl("/bin/rm", "rm", "-rf", home, (char *) 0);
	fprintf(stderr, "deluser: cannot run rm\n");
	exit(1);
  }
  exit(0);
}
