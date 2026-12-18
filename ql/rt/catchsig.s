	.globl	begsig
	.text
begsig:
	movem.l	%d0-%d1/%a0-%a1,-(%sp)
	clr.l	%d0
	move.w	16(%sp),%d0		| signal number (6 regs = 24, + CCR word... see below)
	move.w	_M+2,-(%sp)
	move.w	%d0,-(%sp)
	asl.l	#2,%d0
	move.l	#__vectab,%a0
	move.l	-4(%a0,%d0.l),%a0
	jsr	(%a0)
	add.l	#2,%sp
	move.w	(%sp)+,_M+2
	movem.l	(%sp)+,%d0-%d1/%a0-%a1
	add.l	#2,%sp
	rtr
