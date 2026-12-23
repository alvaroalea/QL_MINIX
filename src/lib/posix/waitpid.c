#include <lib.h>
#include <sys/wait.h>

/* Minix/QL: waitpid() on top of WAIT.  m1_i1 = 1 asks MM not to block (WNOHANG: 0 = no
 * child has exited yet).  A pid > 0 keeps waiting (blocking) until that child comes. */
PUBLIC int waitpid(pid, status, options)
int pid;
int *status;
int options;
{
  int k;

  for (;;) {
	k = callm1(MM, WAIT, options & WNOHANG, 0, 0, NIL_PTR, NIL_PTR, NIL_PTR);
	if (k > 0 && status != 0) *status = _M.m2_i1;
	if (k <= 0 || pid <= 0 || k == pid || (options & WNOHANG)) return(k);
  }
}
