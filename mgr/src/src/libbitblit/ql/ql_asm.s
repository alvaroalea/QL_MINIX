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

| ql_shiftrows(dst, src, nd, ns, sb, rows, dstride, sstride, sstep, lmask, rmask, rtl)
| Copy (SRC) of `rows` rows to the screen (both planes written) when the source is shifted
| by sb pixels (-7..7, not 0) against the destination: nd destination bytes per row, ns
| (at most 72) source bytes (at sstep bytes from each other: 2 on the screen, 1 in memory),
| the source is zero outside its ns bytes.  The first and last destination byte only change
| the pixels of lmask / rmask.  With rtl (source and destination are the same rows, the
| destination to the right) the source row is copied to a buffer first.  The same as
| bit_blit's general code, about eight times faster.
	.globl	ql_shiftrows
ql_shiftrows:
	movem.l	d2-d7/a2-a6,-(sp)	| 44 bytes
	lea	-92(sp),sp		| 0: first dst byte, 1: last dst byte, 4: nA, 8: nB, 12: offset of last,
					| 16: sstep, 20: source row buffer (72 bytes)
	movea.l	140(sp),a2		| dst row
	movea.l	144(sp),a3		| src row
	move.l	148(sp),d6		| nd
	move.l	152(sp),d7		| ns
	move.l	156(sp),d4		| sb
	move.l	160(sp),d5		| rows
	movea.l	164(sp),a4		| dstride
	movea.l	168(sp),a5		| sstride
	movea.l	172(sp),a6		| sstep
	tst.l	d5
	ble	sxout
	move.l	a6,16(sp)
	tst.l	184(sp)
	beq	sxi0
	moveq	#1,d0			| rtl: the rows are read from the buffer
	movea.l	d0,a6
sxi0:	move.l	d6,d0
	subq.l	#1,d0
	add.l	d0,d0
	move.l	d0,12(sp)		| offset of the last destination byte
	| nA = bytes read from the source (min(nd, ns-1) for sb > 0, min(nd, ns) for sb < 0)
	move.l	d7,d0
	tst.l	d4
	bmi	sx0
	subq.l	#1,d0
sx0:	cmp.l	d6,d0
	ble	sx1
	move.l	d6,d0
sx1:	move.l	d0,4(sp)		| nA
	move.l	d6,d1
	sub.l	d0,d1
	move.l	d1,8(sp)		| nB = zero source bytes
	tst.l	d4
	bmi	sxneg
	moveq	#8,d0			| sb > 0: out = low byte of W >> (8 - sb)
	sub.l	d4,d0
	move.l	d0,d4
	bra	sxrowp
sxneg:	neg.l	d4
	bra	sxrown

| the source row: a3, or the buffer it was copied to (rtl); result in a0
sxsrc:	movea.l	a3,a0
	tst.l	188(sp)
	beq	sxs9
	lea	24(sp),a1
	move.l	20(sp),d0		| the real sstep
	move.w	d7,d1
	subq.w	#1,d1
sxs2:	move.b	(a0),(a1)+
	adda.l	d0,a0
	dbra	d1,sxs2
	lea	24(sp),a0
sxs9:	rts

| sb > 0: out = ((B[k] << 8 | B[k+1]) << sb) >> 8, that is the low byte of W >> (8 - sb)
sxrowp:
	bsr	sxsrc
	movea.l	a2,a1
	move.b	(a1),0(sp)
	move.l	12(sp),d0
	move.b	(a1,d0.l),1(sp)
	moveq	#0,d0
	move.b	(a0),d0			| B[0]
	adda.l	a6,a0
	move.l	4(sp),d2
	beq	sxp2
	subq.w	#1,d2
sxp1:	lsl.w	#8,d0
	move.b	(a0),d0
	adda.l	a6,a0
	move.w	d0,d1
	lsr.w	d4,d1
	move.b	d1,(a1)+
	move.b	d1,(a1)+
	dbra	d2,sxp1
sxp2:	move.l	8(sp),d2
	beq	sxpend
	subq.w	#1,d2
sxp3:	lsl.w	#8,d0
	move.w	d0,d1
	lsr.w	d4,d1
	move.b	d1,(a1)+
	move.b	d1,(a1)+
	dbra	d2,sxp3
sxpend:	bsr	sxmask
	adda.l	a4,a2
	adda.l	a5,a3
	subq.l	#1,d5
	bgt	sxrowp
	bra	sxout

| sb < 0: out = (B[k-1] << 8 | B[k]) >> -sb
sxrown:
	bsr	sxsrc
	movea.l	a2,a1
	move.b	(a1),0(sp)
	move.l	12(sp),d0
	move.b	(a1,d0.l),1(sp)
	moveq	#0,d0
	move.l	4(sp),d2
	beq	sxn2
	subq.w	#1,d2
sxn1:	lsl.w	#8,d0
	move.b	(a0),d0
	adda.l	a6,a0
	move.w	d0,d1
	lsr.w	d4,d1
	move.b	d1,(a1)+
	move.b	d1,(a1)+
	dbra	d2,sxn1
sxn2:	move.l	8(sp),d2
	beq	sxnend
	subq.w	#1,d2
sxn3:	lsl.w	#8,d0
	move.w	d0,d1
	lsr.w	d4,d1
	move.b	d1,(a1)+
	move.b	d1,(a1)+
	dbra	d2,sxn3
sxnend:	bsr	sxmask
	adda.l	a4,a2
	adda.l	a5,a3
	subq.l	#1,d5
	bgt	sxrown
sxout:	lea	92(sp),sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts

| restore the pixels outside the masks of the first and the last byte of the row at a2
| (the saved bytes are at 4(sp) and 5(sp), the offset of the last one at 16(sp): the
| return address is on top)
sxmask:	move.l	180(sp),d0		| lmask
	cmp.b	#0xFF,d0
	beq	sxm1
	movea.l	a2,a1
	move.b	(a1),d1
	and.b	d0,d1
	not.b	d0
	move.b	4(sp),d3
	and.b	d0,d3
	or.b	d3,d1
	move.b	d1,(a1)+
	move.b	d1,(a1)
sxm1:	move.l	184(sp),d0		| rmask
	cmp.b	#0xFF,d0
	beq	sxm2
	movea.l	a2,a1
	adda.l	16(sp),a1
	move.b	(a1),d1
	and.b	d0,d1
	not.b	d0
	move.b	5(sp),d3
	and.b	d0,d3
	or.b	d3,d1
	move.b	d1,(a1)+
	move.b	d1,(a1)
sxm2:	rts
