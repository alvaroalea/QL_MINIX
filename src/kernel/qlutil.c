/* qlutil.c - basic copy routines of the kernel (replaces copy68k.s).
 * phys addresses are real QL addresses: there is no MMU. */
#include "kernel.h"

/* phys_copy() is in qlsys.s: gcc -mshort miscompiles long counters. */

PUBLIC void copyclicks(src, dst, nclicks)
phys_clicks src, dst, nclicks;
{
  phys_copy((phys_bytes)src << CLICK_SHIFT, (phys_bytes)dst << CLICK_SHIFT,
	    (phys_bytes)nclicks << CLICK_SHIFT);
}

/* zeroclicks() and flipclicks() are in qlsys.s */
