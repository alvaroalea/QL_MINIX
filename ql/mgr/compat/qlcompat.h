/* force-included in every MGR source (build_mgr.sh -include): what Minix 1.5 lacks, see qlcompat.c */
#ifndef _QLCOMPAT_H
#define _QLCOMPAT_H
#include <sys/types.h>
#include <sys/select.h>
#include <sys/time.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#ifndef NSIG
#define NSIG _NSIG
#endif
#ifndef EWOULDBLOCK
#define EWOULDBLOCK EAGAIN
#endif
#ifndef O_NDELAY
#define O_NDELAY O_NONBLOCK
#endif
#ifndef FNDELAY
#define FNDELAY O_NONBLOCK
#endif
#ifndef _IOFBF
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#endif
#define strcasecmp qlstrcasecmp
int qlstrcasecmp(const char *, const char *);
void usleep(unsigned long);
int killpg(int, int);
int getdtablesize(void);
int gethostname(char *, int);
int setreuid(int, int);
int setregid(int, int);
int fchmod(int, int);
int fchown(int, int, int);
int putenv(char *);
int setvbuf(FILE *, char *, int, size_t);
/* only for the clients (build_mgrclients.sh): BSD behaviour, see qlclient.c */
#ifdef QLCLIENT
#include <unistd.h>
void (*ql_signal())();
int ql_getc(FILE *);
char *ql_fgets(char *, int, FILE *);
char *getwd(char *);
FILE *popen();		/* not in the headers: as int functions the pointers are cut to 16 bits */
char *crypt(), *getpass();
long random();
#define signal ql_signal
#define fgets ql_fgets
#undef getc
#undef getchar
#define getc(f) ql_getc(f)
#define getchar() ql_getc(stdin)
#ifndef SIGCHLD
#define SIGCHLD 17	/* does not exist: ql_signal ignores it */
#endif
#endif
#endif
