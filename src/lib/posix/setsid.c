#include <lib.h>

PUBLIC int setsid()
{
  return(callm1(MM, SETSID, 0, 0, 0, NIL_PTR, NIL_PTR, NIL_PTR));
}
