| crtso.s - C run-time start-off for programs started by EXEC.  The stack
| holds argc (a long), argv[], NULL, envp[], NULL, then the strings.
	.globl	environ
	.text
start:	move.l	%sp,%a0
	move.l	(%a0)+,%d0
	move.l	%d0,%d1
	add.l	#1,%d1
	asl.l	#2,%d1
	move.l	%a0,%a1
	add.l	%d1,%a1
	move.l	%a1,environ
	move.l	%a1,-(%sp)
	move.l	%a0,-(%sp)
	move.w	%d0,-(%sp)
	sub.l	%fp,%fp
	jsr	main
	add.l	#10,%sp
	move.w	%d0,-(%sp)
	jsr	exit
1:	bra	1b

	.data
environ:
	.long	0
