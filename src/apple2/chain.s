;
; chain.s -- the other program in this one's place. Hi-res and double
; hi-res are two programs (GOLFH, GOLFD: the picture's code differs), and a
; hi-res one starts again to change its fills. The loader (GOLF.SYSTEM:
; tools/a2loader) is read to $2000 and run past its first jump; what it is to
; load goes at $0300: 'G', 'F', the flags (a2.h). $2000 is the picture's
; page, which no program's file holds, so loading it there overwrites
; nothing that runs; the loader then loads its program over this one. The
; machine is left as ProDOS leaves it for a system program: the main
; memory's pages, the ROM in (the MLI keeps whichever it finds, and cc65's
; start-up asks the ROM what machine this is), the 6502's stack empty.
;
        .export _chain
        .import _text_on

MLI     := $BF00
OPEN    = $C8
READ    = $CA
CLOSE   = $CC
LOADER  = $2000
AGAIN   = LOADER+3              ; (the prefix is set)
IOBUF   = $2400
HANDOFF := $0300

        .code

; void __fastcall__ chain(uint8_t flags): back only if the loader can't be
; read
_chain:
        sta     HANDOFF+2
        lda     #'G'
        sta     HANDOFF
        lda     #'F'
        sta     HANDOFF+1
        jsr     _text_on        ; (the I/O buffer is in the page the picture shows)
        sta     $C000           ; 80STORE off, the main memory's pages
        sta     $C054
        jsr     MLI
        .byte   OPEN
        .addr   p_open
        bne     fail
        lda     p_open+5
        sta     p_read+1
        sta     p_close+1
        jsr     MLI             ; the loader, all of it (ProDOS says how long)
        .byte   READ
        .addr   p_read
        pha
        jsr     MLI
        .byte   CLOSE
        .addr   p_close
        pla
        bne     fail
        bit     $C082           ; the ROM in
        ldx     #$FF
        txs
        jmp     AGAIN
fail:   rts

        .data
path:   .byte   11, "GOLF.SYSTEM"
p_open: .byte   3
        .addr   path, IOBUF
        .byte   0
p_read: .byte   4, 0
        .addr   LOADER, IOBUF - LOADER
        .word   0
p_close: .byte  1, 0
