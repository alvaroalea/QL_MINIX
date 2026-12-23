/*{{{}}}*/
/*{{{  Notes*/
/*                        Copyright (c) 1987 Bellcore
 *                            All Rights Reserved
 *       This document contains proprietary information that shall
 *       be distributed or routed only within Bellcore and its
 *       authorized clients, except with written permission of Bellcore.
 */

/* muck with tty modes */
/*}}}  */
/*{{{  #includes*/
#include <unistd.h>
#ifndef QLMINIX
#include <termios.h>
#endif
#ifdef sun
#define u_char unsigned char
#define u_short unsigned short
#include <sys/time.h>
#include <sundev/vuid_event.h>
#endif

#ifndef XTABS
#define XTABS OXTABS
#endif

/*}}}  */

#ifdef QLMINIX
/* Minix/QL has no termios: the same four operations on sgtty (TIOCGETP/SETP/GETC/SETC).
 * set_tty: console raw; save/restore_modes keep one set of modes, adjust_mode edits it. */
#include <sgtty.h>
extern int ioctl();
static struct sgttyb orig_tty, sg_b;
static struct tchars orig_c, c_b;

void set_tty(file) int file;
{
  struct sgttyb buff;

  ioctl(file, TIOCGETP, &orig_tty);
  ioctl(file, TIOCGETC, &orig_c);
  buff = orig_tty;
  buff.sg_flags = RAW | BITS8;
  ioctl(file, TIOCSETP, &buff);
}
void reset_tty(file) int file;
{
  ioctl(file, TIOCSETP, &orig_tty);
  ioctl(file, TIOCSETC, &orig_c);
}
void save_modes(fd) int fd;
{
  ioctl(fd, TIOCGETP, &sg_b);
  ioctl(fd, TIOCGETC, &c_b);
}
void restore_modes(fd) int fd;
{
  ioctl(fd, TIOCSETP, &sg_b);
  ioctl(fd, TIOCSETC, &c_b);
}
void adjust_mode(disc,flags)
int disc;
int flags;
{
  /* flags are termios bits (ECHO|ICANON|ISIG): cooked with echo */
  sg_b.sg_flags &= ~(RAW | CBREAK);
  sg_b.sg_flags |= ECHO | CRMOD;
}
#else
/*{{{  buffer for set_tty() and reset_tty()*/
static struct termios orig_tty;
/*}}}  */
/*{{{  set_tty*/
void set_tty(file) int file;
{
  struct termios buff;

  tcgetattr(file,&orig_tty);
  buff=orig_tty;
  buff.c_lflag = 0;
  buff.c_iflag = 0;
  buff.c_cflag &= ~CSIZE;
  buff.c_cflag |= CS8;
  buff.c_oflag &= ~XTABS;
  buff.c_cc[VMIN] = 1;
  buff.c_cc[VTIME] = 0;
  tcsetattr(file,TCSANOW,&buff);
}
/*}}}  */
/*{{{  reset_tty*/
void reset_tty(file) int file;
{
  tcsetattr(file,TCSANOW,&orig_tty);
}
/*}}}  */

/*{{{  buffer for save_modes() and restore_modes()*/
static struct termios termio_b;
/*}}}  */
/*{{{  save_modes*/
void save_modes(fd) int fd;
{
  tcgetattr(fd,&termio_b);
}
/*}}}  */
/*{{{  restore_modes*/
void restore_modes(fd) int fd;
{
  tcsetattr(fd,TCSANOW,&termio_b);
}
/*}}}  */

/*{{{  adjust_mode*/
void adjust_mode(disc,flags)
int disc;
int flags;
{
  termio_b.c_lflag |= flags;
}
/*}}}  */
#endif /* QLMINIX */
