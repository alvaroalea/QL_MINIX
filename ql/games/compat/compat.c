/* Small compatibility library for the BSD games (err.h, random, strlcpy). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include "err.h"
#define COMPAT_PLAIN_PRINTF
#include "compat.h"

static void vmsg(const char *pre, const char *fmt, va_list ap, int e)
{
	fprintf(stderr, "%s", pre);
	if (fmt) { vfprintf(stderr, fmt, ap); if (e) fprintf(stderr, ": "); }
	if (e) fprintf(stderr, "%s", strerror(errno));
	fprintf(stderr, "\n");
}
void err(int c, const char *fmt, ...) { va_list ap; va_start(ap, fmt); vmsg("", fmt, ap, 1); va_end(ap); exit(c); }
void errx(int c, const char *fmt, ...) { va_list ap; va_start(ap, fmt); vmsg("", fmt, ap, 0); va_end(ap); exit(c); }
void warn(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vmsg("", fmt, ap, 1); va_end(ap); }
void warnx(const char *fmt, ...) { va_list ap; va_start(ap, fmt); vmsg("", fmt, ap, 0); va_end(ap); }

/* portable 32-bit generator; adventure's data file is encrypted with it, so the
   host-side `setup` must use this same code (see build_games.sh) */
static unsigned long rseed = 1;
void srandom(long s) { rseed = (unsigned long)s & 0xffffffffUL; }
long random(void)
{
	rseed = (rseed * 1103515245UL + 12345UL) & 0xffffffffUL;
	return (long)((rseed >> 16) & 0x7fff) | ((long)((rseed >> 8) & 0xff) << 15);
}

unsigned strlcpy(char *d, const char *s, unsigned n)
{
	unsigned l = strlen(s);
	if (n) { unsigned c = l >= n ? n - 1 : l; memcpy(d, s, c); d[c] = 0; }
	return l;
}

/* libc has vsprintf (which calls vfprintf) but no vfprintf/vprintf */
int vfprintf(FILE *f, const char *fmt, void *ap)
{
	_doprintf(f, fmt, ap);
	return 0;
}
int vprintf(const char *fmt, void *ap) { return vfprintf(stdout, fmt, ap); }

int setregid(int r, int e) { return 0; }
int setreuid(int r, int e) { return 0; }

/* Minix has sleep() (whole seconds) and a finer timer only in the QL port (usleep below; 50 Hz) */
#include <sys/times.h>
#define QL_HZ 50
/* times() returns nothing useful in Minix 1.5 (0): use the process' own CPU ticks, which advance while it spins */
static long ticks() { struct tms t; times(&t); return (long) t.tms_utime + (long) t.tms_stime; }
/* alarm(0x8000 | n) sleeps n clock ticks (src/mm/signal.c); a loop on ticks() may never end: the time
 * spent in the calls belongs to FS, not to the process.  SIGALRM needs a handler, or it would kill us. */
#include <signal.h>
static void tick_nop(int sig) { }
int usleep(unsigned long us)
{
	long n = (long) ((us * QL_HZ + 999999UL) / 1000000UL);
	void (*old)() = signal(SIGALRM, tick_nop);	/* back to the default when it has run */

	while (n > 0) {
		int k = n > 0x7FFF ? 0x7FFF : (int) n;
		signal(SIGALRM, tick_nop);
		alarm(0x8000U | (unsigned) k);
		n -= k;
	}
	signal(SIGALRM, old);
	return 0;
}

#include <time.h>
#include <sys/utsname.h>
#include <sys/time.h>
int gettimeofday(struct timeval *tv, struct timezone *tz)
{
	/* sub-second part from the tick counter, synchronised to the wall clock at the first call */
	static long t0, k0;
	long k, el;
	if (t0 == 0) { t0 = time((time_t *) 0); k0 = ticks(); }
	k = ticks();
	el = k - k0;
	if (tv) { tv->tv_sec = t0 + el / QL_HZ; tv->tv_usec = (el % QL_HZ) * (1000000L / QL_HZ); }
	return 0;
}

unsigned strftime(char *s, unsigned max, const char *f, const struct tm *t)
{
	static const char *wd[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
	static const char *mo[] = {"January", "February", "March", "April", "May", "June", "July", "August",
		"September", "October", "November", "December"};
	char tmp[64], *o = s;
	const char *p;
	unsigned n = 0;
	for (; *f; f++) {
		if (*f != '%') { tmp[0] = *f; tmp[1] = 0; }
		else switch (*++f) {
		case 'a': sprintf(tmp, "%.3s", wd[t->tm_wday]); break;
		case 'A': sprintf(tmp, "%s", wd[t->tm_wday]); break;
		case 'b': case 'h': sprintf(tmp, "%.3s", mo[t->tm_mon]); break;
		case 'B': sprintf(tmp, "%s", mo[t->tm_mon]); break;
		case 'd': sprintf(tmp, "%02d", t->tm_mday); break;
		case 'e': sprintf(tmp, "%2d", t->tm_mday); break;
		case 'H': sprintf(tmp, "%02d", t->tm_hour); break;
		case 'I': sprintf(tmp, "%02d", t->tm_hour % 12 ? t->tm_hour % 12 : 12); break;
		case 'j': sprintf(tmp, "%03d", t->tm_yday + 1); break;
		case 'm': sprintf(tmp, "%02d", t->tm_mon + 1); break;
		case 'M': sprintf(tmp, "%02d", t->tm_min); break;
		case 'p': sprintf(tmp, "%s", t->tm_hour < 12 ? "AM" : "PM"); break;
		case 'S': sprintf(tmp, "%02d", t->tm_sec); break;
		case 'y': sprintf(tmp, "%02d", t->tm_year % 100); break;
		case 'Y': sprintf(tmp, "%d", t->tm_year + 1900); break;
		case 'Z': sprintf(tmp, "GMT"); break;
		case 'T': sprintf(tmp, "%02d:%02d:%02d", t->tm_hour, t->tm_min, t->tm_sec); break;
		case '%': sprintf(tmp, "%%"); break;
		default: tmp[0] = '%'; tmp[1] = *f; tmp[2] = 0;
		}
		for (p = tmp; *p; p++) { if (n + 1 >= max) { if (max) *o = 0; return 0; } *o++ = *p; n++; }
	}
	if (max) *o = 0;
	return n;
}

/* ---- BSD odds and ends ---- */
#include <ctype.h>
#include <sys/wait.h>
char *__progname = "game";
const char *getprogname(void) { return __progname; }
int isblank(int c) { return c == ' ' || c == '\t'; }

int waitpid(int pid, int *status, int options)
{
	int r, st;
	do r = wait(&st); while (r != pid && r != -1 && pid > 0);
	if (status) *status = st;
	return r;
}

/* the Minix tolower macro uses one global temporary: two calls in one expression break, so no macro here */
static int lc(int c) { return (c >= 'A' && c <= 'Z') ? c + 'a' - 'A' : c; }
int strcasecmp(const char *a, const char *b)
{
	while (*a && lc((unsigned char) *a) == lc((unsigned char) *b)) { a++; b++; }
	return lc((unsigned char) *a) - lc((unsigned char) *b);
}
int strncasecmp(const char *a, const char *b, unsigned n)
{
	while (n && *a && lc((unsigned char) *a) == lc((unsigned char) *b)) { a++; b++; n--; }
	return n ? lc((unsigned char) *a) - lc((unsigned char) *b) : 0;
}

double strtod(const char *s, char **end)
{
	const char *p = s;
	if (*p == '-' || *p == '+') p++;
	while (*p >= '0' && *p <= '9') p++;
	if (*p == '.') { p++; while (*p >= '0' && *p <= '9') p++; }
	if ((*p == 'e' || *p == 'E') && (p[1] >= '0' && p[1] <= '9' || ((p[1] == '-' || p[1] == '+') && p[2] >= '0' && p[2] <= '9'))) {
		p += 2;
		while (*p >= '0' && *p <= '9') p++;
	}
	if (end) *end = (char *) (p == s ? s : p);
	return atof(s);
}

/* fgetln: next line of f (not NUL terminated, includes the newline); the buffer is reused */
char *fgetln(FILE *f, unsigned *len)
{
	static char *buf;
	static unsigned size;
	unsigned n = 0;
	int c;
	while ((c = getc(f)) != EOF) {
		if (n + 1 >= size) {
			size = size ? size * 2 : 128;
			buf = (char *) realloc(buf, size);
			if (buf == 0) { size = 0; return 0; }
		}
		buf[n++] = c;
		if (c == '\n') break;
	}
	if (n == 0) return 0;
	*len = n;
	return buf;
}

int ql_vsnprintf(char *b, unsigned n, const char *fmt, void *ap)
{
	char tmp[512];
	int l = ql_vsprintf(tmp, fmt, ap);
	if (n) { unsigned c = (unsigned) l >= n ? n - 1 : l; memcpy(b, tmp, c); b[c] = 0; }
	return l;
}
int ql_snprintf(char *b, unsigned n, const char *fmt, ...)
{
	va_list ap; int l;
	va_start(ap, fmt); l = ql_vsnprintf(b, n, fmt, ap); va_end(ap);
	return l;
}

/* atc: lex wants yywrap, the score file code wants uname and ftruncate (the file only ever grows here) */
int yywrap() { return 1; }
int uname(struct utsname *u) { strcpy(u->nodename, "minix"); return 0; }
int ftruncate(int fd, long len) { return 0; }

#include <sys/uio.h>
int readv(int fd, struct iovec *iov, int n)
{
	int i, r, total = 0;
	for (i = 0; i < n; i++) {
		r = read(fd, iov[i].iov_base, iov[i].iov_len);
		if (r < 0) return -1;
		total += r;
		if (r < iov[i].iov_len) break;
	}
	return total;
}
int writev(int fd, struct iovec *iov, int n)
{
	int i, r, total = 0;
	for (i = 0; i < n; i++) {
		r = write(fd, iov[i].iov_base, iov[i].iov_len);
		if (r < 0) return -1;
		total += r;
		if (r < iov[i].iov_len) break;
	}
	return total;
}

/* signal masks do not exist: battlestar only blocks signals around its fly screen */
int setvbuf(FILE *f, char *buf, int mode, size_t size) { return 0; }
char *strdup(const char *s) { char *p = (char *) malloc(strlen(s) + 1); if (p) strcpy(p, s); return p; }
int sigemptyset(long *s) { *s = 0; return 0; }
int sigaddset(long *s, int sig) { return 0; }
int sigprocmask(int how, long *s, long *o) { return 0; }

/* poll() for one descriptor (stdin) without poll/select: peek with a non-blocking read and keep the byte for ql_read() */
#include <fcntl.h>
#include <sys/poll.h>
static int pushed = -1;
int poll(struct pollfd *fds, unsigned long n, int timeout)
{
	long end = ticks() + (long) timeout * QL_HZ / 1000;
	int fl, r;
	char c;
	if (n != 1 || fds[0].fd != 0) return -1;
	fds[0].revents = 0;
	fl = fcntl(0, F_GETFL);
	fcntl(0, F_SETFL, fl | O_NONBLOCK);
	for (;;) {
		if (pushed >= 0) r = 1;
		else if ((r = read(0, &c, 1)) == 1) pushed = (unsigned char) c;
		if (r == 1) { fds[0].revents = POLLIN; break; }
		if (r == 0) { fds[0].revents = POLLHUP; break; }
		if (timeout >= 0 && ticks() >= end) break;
	}
	fcntl(0, F_SETFL, fl);
	return fds[0].revents ? 1 : 0;
}
#undef read
int ql_read(int fd, char *buf, unsigned n)
{
	if (fd == 0 && pushed >= 0 && n > 0) { *buf = (char) pushed; pushed = -1; return 1; }
	return read(fd, buf, n);
}
int setegid(int g) { return 0; }
