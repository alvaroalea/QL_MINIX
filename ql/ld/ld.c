/* ld - linker for Minix/QL (68000).
 *
 * Reads the relocatable a.out objects written by `as` (ql/vasm, header of 48
 * bytes, see output_minix.h), also from `ar` archives, and writes a Minix
 * executable: 32 byte header, text, data, symbols, GEMDOS relocation table
 * (the format mm/exec.c loads).
 *
 *   ld [-o out] [-s] [-S stack] [-u sym] [-L dir] file.o|lib.a|-lname ...
 *
 * crtso.o has to be the first file.  Symbols have 8 significant characters.
 * Written for gcc -mshort (int is 16 bits): sizes and addresses are long.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/stat.h>

#define NAMELEN 8
#define HDR_EXEC 32
#define HDR_OBJ  48
#define SYMSIZE  16
#define RELSIZE  8
#define ARHDR    26
#define HASHSIZE 257

#define N_UNDF 0
#define N_ABS  1
#define N_TEXT 2
#define N_DATA 3
#define N_BSS  4
#define N_COMM 5
#define C_EXT  0x10
#define CLASS(c) ((c) & 0xF8)
#define ISEXT(c) (CLASS(c) == C_EXT)

#define R_RELLBYTE 2
#define R_PCRBYTE  3
#define R_RELWORD  4
#define R_PCRWORD  5
#define R_RELLONG  6
#define R_PCRLONG  7
#define MS_ABS  0xFFFF
#define MS_TEXT 0xFFFE
#define MS_DATA 0xFFFD
#define MS_BSS  0xFFFC

struct mod {			/* one object (file or archive member) */
  struct mod *next;
  char *fname;
  char mname[16];
  long off;			/* offset of its a.out header in the file */
  long text, data, bss, syms, trsize, drsize;
  long base[3];			/* final address of text, data, bss */
};

struct sym {			/* global symbol */
  struct sym *next, *hnext;
  char name[NAMELEN + 1];
  unsigned char seg;		/* N_UNDF .. N_COMM */
  long value;			/* offset in module (or size for N_COMM) */
  struct mod *mod;
  long final;			/* final value */
  char linkdef;			/* _etext/_edata/_end: absolute value, but an address */
};

static struct mod *mods, *lastmod;
static struct sym *syms, *lastsym, *hash[HASHSIZE];
static char *outname = "a.out";
static int strip, errors, nundef;
static long stack = 0x3000;
static char **libdirs;
static int nlibdirs;
static long *relocs;
static long nrelocs, maxrelocs;
static long totals[3];
static long commons;

static void error(s, a)
char *s, *a;
{
  fprintf(stderr, "ld: ");
  fprintf(stderr, s, a);
  fprintf(stderr, "\n");
  errors++;
}

static void fatal(s, a)
char *s, *a;
{
  error(s, a);
  exit(1);
}

static long get4(p)
unsigned char *p;
{
  return ((long) p[0] << 24) | ((long) p[1] << 16) | ((long) p[2] << 8) | p[3];
}

static unsigned get2(p)
unsigned char *p;
{
  return (p[0] << 8) | p[1];
}

static void put4(p, v)
unsigned char *p;
long v;
{
  p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
}

static void put2(p, v)
unsigned char *p;
long v;
{
  p[0] = v >> 8; p[1] = v;
}

static char *xmalloc(n)
long n;
{
  char *p = malloc((unsigned) n);

  if (p == NULL) fatal("out of memory", "");
  return p;
}

/* realloc(NULL, n) crashes in the Minix libc */
static char *xrealloc(old, n)
char *old;
long n;
{
  char *p = old ? realloc(old, (unsigned) n) : malloc((unsigned) n);

  if (p == NULL) fatal("out of memory", "");
  return p;
}

static int hashname(name)
char *name;
{
  unsigned h = 0;
  int i;

  for (i = 0; i < NAMELEN && name[i]; i++) h = h * 31 + (unsigned char) name[i];
  return h % HASHSIZE;
}

static struct sym *lookup(name, create)
char *name;
int create;
{
  char n[NAMELEN + 1];
  struct sym *s;
  int h;

  strncpy(n, name, NAMELEN);
  n[NAMELEN] = 0;
  h = hashname(n);
  for (s = hash[h]; s; s = s->hnext)
	if (strcmp(s->name, n) == 0) return s;
  if (!create) return NULL;
  s = (struct sym *) xmalloc((long) sizeof(struct sym));
  memset((char *) s, 0, sizeof(struct sym));
  strcpy(s->name, n);
  s->hnext = hash[h];
  hash[h] = s;
  if (lastsym) lastsym->next = s; else syms = s;
  lastsym = s;
  return s;
}

static void readat(f, off, buf, n, name)
FILE *f;
long off, n;
char *buf, *name;
{
  if (n == 0) return;
  if (fseek(f, off, 0) != 0 || fread(buf, 1, (unsigned) n, f) != (unsigned) n)
	fatal("%s: unexpected end of file", name);
}

/* Read and check the header of an object at `off'; fill in m. */
static int readhdr(f, off, m)
FILE *f;
long off;
struct mod *m;
{
  unsigned char h[HDR_OBJ];

  if (fseek(f, off, 0) != 0 || fread((char *) h, 1, HDR_OBJ, f) != HDR_OBJ)
	return 0;
  if (h[2] != 0x03 || h[3] != 0x01 || h[7] != HDR_OBJ) return 0;
  m->text = get4(h + 8);
  m->data = get4(h + 12);
  m->bss = get4(h + 16);
  m->syms = get4(h + 28);
  m->trsize = get4(h + 32);
  m->drsize = get4(h + 36);
  m->off = off;
  return 1;
}

/* Read the symbol table of module m into a malloc'ed buffer. */
static unsigned char *readsyms(f, m)
FILE *f;
struct mod *m;
{
  unsigned char *b = (unsigned char *) xmalloc(m->syms + 1);

  readat(f, m->off + HDR_OBJ + m->text + m->data + m->trsize + m->drsize,
	 (char *) b, m->syms, m->fname);
  return b;
}

/* Would loading this module satisfy an undefined symbol? */
static int wanted(f, m)
FILE *f;
struct mod *m;
{
  unsigned char *b = readsyms(f, m), *p;
  long i;
  int r = 0;
  struct sym *s;

  for (i = 0; i < m->syms; i += SYMSIZE) {
	p = b + i;
	if ((p[12] & 7) != N_UNDF && ISEXT(p[12])) {
		s = lookup((char *) p, 0);
		if (s && s->seg == N_UNDF) { r = 1; break; }
	}
  }
  free((char *) b);
  return r;
}

/* Enter the symbols of module m into the global table. */
static void addmod(f, m)
FILE *f;
struct mod *m;
{
  unsigned char *b = readsyms(f, m), *p;
  long i, v;
  int seg;
  struct sym *s;

  if (lastmod) lastmod->next = m; else mods = m;
  lastmod = m;
  for (i = 0; i < m->syms; i += SYMSIZE) {
	p = b + i;
	seg = p[12] & 7;
	if (!ISEXT(p[12])) continue;
	v = get4(p + 8);
	s = lookup((char *) p, 1);
	if (seg == N_UNDF) {
		if (s->seg == N_UNDF && s->mod == NULL && s->value == 0) {
			s->seg = N_UNDF;
		}
		continue;
	}
	if (seg == N_COMM) {
		if (s->seg == N_UNDF) { s->seg = N_COMM; s->value = v; s->mod = m; }
		else if (s->seg == N_COMM && v > s->value) s->value = v;
		continue;
	}
	if (s->seg != N_UNDF && s->seg != N_COMM) {
		char n[NAMELEN + 1];
		strncpy(n, s->name, NAMELEN); n[NAMELEN] = 0;
		error("%s multiply defined", n);
		continue;
	}
	s->seg = seg;
	s->value = v;
	s->mod = m;
  }
  free((char *) b);
}

static struct mod *newmod(fname, mname)
char *fname, *mname;
{
  struct mod *m = (struct mod *) xmalloc((long) sizeof(struct mod));

  memset((char *) m, 0, sizeof(struct mod));
  m->fname = fname;
  strncpy(m->mname, mname, 14);
  return m;
}

static void doarchive(f, fname)
FILE *f;
char *fname;
{
  int added;
  long off, size;
  unsigned char h[ARHDR];
  struct mod *m;
  long *done = NULL;
  long n = 0, cap = 0, i;
  char name[15];

  /* pass over the archive until nothing new is pulled in */
  do {
	added = 0;
	off = 2;
	n = 0;
	while (fseek(f, off, 0) == 0 && fread((char *) h, 1, ARHDR, f) == ARHDR) {
		size = ((long) h[23] << 24) | ((long) h[22] << 16)
		       | ((long) h[25] << 8) | h[24];
		memcpy(name, (char *) h, 14);
		name[14] = 0;
		n++;
		if (n > cap) {
			cap = cap ? cap * 2 : 64;
			done = (long *) xrealloc((char *) done, cap * sizeof(long));
			for (i = n - 1; i < cap; i++) done[i] = 0;
		}
		if (!done[n - 1] && strncmp(name, "__.SYMDEF", 9) != 0) {
			m = newmod(fname, name);
			if (readhdr(f, off + ARHDR, m) && wanted(f, m)) {
				done[n - 1] = 1;
				addmod(f, m);
				added = 1;
			} else
				free((char *) m);
		}
		off += ARHDR + size + (size & 1);
	}
  } while (added);
  if (done) free((char *) done);
}

static void doinput(fname)
char *fname;
{
  FILE *f = fopen(fname, "rb");
  unsigned char m2[2];
  struct mod *m;

  if (f == NULL) fatal("cannot open %s", fname);
  if (fread((char *) m2, 1, 2, f) != 2) fatal("%s: empty file", fname);
  if ((m2[0] == 0x65 && m2[1] == 0xFF) || (m2[0] == 0x2C && m2[1] == 0xFF)) {
	doarchive(f, fname);	/* never closed: relocation re-reads it */
	return;
  }
  m = newmod(fname, fname);
  if (!readhdr(f, 0L, m)) fatal("%s: not an object file", fname);
  addmod(f, m);
  fclose(f);
}

static char *findlib(name)
char *name;
{
  char *path = xmalloc(200);
  int i;
  FILE *f;

  for (i = 0; i < nlibdirs; i++) {
	sprintf(path, "%s/lib%s.a", libdirs[i], name);
	if ((f = fopen(path, "rb")) != NULL) { fclose(f); return path; }
  }
  fatal("cannot find library -l%s", name);
  return NULL;
}

static void layout()
{
  struct mod *m;
  struct sym *s;
  long t = 0, d = 0, b = 0;

  for (m = mods; m; m = m->next) {
	m->text = (m->text + 1) & ~1L;
	m->data = (m->data + 1) & ~1L;
	t += m->text;
	d += m->data;
  }
  totals[0] = t;
  totals[1] = d;
  t = 0; d = totals[0];
  b = totals[0] + totals[1];
  for (m = mods; m; m = m->next) {
	m->base[0] = t; t += m->text;
	m->base[1] = d; d += m->data;
	m->base[2] = b; b += m->bss;
  }
  for (s = syms; s; s = s->next)	/* common symbols go to the end of bss */
	if (s->seg == N_COMM) {
		b = (b + 1) & ~1L;
		s->final = b;
		b += s->value;
	}
  totals[2] = b - totals[0] - totals[1];
  /* symbols the linker defines (used by brk/sbrk and malloc) */
  if ((s = lookup("_etext", 0)) && s->seg == N_UNDF) { s->seg = N_ABS; s->value = totals[0]; s->linkdef = 1; }
  if ((s = lookup("_edata", 0)) && s->seg == N_UNDF) { s->seg = N_ABS; s->value = totals[0] + totals[1]; s->linkdef = 1; }
  if ((s = lookup("_end", 0)) && s->seg == N_UNDF) { s->seg = N_ABS; s->value = b; s->linkdef = 1; }
  for (s = syms; s; s = s->next) {
	switch (s->seg) {
	case N_ABS:  s->final = s->value; break;
	case N_TEXT: s->final = s->mod->base[0] + s->value; break;
	case N_DATA: s->final = s->mod->base[1] + s->value; break;
	case N_BSS:  s->final = s->mod->base[2] + s->value; break;
	case N_COMM: break;
	default:
		error("undefined: %s", s->name);
		nundef++;
	}
  }
}

static void addreloc(a)
long a;
{
  if (nrelocs >= maxrelocs) {
	maxrelocs = maxrelocs ? maxrelocs * 2 : 1024;
	relocs = (long *) xrealloc((char *) relocs, maxrelocs * sizeof(long));
  }
  relocs[nrelocs++] = a;
}

static int cmplong(a, b)
long *a, *b;
{
  return (*a < *b) ? -1 : (*a > *b);
}

/* Relocate the section (0 text, 1 data) of module m held in buf. */
static void relocate(f, m, which, buf, rsize, syms_b)
FILE *f;
struct mod *m;
int which;
unsigned char *buf, *syms_b;
long rsize;
{
  long off = m->off + HDR_OBJ + m->text + m->data;
  unsigned char r[RELSIZE], *p;
  long i, vaddr, a, v, S, P, size;
  unsigned symndx, type;
  struct sym *s;
  int abs;
  long start = nrelocs;

  if (which == 1) off += m->trsize;
  /* the objects hold their sizes unpadded; the file has the raw sizes */
  for (i = 0; i < rsize; i += RELSIZE) {
	readat(f, off + i, (char *) r, RELSIZE, m->fname);
	vaddr = get4(r);
	symndx = get2(r + 4);
	type = get2(r + 6);
	abs = 0;
	if (symndx >= MS_BSS) {
		switch (symndx) {
		case MS_TEXT: S = m->base[0]; break;
		case MS_DATA: S = m->base[1]; break;
		case MS_BSS:  S = m->base[2]; break;
		default: S = 0; abs = 1; break;
		}
	} else {
		if ((long) symndx * SYMSIZE >= m->syms) fatal("%s: bad relocation", m->fname);
		p = syms_b + (long) symndx * SYMSIZE;
		if (ISEXT(p[12])) {
			s = lookup((char *) p, 0);
			if (s == NULL || s->seg == N_UNDF) continue;	/* reported */
			S = s->final;
			abs = (s->seg == N_ABS && !s->linkdef);
		} else {
			switch (p[12] & 7) {
			case N_TEXT: S = m->base[0] + get4(p + 8); break;
			case N_DATA: S = m->base[1] + get4(p + 8); break;
			case N_BSS:  S = m->base[2] + get4(p + 8); break;
			default: S = get4(p + 8); abs = 1;
			}
		}
	}
	size = (type == R_RELLBYTE || type == R_PCRBYTE) ? 1 :
	       (type == R_RELWORD || type == R_PCRWORD) ? 2 : 4;
	if (vaddr + size > (which ? m->data : m->text)) fatal("%s: bad relocation", m->fname);
	p = buf + vaddr;
	a = size == 4 ? get4(p) : size == 2 ? (long) (short) get2(p) : (long) (signed char) p[0];
	P = m->base[which] + vaddr;
	switch (type) {
	case R_RELLBYTE: case R_RELWORD: case R_RELLONG:
		v = S + a;
		if (size < 4 && !abs) {
			error("%s: cannot relocate a 8/16 bit address", m->fname);
			continue;
		}
		if (size == 4 && !abs) addreloc(P);
		break;
	default:
		v = S + a - P;
	}
	if (size == 4) put4(p, v);
	else if (size == 2) {
		if (v < -32768L || v > 65535L) error("%s: 16 bit overflow", m->fname);
		put2(p, v);
	} else {
		if (v < -128L || v > 255L) error("%s: 8 bit overflow", m->fname);
		p[0] = v;
	}
  }
  if (nrelocs - start > 1) qsort((char *) (relocs + start), (unsigned) (nrelocs - start), sizeof(long), cmplong);
}

static FILE *openfor(fname, cur, curname)
char *fname;
FILE **cur;
char **curname;
{
  if (*curname && strcmp(*curname, fname) == 0) return *cur;
  if (*cur) fclose(*cur);
  *cur = fopen(fname, "rb");
  if (*cur == NULL) fatal("cannot reopen %s", fname);
  *curname = fname;
  return *cur;
}

static void writeout()
{
  FILE *out = fopen(outname, "wb"), *in = NULL;
  char *inname = NULL;
  unsigned char hdr[HDR_EXEC], *buf, *sb;
  struct mod *m;
  struct sym *s;
  long total, nsyms = 0, i, last;
  int which;
  unsigned char nl[SYMSIZE];

  if (out == NULL) fatal("cannot create %s", outname);
  if (!strip)
	for (s = syms; s; s = s->next)
		if (s->seg != N_UNDF) nsyms++;
  memset((char *) hdr, 0, HDR_EXEC);
  hdr[0] = 0x04; hdr[1] = 0x10; hdr[2] = 3; hdr[3] = 1; hdr[7] = HDR_EXEC;
  total = totals[0] + totals[1] + totals[2] + stack;
  total = (total + 3) & ~3L;
  put4(hdr + 8, totals[0]);
  put4(hdr + 12, totals[1]);
  put4(hdr + 16, totals[2]);
  put4(hdr + 24, total);
  put4(hdr + 28, nsyms * SYMSIZE);
  fwrite((char *) hdr, 1, HDR_EXEC, out);

  for (which = 0; which < 2; which++)
	for (m = mods; m; m = m->next) {
		long size = which ? m->data : m->text;
		long rsize = which ? m->drsize : m->trsize;

		if (size == 0) continue;
		in = openfor(m->fname, &in, &inname);
		buf = (unsigned char *) xmalloc(size + 2);
		memset((char *) buf, 0, (unsigned) (size + 2));
		readat(in, m->off + HDR_OBJ + (which ? m->text : 0), (char *) buf,
		       size, m->fname);
		/* sizes were rounded up to even in layout(); the padding byte reads 0 */
		if (rsize) {
			sb = readsyms(in, m);
			relocate(in, m, which, buf, rsize, sb);
			free((char *) sb);
		}
		fwrite((char *) buf, 1, (unsigned) size, out);
		free((char *) buf);
	}
  if (in) fclose(in);

  if (!strip)
	for (s = syms; s; s = s->next) {
		if (s->seg == N_UNDF) continue;
		memset((char *) nl, 0, SYMSIZE);
		memcpy((char *) nl, s->name, NAMELEN);
		put4(nl + 8, s->final);
		nl[12] = (s->seg == N_COMM ? N_BSS : s->seg) | C_EXT;
		fwrite((char *) nl, 1, SYMSIZE, out);
	}

  /* GEMDOS relocation table: first offset as a long, then byte deltas */
  if (nrelocs == 0) {
	put4(nl, 0L);
	fwrite((char *) nl, 1, 4, out);
  } else {
	put4(nl, relocs[0]);
	fwrite((char *) nl, 1, 4, out);
	last = relocs[0];
	for (i = 1; i < nrelocs; i++) {
		long d = relocs[i] - last;

		if (d == 0) continue;
		while (d > 254) { putc(1, out); d -= 254; }
		putc((int) d, out);
		last = relocs[i];
	}
	putc(0, out);
  }
  if (ferror(out) || fclose(out) != 0) fatal("write error on %s", outname);
  chmod(outname, 0755);
}

int main(argc, argv)
int argc;
char **argv;
{
  int i;
  char *a;

  libdirs = (char **) xmalloc(16 * sizeof(char *));
  libdirs[nlibdirs++] = "/usr/lib";
  /* pass 1: options that must be known first */
  for (i = 1; i < argc; i++) {
	a = argv[i];
	if (a[0] != '-') continue;
	if (a[1] == 'L' && nlibdirs < 15) libdirs[nlibdirs++] = a[2] ? a + 2 : argv[++i];
	else if (a[1] == 'o') outname = a[2] ? a + 2 : argv[++i];
	else if (a[1] == 'S') stack = atol(a[2] ? a + 2 : argv[++i]);
	else if (a[1] == 's' && a[2] == 0) strip = 1;
  }
  for (i = 1; i < argc; i++) {
	a = argv[i];
	if (a[0] == '-') {
		if (a[1] == 'l') doinput(findlib(a[2] ? a + 2 : argv[++i]));
		else if (a[1] == 'u') lookup(a[2] ? a + 2 : argv[++i], 1);
		else if (a[1] == 'o' || a[1] == 'S' || (a[1] == 'L' && !a[2])) { if (!a[2]) i++; }
		continue;
	}
	doinput(a);
  }
  if (mods == NULL) fatal("no input files", "");
  layout();
  if (errors) return 1;
  writeout();
  return errors != 0;
}
