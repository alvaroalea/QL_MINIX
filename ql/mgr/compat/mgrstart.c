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
 * usage: mgrstart [mgr arguments]        (server /usr/bin/mgr; -s /etc/mgrrc is added unless -s or -x is given)
 */
#include <sys/types.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sgtty.h>
#include <errno.h>

#define SPAWN_REQ 14
#define SPAWN_REP 15
#define MAXREQ 1000

extern char **environ;
extern int waitpid();

static void reap(sig) int sig;
{
	while (waitpid(-1, (int *) 0, 1) > 0) ;
	signal(SIGALRM, reap);
	alarm(2);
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
	int n, a;
	long pid;

	signal(SIGALRM, reap);
	alarm(2);
	for (;;) {
		n = read(rq, (char *) &len, sizeof len);
		if (n < 0 && errno == EINTR) continue;
		if (n != sizeof len) _exit(0);		/* the server has gone */
		if (len <= 0 || len > MAXREQ) _exit(1);
		for (n = 0; n < len; ) {
			a = read(rq, buf + n, len - n);
			if (a < 0 && errno == EINTR) continue;
			if (a <= 0) _exit(1);
			n += a;
		}
		buf[len] = buf[len + 1] = 0;
		tty = buf;
		prog = tty + strlen(tty) + 1;
		for (a = 0, p = prog; *p && a < 39; p += strlen(p) + 1) argv[a++] = p;
		argv[a] = (char *) 0;
		alarm(0);
		pid = fork();
		if (pid == 0) child(tty, prog, argv);
		alarm(2);
		write(rp, (char *) &pid, sizeof pid);
	}
}

int main(argc, argv) int argc; char **argv;
{
	int rq[2], rp[2];
	char **av, env[32];
	static char *envp;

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
	execv("/usr/bin/mgr", av);
	perror("mgrstart: /usr/bin/mgr");
	return 1;
}
