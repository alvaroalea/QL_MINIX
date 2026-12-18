| lgcc.s - 32-bit multiply/divide helpers for the plain 68000.
| The libgcc that ships with m68k-linux-gnu is built for the 68020 (bsr.l,
| mulu.l, divu.l...) and crashes on a QL.  gcc calls these for long * / %.
	.globl	__mulsi3, __udivsi3, __umodsi3, __divsi3, __modsi3
	.text

| d0 = a * b (low 32 bits)
__mulsi3:
	move.l	4(%sp),%d0
	move.l	8(%sp),%d1
	movem.l	%d2-%d3,-(%sp)
	move.l	%d0,%d2
	mulu.w	%d1,%d2			| al*bl
	move.l	%d0,%d3
	swap	%d3
	mulu.w	%d1,%d3			| ah*bl
	swap	%d1
	mulu.w	%d0,%d1			| al*bh
	add.l	%d1,%d3
	swap	%d3
	clr.w	%d3
	add.l	%d3,%d2
	move.l	%d2,%d0
	movem.l	(%sp)+,%d2-%d3
	rts

| unsigned divide core: d0 = a, d1 = b (b != 0) -> d0 = a / b, d1 = a % b
| clobbers d2, d3
.Ludm:
	cmp.l	#0x10000,%d1
	bcc	.Lbig
	move.l	%d0,%d2
	clr.w	%d0
	swap	%d0			| a >> 16
	divu.w	%d1,%d0			| low = q_hi, high = r_hi
	moveq	#0,%d3
	move.w	%d0,%d3			| q_hi
	move.w	%d2,%d0			| d0 = r_hi:a_lo
	divu.w	%d1,%d0			| low = q_lo, high = r
	swap	%d3
	move.w	%d0,%d3			| q = q_hi:q_lo
	swap	%d0
	moveq	#0,%d1
	move.w	%d0,%d1			| remainder
	move.l	%d3,%d0
	rts
.Lbig:
	moveq	#0,%d2			| remainder
	moveq	#31,%d3
1:	add.l	%d0,%d0
	addx.l	%d2,%d2
	cmp.l	%d1,%d2
	bcs	2f
	sub.l	%d1,%d2
	addq.l	#1,%d0
2:	dbra	%d3,1b
	move.l	%d2,%d1
	rts

__udivsi3:
	movem.l	%d2-%d3,-(%sp)
	move.l	16(%sp),%d1
	move.l	12(%sp),%d0
	bsr	.Ludm
	movem.l	(%sp)+,%d2-%d3
	rts

__umodsi3:
	movem.l	%d2-%d3,-(%sp)
	move.l	16(%sp),%d1
	move.l	12(%sp),%d0
	bsr	.Ludm
	move.l	%d1,%d0
	movem.l	(%sp)+,%d2-%d3
	rts

__divsi3:
	movem.l	%d2-%d4,-(%sp)
	moveq	#0,%d4
	move.l	16(%sp),%d0
	bpl	1f
	neg.l	%d0
	not.l	%d4
1:	move.l	20(%sp),%d1
	bpl	2f
	neg.l	%d1
	not.l	%d4
2:	bsr	.Ludm
	tst.l	%d4
	beq	3f
	neg.l	%d0
3:	movem.l	(%sp)+,%d2-%d4
	rts

__modsi3:
	movem.l	%d2-%d4,-(%sp)
	moveq	#0,%d4
	move.l	16(%sp),%d0
	bpl	1f
	neg.l	%d0
	not.l	%d4
1:	move.l	20(%sp),%d1
	bpl	2f
	neg.l	%d1
2:	bsr	.Ludm
	move.l	%d1,%d0
	tst.l	%d4
	beq	3f
	neg.l	%d0
3:	movem.l	(%sp)+,%d2-%d4
	rts
