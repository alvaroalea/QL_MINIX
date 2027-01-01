; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; =============================================================================
; minixrt.s - between the two compilers of the Minix version: the CAD is compiled
; with c68, as in CP/M and QDOS, and minix.c and the library with GCC.
; c68 pushes the operands and the routine removes them; GCC removes them itself,
; and wants d2 kept. tools/build_minix.py writes .Xname and .Yname as _X_name, _Y_name
; =============================================================================
        section .text

; ---- what c68 calls for longs, done by the ones of GCC. (The labels are not in a macro: mgrcc looks for them)
.Xlmul:
        lea     ___mulsi3,a0
        bra     long2
.Xulmul:
        lea     ___mulsi3,a0
        bra     long2
.Xldiv:
        lea     ___divsi3,a0
        bra     long2
.Xuldiv:
        lea     ___udivsi3,a0
        bra     long2
.Xlrem:
        lea     ___modsi3,a0
        bra     long2
.Xulrem:
        lea     ___umodsi3,a0
        bra     long2
long2:  move.l  8(sp),-(sp)
        move.l  8(sp),-(sp)
        jsr     (a0)
        addq.l  #8,sp
        move.l  (sp)+,a0
        addq.l  #8,sp
        jmp     (a0)

; *address = *address / value
.Xasldiv:
        lea     ___divsi3,a0
        bra.s   asl2
.Xasuldiv:
        lea     ___udivsi3,a0
asl2:   move.l  8(sp),-(sp)
        move.l  8(sp),a1
        move.l  (a1),-(sp)
        jsr     (a0)
        addq.l  #8,sp
        move.l  (sp)+,a0
        move.l  (sp)+,a1
        addq.l  #4,sp
        move.l  d0,(a1)
        jmp     (a0)

; ---- what GCC calls for doubles (the library: sin, atan...), done by cadfp.s
df2     macro
        move.l  d2,-(sp)
        move.l  20(sp),-(sp)
        move.l  20(sp),-(sp)
        move.l  20(sp),-(sp)
        move.l  20(sp),-(sp)
        jsr     .Y\1
        move.l  (sp)+,d2
        rts
        endm

___adddf3:
        df2     dfadd
___subdf3:
        df2     dfsub
___muldf3:
        df2     dfmul
___divdf3:
        df2     dfdiv

___eqdf2:
___nedf2:
___ltdf2:
___ledf2:
___gtdf2:
___gedf2:
        move.l  d2,-(sp)
        pea     16(sp)
        pea     12(sp)
        jsr     .Xdfcmp
        move.l  (sp)+,d2
        rts

___floatsidf:
        move.l  d2,-(sp)
        move.l  8(sp),-(sp)
        jsr     .Ydfltodf
        move.l  (sp)+,d2
        rts

___fixdfsi:
        move.l  d2,-(sp)
        move.l  12(sp),-(sp)
        move.l  12(sp),-(sp)
        jsr     .Ydftol
        move.l  (sp)+,d2
        rts
