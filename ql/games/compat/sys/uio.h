/* scatter/gather I/O is emulated in compat.c */
#ifndef _COMPAT_UIO_H
#define _COMPAT_UIO_H
struct iovec { char *iov_base; unsigned iov_len; };
int readv(int fd, struct iovec *iov, int n);
int writev(int fd, struct iovec *iov, int n);
#endif
