/* Minix/QL: the start-up screen of MGR without the 40 KB of pictures of copyright.c (the
 * rotating globe and the notice are bitmaps compiled into the server there).  The notice
 * itself is kept: it is drawn as text, and goes on to be part of the documentation
 * (/usr/mgr/COPYRIGHT).  The screen saver / lock is saver(), below: the stars of copyright.c. */
#ifdef QLMINIX
#include <mgr/bitblit.h>
#include <mgr/font.h>
#include <mgr/share.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/time.h>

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

/* The flight through the stars of copyright.c (S. Hawley, S. Uhler, V. Broman), with fewer of
 * them; the near ones are bigger. */
#define NSTARS	40
#define MAXZ	500		/* maximum depth */
#define SPEED	8		/* depth per step */
#define FRAME	40000L		/* pause between steps, microseconds */
#define Coord()	((short) ((rand() - 0x4000) * 2))	/* rand() has 15 bits here, no negative numbers */

static struct st { short x, y, z; } stars[NSTARS];
static int clockwise = 0;

/* Draw or erase a star; 0 if it is out of the screen. */
static int plot(where, s, op)
BITMAP *where;
register struct st *s;
int op;
{
  int x = s->x / s->z + BIT_WIDE(where) / 2;
  int y = s->y / s->z + BIT_HIGH(where) / 2;
  int size = s->z < 130 ? 3 : s->z < 300 ? 2 : 1;

  if (x < 0 || x > BIT_WIDE(where) - size || y < 0 || y > BIT_HIGH(where) - size) return 0;
  bit_blit(where, x, y, size, size, op, (BITMAP *) 0, 0, 0);
  return 1;
}

static void fly(where)
BITMAP *where;
{
  register struct st *s;
  short x, y;

  for (s = stars; s < stars + NSTARS; s++) {
	plot(where, s, BIT_CLR);
	s->z -= SPEED;
	x = s->x; y = s->y;
	if (clockwise) { x += y >> 5; y -= x >> 5; }
	else { x -= y >> 5; y += x >> 5; }
	s->x = x; s->y = y;
	if (s->z <= 0 || !plot(where, s, BIT_SET)) {	/* it went past us */
		s->x = Coord(); s->y = Coord(); s->z = MAXZ;
		plot(where, s, BIT_SET);
	}
  }
}

/* Screen saver: stars until something is typed.  With a password (as in /etc/passwd), until it
 * is typed with RETURN; a wrong one turns the stars the other way.  Without one, a move of the
 * mouse (a descriptor, < 0: do not look at it) ends it too. */
void saver(where, password, mouse)
BITMAP *where;
char *password;
int mouse;
{
  static char buf[64];
  extern char *crypt();
  struct timeval tv;
  struct st *s;
  fd_set in;
  int n = 0;
  char c;

  srand((unsigned) time((long *) 0));
  bit_blit(where, 0, 0, BIT_WIDE(where), BIT_HIGH(where), BIT_CLR, (BITMAP *) 0, 0, 0);
  for (s = stars; s < stars + NSTARS; s++) {
	s->x = Coord(); s->y = Coord(); s->z = rand() % MAXZ + 1;
  }
  for (;;) {
	fly(where);
	FD_ZERO(&in);
	FD_SET(0, &in);
	if (*password == 0 && mouse >= 0) FD_SET(mouse, &in);
	tv.tv_sec = 0; tv.tv_usec = FRAME;
	if (select(FD_SETSIZE, &in, (fd_set *) 0, (fd_set *) 0, &tv) <= 0) continue;
	if (*password == 0) {
		if (FD_ISSET(0, &in)) read(0, &c, 1);
		break;
	}
	if (read(0, &c, 1) != 1) continue;
	if (c == '\r' || c == '\n') {
		buf[n] = 0; n = 0;
		if (strcmp(password, crypt(buf, password)) == 0) break;
		clockwise = !clockwise;
	} else if (c == '\b' || c == 0177) {
		if (n > 0) n--;
	} else if (n < sizeof buf - 1) buf[n++] = c;
  }
  memset(buf, 0, sizeof buf);
}
#endif
