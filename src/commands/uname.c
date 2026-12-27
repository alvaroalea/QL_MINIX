/* uname - print the names of the running system (Minix/QL)
 *
 * Usage:	uname [-snrvmia]
 *
 *	-s system (default)	-n node		-r release
 *	-v version (date the system was built)	-m machine
 *	-i commit of the sources (+ = with changes)	-a all of them
 *
 * Nothing is compiled in here: uname(2) asks the system.
 */

#include <sys/types.h>
#include <sys/utsname.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

int main(argc, argv)
int argc;
char *argv[];
{
  static char letters[] = "snrvmi";	/* also the order of the output */
  struct utsname u;
  char *field[6], *p, *q;
  int i, any, want;			/* want: one bit per letter */

  want = 0;
  for (i = 1; i < argc; i++) {
	p = argv[i];
	if (*p++ != '-' || *p == 0) usage();
	for (; *p; p++) {
		if (*p == 'a')
			want = 077;
		else if ((q = strchr(letters, *p)) != NULL)
			want |= 1 << (int) (q - letters);
		else
			usage();
	}
  }
  if (want == 0) want = 1;

  if (uname(&u) < 0) {
	perror("uname");
	exit(1);
  }
  field[0] = u.sysname;
  field[1] = u.nodename;
  field[2] = u.release;
  field[3] = u.version;
  field[4] = u.machine;
  field[5] = u.idnumber;
  any = 0;
  for (i = 0; i < 6; i++)
	if (want & (1 << i)) {
		if (any++) printf(" ");
		printf("%s", field[i]);
	}
  printf("\n");
  exit(0);
}

usage()
{
  fprintf(stderr, "Usage: uname [-snrvmia]\n");
  exit(1);
}
