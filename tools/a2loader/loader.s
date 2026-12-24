;
; loader.s -- GOLF.SYSTEM: ProDOS (or one of the programs: src/apple2/
; chain.s) runs it at $2000; it picks the program, loads it and jumps to
; it. (In place of cc65's loader.system, whose I/O buffer at $BB00 would
; cap the program there. From FujiBarrage's.)
;
; Two programs: GOLFD draws in double hi-res and needs a 128K //e, a //c
; or a IIgs; GOLFH draws in hi-res on any Apple II. The machine decides,
; unless the player has: H or D held at start-up, or a program asking for
; the other (its flags at $0300: 'G', 'F', then A2F_* of src/apple2/a2.h).
; What was decided is left there for the program.
;
; A program's file is the memory from $0803 up (src/apple2/golf.cfg), with
; hi-res page 1's 8K of zeros in it: the loader reads $0803-$1FFF, skips
; the zeros (SET_MARK) and reads $4000 up to the end, with its I/O buffer
; in the skipped pages. A program may run to $BE00 (the C stack is above).
;
        .setcpu "6502"

MLI     := $BF00
MACHID  := $BF98
KBD     := $C000
KBDSTRB := $C010
HANDOFF := $0300
OPEN    = $C8
READ    = $CA
SETMARK = $CE
CLOSE   = $CC
QUIT    = $65
LOW     = $0803
HIGH    = $4000
TOP     = $BE00
IOBUF   = $2400                 ; (this loader is at $2000-$21FF)
F_DHGR  = $01
F_MONO  = $02
F_CAN   = $40
F_ASKED = $80

        .segment "LOADER"

start:  lda     MACHID          ; a //e or a //c (10xx....) with 128K (..11....)
        and     #$F0
        cmp     #$B0
        bne     :+
        lda     #F_CAN
        .byte   $2C             ; (bit: skip the next)
:       lda     #0
        sta     can
        ldx     #0              ; what a program left, if one did
        lda     HANDOFF
        cmp     #'G'
        bne     :+
        lda     HANDOFF+1
        cmp     #'F'
        bne     :+
        ldx     HANDOFF+2
:       txa
        and     #F_ASKED | F_MONO | F_DHGR
        sta     flags
        bmi     picked
        lda     can             ; the machine decides
        beq     :+
        lda     #F_DHGR
:       sta     flags
        lda     KBD             ; ...unless H or D is down
        bpl     picked
        and     #$5F
        cmp     #'H'
        beq     hgr
        cmp     #'D'
        bne     picked
        lda     #F_ASKED | F_DHGR
        .byte   $2C
hgr:    lda     #F_ASKED
        sta     flags
        bit     KBDSTRB
picked: lda     can             ; (double hi-res asked of a machine that can't: hi-res)
        bne     :+
        lda     flags
        and     #<~F_DHGR
        sta     flags
:       lda     flags
        ora     can
        sta     HANDOFF+2
        lda     #'G'
        sta     HANDOFF
        lda     #'F'
        sta     HANDOFF+1
        lda     flags
        lsr
        bcc     :+
        lda     #'D'
        sta     name+5
        sta     msg+15
:       jsr     MLI             ; open it (the prefix is the boot volume)
        .byte   OPEN
        .addr   p_open
        bne     fail
        lda     p_open+5
        sta     p_read1+1
        sta     p_mark+1
        sta     p_read2+1
        sta     p_close+1
        jsr     MLI             ; $0803-$1FFF
        .byte   READ
        .addr   p_read1
        bne     fail
        jsr     MLI             ; past the page's zeros
        .byte   SETMARK
        .addr   p_mark
        bne     fail
        jsr     MLI             ; $4000 up (the file ends where it ends)
        .byte   READ
        .addr   p_read2
        cmp     #$4C            ; (end of file: fine)
        beq     :+
        cmp     #0
        bne     fail
:       jsr     MLI
        .byte   CLOSE
        .addr   p_close
        jmp     LOW

fail:   ldx     #0              ; say so, wait for a key, back to ProDOS
:       lda     msg,x
        beq     :+
        ora     #$80
        sta     $0400,x
        inx
        bne     :-
:       sta     $C051
:       lda     KBD
        bpl     :-
        sta     KBDSTRB
        jsr     MLI
        .byte   QUIT
        .addr   p_quit
        brk

can:    .byte   0
flags:  .byte   0
msg:    .byte   "CAN'T LOAD GOLFH", 0
name:   .byte   5, "GOLFH"
p_open: .byte   3
        .addr   name, IOBUF
        .byte   0
p_read1: .byte  4, 0
        .addr   LOW, $2000 - LOW
        .word   0
p_mark: .byte   2, 0
        .faraddr HIGH - LOW
p_read2: .byte  4, 0
        .addr   HIGH, TOP - HIGH
        .word   0
p_close: .byte  1, 0
p_quit: .byte   4, 0
        .word   0
        .byte   0
        .word   0
