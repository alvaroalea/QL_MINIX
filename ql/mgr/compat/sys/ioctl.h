#ifndef _COMPAT_IOCTL_H
#define _COMPAT_IOCTL_H
#include <sys/types.h>
#include <sgtty.h>
int ioctl(int, int, void *);
#endif
