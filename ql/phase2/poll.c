/* Phase 2b experiment: 50 Hz tick through the QDOS poll list (MT.LPOLL).
 * The poll routine counts frames at 0x20010. */
unsigned long link[3];		/* link, routine, spare */

__asm__(
"	.sect	.text\n"
"_pollrt:	addq.l	#1,131088\n"
"	rts\n");
extern void pollrt(void);

int main(void)
{
	volatile unsigned long *s = (unsigned long *)0x20000;
	int i;

	for (i = 0; i < 8; i++) s[i] = 0;
	link[0] = 0;
	link[1] = (unsigned long)pollrt;
	__asm__ volatile(
	"	move.l	%0,a0\n"
	"	moveq	#28,d0\n"		/* MT.LPOLL */
	"	trap	#1\n"
	"	move.l	d0,131072\n"
	: : "a"(link) : "d0", "a0", "a1", "a2", "a3");
	s[1] = 0x12345678;
	for (;;) ;
}
