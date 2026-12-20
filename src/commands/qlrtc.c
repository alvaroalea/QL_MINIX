/* qlrtc - synchronise the Minix clock and the QL clock (Minix/QL)
 *
 *	qlrtc		show both clocks
 *	qlrtc -s	set the Minix clock from the QL clock
 *	qlrtc -w	write the Minix clock to the QL clock
 *
 * The QL clock is read and written through /dev/rtc (QDOS MT.RCLCK and
 * MT.SCLCK).  Minix reads the QL clock by itself at boot; -s is for
 * resynchronising later.  Only the superuser can use -s and -w.
 */
#include <sys/types.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

#define RTC	"/dev/rtc"

static void die(a, b)
char *a, *b;
{
  fprintf(stderr, "qlrtc: %s%s%s\n", a, b ? ": " : "", b ? b : "");
  exit(1);
}

static long ql_read()
{
  char buf[16];
  int fd, n;
  long t;
  char *p;

  if ((fd = open(RTC, O_RDONLY)) < 0) die("cannot open", RTC);
  n = read(fd, buf, sizeof(buf) - 1);
  close(fd);
  if (n <= 0) die("cannot read", RTC);
  buf[n] = 0;
  t = 0;
  for (p = buf; *p >= '0' && *p <= '9'; p++) t = t * 10 + (*p - '0');
  return(t);
}

static void ql_write(t)
long t;
{
  char buf[16], digits[16];
  int fd, n, len;

  n = 0;
  do { digits[n++] = '0' + (int) (t % 10); t /= 10; } while (t > 0);
  for (len = 0; n > 0; ) buf[len++] = digits[--n];
  buf[len++] = '\n';
  if ((fd = open(RTC, O_WRONLY)) < 0) die("cannot open", RTC);
  if (write(fd, buf, len) != len) die("cannot set the QL clock", (char *) NULL);
  close(fd);
}

int main(argc, argv)
int argc;
char *argv[];
{
  long t;

  if (argc == 1) {
	t = ql_read();
	printf("QL:    %s", ctime(&t));
	time(&t);
	printf("Minix: %s", ctime(&t));
	return(0);
  }
  if (argc != 2 || argv[1][0] != '-' || argv[1][2] != 0) {
	fprintf(stderr, "usage: qlrtc [-s | -w]\n");
	return(1);
  }
  switch (argv[1][1]) {
    case 's':
	t = ql_read();
	if (stime(&t) < 0) die("cannot set the Minix clock (superuser only)", (char *) NULL);
	break;
    case 'w':
	time(&t);
	ql_write(t);
	break;
    default:
	fprintf(stderr, "usage: qlrtc [-s | -w]\n");
	return(1);
  }
  return(0);
}
