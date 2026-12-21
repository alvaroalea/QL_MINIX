/* functions cpp needs that Minix/QL's libc does not have */
#include <stdio.h>
#include <stdarg.h>

int vfprintf(FILE *f, const char *fmt, void *ap)
{
  _doprintf(f, fmt, ap);
  return 0;
}
