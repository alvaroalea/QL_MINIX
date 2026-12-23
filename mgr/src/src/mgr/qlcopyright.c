/* Minix/QL: the start-up screen of MGR without the 40 KB of pictures of copyright.c (the
 * rotating globe and the notice are bitmaps compiled into the server there).  The notice
 * itself is kept: it is drawn as text, and goes on to be part of the documentation
 * (/usr/mgr/COPYRIGHT).  The screen saver / lock (password given) is not supported. */
#ifdef QLMINIX
#include <mgr/bitblit.h>
#include <mgr/font.h>
#include <mgr/share.h>
#include <string.h>
#include <unistd.h>

#include "defs.h"
#include "proto.h"
#include "colormap.h"
#include "copyright.h"
#include "subs.h"
#include "font_subs.h"
#include "get_menus.h"

void copyright(where, password)
BITMAP *where;
char *password;
{
  static char *lines[] = {
	"MGR window manager",
	"Copyright (c) 1987, 1988 Bellcore. All Rights Reserved.",
	"Permission is granted to copy or use this program, EXCEPT that it may not",
	"be sold for profit; the copyright notice must be reproduced on copies, and",
	"credit given to Bellcore. Bellcore makes no warranty and accepts no liability.",
	"Port to Minix/QL: see /usr/mgr/COPYRIGHT",
	0
  };
  int i, y;

  if (*password) return;
  bit_blit(where, 0, 0, BIT_WIDE(where), BIT_HIGH(where), BIT_CLR, (BITMAP *) 0, 0, 0);
  y = (BIT_HIGH(where) - 8 * font->head.high) / 2;
  for (i = 0; lines[i]; i++) {
	int x = (BIT_WIDE(where) - (int) strlen(lines[i]) * font->head.wide) / 2;
	put_str(where, x < 0 ? 0 : x, y + i * 2 * font->head.high, font, BIT_SRC, lines[i]);
  }
  sleep(3);
}
#endif
