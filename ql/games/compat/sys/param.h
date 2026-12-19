#ifndef _COMPAT_PARAM_H
#define _COMPAT_PARAM_H
#include <limits.h>
#ifndef MAXPATHLEN
#define MAXPATHLEN 255
#endif
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#endif
