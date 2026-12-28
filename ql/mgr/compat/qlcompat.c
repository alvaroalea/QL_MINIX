/* What MGR needs and Minix 1.5 lacks (see qlcompat.h).  Most are stubs. */
#include <sys/types.h>
#include <sys/times.h>
#include <signal.h>
#include <unistd.h>

int qlstrcasecmp(const char *a, const char *b)
{
	int x, y;

	for (;;) {
		x = (unsigned char) *a++; y = (unsigned char) *b++;
		if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
		if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
		if (x != y || x == 0) return x - y;
	}
}

/* sleep in clock ticks (1/50 s): alarm(0x8000 | n) is the call added to MM for this; it sets the
 * alarm and pauses in one step.  SIGALRM needs a handler or the process would be killed. */
static void tick_nop(int sig) { }

void ql_sleep_ticks(int n)
{
	void (*old)() = signal(SIGALRM, tick_nop);	/* Minix 1.5 resets a handler to the default when it has run */
	if (n < 1) n = 1;
	if (n > 0x7FFF) n = 0x7FFF;
	alarm(0x8000U | (unsigned) n);
	if (old != SIG_DFL && old != tick_nop) signal(SIGALRM, old);	/* a client with its own alarm */
}

void usleep(unsigned long us)
{
	long n = (long) ((us * 50UL + 999999UL) / 1000000UL);

	while (n > 0) { int k = n > 0x7FFF ? 0x7FFF : (int) n; ql_sleep_ticks(k); n -= k; }
}

/* MM (changed for MGR) signals the group of -pid; SIGSTOP/SIGCONT do not exist */
int killpg(int pgrp, int sig)
{
	if (sig < 1 || sig > 16 || pgrp <= 1) return 0;
	return kill(-pgrp, sig);
}

int getdtablesize(void) { return 20; }
int gethostname(char *n, int len) { n[0] = 'q'; n[1] = 'l'; n[2] = 0; return 0; }
int setreuid(int r, int e) { return 0; }
int setregid(int r, int e) { return 0; }
int fchmod(int fd, int m) { return 0; }
int fchown(int fd, int u, int g) { return 0; }
/* putenv: replace or append "NAME=value" (the string is kept, not copied) */
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
extern char **environ;
int putenv(char *s)
{
	char **e, **n;
	int len = 0, cnt = 0;

	while (s[len] && s[len] != '=') len++;
	for (e = environ; e && *e; e++, cnt++)
		if (strncmp(*e, s, len) == 0 && (*e)[len] == '=') { *e = s; return 0; }
	n = (char **) malloc((cnt + 2) * sizeof(char *));
	if (!n) return -1;
	for (cnt = 0; environ && environ[cnt]; cnt++) n[cnt] = environ[cnt];
	n[cnt] = s;
	n[cnt + 1] = 0;
	environ = n;
	return 0;
}
int vfork(void) { return fork(); }

/* setvbuf: Minix 1.5 only has setbuf (full buffering with a BUFSIZ buffer, or none) */
#ifndef _IONBF
#define _IONBF 2
#endif
int setvbuf(FILE *fp, char *buf, int mode, size_t size)
{
	if (mode == _IONBF) setbuf(fp, (char *) 0);
	else if (buf) setbuf(fp, buf);
	return 0;
}

/* random()/srandom(): the Minix libc has only rand() (15 bits) */
static long ql_seed = 1;
void srandom(seed) unsigned seed; { ql_seed = seed; }
long random()
{
  ql_seed = ql_seed * 1103515245L + 12345L;
  return (ql_seed >> 8) & 0x7FFFFFL;
}
