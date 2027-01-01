; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; qdos.inc - calls of QDOS, and the block of the resident GSX (GSX_rext)
        ifnd    MT_INF
; trap #1
MT_INF          equ     0               ; -> d1 = this job, a0 = system variables
MT_FRJOB        equ     5
MT_FREE         equ     6               ; -> d1 = the largest free piece
MT_SUSJB        equ     8
MT_DMODE        equ     16
MT_IPCOM        equ     17
MT_ALCHP        equ     24
MT_RECHP        equ     25
MT_LXINT        equ     26
MT_RXINT        equ     27
MT_LPOLL        equ     28
MT_RPOLL        equ     29
; trap #2
IO_OPEN         equ     1               ; d3 = 0 device, 1 old, 2 new, 4 directory
IO_CLOSE        equ     2
IO_DELET        equ     4
; trap #3
IO_FBYTE        equ     1
IO_FSTRG        equ     3
IO_SBYTE        equ     5
IO_SSTRG        equ     7
SD_EXTOP        equ     9
SD_DCUR         equ     15
SD_CLEAR        equ     32
FS_FLUSH        equ     65
FS_POSAB        equ     66
FS_HEADR        equ     71
FS_RENAME       equ     74
ERR_NF          equ     -7
ERR_EF          equ     -10
SV_DATAD        equ     $B0             ; Toolkit II: its default directories
SV_PROGD        equ     $AC
UT_MTEXT        equ     $D0             ; vectors: writes the string a1 in the channel a0
BP_INIT         equ     $110            ; adds words to SuperBASIC
BV_CHBAS        equ     $30             ; SuperBASIC, from a6: its channels, $28 bytes each
BV_CHP          equ     $34             ; and their end

; ---- the block of GSX_rext: a link of the 50 Hz list of QDOS. To find it, link
; and unlink one of your own: the old head is then in it (gx_find)
GX_NEXT         equ     0
GX_POLL         equ     4
GX_ID           equ     8               ; 'GSXQ'
GX_VERS         equ     12              ; word, 1
GX_MOUSE        equ     14              ; word: 0 none, or M_...
GX_TICKS        equ     16              ; long, 50 Hz
; routines: jsr from user mode. They keep the registers that are not results
GX_GSX          equ     20              ; d1 = parameter block, as with trap #2 in CP/M
GX_READ         equ     24              ; -> d2, d3 = movement (y down) and d1 = buttons that
;                                         went down since the last time, d0 = buttons now
;                                         (words; bit 0 left, bit 1 right)
GX_IDLE         equ     28              ; waits for the next frame
GX_SIZE         equ     32
        endc
