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
void ql_shiftrows(unsigned char *d, unsigned char *s, long nd, long ns, long sb, long rows, long dstr, long sstr, long sstep, long lm, long rm, long rtl)
{
  long k;
  unsigned char buf[72];
  while (rows-- > 0) {
	unsigned char of = d[0], ol = d[(nd - 1) * 2];
	unsigned char *sp = s;
	long st = sstep;
	if (rtl) { for (k = 0; k < ns; k++) buf[k] = s[k * sstep]; sp = buf; st = 1; }
	for (k = 0; k < nd; k++) {
		int a, b, v;
		if (sb > 0) {
			a = k < ns ? sp[k * st] : 0;
			b = k + 1 < ns ? sp[(k + 1) * st] : 0;
			v = ((a << sb) | (b >> (8 - sb))) & 0xFF;
		} else {
			a = k >= 1 && k - 1 < ns ? sp[(k - 1) * st] : 0;
			b = k < ns ? sp[k * st] : 0;
			v = ((a << (8 + sb)) | (b >> -sb)) & 0xFF;
		}
		d[k * 2] = d[k * 2 + 1] = (unsigned char) v;
	}
	if (lm != 0xFF) d[0] = d[1] = (unsigned char) ((d[0] & lm) | (of & ~lm));
	if (rm != 0xFF) d[(nd - 1) * 2] = d[(nd - 1) * 2 + 1] = (unsigned char) ((d[(nd - 1) * 2] & rm) | (ol & ~rm));
	d += dstr; s += sstr;
  }
}
