; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; =============================================================================
; ice.s - mICE, from src/qplat.s of QL_GEM: a bus mouse without interrupts. Bits
; 0-2 buttons (1 = pressed), 4 and 7 phases of x, 5 and 6 of y (Gray code).
; Sampled every 20 ms it would jump several positions, so when a phase moves it
; is sampled in a burst until it is quiet for ice_q samples (5 ms), or ice_m in all.
; A jump of 2 positions, or the first one after a pause, goes the way it was going
; =============================================================================
; -> d0 = buttons, d2, d3 = movement. Uses d1, d4-d7/a1-a2
ice_read:
        moveq   #0,d2
        moveq   #0,d3
        moveq   #0,d4                   ; quiet samples
        move.w  ice_m,d6                ; samples left
        moveq   #0,d7                   ; bit 8: it has moved
        move.b  ice_x+5,d7              ; not 0: it was moving before
        lea     ICE_PORT,a1
        lea     ice_x,a2
.lp     move.b  (a1),d0
        move.b  d0,d1
        and.b   #$F0,d1
        cmp.b   4(a2),d1
        bne.s   .ch
        btst    #8,d7
        beq.s   .done                   ; still
        addq.w  #1,d4
        cmp.w   ice_q,d4
        bhs.s   .done
        subq.w  #1,d6
        bne.s   .lp
        bra.s   .done
.ch     move.b  d1,4(a2)
        bset    #8,d7
        moveq   #0,d4
        bsr.s   ice_phx
        bsr.s   ice_ax
        add.w   d1,d2
        bsr.s   ice_phy
        addq.l  #1,a2
        bsr.s   ice_ax
        subq.l  #1,a2
        add.w   d1,d3
        st      d7                      ; the next ones are consecutive
        subq.w  #1,d6
        bne.s   .lp
.done   btst    #8,d7
        sne     5(a2)
        and.w   #3,d0
        rts

; d0 = port -> d1 = phase 0-3 of x / of y
ice_phx:
        moveq   #0,d1
        move.b  d0,d1
        lsr.b   #4,d1
        and.b   #1,d1
        move.b  d0,d5
        lsr.b   #6,d5
        and.b   #2,d5
        or.b    d5,d1
        bra.s   ice_gr
ice_phy:
        moveq   #0,d1
        move.b  d0,d1
        lsr.b   #5,d1
        and.b   #3,d1
ice_gr: move.b  d1,d5
        lsr.b   #1,d5
        eor.b   d5,d1
        rts

; d1 = new phase, a2 -> the old one (its direction at +2) -> d1.w = steps
ice_ax: moveq   #0,d5
        move.b  (a2),d5
        move.b  d1,(a2)
        sub.b   d5,d1
        and.w   #3,d1
        beq.s   .z
        tst.b   d7
        bne.s   .c
        tst.b   2(a2)                   ; after a pause
        bpl.s   .z
        subq.w  #4,d1
.z      rts
.c      cmp.b   #1,d1
        bne.s   .n1
        move.b  #1,2(a2)
        rts
.n1     cmp.b   #3,d1
        bne.s   .two
        move.b  #-1,2(a2)
        moveq   #-1,d1
        rts
.two    tst.b   2(a2)
        bpl.s   .z
        moveq   #-2,d1
        rts

; the phases now, and the length of a burst from the samples in a tick
ice_setup:
        movem.l d2-d5/a1-a2,-(sp)
        lea     ice_x,a2
        lea     ICE_PORT,a1
        move.b  (a1),d0
        bsr     ice_phx
        move.b  d1,(a2)
        bsr     ice_phy
        move.b  d1,1(a2)
        move.w  #$0101,2(a2)
        and.b   #$F0,d0
        move.b  d0,4(a2)
        clr.b   5(a2)
        move.l  ticks,d2
.w      cmp.l   ticks,d2
        beq.s   .w
        move.l  ticks,d2
        moveq   #0,d3
.c      move.b  (a1),d0                 ; as the loop of ice_read, but twice as fast
        and.b   #$F0,d0
        cmp.b   4(a2),d0
        addq.l  #1,d3
        cmp.l   ticks,d2
        beq.s   .c
        lsr.l   #3,d3
        cmp.l   #12,d3
        bhs.s   .lo
        moveq   #12,d3
.lo     cmp.l   #4000,d3
        bls.s   .hi
        move.w  #4000,d3
.hi     move.w  d3,ice_q
        lsl.w   #4,d3
        move.w  d3,ice_m
        movem.l (sp)+,d2-d5/a1-a2
        rts
