; snd.asm -- FujiNet Golf's sounds on the SN76489A (the Coleco Adam, the
; ColecoVision; port FFh): the Atari's cues (src/atari/sound.c), their
; steps made this chip's by tools/tms/mksnd.py (gen/tms/snd.inc).
;
; Two slots, as on the Atari: 0 the shot's sounds, 1 the screens'. A step
; is a tone, a buzz or a noise, how loud, and how long in sixtieths. A
; slot's tones are on its own channel (tone 1, tone 2). A buzz or a noise
; is the chip's one noise channel, clocked by tone 3 (silent itself): the
; slot that asks last has it.
;
;   snd_cue     A the cue (proto's SND_*, sound.h's UI_*). Keeps BC, DE.
;   snd_stop    silence
;   snd_init    silence, at start-up
;   snd_frame   once a frame, from the frame interrupt (src/tms9918/tms.asm)

        SECTION code_user

        PUBLIC  snd_frame, snd_cue, snd_stop, snd_init
        EXTERN  _nmi_pal

IFDEF SN_SEGA
        defc    SN = $7F                ; (the Master System's)
ELSE
        defc    SN = $FF
ENDIF
        defc    UI_FIRST = $40          ; (sound.h: UI_TICK)
        defc    S_ON = 0                ; a slot: playing,
        defc    S_LEFT = 1              ;  sixtieths left of its step,
        defc    S_PTR = 2               ;  its next step

snd_init:
snd_stop:
        xor     a
        ld      (sn_s0+S_ON),a
        ld      (sn_s1+S_ON),a
        ld      (sn_own),a
        dec     a
        ld      (sn_nctl),a
        ld      a,$9F                   ; the three tones and the noise: off
        call    sn_out
        ld      a,$BF
        call    sn_out
        ld      a,$DF
        call    sn_out
        ld      a,$FF
        ; fall into sn_out

; sn_out: A to the chip (which wants 32 of its clocks a write)
sn_out: out     (SN),a
        ex      (sp),hl
        ex      (sp),hl
        ret

snd_cue:
        cp      UI_FIRST
        jr      c,sc_shot
        sub     UI_FIRST
        cp      sn_ui_n
        ret     nc
        ld      hl,sn_ui
        push    de
        ld      de,sn_s1
        jr      sc_set
sc_shot:
        cp      sn_shot_n
        ret     nc
        ld      hl,sn_shot
        push    de
        ld      de,sn_s0
sc_set: add     a,a
        add     a,l
        ld      l,a
        jr      nc,sc_1
        inc     h
sc_1:   ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        or      h
        jr      z,sc_none
        xor     a
        ld      (de),a                  ; off: the interrupt leaves it alone meanwhile
        inc     de
        ld      (de),a
        inc     de
        ld      a,l
        ld      (de),a
        inc     de
        ld      a,h
        ld      (de),a
        dec     de
        dec     de
        dec     de
        ld      a,1
        ld      (de),a
sc_none:
        pop     de
        ret

; a frame (a 50 Hz machine: every fifth frame is two sixtieths)
snd_frame:
        ld      a,(_nmi_pal)
        or      a
        jr      z,sf_tick
        ld      hl,sn_five
        ld      a,(hl)
        or      a
        jr      nz,sf_p
        ld      a,5
sf_p:   dec     a
        ld      (hl),a
        call    z,sf_tick
sf_tick:
        ld      ix,sn_s0
        ld      c,0
        call    sf_slot
        ld      ix,sn_s1
        ld      c,1
        ; fall into sf_slot

; sf_slot: slot C (IX its state): its step's time, or its next step
sf_slot:
        ld      a,(ix+S_ON)
        or      a
        ret     z
        ld      a,(ix+S_LEFT)
        or      a
        jr      z,sf_next
        dec     a
        ld      (ix+S_LEFT),a
        ret     nz
sf_next:
        ld      l,(ix+S_PTR)
        ld      h,(ix+S_PTR+1)
        ld      a,(hl)
        cp      $FF
        jr      z,sf_end
        ld      b,a                     ; B: the kind and how loud
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)                  ; DE: the period
        inc     hl
        ld      a,(hl)
        ld      (ix+S_LEFT),a
        inc     hl
        ld      (ix+S_PTR),l
        ld      (ix+S_PTR+1),h
        ld      a,b
        and     $C0
        jr      nz,sf_noise
        call    sf_unown                ; a tone: the noise, if it was ours, off
        call    sf_chan                 ; A: this slot's channel ($80, $A0)
        push    af
        call    sf_per
        pop     af
        or      $10
        ld      l,a
        ld      a,b
        and     $0F
        or      l
        jp      sn_out
sf_noise:
        push    af
        call    sf_chan                 ; this slot's own tone: off
        or      $1F
        call    sn_out
        ld      a,$C0                   ; tone 3: the noise's clock, silent
        call    sf_per
        ld      a,$DF
        call    sn_out
        pop     af                      ; the noise's kind: written only when it changes
        cp      $80                     ; (a write starts its shift register again)
        ld      a,$E3                   ; a buzz: periodic, at tone 3's rate
        jr      nz,sf_n1
        ld      a,$E7                   ; a noise: white
sf_n1:  ld      hl,sn_nctl
        cp      (hl)
        jr      z,sf_n2
        ld      (hl),a
        call    sn_out
sf_n2:  ld      a,b
        and     $0F
        or      $F0
        call    sn_out
        ld      a,c
        inc     a
        ld      (sn_own),a
        ret
sf_end: ld      (ix+S_ON),0
        call    sf_unown
        call    sf_chan
        or      $1F
        jp      sn_out

; sf_chan: slot C's tone channel, as the chip names it: $80, $A0
sf_chan:
        ld      a,c
        rrca
        rrca
        rrca
        or      $80
        ret

; sf_unown: the noise off, if slot C has it
sf_unown:
        ld      a,(sn_own)
        dec     a
        cp      c
        ret     nz
        xor     a
        ld      (sn_own),a
        ld      a,$FF
        jp      sn_out

; sf_per: channel A ($80, $A0, $C0): its period DE (10 bits)
sf_per: ld      l,a
        ld      a,e
        and     $0F
        or      l
        call    sn_out
        ld      a,e
        rrca
        rrca
        rrca
        rrca
        and     $0F
        ld      l,a
        ld      a,d
        rlca
        rlca
        rlca
        rlca
        and     $30
        or      l
        jp      sn_out

        INCLUDE "snd.inc"               ; (gen/tms: the cues)

        SECTION bss_user
sn_s0:  defs    4                       ; the shot's slot
sn_s1:  defs    4                       ; the screens'
sn_own: defs    1                       ; who has the noise: 0 nobody, 1 slot 0, 2 slot 1
sn_nctl: defs   1                       ; the noise's control as last written
sn_five: defs   1
