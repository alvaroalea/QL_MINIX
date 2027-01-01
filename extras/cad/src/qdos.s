; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; =============================================================================
; qdos.s - the system is QDOS: the calls. With qdos.c. GSX and the mouse are the
; ones of GSX_rext, that has to be resident (gsxq/gsxrext.s, gsxq/qdos.inc)
; =============================================================================
        include "qdos.inc"

; long q_trap(int n, long *r): trap #n (1 to 3), with d0-d3/a0-a3 from r and back to it
_q_trap:
        movem.l d2-d7/a2-a6,-(sp)
        move.w  48(sp),d7
        move.l  50(sp),a4
        movem.l (a4),d0-d3/a0-a3
        cmp.w   #2,d7
        beq.s   .t2
        bhi.s   .t3
        move.l  a4,-(sp)                ; (some of the trap #1 change a lot)
        trap    #1
        move.l  (sp)+,a4
        bra.s   .x
.t2     trap    #2
        bra.s   .x
.t3     trap    #3
.x      movem.l d0-d3/a0-a3,(a4)
        movem.l (sp)+,d2-d7/a2-a6
        rts

; int q_find(void): is there a GSX_rext? See qdos.inc
_q_find:
        movem.l d2-d3/a2-a3,-(sp)
        lea     q_dummy,a0
        clr.l   (a0)
        lea     .rts(pc),a1
        move.l  a1,4(a0)
        moveq   #MT_LPOLL,d0
        trap    #1
        move.l  q_dummy,a3
        lea     q_dummy,a0
        moveq   #MT_RPOLL,d0
        trap    #1
.l      move.l  a3,d0
        beq.s   .x
        cmp.l   #'GSXQ',GX_ID(a3)
        beq.s   .got
        move.l  (a3),a3
        bra.s   .l
.got    move.l  a3,q_gx
        moveq   #1,d0
.x      movem.l (sp)+,d2-d3/a2-a3
.rts    rts

; void gsx_go(long *pblock)
_gsx_go:
        move.l  4(sp),d1
        move.l  q_gx,a0
        move.l  GX_GSX(a0),a0
        jmp     (a0)

; long k_ticks(void)
_k_ticks:
        move.l  q_gx,a0
        move.l  GX_TICKS(a0),d0
        rts

; void q_idle(void)
_q_idle:
        move.l  q_gx,a0
        move.l  GX_IDLE(a0),a0
        jmp     (a0)

; void q_mouse(int *r): dx, dy, buttons that went down
_q_mouse:
        movem.l d2-d3,-(sp)
        move.l  q_gx,a0
        move.l  GX_READ(a0),a0
        jsr     (a0)
        move.l  12(sp),a0
        move.w  d2,(a0)+
        move.w  d3,(a0)+
        move.w  d1,(a0)
        movem.l (sp)+,d2-d3
        rts

        .sect .bss
q_dummy:
        .space 8
q_gx:
        .space 4
        .align 2
