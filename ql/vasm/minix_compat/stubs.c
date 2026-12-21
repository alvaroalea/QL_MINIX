/* Functions vasm references that Minix/QL's libc does not have. Floating point
   constants are not supported by this assembler (strtod/ldexp are stubs). */
#include <stdlib.h>
#include <unistd.h>

int remove(const char *p) { return unlink(p); }
double strtod(const char *s, char **e) { if (e) *e = (char *)s; return 0; }
double ldexp(double x, int n) { return x; }

int mytolower(int c) { return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c; }
int mytoupper(int c) { return (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c; }
