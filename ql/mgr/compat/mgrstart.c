/* mgrstart -- launcher and window-process spawner for MGR on Minix/QL.
 *
 * Minix has no MMU, so fork() copies the whole process.  The MGR server is big
 * (250 KB with its heap) and forking it once per window would need twice that
 * much memory.  Instead this small program forks first (cheap), the child stays
 * as a spawner that starts the window shells on request, and the parent execs
 * the real server, which talks to the spawner over two pipes (fds SPAWN_REQ,
 * SPAWN_REP, announced in $MGRSPAWN).
 *
 *   request  (server -> spawner): short len; then len bytes: tty\0 prog\0 arg1\0 ... \0\0
 *   reply    (spawner -> server): long pid (< 0: failure)
 *
 * There are two servers: /usr/mgr/mgr.big, with a big heap (more and bigger windows), is used
 * when there is memory for it and for the programs: when /usr/mgr/memprobe can be run.
 *
 * usage: mgrstart [mgr arguments]        (server /usr/bin/mgr or mgr.big; -s /etc/mgrrc is added unless -s or -x is given)
 */
#include <sys/types.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sgtty.h>
#include <errno.h>
#include <utmp.h>

#define SPAWN_REQ 14
#define SPAWN_REP 15
#define MAXREQ 1000

extern char **environ;
extern int waitpid();

/* The windows run /bin/login, which enters the user in utmp and wtmp, but init does
 * not know them: record here the logout of process pid, or of every window if pid is 0. */
static void logout(pid) int pid;
{
	struct utmp u;
	long pos;
	int fd, fw;

	if ((fd = open(UTMP, O_RDWR)) < 0) return;
	for (pos = 0; lseek(fd, pos, SEEK_SET) >= 0 &&
	     read(fd, (char *) &u, sizeof u) == sizeof u; pos += sizeof u) {
		if (u.ut_type != USER_PROCESS || strncmp(u.ut_line, "ttyp", 4)) continue;
		if (pid && u.ut_pid != pid) continue;
		memset(u.ut_user, 0, sizeof u.ut_user);
		u.ut_pid = 0;
		u.ut_type = DEAD_PROCESS;
		u.ut_time = time((time_t *) 0);
		lseek(fd, pos, SEEK_SET);
		write(fd, (char *) &u, sizeof u);
		if ((fw = open(WTMP, O_WRONLY)) >= 0) {
			lseek(fw, 0L, SEEK_END);
			write(fw, (char *) &u, sizeof u);
			close(fw);
		}
	}
	close(fd);
}

static void wakeup(sig) int sig;
{
}

/* Read n bytes of a request.  A signal does not interrupt a process blocked in a pipe
 * read (do_unpause in fs/pipe.c), so the pipe is read without blocking and the windows
 * that have ended are collected while there is nothing in it. */
static int get(fd, buf, n) int fd; char *buf; int n;
{
	int got, r, pid;

	for (got = 0; got < n; ) {
		r = read(fd, buf + got, n - got);
		if (r == 0) break;
		if (r > 0) { got += r; continue; }
		if (errno != EAGAIN && errno != EINTR) return -1;
		while ((pid = waitpid(-1, (int *) 0, 1)) > 0) logout(pid);
		signal(SIGALRM, wakeup);
		alarm(0x8000 | 10);		/* sleep 10 ticks (see mm/signal.c) */
	}
	return got;
}

static void child(tty, prog, argv) char *tty, *prog; char **argv;
{
	struct sgttyb sg;
	int i;

	for (i = 1; i <= 16; i++) signal(i, SIG_DFL);
	for (i = 0; i < 20; i++) close(i);
	setsid();
	if (open(tty, O_RDWR) != 0) _exit(1);
	if (open(tty, O_RDWR) != 1) _exit(1);
	if (open(tty, O_RDWR) != 2) _exit(1);
	ioctl(0, TIOCGETP, &sg);
	sg.sg_flags = ECHO | CRMOD | BITS8;
	ioctl(0, TIOCSETP, &sg);
	putenv("TERM=mgr");
	execve(prog, argv, environ);
	_exit(1);
}

static void spawner(rq, rp) int rq, rp;
{
	static char buf[MAXREQ + 2];
	short len;
	char *argv[40], *p, *tty, *prog;
	int a;
	long pid;

	fcntl(rq, F_SETFL, O_NONBLOCK);
	for (;;) {
		if (get(rq, (char *) &len, sizeof len) != sizeof len) break;	/* the server has gone */
		if (len <= 0 || len > MAXREQ || get(rq, buf, len) != len) break;
		buf[len] = buf[len + 1] = 0;
		tty = buf;
		prog = tty + strlen(tty) + 1;
		for (a = 0, p = prog; *p && a < 39; p += strlen(p) + 1) argv[a++] = p;
		argv[a] = (char *) 0;
		pid = fork();
		if (pid == 0) child(tty, prog, argv);
		write(rp, (char *) &pid, sizeof pid);
	}
	logout(0);
	_exit(0);
}

/* Is there a lot of memory? */
static int roomy()
{
	int pid, st = -1;

	if ((pid = fork()) == 0) {
		execl("/usr/mgr/memprobe", "memprobe", (char *) 0);
		_exit(1);
	}
	if (pid < 0) return 0;
	while (wait(&st) != pid) ;
	return st == 0;
}

int main(argc, argv) int argc; char **argv;
{
	int rq[2], rp[2];
	char **av, env[32];
	int big = roomy();

	if (pipe(rq) < 0 || pipe(rp) < 0) { perror("mgrstart: pipe"); exit(1); }
	switch (fork()) {
	case -1: perror("mgrstart: fork"); exit(1);
	case 0:
		close(rq[1]); close(rp[0]);
		spawner(rq[0], rp[1]);
		_exit(0);
	}
	close(rq[0]); close(rp[1]);
	dup2(rq[1], SPAWN_REQ); dup2(rp[0], SPAWN_REP);
	close(rq[1]); close(rp[0]);
	putenv("MGRSPAWN=1");
	if (!getenv("HOME")) putenv("HOME=/");
	av = argv;
	argv[0] = "mgr";
	{				/* no -s (startup file) or -x: the one of this system */
		static char *def[40];
		int i, has = 0, n = 0;

		for (i = 1; i < argc; i++)
			if (argv[i][0] == '-' && (argv[i][1] == 's' || argv[i][1] == 'x')) has = 1;
		if (!has && argc < 36) {
			def[n++] = "mgr";
			for (i = 1; i < argc; i++) def[n++] = argv[i];
			def[n++] = "-s"; def[n++] = "/etc/mgrrc"; def[n] = (char *) 0;
			av = def;
		}
	}
	if (big) execv("/usr/mgr/mgr.big", av);
	execv("/usr/bin/mgr", av);
	perror("mgrstart: /usr/bin/mgr");
	return 1;
}
