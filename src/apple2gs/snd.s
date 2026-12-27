;
; snd.s -- the IIgs's sound: its Ensoniq chip, a voice an oscillator. The
; shot's sounds have two (0 and 1), the screens' one (2), the title's tune
; four (3-6). The waves, the sounds and the tune are gen/apple2gs/gssnd.s
; (tools/apple2gs/mksnd.py), in bank 1; the clock's tick (gslow.s) moves
; each voice's volume and frequency on every sixtieth.
;
; The chip is behind the sound GLU: $C03C its control (bit 7 busy, bit 6
; its memory rather than its registers, bit 5 the address moves on, 0-3 the
; volume), $C03D the data, $C03E and $C03F the address. Its memory holds
; the four waves of 256 bytes, then 2K of noise.
;
        .setcpu "65816"
        .export _snd_init, _snd_cue, _snd_stop, _snd_tune, _snd_tick
        .import snd_waves, sfx_a, sfx_b, tune_at, tune_freq, tune_inst
        .import popa
        .importzp ptr1

CTL     := $C03C
DATA    := $C03D
ADRL    := $C03E
ADRH    := $C03F
SYSVOL  := $E100CA              ; the control panel's volume

BANK1   = $010000
VOICES  = 7
TUNE    = 3                     ; the first of the tune's
UI_TICK = $40                   ; sound.h's
UI_GO   = $42
UI_LAST = 5
SND_ROLL = 8                    ; proto.h's
STEP    = 8
NOISE   = 4
NPAGE   = 8                     ; the noise's page in the chip's memory
ENDS    = $FF

        .zeropage
sptr:   .res 3                  ; a step, in bank 1

        .bss
s_lo:   .res VOICES             ; a voice's next step (s_hi 0: silent)
s_hi:   .res VOICES
s_left: .res VOICES             ; sixtieths left of this one
v_vol:  .res VOICES
v_dvol: .res VOICES
v_flo:  .res VOICES
v_fhi:  .res VOICES
v_dlo:  .res VOICES
v_dhi:  .res VOICES
voice:  .res 1
level:  .res 1
keep:   .res 3
random: .res 2

        .segment "LOWCODE"
        .a8
        .i8

; the chip's register X takes A
put:    bit     CTL
        bmi     put
        stx     ADRL
        sta     DATA
        rts

; void snd_init(void): the waves into its memory, every oscillator halted
.proc   _snd_init
        lda     #1
        sta     sptr+2
        lda     f:SYSVOL
        and     #$0F
        sta     level
        jsr     regs
        ldx     #$A0            ; all 32 halted
        lda     #1
:       jsr     put
        inx
        cpx     #$C0
        bne     :-
        ldx     #$E1            ; all 32 enabled: 26320 samples a second
        lda     #$3E
        jsr     put
:       bit     CTL
        bmi     :-
        lda     level
        ora     #$60            ; its memory, moving on
        sta     CTL
        lda     #0
        sta     ADRL
        sta     ADRH
        lda     #<snd_waves
        sta     sptr
        lda     #>snd_waves
        sta     sptr+1
        ldx     #4
        ldy     #0
@wave:  lda     [sptr],y
        jsr     store
        iny
        bne     @wave
        inc     sptr+1
        dex
        bne     @wave
        lda     #NPAGE
        sta     ADRH
        lda     #0
        sta     ADRL
        lda     #$E1            ; the noise: a 16-bit shift register's bytes
        sta     random
        sta     random+1
        ldx     #8
        ldy     #0
@noise: lda     random+1
        lsr
        ror     random
        bcc     :+
        eor     #$B4
:       sta     random+1
        eor     random
        bne     :+
        lda     #1              ; (a 0 would stop it)
:       jsr     store
        iny
        bne     @noise
        dex
        bne     @noise
        jsr     regs
        jmp     _snd_stop
store:  bit     CTL
        bmi     store
        sta     DATA
        rts
regs:   bit     CTL
        bmi     regs
        lda     level           ; its registers, one at a time
        sta     CTL
        lda     #0
        sta     ADRH
        rts
.endproc

; void snd_stop(void): silence
.proc   _snd_stop
        ldy     #VOICES-1
:       jsr     hush
        dey
        bpl     :-
        rts
.endproc
; voice Y silent
hush:   lda     #0
        sta     s_hi,y
        tya
        ora     #$40
        tax
        lda     #0
        jsr     put
        tya
        ora     #$A0
        tax
        lda     #1
        jmp     put

; void snd_tune(void): the title's, from its start
.proc   _snd_tune
        ldx     #3
:       txa
        asl
        tay
        phx
        tyx
        lda     f:BANK1+tune_at,x
        pha
        lda     f:BANK1+tune_at+1,x
        ply
        plx
        sta     s_hi+TUNE,x
        tya
        sta     s_lo+TUNE,x
        lda     #0
        sta     s_left+TUNE,x
        dex
        bpl     :-
        rts
.endproc

; void snd_cue(uint8_t id, uint8_t size): the shot's by their numbers, the
; screens' from UI_TICK. UI_GO ends the title's tune.
.proc   _snd_cue
        jsr     popa            ; (the size is not used)
        cmp     #UI_GO
        bne     :+
        pha
        ldy     #VOICES-1
@tune:  jsr     hush
        dey
        cpy     #TUNE
        bcs     @tune
        pla
:       cmp     #UI_TICK
        bcs     @screen
        tax
        beq     @out
        cmp     #SND_ROLL+1
        bcs     @out
        dec
        asl
        tax
        lda     f:BANK1+sfx_b,x
        sta     s_lo+1
        lda     #0
        sta     s_left+1
        sta     s_left
        lda     f:BANK1+sfx_b+1,x
        sta     s_hi+1
        lda     f:BANK1+sfx_a,x
        sta     s_lo
        lda     f:BANK1+sfx_a+1,x
        sta     s_hi
@out:   rts
@screen:
        sbc     #UI_TICK
        cmp     #UI_LAST
        bcs     @out
        adc     #SND_ROLL
        asl
        tax
        lda     f:BANK1+sfx_a,x
        sta     s_lo+2
        lda     f:BANK1+sfx_a+1,x
        sta     s_hi+2
        lda     #0
        sta     s_left+2
        rts
.endproc

; void snd_tick(void): a sixtieth has passed
.proc   _snd_tick
        ldy     #VOICES-1
@voice: lda     s_hi,y
        beq     @next
        lda     s_left,y
        beq     @load
        tyx
        dec     s_left,x
        beq     @load
        lda     v_dvol,y        ; the volume on, from 0 to 255
        bmi     @down
        clc
        adc     v_vol,y
        bcc     @vol
        lda     #$FF
        bra     @vol
@down:  clc
        adc     v_vol,y
        bcs     @vol
        lda     #0
@vol:   sta     v_vol,y
        lda     v_flo,y
        clc
        adc     v_dlo,y
        sta     v_flo,y
        lda     v_fhi,y
        adc     v_dhi,y
        sta     v_fhi,y
        jsr     sounds
@next:  dey
        bpl     @voice
        rts
@load:  jsr     load
        bra     @next
.endproc

; voice Y's volume and frequency to the chip
sounds: tya
        tax
        lda     v_flo,y
        jsr     put
        txa
        ora     #$20
        tax
        lda     v_fhi,y
        jsr     put
        tya
        ora     #$40
        tax
        lda     v_vol,y
        jmp     put

; voice Y's next step begins
load:   lda     s_lo,y
        sta     sptr
        lda     s_hi,y
        sta     sptr+1
        sty     voice
        cpy     #TUNE
        bcc     @step
        jmp     note
@step:  ldy     #0
        lda     [sptr],y
        cmp     #ENDS
        bne     :+
        ldy     voice
        jmp     hush
:       ldx     voice
        pha
        iny
        lda     [sptr],y
        sta     v_vol,x
        iny
        lda     [sptr],y
        sta     v_dvol,x
        iny
        lda     [sptr],y
        sta     v_flo,x
        iny
        lda     [sptr],y
        sta     v_fhi,x
        iny
        lda     [sptr],y
        sta     v_dlo,x
        iny
        lda     [sptr],y
        sta     v_dhi,x
        iny
        lda     [sptr],y
        sta     s_left,x
        lda     #STEP
begin:  clc                     ; A bytes on, for the next; the wave on the stack
        adc     sptr
        sta     s_lo,x
        lda     sptr+1
        adc     #0
        sta     s_hi,x
        ldy     voice
        tya
        ora     #$A0            ; (halted while it changes: it begins at its start)
        tax
        lda     #1
        jsr     put
        jsr     sounds
        pla
        cmp     #NOISE
        php
        pha
        tya
        ora     #$80
        tax
        pla
        jsr     put             ; the wave's page: its number,
        tya
        ora     #$C0
        tax
        lda     #0              ; 256 bytes
        plp
        bne     :+
        tya
        ora     #$80
        tax
        lda     #NPAGE          ; ...or the noise's 2K, a byte at the same pace
        jsr     put
        tya
        ora     #$C0
        tax
        lda     #$1B
:       jsr     put
        tya
        ora     #$A0
        tax
        lda     #0              ; running
        jmp     put

; one of the tune's: an instrument, a note, how long
note:   ldy     #0
        lda     [sptr],y
        cmp     #ENDS
        bne     :+
        lda     voice           ; round to its start
        sec
        sbc     #TUNE
        asl
        tax
        lda     f:BANK1+tune_at,x
        sta     sptr
        lda     f:BANK1+tune_at+1,x
        sta     sptr+1
        lda     [sptr],y
:       asl
        asl
        asl
        tax                     ; the instrument: wave, volume, its gain, the pitch's
        lda     f:BANK1+tune_inst+1,x
        sta     keep
        lda     f:BANK1+tune_inst+2,x
        sta     keep+1
        lda     f:BANK1+tune_inst+3,x
        sta     keep+2
        lda     f:BANK1+tune_inst+4,x
        pha
        lda     f:BANK1+tune_inst,x
        ldx     voice
        sta     v_vol,x         ; (the wave, a moment)
        pla
        sta     v_dhi,x
        lda     keep+2
        sta     v_dlo,x
        lda     keep+1
        sta     v_dvol,x
        lda     v_vol,x
        pha
        lda     keep
        sta     v_vol,x
        ldy     #2
        lda     [sptr],y
        sta     s_left,x
        dey
        lda     [sptr],y
        asl
        tax
        lda     f:BANK1+tune_freq,x
        pha
        lda     f:BANK1+tune_freq+1,x
        ldx     voice
        sta     v_fhi,x
        pla
        sta     v_flo,x
        lda     #3
        jmp     begin
