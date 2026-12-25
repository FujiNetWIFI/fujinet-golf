;
; snd.s -- the NES's sound (sound.h) on the 2A03: the cues and the title's
; tune (gen/nes/snddata.s: tools/nes/mksnd.py), a jiffy at a time.
;
; What C asks only goes into a few bytes; the NMI does the rest: crt0.s
; calls nmi_hook (snd_nmi) after the picture chip's work, and as many
; jiffies are played as frame_count has gone on (a 50 Hz console's fifth
; frame is two). The player and its data are in bank 6: snd_nmi puts it in
; R6 and the game's bank back after.
;
; A cue has the second pulse, the triangle and the noise channel. The tune
; has the first pulse for its melody, the second for its echo, the triangle
; for the bass and the kick's thump, the noise for the drums; a cue that
; comes while it plays takes its channels for as long as it lasts.
;
        .export tune_req, _snd_init, _snd_cue, _snd_stop, _snd_tune
        .import popa
        .import _frame_count, _nmi_hook
        .importzp _mmc3_sel, _r6_bank, _nes_region
        .import sn_shot, sn_ui, tu_melody, tu_bass, tu_lo, tu_hi, tu_palo, tu_pahi
        .import tu_lolo, tu_lohi, tu_lopalo, tu_lopahi, TU_BEATS
        .importzp TU_TEMPO, SN_SHOTS, SN_SCREENS

SND_BANK = 6
UI_TICK  = $40
UI_GO    = $42
NOISE_NONE = $30
ECHO     = 13                   ; jiffies behind the melody
HOLD     = 31

        .segment "ZEROPAGE"
sptr:   .res 2                  ; the player's (the NMI's)

        .segment "SNDBSS"
want:   .res 1                  ; the next cue's id + 1 (0: none asked for)
quiet:  .res 1                  ; silence asked for
tune_req: .res 1
last:   .res 1                  ; frame_count when last played
jifs:   .res 1
sc_ptr: .res 2                  ; the cue's next step (high 0: none)
sc_left: .res 1
sc_has: .res 1                  ; what its step sounds on: byte 0's bits
; what the channels are to have, then what the pulses' high timer bytes
; have (a write starts the wave again: a click)
p1_vol: .res 1
p1_lo:  .res 1
p1_hi:  .res 1
p2_vol: .res 1
p2_lo:  .res 1
p2_hi:  .res 1
tr_on:  .res 1
tr_lo:  .res 1
tr_hi:  .res 1
nz_vol: .res 1
nz_rate: .res 1
had_p1: .res 1
had_p2: .res 1
had_tr: .res 1
; the tune
tu_on:  .res 1
tu_tick: .res 1                 ; the jiffy in its row
tu_half: .res 1                 ; the row of a beat's two
tu_mel: .res 1                  ; the melody's next event
tu_rows: .res 1                 ; rows left of the one that sounds
tu_note: .res 1
tu_age: .res 1                  ; its jiffies so far
tu_beat: .res 1                 ; the bass's next
tu_low: .res 1                  ; its note
tu_drum: .res 1
tu_bage: .res 1
ring:   .res 16                 ; the melody's last sixteen jiffies' notes
ring_at: .res 1

        .segment "CODE"

; void snd_init(void)
_snd_init:
        lda     #$0F            ; pulses, triangle, noise
        sta     $4015
        lda     #$08            ; no sweeps
        sta     $4001
        sta     $4005
        lda     #$30            ; volume 0, the length counters held
        sta     $4000
        sta     $4004
        sta     $400C
        lda     #$80            ; the triangle off
        sta     $4008
        lda     #$F8            ; the length counters loaded (held from now on)
        sta     $4003
        sta     $4007
        sta     $400B
        sta     $400F
        lda     _frame_count
        sta     last
        lda     #<snd_nmi
        sta     _nmi_hook
        lda     #>snd_nmi       ; (the high byte last: the NMI looks at it)
        sta     _nmi_hook+1
        rts

; void __fastcall__ snd_cue(uint8_t id, uint8_t size): SND_* or UI_*
_snd_cue:
        jsr     popa
        clc
        adc     #1
        sta     want
        rts

; void snd_stop(void)
_snd_stop:
        lda     #1
        sta     quiet
        rts

; void snd_tune(void): the title's tune, till UI_GO or snd_stop
_snd_tune:
        lda     #1
        sta     tune_req
        rts

; the NMI's hook (crt0.s keeps A, X, Y)
snd_nmi:
        lda     #6
        sta     $8000
        lda     #SND_BANK
        sta     $8001
        jsr     player
        lda     #6
        sta     $8000
        lda     _r6_bank
        sta     $8001
        lda     _mmc3_sel
        sta     $8000
        rts

        .segment "SOUND"

player: lda     quiet
        beq     @tq
        lda     #0
        sta     quiet
        sta     sc_ptr+1
        sta     tu_on
@tq:    lda     tune_req
        beq     @cq
        jsr     tu_start
@cq:    lda     want
        beq     @j
        jsr     cue_start
@j:     lda     _frame_count    ; a turn a jiffy (four at most: a long stop)
        tax
        sec
        sbc     last
        stx     last
        beq     @out
        cmp     #5
        bcc     @n
        lda     #4
@n:     sta     jifs
@turn:  jsr     jiffy
        dec     jifs
        bne     @turn
        jmp     apu
@out:   rts

cue_start:
        sec
        sbc     #1
        ldx     #0
        stx     want
        cmp     #UI_GO          ; (the title is over)
        bne     @a
        stx     tu_on
@a:     cmp     #UI_TICK
        bcs     @ui
        cmp     #SN_SHOTS
        bcs     @no
        asl     a
        tay
        lda     sn_shot,y
        ldx     sn_shot+1,y
        jmp     @set
@ui:    sbc     #UI_TICK
        cmp     #SN_SCREENS
        bcs     @no
        asl     a
        tay
        lda     sn_ui,y
        ldx     sn_ui+1,y
@set:   cpx     #0              ; (one with no sound leaves the last alone)
        beq     @no
        sta     sc_ptr
        stx     sc_ptr+1
        lda     #1
        sta     sc_left
@no:    rts

; a jiffy: what each channel is to have
jiffy:  lda     #$30
        sta     p1_vol
        sta     p2_vol
        sta     nz_vol
        lda     #0
        sta     tr_on
        lda     tu_on
        beq     @cue
        jsr     tu_jiffy
@cue:   lda     sc_ptr+1
        beq     @x
        dec     sc_left
        bne     @same
        jsr     sc_step
        lda     sc_ptr+1
        beq     @x
@same:  bit     sc_has          ; its channels over the tune's
        bpl     @t
        lda     sc_p2
        sta     p2_vol
        lda     sc_p2+1
        sta     p2_lo
        lda     sc_p2+2
        sta     p2_hi
@t:     bvc     @l
        lda     sc_nz
        sta     nz_vol
        lda     sc_nz+1
        sta     nz_rate
@l:     lda     sc_has
        and     #$20
        beq     @x
        lda     sc_tr
        sta     tr_lo
        lda     sc_tr+1
        sta     tr_hi
        lda     #1
        sta     tr_on
@x:     rts

        .segment "SNDBSS"
sc_p2:  .res 3
sc_nz:  .res 2
sc_tr:  .res 2
        .segment "SOUND"

sc_step:
        lda     sc_ptr
        sta     sptr
        lda     sc_ptr+1
        sta     sptr+1
        ldy     #0
        lda     (sptr),y
        bne     @on
        sta     sc_ptr+1        ; the end
        rts
@on:    sta     sc_has
        and     #31
        sta     sc_left
        iny
        bit     sc_has
        bpl     @n
        ldx     #0
@p:     lda     (sptr),y
        sta     sc_p2,x
        iny
        inx
        cpx     #3
        bne     @p
@n:     bit     sc_has
        bvc     @l
        lda     (sptr),y
        sta     sc_nz
        iny
        lda     (sptr),y
        sta     sc_nz+1
        iny
@l:     lda     sc_has
        and     #$20
        beq     @e
        lda     (sptr),y
        sta     sc_tr
        iny
        lda     (sptr),y
        sta     sc_tr+1
        iny
@e:     tya
        clc
        adc     sc_ptr
        sta     sc_ptr
        bcc     @x
        inc     sc_ptr+1
@x:     rts

; ---- the tune ----------------------------------------------------------------

tu_start:
        lda     #0
        sta     tune_req
        sta     tu_tick
        sta     tu_half
        sta     tu_mel
        sta     tu_note
        sta     tu_beat
        sta     tu_low
        sta     tu_drum
        sta     ring_at
        ldx     #15
@z:     sta     ring,x
        dex
        bpl     @z
        lda     #1
        sta     tu_rows
        sta     tu_on
        rts

tu_jiffy:
        lda     tu_tick
        bne     @play
        dec     tu_rows         ; a row begins: the melody's next, if it is due
        bne     @bass
@mel:   ldx     tu_mel
        lda     tu_melody,x
        bne     @ev
        sta     tu_mel
        beq     @mel
@ev:    inc     tu_mel
        tay
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     tu_rows
        tya
        and     #31
        cmp     #HOLD
        beq     @bass
        sta     tu_note
        lda     #0
        sta     tu_age
@bass:  lda     tu_half         ; and every other one the bass
        eor     #1
        sta     tu_half
        beq     @play
        ldx     tu_beat
        lda     tu_bass,x
        tay
        and     #$C0
        sta     tu_drum
        tya
        and     #31
        sta     tu_low
        lda     #0
        sta     tu_bage
        inx
        cpx     #<TU_BEATS
        bne     @b
        ldx     #0
@b:     stx     tu_beat
@play:  ldx     tu_note         ; the melody: loud, then dying away
        ldy     ring_at
        txa
        sta     ring,y
        beq     @echo
        lda     tu_age
        lsr     a
        lsr     a
        cmp     #7
        bcc     @v
        lda     #7
@v:     eor     #$FF
        sec
        adc     #$70 + 11       ; a quarter's width, 11 to 4
        sta     p1_vol
        jsr     note
        sta     p1_lo
        sty     p1_hi
@echo:  lda     ring_at         ; the echo: what it was a while ago
        sec
        sbc     #ECHO
        and     #15
        tay
        ldx     ring,y
        beq     @low
        lda     #$B0 + 3
        sta     p2_vol
        jsr     note
        sta     p2_lo
        sty     p2_hi
@low:   ldy     tu_bage
        bit     tu_drum
        bpl     @hat
        cpy     #3              ; the kick: the triangle falls, a dull knock
        bcs     @bs
        lda     kick_lo,y
        sta     tr_lo
        lda     kick_hi,y
        sta     tr_hi
        lda     kick_nz,y
        sta     nz_vol
        lda     #12
        sta     nz_rate
        bne     @tron
@hat:   bvc     @bs
        cpy     #3
        bcs     @bs
        lda     hat_nz,y
        sta     nz_vol
        lda     #1
        sta     nz_rate
@bs:    ldx     tu_low          ; the bass, a little apart
        beq     @on
        cpy     #13
        bcs     @on
        lda     _nes_region
        cmp     #1
        beq     @bp
        lda     tu_lolo,x
        ldy     tu_lohi,x
        jmp     @bn
@bp:    lda     tu_lopalo,x
        ldy     tu_lopahi,x
@bn:    sta     tr_lo
        sty     tr_hi
@tron:  lda     #1
        sta     tr_on
@on:    inc     tu_age
        bne     @a
        dec     tu_age
@a:     inc     tu_bage
        lda     ring_at
        clc
        adc     #1
        and     #15
        sta     ring_at
        ldx     tu_tick
        inx
        cpx     #TU_TEMPO
        bne     @t
        ldx     #0
@t:     stx     tu_tick
        rts

; note X's timer for a pulse: A low, Y high
note:   lda     _nes_region
        cmp     #1
        beq     @p
        lda     tu_lo,x
        ldy     tu_hi,x
        rts
@p:     lda     tu_palo,x
        ldy     tu_pahi,x
        rts

kick_lo: .byte  <350, <500, <720        ; 160, 112, 78 Hz
kick_hi: .byte  >350, >500, >720
kick_nz: .byte  $37, $33, $30
hat_nz:  .byte  $35, $33, $31

; ---- the chip ----------------------------------------------------------------

apu:    lda     p1_vol
        sta     $4000
        lda     p1_lo
        sta     $4002
        lda     p1_vol          ; (a silent one's high byte can wait)
        and     #15
        beq     @2
        lda     p1_hi
        cmp     had_p1
        beq     @2
        sta     had_p1
        ora     #$F8
        sta     $4003
@2:     lda     p2_vol
        sta     $4004
        lda     p2_lo
        sta     $4006
        lda     p2_vol
        and     #15
        beq     @n
        lda     p2_hi
        cmp     had_p2
        beq     @n
        sta     had_p2
        ora     #$F8
        sta     $4007
@n:     lda     nz_vol
        sta     $400C
        lda     nz_rate
        sta     $400E
        lda     tr_on
        bne     @t
        lda     had_tr
        beq     @x
        lda     #0
        sta     had_tr
        lda     #$80            ; the counter loaded with 0: quiet
        sta     $4008
        lda     tr_hi
        ora     #$F8
        sta     $400B
@x:     rts
@t:     lda     #$FF
        sta     $4008
        lda     tr_lo
        sta     $400A
        lda     tr_hi
        clc
        adc     #1              ; (0: it was off, and needs the write)
        cmp     had_tr
        beq     @x
        sta     had_tr
        lda     tr_hi
        ora     #$F8
        sta     $400B
        rts
