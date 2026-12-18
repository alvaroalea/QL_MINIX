/* qlboot.c - QDOS-side loader of the Minix/QL image.  Runs as a normal QDOS
 * job (EXEC), allocates the biggest common-heap block it can get, loads the
 * image into it, relocates it and jumps to ql_start (image offset 0) in user
 * mode.  From then on this job IS Minix (see QL-PORT.md).
 * Build with qdos-gcc 16 (32-bit int is fine here). */
#include <stdio.h>
#include <string.h>

#define MINIMAL_RESERVE	0x10000UL	/* left to QDOS for its own heap */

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

static unsigned long be32(const unsigned char *p)
{
	return ((unsigned long)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

int main(int argc, char **argv)
{
	static const char *prefix[] = { "flp1_", "win1_", "sdc1_", "flp2_", "win2_", "mdv1_", 0 };
	char name[48];
	unsigned char hdr[20], rb[4];
	unsigned long loadlen, memlen, nrel, rootoff, base, got, top, size, i;
	const char *pf = 0;
	FILE *f = 0;
	int k;

	printf("Minix/QL loader\n");
	if (argc > 1) {			/* explicit image name */
		strcpy(name, argv[1]);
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
	if (fread(hdr, 1, 20, f) != 20 || memcmp(hdr, "QMX2", 4)) {
		printf("qlboot: bad image\n"); return 1;
	}
	loadlen = be32(hdr + 4); memlen = be32(hdr + 8); nrel = be32(hdr + 12);
	rootoff = be32(hdr + 16);

	/* biggest block we can get */
	for (size = 0x400000UL; size >= memlen + 0x4000UL; size -= 0x4000UL)
		if (alchp(size, &got) == 0) break;
	if (size < memlen + 0x4000UL) { printf("qlboot: no memory\n"); return 1; }
	/* the block is [got, got+size): align to a click, keep a reserve */
	base = (got + 255) & ~255UL;
	top = (got + size - MINIMAL_RESERVE) & ~255UL;
	if (top < base + memlen) top = (got + size) & ~255UL;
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
	printf("qlboot: image %s, base=%lx top=%lx, starting Minix\n", name, base, top);

	{
		register void *a0 __asm__("a0") = (void *)base;
		register unsigned long d1 __asm__("d1") = base >> 8;
		register unsigned long d2 __asm__("d2") = top >> 8;
		__asm__ volatile("jmp (a0)" : : "a"(a0), "d"(d1), "d"(d2));
	}
	return 0;
}
