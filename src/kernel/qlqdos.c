/* qlqdos.c - thin wrappers over QDOS traps #2/#3 for the Minix tasks.
 * All of them go through qdos() == TRAP #5 with d0=4. */
#include "qlqdos.h"

extern int qdos();

static long call(trap, op, d1, d2, d3, a0, a1, r)
int trap, op;
long d1, d2, d3, a0, a1;
struct qregs *r;
{
  int i;

  for (i = 0; i < 8; i++) r->d[i] = 0;
  for (i = 0; i < 6; i++) r->a[i] = 0;
  r->d[0] = op;
  r->d[1] = d1;
  r->d[2] = d2;
  r->d[3] = d3;
  r->a[0] = a0;
  r->a[1] = a1;
  r->trap = trap;
  qdos(r);
  return r->d[0];
}

/* MT.LXINT / MT.RXINT: link in / remove an external interrupt server (block = {next, routine}) */
long qd_lxint(link)
long link;
{
  struct qregs r;
  return call(1, 0x1A, 0L, 0L, 0L, link, 0L, &r);
}

long qd_rxint(link)
long link;
{
  struct qregs r;
  return call(1, 0x1B, 0L, 0L, 0L, link, 0L, &r);
}

long qd_open(name, mode, chan)
char *name;
int mode;
long *chan;
{
  char buf[2 + 48] __attribute__((aligned(4)));
  struct qregs r;
  int n;
  long err;

  for (n = 0; name[n] != 0 && n < 48; n++) buf[2 + n] = name[n];
  buf[0] = 0;
  buf[1] = n;
  err = call(2, 1, -1L, 0L, (long)mode, (long)buf, 0L, &r);	/* IO.OPEN */
  *chan = r.a[0];
  return err;
}

/* FS.FLUSH: write the slave blocks of a file to the disk */
long qd_flush(chan)
long chan;
{
  struct qregs r;
  return call(3, 0x41, 0L, 0L, -1L, chan, 0L, &r);
}

long qd_close(chan)
long chan;
{
  struct qregs r;
  return call(2, 2, 0L, 0L, 0L, chan, 0L, &r);			/* IO.CLOSE */
}

long qd_fbyte(chan, timeout, byte)
long chan;
int timeout;
int *byte;
{
  struct qregs r;
  long err = call(3, 1, 0L, 0L, (long)timeout, chan, 0L, &r);	/* IO.FBYTE */

  *byte = (int)(r.d[1] & 0xFF);
  return err;
}

long qd_sbyte(chan, byte, timeout)
long chan;
int byte, timeout;
{
  struct qregs r;
  return call(3, 5, (long)byte, 0L, (long)timeout, chan, 0L, &r); /* IO.SBYTE */
}

long qd_fstrg(chan, buf, n, timeout, got)
long chan;
char *buf;
int n, timeout, *got;
{
  struct qregs r;
  long err = call(3, 3, 0L, (long)n, (long)timeout, chan, (long)buf, &r);

  *got = (int)(r.d[1] & 0xFFFF);				/* IO.FSTRG */
  return err;
}

long qd_sstrg(chan, buf, n, timeout, sent)
long chan;
char *buf;
int n, timeout, *sent;
{
  struct qregs r;
  long err = call(3, 7, 0L, (long)n, (long)timeout, chan, (long)buf, &r);

  *sent = (int)(r.d[1] & 0xFFFF);				/* IO.SSTRG */
  return err;
}

long qd_posab(chan, pos)
long chan, pos;
{
  struct qregs r;
  return call(3, 0x42, pos, 0L, -1L, chan, 0L, &r);		/* FS.POSAB */
}

long qd_posabr(chan, pos, now)
long chan, pos, *now;
{
/* The same, and tell the position that the driver has set. */
  struct qregs r;
  long err = call(3, 0x42, pos, 0L, -1L, chan, 0L, &r);

  *now = r.d[1];
  return err;
}

long qd_baud(rate)
int rate;
{
  struct qregs r;
  return call(1, 0x12, (long)rate, 0L, 0L, 0L, 0L, &r);		/* MT.BAUD */
}

long qd_cure(chan)
long chan;
{
  struct qregs r;
  return call(3, 0x0E, 0L, 0L, -1L, chan, 0L, &r);		/* SD.CURE */
}

long qd_susjb(job)
long job;
{
  struct qregs r;
  return call(1, 0x08, job, 0L, -1L, 0L, 0L, &r);		/* MT.SUSJB */
}

/* The QDOS clock counts seconds since 1 Jan 1961; Unix time since 1 Jan 1970.
 * 9 years with 2 leap days (1964, 1968): 3287 days. */
#define QDOS_TO_UNIX	283996800UL

long qd_rtc_get(t)
long *t;
{
  struct qregs r;
  long err = call(1, 0x13, 0L, 0L, 0L, 0L, 0L, &r);		/* MT.RCLCK */
  unsigned long q = (unsigned long) r.d[1];

  *t = (q < QDOS_TO_UNIX) ? 0L : (long) (q - QDOS_TO_UNIX);
  return err;
}

long qd_rtc_set(t)
long t;
{
  struct qregs r;
  return call(1, 0x14, (long) ((unsigned long) t + QDOS_TO_UNIX), 0L, 0L, 0L, 0L, &r); /* MT.SCLCK */
}

static int ipcom(blk)
char *blk;
{
/* MT.IPCOM: order, number of parameters, their lengths (2 bits each: 0 = 4 bits, 2 = 8 bits,
 * 1 = none; the first one in the low bits of the fourth byte), the parameters and the length
 * of the answer. */
  struct qregs r;
  int i;

  for (i = 0; i < 8; i++) r.d[i] = 0;
  for (i = 0; i < 6; i++) r.a[i] = 0;
  r.d[0] = 0x11;
  r.a[3] = (long) blk;
  r.trap = 1;
  qdos(&r);
  return (int)(r.d[1] & 0xFF);
}

int qd_hermes()
{
/* Is the IPC a Hermes?  The order $C with 9 turns on its extensions, and then the test
 * order $F answers the complement of its byte.  For an 8049, $C 9 is $C 1: the
 * microdrive sensitivity line stays as it was, high. */
  static char on[8]  __attribute__((aligned(2))) = { 0xC, 1, 0, 0, 0, 0, 9, 1 };
  static char tst[8] __attribute__((aligned(2))) = { 0xF, 1, 0, 0, 0, 2, 0, 2 };

  ipcom(on);
  tst[6] = 0x5A;
  if (ipcom(tst) != 0xA5) return 0;
  tst[6] = 0x0F;
  return ipcom(tst) == 0xF0;
}

void qd_rxbaud(line, code)
int line, code;
{
/* Hermes (RXBAUD%): line 0 or 1 receives at the speed 'code' whatever MT.BAUD says ($40). */
  static char blk[10] __attribute__((aligned(2))) = { 0xC, 2, 0, 0, 0, 8, 13, 0, 2 };

  blk[7] = (line << 7) | 0x40 | code;
  ipcom(blk);
}

long qd_txbaud(line, code)
int line, code;
{
/* Minerva: line 0 or 1 sends at the speed 'code' whatever the plain MT.BAUD says ($10).
 * An error in the other ROMs. */
  struct qregs r;
  return call(1, 0x12, 0xFF80L | (line << 6) | 0x10 | code, 0L, 0L, 0L, 0L, &r);
}

int qd_keyrow(row)
int row;
{
  /* IPC command 9: KEYROW.  Returns the 8 key bits of matrix row ROW. */
  static char blk[8] __attribute__((aligned(2))) = { 9, 1, 0, 0, 0, 0, 0, 2 };

  blk[6] = row;
  return ipcom(blk);
}

long qd_rjob(job)
long job;
{
  struct qregs r;
  return call(1, 0x05, job, 0L, 0L, 0L, 0L, &r);		/* MT.RJOB */
}
