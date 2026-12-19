/* POSIX termios (tcgetattr/tcsetattr/cfgetospeed...) on top of the Minix 1.5 sgtty ioctls.
 * <termios.h> and <sgtty.h> both define ECHO etc., so keep the termios values here and
 * include sgtty.h afterwards. */
#include <sys/types.h>
#include <termios.h>
enum { T_ECHO = ECHO, T_ICANON = ICANON };
#undef ECHO
#include <sgtty.h>
#include <string.h>

short ospeed __attribute__((weak));	/* used by libc termcap (tputs); weak: a game may define its own */
char PC __attribute__((weak));
char *BC __attribute__((weak)), *UP __attribute__((weak));	/* termcap globals of BSD programs */

#define OXTABS_BIT 0x4000	/* compat.h: OXTABS */

int tcgetattr(int fd, struct termios *t)
{
	struct sgttyb sg;
	struct tchars tc;

	if (ioctl(fd, TIOCGETP, &sg) < 0) return -1;
	memset(t, 0, sizeof(*t));
	t->c_lflag = ISIG | ((sg.sg_flags & ECHO) ? T_ECHO : 0) | ((sg.sg_flags & (CBREAK | RAW)) ? 0 : T_ICANON);
	t->c_iflag = ICRNL;
	t->c_oflag = OPOST | ((sg.sg_flags & XTABS) == XTABS ? OXTABS_BIT : 0);
	t->c_cflag = CS8 | CREAD;
	t->c_ispeed = sg.sg_ispeed;
	t->c_ospeed = sg.sg_ospeed;
	t->c_cc[VERASE] = sg.sg_erase;
	t->c_cc[VKILL] = sg.sg_kill;
	t->c_cc[VMIN] = 1;
	if (ioctl(fd, TIOCGETC, &tc) >= 0) {
		t->c_cc[VINTR] = tc.t_intrc;
		t->c_cc[VQUIT] = tc.t_quitc;
		t->c_cc[VSTART] = tc.t_startc;
		t->c_cc[VSTOP] = tc.t_stopc;
		t->c_cc[VEOF] = tc.t_eofc;
	}
	return 0;
}

int tcsetattr(int fd, int act, struct termios *t)
{
	struct sgttyb sg;

	if (ioctl(fd, TIOCGETP, &sg) < 0) return -1;
	if (t->c_lflag & T_ECHO) sg.sg_flags |= ECHO; else sg.sg_flags &= ~ECHO;
	if (t->c_lflag & T_ICANON) sg.sg_flags &= ~(CBREAK | RAW);
	else if (!(sg.sg_flags & RAW)) sg.sg_flags |= CBREAK;
	if (t->c_oflag & OXTABS_BIT) sg.sg_flags |= XTABS; else sg.sg_flags &= ~XTABS;
	sg.sg_erase = t->c_cc[VERASE];
	sg.sg_kill = t->c_cc[VKILL];
	return ioctl(fd, TIOCSETP, &sg);
}

speed_t cfgetospeed(struct termios *t) { return t->c_ospeed; }
speed_t cfgetispeed(struct termios *t) { return t->c_ispeed; }
speed_t cfsetospeed(struct termios *t, speed_t s) { t->c_ospeed = s; return 0; }
speed_t cfsetispeed(struct termios *t, speed_t s) { t->c_ispeed = s; return 0; }

int tcflush(int fd, int queue)
{
	int x = 0;
	return ioctl(fd, TIOCFLUSH, &x);
}

/* curses (initscr) installs this for SIGTSTP; Minix has no job control, so it does nothing */
int tstp() { return 0; }
int tcdrain(int fd) { return 0; }
