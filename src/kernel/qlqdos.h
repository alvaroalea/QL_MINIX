/* qlqdos.h - calling the QDOS ROM from Minix tasks (see qdoscall in qlmpx.s) */
#ifndef _QLQDOS_H
#define _QLQDOS_H

struct qregs {			/* register block for the QDOS call */
  long d[8];
  long a[6];
  long pad;
  short trap;			/* 1, 2 or 3: which QDOS trap to execute */
};

#define Q_ERR_NC	(-1L)	/* not complete */
#define Q_ERR_EF	(-10L)	/* end of file */

long qd_open();		/* (char *name, int mode, long *chan) -> err */
long qd_close();	/* (long chan) -> err */
long qd_flush();	/* (long chan) -> err */
long qd_fbyte();	/* (long chan, int timeout, int *byte) -> err */
long qd_sbyte();	/* (long chan, int byte, int timeout) -> err */
long qd_fstrg();	/* (long chan, char *buf, int n, int timeout, int *got) */
long qd_sstrg();	/* (long chan, char *buf, int n, int timeout, int *sent) */
long qd_baud();	/* (int rate) */
int qd_hermes();	/* () -> 1 if the IPC is a Hermes */
void qd_rxbaud();	/* (int line, int code): Hermes, speed to receive */
long qd_txbaud();	/* (int line, int code): Minerva, speed to send */
long qd_posab();	/* (long chan, long pos) -> err */
long qd_posabr();	/* (long chan, long pos, long *now) -> err */
long qd_cure();	/* (long chan) enable the cursor (keyboard focus) */
int qd_keyrow();	/* (int row) -> 8 key bits (IPC KEYROW) */
long qd_rjob();	/* (long job) remove a job */
long qd_susjb();	/* (long job) suspend a job indefinitely */
long qd_lxint();	/* (long link) MT.LXINT: external interrupt server */
long qd_rxint();	/* (long link) MT.RXINT */
long qd_rtc_get();	/* (long *unixtime) QL clock (MT.RCLCK) as Unix seconds, 0 if before 1970 */
long qd_rtc_set();	/* (long unixtime) set the QL clock (MT.SCLCK) */
#endif
