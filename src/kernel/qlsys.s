| qlsys.s - send/receive/sendrec for tasks and (via the libc copy) processes.
| TRAP #5 into the kernel (qlmpx.s).  d0, d1 and a0 are destroyed.
	.text
	.globl	send, receive, sendrec
send:	move.w	#1,d0		| SEND
	bra	L0
receive:
	move.w	#2,d0		| RECEIVE
	bra	L0
sendrec:
	move.w	#3,d0		| BOTH
L0:	move.w	4(sp),d1	| src_dest
	move.l	6(sp),a0	| message pointer
	trap	#5
	rts

| int qdos(struct qregs *r): runs a QDOS trap (#1/#2/#3, r->trap) from USER
| mode, exactly like a QDOS job would: the CPU puts SSP on the QDOS stack and
| QDOS may even suspend our job.  Registers d0-d7/a0-a5 come from / go back
| to the block (see qlqdos.h).  The poll routine never preempts across a trap.
	.globl	qdos
qdos:	move.l	4(sp),a0
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	a0,-(sp)
	move.w	#1,d1
	move.w	#5,d0
	trap	#5
	move.l	(sp),a0
	move.w	60(a0),d0
	cmp.w	#1,d0
	beq	qd1
	cmp.w	#2,d0
	beq	qd2
qd3:	movem.l	(a0),d0-d7/a0-a5
	trap	#3
	bra	qdone
qd2:	movem.l	(a0),d0-d7/a0-a5
	trap	#2
	bra	qdone
qd1:	movem.l	(a0),d0-d7/a0-a5
	trap	#1
qdone:	movem.l	d0-d1/a0-a1,-(sp)
	clr.w	d1
	move.w	#5,d0
	trap	#5
	movem.l	(sp)+,d0-d1/a0-a1
	move.l	(sp)+,a6
	movem.l	d0-d7/a0-a5,(a6)
	movem.l	(sp)+,d2-d7/a2-a6
	rts

| void phys_copy(long src, long dst, long count)  (overlap-safe, 32-bit counts)
	.globl	phys_copy
phys_copy:
	move.l	4(%sp),%a0		| src
	move.l	8(%sp),%a1		| dst
	move.l	12(%sp),%d0		| count
	beq	pc_done
	cmp.l	%a0,%a1
	bhi	pc_back			| dst > src: copy backwards
	move.l	%a0,%d1
	move.l	%a1,-(%sp)
	or.l	(%sp)+,%d1
	btst	#0,%d1
	bne	pc_fb			| odd: bytes only
	move.l	%d0,%d1
	lsr.l	#2,%d1
	beq	pc_fb
	move.l	%d0,-(%sp)
pc_fl:	move.l	(%a0)+,(%a1)+
	subq.l	#1,%d1
	bne	pc_fl
	move.l	(%sp)+,%d0
	and.l	#3,%d0
	beq	pc_done
pc_fb:	move.b	(%a0)+,(%a1)+
	subq.l	#1,%d0
	bne	pc_fb
pc_done:
	rts
pc_back:
	lea	(%a0,%d0.l),%a0
	lea	(%a1,%d0.l),%a1
	| (dst > src here, so ranges may overlap: always go bytewise backwards)
pc_bb:	move.b	-(%a0),-(%a1)
	subq.l	#1,%d0
	bne	pc_bb
	rts

| void zeroclicks(phys_clicks dst, phys_clicks n)  (16-bit args)
	.globl	zeroclicks
zeroclicks:
	moveq	#0,%d0
	move.w	4(%sp),%d0
	lsl.l	#8,%d0
	move.l	%d0,%a0
	moveq	#0,%d1
	move.w	6(%sp),%d1
	beq	zc_done
zc_o:	moveq	#63,%d0			| 64 longs = 1 click
zc_i:	clr.l	(%a0)+
	dbra	%d0,zc_i
	subq.l	#1,%d1
	bne	zc_o
zc_done:
	rts

| void flipclicks(phys_clicks c1, c2, n)
	.globl	flipclicks
flipclicks:
	moveq	#0,%d0
	move.w	4(%sp),%d0
	lsl.l	#8,%d0
	move.l	%d0,%a0
	moveq	#0,%d0
	move.w	6(%sp),%d0
	lsl.l	#8,%d0
	move.l	%d0,%a1
	moveq	#0,%d1
	move.w	8(%sp),%d1
	beq	fc_done
	movem.l	%d2-%d3,-(%sp)
fc_o:	moveq	#63,%d0
fc_i:	move.l	(%a0),%d2
	move.l	(%a1),%d3
	move.l	%d3,(%a0)+
	move.l	%d2,(%a1)+
	dbra	%d0,fc_i
	subq.l	#1,%d1
	bne	fc_o
	movem.l	(%sp)+,%d2-%d3
fc_done:
	rts
