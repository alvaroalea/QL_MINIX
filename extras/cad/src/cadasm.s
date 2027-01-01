; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; =============================================================================
; cadasm.s - what has to be fast. The calls of the system are in cpm.s and qdos.s
;
;   _xf_pt    point of the drawing (doubles) -> pixel (longs)
;   _v_seg    segment: clip it and put it in the polyline for GSX, or test it
; Everything keeps d2-d7/a2-a6.
; =============================================================================


; ---- int xf_pt(double *p, XF *x, long *out): 1 if it is too far away.
; XF: 6 coefficients (x->px, x->py, y->px ...), each one mantissa.l,
; 2076 - exponent.w, sign.w (0, -1); then the constant terms, 32.32 fixed
; point. The sum is done in 32.32, with 32 bit mantissas
_xf_pt:
        movem.l d2-d7/a2-a4,-(sp)
        move.l  40(sp),a0
        move.l  44(sp),a1
        lea     48(a1),a4
        lea     xf_acc,a2
        move.l  (a4)+,(a2)
        move.l  (a4)+,4(a2)
        move.l  (a4)+,8(a2)
        move.l  (a4),12(a2)
        move.w  #2,-(sp)
.coord  move.l  (a0)+,d0
        move.l  (a0)+,d1
        move.l  d0,d6
        swap    d6
        and.w   #$7FF0,d6
        bne.s   .nz
        lea     16(a1),a1               ; 0
        bra     .next
.nz     lsr.w   #4,d6                   ; exponent
        move.l  d0,a3                   ; (sign)
        lsl.l   #8,d0
        lsl.l   #3,d0
        bset    #31,d0
        rol.l   #8,d1
        rol.l   #3,d1
        and.w   #$7FF,d1
        or.w    d1,d0                   ; 32 bit mantissa
        lea     xf_acc,a2
        moveq   #1,d7
.row    move.l  (a1),d1
        beq     .skip
        move.l  d0,d2                   ; d2:d4 = d0 * d1
        swap    d2
        move.l  d1,d3
        swap    d3
        move.w  d2,d4
        mulu    d1,d4
        move.w  d3,d5
        mulu    d0,d5
        mulu    d3,d2
        add.l   d5,d4
        bcc.s   .nc
        add.l   #$10000,d2
.nc     moveq   #0,d5
        swap    d4
        move.w  d4,d5
        clr.w   d4
        add.l   d5,d2
        move.w  4(a1),d3
        sub.w   d6,d3
        ble     .far
        cmp.w   #32,d3
        blo.s   .s32
        cmp.w   #64,d3
        bhs.s   .skip
        move.l  d2,d4
        moveq   #0,d2
        sub.w   #32,d3
.s32    cmp.w   #16,d3
        blo.s   .s16
        move.w  d2,d4
        swap    d4
        clr.w   d2
        swap    d2
        sub.w   #16,d3
.s16    move.l  d2,d5
        lsr.l   d3,d2
        lsr.l   d3,d4
        ror.l   d3,d5
        eor.l   d2,d5
        or.l    d5,d4
        move.l  a3,d5
        swap    d5
        move.w  6(a1),d3
        eor.w   d3,d5
        bmi.s   .neg
        add.l   d4,4(a2)
        move.l  (a2),d5
        addx.l  d2,d5
        move.l  d5,(a2)
        bra.s   .skip
.neg    sub.l   d4,4(a2)
        move.l  (a2),d5
        subx.l  d2,d5
        move.l  d5,(a2)
.skip   addq.l  #8,a1
        addq.l  #8,a2
        dbra    d7,.row
.next   subq.w  #1,(sp)
        bpl     .coord
        addq.l  #2,sp
        move.l  48(sp),a1
        move.l  xf_acc,d0
        move.l  d0,(a1)+
        move.l  xf_acc+8,d1
        move.l  d1,(a1)
        add.l   #$20000000,d0
        cmp.l   #$40000000,d0
        bhs.s   .ovf
        add.l   #$20000000,d1
        cmp.l   #$40000000,d1
        bhs.s   .ovf
        moveq   #0,d0
.x      movem.l (sp)+,d2-d7/a2-a4
        rts
.far    addq.l  #2,sp
.ovf    moveq   #1,d0
        bra.s   .x

; ---- void v_seg(long *a, long *b): a segment, in pixels
_v_seg:
        move.l  4(sp),a0
        move.l  8(sp),a1
        movem.l d2-d7/a2-a4,-(sp)
        movem.l (a0),d0-d1
        movem.l (a1),d2-d3
        lea     _vwin,a2
        move.w  _vmode,d4
        subq.w  #1,d4
        beq     v_hit                   ; 1
        subq.w  #1,d4
        beq     v_win                   ; 2
        subq.w  #1,d4
        beq     v_ext                   ; 3
        bsr     clip
        bmi     .x
        move.w  _vn,d4
        beq.s   .new
        lea     _vbuf,a1
        move.w  d4,d5
        lsl.w   #2,d5
        add.w   d5,a1
        cmp.w   -4(a1),d0
        bne.s   .brk
        cmp.w   -2(a1),d1
        bne.s   .brk
        cmp.w   d0,d2                   ; it goes on from the last point
        bne.s   .add
        cmp.w   d1,d3
        beq.s   .x
.add    cmp.w   #200,d4
        bhs.s   .brk
        move.w  d2,(a1)+
        move.w  d3,(a1)
        addq.w  #1,_vn
        bra.s   .x
.brk    movem.w d0-d3,-(sp)
        jsr     _v_flush
        movem.w (sp)+,d0-d3
.new    lea     _vbuf,a1
        move.w  d0,(a1)+
        move.w  d1,(a1)+
        move.w  d2,(a1)+
        move.w  d3,(a1)
        move.w  #2,_vn
.x      movem.l (sp)+,d2-d7/a2-a4
        rts
v_hit:  bsr     clip
        bmi.s   v_segx
        move.w  #1,_vhit
v_segx: movem.l (sp)+,d2-d7/a2-a4
        rts
v_win:  bsr     outcode
        tst.w   d4
        bne.s   .o
        exg     d0,d2
        exg     d1,d3
        bsr     outcode
        tst.w   d4
        beq.s   v_segx
.o      move.w  #1,_vhit
        bra.s   v_segx
v_ext:  lea     _vext,a2
        bsr.s   .p
        move.l  d2,d0
        move.l  d3,d1
        bsr.s   .p
        bra.s   v_segx
.p      cmp.l   (a2),d0
        bge.s   .a
        move.l  d0,(a2)
.a      cmp.l   4(a2),d1
        bge.s   .b
        move.l  d1,4(a2)
.b      cmp.l   8(a2),d0
        ble.s   .c
        move.l  d0,8(a2)
.c      cmp.l   12(a2),d1
        ble.s   .d
        move.l  d1,12(a2)
.d      rts

; d4 = 1 left 2 right 4 over 8 under the window (a2) of d0,d1
outcode:
        moveq   #0,d4
        cmp.l   (a2),d0
        bge.s   .a
        addq.w  #1,d4
.a      cmp.l   8(a2),d0
        ble.s   .b
        addq.w  #2,d4
.b      cmp.l   4(a2),d1
        bge.s   .c
        addq.w  #4,d4
.c      cmp.l   12(a2),d1
        ble.s   .d
        addq.w  #8,d4
.d      rts

; ---- clip d0,d1 - d2,d3 to the window (a2), by halves. N set: nothing left.
; _vclip = 1 if something was cut. Changes d4-d7/a3-a4
clip:   exg     d0,d2
        exg     d1,d3
        bsr.s   outcode
        move.w  d4,d5
        exg     d0,d2
        exg     d1,d3
        bsr.s   outcode
        move.w  d4,d6
        or.w    d5,d6
        beq     .ok
        move.w  #1,_vclip
        moveq   #0,d7                   ; bit 0: ends exchanged
.again  move.w  d4,d6
        and.w   d5,d6
        bne     .out
        tst.w   d4
        bne.s   .cut
        tst.w   d5
        beq     .done
        exg     d0,d2
        exg     d1,d3
        exg     d4,d5
        not.w   d7
.cut    movem.l d2-d3/d5/d7,-(sp)
        moveq   #3,d5                   ; d0,d1 outside, d2,d3 inside
        and.w   d4,d5
        beq.s   .ver
        move.l  (a2),d7                 ; the edge
        btst    #0,d4
        bne.s   .hl
        move.l  8(a2),d7
.hl     move.l  d2,d6
        sub.l   d0,d6
        addq.l  #1,d6
        cmp.l   #2,d6
        bls.s   .hx                     ; next to each other
        move.l  d0,a3
        move.l  d1,a4
        add.l   d2,d0
        asr.l   #1,d0
        add.l   d3,d1
        asr.l   #1,d1
        btst    #0,d4
        beq.s   .hr
        cmp.l   d7,d0
        blt.s   .hl                     ; still outside
        bra.s   .hin
.hr     cmp.l   d7,d0
        bgt.s   .hl
.hin    move.l  d0,d2
        move.l  d1,d3
        move.l  a3,d0
        move.l  a4,d1
        bra.s   .hl
.hx     move.l  d2,d0
        move.l  d3,d1
        bra.s   .cx
.ver    move.l  4(a2),d7
        btst    #2,d4
        bne.s   .vl
        move.l  12(a2),d7
.vl     move.l  d3,d6
        sub.l   d1,d6
        addq.l  #1,d6
        cmp.l   #2,d6
        bls.s   .hx
        move.l  d0,a3
        move.l  d1,a4
        add.l   d2,d0
        asr.l   #1,d0
        add.l   d3,d1
        asr.l   #1,d1
        btst    #2,d4
        beq.s   .vr
        cmp.l   d7,d1
        blt.s   .vl
        bra.s   .vin
.vr     cmp.l   d7,d1
        bgt.s   .vl
.vin    move.l  d0,d2
        move.l  d1,d3
        move.l  a3,d0
        move.l  a4,d1
        bra.s   .vl
.cx     movem.l (sp)+,d2-d3/d5/d7
        bsr     outcode
        bra     .again
.done   tst.w   d7
        beq.s   .ok
        exg     d0,d2
        exg     d1,d3
.ok     moveq   #0,d4
        rts
.out    moveq   #-1,d4
        rts

; ---- int v_clip(long *p): the segment p[0-3], to vwin. -1 = outside
_v_clip:
        move.l  4(sp),a0
        movem.l d2-d7/a2-a4,-(sp)
        movem.l (a0),d0-d3
        lea     _vwin,a2
        bsr     clip
        bmi.s   .no
        move.l  40(sp),a0
        movem.l d0-d3,(a0)
        moveq   #0,d0
        bra.s   .x
.no     moveq   #-1,d0
.x      movem.l (sp)+,d2-d7/a2-a4
        rts

; ---- int isin(unsigned a): 16384 * sin, 65536 = one turn
_isin:  move.w  4(sp),d0
        move.l  d2,-(sp)
        move.w  d0,d1
        btst    #14,d0
        beq.s   .q
        neg.w   d0
.q      and.w   #$7FFF,d0               ; 0-$4000
        moveq   #63,d2
        and.w   d0,d2
        lsr.w   #6,d0
        add.w   d0,d0
        lea     sintab(pc),a0
        add.w   d0,a0
        move.w  (a0)+,d0
        tst.w   d2
        beq.s   .e
        move.w  (a0),a1
        sub.w   d0,a1
        exg     a1,d2                   ; (difference)
        exg     d0,a1
        mulu    d0,d2
        add.w   #32,d2
        lsr.w   #6,d2
        move.w  a1,d0
        add.w   d2,d0
.e      tst.w   d1
        bpl.s   .x
        neg.w   d0
.x      move.l  (sp)+,d2
        rts
sintab: include "sintab.inc"

; void digs8(char *b, long v): the 8 digits of v, less than 100000000
_digs8: move.l  8(sp),d1
        move.l  4(sp),a0
        addq.l  #8,a0
        divu    #10000,d1               ; high.w = the last 4, low.w = the first 4
        move.l  d1,d0
        swap    d0
        bsr.s   .four
        move.w  d1,d0
.four   moveq   #3,d2
.d      and.l   #$FFFF,d0
        divu    #10,d0
        swap    d0
        add.b   #'0',d0
        move.b  d0,-(a0)
        swap    d0
        dbra    d2,.d
        rts

        .sect .bss
_vwin:
        .space 16
_vext:
        .space 16
_vmode:
        .space 2
_vhit:
        .space 2
_vclip:
        .space 2
_vn:
        .space 2
_vbuf:
        .space 1024
_mx:
        .space 2
_my:
        .space 2
_mbut:
        .space 2
_scrw:
        .space 2
_scrh:
        .space 2
xf_acc:
        .space 16
        .align 2
