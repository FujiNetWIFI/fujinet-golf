;
; snd.s -- the sounds on the Apple II: a Mockingboard's first AY-3-8910
; when there is one (lowlevel.s's mb_detect found its slot), else clicks of
; the speaker. The sounds are gen/apple2/sfx.s, made from the Atari's
; (tools/apple2/mksfx.py): numbered from 1, the shot's first, then the
; screens' (sound.c).
;
; The Mockingboard: two voices, as on the Atari. Voice A is the shot's
; sounds, voice B the screens'. A sound is steps of four bytes: a tone's
; period (low byte, high nibble) or with $80 a noise's, the volume, the
; sixtieths it lasts; the clock's tick (lowlevel.s) steps them. The 6522's
; timer is the clock's and is left alone: only its two ports are used
; ($Cn00 the AY's control lines, $Cn01 its data).
;
; The speaker: a sound is a few runs of clicks, each under three
; thousandths of a second (the clock may be the blank's flag, which a
; longer one would sleep through), played at once.
;
        .export _snd_setup, _snd_play, _snd_quiet, _snd_tick
        .import _sfx_lo, _sfx_hi, _spk_lo, _spk_hi, _frame_tick
        .importzp _mb_slot

SPKR    := $C030
SOUNDS  = 13
FIRST_B = 9                     ; from here the screens' sounds: voice B

        .zeropage
sptr:   .res 2

        .data
s_lo:   .byte   0, 0            ; a voice's next step (s_hi 0: silent)
s_hi:   .byte   0, 0
s_left: .byte   0, 0            ; sixtieths left of this one
mixer:  .byte   $3F
voice:  .byte   0
n:      .byte   0
d:      .byte   0

        .segment "LOWCODE"

; the AY's register X takes Y (the 6522's port B: 7 latch the address, 6
; write, 4 neither)
ayw:
orA1:   stx     $C401
        lda     #$07
orB1:   sta     $C400
        lda     #$04
orB2:   sta     $C400
orA2:   sty     $C401
        lda     #$06
orB3:   sta     $C400
        lda     #$04
orB4:   sta     $C400
        rts

; void snd_setup(void): the Mockingboard's ports, the AY reset and silent
.proc   _snd_setup
        lda     _mb_slot
        beq     out
        sta     orA1+2
        sta     orA2+2
        sta     orB1+2
        sta     orB2+2
        sta     orB3+2
        sta     orB4+2
        sta     ddr+2
        sta     ddr+5
        sta     rst+2
        sta     rst+7
        ldx     #$FF            ; port A out, port B's three lines out
        lda     #$07
ddr:    stx     $C403
        sta     $C402
        lda     #$00            ; reset, then idle
rst:    sta     $C400
        lda     #$04
        sta     $C400
        jmp     _snd_quiet
out:    rts
.endproc

; void snd_quiet(void)
.proc   _snd_quiet
        lda     #0
        sta     s_hi
        sta     s_hi+1
        lda     _mb_slot
        beq     out
        lda     #$3F
        sta     mixer
        tay
        ldx     #7
        jsr     ayw
        ldy     #0
        ldx     #8
        jsr     ayw
        ldx     #9
        jsr     ayw
out:    rts
.endproc

; void __fastcall__ snd_play(uint8_t n): sound n (1-13)
.proc   _snd_play
        tax
        beq     out
        cpx     #SOUNDS+1
        bcs     out
        dex
        lda     _mb_slot
        beq     speaker
        ldy     #0
        cpx     #FIRST_B-1
        bcc     :+
        iny
:       lda     _sfx_lo,x
        sta     s_lo,y
        lda     #0
        sta     s_left,y        ; (its first step at the next tick)
        lda     _sfx_hi,x
        sta     s_hi,y
out:    rts

speaker:
        lda     _spk_lo,x
        sta     sptr
        lda     _spk_hi,x
        sta     sptr+1
        ldy     #0
run:    lda     (sptr),y        ; the delay, then the clicks
        beq     out
        sta     d
        iny
        lda     (sptr),y
        sta     n
        iny
click:  bit     SPKR
        ldx     d
:       pha                     ; 14 cycles a turn
        pla
        nop
        dex
        bne     :-
        dec     n
        bne     click
        tya
        pha
        jsr     _frame_tick     ; (the clock, between runs)
        pla
        tay
        bne     run
        rts
.endproc

; void snd_tick(void): a sixtieth has passed (lowlevel.s's clock calls it)
.proc   _snd_tick
        lda     _mb_slot
        beq     out
        ldx     #1
        jsr     one
        ldx     #0
one:    lda     s_hi,x
        beq     out
        lda     s_left,x
        beq     step
        dec     s_left,x
        beq     step
out:    rts
step:   stx     voice
        lda     s_lo,x
        sta     sptr
        lda     s_hi,x
        sta     sptr+1
        ldy     #3              ; no sixtieths: the sound is over
        lda     (sptr),y
        bne     :+
        lda     #0
        sta     s_hi,x
        tay
        txa
        clc
        adc     #8
        tax
        jmp     ayw             ; its volume 0
:       sta     s_left,x
        clc                     ; the step after, for the next time
        lda     s_lo,x
        adc     #4
        sta     s_lo,x
        bcc     :+
        inc     s_hi,x
:       ldy     #1
        lda     (sptr),y
        bmi     noise
        pha                     ; a tone: the voice's period, its tone on, its noise off
        dey
        lda     (sptr),y
        tay
        txa
        asl
        tax
        jsr     ayw
        pla
        tay
        inx
        jsr     ayw
        ldx     voice
        lda     mixer
        and     tonoff,x
        ora     noioff,x
        jmp     mix
noise:  dey                     ; a noise: its period, the voice's noise on, its tone off
        lda     (sptr),y
        tay
        ldx     #6
        jsr     ayw
        ldx     voice
        lda     mixer
        ora     tonon,x
        and     noion,x
mix:    sta     mixer
        tay
        ldx     #7
        jsr     ayw
        ldy     #2              ; the volume
        lda     (sptr),y
        tay
        lda     voice
        clc
        adc     #8
        tax
        jmp     ayw
.endproc

        .segment "LOWDATA"
tonoff: .byte   $FE, $FD        ; the mixer's bits are "off" bits: clear, the tone sounds
noioff: .byte   $08, $10
tonon:  .byte   $01, $02
noion:  .byte   $F7, $EF
