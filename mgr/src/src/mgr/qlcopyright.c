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

#define MAXROW	24
#define MAXCOL	80

/* The notice is folded between words to the width of the screen (64 characters
 * with the 8 pixel font). */
void copyright(where, password)
BITMAP *where;
char *password;
{
  static char *text[] = {
	"MGR window manager",
	"Copyright (c) 1987, 1988 Bellcore. All Rights Reserved.",
	"Permission is granted to copy or use this program, EXCEPT that it may not be sold for profit; the copyright notice must be reproduced on copies, and credit given to Bellcore. Bellcore makes no warranty and accepts no liability.",
	"Port to Minix/QL: see /usr/mgr/COPYRIGHT",
	0
  };
  static char row[MAXROW][MAXCOL + 1];
  int i, n, y, len, step;
  int cols = BIT_WIDE(where) / font->head.wide - 2;	/* a margin of one on each side */
  char *p;

  if (*password) return;
  if (cols > MAXCOL) cols = MAXCOL;
  for (i = n = 0; text[i]; i++) {
	for (p = text[i]; *p && n < MAXROW; n++) {
		len = strlen(p);
		if (len > cols) {
			for (len = cols; len > 0 && p[len] != ' '; len--) ;
			if (len == 0) len = cols;	/* a word longer than the row */
		}
		strncpy(row[n], p, len);
		row[n][len] = 0;
		p += len;
		while (*p == ' ') p++;
	}
	if (text[i + 1] && n < MAXROW) row[n++][0] = 0;	/* an empty row between paragraphs */
  }

  bit_blit(where, 0, 0, BIT_WIDE(where), BIT_HIGH(where), BIT_CLR, (BITMAP *) 0, 0, 0);
  step = font->head.high + font->head.high / 2;
  if (n * step > BIT_HIGH(where)) step = font->head.high;
  y = (BIT_HIGH(where) - n * step) / 2;
  if (y < 0) y = 0;
  for (i = 0; i < n; i++) if (row[i][0])
	put_str(where, (BIT_WIDE(where) - (int) strlen(row[i]) * font->head.wide) / 2,
						y + i * step, font, BIT_SRC, row[i]);
  sleep(4);
}
#endif
