#include <lib.h>
#include <sys/utsname.h>

/* Minix/QL: the names come from MM, that is, from the running system image. */
PUBLIC int uname(name)
struct utsname *name;
{
  return(callm1(MM, UNAME, 0, 0, 0, (char *) name, NIL_PTR, NIL_PTR));
}
