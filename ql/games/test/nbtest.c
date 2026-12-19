/* non-blocking tty test: nbtest  -> prints a dot every ~second until a key is pressed (q quits) */
#include <fcntl.h>
#include <errno.h>
#include <sgtty.h>
#include <unistd.h>
#include <stdio.h>

int main()
{
	struct sgttyb t;
	char c;
	int n, ticks = 0, fl;

	ioctl(0, TIOCGETP, &t);
	t.sg_flags |= CBREAK; t.sg_flags &= ~ECHO;
	ioctl(0, TIOCSETP, &t);
	fl = fcntl(0, F_GETFL);
	fcntl(0, F_SETFL, fl | O_NONBLOCK);	/* the flag is shared with the parent shell: restore it on exit */
	for (;;) {
		n = read(0, &c, 1);
		if (n == 1) {
			printf("key %d\n", c);
			if (c == 'q') break;
		} else if (n < 0 && errno == EAGAIN) {
			if (++ticks % 20000 == 0) { printf("."); fflush(stdout); }
		} else { printf("read returned %d errno %d\n", n, errno); break; }
	}
	t.sg_flags &= ~CBREAK; t.sg_flags |= ECHO;
	fcntl(0, F_SETFL, fl);
	ioctl(0, TIOCSETP, &t);
	printf("done, polls=%d\n", ticks);
	return 0;
}
