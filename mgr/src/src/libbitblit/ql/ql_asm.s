| 68000 row primitives for libbitblit/ql (used by bit_blit.c when QL_ASM is defined).
| All arguments are longs (the compiler uses -mshort).  Addresses and byte counts must be even.
|   ql_copyrows(dst, src, n, rows, dstride, sstride)   copy n bytes of each of `rows` rows
|   ql_fillrows(dst, pattern, n, rows, dstride)        store the 32 bit pattern in n bytes of each row
| Rows are done in the order given (strides may be negative); they must not overlap each other.
	.text
	.even
	.globl	ql_copyrows
ql_copyrows:
	movem.l	d2-d7/a2-a5,-(sp)
	movea.l	44(sp),a2		| dst
	movea.l	48(sp),a3		| src
	move.l	52(sp),d0		| n
	move.l	56(sp),d1		| rows
	movea.l	60(sp),a4		| dstride
	movea.l	64(sp),a5		| sstride
	tst.l	d1
	ble.s	cout
	move.l	d0,d6
	divu	#12,d6			| quotient = 12 byte blocks, remainder (even) in the high word
	move.l	d6,d7
	swap	d7
	lsr.w	#1,d7			| words left over
	and.l	#0xffff,d6		| blocks
crow:	movea.l	a2,a0
	movea.l	a3,a1
	move.w	d6,d2
	beq.s	ctail
	subq.w	#1,d2
cblk:	movem.l	(a1)+,d3-d5
	movem.l	d3-d5,(a0)
	lea	12(a0),a0
	dbra	d2,cblk
ctail:	move.w	d7,d2
	beq.s	cnext
	subq.w	#1,d2
cwrd:	move.w	(a1)+,(a0)+
	dbra	d2,cwrd
cnext:	adda.l	a4,a2
	adda.l	a5,a3
	subq.l	#1,d1
	bgt.s	crow
cout:	movem.l	(sp)+,d2-d7/a2-a5
	rts

	.globl	ql_fillrows
ql_fillrows:
	movem.l	d2-d7/a2-a5,-(sp)
	movea.l	44(sp),a2		| dst
	move.l	48(sp),d3		| pattern
	move.l	52(sp),d0		| n
	move.l	56(sp),d1		| rows
	movea.l	60(sp),a4		| dstride
	move.l	d3,d4
	move.l	d3,d5
	tst.l	d1
	ble.s	fout
	move.l	d0,d6
	divu	#12,d6
	move.l	d6,d7
	swap	d7
	lsr.w	#1,d7
	and.l	#0xffff,d6
frow:	movea.l	a2,a0
	move.w	d6,d2
	beq.s	ftail
	subq.w	#1,d2
fblk:	movem.l	d3-d5,(a0)
	lea	12(a0),a0
	dbra	d2,fblk
ftail:	move.w	d7,d2
	beq.s	fnext
	subq.w	#1,d2
fwrd:	move.w	d3,(a0)+
	dbra	d2,fwrd
fnext:	adda.l	a4,a2
	subq.l	#1,d1
	bgt.s	frow
fout:	movem.l	(sp)+,d2-d7/a2-a5
	rts
