| qlmpx.s - Minix for the Sinclair QL: kernel entry, process switch, tick.
| (replaces stmpx.s).  GNU as: as --register-prefix-optional -m68000
|
| Everything runs inside ONE QDOS job.  Minix tasks and processes run in USER
| mode; the kernel runs only inside TRAP #5 (or the preempt re-entry), on its
| own stack with interrupts masked, and returns with RTE to the user context.
| QDOS must find SSP inside its sysvar block whenever it takes an exception,
| so restart() puts SSP back on the QDOS stack right before RTE.
|
| TRAP #5 convention (same as the ST version, but trap #5, QDOS owns #0):
|   d0.w = SEND(1)/RECEIVE(2)/BOTH(3), d1.w = src_dest, a0 = message pointer
|   d0.w = -1 : preempt re-entry from the tick stub (original d0 on user stack)
|   d0.w =  0 : first entry (proc_ptr == 0): boot the kernel

K_STACK_BYTES	= 1024
sava6		= 56
savsp		= 60
savpc		= 64
savsr		= 68

	.text
	.globl	ql_start, k5, pollrt, pstub
	.globl	mouserr, thorerr, mlink, ql_qimi, ql_mring, ql_mhead, ql_mtail
	.globl	lock, unlock, restore, reboot, sizes

| ---------------------------------------------------------------------------
| ql_start: entry of the image, called by the loader in user mode inside the
| loader's QDOS job, after relocation.  d1.w = image base in clicks,
| d2.w = end of usable memory in clicks.  Registers TRAP #5 (MT.TRAPV) and the
| 50 Hz poll routine (MT.LPOLL) with QDOS, then enters the kernel.
ql_start:
	move.w	d1,ql_base_clicks
	move.w	d2,ql_memtop_clicks
	move.l	#k5,uttab
	move.l	#pollrt,pollink+4
	bsr	exc_setup		| find the ROM's default exception path, fill uttbl
	lea	uttbl,a1		| MT.TRAPV: vector(n) = a1 + 0x0c + 4*n
	moveq	#7,d0
	moveq	#-1,d1
	trap	#1
	lea	pollink,a0		| MT.LPOLL
	moveq	#28,d0
	trap	#1
	moveq	#0,d0
	trap	#5			| boot the kernel (never returns here)
ql_hang:
	bra	ql_hang

| ---------------------------------------------------------------------------
| TRAP #5 handler (entered in supervisor mode on the QDOS stack, frame = SR,PC)
k5:
	tst.l	proc_ptr
	beq	kinit
	move.l	a6,-(sp)
	move.l	proc_ptr,a6
	movem.l	d0-d7/a0-a5,(a6)
	move.l	(sp)+,sava6(a6)
	move.l	usp,a1
	move.l	a1,savsp(a6)
	move.w	(sp)+,savsr(a6)
	move.l	(sp)+,savpc(a6)
	move.w	#0x2700,sr
	move.l	#kstk_area+K_STACK_BYTES,sp
	move.b	#0,k_reenter		| from -1 when not reentering
	move.w	ql_ri,d2
	lea	ql_ring,a1
	move.l	savpc(a6),(a1,d2.w)
	move.w	d0,4(a1,d2.w)
	move.w	d1,6(a1,d2.w)
	addq.w	#8,d2
	and.w	#0x7f,d2
	move.w	d2,ql_ri
	cmp.w	#-1,d0
	beq	preempt
	cmp.w	#5,d0
	bne	sys
	move.w	d1,ql_npn	| d0=5: user sets/clears the no-preempt flag
	move.l	proc_ptr,a6
	clr.l	(a6)
	bra	restart
sys:
	move.l	a0,-(sp)		| m_ptr
	move.w	d1,-(sp)		| src_dest
	move.w	d0,-(sp)		| SEND/RECEIVE/BOTH
	move.l	proc_ptr,a6		| needed to store the return value
	jsr	sys_call		| warning: sys_call may change proc_ptr
	move.l	d0,(a6)
	add.l	#8,sp
	bra	restart

kinit:					| very first entry
	lea	6(sp),a0
	move.l	a0,ql_qbase		| top of the QDOS supervisor stack
	move.l	163940,ql_myjob		| sv_jbpnt: our job
	move.w	#0x2700,sr
	move.l	#kstk_area+K_STACK_BYTES,sp
	jsr	main
	bra	restart

preempt:				| tick: stub pushed d0 on the user stack
	addq.w	#1,ql_tr+0
	move.l	savsp(a6),a0
	move.l	(a0)+,(a6)		| restore d0
	move.l	a0,savsp(a6)
	move.l	ql_spc,savpc(a6)	| back to the interrupted pc ...
	move.w	ql_ssr,savsr(a6)	| ... and condition codes
	clr.l	ql_pending
	addq.w	#1,ql_tr+2
	jsr	ql_tick			| run clock_handler for each missed tick
	addq.w	#1,ql_tr+4
	tst.l	rdy_head		| TASK_Q = 0: any task readied?
	beq	restart
	addq.w	#1,ql_tr+6
	jsr	lock_pick_proc
	addq.w	#1,ql_tr+8
					| fall into restart
restart:
	move.w	#0x2700,sr
	tst.b	k_reenter
	bne	over_unhold
	tst.l	held_head
	beq	over_unhold
	jsr	unhold
over_unhold:
	sub.b	#1,k_reenter
	move.w	ql_npn,ql_nopreempt	| kernel exit: only kernel call 5 leaves it set
	clr.w	ql_npn
	jsr	checksp
	move.l	proc_ptr,a6
	move.l	savsp(a6),a0
	move.l	a0,usp
	move.l	ql_qbase,sp		| SSP back on the QDOS stack
	move.l	savpc(a6),-(sp)
	move.w	savsr(a6),-(sp)
	and.w	#0x00ff,(sp)		| always return to USER mode, level 0
	addq.w	#1,ql_tr+10
	move.l	savpc(a6),ql_tr+12
	move.l	savsp(a6),ql_tr+16
	move.w	savsr(a6),ql_tr+20
	move.l	a6,ql_tr+22
	movem.l	(a6),d0-d7/a0-a6
	rte

| ---------------------------------------------------------------------------
| 50 Hz QDOS poll routine (MT.LPOLL; supervisor mode, scratch d0-d3/a0-a3).
| Counts the tick, and if the interrupted code is a Minix user context of OUR
| job it redirects the interrupt return to pstub.  See QL-PORT.md.
pollrt:
	addq.l	#1,ql_ticks
	tst.w	ql_nopreempt
	bne	sk1
	tst.l	ql_qbase
	beq	sk2
	tst.l	ql_pending
	bne	sk3
	move.l	163940,d0
	cmp.l	ql_myjob,d0
	bne	sk4
	move.l	ql_qbase,a0
	btst	#5,-6(a0)		| frame SR: supervisor? then not a user ctx
	bne	sk5
	move.l	-4(a0),a1		| interrupted pc
	move.w	-2(a1),d0
	and.w	#0xfff0,d0
	cmp.w	#0x4e40,d0		| just after a TRAP #n: it is a trap frame
	beq	sk6
	move.l	a1,ql_spc
	move.w	-6(a0),ql_ssr
	move.l	#pstub,-4(a0)
	move.l	#1,ql_pending
pr_ret:
	rts
sk1:	addq.w	#1,ql_sk+2
	bra	pr_ret
sk2:	addq.w	#1,ql_sk+4
	bra	pr_ret
sk3:	addq.w	#1,ql_sk+6
	bra	pr_ret
sk4:	addq.w	#1,ql_sk+8
	bra	pr_ret
sk5:	addq.w	#1,ql_sk+10
	bra	pr_ret
skodd:	move.l	a1,ql_oddpc
	move.l	d0,ql_oddsp
	addq.w	#1,ql_sk+14
	bra	pr_ret
sk6:	move.l	a1,ql_skpc
	addq.w	#1,ql_sk+12
	bra	pr_ret


pstub:					| runs in user mode in the preempted context
	move.l	d0,-(sp)
	moveq	#-1,d0
	trap	#5


| ---------------------------------------------------------------------------
| QIMI mouse: external interrupt server (MT.LXINT; supervisor mode, scratch
| d0-d3/a0-a3).  Each interrupt is one step per axis.  Reads the movement and
| button registers, acknowledges the interface ($1BFBE: read) and appends an
| event (dx, dy with dy>0 = up, buttons: bit0 left, bit1 right, pressed = 1,
| and a pad byte) to a 128 entry ring (127 usable; when it is full the steps are
| added to the last event, saturating at 127); ql_mhead is written only here, ql_mtail
| only by the kernel (qlio.c).  A full ring drops the event.  Events that
| change nothing are not stored.
mouserr:
	move.b	0x1bfbc,d0		| movement
	move.b	0x1bf9c,d1		| buttons, 0 = pressed
	tst.b	0x1bfbe			| acknowledge, enables the next interrupt
	tst.b	ql_qimi			| nobody uses it: forget the step
	beq	mo_ret
	moveq	#0,d2			| dx
	btst	#2,d0
	beq	mo1
	moveq	#1,d2
	btst	#4,d0
	bne	mo1
	moveq	#-1,d2
mo1:	moveq	#0,d3			| dy
	btst	#5,d0
	beq	mo2
	moveq	#-1,d3
	btst	#0,d0
	beq	mo2
	moveq	#1,d3
mo2:	moveq	#0,d0			| buttons
	btst	#5,d1
	bne	mo3
	moveq	#1,d0
mo3:	btst	#4,d1
	bne	mo4
	or.b	#2,d0
	bra	mo4
| ---------------------------------------------------------------------------
| CST Thor mouse (MC6821 PIA A side at $FE040, IRQA = the same external
| interrupt): same ring and same event as mouserr.  CRA bit 7 = X pulse, bit 6 =
| Y pulse; reading the data register clears them and gives PA3 left, PA4 right
| (0 = pressed), PA6 = 1 X goes left, PA7 = 1 Y goes down.
thorerr:
	move.b	0xfe044,d0		| CRA: which pulses
	move.b	0xfe040,d1		| ORA: pins, clears the flags
	moveq	#0,d2			| dx
	btst	#7,d0
	beq	th1
	moveq	#1,d2
	btst	#6,d1
	beq	th1
	moveq	#-1,d2
th1:	moveq	#0,d3			| dy (up > 0)
	btst	#6,d0
	beq	th2
	moveq	#1,d3
	btst	#7,d1
	beq	th2
	moveq	#-1,d3
th2:	moveq	#0,d0			| buttons
	btst	#3,d1
	bne	th3
	moveq	#1,d0
th3:	btst	#4,d1
	bne	mo4
	or.b	#2,d0
mo4:	move.w	ql_mhead,d1
	tst.b	d2
	bne	mo5
	tst.b	d3
	bne	mo5
	cmp.b	ql_mlast,d0
	beq	mo_ret			| nothing new
mo5:	move.b	d0,ql_mlast
	move.w	d1,d0
	addq.w	#4,d0
	and.w	#0x1ff,d0		| next head
	cmp.w	ql_mtail,d0
	beq	mo_full
	lea	ql_mring,a0
	adda.w	d1,a0
	move.b	d2,(a0)+
	move.b	d3,(a0)+
	move.b	ql_mlast,(a0)+
	clr.b	(a0)
	move.w	d0,ql_mhead
mo_ret:	rts
mo_full:				| ring full: add the steps to the last event (same buttons)
	move.w	d1,d0
	subq.w	#4,d0
	and.w	#0x1ff,d0
	lea	ql_mring,a0
	adda.w	d0,a0
	move.b	ql_mlast,d1
	cmp.b	2(a0),d1
	bne	mo_ret
	move.b	(a0),d1
	ext.w	d1
	ext.w	d2
	add.w	d2,d1
	cmp.w	#127,d1
	bgt	mo_ret
	cmp.w	#-127,d1
	blt	mo_ret
	move.b	d1,(a0)
	move.b	1(a0),d1
	ext.w	d1
	ext.w	d3
	add.w	d3,d1
	cmp.w	#127,d1
	bgt	mo_ret
	cmp.w	#-127,d1
	blt	mo_ret
	move.b	d1,1(a0)
	rts

| ---------------------------------------------------------------------------
| lock()/unlock()/restore(): kernel critical sections.  There is no
| interrupt masking in user mode: they set a flag the poll routine honours.
lock:
	moveq	#0,d0
	move.w	ql_nopreempt,d0
	move.w	#1,ql_nopreempt
	rts
restore:
	move.w	4(sp),ql_nopreempt
	rts
unlock:
	clr.w	ql_nopreempt
	rts
reboot:
	bra	reboot

| ---------------------------------------------------------------------------
| CPU exceptions.  The ROM's common exception code (bsr.s stubs, one per
| vector) jumps through the MT.TRAPV table once it is set: slot k holds the
| handler for stub k: 0 address error, 1 illegal, 2 divide by zero, 3 CHK,
| 4 TRAPV, 5 privilege violation, 6 trace.  We get control in supervisor mode
| with the hardware frame on SSP and the faulting registers intact.
| Faults of a Minix user context become a signal; anything else goes to the
| ROM's default path, found at start-up (ql_defjmp) by looking for its
| "tst.l 80(a6)/bne" test, so other jobs behave as before.
exc_setup:				| called in user mode from ql_start
	move.l	0xc,a0			| stub of the address error vector: bsr.s C
	lea	2(a0),a1
	move.l	a1,ql_defret0
	move.b	1(a0),d0
	ext.w	d0
	lea	2(a0,d0.w),a0		| C = common entry
	moveq	#47,d1
1:	cmp.w	#0x4aae,(a0)		| tst.l 80(a6)
	bne	2f
	cmp.w	#0x0050,2(a0)
	bne	2f
	move.w	4(a0),d0
	and.w	#0xff00,d0
	cmp.w	#0x6600,d0		| bne
	bne	2f
	lea	6(a0),a1
	move.l	a1,ql_defjmp		| the ROM's "no table set" path
	bra	3f
2:	addq.l	#2,a0
	dbra	d1,1b
3:	move.l	#exh3,uttbl+0
	move.l	#exh4,uttbl+4
	move.l	#exh5,uttbl+8
	move.l	#exh6,uttbl+12
	move.l	#exh7,uttbl+16
	move.l	#exh8,uttbl+20
	move.l	#exh9,uttbl+24
	rts

	.macro	exstub	vec,fs,ret
	move.w	#\vec,ql_excv
	move.w	#\fs,ql_exfs
	bra	\ret
	.endm
exh3:	exstub	3,8,exa			| address error: 14-byte frame
exh4:	exstub	4,0,exo
exh5:	exstub	5,0,exo
exh6:	exstub	6,0,exo
exh7:	exstub	7,0,exo
exh8:	exstub	8,0,exo
exh9:	exstub	9,0,exo
exa:	move.l	ql_defret0,ql_exret
	bra	excgen
exo:	clr.l	ql_exret
excgen:	move.l	d0,-(sp)
	move.l	a0,-(sp)
	tst.l	proc_ptr
	beq	exfall2
	move.l	163940,d0		| sv_jbpnt: current job
	cmp.l	ql_myjob,d0
	bne	exfall2
	lea	8(sp),a0
	move.w	ql_exfs,d0
	adda.w	d0,a0			| a0 -> SR of the frame
	move.w	(a0),d0
	and.w	#0x2000,d0
	bne	exfall2			| fault in supervisor mode: not ours
	move.w	(a0),ql_exsr
	move.l	2(a0),ql_expc
	move.l	(sp)+,a0
	move.l	(sp)+,d0
	move.l	a6,-(sp)
	move.l	proc_ptr,a6
	movem.l	d0-d7/a0-a5,(a6)
	move.l	(sp)+,sava6(a6)
	move.l	usp,a1
	move.l	a1,savsp(a6)
	move.w	ql_exsr,savsr(a6)
	move.l	ql_expc,savpc(a6)
	move.w	#0x2700,sr
	move.l	#kstk_area+K_STACK_BYTES,sp
	move.b	#0,k_reenter
	move.w	ql_excv,-(sp)
	jsr	ql_exc			| marks the fault and signals the process
	addq.w	#2,sp
	bra	restart
exfall2:
	move.l	(sp)+,a0
	move.l	(sp)+,d0
	tst.l	ql_defjmp
	beq	exhang
	move.l	ql_exret,-(sp)		| what the ROM's stub would have pushed
	move.l	a6,-(sp)		| ... and the saved a6
	move.l	ql_defjmp,-(sp)
	rts				| into the ROM's default path
exhang:	bra	exhang


| ---------------------------------------------------------------------------
	.data
sizes:	.word	0x526F,0,0,0,0,0,0,0	| patched by the image packer
	.even
mlink:		.long	0,0		| QDOS external interrupt link block (thorerr)
pollink:	.long	0,0		| QDOS poll list link block: next, routine
uttbl:	.space	32		| MT.TRAPV table: exception vectors 3..9 (+31) ...
uttab:	.space	44		| ... then TRAP #5..#15

	.bss
	.even
	.lcomm	kstk_area,K_STACK_BYTES
	.comm	ql_tr,32
	.comm	ql_ring,128
	.comm	ql_ri,2
	.comm	ql_mring,512
	.comm	ql_mhead,2
	.comm	ql_mtail,2
	.comm	ql_mlast,2
	.comm	ql_qimi,2
	.comm	ql_base_clicks,2
	.comm	ql_memtop_clicks,2
	.bss
	.globl ql_sk
ql_sk:	.space 32
	.globl ql_npn
ql_npn:	.space 2
	.globl ql_skpc
ql_skpc: .space 4
	.globl ql_oddpc, ql_oddsp
ql_oddpc: .space 4
ql_oddsp: .space 4
	.globl ql_defjmp, ql_defret0
ql_defjmp: .space 4
ql_defret0: .space 4
ql_exret: .space 4
ql_expc: .space 4
ql_exsr: .space 2
ql_excv: .space 2
ql_exfs: .space 2
