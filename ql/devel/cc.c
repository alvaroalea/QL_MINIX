/* cc - C compiler driver for Minix/QL:  cpp | c68 | as68 | ld
 *   cc [-c] [-S] [-E] [-o out] [-Dname[=v]] [-Uname] [-Idir] [-lname] file.c|.s|.o ...
 * Same behaviour as the old devel/cc shell script, but as a small C program: the script kept
 * a second 53 KB sh in memory all the time, which matters on a 768 KB machine.
 * C68MEM=bytes  runs c68 from a chmem'ed copy (heap+stack), CCSTACK=bytes sets the stack of the result.
 */
#include <sys/types.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <signal.h>

#define MAXA 64
#define BIN "/usr/bin/"
#define LIB "/usr/lib/"

char t_i[48], t_s[48], t_c68[48], t_cpp[48];
char *dels[64];
int ndel;
char *cppopts[32];
int ncpp;
char *objs[64], *libs[16];
int nobj, nlib;
char *c68 = BIN "c68";

void cleanup()
{
  int i;

  unlink(t_i); unlink(t_s); unlink(t_c68); unlink(t_cpp);
  for (i = 0; i < ndel; i++) unlink(dels[i]);
}

void die(code)
int code;
{
  cleanup();
  exit(code);
}

/* run prog with argv, wait; returns exit status */
int run(prog, argv)
char *prog;
char **argv;
{
  int pid, st, r;

  pid = fork();
  if (pid < 0) { fprintf(stderr, "cc: cannot fork\n"); return 255; }
  if (pid == 0) {
	execv(prog, argv);
	fprintf(stderr, "cc: cannot execute %s\n", prog);
	_exit(255);
  }
  while ((r = wait(&st)) != pid && r >= 0) ;
  return st;
}

int assemble(src, obj)
char *src, *obj;
{
  char *v[6];

  v[0] = BIN "as68"; v[1] = src; v[2] = "-o"; v[3] = obj; v[4] = (char *) 0;
  return run(v[0], v);
}

char *base(name, ext)
char *name, *ext;
{
  char *b, *r;
  int n;

  b = strrchr(name, '/');
  b = b ? b + 1 : name;
  r = malloc(strlen(b) + 3);
  strcpy(r, b);
  n = strlen(r);
  if (n >= 2 && strcmp(r + n - 2, ".c") == 0 || n >= 2 && strcmp(r + n - 2, ".s") == 0) r[n - 2] = 0;
  strcat(r, ext);
  return r;
}

int copyfile(from, to)
char *from, *to;
{
  FILE *f, *g;
  int c;

  if ((f = fopen(from, "r")) == NULL) return -1;
  if ((g = fopen(to, "w")) == NULL) { fclose(f); return -1; }
  while ((c = getc(f)) != EOF) putc(c, g);
  fclose(f);
  return fclose(g);
}

/* copy a program to /tmp and give the copy heap+stack = mem bytes (chmem); 0 on success */
int sized_copy(prog, copy, mem)
char *prog, *copy;
long mem;
{
  char arg[24];
  char *v[4];

  if (copyfile(prog, copy) != 0) return -1;
  chmod(copy, 0755);
  sprintf(arg, "=%ld", mem);
  v[0] = "chmem"; v[1] = arg; v[2] = copy; v[3] = (char *) 0;
  return run(BIN "chmem", v);
}

void addobj(o, del)
char *o;
int del;
{
  objs[nobj++] = o;
  if (del) dels[ndel++] = o;
}

int main(argc, argv)
int argc;
char **argv;
{
  int i, stop = 0, c;
  char *out = NULL, *a, *b, *o;
  char *e, *cppprog;
  char stk[16];
  char *ldv[MAXA + 64];
  int n, mypid = getpid();

  sprintf(t_i, "/tmp/cc%d.i", mypid);
  sprintf(t_s, "/tmp/cc%d.s", mypid);
  sprintf(t_c68, "/tmp/cc%d.c68", mypid);
  signal(SIGHUP, (void (*)()) die);
  if ((e = getenv("C68MEM")) != NULL && *e) {
	if (sized_copy(c68, t_c68, atol(e)) == 0) c68 = t_c68;
  }
  sprintf(t_cpp, "/tmp/cc%d.cpp", mypid);
  cppopts[ncpp++] = "cpp";
  cppopts[ncpp++] = "-D_MINIX";
  cppopts[ncpp++] = "-D_POSIX_SOURCE";

  /* options first: -D -I -U -l are order independent for cpp, objects keep their order */
  for (i = 1; i < argc; i++) {
	a = argv[i];
	if (a[0] != '-') continue;
	if (a[1] == 'D' || a[1] == 'I' || a[1] == 'U') cppopts[ncpp++] = a;
	else if (a[1] == 'c') stop = 'c';
	else if (a[1] == 'S') stop = 'S';
	else if (a[1] == 'E') stop = 'E';
	else if (a[1] == 'o') out = argv[++i];
  }
  cppopts[ncpp++] = "-I/usr/include";
  for (i = 1; i < argc; i++) {
	a = argv[i];
	n = strlen(a);
	if (a[0] == '-') {
		if (a[1] == 'o') i++;
		else if (a[1] == 'l') {
			b = malloc(n + 24);
			sprintf(b, LIB "lib%s.a", a + 2);
			libs[nlib++] = b;
		}
	} else if (n > 2 && strcmp(a + n - 2, ".c") == 0) {
		cppopts[ncpp] = a; cppopts[ncpp + 1] = t_i; cppopts[ncpp + 2] = 0;
		cppprog = BIN "cpp";
		{
			/* cpp holds the whole source plus the output (about 2.5 times the size) */
			struct stat sb;
			long mem = 0;

			if ((e = getenv("CPPMEM")) != NULL && *e) mem = atol(e);
			else if (stat(a, &sb) == 0 && sb.st_size > 12000L) mem = 30000L + sb.st_size * 5 / 2;
			if (mem > 0 && sized_copy(BIN "cpp", t_cpp, mem) == 0) cppprog = t_cpp;
		}
		cppopts[0] = cppprog;
		if (run(cppprog, cppopts) != 0) die(1);
		if (stop == 'E') {
			FILE *f = fopen(t_i, "r");
			while (f && (c = getc(f)) != EOF) putchar(c);
			if (f) fclose(f);
		} else {
			char *v[6];
			v[0] = c68; v[1] = "-int=16"; v[2] = t_i; v[3] = t_s; v[4] = 0;
			if (strcmp(c68, BIN "c68") == 0) {
				/* c68 needs about 7 bytes of heap per byte of source (default 90000) */
				struct stat sb;
				if (stat(t_i, &sb) == 0 && sb.st_size > 10000L &&
				    sized_copy(BIN "c68", t_c68, 60000L + sb.st_size * 7) == 0)
					v[0] = c68 = t_c68;
			}
			if (run(c68, v) != 0) die(1);
			if (stop == 'S') {
				b = base(a, ".s");
				if (copyfile(t_s, out ? out : b) != 0) die(1);
			} else {
				o = base(a, ".o");
				if (assemble(t_s, o) != 0) die(1);
				addobj(o, 1);
			}
		}
	} else if (n > 2 && strcmp(a + n - 2, ".s") == 0) {
		o = base(a, ".o");
		if (assemble(a, o) != 0) die(1);
		addobj(o, 1);
	} else
		addobj(a, 0);
  }
  if (stop == 'c') {
	if (out != NULL && nobj > 0) {
		/* mv: the objects are gone after this */
		if (rename(objs[0], out) != 0) { copyfile(objs[0], out); unlink(objs[0]); }
		for (i = 1; i < nobj; i++) unlink(objs[i]);
	}
	ndel = 0;			/* -c keeps the objects */
	cleanup();
	return 0;
  }
  if (stop) { ndel = 0; cleanup(); return 0; }
  e = getenv("CCSTACK");
  sprintf(stk, "%s", e && *e ? e : "32000");
  n = 0;
  ldv[n++] = "ld"; ldv[n++] = "-S"; ldv[n++] = stk; ldv[n++] = "-o"; ldv[n++] = out ? out : "a.out";
  ldv[n++] = LIB "crtso.o";
  for (i = 0; i < nobj; i++) ldv[n++] = objs[i];
  for (i = 0; i < nlib; i++) ldv[n++] = libs[i];
  ldv[n++] = LIB "c68rt.o"; ldv[n++] = LIB "libc.a"; ldv[n] = 0;
  if (run(BIN "ld", ldv) != 0) die(1);
  cleanup();
  return 0;
}
