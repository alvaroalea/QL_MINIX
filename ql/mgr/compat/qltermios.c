/* tcgetattr/tcsetattr on top of sgtty, for MGR's libmgr (m_tty.c, term.c): only the
 * ECHO, ICANON and ISIG bits of c_lflag, OPOST and VMIN are honoured.  OPOST is CRMOD: MGR
 * sends strings with their length in front (m_setevent, m_sendme), so while the window is raw
 * a \n must not become \r\n on its way to the server (the string would lose its \n). */
#include <sys/types.h>
#include <sgtty.h>
static const int SG_ECHO = ECHO, SG_RAW = RAW, SG_CBREAK = CBREAK, SG_CRMOD = CRMOD;
#undef ECHO
#undef ECHOE
#undef ECHOK
#undef ECHONL
#undef ICANON
#undef ISIG
#undef IEXTEN
#undef NOFLSH
#undef TOSTOP
#undef BRKINT
#undef ICRNL
#undef IGNBRK
#undef IGNCR
#undef IGNPAR
#undef INLCR
#undef INPCK
#undef ISTRIP
#undef IXOFF
#undef IXON
#undef PARMRK
#undef OPOST
#undef ONLCR
#include <termios.h>
extern int ioctl();

int tcgetattr(fd, t) int fd; struct termios *t;
{
	struct sgttyb sg;
	int i;

	if (ioctl(fd, TIOCGETP, &sg) < 0) return -1;
	t->c_iflag = t->c_oflag = t->c_cflag = 0;
	for (i = 0; i < NCCS; i++) t->c_cc[i] = 0;
	t->c_lflag = 0;
	if (sg.sg_flags & SG_CRMOD) { t->c_oflag |= OPOST; t->c_iflag |= ICRNL; }
	if (sg.sg_flags & SG_ECHO) t->c_lflag |= ECHO;
	if (!(sg.sg_flags & (SG_RAW | SG_CBREAK))) t->c_lflag |= ICANON;
	if (!(sg.sg_flags & SG_RAW)) t->c_lflag |= ISIG;
	t->c_cc[VMIN] = 1;
	return 0;
}

int tcsetattr(fd, how, t) int fd, how; struct termios *t;
{
	struct sgttyb sg;

	if (ioctl(fd, TIOCGETP, &sg) < 0) return -1;
	sg.sg_flags &= ~(SG_ECHO | SG_RAW | SG_CBREAK | SG_CRMOD);
	if (t->c_oflag & OPOST) sg.sg_flags |= SG_CRMOD;
	if (t->c_lflag & ECHO) sg.sg_flags |= SG_ECHO;
	if (!(t->c_lflag & ICANON)) sg.sg_flags |= (t->c_lflag & ISIG) ? SG_CBREAK : SG_RAW;
	return ioctl(fd, TIOCSETP, &sg);
}

/* stop and resume the output of a terminal (ify stops the programs of a closed window) */
int tcflow(fd, action) int fd, action;
{
	struct sgttyb sg;	/* ioctl of Minix always wants a buffer */

	if (action == TCOOFF) return ioctl(fd, TIOCSTOP, &sg);
	if (action == TCOON) return ioctl(fd, TIOCSTART, &sg);
	return -1;
}
