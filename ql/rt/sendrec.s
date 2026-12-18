| send(), receive(), sendrec() for processes: TRAP #5 into the Minix kernel.
	.globl	send
	.globl	receive
	.globl	sendrec
	.text
send:	move.w	#1,%d0
	bra	1f
receive:
	move.w	#2,%d0
	bra	1f
sendrec:
	move.w	#3,%d0
1:	move.w	4(%sp),%d1
	move.l	6(%sp),%a0
	trap	#5
	rts
