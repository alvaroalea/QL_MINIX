/* QL screen support: open, mode switch, palette stubs, timestamp */
#include <sys/types.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "ql.h"

int bit_debug;
char op_invert[16] = { 15, 7, 11, 3, 13, 5, 9, 1, 14, 6, 10, 2, 12, 4, 8, 0 };

static struct qldev dev;
static int dev_open;
static int shared;	/* the screen belongs to another program (MGR): only look and draw */

static long field(s, key)
char *s, *key;
{
  char *p = strstr(s, key);

  return p ? atol(p + strlen(key)) : -1L;
}

/* row stride and byte step of a bitmap */
long ql_stride(BITMAP *m)
{
  if (IS_SCREEN(m)) return m->deviceinfo ? ((struct qldev *) m->deviceinfo)->stride : 128L;
  return bit_linesize(m->primary->wide, 1);
}

int ql_step(BITMAP *m)
{
  return IS_SCREEN(m) ? 2 : 1;
}

unsigned char *ql_addr(BITMAP *m, int x, int y)
{
  return (unsigned char *) m->data + (long) y * ql_stride(m) + (long) (x >> 3) * ql_step(m);
}

/* open the display: ask /dev/vdu where the frame buffer is.  The text console keeps
 * the screen until bit_grafscreen(). */
DATA *bit_initscreen(char *name, int *width, int *height, unsigned char *depth, void **devi)
{
  char info[160], *e;
  int n, fd;
  long base;

  bit_debug = getenv("BIT_DEBUG") != NULL;
  if (dev_open) return (DATA *) 0;
  if ((fd = open(name, O_RDWR)) < 0) return (DATA *) 0;
  n = read(fd, info, sizeof(info) - 1);
  if (n <= 0) { close(fd); return (DATA *) 0; }
  info[n] = 0;
  base = field(info, "base=");
  dev.stride = field(info, "stride=");
  *width = (int) field(info, "width=");
  *height = (int) field(info, "height=");
  if (base <= 0 || dev.stride <= 0 || *width <= 0 || *height <= 0 || field(info, "planes=") != 2) {
	close(fd);
	return (DATA *) 0;
  }
  shared = field(info, "gfx=") == 1;
  dev.planes = 3;
  if ((e = getenv("MGRPLANES")) != NULL) {
	if (strcmp(e, "g") == 0) dev.planes = 1;
	else if (strcmp(e, "r") == 0) dev.planes = 2;
  }
  dev.fd = fd;
  dev_open = 1;
  fcntl(fd, F_SETFD, FD_CLOEXEC);
  *depth = 1;
  *devi = &dev;
  return (DATA *) base;
}

void bit_grafscreen(void)
{
  if (dev_open && !shared) write(dev.fd, "graphics", 8);
}

void bit_textscreen(void)
{
  if (dev_open && !shared) write(dev.fd, "text", 4);
}

/* free the display: the console comes back when /dev/vdu is closed */
void display_close(BITMAP *bitmap)
{
  if (IS_SCREEN(bitmap) && IS_PRIMARY(bitmap) && dev_open) {
	bit_textscreen();
	close(dev.fd);
	dev_open = 0;
  }
}

/* 1/100 s since the first call (the QL clock has a resolution of 1 s) */
int timestamp(void)
{
  static long t0;
  long t;

  t = (long) time((time_t *) 0);
  if (t0 == 0) t0 = t;
  return (int) ((t - t0) * 100L);
}

/* the display has no palette; a pixel is on or off */
unsigned int fg_color_idx(void) { return 1; }

void setpalette(BITMAP *bp, unsigned int index, unsigned int red, unsigned int green, unsigned int blue, unsigned int maxi)
{
}

void getpalette(BITMAP *bp, unsigned int index, unsigned int *red, unsigned int *green, unsigned int *blue, unsigned int *maxi)
{
  *red = *green = *blue = 0;
  *maxi = 1;
}

BITMAP *bit_shrink(BITMAP *src_map, int bg_color)
{
  return 0;
}

int bit_size(int wide, int high, unsigned char depth)
{
  long n = BIT_Size(wide, high, depth);

  return n > 32767L ? -1 : (int) n;	/* objects are at most 32767 bytes with 16-bit ints */
}
