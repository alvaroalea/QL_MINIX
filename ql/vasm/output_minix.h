/* Minix a.out format (src/include/a.out.h), 68000, big endian */

#define A_MAGIC0  0x03
#define A_MAGIC1  0x01
#define A_CPU_M68K 0x0B   /* object files */
#define A_CPU_EXEC 0x04   /* what ql/tools/mkexe.py writes in executables */
#define A_EXEC    0x10
#define A_SHORTHDR 32     /* executable header (what mm/exec.c reads) */
#define A_LONGHDR  48     /* object header: + trsize,drsize,tbase,dbase */

/* header: 12 bytes + 5 longs = 32; objects continue with 4 more longs */
struct mexec {
  uint8_t a_cpu, a_flags, a_magic[2];
  uint8_t a_version[2], a_unused, a_hdrlen;
  uint8_t a_text[4], a_data[4], a_bss[4], a_entry[4], a_total[4], a_syms[4];
  uint8_t a_trsize[4], a_drsize[4], a_tbase[4], a_dbase[4];
};

struct mreloc {           /* 8 bytes */
  uint8_t r_vaddr[4];
  uint8_t r_symndx[2];
  uint8_t r_type[2];
};

#define R_RELLONG  6      /* absolute long */
#define R_RELWORD  4
#define R_PCRWORD  5      /* pc relative word */
#define R_PCRLONG  7
#define R_PCRBYTE  3
#define R_RELLBYTE 2
#define MS_ABS  0xFFFF
#define MS_TEXT 0xFFFE
#define MS_DATA 0xFFFD
#define MS_BSS  0xFFFC

#define M_NAMELEN 8
struct mnlist {           /* 16 bytes */
  char n_name[M_NAMELEN];
  uint8_t n_value[4];
  uint8_t n_sclass, n_numaux;
  uint8_t n_type[2];
};
#define N_UNDF 0
#define N_ABS  1
#define N_TEXT 2
#define N_DATA 3
#define N_BSS  4
#define N_COMM 5
#define C_EXT  0020
#define C_STAT 0030
