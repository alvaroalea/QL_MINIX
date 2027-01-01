; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; =============================================================================
; cadfp.s - floating point of CAD.68K: IEEE doubles in 68000 assembly
;
; The same routines (names, arguments, results) that the C compiler c68 calls
; and that libgem has in C (fp.c, from QL_MINIX), some ten times faster. Linked
; instead of them because the program defines these names first.
;
; c68 pushes the operands, the first one last, and the routine removes them.
; Result in d0/d1 (double) or d0 (long). d0-d2/a0-a1 are free. The comparison
; gets addresses and leaves the condition codes.
; Round to nearest; numbers under 2^-1022 are 0; infinity is only kept as such.
; =============================================================================

; ---- a + b, a - b
.Ydfsub:
        eor.b   #$80,12(sp)
.Ydfadd:
        movem.l d3-d7/a2,-(sp)
        movem.l 28(sp),d0-d3
        bsr     fpadd
        movem.l (sp)+,d3-d7/a2
        move.l  (sp)+,a0
        lea     16(sp),sp
        jmp     (a0)

; ---- d0/d1 + d2/d3 -> d0/d1. Changes d2-d7/a2
fpadd:  move.l  #$7FFFFFFF,d5
        move.l  d0,d6
        and.l   d5,d6
        and.l   d2,d5
        cmp.l   d5,d6                   ; the biggest in d0/d1
        bhi.s   .big
        blo.s   .swap
        cmp.l   d3,d1
        bhs.s   .big
.swap   exg     d0,d2
        exg     d1,d3
        exg     d5,d6
.big    swap    d5                      ; exponents
        lsr.w   #4,d5                   ; (bits 20-30 of the high word)
        beq     .ret                    ; + 0
        swap    d6
        lsr.w   #4,d6
        cmp.w   #$7FF,d6
        beq     .ret
        move.w  d6,d4
        sub.w   d5,d4                   ; how much to shift the smallest
        cmp.w   #55,d4
        bhi     .ret
        move.w  d6,a2                   ; exponent of the result
        move.l  d0,d7
        eor.l   d2,d7                   ; bit 31: subtract
        move.l  d0,d5
        and.l   #$80000000,d5           ; sign of the result
        move.l  #$FFFFF,d6
        and.l   d6,d0
        and.l   d6,d2
        addq.l  #1,d6
        or.l    d6,d0
        or.l    d6,d2
        add.l   d1,d1                   ; three more bits
        addx.l  d0,d0
        add.l   d1,d1
        addx.l  d0,d0
        add.l   d1,d1
        addx.l  d0,d0
        add.l   d3,d3
        addx.l  d2,d2
        add.l   d3,d3
        addx.l  d2,d2
        add.l   d3,d3
        addx.l  d2,d2
        tst.w   d4
        beq.s   .al
        bsr     fpshr
.al     tst.l   d7
        bmi.s   .sub
        add.l   d3,d1
        addx.l  d2,d0
        btst    #24,d0
        beq.s   .round
        lsr.l   #1,d0
        roxr.l  #1,d1
        bcc.s   .nst
        or.w    #1,d1
.nst    addq.w  #1,a2
        bra.s   .round
.sub    sub.l   d3,d1
        subx.l  d2,d0
        bne.s   .nz
        tst.l   d1
        bne.s   .nz
.ret    rts                             ; 0; or b too small to matter
.nz     cmp.l   #$80,d0                 ; normalize
        bhs.s   .nb
        swap    d0
        swap    d1
        move.w  d1,d0
        clr.w   d1
        lea     -16(a2),a2
        bra.s   .nz
.nl     add.l   d1,d1
        addx.l  d0,d0
        subq.w  #1,a2
.nb     btst    #23,d0
        beq.s   .nl
.round  moveq   #15,d2                  ; nearest, even
        and.w   d1,d2
        cmp.w   #4,d2
        beq.s   .cut                    ; half and even: down
        addq.l  #4,d1
        bcc.s   .cut
        addq.l  #1,d0
.cut    lsr.l   #1,d0
        roxr.l  #1,d1
        lsr.l   #1,d0
        roxr.l  #1,d1
        lsr.l   #1,d0
        roxr.l  #1,d1
        move.w  a2,d2
; d0/d1 = 53 bits (bit 20 of d0 set, or the carry of the rounding), d2.w =
; exponent, d5 = sign -> the double
fppack: subq.w  #1,d2
        bmi.s   .under
        cmp.w   #$7FE,d2
        bhs.s   .over
        lsl.w   #4,d2
        swap    d2
        clr.w   d2
        add.l   d2,d0
        or.l    d5,d0
        rts
.under  moveq   #0,d0
        moveq   #0,d1
        rts
.over   move.l  #$7FF00000,d0
        or.l    d5,d0
        moveq   #0,d1
        rts

; d2/d3 >> d4 (1-55), bit 0 = any of the bits lost. Changes d4, d6
fpshr:  moveq   #0,d6
        cmp.w   #32,d4
        blo.s   .l32
        move.l  d3,d6
        move.l  d2,d3
        moveq   #0,d2
        sub.w   #32,d4
.l32    cmp.w   #16,d4
        blo.s   .l16
        tst.w   d3
        beq.s   .z
        or.w    #1,d6
.z      move.w  d2,d3
        swap    d3
        clr.w   d2
        swap    d2
        sub.w   #16,d4
.l16    tst.w   d4
        beq.s   .st
        move.l  d5,-(sp)
        moveq   #1,d5                   ; the bits that will be lost
        lsl.l   d4,d5
        subq.l  #1,d5
        and.l   d3,d5
        or.l    d5,d6
        move.l  d2,d5
        lsr.l   d4,d2
        lsr.l   d4,d3
        ror.l   d4,d5
        eor.l   d2,d5                   ; only the bits that went out
        or.l    d5,d3
        move.l  (sp)+,d5
.st     tst.l   d6
        beq.s   .x
        or.w    #1,d3
.x      rts

; ---- a * b
.Ydfmul:
        movem.l d3-d7/a2,-(sp)
        movem.l 28(sp),d0-d3
        bsr     fpmul
        movem.l (sp)+,d3-d7/a2
        move.l  (sp)+,a0
        lea     16(sp),sp
        jmp     (a0)

; ---- d0/d1 * d2/d3 -> d0/d1. Changes d2-d7/a2
fpmul:  move.l  d0,d4
        swap    d4
        and.w   #$7FF0,d4
        beq     fpzero
        move.l  d2,d5
        swap    d5
        and.w   #$7FF0,d5
        beq     fpzero
        lsr.w   #4,d4
        lsr.w   #4,d5
        add.w   d5,d4
        sub.w   #1022,d4
        move.w  d4,a2                   ; exponent, if bit 127 comes out set
        move.l  d0,d5
        eor.l   d2,d5
        move.l  d5,-(sp)                ; sign
        bsr     fpnorm                  ; the 53 bits, to the left
        exg     d0,d2
        exg     d1,d3
        bsr     fpnorm
        movem.l d0-d3,-(sp)             ; B3 B2 B1 B0 A3 A2 A1 A0
        moveq   #0,d0                   ; the 64 high bits
        moveq   #0,d1
        moveq   #0,d6
        tst.l   4(sp)                   ; (short numbers: many zeros)
        bne.s   .long
        tst.l   12(sp)
        beq.s   .short
.long   move.w  0(sp),d2                ; words 3+0 2+1 1+2 0+3: high half
        mulu    14(sp),d2
        clr.w   d2
        swap    d2
        add.l   d2,d1
        move.w  2(sp),d2
        mulu    12(sp),d2
        clr.w   d2
        swap    d2
        add.l   d2,d1
        move.w  4(sp),d2
        mulu    10(sp),d2
        clr.w   d2
        swap    d2
        add.l   d2,d1
        move.w  6(sp),d2
        mulu    8(sp),d2
        clr.w   d2
        swap    d2
        add.l   d2,d1
        move.w  0(sp),d2                ; 3+1 1+3
        mulu    12(sp),d2
        add.l   d2,d1
        addx.l  d6,d0
        move.w  4(sp),d2
        mulu    8(sp),d2
        add.l   d2,d1
        addx.l  d6,d0
.short  move.w  2(sp),d2                ; 2+2
        mulu    10(sp),d2
        add.l   d2,d1
        addx.l  d6,d0
        move.w  0(sp),d2                ; 3+2 2+3
        mulu    10(sp),d2
        moveq   #0,d3
        swap    d2
        move.w  d2,d3
        clr.w   d2
        add.l   d2,d1
        addx.l  d3,d0
        move.w  2(sp),d2
        mulu    8(sp),d2
        moveq   #0,d3
        swap    d2
        move.w  d2,d3
        clr.w   d2
        add.l   d2,d1
        addx.l  d3,d0
        move.w  0(sp),d2                ; 3+3
        mulu    8(sp),d2
        add.l   d2,d0
        bmi.s   .n
        add.l   d1,d1
        addx.l  d0,d0
        subq.w  #1,a2
.n      lea     16(sp),sp
        move.l  (sp)+,d5
fpfin:  and.l   #$80000000,d5           ; 64 bits in d0/d1, bit 31 of d0 set
        add.l   #$400,d1                ; round
        bcc.s   .nc
        addq.l  #1,d0
        bcc.s   .nc
        roxr.l  #1,d0
        roxr.l  #1,d1
        addq.w  #1,a2
.nc     move.w  d1,d2
        and.w   #$7FF,d2
        bne.s   .odd
        and.w   #$F7FF,d1               ; half: to the even one
.odd    lsr.l   #8,d1                   ; >> 11
        lsr.l   #3,d1
        ror.l   #8,d0
        ror.l   #3,d0
        move.l  d0,d3
        and.l   #$1FFFFF,d0
        eor.l   d0,d3
        or.l    d3,d1
        move.w  a2,d2
        bra     fppack
fpzero: moveq   #0,d0
        moveq   #0,d1
        rts

; d0/d1 double -> its 53 bits from bit 31 of d0. Changes d6
fpnorm: lsl.l   #8,d0
        lsl.l   #3,d0
        or.l    #$80000000,d0
        rol.l   #8,d1
        rol.l   #3,d1
        move.w  d1,d6
        and.l   #$7FF,d6
        or.l    d6,d0
        and.w   #$F800,d1
        rts

; ---- a / b
.Ydfdiv:
        movem.l d3-d7/a2,-(sp)
        movem.l 28(sp),d0-d3
        bsr     fpdiv
        movem.l (sp)+,d3-d7/a2
        move.l  (sp)+,a0
        lea     16(sp),sp
        jmp     (a0)

; ---- d0/d1 / d2/d3 -> d0/d1. Changes d2-d7/a2. x / 0 = 0 (it is a CAD: the
; callers test it when it matters)
fpdiv:  move.l  d0,d4
        swap    d4
        and.w   #$7FF0,d4
        beq.s   fpzero
        move.l  d2,d5
        swap    d5
        and.w   #$7FF0,d5
        beq.s   fpzero
        lsr.w   #4,d4
        lsr.w   #4,d5
        sub.w   d5,d4
        add.w   #1023,d4
        move.w  d4,a2
        move.l  d0,d5
        eor.l   d2,d5
        move.l  d5,-(sp)                ; sign
        move.l  #$FFFFF,d6
        and.l   d6,d0
        and.l   d6,d2
        addq.l  #1,d6
        or.l    d6,d0
        or.l    d6,d2
        cmp.l   d2,d0                   ; a < b: double it
        bhi.s   .ge
        blo.s   .lt
        cmp.l   d3,d1
        bhs.s   .ge
.lt     add.l   d1,d1
        addx.l  d0,d0
        subq.w  #1,a2
.ge     moveq   #0,d4
        moveq   #31,d6
        bsr.s   .bits
        move.l  d4,d7
        moveq   #0,d4
        moveq   #22,d6                  ; 32 + 23 = 55 bits
        bsr.s   .bits
        move.l  d0,d2                   ; the rest: sticky
        or.l    d1,d2
        beq.s   .ex
        or.w    #1,d4
.ex     move.l  d7,d0                   ; to the left
        lsl.l   #8,d4
        lsl.l   #1,d4
        move.l  d4,d1
        move.l  (sp)+,d5
        bra     fpfin
.bits   add.l   d4,d4
        sub.l   d3,d1
        subx.l  d2,d0
        bcs.s   .neg
        addq.l  #1,d4
        add.l   d1,d1
        addx.l  d0,d0
        dbra    d6,.bits
        rts
.neg    add.l   d3,d1
        addx.l  d2,d0
        add.l   d1,d1
        addx.l  d0,d0
        dbra    d6,.bits
        rts

.Ydfneg:
        move.l  (sp)+,a0
        movem.l (sp)+,d0-d1
        tst.l   d0
        beq.s   .z
        bchg    #31,d0
.z      jmp     (a0)

; ---- compare: 4(sp) and 8(sp) are the addresses; as first - second
.Xdfcmp:
        move.l  (sp)+,d2
        move.l  (sp)+,a0
        move.l  (sp)+,a1
        move.l  d2,-(sp)
        move.l  (a0),d0
        move.l  (a1),d1
        move.l  d0,d2
        or.l    d1,d2
        bmi.s   .neg
        cmp.l   d1,d0
        bne.s   .hi
        move.l  4(a0),d0
        cmp.l   4(a1),d0
        beq.s   .eq
        bhi.s   .gt
.lt     moveq   #-1,d0
        rts
.hi     bgt.s   .gt
        bra.s   .lt
.gt     moveq   #1,d0
        rts
.eq     moveq   #0,d0
        rts
.neg    move.l  d0,d2                   ; one or both negative
        eor.l   d1,d2
        bmi.s   .dif
        cmp.l   d1,d0                   ; both: the other way
        blo.s   .gt
        bhi.s   .lt
        move.l  4(a0),d0
        cmp.l   4(a1),d0
        beq.s   .eq
        bhi.s   .lt
        bra.s   .gt
.dif    move.l  d0,d2                   ; 0 and -0 are the same
        or.l    d1,d2
        add.l   d2,d2
        or.l    4(a0),d2
        or.l    4(a1),d2
        beq.s   .eq
        tst.l   d0
        bmi.s   .lt
        bra.s   .gt

; ---- long -> double
.Ydfltodf:
        move.l  (sp)+,a0
        move.l  (sp)+,d0
fpl2d:  move.l  d0,d2
        beq.s   .z
        bpl.s   .p
        neg.l   d0
.p      move.w  #1023+31,d1
        swap    d0
        tst.w   d0
        bne.s   .h
        sub.w   #16,d1                  ; (the low word is already up)
        bra.s   .l
.h      swap    d0
.l      tst.l   d0
        bmi.s   .n
.l1     subq.w  #1,d1
        add.l   d0,d0
        bpl.s   .l1
.n      move.w  d1,a1                   ; bit 31 set, a1 = exponent
        add.l   d0,d0                   ; out with it
        move.l  d0,d1
        lsl.l   #8,d1                   ; low 12 bits of the 32
        lsl.l   #8,d1
        lsl.l   #4,d1
        lsr.l   #8,d0
        lsr.l   #4,d0
        swap    d0
        exg     d0,a1
        lsl.w   #4,d0
        exg     d0,a1
        add.w   a1,d0
        swap    d0
        tst.l   d2
        bpl.s   .x
        bset    #31,d0
.x      jmp     (a0)
.z      moveq   #0,d1
        jmp     (a0)
.Ydfutodf:
        move.l  (sp)+,a0
        move.l  (sp)+,d0
        moveq   #0,d2
        tst.l   d0
        beq.s   .z
        move.w  #1023+31,d1
        tst.l   d0
        bmi.s   .n
.l1     subq.w  #1,d1
        add.l   d0,d0
        bpl.s   .l1
.n      add.l   d0,d0
        move.w  d1,d2
        move.l  d0,d1
        lsl.l   #8,d1
        lsl.l   #8,d1
        lsl.l   #4,d1
        lsr.l   #8,d0
        lsr.l   #4,d0
        lsl.w   #4,d2
        swap    d2
        clr.w   d2
        or.l    d2,d0
        jmp     (a0)
.z      moveq   #0,d1
        jmp     (a0)

; ---- double -> long, towards zero
.Ydftoul:
        move.l  4(sp),d0
        cmp.l   #$41E00000,d0           ; 2^31 or more?
        blt.s   .Ydftol
        cmp.l   #$41F00000,d0
        bge.s   .max
        move.l  (sp)+,a0
        movem.l (sp)+,d0-d1
        lsl.l   #8,d0
        lsl.l   #3,d0
        bset    #31,d0
        rol.l   #8,d1
        rol.l   #3,d1
        and.w   #$7FF,d1
        or.w    d1,d0
        jmp     (a0)
.max    move.l  (sp)+,a0
        addq.l  #8,sp
        moveq   #-1,d0
        jmp     (a0)
.Ydftol:
        move.l  (sp)+,a0
        movem.l (sp)+,d0-d1
fpd2l:  move.l  d0,d2
        swap    d2
        and.w   #$7FF0,d2
        lsr.w   #4,d2
        sub.w   #1023,d2
        blt.s   .zero
        cmp.w   #31,d2
        bge.s   .big
        exg     d0,a1
        move.l  a1,d0
        lsl.l   #8,d0
        lsl.l   #3,d0
        bset    #31,d0
        rol.l   #8,d1
        rol.l   #3,d1
        and.w   #$7FF,d1
        or.w    d1,d0
        neg.w   d2
        add.w   #31,d2
        lsr.l   d2,d0
        move.l  a1,d1
        bpl.s   .x
        neg.l   d0
.x      jmp     (a0)
.zero   moveq   #0,d0
        jmp     (a0)
.big    move.l  d0,d1
        move.l  #$7FFFFFFF,d0
        tst.l   d1
        bpl.s   .x
        not.l   d0
        jmp     (a0)

; ---- float <-> double
.Ysftodf:
        move.l  (sp)+,a0
        move.l  (sp)+,d0
        move.l  d0,d2
        and.l   #$7F800000,d2
        beq.s   .z
        move.l  d0,d1
        lsl.l   #8,d1
        lsl.l   #8,d1
        lsl.l   #8,d1
        lsl.l   #5,d1
        asr.l   #3,d0                   ; sign, sign x 3, exponent...
        and.l   #$8FFFFFFF,d0
        add.l   #(1023-127)<<20,d0
        jmp     (a0)
.z      moveq   #0,d0
        moveq   #0,d1
        jmp     (a0)
.Ydftosf:
        move.l  (sp)+,a0
        movem.l (sp)+,d0-d1
        move.l  d0,a1
        and.l   #$7FFFFFFF,d0
        sub.l   #(1023-127)<<20,d0
        cmp.l   #$00100000,d0
        blt.s   .z
        cmp.l   #$0FF00000,d0
        bge.s   .inf
        lsl.l   #3,d0
        rol.l   #3,d1
        move.l  d1,d2
        and.l   #7,d2
        or.l    d2,d0
        eor.l   d2,d1
        tst.l   d1
        bpl.s   .s
        addq.l  #1,d0
.s      move.l  a1,d1
        bpl.s   .x
        bset    #31,d0
.x      jmp     (a0)
.z      moveq   #0,d0
        jmp     (a0)
.inf    move.l  #$7F7FFFFF,d0
        bra.s   .s

; ---- *p op= v; the result too
.Yasdfsub:
        eor.b   #$80,8(sp)
.Yasdfadd:
        lea     fpadd(pc),a1
        bra.s   fpas
.Yasdfmul:
        lea     fpmul(pc),a1
        bra.s   fpas
.Yasdfdiv:
        lea     fpdiv(pc),a1
fpas:   movem.l d3-d7/a2,-(sp)
        move.l  28(sp),a0
        movem.l (a0),d0-d1
        movem.l 32(sp),d2-d3
        move.l  a0,-(sp)
        jsr     (a1)
        move.l  (sp)+,a0
        movem.l d0-d1,(a0)
        movem.l (sp)+,d3-d7/a2
        move.l  (sp)+,a0
        lea     12(sp),sp
        jmp     (a0)
