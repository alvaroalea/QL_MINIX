#ifndef _COMPAT_IOCTL_H
#define _COMPAT_IOCTL_H
/* no window size ioctl on Minix: TIOCGWINSZ fails and programs fall back to termcap */
struct winsize { unsigned short ws_row, ws_col, ws_xpixel, ws_ypixel; };
#define TIOCGWINSZ 0x5413
int ioctl(int, int, void *);
#endif
