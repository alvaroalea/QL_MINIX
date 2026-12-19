#ifndef _COMPAT_POLL_H
#define _COMPAT_POLL_H
struct pollfd { int fd; short events; short revents; };
#define POLLIN 1
#define POLLHUP 16
#define INFTIM (-1)
int poll(struct pollfd *, unsigned long, int);
#endif
