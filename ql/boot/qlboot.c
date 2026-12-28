/* qlboot.c - QDOS-side loader of the Minix/QL image.  Runs as a normal QDOS
 * job (EXEC), allocates the biggest common-heap block it can get, loads the
 * image into it, relocates it and jumps to ql_start (image offset 0) in user
 * mode.  From then on this job IS Minix (see QL-PORT.md).
 * Build with qdos-gcc 16 (32-bit int is fine here). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define MINIMAL_RESERVE	0x10000UL	/* left free for QDOS: heap and slave blocks */
#define MIN_FREE	160		/* KB that ram=NN has to leave free for programs */
#define MAX_RAM		16383		/* KB, limit of the file system server */
#define NR_FM		16		/* /dev/fm0..fm15 (see qlio.c) */
#define FM_NAMELEN	40
#define DEV_FM0		0x700		/* root device number of /dev/fm0 */

/* Options: the SuperBASIC string variable M$, set before the EXEC:
 *	10 M$="root=fm1 fm1=win1_my_root [image]"
 *	20 EXEC flp1_qlboot
 * The EXEC parameter string (argc/argv) is ignored: it needs Toolkit II and is not
 * reliable without it.
 *   root=fmN	which /dev/fmN is the root file system (default fm0)
 *		or fdN / sdN: a whole floppy / QubIDE partition
 *   fmN=NAME	map /dev/fmN to the QDOS file NAME (default: fm0 = <dev>minix_root,
 *		fm1 = <dev>minix_usr, <dev> being where minix_img was found)
 *   ram=NN	size of the RAM disk /dev/ram in KB (default 0: none); /etc/rc mounts it on /tmp
 *   NAME	anything else is the name of the Minix image to load
 */
static char cmd[256];
static char *imgname;
static char fmname[NR_FM][FM_NAMELEN];
static int fmset[NR_FM];
static unsigned int rootdev = DEV_FM0;
static unsigned int ramsize;		/* KB */

int _mt_susjb(long job, short frames, char *flag);
int _sd_clear(long chan, short timeout);
#define mt_susjb _mt_susjb
#define sd_clear _sd_clear

extern char *_sys_var;		/* system variables (C runtime, from MT.INF) */

/* Replaces _envsetup of the C runtime, which runs before main and copies the Toolkit II
 * default directories (string pointers at $AC, $B0 and $B4 of the system variables) without
 * checking them.  Without TK2 they are 0 and the length comes from address 0 of the ROM: 3 in
 * the JS ROM, but $4C02 in Minerva, which smashed the stack.  Nothing here needs them. */
void _envsetup(char *env)
{
	(void)env;
}

#define SV_BASIC	0x10		/* system variables: job 0 */
#define SV_RAMT		0x20		/* end of the RAM */
#define JB_END		0x68		/* job header; the BASIC variables follow */
#define BV_NTBAS	0x18		/* name table: 8 bytes per entry */
#define BV_NTP		0x1C
#define BV_NLBAS	0x20		/* name list */
#define BV_VVBAS	0x28		/* values */

/* The BASIC tables may have odd addresses: read them by bytes */
static unsigned long be32(const unsigned char *p)
{
	return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16) | (p[2] << 8) | p[3];
}

#define SV_KEYQ		0x4C		/* current keyboard queue */
#define SD_END		0x68		/* window definition of a console channel */
#define SD_XINC		0x26		/* size of the cursor: 2 words */
#define SD_SCRB		0x32
#define SD_CURF		0x43

/* The loader and Minix use the whole screen */
struct {				/* WINDOWDEF_t of <qdos.h> */
	unsigned char border_colour, border_width, paper, ink;
	unsigned short width, height, x_origin, y_origin;
} _condetails = { 0, 0, 0, 7, 512, 256, 0, 0 };

/* The cursor of the BASIC window flashes while its keyboard queue is the current one,
 * and it stayed on the screen of Minix.  Make current an empty queue whose window has
 * no size, so the cursor is never drawn; undone if Minix does not start.  The cursor must
 * be there (SD_CURF not 0), because BASIC, which reads its line again and again, takes the
 * queue back if the current one has none. */
static unsigned long qwin[SD_END / 4 + 4 + 4], oldq;

static void hide_cursor(void)
{
	unsigned char *q = (unsigned char *)qwin + SD_END;

	((unsigned short *)qwin)[SD_SCRB / 2 + 1] = 1;	/* not the start of a screen */
	*(unsigned long *)((char *)qwin + SD_XINC) = 0x0006000AUL;
	((unsigned char *)qwin)[SD_CURF] = 0xFF;	/* there is a cursor, not drawn now */
	((unsigned long *)q)[0] = (unsigned long)q;	/* next queue */
	((unsigned long *)q)[1] = (unsigned long)(q + 32);
	((unsigned long *)q)[2] = ((unsigned long *)q)[3] = (unsigned long)(q + 16);
	oldq = *(volatile unsigned long *)(_sys_var + SV_KEYQ);
	*(volatile unsigned long *)(_sys_var + SV_KEYQ) = (unsigned long)q;
}

/* BASIC goes back to its input after the EXEC and puts its cursor there: wait for it */
static void wait_basic(void)
{
	int i;

	for (i = 0; i < 25 && ((volatile unsigned char *)oldq)[SD_CURF - SD_END] == 0; i++)
		mt_susjb(-1, 2, (char *)0);
}

static void show_cursor(void)
{
	*(volatile unsigned long *)(_sys_var + SV_KEYQ) = oldq;
}

#define IN_RAM(p)	((p) > sv && (p) < ramt)

/* Copy M$ to cmd[]; m_len = its length, -1 if there is no such variable.  Called in
 * supervisor mode, so BASIC can not move its tables meanwhile. */
static int m_len;

static void read_m(void)
{
	const unsigned char *sv = (const unsigned char *)_sys_var;
	const unsigned char *ramt = (const unsigned char *)be32(sv + SV_RAMT);
	const unsigned char *bv, *nt, *ntp, *nl, *vv, *p;
	unsigned long off;
	int i;

	m_len = -1;
	bv = (const unsigned char *)be32(sv + SV_BASIC) + JB_END;
	if (!IN_RAM(bv)) return;
	nt = bv + be32(bv + BV_NTBAS);
	ntp = bv + be32(bv + BV_NTP);
	nl = bv + be32(bv + BV_NLBAS);
	vv = bv + be32(bv + BV_VVBAS);
	if (!IN_RAM(nt) || !IN_RAM(ntp) || !IN_RAM(nl) || !IN_RAM(vv)) return;
	for (; nt + 8 <= ntp; nt += 8) {
		if (nt[0] != 2 || nt[1] != 1) continue;		/* not a string variable */
		p = nl + ((nt[2] << 8) | nt[3]);
		if (!IN_RAM(p) || p[0] != 2 || (p[1] | 0x20) != 'm' || p[2] != '$') continue;
		off = be32(nt + 4);
		if (off & 0x80000000UL) return;			/* no value yet */
		p = vv + off;
		if (!IN_RAM(p)) return;
		m_len = (p[0] << 8) | p[1];
		for (i = 0; i < m_len && i < (int)sizeof cmd - 1; i++) cmd[i] = p[2 + i];
		cmd[i] = 0;
		return;
	}
}

/* QDOS names are the same in capitals and small letters */
static int same_name(const char *a, const char *b)
{
	for (; *a; a++, b++)
		if (*a != *b && ((*a ^ *b) != 0x20 || (*a | 0x20) < 'a' || (*a | 0x20) > 'z')) return 0;
	return *b == 0;
}

static int parse_args(void)
{
	char *p, *q, *eq;
	int n, i;

	__asm__ volatile("trap #0\n\tjsr (%0)\n\tandi.w #0xdfff,sr"
		: : "a"(read_m) : "d0", "d1", "a0", "a1", "memory", "cc");
	if (m_len >= (int)sizeof cmd) { printf("qlboot: M$ is too long (max %d)\n", (int)sizeof cmd - 1); return -1; }
	if (m_len > 0) printf("qlboot: M$=%s\n", cmd);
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
		} else if (!strcmp(p, "ram")) {
			n = strlen(eq);
			if (n < 1 || n > 5 || (int)strspn(eq, "0123456789") != n || atoi(eq) > MAX_RAM) {
				printf("qlboot: ram=%s: use the size in KB, 0..%d\n", eq, MAX_RAM); return -1;
			}
			ramsize = atoi(eq);
		} else if (!strncmp(p, "fm", 2) && p[2] && (n = atoi(p + 2)) >= 0 && n < NR_FM) {
			if (strlen(eq) >= FM_NAMELEN) { printf("qlboot: %s too long\n", eq); return -1; }
			for (i = 0; i < NR_FM; i++)
				if (i != n && fmset[i] && same_name(fmname[i], eq)) {
					printf("qlboot: %s is in fm%d and fm%d, use only one\n", eq, i, n); return -1;
				}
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

static int load(void)
{
	static const char *prefix[] = { "flp1_", "win1_", "sdc1_", "flp2_", "win2_", "mdv1_", 0 };
	char name[48];
	unsigned char hdr[28], rb[4];
	unsigned long loadlen, memlen, nrel, rootoff, fmoff, bpoff, base, got, top, size, i;
	const char *pf = 0;
	FILE *f = 0;
	int k;

	if (parse_args() < 0) return 1;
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
	if (ramsize) {
		long most = (long)((top - base - memlen) / 1024) - MIN_FREE;

		if ((long)ramsize > most) {
			if (most > 0) printf("qlboot: ram=%u is too big, the most here is %ld\n", ramsize, most);
			else printf("qlboot: not enough memory for a RAM disk\n");
			return 1;
		}
	}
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
		bp[4] = ramsize >> 8;		/* bp_ramsize */
		bp[5] = ramsize & 0xFF;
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

int main(void)
{
	int r;

	hide_cursor();
	wait_basic();
	sd_clear(fgetchid(stdout), -1);
	printf("Minix/QL loader\n");
	fflush(stdout);
	r = load();			/* it only comes back if something is wrong */
	show_cursor();
	return r;
}
