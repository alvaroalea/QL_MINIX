| head.s - start-off for the boot components mm, fs and init (see
| src/lib/atari/head.s).  Must be the first object in the link: the table
| data_org at the very start of the data segment is patched by mkimage.py.
	.globl	begtext
	.globl	begdata
	.globl	begbss
	.globl	data_org
	.text
begtext:
	move.l	stackpt,%sp
	sub.l	%fp,%fp
	jsr	main
1:	bra	1b

	.data
begdata:
data_org:
	.word	0xDADA,0,0,0,0,0,0,0
	.bss
begbss:
