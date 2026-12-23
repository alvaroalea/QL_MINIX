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
#endif
