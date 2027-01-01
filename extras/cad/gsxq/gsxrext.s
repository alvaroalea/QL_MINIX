; SPDX-License-Identifier: GPL-3.0-only
; Copyright (C) 2026 Alvaro Alea
; =============================================================================
; gsxrext.s - GSX_rext: GSX and the mouse for QDOS, resident
;
; The screen driver is the one of the BIOS of QL_CPM68K, src/gsx.s, as it is:
; this file has what it wants from the BIOS. The mice come from QL_GEM
; (src/qplat.s) and from the drivers of QL_CPM68K (gem/src/mouse).
;
; It adds to SuperBASIC the words that choose the mouse (it cannot be detected):
;   MOUSE_QIMSI  MOUSE_QIMI  MOUSE_THOR  MOUSE_ICE  MOUSE_OFF
; The programs find it in the 50 Hz list: see qdos.inc. It has no user: the
; last one that opens the workstation has it. Not here: the input of GSX
; (functions 28 to 31), that does nothing. The keys are read from QDOS.
; =============================================================================
        include "qdos.inc"
        include "hw.inc"

NDRIVES         equ     4               ; (for bss.inc)
NQLDRV          equ     2
KBUFSZ          equ     2
LINEB           equ     128
COLS            equ     85
ROWS            equ     25

M_NONE          equ     0
M_QIMSI         equ     1
M_QIMI          equ     2
M_THOR          equ     3
M_ICE           equ     4

        org     IMG_BASE

; ---- start, from SuperBASIC -> d0
init:   bsr     gx_find
        move.l  a5,d0
        bne     .there                  ; one is enough
        bsr     getfont
        lea     block,a0
        moveq   #MT_LPOLL,d0
        trap    #1
        move.w  BP_INIT.w,a2
        lea     words(pc),a1
        jsr     (a2)
.there  moveq   #0,d0
        rts

words:  dc.w    7                       ; (length of the names + number + 7) / 8
        dc.w    p_qimsi-*
        dc.b    11,"MOUSE_QIMSI"
        dc.w    p_qimi-*
        dc.b    10,"MOUSE_QIMI",0
        dc.w    p_thor-*
        dc.b    10,"MOUSE_THOR",0
        dc.w    p_ice-*
        dc.b    9,"MOUSE_ICE"
        dc.w    p_off-*
        dc.b    9,"MOUSE_OFF"
        dc.w    0,0,0

; the block of the resident one -> a5, 0 if there is none
gx_find:
        movem.l d1-d3/a0-a3,-(sp)
        lea     dummy,a0
        clr.l   (a0)
        lea     nothing(pc),a1
        move.l  a1,4(a0)
        moveq   #MT_LPOLL,d0
        trap    #1
        move.l  dummy,a5
        lea     dummy,a0
        moveq   #MT_RPOLL,d0
        trap    #1
.l      move.l  a5,d0
        beq.s   .x
        cmp.l   #'GSXQ',GX_ID(a5)
        beq.s   .x
        move.l  (a5),a5
        bra.s   .l
.x      movem.l (sp)+,d1-d3/a0-a3
nothing:
        rts

        even
block:  dc.l    0,poll
        dc.b    'GSXQ'
        dc.w    1
mouse:  dc.w    M_NONE
ticks:  dc.l    0
        dc.l    gx_gsx,gx_read,gx_idle

; ---- the letter of QDOS, characters $1F to $7F, 9 bytes each: from a channel
getfont:
        moveq   #IO_OPEN,d0
        moveq   #-1,d1
        moveq   #0,d3
        lea     scrname(pc),a0
        trap    #2
        tst.l   d0
        bne.s   .x
        moveq   #SD_EXTOP,d0
        moveq   #-1,d3
        lea     .font(pc),a2
        trap    #3
        moveq   #IO_CLOSE,d0
        trap    #2
        rts
.font   move.l  $2A(a0),a1              ; supervisor, a0 = its definition block
        lea     font,a2
        moveq   #0,d1
        move.b  (a1)+,d1                ; the first one
        moveq   #0,d2
        move.b  (a1)+,d2                ; how many more
        moveq   #$1F,d0
.c      move.w  d0,d3
        sub.w   d1,d3
        bcs.s   .no
        cmp.w   d2,d3
        bhi.s   .no
        mulu    #9,d3
        lea     0(a1,d3.l),a0
        moveq   #9-1,d3
.b      move.b  (a0)+,(a2)+
        dbra    d3,.b
        bra.s   .n
.no     lea     9(a2),a2
.n      addq.w  #1,d0
        cmp.w   #$7F,d0
        bls.s   .c
        moveq   #0,d0
.x      rts
scrname:
        dc.w    12
        dc.b    "scr_12x10a0x0"
        even

; =============================================================================
; what the programs call
; =============================================================================
gx_gsx: movem.l d1/a0,-(sp)
        move.l  d1,a0
        move.l  (a0),a0
        move.w  (a0),d0                 ; no input here
        sub.w   #28,d0
        cmp.w   #3,d0
        bls.s   .no
        movem.l (sp)+,d1/a0
        bra     gsx_vdi
.no     clr.w   4(a0)
        clr.w   8(a0)
        moveq   #0,d0
        movem.l (sp)+,d1/a0
        rts

gx_read:
        cmp.w   #M_ICE,mouse
        bne.s   .r
        movem.l d4-d7/a0-a2,-(sp)
        bsr     ice_read
        bsr     moved
        bsr     buttons
        movem.l (sp)+,d4-d7/a0-a2
.r      moveq   #0,d0                   ; (one instruction for each: the
        moveq   #0,d1                   ; interrupt can come between them)
        move.w  m_dx,d2
        sub.w   d2,m_dx
        move.w  m_dy,d3
        sub.w   d3,m_dy
        move.w  m_down,d1
        eor.w   d1,m_down
        move.w  m_now,d0
        rts

gx_idle:
        movem.l d0-d7/a0-a3,-(sp)
        move.l  ticks,d4
        cmp.w   #M_ICE,mouse
        beq.s   .ice
        moveq   #MT_SUSJB,d0
        moveq   #-1,d1
        moveq   #1,d3
        sub.l   a1,a1
        trap    #1
        bra.s   .x
.ice    move.b  ICE_PORT,d0             ; it makes no interrupts: look at it
        and.b   #$F0,d0                 ; all the time
        cmp.b   ice_x+4,d0
        beq.s   .n
        move.l  d4,-(sp)
        bsr     ice_read
        bsr     moved
        bsr     buttons
        move.l  (sp)+,d4
.n      cmp.l   ticks,d4
        beq.s   .ice
.x      movem.l (sp)+,d0-d7/a0-a3
        rts

; =============================================================================
; mice
; =============================================================================
QIMI_BUT        equ     $1BF9C          ; bit 5 left, bit 4 right (0 = pressed)
QIMI_MOVE       equ     $1BFBC          ; bit 2 x moved (bit 4 = right), bit 5
;                                         y moved (bit 0 = up)
QIMSI_DATA      equ     $FEDD
QIMSI_NEXT      equ     $FEDE           ; reading it takes the byte
QIMSI_STAT      equ     $FEDF           ; bit 0 a byte is there, bit 4 packets of 4
THOR_DA         equ     $FE040          ; MC6821 PIA, A side
THOR_CA         equ     $FE044
ICE_PORT        equ     $FFFE
SPIN            equ     300             ; wait for a byte: over 1 ms on a QL

; d2, d3 = movement. d0 = buttons
moved:  add.w   d2,m_dx
        add.w   d3,m_dy
        rts
buttons:
        move.w  m_now,d1
        move.w  d0,m_now
        not.w   d1
        and.w   d0,d1
        or.w    d1,m_down
        rts

; ---- the words of SuperBASIC
p_off:  moveq   #M_NONE,d1
        bra.s   p_set
p_qimsi:
        moveq   #15,d1                  ; throw away what is waiting
.l      bsr     qs_byte
        dbmi    d1,.l
        clr.w   qs_n
        moveq   #M_QIMSI,d1
        bra.s   p_set
p_qimi: tst.w   qimi_on                 ; once linked, for ever: nothing stops
        bne.s   .on                     ; the interrupts of a QIMI
        st      qimi_on
        lea     qimi_lnk,a0
        moveq   #MT_LXINT,d0
        trap    #1
        tst.b   QIMI_ACK                ; enable it
.on     moveq   #M_QIMI,d1
        bra.s   p_set
p_thor: tst.w   thor_on
        bne.s   .on
        st      thor_on
        lea     thor_lnk,a0
        moveq   #MT_LXINT,d0
        trap    #1
        clr.b   THOR_CA                 ; the direction register: all input
        clr.b   THOR_DA
        move.b  #$0D,THOR_CA            ; CA1 and CA2 with interrupt
        move.b  THOR_DA,thor_da
.on     moveq   #M_THOR,d1
        bra.s   p_set
p_ice:  bsr     ice_setup
        moveq   #M_ICE,d1
p_set:  clr.w   m_now
        clr.w   m_down
        clr.l   m_dx
        move.w  d1,mouse
; say it, in #1, or in #0 if it is not open
        lea     msgs(pc),a1
        add.w   d1,d1
        add.w   0(a1,d1.w),a1
        sub.l   a0,a0
        move.l  BV_CHBAS(a6),d0
        add.l   #$28,d0
        cmp.l   BV_CHP(a6),d0
        bge.s   .say
        move.l  0(a6,d0.l),d0
        bmi.s   .say
        move.l  d0,a0
.say    move.w  UT_MTEXT.w,a2
        jsr     (a2)
        moveq   #0,d0
        rts

msg     macro
        dc.w    .e\@-.s\@
.s\@    dc.b    \1,10
.e\@
        even
        endm
msgs:   dc.w    s_off-msgs,s_qimsi-msgs,s_qimi-msgs,s_thor-msgs,s_ice-msgs
s_off:  msg     "No mouse: use the cursor keys."
s_qimsi:
        msg     "QIMSI mouse driver loaded."
s_qimi: msg     "QIMI mouse driver loaded."
s_thor: msg     "Thor mouse driver loaded."
s_ice:  msg     "ICE mouse driver loaded."

; ---- 50 Hz, supervisor
poll:   movem.l d0-d7/a0-a2,-(sp)
        addq.l  #1,ticks
        move.w  mouse,d0
        subq.w  #M_QIMSI,d0
        beq.s   .qimsi
        subq.w  #M_QIMI-M_QIMSI,d0
        beq.s   .qimi
        subq.w  #M_THOR-M_QIMI,d0
        bne.s   .x
        move.b  THOR_CA,d1              ; flags: its interrupt has read the port
        and.b   #$C0,d1
        bne.s   .tp
        move.b  THOR_DA,thor_da
.tp     move.b  thor_da,d1              ; 0 = pressed, bit 3 left, bit 4 right
        not.b   d1
        moveq   #0,d0
        btst    #3,d1
        beq.s   .t2
        moveq   #1,d0
.t2     btst    #4,d1
        bra.s   .right
.qimi   move.b  QIMI_BUT,d1
        not.b   d1
        moveq   #0,d0
        btst    #5,d1
        beq.s   .q2
        moveq   #1,d0
.q2     btst    #4,d1
.right  beq.s   .b
        addq.w  #2,d0
.b      bsr     buttons
        bra.s   .x
.qimsi  bsr.s   qs_tick
.x      movem.l (sp)+,d0-d7/a0-a2
        rts

; QIMSI: PS/2 packets. The bytes come 0.9 ms apart: one packet in each frame
qs_byte:                                ; d0.l = next byte, or -1 (N set)
        move.w  #SPIN,d0
.w      btst    #0,QIMSI_STAT
        dbne    d0,.w
        beq.s   .no
        moveq   #0,d0
        move.b  QIMSI_DATA,d0
        tst.b   QIMSI_NEXT
        tst.l   d0
        rts
.no     moveq   #-1,d0
        rts
qs_tick:
        tst.w   qs_n                    ; in the middle of a packet?
        bne.s   .l
        btst    #0,QIMSI_STAT
        beq     .x
.l      bsr.s   qs_byte
        bmi.s   .late
        clr.w   qs_late
        lea     qs_pkt,a1
        move.w  qs_n,d1
        bne.s   .put
        btst    #3,d0                   ; always set in the first one
        beq.s   .x
.put    move.b  d0,0(a1,d1.w)
        addq.w  #1,d1
        move.w  d1,qs_n
        moveq   #3,d2
        btst    #4,QIMSI_STAT
        beq.s   .n3
        moveq   #4,d2
.n3     cmp.w   d2,d1
        blo.s   .l
        clr.w   qs_n
        moveq   #0,d2                   ; 9 bits each, the sign in the first
        moveq   #0,d3
        move.b  1(a1),d2
        move.b  2(a1),d3
        btst    #4,(a1)
        beq.s   .xp
        sub.w   #256,d2
.xp     btst    #5,(a1)
        beq.s   .yp
        sub.w   #256,d3
.yp     neg.w   d3                      ; (up is +)
        bsr     moved
        moveq   #3,d0
        and.b   (a1),d0
        bra     buttons
.late   addq.w  #1,qs_late              ; the rest does not come: start again
        cmp.w   #5,qs_late
        blo.s   .x
        clr.w   qs_n
        clr.w   qs_late
.x      rts

; QIMI: an interrupt for each step
qimi_int:
        move.l  d0,-(sp)
        move.b  QIMI_MOVE,d0
        btst    #2,d0
        beq.s   .y
        btst    #4,d0
        beq.s   .l
        addq.w  #1,m_dx
        bra.s   .y
.l      subq.w  #1,m_dx
.y      btst    #5,d0
        beq.s   .x
        btst    #0,d0
        beq.s   .d
        subq.w  #1,m_dy
        bra.s   .x
.d      addq.w  #1,m_dy
.x      tst.b   QIMI_ACK                ; allow the next one
        move.l  (sp)+,d0
        rts

; Thor: flags CA1 = a step in x, CA2 = in y; reading the port clears them.
; Bit 6 = left, bit 7 = down
thor_int:
        movem.l d0-d1,-(sp)
        move.b  THOR_CA,d0
        move.b  d0,d1
        and.b   #$C0,d1
        beq.s   .x                      ; not ours
        move.b  THOR_DA,d1
        move.b  d1,thor_da
        tst.b   d0
        bpl.s   .y
        btst    #6,d1
        bne.s   .l
        addq.w  #1,m_dx
        bra.s   .y
.l      subq.w  #1,m_dx
.y      btst    #6,d0
        beq.s   .x
        tst.b   d1
        bpl.s   .u
        addq.w  #1,m_dy
        bra.s   .x
.u      subq.w  #1,m_dy
.x      movem.l (sp)+,d0-d1
        rts

        include "ice.s"

; =============================================================================
; what gsx.s wants from the BIOS. Its console escapes write nothing
; =============================================================================
cls:
cls_black:
        lea     SCREEN,a0
        move.w  #$8000/16-1,d0
        moveq   #0,d1
.c      move.l  d1,(a0)+
        move.l  d1,(a0)+
        move.l  d1,(a0)+
        move.l  d1,(a0)+
        dbra    d0,.c
cursor_off:
conout: rts
kb_get: moveq   #0,d0
        rts

        include "gsx.s"
        even

; ---- variables (in the file: LRESPR reserves only its length)
dummy:          dc.l    0,0
qimi_lnk:       dc.l    0,qimi_int
thor_lnk:       dc.l    0,thor_int
m_dx:           dc.w    0               ; (m_dy after it)
m_dy:           dc.w    0
m_now:          dc.w    0
m_down:         dc.w    0
qimi_on:        dc.w    0
thor_on:        dc.w    0
qs_n:           dc.w    0
qs_late:        dc.w    0
qs_pkt:         dc.l    0
thor_da:        dc.w    0
ice_x:          dc.w    0,0,0           ; phase x, y, direction x, y, bits
ice_q:          dc.w    0
ice_m:          dc.w    0
font:           dcb.b   97*9,0
        even
vars:
                rsset   vars
        include "bss.inc"
g_pts           rs.w    MAXPTS*2
g_tmp           rs.w    MAXPTS*2
g_xs            rs.w    MAXPTS
vars_end        rs.w    0
        dcb.b   vars_end-vars,0
