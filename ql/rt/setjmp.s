	.globl	setjmp
	.globl	longjmp
	.text
setjmp:
	move.l	4(%sp),%a0
	move.l	(%sp),(%a0)
	movem.l	%d2-%d7/%a2-%a7,4(%a0)
	clr.l	%d0
	rts

longjmp:
	move.l	4(%sp),%a0
	move.w	8(%sp),%d0
	bne	1f
	move.l	#1,%d0
1:	ext.l	%d0
	movem.l	4(%a0),%d2-%d7/%a2-%a7
	move.l	(%a0),(%sp)
	rts
