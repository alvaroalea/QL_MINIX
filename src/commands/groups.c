/* groups - show the groups of a user (Minix/QL)
 *
 *	groups [NAME]
 *
 * The first one is the login group (without NAME: the group in use); the
 * others are those whose list in /etc/group has the user: use them with
 * newgrp, as a Minix process has only one group.
 */
#include <sys/types.h>
#include <pwd.h>
#include <grp.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

int main(argc, argv)
int argc;
char *argv[];
{
  struct passwd *pw;
  struct group *gr;
  char name[32];
  int gid, i;

  if (argc > 2) {
	fprintf(stderr, "Usage: groups [name]\n");
	exit(1);
  }
  pw = argc == 2 ? getpwnam(argv[1]) : getpwuid(getuid());
  if (pw == (struct passwd *) 0) {
	fprintf(stderr, "groups: unknown user\n");
	exit(1);
  }
  strncpy(name, pw->pw_name, 31);
  name[31] = 0;
  gid = argc == 2 ? pw->pw_gid : getgid();

  if ((gr = getgrgid(gid)) != (struct group *) 0) printf("%s", gr->gr_name);
  else printf("%d", gid);
  setgrent();
  while ((gr = getgrent()) != (struct group *) 0) {
	if (gr->gr_gid == gid) continue;
	for (i = 0; gr->gr_mem[i]; i++)
		if (strcmp(gr->gr_mem[i], name) == 0) {
			printf(" %s", gr->gr_name);
			break;
		}
  }
  endgrent();
  printf("\n");
  exit(0);
}
