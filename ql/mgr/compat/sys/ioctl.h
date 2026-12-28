#ifndef _COMPAT_IOCTL_H
#define _COMPAT_IOCTL_H
#include <sys/types.h>
#include <sgtty.h>
#ifndef __STDC__		/* else sgtty.h has the prototype */
int ioctl(int, int, void *);
#endif
#endif
