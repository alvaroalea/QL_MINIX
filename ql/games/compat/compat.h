/* Functions missing from the Minix libc that the BSD games use (compat.c). */
#ifndef _COMPAT_H
#define _COMPAT_H
#include <stdio.h>
#include <sys/types.h>
typedef int ssize_t;
typedef void (*sig_t)(int);
/* printf with floating point (compat_printf.c); libc's has none.  In a program's own source only. */
#include <stdarg.h>
int ql_printf(const char *, ...), ql_fprintf(FILE *, const char *, ...), ql_sprintf(char *, const char *, ...);
int ql_vprintf(const char *, va_list), ql_vfprintf(FILE *, const char *, va_list), ql_vsprintf(char *, const char *, va_list);
#ifndef COMPAT_PLAIN_PRINTF
#define printf ql_printf
#define fprintf ql_fprintf
#define sprintf ql_sprintf
#define vprintf ql_vprintf
#define vfprintf ql_vfprintf
#define vsprintf ql_vsprintf
#define snprintf ql_snprintf
#define vsnprintf ql_vsnprintf
#endif
/* Minix stdio does not flush stdout when it reads from the terminal: prompts would stay hidden */
#undef getchar
#define getchar()	(fflush(stdout), getc(stdin))
#define fgets(b, n, f)	(fflush(stdout), fgets(b, n, f))
#define gets(b)		(fflush(stdout), gets(b))
#ifndef OXTABS
#define OXTABS 0x4000	/* BSD output flag, kept in c_oflag by compat_tty.c */
#endif
#ifndef ONLCR
#define ONLCR 0x2000	/* BSD output flags that Minix termios lacks; compat_tty.c ignores them */
#endif
extern short ospeed;	/* termcap */

#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
typedef unsigned long u_int32_t;
typedef long int32_t;
typedef unsigned short u_int16_t;
typedef short int16_t;
typedef unsigned char u_int8_t;
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;
typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
extern char *optarg;			/* getopt (libc) */
extern int optind, opterr, optopt;
int getopt(int, char **, char *);
struct tm;
unsigned strftime(char *, unsigned, const char *, const struct tm *);
const char *getprogname(void);
extern char *__progname;
int isblank(int);
int waitpid(int, int *, int);
int strcasecmp(const char *, const char *);
int strncasecmp(const char *, const char *, unsigned);
double strtod(const char *, char **);
char *fgetln(FILE *, unsigned *);
int ql_snprintf(char *, unsigned, const char *, ...), ql_vsnprintf(char *, unsigned, const char *, void *);
#define be32toh(x) (x)	/* the 68000 is big endian */
#define ntohl(x) (x)
#define htonl(x) (x)
long random(void);
void srandom(long);
unsigned strlcpy(char *, const char *, unsigned);
double atof(const char *);
int ql_scan_double(double *);
int usleep(unsigned long);
FILE *popen(const char *, const char *);
int setregid(int, int);
int setegid(int);
int setreuid(int, int);
#endif

/* no file locking on Minix: score files are updated without it */
#ifndef F_LOCK
#define F_LOCK 1
#define F_ULOCK 0
#define lockf(fd, cmd, len) 0
#define flock(fd, op) 0
#define LOCK_SH 1
#define LOCK_EX 2
#define LOCK_UN 8
#endif

#ifndef CTRL
#define CTRL(x) ((x) & 037)
#endif
#define vfork fork
#ifndef _IOLBF
#define _IOLBF 1
#endif

/* tetris: poll() on stdin peeks a byte which read() must hand back (see compat.c) */
#ifdef QL_POLL_READ
#define read ql_read
#endif
/* curses extras the 2.11BSD library lacks (colour/cursor/keypad features are not available on this console) */
#define keypad(w, f) 0
#define curs_set(n) 0
#define baudrate() 9600
