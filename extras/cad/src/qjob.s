; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; qjob.s - start of the file: a job of QDOS that moves the addresses of the image
; behind it (tools/qdosprg.py) and starts it. The zeroed variables and the stack
; follow the image: they are the data space of the job
        org     0
start:  bra.s   go
        dc.l    0
        dc.w    $4AFB
        dc.w    3
        dc.b    "CAD",0
go:     move.l  sp,a3
        lea     img(pc),a0
        move.l  a0,a2
        move.l  a0,d4
        sub.l   #IMG_BASE,d4
        lea     reltab(pc),a1
        move.l  (a1)+,d0
        bra.s   .re
.rl     moveq   #0,d1
        move.w  (a1)+,d1
        bne.s   .rp
        add.l   #$FFFE,a0               ; (a long gap)
        bra.s   .re
.rp     add.l   d1,a0
        add.l   d4,(a0)
.re     subq.l  #1,d0
        bpl.s   .rl
        move.l  a2,a0
        add.l   #S_bss_start,a0
        move.l  #(S_prog_end-S_bss_start)/4,d0
.z      clr.l   (a0)+                   ; (what EXEC left is above it)
        subq.l  #1,d0
        bne.s   .z
        jmp     (a2)
        cnop    0,4
reltab: incbin  "reloc.bin"
        cnop    0,4
img:    incbin  "image.bin"
