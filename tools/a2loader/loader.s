;
; loader.s -- GOLF.SYSTEM: ProDOS runs it at $2000 (one of the programs,
; src/apple2/chain.s, at `again`); it picks the program, loads it and jumps to
; it. (In place of cc65's loader.system, whose I/O buffer at $BB00 would
; cap the program there. From FujiBarrage's.)
;
; Three programs: GOLFG draws in Super Hi-Res and needs a IIgs; GOLFD draws
; in double hi-res and needs a 128K //e, a //c or a IIgs; GOLFH draws in
; hi-res on any Apple II. The machine decides, unless the player has: G, D
; or H held at start-up, or a program asking for another (its flags at
; $0300: 'G', 'F', then A2F_* of src/apple2/a2.h). What was decided is left
; there for the program.
;
; Its programs are beside it, wherever that is: ProDOS leaves the path it
; was started by at $0280, and that less the name is the prefix. (Booted,
; the prefix is the disk already; from GS/OS's Finder or a folder it need
; not be.) `again` finds the prefix set.
;
; A program's file is the memory it runs in, less hi-res page 1 (src/apple2/
; golf.cfg): $0803-$1FFF, then $4000 up to its end. (This loader and its I/O
; buffer are in that page.) GOLFG's begins with a piece more, what goes to
; bank 1 at $A000: its length, then itself (src/apple2gs/golf.cfg). A
; program may run to $BE00 (the C stack is above).
;
        .setcpu "65816"         ; (only on a IIgs is any of that used)

MLI     := $BF00
MACHID  := $BF98
KBD     := $C000
KBDSTRB := $C010
IDROUT  := $FE1F                ; the ROM: called with the carry set, clear is a IIgs
HANDOFF := $0300
PATH    := $0280                ; a length, then the name
PREFIX  = $C6
OPEN    = $C8
READ    = $CA
CLOSE   = $CC
QUIT    = $65
LOW     = $0803
HIGH    = $4000
TOP     = $BE00
BANK1   = $A000
IOBUF   = $2400                 ; (this loader is at $2000-$21FF)
F_DHGR  = $01
F_MONO  = $02
F_GS    = $04
F_IIGS  = $20
F_CAN   = $40
F_ASKED = $80

        .segment "LOADER"

start:  jmp     fresh
again:  lda     MACHID          ; a //e or a //c (10xx....) with 128K (..11....)
        and     #$F0
        cmp     #$B0
        bne     :+
        lda     #F_CAN
        .byte   $2C             ; (bit: skip the next)
:       lda     #0
        sta     can
        sec
        jsr     IDROUT
        bcs     :+
        lda     #F_CAN | F_IIGS
        sta     can
:       ldx     #0              ; what a program left, if one did
        lda     HANDOFF
        cmp     #'G'
        bne     :+
        lda     HANDOFF+1
        cmp     #'F'
        bne     :+
        ldx     HANDOFF+2
:       txa
        and     #F_ASKED | F_MONO | F_DHGR | F_GS
        bmi     picked
        lda     KBD             ; H, D or G down
        bpl     best
        ldx     #2
        and     #$5F
:       cmp     keys,x
        beq     :+
        dex
        bpl     :-
        bmi     best
:       bit     KBDSTRB
        lda     asks,x
        bne     picked
best:   lda     #F_GS           ; the machine decides
picked: sta     flags           ; (what a machine can't show: the next best)
        ldx     #'G'
        and     #F_GS
        beq     :+
        lda     can
        and     #F_IIGS
        bne     take
        lda     flags
        and     #<~F_GS
        ora     #F_DHGR
        sta     flags
:       ldx     #'D'
        lda     flags
        and     #F_DHGR
        beq     :+
        lda     can
        and     #F_CAN
        bne     take
        lda     flags
        and     #<~F_DHGR
        sta     flags
:       ldx     #'H'
take:   stx     name+5
        stx     msg+15
        lda     flags
        ora     can
        sta     HANDOFF+2
        lda     #'G'
        sta     HANDOFF
        lda     #'F'
        sta     HANDOFF+1
        jsr     MLI             ; open it (the prefix is the boot volume)
        .byte   OPEN
        .addr   p_open
        bne     bad
        lda     p_open+5
        sta     p_read+1
        sta     p_close+1
        jsr     bank1
        bcs     bad
        lda     #<LOW           ; $0803-$1FFF
        ldx     #>LOW
        jsr     to
        lda     #<($2000 - LOW)
        ldx     #>($2000 - LOW)
        jsr     get
        bcs     bad
        lda     #<HIGH          ; $4000 up (the file ends where it ends)
        ldx     #>HIGH
        jsr     to
        lda     #<(TOP - HIGH)
        ldx     #>(TOP - HIGH)
        jsr     get
        bcs     bad
        jsr     MLI
        .byte   CLOSE
        .addr   p_close
        jmp     LOW
bad:    jmp     fail

; started by ProDOS: the prefix, if the path has one (not a bare name)
fresh:  ldx     PATH
@look:  beq     @go
        lda     PATH,x
        and     #$7F
        cmp     #'/'
        beq     @set
        dex
        jmp     @look
@set:   stx     PATH
        jsr     MLI
        .byte   PREFIX
        .addr   p_pref
@go:    jmp     again

; the next A, X bytes of the file to where `to` said; the carry: it can't
get:    sta     p_read+4
        stx     p_read+5
        jsr     MLI
        .byte   READ
        .addr   p_read
        clc
        beq     :+
        cmp     #$4C            ; (end of file: fine)
        clc
        beq     :+
        sec
:       rts
to:     sta     p_read+2
        stx     p_read+3
        rts

; the IIgs's: its first piece by way of $4000 to bank 1
bank1:  ldx     name+5
        cpx     #'G'
        clc
        bne     @out
        lda     #<count
        ldx     #>count
        jsr     to
        lda     #2
        ldx     #0
        jsr     get
        bcs     @out
        lda     #<HIGH
        ldx     #>HIGH
        jsr     to
        lda     count
        ldx     count+1
        jsr     get
        bcs     @out
        php
        sei
        clc
        xce
        rep     #$30
        .a16
        .i16
        lda     count
        dec
        ldx     #HIGH
        ldy     #BANK1
        phb
        .byte   $54, $01, $00   ; mvn: bank 0 to bank 1
        plb
        sep     #$30
        .a8
        .i8
        sec
        xce
        plp
        clc
@out:   rts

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
count:  .word   0
keys:   .byte   "HDG"
asks:   .byte   F_ASKED, F_ASKED | F_DHGR, F_ASKED | F_GS
msg:    .byte   "CAN'T LOAD GOLFH", 0
name:   .byte   5, "GOLFH"
p_pref: .byte   1
        .addr   PATH
p_open: .byte   3
        .addr   name, IOBUF
        .byte   0
p_read: .byte   4, 0
        .addr   0
        .word   0, 0
p_close: .byte  1, 0
p_quit: .byte   4, 0
        .word   0
        .byte   0
        .word   0
