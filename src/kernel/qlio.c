/* qlio.c - Minix/QL I/O through the QDOS ROM.
 *
 * One kernel task (the FLOPPY slot, see table.c) owns every QDOS channel:
 *   - block devices: the root file system (and /usr) live in QDOS files
 *     (<prefix>minix_root, <prefix>minix_usr) read/written with
 *     FS.POSAB + IO.FSTRG/IO.SSTRG;
 *   - the keyboard: a tiny QDOS console channel polled with IO.FBYTE;
 *   - the serial ports ser1 and ser2 (tty lines 1 and 2): IO.FBYTE/IO.SBYTE.
 * Every clock tick kb_timer() (kernel context) sends this task a HARD_INT so
 * it polls the channels.  The QDOS calls run in user mode (qdos(), qlsys.s);
 * the whole of Minix waits while QDOS works, so nothing here may block: all
 * polling uses timeout 0.
 *
 * The serial transmitter/receiver logic is derived from rs232.c.
 */
#include "kernel.h"
#include <signal.h>
#include <minix/callnr.h>
#include <minix/com.h>
#include <minix/boot.h>
#include <sgtty.h>
#include "proc.h"
#include "tty.h"
#include "qlqdos.h"

#define RS_BUF_SIZE	 256	/* output buffer per serial line */
#define SPARE		  16	/* leave room in buffer for echoes */
#define THRESHOLD	  20	/* # chars to accumulate before msg */
#define DEF_BAUD	1200

#define ODD		   0
#define EVEN		   1
#define NONE		  -1
#define DATA_LEN	   8	/* how much to shift sg_mode for len */

#define NR_FM		  16	/* /dev/fm0..fm15: block devices mapped to QDOS files */
#define FM_NAMELEN	  40
#define MAJ_FD		   2	/* major of /dev/fdN: whole floppy flp(N+1)_ by sectors (*D2D) */
#define MAJ_SD		   3	/* major of /dev/sdN: QubIDE partition win(N+1)_ by sectors (*W) */
#define NR_FD		   4
#define NR_SD		   8
#define MAJ_FM		   7	/* major of /dev/fmX (see fs/table.c) */
#define MAJ_CTL		   8	/* major of the control device /dev/qlctl */
#define MAJ_RTC		   9	/* major of /dev/rtc: the QL clock as decimal Unix seconds */
#define MAJ_QDOS	  10	/* major of /dev/qdos: QDOS files, see do_qdos */
#define MAJ_VDU	  11	/* major of /dev/vdu: screen ownership for graphics programs, see do_vdu */
extern int vdu_gfx;
extern int vducur();			/* qlvdu.c */
#define MAJ_MOUSE	  12	/* major of /dev/mouse, qimsi, thor: the mouse, see do_mouse */
#define MS_QIMI		   0	/* minor: QJump QIMI (interrupts) */
#define MS_QIMSI	   1	/* minor: QIMSI PS/2 interface in the ROM port (polled) */
#define MS_THOR		   2	/* minor: CST Thor mouse port, MC6821 PIA (interrupts) */
extern long mlink[];
extern char ql_qimi;		/* mouserr: /dev/mouse is in use */
extern unsigned short ql_mhead, ql_mtail;
extern unsigned char ql_mring[];
extern int mouserr(), thorerr();
#define CTL_CMDLEN	 120
#define SECTOR		 512

PUBLIC char ql_rootname[40] = "flp1_";	/* device qlboot loaded the image from */
/* QDOS file mapped to each /dev/fmX ("" = not mapped).  fm0 and fm1 default to
 * <ql_rootname>minix_root and <ql_rootname>minix_usr (set up by qdos_init). */
PUBLIC char ql_fm[NR_FM][FM_NAMELEN];
PUBLIC long ql_dbg[128];	/* patched by qlboot */

PRIVATE struct rs_struct {
  long rs_chan;			/* QDOS channel (0 = not open) */
  int rs_busy;			/* line is idle or not */
  int rs_left;			/* # chars left in buffer to output */
  char *rs_next;		/* pointer to next char to output */
  char rs_buf[RS_BUF_SIZE];	/* output buffer */
  int rs_baud, rs_parity, rs_bits;	/* wanted line parameters */
  int rs_cts;			/* wait for the handshake line to send */
  int rs_reconf;		/* parameters changed: reopen */
  int rs_used;			/* somebody has read or written the line */
} rs_struct[NR_RS_LINES];

/* Geometry of the direct sector devices.  cyl == 0: not known yet; for sdN it is
 * then read from the header of the QubIDE partition at the first access.
 * Set from /dev/qlctl ("fdN C H S BASE", "fdN rw|ro").  Position sent to
 * IO.POSAB: cyl<<16 | head<<8 | sector (a byte position with QubATA, sd_mode).
 * base: on fdN the number of the first sector of a track; on sdN the sectors of
 * the partition before the device: its header and the QDOS map.  QubATA does
 * not link a partition whose map is damaged, so Minix stays out of it. */
struct geom { int cyl, heads, spt, base, rw; };
PRIVATE struct geom fdg[NR_FD] = {
  {80, 2, 9, 1, 0}, {80, 2, 9, 1, 0}, {80, 2, 9, 1, 0}, {80, 2, 9, 1, 0} };
PRIVATE struct geom sdg[NR_SD] = {
  {0, 16, 17, 0, 0}, {0, 16, 17, 0, 0}, {0, 16, 17, 0, 0}, {0, 16, 17, 0, 0},
  {0, 16, 17, 0, 0}, {0, 16, 17, 0, 0}, {0, 16, 17, 0, 0}, {0, 16, 17, 0, 0} };

PRIVATE message mess;
PRIVATE long dchan[NR_FM];	/* open QDOS file per /dev/fmX, 0 = closed */
#define FLUSH_TICKS	  50	/* written data stays in QDOS this long at most */
PRIVATE int fmdirty[NR_FM];	/* written since the last FS.FLUSH */
PRIVATE int flush_in;		/* ticks until fm_flush, 0 = nothing to do */
PRIVATE long kchan;			/* keyboard channel */
PRIVATE char iobuf[1024] __attribute__((aligned(4)));
PRIVATE int ioready;			/* QDOS channels have been opened */

FORWARD void rs_write_done();
FORWARD void rs_expand();
FORWARD void serial_out();
FORWARD void start_rs232();
FORWARD void kbd_poll();
FORWARD void rs_poll();
FORWARD void fm_flush();
FORWARD void qdos_init();
FORWARD int do_rdwt();
FORWARD int do_sect();
FORWARD int do_geom();
FORWARD int qerrno();
FORWARD int do_ctl();
FORWARD int do_rtc();
FORWARD int do_qdos();
FORWARD int do_vdu();
FORWARD int do_close();
FORWARD int do_mouse();
FORWARD int mouse_buttons();
FORWARD int mouse_start();
FORWARD int mouse_avail();
FORWARD void mouse_off();
FORWARD void rs_open();
FORWARD void kbd_key();
FORWARD void qcat();

PUBLIC void kbdinit() {}
PUBLIC void kbdint() {}
PUBLIC void fd_timer() {}

/*===========================================================================*
 *				kb_timer				     *
 *===========================================================================*/
PUBLIC void kb_timer()
{
/* Called by the clock handler on every tick: wake up the I/O task. */
  if (ioready) {
	interrupt(FLOPPY);
  }
}

/*===========================================================================*
 *				floppy_task				     *
 *===========================================================================*/
PUBLIC void floppy_task()
{
  register int r, caller, procno;

  qdos_init();
  ioready = 1;
  while (TRUE) {
	receive(ANY, &mess);
	caller = mess.m_source;
	if (caller == HARDWARE) {
		kbd_poll();
		rs_poll();
		if (flush_in > 0 && --flush_in == 0) fm_flush();
		continue;
	}
	procno = mess.PROC_NR;
	switch (mess.m_type) {
	    case DISK_READ:
	    case DISK_WRITE:	r = do_rdwt(&mess);		break;
	    case SCATTERED_IO:	r = do_vrdwt(&mess, do_rdwt);	break;
	    case DISK_CLOSE:	r = do_close(&mess);		break;
	    case TTY_IOCTL:
		/* only FIONREAD on /dev/mouse (FS passes the whole device in TTY_LINE) */
		if (((mess.TTY_LINE >> 8) & 0xFF) == MAJ_MOUSE && mess.TTY_REQUEST == FIONREAD) {
			mess.TTY_FLAGS = (long) mouse_avail(mess.TTY_LINE & 0xFF);
			r = OK;
		} else
			r = ENOTTY;
		break;
	    default:		r = EINVAL;			break;
	}
	mess.m_type = TASK_REPLY;
	mess.REP_PROC_NR = procno;
	mess.REP_STATUS = r;
	send(caller, &mess);
  }
}

PRIVATE int strlen_(s)
char *s;
{
  int n = 0;
  while (*s++) n++;
  return(n);
}

PRIVATE int strcmp_(a, b)
char *a, *b;
{
  while (*a && *a == *b) { a++; b++; }
  return(*a - *b);
}

PRIVATE int fm_twin(name, dev)
char *name;
int dev;
{
/* Which other /dev/fmX is mapped to this QDOS file?  -1 if none.  Two cannot share
 * it: QDOS opens it for one only, and FS would keep two different caches of it.
 * QDOS names are the same in capitals and small letters. */
  register char *a, *b;
  int i;

  for (i = 0; i < NR_FM; i++) {
	if (i == dev || ql_fm[i][0] == 0) continue;
	for (a = name, b = ql_fm[i]; *a; a++, b++)
		if (*a != *b && ((*a ^ *b) != 0x20 || (*a | 0x20) < 'a' || (*a | 0x20) > 'z'))
			break;
	if (*a == *b) return(i);	/* both at the end */
  }
  return(-1);
}

PRIVATE void qcat(d, a, b)
char *d, *a, *b;
{
  while ((*d = *a++) != 0) d++;
  while ((*d++ = *b++) != 0) ;
}

/*===========================================================================*
 *				qdos_init				     *
 *===========================================================================*/
PRIVATE void qdos_init()
{
  long ch;
  int i;

  /* Default mapping: /dev/fm0 is the root, /dev/fm1 is /usr. */
  if (ql_fm[0][0] == 0) qcat(ql_fm[0], ql_rootname, "minix_root");
  if (ql_fm[1][0] == 0) {	/* only if the file is there, so rc can tell */
	char name[FM_NAMELEN + 16];
	qcat(name, ql_rootname, "minix_usr");
	if (fm_twin(name, 1) < 0 && qd_open(name, 0, &ch) == 0) {
		qd_close(ch);
		qcat(ql_fm[1], "", name);
	}
  }

  /* The keyboard: QDOS delivers keys to the window that reads them.  A
   * minimal console channel is enough. */
#ifndef QLIO_NOKBD
  ;
#endif
  for (i = 0; i < NR_RS_LINES; i++) {
	rs_struct[i].rs_baud = DEF_BAUD;
	rs_struct[i].rs_parity = NONE;
	rs_struct[i].rs_bits = 8;
  }
}

/*===========================================================================*
 *				do_ctl					     *
 *===========================================================================*/
/* /dev/qlctl: text control of the /dev/fmX mappings.
 *   read:   one line per mapped device, "fmN NAME" ("fmN NAME open" once the
 *           QDOS file is open)
 *   write:  "fmN NAME" maps /dev/fmN to the QDOS file NAME (the file is opened
 *           now, so a bad name fails here: ENOENT not found, EBUSY in use in
 *           QDOS, EEXIST another fmN has it...); "fmN" removes the mapping.
 *           "fdN C H S BASE", "fdN rw",
 *           "fdN ro": geometry and write permission of the sector devices fdN and sdN.
 * The root device cannot be changed.  The kernel does not know what is mounted:
 * the fmap utility checks /etc/mtab before writing. */
PRIVATE char ctlbuf[NR_FM * (FM_NAMELEN + 12) + (NR_FD + NR_SD) * 40];
FORWARD char *putnum();

PRIVATE int text_read(mp, buf, len, user)
register message *mp;
char *buf;
int len;
phys_bytes user;
{
/* Answer a read of a text device whose whole contents are buf[0..len-1]. */
  int n;

  if (mp->POSITION >= len) return(0);
  n = len - (int) mp->POSITION;
  if (n > mp->COUNT) n = mp->COUNT;
  phys_copy((phys_bytes) (buf + (int) mp->POSITION), user, (phys_bytes) n);
  return(n);
}

PRIVATE int ctl_list()
{
  int i, n;
  char *p, *q;

  n = 0;
  for (i = 0; i < NR_FM; i++) {
	if (ql_fm[i][0] == 0) continue;
	ctlbuf[n++] = 'f'; ctlbuf[n++] = 'm';
	if (i >= 10) ctlbuf[n++] = '0' + i / 10;
	ctlbuf[n++] = '0' + i % 10;
	ctlbuf[n++] = ' ';
	for (p = ql_fm[i]; *p; p++) ctlbuf[n++] = *p;
	if (dchan[i]) for (q = " open"; *q; q++) ctlbuf[n++] = *q;
	ctlbuf[n++] = '\n';
  }
  for (i = 0; i < NR_FD + NR_SD; i++) {
	struct geom *g = i < NR_FD ? &fdg[i] : &sdg[i - NR_FD];
	int k, v[4];
	if (g->cyl == 0) continue;		/* not configured */
	ctlbuf[n++] = i < NR_FD ? 'f' : 's'; ctlbuf[n++] = 'd';
	ctlbuf[n++] = '0' + (i < NR_FD ? i : i - NR_FD);
	v[0] = g->cyl; v[1] = g->heads; v[2] = g->spt; v[3] = g->base;
	for (k = 0; k < 4; k++) {
		ctlbuf[n++] = ' ';
		n = (int) (putnum(&ctlbuf[n], (long) v[k]) - ctlbuf);
	}
	ctlbuf[n++] = ' ';
	ctlbuf[n++] = 'r'; ctlbuf[n++] = g->rw ? 'w' : 'o';
	ctlbuf[n++] = '\n';
  }
  return(n);
}

PRIVATE int do_ctl(mp)
register message *mp;
{
  register struct proc *rp;
  char cmd[CTL_CMDLEN + 1], *p;
  phys_bytes user;
  int n, dev, len;
  long ch, err;

  if ((mp->DEVICE & 0xFF) != 0) return(ENXIO);
  rp = proc_addr(mp->PROC_NR);
  if (mp->COUNT <= 0) return(0);
  user = umap(rp, D, (vir_bytes) mp->ADDRESS, (vir_bytes) mp->COUNT);
  if (user == 0) return(EINVAL);

  if (mp->m_type == DISK_READ) {		/* list the mappings */
	return(text_read(mp, ctlbuf, ctl_list(), user));
  }

  /* DISK_WRITE: one command */
  len = mp->COUNT;
  if (len > CTL_CMDLEN) return(EINVAL);
  phys_copy(user, (phys_bytes) cmd, (phys_bytes) len);
  cmd[len] = 0;
  while (len > 0 && (cmd[len - 1] == '\n' || cmd[len - 1] == ' ' || cmd[len - 1] == '\r'))
	cmd[--len] = 0;
  p = cmd;
  if ((p[0] == 'f' || p[0] == 's') && p[1] == 'd') {
	if (do_geom(p) != 0) return(EINVAL);
	return(mp->COUNT);
  }
  if (p[0] != 'f' || p[1] != 'm' || p[2] < '0' || p[2] > '9') return(EINVAL);
  dev = p[2] - '0';
  p += 3;
  if (*p >= '0' && *p <= '9') dev = dev * 10 + *p++ - '0';
  if (dev >= NR_FM) return(EINVAL);
  if (*p != 0 && *p != ' ') return(EINVAL);
  while (*p == ' ') p++;
  if (strlen_(p) >= FM_NAMELEN) return(EINVAL);
  if (boot_parameters.bp_rootdev == (MAJ_FM << 8) + dev) return(EPERM);

  if (*p == 0) {				/* unmap */
	if (dchan[dev]) { qd_close(dchan[dev]); dchan[dev] = 0; }
	ql_fm[dev][0] = 0;
	return(mp->COUNT);
  }
  if (fm_twin(p, dev) >= 0) return(EEXIST);
  if (dchan[dev]) {		/* it may be the same file: free it first */
	qd_close(dchan[dev]);
	dchan[dev] = 0;
  }
  err = qd_open(p, 0, &ch);			/* validate the file now */
  if (err != 0) return(qerrno(err));
  dchan[dev] = ch;
  qcat(ql_fm[dev], "", p);
  return(mp->COUNT);
}

/* "fdN C H S BASE", "sdN C H S BASE", "fdN rw", "fdN ro": 0 if done. */
PRIVATE int do_geom(p)
char *p;
{
  struct geom *g;
  int unit, v[4], k, unitch = p[0];

  unit = p[2] - '0';
  if (unit < 0 || unit > 9) return(-1);
  if (p[0] == 'f') { if (unit >= NR_FD) return(-1); g = &fdg[unit]; }
  else { if (unit >= NR_SD) return(-1); g = &sdg[unit]; }
  p += 3;
  while (*p == ' ') p++;
  if (strcmp_(p, "rw") == 0) { g->rw = 1; return(0); }
  if (strcmp_(p, "ro") == 0) { g->rw = 0; return(0); }
  for (k = 0; k < 4; k++) {
	if (*p < '0' || *p > '9') return(-1);
	v[k] = 0;
	while (*p >= '0' && *p <= '9') v[k] = v[k] * 10 + *p++ - '0';
	while (*p == ' ') p++;
  }
  if (*p != 0 || v[0] < 0 || (v[0] == 0 && unitch == 'f')) return(-1);
  if (v[1] < 1 || v[1] > 255 || v[2] < 1 || v[2] > 255 || v[3] < 0 ||
      (unitch == 'f' && v[3] > 1)) return(-1);
  g->cyl = v[0]; g->heads = v[1]; g->spt = v[2]; g->base = v[3];
  g->rw = 0;			/* a new geometry starts read-only */
  return(0);
}

/*===========================================================================*
 *				do_sect					     *
 *===========================================================================*/
PRIVATE int sd_mode(ch)
long ch;
{
/* How does the driver of winN_*W number the sectors?  The ROM of the QubIDE
 * takes cylinder<<16 | head<<8 | sector and keeps any value as it is.  QubATA
 * takes a byte position, and rounds it down to a sector: 1 becomes 0.
 * Returns 1 if they are bytes, 0 if cylinder/head/sector, or EIO: a wrong
 * guess would write on the wrong sector. */
  long now = -1;

  if (qd_posabr(ch, 1L, &now) != 0) return(EIO);
  if (now == 1) return(0);
  if (now == 0) return(1);
  return(EIO);
}

PRIVATE int sd_probe(ch, g)
long ch;
struct geom *g;
{
/* Geometry of a QubIDE partition from its first sector: "QLW1", sectors per
 * track (word at $1A), tracks (word at $1E), sectors per block (word at $20),
 * blocks of the map (word at $22), heads (byte at $2A). */
  int got = 0;
  unsigned char *b = (unsigned char *) iobuf;

  if (qd_posab(ch, 0L) != 0 || qd_fstrg(ch, iobuf, SECTOR, -1, &got) != 0 ||
      got != SECTOR) return(EIO);
  if (b[0] != 'Q' || b[1] != 'L' || b[2] != 'W' || b[3] != '1') return(ENXIO);
  if (b[0x1A] != 0 || b[0x1B] == 0 || b[0x2A] == 0 || (b[0x1E] & 0x80) != 0)
	return(ENXIO);
  if (b[0x20] != 0 || b[0x21] == 0 || b[0x21] > 64 ||
      b[0x22] > 1 || (b[0x22] | b[0x23]) == 0) return(ENXIO);
  g->spt = b[0x1B];
  g->heads = b[0x2A];
  g->base = ((b[0x22] << 8) | b[0x23]) * b[0x21];	/* <= 511 * 64 */
  g->cyl = (b[0x1E] << 8) | b[0x1F];
  return(g->cyl == 0 ? ENXIO : OK);
}

/* /dev/fdN, /dev/sdN: whole QDOS unit by 512-byte sectors.  The QDOS unit
 * is opened for each request (and closed after it) so it is free for QDOS
 * files in between; it fails with EBUSY while QDOS files are open on it. */
PRIVATE int do_sect(mp, major)
register message *mp;
int major;
{
  register struct proc *rp;
  struct geom *g;
  int unit, i, nsec, got, head, sec, r, bytes, first;
  long lba, cyl, err, ch, total, size, pos;
  phys_bytes user;
  char name[24], *q;

  unit = mp->DEVICE & 0xFF;
  if (major == MAJ_FD) { if (unit >= NR_FD) return(ENXIO); g = &fdg[unit]; }
  else { if (unit >= NR_SD) return(ENXIO); g = &sdg[unit]; }
  if (mp->COUNT == 0) return(0);
  if (mp->COUNT < 0 || (mp->POSITION % SECTOR) != 0 || (mp->COUNT % SECTOR) != 0)
	return(EINVAL);
  if (boot_parameters.bp_rootdev == mp->DEVICE) g->rw = 1;	/* root=fdN, root=sdN */
  if (mp->m_type == DISK_WRITE && !g->rw) return(EROFS);
  rp = proc_addr(mp->PROC_NR);
  user = umap(rp, D, (vir_bytes) mp->ADDRESS, (vir_bytes) mp->COUNT);
  if (user == 0) return(EINVAL);

  q = name;
  if (major == MAJ_FD) { *q++ = 'f'; *q++ = 'l'; *q++ = 'p'; }
  else { *q++ = 'w'; *q++ = 'i'; *q++ = 'n'; }
  *q++ = '1' + unit; *q++ = '_'; *q++ = '*';
  if (major == MAJ_FD) { *q++ = 'D'; *q++ = '2'; *q++ = 'D'; }
  else *q++ = 'W';
  *q = 0;
  err = qd_open(name, 0, &ch);
  if (err == -7) {
	/* a Trump Card started with a disk in drive 1, or a QubIDE with a
	 * partition to boot from, call their drives mdvN_ (until FLP_USE flp
	 * or WIN_USE win) */
	name[0] = 'm'; name[1] = 'd'; name[2] = 'v';
	err = qd_open(name, 0, &ch);
  }
  if (err != 0) return(qerrno(err));

  bytes = 0;
  if (major == MAJ_SD && (bytes = sd_mode(ch)) < 0) {
	qd_close(ch);
	return(bytes);
  }
  if (g->cyl == 0 && (r = sd_probe(ch, g)) != OK) {
	qd_close(ch);
	return(r);
  }
  size = (long) g->cyl * g->heads * g->spt;	/* sectors */
  first = major == MAJ_FD ? g->base : 0;	/* number of sector 0 */
  nsec = mp->COUNT / SECTOR;
  lba = mp->POSITION / SECTOR;
  if (major == MAJ_SD) lba += g->base;		/* skip the QDOS map */
  rp->p_physio = 1;
  total = 0;
  err = 0;
  for (i = 0; i < nsec; i++, lba++) {
	if (lba >= size) break;		/* end of the device: short count */
	sec = (int) (lba % g->spt) + first;
	head = (int) ((lba / g->spt) % g->heads);
	cyl = lba / ((long) g->spt * g->heads);
	pos = bytes ? lba * SECTOR : (cyl << 16) | ((long) head << 8) | sec;
	if (qd_posab(ch, pos) != 0) { err = EIO; break; }
	if (mp->m_type == DISK_READ) {
		got = 0;
		if (qd_fstrg(ch, iobuf, SECTOR, -1, &got) != 0 || got != SECTOR) { err = EIO; break; }
		phys_copy((phys_bytes) iobuf, user + total, (phys_bytes) SECTOR);
	} else {
		phys_copy(user + total, (phys_bytes) iobuf, (phys_bytes) SECTOR);
		got = 0;
		if (major == MAJ_SD && lba == 0) {
			/* Only with base 0 set by hand.  Never touch the
			 * partition header: without it the QubIDE cannot
			 * link the partition after a reset.  Minix does not
			 * use the sector (boot block). */
			total += SECTOR;
			continue;
		}
		if (qd_sstrg(ch, iobuf, SECTOR, -1, &got) != 0 || got != SECTOR) { err = EIO; break; }
	}
	total += SECTOR;
  }
  rp->p_physio = 0;
  qd_close(ch);
  if (err && total == 0) return(err);
  return((int) total);
}

/*===========================================================================*
 *				do_rtc					     *
 *===========================================================================*/
/* /dev/rtc: the QL clock (MT.RCLCK / MT.SCLCK, see qlqdos.c).
 *   read:   the time as decimal Unix seconds and a newline
 *   write:  decimal Unix seconds: set the QL clock
 * The qlrtc utility uses it to synchronise Minix' clock and the QL's. */
PRIVATE int do_rtc(mp)
register message *mp;
{
  char buf[16], digits[16];
  register struct proc *rp;
  phys_bytes user;
  long t;
  int n, len;

  if ((mp->DEVICE & 0xFF) != 0) return(ENXIO);
  if (mp->COUNT <= 0) return(0);
  rp = proc_addr(mp->PROC_NR);
  user = umap(rp, D, (vir_bytes) mp->ADDRESS, (vir_bytes) mp->COUNT);
  if (user == 0) return(EINVAL);

  if (mp->m_type == DISK_READ) {
	if (qd_rtc_get(&t) != 0) return(EIO);
	n = 0;
	do { digits[n++] = '0' + (int) (t % 10); t /= 10; } while (t > 0);
	for (len = 0; n > 0; ) buf[len++] = digits[--n];
	buf[len++] = '\n';
	return(text_read(mp, buf, len, user));
  }

  len = mp->COUNT;
  if (len > 15) return(EINVAL);
  phys_copy(user, (phys_bytes) buf, (phys_bytes) len);
  t = 0;
  for (n = 0; n < len && buf[n] >= '0' && buf[n] <= '9'; n++)
	t = t * 10 + (buf[n] - '0');
  if (n == 0 || (n < len && buf[n] != '\n' && buf[n] != ' ')) return(EINVAL);
  if (qd_rtc_set(t) != 0) return(EIO);
  return(mp->COUNT);
}

/*===========================================================================*
 *				do_vdu					     *
 *===========================================================================*/
/* /dev/vdu: the screen, for graphics programs (MGR).  The framebuffer is plain
 * RAM that a user process can reach directly (no MMU), so this device only says
 * where it is and switches the text console off and on.
 *   read:   "base=B stride=S width=W height=H planes=P mode=M gfx=G\n" (decimal);
 *           the QL mode 4 screen is 512x256, S bytes per line, a group of 8 pixels
 *           is a word: green plane byte, red plane byte.  G is 1 while graphics are on.
 *   write:  "graphics" gives the screen to the program (the console stops
 *           drawing and the screen is cleared), "text" gives it back.
 * The console is restored by itself when the last descriptor of /dev/vdu is
 * closed (also when the process dies), see do_close. */
PRIVATE char *putnum(p, n)
char *p;
long n;
{
  char d[12];
  int i = 0;

  do { d[i++] = '0' + (int) (n % 10); n /= 10; } while (n > 0);
  while (i > 0) *p++ = d[--i];
  return(p);
}

PRIVATE char *putkv(p, key, n, term)
char *p, *key;
long n;
char term;
{
  while (*key) *p++ = *key++;
  p = putnum(p, n);
  *p++ = term;
  return(p);
}

PRIVATE int do_vdu(mp)
register message *mp;
{
  char buf[120], cmd[16], *p;
  register struct proc *rp;
  phys_bytes user;
  int len;

  if ((mp->DEVICE & 0xFF) != 0) return(ENXIO);
  if (mp->COUNT <= 0) return(0);
  rp = proc_addr(mp->PROC_NR);
  user = umap(rp, D, (vir_bytes) mp->ADDRESS, (vir_bytes) mp->COUNT);
  if (user == 0) return(EINVAL);

  if (mp->m_type == DISK_READ) {
	p = buf;
	p = putkv(p, "row=", (long) (vducur() >> 8), ' ');
	p = putkv(p, "col=", (long) (vducur() & 255), ' ');
	p = putkv(p, "base=", 0x20000L, ' ');
	p = putkv(p, "stride=", 128L, ' ');
	p = putkv(p, "width=", 512L, ' ');
	p = putkv(p, "height=", 256L, ' ');
	p = putkv(p, "planes=", 2L, ' ');
	p = putkv(p, "mode=", 4L, ' ');
	p = putkv(p, "gfx=", (long) vdu_gfx, '\n');
	return(text_read(mp, buf, (int) (p - buf), user));
  }

  len = mp->COUNT;
  if (len > sizeof(cmd) - 1) return(EINVAL);
  phys_copy(user, (phys_bytes) cmd, (phys_bytes) len);
  cmd[len] = 0;
  while (len > 0 && (cmd[len - 1] == '\n' || cmd[len - 1] == ' ' || cmd[len - 1] == '\r'))
	cmd[--len] = 0;
  if (strcmp_(cmd, "graphics") == 0) vdugfx(1);
  else if (strcmp_(cmd, "text") == 0) vdugfx(0);
  else return(EINVAL);
  return(mp->COUNT);
}

/*===========================================================================*
 *				do_mouse				     *
 *===========================================================================*/
/* /dev/mouse (minor 0, QIMI), /dev/qimsi (1) and /dev/thor (2): the mouse.
 * The kernel has the three drivers and uses the one of the minor that is
 * opened, so the same image runs with any of them; the others cost nothing
 * (no interrupt server, no hardware access) and share the ring.
 * QIMI and Thor: the first access links an external interrupt server
 * (mouserr / thorerr in qlmpx.s) with MT.LXINT; it puts the steps in a ring;
 * the last close removes the one of the Thor.  The QIMI cannot be told to stop: after
 * the first acknowledge every step interrupts until it is acknowledged, and
 * QDOS does not do it, so without a server the machine would hang.  Its server
 * is linked before the first acknowledge and stays for ever.  QIMSI: its PS/2 packets are read from the
 * registers in the ROM port when the mouse is read or polled (qimsi_poll).
 * Reads give packets of 3 bytes like a Mouse Systems
 * mouse:  0x80 | (left up ? 4 : 0) | (right up ? 1 : 0) | 2 (middle, always up),
 * dx, dy (signed bytes, dy > 0 = up).  The steps are summed up to +-127 per
 * packet; a change of buttons ends a packet.  Read never blocks: with nothing
 * to report it fails with EAGAIN (poll it, there is no select on devices).
 * write "reset" empties the queue. */
#define QS_CODE		(*(volatile unsigned char *) 0xFEDDL)	/* QIMSI: byte */
#define QS_UNLOCK	(*(volatile unsigned char *) 0xFEDEL)	/* read: next byte */
#define QS_STATUS	(*(volatile unsigned char *) 0xFEDFL)	/* 1 = byte, 0x10 = wheel (4 byte packets) */
#define TH_DATA		(*(volatile unsigned char *) 0xFE040L)	/* PIA A: data, DDR */
#define TH_CTL		(*(volatile unsigned char *) 0xFE044L)	/* PIA A: control */
PRIVATE int mouse_on;		/* the mouse is active */
PRIVATE int mouse_type;		/* MS_xxx, valid while mouse_on */
PRIVATE int thor_irq;		/* the interrupt server of the Thor is linked */
PRIVATE int qimi_irq;		/* that of the QIMI is linked (it stays so) */
PRIVATE long qmlink[2];		/* its link block (mlink: the Thor) */
PRIVATE int mouse_btn;		/* button state reported by the last packet */
PRIVATE unsigned char qs_pk[4];	/* QIMSI: packet being received */
PRIVATE int qs_n;		/* bytes of it */
PRIVATE int qs_btn;		/* QIMSI: buttons of the last packet */

PRIVATE void mouse_off()
{
  if (mouse_on && mouse_type == MS_THOR) TH_CTL = 0;	/* no more interrupts */
  if (thor_irq) qd_rxint((long) mlink);
  thor_irq = 0;
  ql_qimi = 0;			/* mouserr only acknowledges */
  mouse_on = 0;
}

/* QIMSI: read the bytes that are ready; the rest of a packet is waited for
 * (a byte takes about 1 ms), a whole packet is a ring entry */
PRIVATE void qimsi_poll()
{
  int spin, c, len, packets;
  unsigned short h, nh;
  register unsigned char *e;

  for (packets = 0; packets < 4; ) {
	for (spin = 0; (QS_STATUS & 1) == 0; )
		if (qs_n == 0 || ++spin > 800) return;
	c = QS_CODE;
	(void) QS_UNLOCK;
	if (qs_n == 0 && (c & 8) == 0) continue;		/* out of sync */
	qs_pk[qs_n++] = c;
	len = (QS_STATUS & 0x10) ? 4 : 3;
	if (qs_n < len) continue;
	qs_n = 0;
	packets++;
	{
		int dx = (signed char) qs_pk[1], dy = (signed char) qs_pk[2];

		if (dx < -127) dx = -127;
		if (dy < -127) dy = -127;
		qs_btn = qs_pk[0] & 3;			/* bit 0 left, 1 right */
		h = ql_mhead;
		nh = (h + 4) & 0x1FF;
		if (nh == ql_mtail) continue;		/* full */
		e = &ql_mring[h];
		e[0] = dx; e[1] = dy; e[2] = qs_btn; e[3] = 0;
		ql_mhead = nh;
	}
  }
}

PRIVATE int mouse_buttons()
{
/* 1 = left, 2 = right */
  int b;

  switch (mouse_type) {
    case MS_QIMSI:
	return(qs_btn);
    case MS_THOR:
	b = TH_DATA;				/* PA3 left, PA4 right, 0 = pressed */
	return(((b & 0x08) == 0 ? 1 : 0) | ((b & 0x10) == 0 ? 2 : 0));
    default:
	b = *(volatile unsigned char *) 0x1BF9CL;	/* QIMI, 0 = pressed */
	return(((b & 0x20) == 0 ? 1 : 0) | ((b & 0x10) == 0 ? 2 : 0));
  }
}

PRIVATE int mouse_start(minor)
int minor;
{
  if (minor > MS_THOR) return(ENXIO);
  if (mouse_on && mouse_type != minor) return(EBUSY);
  if (!mouse_on) {
	mouse_type = minor;
	ql_mhead = ql_mtail = 0;
	qs_n = qs_btn = 0;
	if (minor == MS_QIMSI) {
		while (QS_STATUS & 1) (void) QS_UNLOCK;	/* drop old bytes */
	} else if (minor == MS_THOR) {
		mlink[0] = 0;
		mlink[1] = (long) thorerr;
		TH_CTL = 0;			/* select DDRA: all inputs */
		TH_DATA = 0;
		if (qd_lxint((long) mlink) != 0) return(EIO);
		thor_irq = 1;
		TH_CTL = 0x0F;			/* data register, CA1/CA2 pulses interrupt */
		(void) TH_DATA;			/* clear flags */
	} else {
		if (!qimi_irq) {
			qmlink[0] = 0;
			qmlink[1] = (long) mouserr;
			if (qd_lxint((long) qmlink) != 0) return(EIO);
			qimi_irq = 1;
		}
		ql_qimi = 1;
		(void) *(volatile char *) 0x1BFBEL;	/* the first acknowledge enables the interrupts */
	}
	mouse_on = 1;
	mouse_btn = mouse_buttons();
  }
  return(OK);
}

/* FIONREAD on the mouse: 3 if a read would return a packet */
PRIVATE int mouse_avail(minor)
int minor;
{
  if (mouse_start(minor) != OK) return(0);
  if (mouse_type == MS_QIMSI) qimsi_poll();
  return((ql_mtail != ql_mhead || mouse_buttons() != mouse_btn) ? 3 : 0);
}

PRIVATE int do_mouse(mp)
register message *mp;
{
  unsigned char pk[3 * 16];
  register struct proc *rp;
  phys_bytes user;
  int n, dx, dy, btn, any;
  unsigned short t;

  if (mp->COUNT <= 0) return(0);
  if ((n = mouse_start(mp->DEVICE & 0xFF)) != OK) return(n);
  rp = proc_addr(mp->PROC_NR);
  user = umap(rp, D, (vir_bytes) mp->ADDRESS, (vir_bytes) mp->COUNT);
  if (user == 0) return(EINVAL);
  if (mouse_type == MS_QIMSI) qimsi_poll();
  if (mp->m_type == DISK_WRITE) {	/* "reset" */
	ql_mtail = ql_mhead;
	return(mp->COUNT);
  }
  if (mp->COUNT < 3) return(EINVAL);

  n = 0;
  while (n + 3 <= sizeof(pk) && n + 3 <= mp->COUNT) {
	t = ql_mtail;
	dx = dy = 0;
	btn = mouse_btn;
	any = 0;
	while (t != ql_mhead) {
		register unsigned char *e = &ql_mring[t];
		int ndx = (signed char) e[0], ndy = (signed char) e[1];

		if (any && e[2] != btn) break;	/* a button changed: next packet */
		if (dx + ndx > 127 || dx + ndx < -127 || dy + ndy > 127 || dy + ndy < -127) break;
		dx += ndx; dy += ndy;
		btn = e[2];
		any = 1;
		t = (t + 4) & 0x1FF;
	}
	if (!any) {	/* QIMI and Thor have no interrupt for the buttons: sample them */
		int cur = mouse_buttons();

		if (cur == btn) break;
		btn = cur;
	}
	ql_mtail = t;
	mouse_btn = btn;
	pk[n++] = 0x80 | ((btn & 1) ? 0 : 4) | ((btn & 2) ? 0 : 1) | 2;
	pk[n++] = (unsigned char) dx;
	pk[n++] = (unsigned char) dy;
  }
  if (n == 0) return(EAGAIN);
  phys_copy((phys_bytes) pk, user, (phys_bytes) n);
  return(n);
}

/*===========================================================================*
 *				do_close				     *
 *===========================================================================*/
PRIVATE int do_close(mp)
register message *mp;
{
/* The last descriptor of a device that keeps state has been closed. */
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_VDU) { vdugfx(0); return(OK); }
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_MOUSE) {
	if (mouse_on && (mp->DEVICE & 0xFF) == mouse_type) mouse_off();
	return(OK);
  }
  return(do_qdos(mp));
}

/*===========================================================================*
 *				do_qdos					     *
 *===========================================================================*/
/* /dev/qdos: move files between Minix and QDOS file systems (qdos, qdosdir,
 * qdosread and qdoswrite use it).  One QDOS channel at a time.
 *   write (no channel open): a command, text:
 *	"r NAME"   open the QDOS file NAME for reading
 *	"w NAME"   create NAME (replacing it) for writing
 *	"d NAME"   open the directory NAME (e.g. "flp1_" or "win1_sub_")
 *   read:   the file data; for a directory the raw 64-byte QDOS file headers
 *   write (after "w"): the file data
 * The channel is closed when the last file descriptor is closed (DISK_CLOSE
 * from fs/device.c:ql_close), so it is not left open when a process dies.
 * QDOS text files use NL like Minix: no conversion. */
#define QF_IDLE		0
#define QF_READ		1
#define QF_WRITE	2
#define QF_DIR		3
#define DIRENT		64	/* size of a QDOS file header */

PRIVATE long qfchan;		/* open QDOS channel, 0 = none */
PRIVATE int qfmode;

PRIVATE int qerrno(err)
long err;
{
/* QDOS error code -> Minix errno. */
  switch (err) {
	case -6:  return(ENOMEM);	/* out of memory */
	case -7:  return(ENOENT);	/* not found (drive or file) */
	case -8:  return(EEXIST);	/* already exists */
	case -9:  return(EBUSY);	/* in use */
	case -11: return(ENOSPC);	/* drive full */
	case -12: return(EINVAL);	/* bad name */
	case -14: return(EROFS);	/* read only */
	default:  return(EIO);
  }
}

PRIVATE void qf_close()
{
  if (qfchan) qd_close(qfchan);
  qfchan = 0;
  qfmode = QF_IDLE;
}

PRIVATE int do_qdos(mp)
register message *mp;
{
  register struct proc *rp;
  char cmd[56], *p;
  phys_bytes user;
  long err, ch;
  int n, len, got, chunk, total, omode;

  if (mp->m_type == DISK_CLOSE) { qf_close(); return(OK); }
  if ((mp->DEVICE & 0xFF) != 0) return(ENXIO);
  if (mp->COUNT <= 0) return(0);
  rp = proc_addr(mp->PROC_NR);
  user = umap(rp, D, (vir_bytes) mp->ADDRESS, (vir_bytes) mp->COUNT);
  if (user == 0) return(EINVAL);

  if (mp->m_type == DISK_READ) {
	if (qfmode != QF_READ && qfmode != QF_DIR) return(EBADF);
	chunk = mp->COUNT;
	if (chunk > sizeof(iobuf)) chunk = sizeof(iobuf);
	if (qfmode == QF_DIR) {
		chunk -= chunk % DIRENT;
		if (chunk == 0) return(EINVAL);
	}
	got = 0;
	err = qd_fstrg(qfchan, iobuf, chunk, -1, &got);
	if (err != 0 && err != Q_ERR_EF && err != Q_ERR_NC) return(qerrno(err));
	if (got > 0) phys_copy((phys_bytes) iobuf, user, (phys_bytes) got);
	return(got);
  }

  /* DISK_WRITE */
  if (qfmode == QF_WRITE) {
	rp->p_physio = 1;		/* disable (un)shadowing */
	total = 0;
	while (total < mp->COUNT) {
		chunk = mp->COUNT - total;
		if (chunk > sizeof(iobuf)) chunk = sizeof(iobuf);
		phys_copy(user + total, (phys_bytes) iobuf, (phys_bytes) chunk);
		got = 0;
		err = qd_sstrg(qfchan, iobuf, chunk, -1, &got);
		if (err != 0 || got != chunk) {
			rp->p_physio = 0;
			return(err != 0 ? qerrno(err) : EIO);
		}
		total += chunk;
	}
	rp->p_physio = 0;
	return(total);
  }
  if (qfmode != QF_IDLE) return(EBADF);

  /* A command: "r NAME", "w NAME" or "d NAME". */
  len = mp->COUNT;
  if (len > sizeof(cmd) - 1) return(EINVAL);
  phys_copy(user, (phys_bytes) cmd, (phys_bytes) len);
  cmd[len] = 0;
  while (len > 0 && (cmd[len - 1] == '\n' || cmd[len - 1] == ' ' || cmd[len - 1] == '\r'))
	cmd[--len] = 0;
  if (cmd[1] != ' ' || cmd[2] == 0) return(EINVAL);
  p = cmd + 2;
  switch (cmd[0]) {
	case 'r': omode = 1; n = QF_READ; break;	/* old, shared */
	case 'w': omode = 3; n = QF_WRITE; break;	/* new, overwrite */
	case 'd': omode = 4; n = QF_DIR; break;		/* directory */
	default: return(EINVAL);
  }
  err = qd_open(p, omode, &ch);
  if (err != 0) return(qerrno(err));
  qfchan = ch;
  qfmode = n;
  return(mp->COUNT);
}

/*===========================================================================*
 *				do_rdwt					     *
 *===========================================================================*/
PRIVATE int do_rdwt(mp)
register message *mp;
{
/* Read or write DISK_READ/DISK_WRITE data of a drive that is a QDOS file. */

  register struct proc *rp;
  int drive, n, got, chunk;
  long pos, err, total, ch;
  phys_bytes user;
  char name[64];

  /* FS hands us the whole device number: major in the high byte. */
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_CTL) return(do_ctl(mp));
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_RTC) return(do_rtc(mp));
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_QDOS) return(do_qdos(mp));
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_VDU) return(do_vdu(mp));
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_MOUSE) return(do_mouse(mp));
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_FD) return(do_sect(mp, MAJ_FD));
  if (((mp->DEVICE >> 8) & 0xFF) == MAJ_SD) return(do_sect(mp, MAJ_SD));
  if (((mp->DEVICE >> 8) & 0xFF) != MAJ_FM) return(ENXIO);
  drive = mp->DEVICE & 0xFF;
#ifdef QLIO_NODISK
  return(EIO);
#endif
  if (drive >= NR_FM) return(ENXIO);
  if (ql_fm[drive][0] == 0) return(ENXIO);	/* not mapped to a file */
  if (mp->COUNT == 0) return(0);
  if (mp->COUNT < 0 || (mp->POSITION % SECTOR) != 0 || (mp->COUNT % SECTOR) != 0)
	return(EINVAL);
  rp = proc_addr(mp->PROC_NR);
  user = umap(rp, D, (vir_bytes) mp->ADDRESS, (vir_bytes) mp->COUNT);
  if (user == 0) return(EINVAL);

  if (dchan[drive] == 0) {
	err = qd_open(ql_fm[drive], 0, &ch);
	if (err != 0) return(qerrno(err));	/* no file, in use... */
	dchan[drive] = ch;
  }
  ch = dchan[drive];

  rp->p_physio = 1;		/* disable (un)shadowing */
  pos = mp->POSITION;
  total = 0;
  err = 0;
  while (total < mp->COUNT) {
	chunk = mp->COUNT - total;
	if (chunk > sizeof(iobuf)) chunk = sizeof(iobuf);
	if (qd_posab(ch, pos) != 0) { err = EIO; break; }
	if (mp->m_type == DISK_READ) {
		got = 0;
		qd_fstrg(ch, iobuf, chunk, -1, &got);	/* EOF: short count */
		for (n = got; n < chunk; n++) iobuf[n] = 0;
		phys_copy((phys_bytes) iobuf, user + total, (phys_bytes) chunk);
	} else {
		phys_copy(user + total, (phys_bytes) iobuf, (phys_bytes) chunk);
		got = 0;
		if (qd_sstrg(ch, iobuf, chunk, -1, &got) != 0 || got != chunk) {
			err = EIO;
			break;
		}
		fmdirty[drive] = 1;
		if (flush_in == 0) flush_in = FLUSH_TICKS;
	}
	pos += chunk;
	total += chunk;
  }
  rp->p_physio = 0;
  if (err) return(err);
  return((int) total);
}

/* The QDOS drivers keep what is written in slave blocks and may not write it to
 * the disk until the file is flushed or closed; the fm files are never closed. */
PRIVATE void fm_flush()
{
  int i;
  long e;

  flush_in = 0;
  for (i = 0; i < NR_FM; i++) {
	if (!fmdirty[i]) continue;
	fmdirty[i] = 0;
	if (dchan[i] == 0) continue;
	e = qd_flush(dchan[i]);
	if (e != 0 && e != -15L && e != -19L)	/* not known by the driver */
		printf("fm%d: write error, QDOS %d\n", i, (int) e);
  }
}

/*===========================================================================*
 *				keyboard				     *
 *===========================================================================*/
PUBLIC void kbdput(c, line)
int c;
int line;
{
  register int k;

  if ( (k = tty_buf_count(tty_driver_buf)) >= tty_buf_max(tty_driver_buf))
	return;			/* too many characters buffered: discard */
  k <<= 1;			/* each entry uses two bytes */
  tty_driver_buf[k+4] = c;
  tty_driver_buf[k+5] = line;
  tty_buf_count(tty_driver_buf)++;
}

PRIVATE void kbd_esc(c)
int c;
{
  kbdput('\033', CONSOLE);
  kbdput('[', CONSOLE);
  kbdput(c, CONSOLE);
}

PRIVATE void kbd_key(c, alt)
int c, alt;
{
/* Translate a QDOS key code into what a VT100 would send. */
  if (alt) {			/* ALT+key: the code after the 0xFF prefix */
	if (c >= 0xC0) return;
	kbdput(c | 0x80, CONSOLE);
	return;
  }
  switch (c) {
	case 0xC0: kbd_esc('D'); return;	/* left */
	case 0xC8: kbd_esc('C'); return;	/* right */
	case 0xD0: kbd_esc('A'); return;	/* up */
	case 0xD8: kbd_esc('B'); return;	/* down */
	case 0xC2: kbdput('\b', CONSOLE); return;	/* CTRL-left: delete left */
	case 0xCA: kbdput(0x7f, CONSOLE); return;	/* CTRL-right: DEL */
  }
  if (c >= 0x80) return;	/* other special keys: ignore */
  if (c == '\n') c = '\r';	/* ENTER sends CR like the ST keyboard; CRMOD maps it to NL */
  kbdput(c, CONSOLE);
}

/* Keyboard: QDOS' own keyboard driver (IPC polling, repeat, shift states)
 * fills the system keyboard queue (sysvar SV_KEYQ, $4C).  We take the codes
 * out of it directly, so input does not depend on which QDOS window has the
 * focus.  Queue header: +4 end, +8 next in, +12 next out, +16 first byte. */
#define SD_END	0x68		/* size of the window definition of a console channel */
#define SD_XINC	0x26		/* in it: the size of the cursor (2 words), */
#define SD_SCRB	0x32		/* the screen address */
#define SD_CURF	0x43		/* and the state of the cursor */
static long qwin[SD_END / 4 + 8 + 64];	/* window definition + private keyboard queue */
#define myq	(&qwin[SD_END / 4])

PRIVATE void kbd_takeq()
{
  /* Point SV_KEYQ at a queue of our own: the IPC keyboard driver inserts
   * the keys there while the BASIC console keeps reading the old one.
   * For QDOS a keyboard queue is always the end of a console channel: to flash
   * the cursor, and to go to the next queue when CTRL-C is typed, it looks at the
   * window definition just in front of the queue and follows its link.  So there
   * is one here, 0 by 0 pixels, so that there is no room to draw its cursor.  But
   * the cursor is on: BASIC, that goes on reading its line, takes the queue back
   * if the current one has none (and it left a red cursor on the screen).  The
   * window is not at the start of a screen (or Minerva would switch to it), and
   * the queue is linked to itself.  The code that changes the queue is also set to
   * one that no key gives: CTRL-C is a key for Minix. */
  unsigned char *q = (unsigned char *) myq;
  *(long *) (q - SD_END + SD_XINC) = 0x0006000AL;
  *(q - SD_END + SD_CURF) = 0xFF;
  *(short *) (q - SD_END + SD_SCRB + 2) = 1;
  *(short *) 0x28092L = 0x0100;			/* SV_CQCH */
  *(long *) (q + 0) = (long) q;
  *(long *) (q + 4) = (long) (q + 16 + 128);
  *(long *) (q + 8) = (long) (q + 16);
  *(long *) (q + 12) = (long) (q + 16);
  *(long *) 0x2804CL = (long) q;
}

PRIVATE void kbd_poll()
{
  register unsigned char *q, *out, *in;
  int c, s, alt;
  static int pend;

  q = (unsigned char *) myq;
  if (*(long *) 0x2804CL != (long) q) kbd_takeq();
  alt = pend;
  for (;;) {
	in = (unsigned char *) *(long *) (q + 8);
	out = (unsigned char *) *(long *) (q + 12);
	if (out == in) break;
	c = *out++;
	if (out >= (unsigned char *) *(long *) (q + 4)) out = q + 16;
	*(long *) (q + 12) = (long) out;
	if (c == 0xFF) { alt = 1; continue; }
	s = lock();
	kbd_key(c & 0xFF, alt);
	restore(s);
	alt = 0;
  }
  pend = alt;
  if (tty_buf_count(tty_driver_buf) > 0) rs_flush();
}

/*===========================================================================*
 *				serial lines				     *
 *===========================================================================*/
/* The speed of the lines.  A QL has one for both, so the last line opened or changed
 * sets it.  A Hermes in place of the 8049 receives at a different speed on each
 * line, and Minerva can also send at different speeds; with another ROM a line sets
 * the speed to send when it has something to send (rs_txspeed). */
PRIVATE int hermes = -1;	/* 1 there is a Hermes, 0 there is not, -1 not known yet */
PRIVATE int tx_split;		/* the ROM sends at a different speed on each line */
PRIVATE int tx_baud;		/* else: the speed set with MT.BAUD */

PRIVATE int rs_code(baud)
int baud;
{
/* The code of a speed: 0..7 = 19200, 9600 ... 300, 75; -1 = the QL does not have it. */
  int c, b;

  for (c = 0, b = 19200; c < 7; c++, b /= 2) if (b == baud) return(c);
  return(baud == 75 ? 7 : -1);
}

PRIVATE void rs_speed(i)
int i;
{
  int c;
  struct rs_struct *rs = &rs_struct[i];

  if (hermes < 0) hermes = qd_hermes();
  if (hermes) {
	if ((c = rs_code(rs->rs_baud)) < 0) return;
	qd_rxbaud(i, c);
	tx_split = (qd_txbaud(i, c) == 0);
	return;
  }
  if (rs->rs_baud != tx_baud) {
	qd_baud(rs->rs_baud);
	tx_baud = rs->rs_baud;
  }
}

PRIVATE void rs_txspeed(i)
int i;
{
/* Hermes without Minerva: line i is going to send. */
  int j;

  if (!hermes || tx_split || rs_struct[i].rs_baud == tx_baud) return;
  for (j = 0; j < NR_RS_LINES; j++)
	if (j != i && rs_struct[j].rs_left > 0) return;	/* not under the other one */
  tx_baud = rs_struct[i].rs_baud;
  qd_baud(tx_baud);
}

PRIVATE void rs_open(i)
int i;
{
/* (Re)open QDOS channel ser<i+1> with the wanted parameters. */
  struct rs_struct *rs = &rs_struct[i];
  char name[16];
  long ch;
  int n = 0;

  if (rs->rs_chan) { qd_close(rs->rs_chan); rs->rs_chan = 0; }
  name[n++] = 's'; name[n++] = 'e'; name[n++] = 'r';
  name[n++] = '1' + i;
  rs_speed(i);
  /* SERn[parity][handshake][protocol]: parity o/e (none = omitted), i = ignore the
   * handshake (the default: the line is often not wired) or h = wait for it to send
   * (stty cts), r = raw (no CR/LF or ^Z processing).  Try the full name, then fall
   * back to shorter ones the driver may prefer (they mean h). */
  {
	static char *sfx[] = { "ir", "r", "" };
	int e, t, k, p0 = n;
	char par;

	sfx[0] = rs->rs_cts ? "hr" : "ir";
	par = (rs->rs_parity == ODD ? 'o' : rs->rs_parity == EVEN ? 'e' : 0);
	for (t = 0; t < 4; t++) {
		n = p0;
		if (t == 0 && par) name[n++] = par;
		for (k = 0; t > 0 && sfx[t - 1][k]; k++) name[n++] = sfx[t - 1][k];
		if (t == 0) for (k = 0; sfx[0][k]; k++) name[n++] = sfx[0][k];
		name[n] = 0;
		e = qd_open(name, 0, &ch);
		if (e == 0) { rs->rs_chan = ch; break; }
	}
  }
  rs->rs_reconf = 0;
}

PRIVATE void rs_poll()
{
  register struct rs_struct *rs;
  struct tty_struct *tp;
  int i, c, s, n, got;

  for (i = 0; i < NR_RS_LINES; i++) {
	rs = &rs_struct[i];
	if (rs->rs_reconf) rs_open(i);
	if (rs->rs_chan == 0) {
		if (rs->rs_used && rs->rs_busy) {	/* QDOS has no such port */
			s = lock();
			tp = &tty_struct[i + NR_CONS];
			rs->rs_left = 0;
			tp->tty_outleft = 0;
			tp->tty_cum = EIO;
			rs->rs_used = FALSE;		/* the next access tries again */
			rs_write_done(i + NR_CONS);
			restore(s);
		}
		continue;
	}

	/* input */
	for (n = 0; n < 64; n++) {
		/* driver buffer full: leave the rest in QDOS' own input queue
		 * (do not read and drop bytes; the TTY task drains the buffer) */
		if (tty_buf_count(tty_driver_buf) >= tty_buf_max(tty_driver_buf)) break;
		if (tty_struct[i + NR_CONS].tty_incount + tty_buf_count(tty_driver_buf)
							>= TTY_IN_BYTES - 8) break;
		if (qd_fbyte(rs->rs_chan, 0, &c) != 0) break;
		s = lock();
		kbdput(c & 0xFF, i + NR_CONS);
		restore(s);
	}
	/* output */
	if (rs->rs_left > 0) rs_txspeed(i);
	while (rs->rs_left > 0) {
		if (qd_sbyte(rs->rs_chan, *rs->rs_next & 0xFF, 0) != 0) break;
		s = lock();
		rs->rs_next++;
		rs->rs_left--;
		restore(s);
	}
	if (rs->rs_busy && rs->rs_left == 0) {
		s = lock();
		rs_write_done(i + NR_CONS);
		restore(s);
	}
  }
  if (tty_buf_count(tty_driver_buf) > 0 || output_done > 0) rs_flush();
}

PRIVATE void rs_write_done(line)
int line;
{
/* The current rs_buf has been sent completely (was rs_write_int). */
  struct tty_struct *tp;
  struct rs_struct *rs;

  rs = &rs_struct[line - NR_CONS];
  tp = &tty_struct[line];
  rs->rs_busy = FALSE;
  rs->rs_next = &rs->rs_buf[0];
  if (tp->tty_outleft > 0) {
	serial_out(tp);			/* copy the next chunk to rs_buf */
	return;
  }
  if (tp->tty_waiting == WAITING) {
	tp->tty_waiting = COMPLETED;	/* mark this line as done */
	output_done++;			/* # of RS232 lines now completed */
  }
}

PUBLIC void rs_flush()
{
  int s = lock();

  flush_flag = 0;
  if (tty_buf_count(tty_driver_buf) == 0 && output_done == 0) {
	restore(s);
	return;
  }
  interrupt(TTY);		/* send a message to the tty task */
  restore(s);
}

PRIVATE void start_rs232(tp)
struct tty_struct *tp;
{
  int old_state;

  old_state = lock();
  serial_out(tp);
  restore(old_state);
}

PRIVATE void serial_out(tp)
register struct tty_struct *tp;
{
  int bytes = 0;
  int line;
  char c, *limit;
  register struct rs_struct *rs;
  char *charptr = (char *)tp->tty_phys;

  if (tp->tty_inhibited != RUNNING) return;

  line = tp - &tty_struct[0];
  rs = &rs_struct[line - NR_CONS];
  limit = &rs->rs_buf[RS_BUF_SIZE - SPARE];

  while (tp->tty_outleft > 0 && (rs->rs_next + rs->rs_left) < limit) {
	c = *charptr++;
	bytes++;
	tp->tty_outleft--;
	if (c < ' ') {
		rs_expand(tp, rs, c);
	} else {
		*(rs->rs_next + rs->rs_left) = c;
		rs->rs_left++;
		tp->tty_column++;
	}
  }
  tp->tty_cum += bytes;
  tp->tty_phys += bytes;

  if (!rs->rs_busy) rs->rs_busy = TRUE;	/* qdos poll sends it */
}

PUBLIC void rs_out_char(tp, c)
register struct tty_struct *tp;
char c;
{
/* Output a character on an RS232 line (echo). */
  int line, old_state;
  register struct rs_struct *rs;

  old_state = lock();
  line = tp - tty_struct;
  rs = &rs_struct[line - NR_CONS];
  if (rs->rs_next + rs->rs_left == &rs->rs_buf[RS_BUF_SIZE]) {
	restore(old_state);
	return;			/* full */
  }
  rs_expand(tp, rs, c);
  if (!rs->rs_busy) rs->rs_busy = TRUE;
  restore(old_state);
}

PRIVATE void rs_expand(tp, rs, c)
register struct tty_struct *tp;
register struct rs_struct *rs;
char c;
{
  int mode, count, count1;
  char *deposit;

  mode = tp->tty_mode;
  deposit = rs->rs_next + rs->rs_left;

  switch(c) {
	case '\b':
		tp->tty_column -= 2;
		break;
	case '\r':
		tp->tty_column = -1;
		break;
	case '\n':
		if (mode & CRMOD) {
			*deposit++ = '\r';
			rs->rs_left++;
			tp->tty_column = -1;
		}
		break;
	case '\t':
	 	count = 8 - (tp->tty_column % 8);
		count1 = count;
		if ((mode & XTABS) == XTABS) {
			while (count1--) *deposit++ = ' ';
			rs->rs_left += count;
			tp->tty_column += count;
			return;
		} else {
			tp->tty_column += count - 1;
		}
  }
  *deposit = c;
  rs->rs_left++;
  tp->tty_column++;
}

PUBLIC int tty_o_done()
{
/* A write request on an RS232 line has completed.  Send FS a message. */
  int replyee, caller, old_state;
  struct tty_struct *tp;

  old_state = lock();
  for (tp = &tty_struct[NR_CONS]; tp < &tty_struct[NR_CONS+NR_RS_LINES]; tp++){
	if (tp->tty_waiting == COMPLETED) {
		replyee = (int) tp->tty_otcaller;
		caller = (int) tp->tty_outproc;
		tty_reply(REVIVE, replyee, caller, tp->tty_cum, 0L, 0L);
		tp->tty_waiting = NOT_WAITING;
		output_done--;
		restore(old_state);
		(proc_addr(tp->tty_outproc))->p_physio = 0;
		return(1);
	}
  }
  restore(old_state);
  return(0);
}

PUBLIC void rs_sig(tp)
struct tty_struct *tp;
{
/* Called when a DEL character is typed.  It resets the output. */
  int line;
  struct rs_struct *rs;

  line = tp - tty_struct;
  rs = &rs_struct[line - NR_CONS];
  rs->rs_left = 0;
  rs->rs_busy = FALSE;
  rs->rs_next = &rs->rs_buf[0];
}

PUBLIC void init_rs232()
{
  register struct tty_struct *tp;
  register struct rs_struct *rs;

  for (tp = &tty_struct[NR_CONS]; tp < &tty_struct[NR_CONS+NR_RS_LINES]; tp++){
	tp->tty_inhead = tp->tty_inqueue;
	tp->tty_intail = tp->tty_inqueue;
	tp->tty_mode = RAW | BITS8;
	tp->tty_devstart = (int (*)())start_rs232;
	tp->tty_erase	= ERASE_CHAR;
	tp->tty_kill	= KILL_CHAR;
	tp->tty_intr	= INTR_CHAR;
	tp->tty_quit	= QUIT_CHAR;
	tp->tty_xon	= XON_CHAR;
	tp->tty_xoff	= XOFF_CHAR;
	tp->tty_eof	= EOT_CHAR;
	tp->tty_makebreak = ONE_INT;
	tp->tty_speed = ((DEF_BAUD/100) << 8) | (DEF_BAUD/100);
  }
  for (rs = &rs_struct[0]; rs < &rs_struct[NR_RS_LINES]; rs++) {
	rs->rs_next = &rs->rs_buf[0];
	rs->rs_left = 0;
	rs->rs_busy = FALSE;
	rs->rs_baud = DEF_BAUD;
	rs->rs_parity = NONE;
	rs->rs_cts = FALSE;
	rs->rs_reconf = 0;
	rs->rs_used = FALSE;	/* the channel is opened by rs_use() */
  }
}

PUBLIC void rs_use(line)
int line;			/* any tty line number */
{
/* A process reads or writes the line: the first time, have its channel opened.
 * A line that nobody uses stays closed: with both open, the 8049 shares its only
 * receiver between them, and a sender that ignores the handshake (a mouse) could
 * lose bytes or have them delivered to the other line. */
  struct rs_struct *rs;

  if (line < NR_CONS || line >= NR_CONS + NR_RS_LINES) return;
  rs = &rs_struct[line - NR_CONS];
  if (rs->rs_used) return;
  rs->rs_used = TRUE;
  rs->rs_reconf = 1;
}

PUBLIC void set_uart(line, mode, speeds)
int line;			/* which line number (>= NR_CONS) */
int mode;			/* sgtty.h sg_mode word */
int speeds;			/* low byte is input speed, next is output */
{
/* Record the line parameters; the I/O task reopens the QDOS channel. */
  int in_baud, parity, cts;
  struct rs_struct *rs = &rs_struct[line - NR_CONS];

  in_baud = 100 * (speeds & BYTE);
  if (in_baud == 100) in_baud = 110;
  parity = NONE;
  if (mode & ODDP) parity = ODD;
  if (mode & EVENP) parity = EVEN;
  cts = (mode & CTSFLOW) != 0;
  if (in_baud != rs->rs_baud || parity != rs->rs_parity || cts != rs->rs_cts) {
	rs->rs_baud = in_baud;
	rs->rs_parity = parity;
	rs->rs_cts = cts;
	if (rs->rs_used) rs->rs_reconf = 1;
  }
  tty_struct[line].tty_speed = (((100 * ((speeds >> 8) & BYTE)) / 100) << 8) | (in_baud / 100);
}
