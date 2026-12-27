/* This file handles the 4 system calls that get and set uids and gids.
 * It also handles getpid().  The code for each one is so tiny that it hardly
 * seemed worthwhile to make each a separate function.
 */

#include "mm.h"
#include <minix/callnr.h>
#include <minix/com.h>
#include <sys/utsname.h>
#include "mproc.h"
#include "param.h"

/*===========================================================================*
 *				do_getset				     *
 *===========================================================================*/
PUBLIC int do_getset()
{
/* Handle GETUID, GETGID, GETPID, SETUID, SETGID.  The three GETs return
 * their primary results in 'r'.  GETUID and GETGID also return secondary
 * results (the effective IDs) in 'result2', which is returned to the user.
 */

  register struct mproc *rmp = mp;
  register int r;

  switch(mm_call) {
	case GETUID:
		r = rmp->mp_realuid;
		result2 = rmp->mp_effuid;
		break;

	case GETGID:
		r = rmp->mp_realgid;
		result2 = rmp->mp_effgid;
		break;

	case GETPID:
		r = mproc[who].mp_pid;
		result2 = mproc[rmp->mp_parent].mp_pid;
		break;

	case SETUID:
		if (rmp->mp_realuid != usr_id && rmp->mp_effuid != SUPER_USER)
			return(EPERM);
		rmp->mp_realuid = usr_id;
		rmp->mp_effuid = usr_id;
		tell_fs(SETUID, who, usr_id, usr_id);
		r = OK;
		break;

	case SETGID:
		if (rmp->mp_realgid != grpid && rmp->mp_effuid != SUPER_USER)
			return(EPERM);
		rmp->mp_realgid = grpid;
		rmp->mp_effgid = grpid;
		tell_fs(SETGID, who, grpid, grpid);
		r = OK;
		break;
  }

  return(r);
}

/*===========================================================================*
 *				do_setsid				     *
 *===========================================================================*/
PUBLIC int do_setsid()
{
/* SETSID (not in Minix 1.5): the caller becomes the leader of a new process
 * group (pgrp = pid) and loses its control terminal; the next terminal it
 * opens becomes the new one.  Needed for ptys: signals from the keyboard
 * characters go to the group of the terminal's leader.  Returns the pid.
 */
  register struct mproc *rmp = mp;

  rmp->mp_procgrp = rmp->mp_pid;
  tell_fs(SETSID, who, 0, 0);
  return(rmp->mp_pid);
}

/* Set by the build (ql/build_sys.sh): date of the build and git commit. */
#ifndef UTS_VERSION
#define UTS_VERSION	"unknown"
#endif
#ifndef UTS_ID
#define UTS_ID		"unknown"
#endif

/* sysname, nodename, release, version, machine, idnumber */
PRIVATE struct utsname uts = {
  "Minix", "ql", "1.5", UTS_VERSION, "m68000", UTS_ID
};

/*===========================================================================*
 *				do_uname				     *
 *===========================================================================*/
PUBLIC int do_uname()
{
/* UNAME (not in Minix 1.5): copy the names of this system to the caller.  They
 * are kept here, in the system image, so programs never have to be recompiled.
 */
  return(mem_copy(MM_PROC_NR, D, (long) &uts, who, D, (long) addr,
						(long) sizeof(uts)));
}
