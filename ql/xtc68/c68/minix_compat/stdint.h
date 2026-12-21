/* stdint.h for Minix/QL (gcc -mshort: int is 16 bits) */
#ifndef _STDINT_H
#define _STDINT_H
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef long int32_t;
typedef unsigned long uint32_t;
typedef long long int64_t;
typedef unsigned long long uint64_t;
typedef long intptr_t;
typedef unsigned long uintptr_t;
typedef long long intmax_t;
typedef unsigned long long uintmax_t;
#define INT32_MAX 0x7fffffffL
#define INT32_MIN (-INT32_MAX-1)
#define UINT32_MAX 0xffffffffUL
#define INT64_MAX 0x7fffffffffffffffLL
#define INT64_MIN (-INT64_MAX-1)
#define UINT64_MAX 0xffffffffffffffffULL
#endif
