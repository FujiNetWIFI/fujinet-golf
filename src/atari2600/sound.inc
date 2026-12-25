; sound.inc -- the TIA's two voices, a frame each: the frame bank's hop of
; every screen's overscan, after the menus' logic and before the link.
; tools/a26/mksnd.py's tables. FujiBarrage's sound bank, and a bass.
;
; Voice 0 is the effects', a step every other frame. Voice 1 is the title
; tune's melody; while it plays, and no effect does, voice 0 is its bass
; (the bass's two cells are the gauge's, which the title has no use for).
TUNEV   EQU     6               ; the tune's volume (under the effects')
BASSV   EQU     5
SNDB    EQU     LEVEL           ; the bass's next note,
SNDBC   EQU     SNAP            ;   its frames left

SOUND:  ldx     SNDE
        beq     SO2
        lda     SNDCV,x
        cmp     #$FF
        beq     SO1
        sta     AUDV0           ; (its low nibble)
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     AUDC0
        lda     SNDFR,x
        sta     AUDF0
        lda     MFRAME
        lsr     a
        bcc     SO2
        inc     SNDE
        bne     SO2
SO1:    lda     #0
        sta     AUDV0
        sta     SNDE
; the tune: voice 1's melody
SO2:    ldx     SNDT
        bne     SO2A
        rts
SO2A:   dec     SNDC
        bne     SO7
SO3:    lda     TNOTE,x         ; the next note
        cmp     #$FD
        bcc     SO5
        bne     SO6             ; ($FF: a rest)
        lda     TDUR,x          ; $FD: a loop
        sta     SNDT
        tax
        jmp     SO3
SO5:    pha                     ; a note: its tone, AUDF
        and     #$1F
        sta     AUDF1
        pla
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        tay
        lda     TONEC,y
        sta     AUDC1
        lda     #TUNEV
        bne     SO6A
SO6:    lda     #0
SO6A:   sta     AUDV1
        lda     TDUR,x
        sta     SNDC
        inc     SNDT
        bne     SO8
SO7:    lda     SNDC            ; a note's last two frames: silent
        cmp     #3
        bcs     SO8
        lda     #0
        sta     AUDV1
; ...and voice 0's bass, unless an effect has the voice
SO8:    ldx     SNDB
        beq     SO9
        dec     SNDBC
        bne     SB7
SB3:    lda     BNOTE,x
        cmp     #$FD
        bcc     SB5
        bne     SB6
        lda     BDUR,x
        sta     SNDB
        tax
        jmp     SB3
SB5:    ldy     SNDE
        bne     SB5A
        pha
        and     #$1F
        sta     AUDF0
        pla
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        tay
        lda     TONEC,y
        sta     AUDC0
        lda     #BASSV
        sta     AUDV0
SB5A:   lda     BDUR,x
        sta     SNDBC
        inc     SNDB
        rts
SB6:    ldy     SNDE
        bne     SB5A
        lda     #0
        sta     AUDV0
        beq     SB5A
SB7:    lda     SNDBC
        cmp     #3
        bcs     SO9
        lda     SNDE
        bne     SO9
        sta     AUDV0           ; (A = 0)
SO9:    rts

TONEC:  DB      4,12,1,6
        INCLUDE "snd.inc"
