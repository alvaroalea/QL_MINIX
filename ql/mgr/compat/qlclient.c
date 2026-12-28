/* What the MGR clients (not the server) need from BSD and Minix 1.5 lacks, see the end of qlcompat.h.
 *
 * signal(): the handler stays installed.  Minix goes back to the default action (death) when a
 *	signal is caught, and many clients never install the handler again.
 * fgets(), getc(): a read that a signal interrupts is started again.  stdio of Minix marks the
 *	file with an error for ever, so a client with an alarm (a clock) would never read again.
 * setitimer(): Minix only has alarm(), in seconds.  A helper, /usr/mgr/itimer, sends the
 *	SIGALRMs.  It is a program and not only a fork because, without an MMU, the memory of
 *	parent and child is copied at each switch between them until one does an exec. */
#include <sys/types.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#undef signal
#undef fgets
#undef getc
#undef getchar

typedef void (*handler)();
#define NSIGS 17
static handler table[NSIGS];

static void catcher(int sig)
{
	signal(sig, catcher);
	if (table[sig]) (*table[sig])(sig);
}

handler ql_signal(int sig, handler f)
{
	handler old;

	if (sig < 1 || sig >= NSIGS) return SIG_DFL;	/* SIGCHLD, SIGTSTP...: Minix has none */
	if (f == SIG_DFL || f == SIG_IGN) {
		old = signal(sig, f);
		return old == catcher ? table[sig] : old;
	}
	old = table[sig];
	table[sig] = f;
	f = signal(sig, catcher);
	return f == catcher ? old : f;
}

int ql_getc(FILE *fp)
{
	int c;

	for (;;) {
		errno = 0;
		c = fgetc(fp);
		if (c != EOF || !ferror(fp) || errno != EINTR) return c;
		clearerr(fp);
	}
}

char *ql_fgets(char *s, int n, FILE *fp)
{
	char *p = s;
	int c = EOF;

	while (--n > 0 && (c = ql_getc(fp)) != EOF) {
		*p++ = c;
		if (c == '\n') break;
	}
	if (c == EOF && p == s) return (char *) 0;
	*p = 0;
	return s;
}

static int helper;

static long ticks(struct timeval *t)
{
	long n = t->tv_sec * 50 + (t->tv_usec + 19999L) / 20000L;

	return n > 0x7FFF ? 0x7FFFL : n;
}

int setitimer(int which, struct itimerval *val, struct itimerval *old)
{
	char pid[12], first[12], every[12];
	int r;

	if (which != ITIMER_REAL) return -1;
	if (helper > 0) {
		kill(helper, SIGKILL);
		while ((r = wait((int *) 0)) != helper && (r > 0 || errno == EINTR)) ;
		helper = 0;
	}
	if (ticks(&val->it_value) == 0) return 0;
	sprintf(pid, "%d", getpid());
	sprintf(first, "%ld", ticks(&val->it_value));
	sprintf(every, "%ld", ticks(&val->it_interval));
	if ((helper = fork()) == 0) {
		signal(SIGALRM, SIG_DFL);
		execl("/usr/mgr/itimer", "itimer", pid, first, every, (char *) 0);
		_exit(1);
	}
	return helper < 0 ? -1 : 0;
}

/* there is no truncate in Minix 1.5: snap writes its file again and only one that gets smaller has rubbish at the end */
int ftruncate(int fd, long len) { return 0; }
int nice(int n) { return 0; }

/* BSD: current directory (the caller gives at least 1024 bytes) */
char *getwd(char *buf)
{
	extern char *getcwd();

	return getcwd(buf, 1024);
}
