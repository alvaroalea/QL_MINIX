/* shutdown - get the disks ready to switch off or reset (Minix/QL)
 *
 *	shutdown	write everything to the disks
 *	shutdown -f	(fast) also make /etc/nofsck: the next boot skips fsck
 *
 * The file system keeps modified blocks in memory until a sync, and the QDOS
 * files behind /dev/fmN are flushed about one second after the last write
 * (FLUSH_TICKS in kernel/qlio.c).  Write everything, wait for both and say so.
 * Nothing is killed: Enter goes back to the shell.  /etc/nofsck is then
 * removed, because the disks are no longer in the state that it promises.
 */
#include <signal.h>

#define NOFSCK	"/etc/nofsck"	/* /etc/rc removes it and skips fsck */
#define WAIT	3		/* seconds, more than FLUSH_TICKS */

static char usage[] = "Usage: shutdown [-f]\n";
static char cannot[] = "shutdown: cannot create /etc/nofsck\n";
static char wmsg[] = "Writing the disks...\n";
static char done[] = "You can switch off or reset now (Enter: go on using Minix)\n";

main(argc, argv)
int argc;
char *argv[];
{
  int fd, fast;
  char c;

  fast = 0;
  if (argc == 2 && strcmp(argv[1], "-f") == 0) fast = 1;
  else if (argc != 1) {
	write(2, usage, sizeof(usage) - 1);
	exit(2);
  }

  signal(SIGINT, SIG_IGN);
  signal(SIGQUIT, SIG_IGN);
  write(1, wmsg, sizeof(wmsg) - 1);
  sync();
  sleep(WAIT);
  if (fast) {		/* only when all the rest is on the disk */
	if ((fd = creat(NOFSCK, 0600)) < 0) {
		write(2, cannot, sizeof(cannot) - 1);
		exit(1);
	}
	close(fd);
  }
  sync();
  sleep(WAIT);
  write(1, done, sizeof(done) - 1);
  while (read(0, &c, 1) == 1 && c != '\n') ;
  if (fast) {
	unlink(NOFSCK);
	sync();
  }
  exit(0);
}
