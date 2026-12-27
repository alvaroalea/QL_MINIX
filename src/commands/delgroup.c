/* delgroup - remove a group, or a user from a group (Minix/QL)
 *
 *	delgroup GROUP
 *	delgroup USER GROUP
 */
#define PROG "delgroup"
#include "useradm.h"

int main(argc, argv)
int argc;
char *argv[];
{
  char *p, *group;
  int gid;

  if ((argc != 2 && argc != 3) || argv[1][0] == '-') {
	fprintf(stderr, "Usage: delgroup [user] group\n");
	exit(1);
  }
  group = argv[argc - 1];
  begin();
  load(GROUP);
  if ((p = find(group)) == (char *) 0) die("no such group", group);
  if (argc == 3) {
	if (!unmember(p, argv[1])) die("not in that group", argv[1]);
  } else {
	gid = atoi(field(p, 2));
	load(PASSWD);
	for (p = buf; *p; p++) {
		if (atoi(field(p, 3)) == gid) die("it is the login group of some user", group);
		if ((p = strchr(p, '\n')) == (char *) 0) break;
	}
	load(GROUP);
	p = find(group);
	cut(p, (int) (strchr(p, '\n') - p) + 1);
  }
  store(GROUP);
  end();
  exit(0);
}
