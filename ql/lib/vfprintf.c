/* vfprintf.c - vfprintf and vprintf (the Minix 1.5 libc has vsprintf, which calls vfprintf, but not vfprintf). */
#include <lib.h>
#include <stdarg.h>
#include <stdio.h>

extern int _dprintn();

int vfprintf(file, fmt, args)
FILE *file;
_CONST char *fmt;
va_list args;
{
  int n;

  n = _dprintn(file, fmt, args);
  if (testflag(file, PERPRINTF)) fflush(file);
  return(n);
}

int vprintf(fmt, args)
_CONST char *fmt;
va_list args;
{
  return(vfprintf(stdout, fmt, args));
}
