/* addgroup - add a group, or a user to a group (Minix/QL)
 *
 *	addgroup [-g gid] GROUP		new group (first free gid from 100)
 *	addgroup USER GROUP		USER may use GROUP (with newgrp)
 */
#define PROG "addgroup"
#include "useradm.h"

int main(argc, argv)
int argc;
char *argv[];
{
  char line[80], *p, *user = 0, *group;
  int gid = -1;

  if (argc == 4 && strcmp(argv[1], "-g") == 0) gid = number(argv[2], 255);
  else if (argc == 3 && argv[1][0] != '-') user = argv[1];
  else if (argc != 2 || argv[1][0] == '-') {
	fprintf(stderr, "Usage: addgroup [-g gid] group\n       addgroup user group\n");
	exit(1);
  }
  group = argv[argc - 1];
  begin();
  if (user) {
	load(PASSWD);
	if (!find(user)) die("no such user", user);
	load(GROUP);
	if ((p = find(group)) == (char *) 0) die("no such group", group);
	if (member(p, user)) die("already in that group", user);
	sprintf(line, "%s%s", *field(p, 3) == '\n' ? "" : ",", user);
	insert(strchr(p, '\n'), line);
  } else {
	checkname(group);
	load(GROUP);
	if (find(group)) die("the group already exists", group);
	if (gid < 0) gid = newid(255);
	else if (idused(gid)) die("gid in use", argv[2]);
	sprintf(line, "%s::%d:\n", group, gid);
	insert(buf + strlen(buf), line);
	printf("%s: gid %d\n", group, gid);
  }
  store(GROUP);
  end();
  exit(0);
}
