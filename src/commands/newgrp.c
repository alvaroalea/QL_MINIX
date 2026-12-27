/* newgrp - start a shell with another group (Minix/QL), setuid root
 *
 *	newgrp [GROUP]		without GROUP: the login group
 *
 * Allowed for root, for the login group of the user and for the groups that
 * list the user in /etc/group.  The Minix sh replaces itself with newgrp, so
 * leaving the new shell ends the session.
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
  char name[32], shell[64];
  int uid, gid, i, ok;

  uid = getuid();
  if (argc > 2 || (pw = getpwuid(uid)) == (struct passwd *) 0) {
	fprintf(stderr, "Usage: newgrp [group]\n");
	exit(1);
  }
  strncpy(name, pw->pw_name, 31); name[31] = 0;
  strncpy(shell, pw->pw_shell[0] ? pw->pw_shell : "/bin/sh", 63); shell[63] = 0;
  gid = pw->pw_gid;
  if (argc == 2) {
	if ((gr = getgrnam(argv[1])) == (struct group *) 0) {
		fprintf(stderr, "newgrp: no such group\n");
		exit(1);
	}
	ok = uid == 0 || gr->gr_gid == gid;
	for (i = 0; !ok && gr->gr_mem[i]; i++) ok = strcmp(gr->gr_mem[i], name) == 0;
	if (!ok) {
		fprintf(stderr, "newgrp: sorry\n");
		exit(1);
	}
	gid = gr->gr_gid;
  }
  if (setgid(gid) < 0 || setuid(uid) < 0) {	/* never keep root */
	fprintf(stderr, "newgrp: cannot change the group\n");
	exit(1);
  }
  execl(shell, shell, "-i", (char *) 0);
  fprintf(stderr, "newgrp: no shell\n");
  exit(1);
}
