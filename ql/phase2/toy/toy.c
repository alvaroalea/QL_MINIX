/* Phase 2c: toy kernel inside one QDOS job.
 * - syscalls through TRAP #5 (MT.TRAPV)
 * - 3 user-mode processes, each with its own stack
 * - preemption from the 50 Hz poll list by redirecting the interrupt frame
 *   to a stub that re-enters the kernel with a TRAP #5 (code -1).
 * Counters live at 0x20000: p0,p1,p2, reg errors, ccr errors, ticks, preempts. */
#define NPROC 3
#define SCR(n) (*(volatile unsigned long *)(0x20000 + (n) * 4))

struct frame {
	unsigned long usp, r[15];
	unsigned short sr;
	unsigned long pc;
} __attribute__((packed));

static struct frame procs[NPROC];
static unsigned char stacks[NPROC][1024];
static int cur = -1;
volatile unsigned long base, myjob, pending, saved_pc;
volatile unsigned short saved_sr;
static unsigned long ut[11], link[3];

extern void entry0(void), entry1(void), entry2(void);
extern void k5(void), pollrt(void), pstub(void);

__asm__(
"	.sect	.text\n"
"_k5:	movem.l	d0-d7/a0-a6,-(sp)\n"
"	move.l	usp,a0\n"
"	move.l	a0,-(sp)\n"
"	move.l	sp,-(sp)\n"
"	jsr	_kernel\n"
"	addq.l	#4,sp\n"
"	move.l	(sp)+,a0\n"
"	move.l	a0,usp\n"
"	movem.l	(sp)+,d0-d7/a0-a6\n"
"	rte\n"
"_pstub:	move.l	d0,-(sp)\n"
"	moveq	#-1,d0\n"
"	trap	#5\n"
"_pollrt:	addq.l	#1,131092\n"
"	tst.l	_base\n"
"	beq	_pr1\n"
"	tst.l	_pending\n"
"	bne	_pr1\n"
"	move.l	163940,d0\n"
"	cmp.l	_myjob,d0\n"
"	bne	_pr1\n"
"	move.l	_base,a0\n"
"	btst	#5,-6(a0)\n"
"	bne	_pr1\n"
"	move.l	-4(a0),a1\n"
"	cmp.w	#20037,-2(a1)\n"
"	beq	_pr1\n"
"	move.l	a1,_saved_pc\n"
"	move.w	-6(a0),_saved_sr\n"
"	move.l	#_pstub,-4(a0)\n"
"	move.l	#1,_pending\n"
"_pr1:	rts\n");

#include "procs.inc"

static void copy(struct frame *d, const struct frame *s)
{
	volatile unsigned short *dp = (volatile unsigned short *)d;
	const unsigned short *sp = (const unsigned short *)s;
	int i;
	for (i = 0; i < (int)(sizeof(struct frame) / 2); i++) dp[i] = sp[i];
}

void kernel(struct frame *f)
{
	unsigned long code = f->r[0];
	void (*e[NPROC])(void);
	int i, k;

	if (code == 0) {			/* INIT: called once from main() */
		e[0] = entry0; e[1] = entry1; e[2] = entry2;
		base = (unsigned long)f + sizeof(struct frame);
		myjob = *(volatile unsigned long *)0x28064;
		for (i = 0; i < NPROC; i++) {
			for (k = 0; k < 15; k++) procs[i].r[k] = 0;
			procs[i].pc = (unsigned long)e[i];
			procs[i].sr = 0;
			procs[i].usp = (unsigned long)(stacks[i] + 1024);
		}
		cur = -1;
	} else if (code == (unsigned long)-1) {	/* PREEMPT */
		f->r[0] = *(unsigned long *)f->usp;
		f->usp += 4;
		f->pc = saved_pc;
		f->sr = (f->sr & 0xff00) | (saved_sr & 0x00ff);
		pending = 0;
		SCR(6)++;
	}
	if (cur >= 0) copy(&procs[cur], f);
	cur = (cur + 1) % NPROC;
	copy(f, &procs[cur]);
}

int main(void)
{
	int i;

	for (i = 0; i < 8; i++) SCR(i) = 0;
	ut[0] = (unsigned long)k5;		/* TRAP #5 */
	link[1] = (unsigned long)pollrt;
	__asm__ volatile(
	"	move.l	%0,a1\n"
	"	moveq	#7,d0\n"		/* MT.TRAPV */
	"	moveq	#-1,d1\n"
	"	trap	#1\n"
	: : "a"((unsigned long)ut - 0x20) : "d0", "d1", "a1");
	__asm__ volatile(
	"	move.l	%0,a0\n"
	"	moveq	#28,d0\n"		/* MT.LPOLL */
	"	trap	#1\n"
	: : "a"(link) : "d0", "a0", "a1", "a2", "a3");
	__asm__ volatile("	moveq	#0,d0\n	trap	#5\n" : : : "d0");
	for (;;) ;
}
