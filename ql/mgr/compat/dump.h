/* The header of the old MGR for bitmap files; the print filters (clients/Misc) include it.
 * They set LLITOUT (no output processing) in the printer line: here they are plain filters. */
#ifndef _DUMP_H
#define _DUMP_H
#include <stdio.h>
#include <mgr/bitblit.h>
#include <mgr/mgr.h>
#ifndef SYSV
#define SYSV
#endif
#define B_HSIZE sizeof(struct b_header)
#define B_OHSIZE sizeof(struct old_b_header)
#define TIOCLGET 0
#define TIOCLSET 0
#define LLITOUT 0
#endif
