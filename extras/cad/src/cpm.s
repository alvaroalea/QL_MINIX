; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; =============================================================================
; cpm.s - the system is CP/M-68K, with the BIOS of QL_CPM68K. With cpm.c
;
;   _gsx_go   call of GSX
;   _k_...    keyboard (BIOS 42)
;   _m_...    driver of the mouse (MOUSE.SYS, the ones of GEM: gem/src/mouse)
; Everything keeps d2-d7/a2-a6.
; =============================================================================
        include "cpmdefs.inc"

; void gsx_go(long *pblock)
_gsx_go:
        move.l  4(sp),d1
        movem.l d2-d7/a2-a6,-(sp)
        moveq   #115,d0
        trap    #2
        movem.l (sp)+,d2-d7/a2-a6
        rts

; int k_get(void): scan << 8 | character, 0 if there is no key
_k_get: moveq   #GK_GET,d1
        bra.s   k_fn
; int k_shift(void): 2 SHIFT, 4 CTRL, 8 ALT
_k_shift:
        moveq   #GK_SHIFT,d1
        bra.s   k_fn
; long k_ticks(void): 50 Hz
_k_ticks:
        moveq   #GK_TICKS,d1
        bra.s   k_fn
; void con_puts(char *s): the console of CP/M, s ends with $
_con_puts:
        movem.l d2-d7/a2-a6,-(sp)
        move.l  48(sp),d1
        moveq   #9,d0
        trap    #2
        movem.l (sp)+,d2-d7/a2-a6
        rts
; void k_idle(void): wait for the next interrupt
_k_idle:
        moveq   #GK_IDLE,d1
        bra.s   k_fn
_k_bell:
        moveq   #GK_BELL,d1
        bra.s   k_fn
; int lst_ok(void): not 0 = LST: takes a character. void lst_out(int c)
_lst_ok:
        moveq   #15,d0
        bra.s   k_bios
_lst_out:
        move.w  4(sp),d1
        moveq   #5,d0
        bra.s   k_bios
k_fn:   moveq   #B_GEMKEY,d0
k_bios: movem.l d2-d7/a2-a6,-(sp)
        bsr     cl_bios
        movem.l (sp)+,d2-d7/a2-a6
        rts
; void k_mode(int on): cursor and function keys as scan codes
_k_mode:
        move.l  d2,-(sp)
        move.w  8(sp),d2
        moveq   #GK_MODE,d1
        bsr.s   k_fn
        move.l  (sp)+,d2
        rts
; void con_reset(void): the text screen of the BIOS, clear
_con_reset:
        move.l  d2,-(sp)
        moveq   #1,d1
        moveq   #0,d2
        moveq   #B_CFGSET,d0
        bsr.s   k_bios
        move.l  (sp)+,d2
        rts

; int m_ok(void): 0 the BIOS has no hooks, 1 good, 2 GEM is running
_m_ok:  moveq   #0,d1
        moveq   #B_GEMHOOK,d0
        bsr.s   k_bios
        cmp.l   #-1,d0
        beq.s   .no
        cmp.l   #$400,d0
        blo.s   .no
        move.l  d0,m_hook
        move.l  d0,a0
        tst.l   (a0)
        bne.s   .gem
        moveq   #1,d0
        rts
.gem    moveq   #2,d0
        rts
.no     moveq   #0,d0
        rts

; void m_guard(void): a program that ends without m_end (disk error, Abort)
; comes here first
_m_guard:
        movem.l d2-d7/a2-a6,-(sp)
        move.l  m_hook,a0
        lea     .set(pc),a1
        bsr     m_super                 ; (this sets m_ssp too)
        movem.l (sp)+,d2-d7/a2-a6
        rts
.set    move.l  #m_wboot,GH_WBOOT(a0)
        rts
m_wboot:                                ; supervisor, from the BIOS
        move.l  m_hook,a0
        move.l  GH_CATCH(a0),d0         ; a file was being used: that call
        beq.s   .end                    ; ends with an error (cpmlib.s)
        clr.l   GH_CATCH(a0)
        move.l  d0,a0
        move.l  4(a0),a1
        move.l  a1,usp
        move.l  (a0),a1
        move.l  m_ssp,sp
        and.w   #$DFFF,sr
        jmp     (a1)
.end    bsr     m_unhook
        moveq   #GK_MODE,d1
        moveq   #0,d2
        moveq   #B_GEMKEY,d0
        trap    #3
        moveq   #1,d1
        moveq   #B_CFGSET,d0
        trap    #3
        moveq   #0,d0
        trap    #2

; int m_load(char *fcb): loads the driver of the mouse at the top of the TPA,
; and starts it. _memtop = the end of the free memory, with or without it
_m_load:
        movem.l d2-d7/a2-a6,-(sp)
        move.l  48(sp),a3
        clr.w   m_tpa                   ; what TPA there is
        move.l  #m_tpa,d1
        moveq   #63,d0
        trap    #2
        move.l  m_tpa+6,_memtop
        tst.b   (a3)
        bmi     .err                    ; (only the end of the memory)
        move.l  a3,d1
        moveq   #15,d0                  ; open
        trap    #2
        cmp.b   #$FF,d0
        beq     .err
        lea     m_lpb,a0
        move.l  a3,(a0)
        move.l  sp,d0                   ; free: from the end of this program
        move.l  #prog_end,4(a0)
        move.l  m_tpa+6,8(a0)
        clr.l   12(a0)
        clr.l   16(a0)
        move.w  #1,20(a0)               ; at the top
        move.l  a0,d1
        moveq   #59,d0
        trap    #2
        tst.w   d0
        bne     .err
        move.l  m_lpb+12,a3             ; the lowest of basepage and code
        move.l  a3,d0
        cmp.l   8(a3),d0
        bls.s   .low
        move.l  8(a3),d0
.low    and.l   #-4,d0
        move.l  d0,_memtop
        move.l  m_hook,a0
        move.l  #h_move,GH_MOVE(a0)
        move.l  #h_but,GH_BUT(a0)
        move.l  #h_tick,GH_TICK(a0)
        move.l  8(a3),a1
        bsr     m_super                 ; jsr (a1) in supervisor mode
        moveq   #1,d0
        bra.s   .x
.err    moveq   #0,d0
.x      movem.l (sp)+,d2-d7/a2-a6
        rts

; calls a1 in supervisor mode with a0 = hook block, and back to user mode
m_super:
        movem.l a0-a1,-(sp)
        move.l  sp,m_usp
        moveq   #62,d0
        trap    #2
        move.l  sp,m_ssp
        move.l  m_usp,a2
        movem.l (a2),a0-a1
        jsr     (a1)
        move.l  m_ssp,sp
        move.l  m_usp,a0
        move.l  a0,usp
        and.w   #$DFFF,sr
        addq.l  #8,sp
        rts

; void m_end(void): the mouse is no longer ours
_m_end: movem.l d2-d7/a2-a6,-(sp)
        move.l  m_hook,a0
        lea     m_unhook(pc),a1
        bsr.s   m_super
        movem.l (sp)+,d2-d7/a2-a6
        rts
m_unhook:                               ; supervisor
        move.l  m_hook,a0
        move.l  GH_END(a0),d0
        beq.s   .n
        move.l  d0,a1
        jsr     (a1)
.n      move.w  sr,-(sp)
        or.w    #$0700,sr
        move.l  m_hook,a0
        moveq   #GH_SIZE/2-1,d0
.z      clr.w   (a0)+
        dbra    d0,.z
        move.w  (sp)+,sr
        rts

; ---- the hooks: from the interrupt
h_move: add.w   _mx,d2
        bpl.s   .a
        moveq   #0,d2
.a      cmp.w   _scrw,d2
        blt.s   .b
        move.w  _scrw,d2
        subq.w  #1,d2
.b      move.w  d2,_mx
        add.w   _my,d3
        bpl.s   .c
        moveq   #0,d3
.c      cmp.w   _scrh,d3
        blt.s   .d
        move.w  _scrh,d3
        subq.w  #1,d3
.d      move.w  d3,_my
        rts
h_but:  move.w  m_butold,d1             ; only when they go down
        move.w  d0,m_butold
        not.w   d1
        and.w   d0,d1
        or.w    d1,_mbut
h_tick: rts

        .sect .bss
_memtop:
        .space 4
m_hook:
        .space 4
m_usp:
        .space 4
m_ssp:
        .space 4
m_butold:
        .space 2
m_tpa:
        .space 10
m_lpb:
        .space 22
        .align 2
