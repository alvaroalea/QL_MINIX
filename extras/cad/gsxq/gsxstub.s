; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; gsxstub.s - start of GSX_rext: moves the addresses of the image that follows
; (tools/qdosprg.py) and starts it. For LRESPR, or RESPR + LBYTES + CALL
        org     0
start:  movem.l d1-d7/a0-a6,-(sp)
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
        jsr     (a2)
        movem.l (sp)+,d1-d7/a0-a6
        rts                             ; d0 = 0 or an error of QDOS
        cnop    0,4
reltab: incbin  "reloc.bin"
        cnop    0,4
img:    incbin  "image.bin"
