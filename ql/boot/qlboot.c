/* qlboot.c - QDOS-side loader of the Minix/QL image.  Runs as a normal QDOS
 * job (EXEC), allocates the biggest common-heap block it can get, loads the
 * image into it, relocates it and jumps to ql_start (image offset 0) in user
 * mode.  From then on this job IS Minix (see QL-PORT.md).
 * Build with qdos-gcc 16 (32-bit int is fine here). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MINIMAL_RESERVE	0x10000UL	/* left free for QDOS: heap and slave blocks */
#define NR_FM		16		/* /dev/fm0..fm15 (see qlio.c) */
#define FM_NAMELEN	40
#define DEV_FM0		0x700		/* root device number of /dev/fm0 */

/* Command line (EXEC flp1_qlboot;"root=fm1 fm1=win1_my_root [image]"):
 *   root=fmN	which /dev/fmN is the root file system (default fm0)
 *		or fdN / sdN: a whole floppy / QubIDE partition
 *   fmN=NAME	map /dev/fmN to the QDOS file NAME (default: fm0 = <dev>minix_root,
 *		fm1 = <dev>minix_usr, <dev> being where minix_img was found)
 *   NAME	anything else is the name of the Minix image to load
 */
static char cmd[256];
static char *imgname;
static char fmname[NR_FM][FM_NAMELEN];
static int fmset[NR_FM];
static unsigned int rootdev = DEV_FM0;

static int parse_args(int argc, char **argv)
{
	char *p, *q, *eq;
	int a, n;

	cmd[0] = 0;
	for (a = 1; a < argc; a++) {	/* one QDOS parameter may hold several words */
		if (strlen(cmd) + strlen(argv[a]) + 2 >= sizeof cmd) { printf("qlboot: arguments too long\n"); return -1; }
		strcat(cmd, argv[a]);
		strcat(cmd, " ");
	}
	for (p = cmd; *p; p = q) {
		while (*p == ' ') p++;
		if (!*p) break;
		for (q = p; *q && *q != ' '; q++) ;
		if (*q) *q++ = 0;
		eq = strchr(p, '=');
		if (!eq) {
			if (imgname) { printf("qlboot: two image names\n"); return -1; }
			imgname = p;
			continue;
		}
		*eq++ = 0;
		if (!strcmp(p, "root")) {
			if (!strncmp(eq, "fd", 2) && eq[2] >= '0' && eq[2] < '4' && !eq[3]) {
				rootdev = 0x200 + eq[2] - '0';
				continue;
			}
			if (!strncmp(eq, "sd", 2) && eq[2] >= '0' && eq[2] < '8' && !eq[3]) {
				rootdev = 0x300 + eq[2] - '0';
				continue;
			}
			if (strncmp(eq, "fm", 2) || (n = atoi(eq + 2)) < 0 || n >= NR_FM || !eq[2]) {
				printf("qlboot: root=%s: use fm0..fm15, fd0..fd3 or sd0..sd7\n", eq); return -1;
			}
			rootdev = DEV_FM0 + n;
		} else if (!strncmp(p, "fm", 2) && p[2] && (n = atoi(p + 2)) >= 0 && n < NR_FM) {
			if (strlen(eq) >= FM_NAMELEN) { printf("qlboot: %s too long\n", eq); return -1; }
			strcpy(fmname[n], eq);
			fmset[n] = 1;
		} else {
			printf("qlboot: unknown option %s\n", p); return -1;
		}
	}
	return 0;
}

static long alchp(unsigned long size, unsigned long *base)
{
	register long d0 __asm__("d0") = 0x18;		/* MT.ALCHP */
	register unsigned long d1 __asm__("d1") = size;
	register long d2 __asm__("d2") = -1;		/* owner: this job */
	register unsigned long a0 __asm__("a0");

	__asm__ volatile("trap #1"
		: "+d"(d0), "+d"(d1), "+d"(d2), "=a"(a0)
		:
		: "a1", "a2", "a3", "d3", "memory", "cc");
	*base = a0;
	return d0;
}

static void rechp(unsigned long base)
{
	register long d0 __asm__("d0") = 0x19;		/* MT.RECHP */
	register unsigned long a0 __asm__("a0") = base;

	__asm__ volatile("trap #1"
		: "+d"(d0), "+a"(a0)
		:
		: "d1", "d2", "d3", "a1", "a2", "a3", "memory", "cc");
}

static unsigned long be32(const unsigned char *p)
{
	return ((unsigned long)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

int main(int argc, char **argv)
{
	static const char *prefix[] = { "flp1_", "win1_", "sdc1_", "flp2_", "win2_", "mdv1_", 0 };
	char name[48];
	unsigned char hdr[28], rb[4];
	unsigned long loadlen, memlen, nrel, rootoff, fmoff, bpoff, base, got, top, size, i;
	const char *pf = 0;
	FILE *f = 0;
	int k;

	printf("Minix/QL loader\n");
	if (parse_args(argc, argv) < 0) return 1;
	if (imgname) {			/* explicit image name */
		strcpy(name, imgname);
		f = fopen(name, "rb");
		for (k = 0; prefix[k] && !pf; k++)
			if (!strncmp(name, prefix[k], 5)) pf = prefix[k];
	} else {
		for (k = 0; prefix[k] && !f; k++) {
			strcpy(name, prefix[k]);
			strcat(name, "minix_img");
			if ((f = fopen(name, "rb")) != 0) pf = prefix[k];
		}
	}
	if (!f) { printf("qlboot: cannot find minix_img\n"); return 1; }
	if (fread(hdr, 1, 28, f) != 28 || memcmp(hdr, "QMX3", 4)) {
		printf("qlboot: bad image\n"); return 1;
	}
	loadlen = be32(hdr + 4); memlen = be32(hdr + 8); nrel = be32(hdr + 12);
	rootoff = be32(hdr + 16); fmoff = be32(hdr + 20); bpoff = be32(hdr + 24);

	/* biggest block we can get */
	for (size = 0x400000UL; size >= memlen + 0x4000UL; size -= 0x4000UL)
		if (alchp(size, &got) == 0) break;
	if (size < memlen + 0x4000UL) { printf("qlboot: no memory\n"); return 1; }
	/* Give the reserve back to QDOS: the drivers of real disks (QubIDE, floppy)
	 * keep the sectors in slave blocks, which live in the free memory.  Without
	 * them the /dev/fmN files on such a disk fail or get corrupted. */
	if (size >= memlen + 0x4000UL + MINIMAL_RESERVE) {
		rechp(got);
		size -= MINIMAL_RESERVE;
		if (alchp(size, &got) != 0) { printf("qlboot: no memory\n"); return 1; }
	} else
		printf("qlboot: little memory, none left free for QDOS\n");
	/* the block is [got, got+size): align to a click */
	base = (got + 255) & ~255UL;
	top = (got + size) & ~255UL;
	memset((void *)base, 0, top - base);

	if (fread((void *)base, 1, loadlen, f) != loadlen) {
		printf("qlboot: short image\n"); return 1;
	}
	for (i = 0; i < nrel; i++) {
		if (fread(rb, 1, 4, f) != 4) { printf("qlboot: short relocs\n"); return 1; }
		*(unsigned long *)(base + be32(rb)) += base;
	}
	fclose(f);
	/* tell the kernel where the root file system image is */
	if (pf) strcpy((char *)(base + rootoff), pf);
	/* /dev/fmN -> QDOS file mappings given on the command line */
	for (i = 0; i < NR_FM; i++)
		if (fmset[i]) {
			memset((char *)(base + fmoff + i * FM_NAMELEN), 0, FM_NAMELEN);
			strcpy((char *)(base + fmoff + i * FM_NAMELEN), fmname[i]);
		}
	/* root device: boot_parameters.bp_rootdev and .bp_ramimagedev (big-endian shorts) */
	{
		unsigned char *bp = (unsigned char *)(base + bpoff);
		unsigned int dev = rootdev;
		bp[0] = bp[2] = dev >> 8;
		bp[1] = bp[3] = dev & 0xFF;
	}
	printf("qlboot: image %s, base=%lx top=%lx, root=%x, starting Minix\n", name, base, top, rootdev);

	{
		register void *a0 __asm__("a0") = (void *)base;
		register unsigned long d1 __asm__("d1") = base >> 8;
		register unsigned long d2 __asm__("d2") = top >> 8;
		__asm__ volatile("jmp (a0)" : : "a"(a0), "d"(d1), "d"(d2));
	}
	return 0;
}
