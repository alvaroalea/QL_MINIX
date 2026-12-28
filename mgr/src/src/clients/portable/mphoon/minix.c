/* minix.c: date and time for phase.c (Minix/QL has no time zones: the clock is taken as GMT) */
#include <time.h>
#include "tws.h"

struct tws *dtwstime()
{
	static struct tws tw;
	time_t clock;
	struct tm *tm;

	time(&clock);
	tm = localtime(&clock);
	tw.tw_sec = tm->tm_sec;
	tw.tw_min = tm->tm_min;
	tw.tw_hour = tm->tm_hour;
	tw.tw_mday = tm->tm_mday;
	tw.tw_mon = tm->tm_mon;
	tw.tw_year = tm->tm_year;
	tw.tw_wday = tm->tm_wday;
	tw.tw_yday = tm->tm_yday;
	tw.tw_zone = 0;
	tw.tw_clock = clock;
	tw.tw_flags = TW_SEXP;
	return &tw;
}
