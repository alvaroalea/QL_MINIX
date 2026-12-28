#ifndef _SYS_TIME_H
#define _SYS_TIME_H
#include <sys/types.h>
#include <time.h>
struct timeval { long tv_sec; long tv_usec; };
struct timezone { int tz_minuteswest; int tz_dsttime; };
int gettimeofday(struct timeval *, struct timezone *);
/* setitimer: only ITIMER_REAL, in clock ticks, see qlclient.c */
struct itimerval { struct timeval it_interval, it_value; };
#define ITIMER_REAL 0
int setitimer(int, struct itimerval *, struct itimerval *);
#endif
