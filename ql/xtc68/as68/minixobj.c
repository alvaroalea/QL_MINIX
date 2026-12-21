/*
 * Minix object file output for as68 (replaces cpy.c and hdr.c).
 * Modified for Minix/QL: writes the a.out relocatable objects that ld reads
 * (header of 48 bytes, text, data, struct reloc lists, 16 byte symbols).
 *
 *   header | text | data | text relocs | data relocs | symbols
 *
 * The code is streamed out segment by segment; only the relocations are
 * kept in memory and the header is rewritten at the end.
 */
#include "jas.h"
#include "proto.h"

#define R_RELLBYTE 2
#define R_PCRBYTE 3
#define R_RELWORD 4
#define R_PCRWORD 5
#define R_RELLONG 6
#define R_PCRLONG 7
#define MS_TEXT 0xFFFEL
#define MS_DATA 0xFFFDL
#define MS_BSS 0xFFFCL

#define N_UNDF 0
#define N_ABS 1
#define N_TEXT 2
#define N_DATA 3
#define N_BSS 4
#define N_COMM 5
#define C_EXT 0x10
#define C_STAT 0x18

/* access classes, as in sym.c */
#define A_STATIC 001
#define A_GLOBAL 002
#define A_UNDEF 004

#define HDRLEN 48
#define RCH 100

struct mrel {
  long vaddr;
  unsigned short ndx;
  short type;
};

struct rch {
  struct rch *next;
  int cnt;
  struct mrel r[RCH];
};

static struct rch *rhead[2], *rtail[2];
static long rcount[2];

extern SYM dot;
extern long newdot, nsyms;
extern long txtsize, datsize, bsssize, uptxt, updat;
extern int Lflag;

#define SEG(p) ((p)->flags & SEGMT)

static void put4(unsigned char *p, long v) {
  p[0] = (unsigned char)(v >> 24);
  p[1] = (unsigned char)(v >> 16);
  p[2] = (unsigned char)(v >> 8);
  p[3] = (unsigned char)v;
}

static void put2(unsigned char *p, long v) {
  p[0] = (unsigned char)(v >> 8);
  p[1] = (unsigned char)v;
}

static void madd(int which, long vaddr, long ndx, int type) {
  struct rch *c = rtail[which];

  if (c == NULL || c->cnt == RCH) {
    struct rch *n = ALLO(struct rch);

    if (c == NULL)
      rhead[which] = n;
    else
      c->next = n;
    rtail[which] = c = n;
  }
  c->r[c->cnt].vaddr = vaddr;
  c->r[c->cnt].ndx = ndx;
  c->r[c->cnt].type = type;
  c->cnt++;
  rcount[which]++;
}

static void mtranslate(unsigned short seg, int pad) {
  register CBUF *code;
  int which = (seg == TXT) ? 0 : 1;
  unsigned short stype;
  int rext, pcrel, i, n, type;
  long ndx;
  unsigned char buf[4];
  long v;
  LDIFF *lp;
  SYM *ps;

  for (; (code = cget(seg)) != NULL; newdot += code->nbits / 8) {
    if (code->action == GENSTMT)
      dot.value = newdot;

    if (code->action == GENLDIFF) {
      code->action = GENVALUE;
      lp = (LDIFF *)code->value.value;
      code->value.value = lp->plus->value - lp->minus->value + lp->constant;
      free(lp);
      code->value.psym = (SYM *)NULL;
    }

    ps = code->value.psym;
    stype = UNK;
    ndx = -1;
    pcrel = 0;
    rext = 0;
    if (ps) {
      stype = SEG(ps);
      switch (stype) {
      case DAT:
        ndx = MS_DATA;
        break;
      case TXT:
        ndx = MS_TEXT;
        break;
      case BSS:
        ndx = MS_BSS;
        break;
      default:
        ndx = ps->index;
        rext = 1;
        break;
      }
      if (ps->flags & EQUATED) {
        stype = EQUATED;
        ndx = -1;
        rext = 0;
      }
    }
    if (code->action == GENPCREL) {
      if (ps && rext) {
        pcrel = 1; /* ld subtracts the address of the field */
      } else {
        if (ps && stype != TXT)
          warn(0, "illegal pc-relative reference");
        ndx = -1;
        code->value.value -= (dot.value + 2);
      }
    }
    if (ps && (ps->flags & (SEGMT | EQUATED)))
      code->value.value += ps->value;

    n = code->nbits / 8;
    v = code->value.value;
    for (i = n - 1; i >= 0; i--) {
      buf[i] = (unsigned char)v;
      v >>= 8;
    }
    output((char *)buf, 1, n);

    if (ndx >= 0) {
      if (n == 1)
        type = pcrel ? R_PCRBYTE : R_RELLBYTE;
      else if (n == 2)
        type = pcrel ? R_PCRWORD : R_RELWORD;
      else
        type = pcrel ? R_PCRLONG : R_RELLONG;
      madd(which, newdot, ndx, type);
    }
  }
  dot.value = newdot += pad;
  while (pad-- > 0)
    output("\0", 1, 1);
}

static void dumprelocs(int which) {
  struct rch *c, *nx;
  unsigned char b[8];
  int i;

  for (c = rhead[which]; c; c = nx) {
    nx = c->next;
    for (i = 0; i < c->cnt; i++) {
      put4(b, c->r[i].vaddr);
      put2(b + 4, c->r[i].ndx);
      put2(b + 6, c->r[i].type);
      output((char *)b, 8, 1);
    }
    free(c);
  }
}

static void mputsym(SYM *p) {
  unsigned char b[16];
  int t, cls;

  memset(b, 0, 16);
  cpyname((char *)b, p);
  cls = C_EXT;
  if (p->flags & TXT)
    t = N_TEXT;
  else if (p->flags & DAT)
    t = N_DATA;
  else if (p->flags & BSS)
    t = N_BSS;
  else if (p->flags & EQUATED)
    t = N_ABS;
  else if ((p->flags & EXTERN) && p->value > 0)
    t = N_COMM;
  else
    t = N_UNDF;
  if (p->access == A_STATIC)
    cls = C_STAT;
  put4(b + 8, t == N_UNDF ? 0L : (long)p->value);
  b[12] = (unsigned char)(t | cls);
  output((char *)b, 16, 1);
}

static void mheader(void) {
  unsigned char h[HDRLEN];

  memset(h, 0, HDRLEN);
  h[0] = 0x0B; /* a_cpu: m68k object */
  h[2] = 0x03; /* a_magic */
  h[3] = 0x01;
  h[7] = HDRLEN;
  put4(h + 8, txtsize);
  put4(h + 12, datsize);
  put4(h + 16, bsssize);
  put4(h + 28, nsyms * 16L);
  put4(h + 32, rcount[0] * 8L);
  put4(h + 36, rcount[1] * 8L);
  output((char *)h, HDRLEN, 1);
}

void minix_output(void) {
  mheader();
  newdot = dot.value = 0L;
  if (txtsize)
    mtranslate(TXT, (int)uptxt);
  newdot = dot.value = 0L;
  if (datsize)
    mtranslate(DAT, (int)updat);
  dumprelocs(0);
  dumprelocs(1);
  if (Lflag > 0)
    symwalk(A_STATIC, mputsym);
  symwalk(A_GLOBAL, mputsym);
  symwalk(A_UNDEF, mputsym);
  fflush(stdout);
  rewind(stdout);
  mheader();
}
