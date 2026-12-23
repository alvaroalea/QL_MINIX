/* C versions of ql_asm.s, for the host test (same arguments and semantics) */
#include <string.h>
void ql_copyrows(char *d, char *s, long n, long rows, long dstr, long sstr)
{
  while (rows-- > 0) { memmove(d, s, n); d += dstr; s += sstr; }
}
void ql_fillrows(char *d, long pat, long n, long rows, long dstr)
{
  while (rows-- > 0) { memset(d, (int) (pat & 0xFF), n); d += dstr; }
}
