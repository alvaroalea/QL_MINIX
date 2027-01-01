; SPDX-License-Identifier: GPL-2.0-or-later
; Copyright (C) 2026 Alvaro Alea
; qrtl.s - start of the program in QDOS, called by qjob.s: a3 = what EXEC left on the
; stack. The rest of the run time (32 bit arithmetic) is the one of libgem
start:  lea     stack_top,sp
        jsr     rt_mem
        move.l  a3,-(sp)
        clr.w   -(sp)
        jsr     _main
        moveq   #5,d0                   ; MT.FRJOB: this job ends, no error
        moveq   #-1,d1
        moveq   #0,d3
        trap    #1
