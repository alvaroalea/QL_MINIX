/* Phase 2a experiment: can a QDOS job install its own TRAP #5 handler
 * through the QDOS user-trap table (sysvar $50) and take a syscall in
 * supervisor mode?  Results are dumped at the start of the screen. */
unsigned long ut[11];			/* vectors for TRAP #5..#15 */

__asm__(
"	.sect	.text\n"
"_h5:	move.l	d0,131072\n"		/* d0 passed from user code      */
"	move.w	sr,131076\n"		/* SR inside the handler (S=1?)  */
"	move.w	(sp),131078\n"		/* SR stacked by the exception   */
"	move.l	2(sp),131080\n"		/* return PC                     */
"	move.l	a6,131084\n"		/* a6 on entry                   */
"	move.l	sp,131088\n"
"	move.l	sp,d1\n	and.l	#-32768,d1\n	move.l	d1,a0\n	move.l	80(a0),131092\n	move.l	a0,131096\n"
"	rte\n");
extern void h5(void);

int main(void)
{
	volatile unsigned short *s = (unsigned short *)0x20000;
	unsigned long tbl;
	int i;

	for (i = 0; i < 16; i++) s[i] = 0;
	ut[0] = (unsigned long)h5;		/* trap #5 */
	tbl = (unsigned long)ut - 0x20;		/* entry(5) = tbl + 0x20 */

	/* MT.TRAPV (d0=7): d1 = job id (-1 = me), a1 = table; the vector for
	 * TRAP #n is then read from a1 + 0x0c + 4*n (derived from the ROM). */
	__asm__ volatile(
	"	move.l	%0,a1\n"
	"	moveq	#7,d0\n"
	"	moveq	#-1,d1\n"
	"	trap	#1\n"
	"	move.l	d0,131100\n"
	: : "a"(tbl) : "d0", "d1", "a1");
	s[8] = 1;
	{ volatile long k; for (k = 0; k < 600000; k++) ; }
	s[9] = 1;
	__asm__ volatile("	moveq	#42,d0\n	trap	#5\n" : : : "d0");

	s[10] = 1;
	for (;;) ;
}
