/* select() for Minix/QL.  Minix 1.5 has no select: a descriptor is "readable" when
 * ioctl(fd, FIONREAD) says there is something to read (ttys, pty masters and slaves, and
 * /dev/mouse answer it; a pty master also answers 1 when the slave is gone, so that read
 * gives EOF).  Descriptors that cannot answer (files, pipes) count as always ready, and
 * every descriptor is writable.  The wait is a busy poll of the descriptors (a sleep of
 * less than a second does not exist in Minix 1.5), timed in CPU ticks. */
#include <sys/types.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sgtty.h>
#include <sys/select.h>

extern int ioctl(int, int, void *);

/* the process' own CPU ticks (50 Hz): times() has no real time in Minix 1.5, and they advance while we poll */
static long ticks(void)
{
	struct tms t;

	times(&t);
	return (long) t.tms_utime + (long) t.tms_stime;
}

static int readable(int fd)
{
	int n = 0;

	if (ioctl(fd, FIONREAD, (void *) &n) < 0) return 1;
	return n > 0;
}

int select(int nfds, fd_set *rd, fd_set *wr, fd_set *ex, struct timeval *tv)
{
	long t0 = 0, limit = -1;
	fd_set in, out;
	int fd, n;

	if (nfds > FD_SETSIZE) nfds = FD_SETSIZE;
	if (tv) {
		limit = (tv->tv_sec * 1000000L + tv->tv_usec) * 50L / 1000000L;	/* ticks */
		if (limit == 0 && (tv->tv_sec || tv->tv_usec)) limit = 1;
		t0 = ticks();
	}
	FD_ZERO(&in);
	if (rd) in = *rd;
	for (;;) {
		n = 0;
		FD_ZERO(&out);
		for (fd = 0; fd < nfds; fd++)
			if (FD_ISSET(fd, &in) && readable(fd)) { FD_SET(fd, &out); n++; }
		if (wr)
			for (fd = 0; fd < nfds; fd++) if (FD_ISSET(fd, wr)) n++;
		if (n > 0 || limit == 0) break;
		if (limit > 0) {
			if (ticks() - t0 >= limit) break;
		}
	}
	if (rd) *rd = out;
	if (ex) FD_ZERO(ex);
	return n;
}
