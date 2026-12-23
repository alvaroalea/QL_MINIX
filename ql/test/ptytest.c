/* ptytest: runs sh on a pty slave (/dev/ttyp0) and drives it through the master (/dev/ptyp0),
 * with the select() of ql/mgr/compat.  Checks: output and echo, select timeout, FIONREAD,
 * ^C on the slave (setsid + control tty + signals), and EOF on the master after "exit".
 * Prints "ok name" / "FAIL name" lines and a final "ptytest done". */
#include <sys/types.h>
#include <sys/select.h>
#include <sys/time.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sgtty.h>
extern int ioctl(int, int, void *);

static int mfd;
static char out[1500];
static int olen;
static int eof;
static int fails;

static void check(char *name, int cond)
{
	printf("%s %s\n", cond ? "ok" : "FAIL", name);
	if (!cond) fails++;
}

/* read what comes until nothing arrives for 'sec' seconds (or EOF) */
static void drain(int sec)
{
	fd_set r;
	struct timeval tv;
	char buf[200];
	int n;

	for (;;) {
		FD_ZERO(&r);
		FD_SET(mfd, &r);
		tv.tv_sec = sec;
		tv.tv_usec = 0;
		if (select(mfd + 1, &r, 0, 0, &tv) <= 0) return;
		n = read(mfd, buf, sizeof(buf));
		if (n <= 0) { eof = 1; return; }
		if (olen + n < (int) sizeof(out) - 1) { memcpy(out + olen, buf, n); olen += n; out[olen] = 0; }
	}
}

static void send(char *s)
{
	write(mfd, s, strlen(s));
}

static void show(void)
{
	int i;

	printf("--- %d bytes: ", olen);
	for (i = 0; i < olen; i++)
		if (out[i] == '\r') printf("\\r");
		else if (out[i] == '\n') printf("\\n");
		else if (out[i] >= ' ') putchar(out[i]);
		else printf("^%c", out[i] + '@');
	printf("\n");
	fflush(stdout);
	olen = 0; out[0] = 0;
}

int main(int argc, char **argv)
{
	int pid, n, fd, i;
	fd_set r;
	struct timeval tv;

	mfd = open("/dev/ptyp0", O_RDWR);
	if (mfd < 0) { printf("FAIL open master\n"); return 1; }

	/* nothing to read yet: select times out, FIONREAD says 0 */
	FD_ZERO(&r); FD_SET(mfd, &r);
	tv.tv_sec = 1; tv.tv_usec = 0;
	check("select timeout on a quiet master", select(mfd + 1, &r, 0, 0, &tv) == 0);
	n = -1;
	ioctl(mfd, FIONREAD, (void *) &n);
	check("FIONREAD 0 on a quiet master", n == 0);

	pid = fork();
	if (pid == 0) {
		setsid();
		for (i = 0; i < 20; i++) close(i);	/* as MGR does: three separate opens of the slave */
		fd = open("/dev/ttyp0", O_RDWR);
		if (fd != 0) _exit(90);
		if (open("/dev/ttyp0", O_RDWR) != 1) _exit(92);
		if (open("/dev/ttyp0", O_RDWR) != 2) _exit(93);
		execl("/bin/sh", "sh", (char *) 0);
		_exit(91);
	}
	drain(2);			/* the prompt */
	show();
	
	send("echo hello pty\n");
	drain(2);
	check("hello pty output", strstr(out, "hello pty\r\n") != 0);
	show();

	send("ls /dev/ttyp0 /dev/ptyp0\n");
	drain(2);
	check("ls works", strstr(out, "/dev/ttyp0") != 0 && strstr(out, "/dev/ptyp0") != 0);
	show();

	send("sleep 100\n");
	drain(2);
	send("\177");		/* DEL = the interrupt character */
	drain(2);
	show();
	send("echo after-int\n");
	drain(3);
	check("DEL killed sleep, the shell is alive", strstr(out, "after-int\r\nafter-int\r\n") != 0 ||
		(strstr(out, "after-int\r\n") != 0 && strstr(strstr(out, "after-int\r\n") + 11, "after-int\r\n") != 0));
	show();

	/* FIONREAD with data waiting */
	send("echo fionread\n");
	sleep(2);
	n = 0;
	ioctl(mfd, FIONREAD, (void *) &n);
	check("FIONREAD counts waiting bytes", n > 0);
	drain(2);
	show();

	if (argc > 1) {		/* ptytest vi: a full screen editor on the slave (raw mode, termcap) */
		send("TERM=ansi80; export TERM\n");
		drain(1);
		olen = 0;
		send("elvis /tmp/vt\n");
		drain(4);
		check("editor draws on the pty", olen > 20 && strstr(out, "\033[") != 0);
		show();
		send("ihello from vi\033:wq\n");
		drain(4);
		show();
		send("cat /tmp/vt\n");
		drain(3);
		check("text typed into the editor was saved", strstr(out, "hello from vi\r\n") != 0);
		show();
	}
	send("exit\n");
	drain(3);
	show();
	check("EOF on the master after exit", eof);
	wait(&n);
	close(mfd);
	printf("ptytest done, %d failures\n", fails);
	return fails != 0;
}
