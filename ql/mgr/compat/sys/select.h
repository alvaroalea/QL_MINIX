#ifndef _COMPAT_SELECT_H
#define _COMPAT_SELECT_H
/* select() for Minix/QL (see select.c): descriptors are polled with FIONREAD. */
#ifndef FD_SETSIZE
#define FD_SETSIZE 32
#endif
typedef struct { unsigned long fds_bits[1]; } fd_set;
#define FD_ZERO(s)	((s)->fds_bits[0] = 0UL)
#define FD_SET(n, s)	((s)->fds_bits[0] |= (1UL << (n)))
#define FD_CLR(n, s)	((s)->fds_bits[0] &= ~(1UL << (n)))
#define FD_ISSET(n, s)	(((s)->fds_bits[0] & (1UL << (n))) != 0)
struct timeval;
int select(int nfds, fd_set *rd, fd_set *wr, fd_set *ex, struct timeval *tv);
#endif
