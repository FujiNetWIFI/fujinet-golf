;
; tmix.s -- TEST builds only (tools/atarisim/dlicheck.py): what the program
; does while it waits for the next frame. Instructions of every length from
; two cycles to seven, so that over a few hundred frames a display list
; interrupt finds each of them at each of its cycles: the longest an
; interrupt can wait for the instruction it lands in to end.
;
; test_irqs starts POKEY's timer 1 interrupting 2000 times a second, as the
; serial port's does while a frame comes in: an interrupt that meets an
; IRQ's own entry waits longer still. Its IRQ ends in the OS's (the crt0's)
; PLA, RTI.
;
        .export _test_mix, _test_irqs
        .importzp tmp1

        .include "hw.inc"

.ifdef __ATARI5200__
POKMSK  = $00
.else
POKMSK  = $10
.endif
STIMER  = POKEY + $09
IRQEN   = POKEY + $0E

        .segment "BSS2"
mixv:   .res 2

        .code

; void test_mix(void)
_test_mix:
        ldx     #1
@l:     nop                     ; 2
        lda     tmp1            ; 3
        lda     mixv            ; 4
        inc     tmp1            ; 5
        inc     mixv            ; 6
        inc     mixv,x          ; 7
        pha                     ; 3
        pla                     ; 4
        dex
        bpl     @l
        rts

; void test_irqs(void)
_test_irqs:
        sei
        lda     #0
        sta     AUDCTL
        sta     AUDC1
        lda     #31             ; 64 kHz / 32
        sta     AUDF1
        lda     POKMSK
        ora     #$01
        sta     POKMSK
        sta     IRQEN
        sta     STIMER
        cli
        rts
