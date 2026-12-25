; sound.asm -- FujiNet Golf's sounds on the ZX Spectrum (sound.h): the cues
; and the title's tune (gen/zxspectrum/snd.inc, from tools/zx/mksnd.py).
;
; Two slots, as on every machine: 0 the shot's sounds, 1 the screens'. A
; step is a tone, a noise or both, how loud, and how long in sixtieths.
;
; With an AY-3-8912 (every 128K, +2, +2A, +3, or a 48K's interface at FFFDh
; and BFFDh: found at start-up by reading a register back) slot 0 is channel
; A, slot 1 channel B, and the tune is A (its melody) and C (its bass, the
; drums): the interrupt writes the chip once a frame.
;
; With none (a bare 48K) the beeper: a cue is a burst every frame, inside
; the interrupt, at its step's pitch and as long as it is loud (at most two
; fifths of the frame), so nothing waits for it. The tune is played by the
; title's own waiting (_snd_idle): two square waves at once, taking turns at
; the speaker 30000 times a second. The interrupt stops them for a part of
; each frame, but not their clock: it says where in its cycle each wave is
; at a frame's start, or their pitch would slide to the frames' own.
;
;   void snd_init(void)                     silence; is there an AY?
;   void snd_cue(uint8_t id, uint8_t size)  SND_*, UI_* (UI_GO ends the tune)
;   void snd_stop(void)                     silence
;   void snd_tune(void)                     the title's tune, till snd_stop or UI_GO
;   void snd_idle(void)                     wait here for the next frame, playing it
;   snd_frame                               once a frame, from the interrupt (isr.asm)

        SECTION code_user

        PUBLIC  _snd_init, _snd_cue, _snd_stop, _snd_tune, _snd_idle, snd_frame
        PUBLIC  _zx_ay, _snd_said
        EXTERN  zx_fifth, _vbi_count

        INCLUDE "snd.inc"

        defc    AY_REG = $FFFD
        defc    AY_DATA = $BFFD
        defc    ULA = $FE
        defc    SPEAKER = $10
        defc    UI_FIRST = $40          ; (sound.h: UI_TICK)
        defc    UI_GO = $42
        defc    NOISE = 7               ; a voice's bits: a noise,
        defc    TONE = 6                ;  a tone

        defc    S_ON = 0                ; a slot: playing,
        defc    S_LEFT = 1              ;  sixtieths left of its step,
        defc    S_NEXT = 2              ;  its next step,
        defc    S_VOICE = 4             ;  and its voice: bits and volume, period, noise
        defc    S_SIZE = 8

_snd_init:
        xor     a
        ld      (_zx_ay),a
        ld      e,$A5                   ; register 0 reads back what is written, twice?
        call    ay_put
        ld      b,AY_REG / 256
        in      a,(c)
        cp      $A5
        jr      nz,_snd_stop
        xor     a
        ld      e,$5A
        call    ay_put
        ld      b,AY_REG / 256
        in      a,(c)
        cp      $5A
        jr      nz,_snd_stop
        ld      a,7
        out     (c),a
        in      a,(c)
        and     $C0                     ; (the mixer's two port bits stay as they are)
        ld      (ay_ports),a
        ld      a,1
        ld      (_zx_ay),a

_snd_stop:
        xor     a
        ld      (tu_on),a
        ld      (sn_shots + S_ON),a
        ld      (sn_shots + S_VOICE),a
        ld      (sn_screens + S_ON),a
        ld      (sn_screens + S_VOICE),a
        ld      (tu_lead),a
        ld      (tu_low),a
        ret

_snd_cue:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        ld      (_snd_said),a
        cp      UI_GO
        jr      nz,sc_which
        push    af                      ; (the title is over)
        ld      a,(tu_on)
        or      a
        call    nz,_snd_stop
        pop     af
sc_which:
        cp      UI_FIRST
        jr      c,sc_shot
        sub     UI_FIRST
        cp      SN_UI_N
        ret     nc
        ld      hl,sn_ui
        ld      de,sn_screens
        jr      sc_set
sc_shot:
        cp      SN_SHOT_N
        ret     nc
        ld      hl,sn_shot
        ld      de,sn_shots
sc_set: add     a,a
        ld      c,a
        ld      b,0
        add     hl,bc
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        ld      a,b
        or      c
        ret     z
        ex      de,hl
        ld      (hl),0                  ; off: the interrupt leaves it alone meanwhile
        push    hl
        inc     hl
        ld      (hl),0
        inc     hl
        ld      (hl),c
        inc     hl
        ld      (hl),b
        pop     hl
        ld      (hl),1
        ret

_snd_tune:
        call    _snd_stop
        call    tu_start
        ld      a,1
        ld      (tu_on),a
        ret

; ---- a frame ------------------------------------------------------------------

snd_frame:
        ld      a,(tu_on)
        or      a
        jr      z,sf_slots
        ld      hl,(tu_lead_wave)
        ld      de,(tu_lead_frame)
        add     hl,de
        ld      (tu_lead_wave),hl
        ld      hl,(tu_low_wave)
        ld      de,(tu_low_frame)
        add     hl,de
        ld      (tu_low_wave),hl
        call    tu_step
        ld      a,(zx_fifth)            ; (the fifth frame is two sixtieths)
        cp      5
        call    z,tu_step
sf_slots:
        ld      ix,sn_shots
        call    sl_step
        ld      ix,sn_screens
        call    sl_step
        ld      a,(_zx_ay)
        or      a
        jp      z,beep
        ld      a,$3F                   ; the AY: the mixer all off, then each voice's bits
        ld      (ay_mix),a
        ld      hl,tu_low
        ld      d,2
        call    ay_voice
        ld      hl,sn_screens + S_VOICE
        ld      d,1
        call    ay_voice
        ld      hl,tu_lead
        ld      a,(tu_on)
        or      a
        jr      nz,sf_first
        ld      hl,sn_shots + S_VOICE
sf_first:
        ld      d,0
        call    ay_voice
        ld      a,(ay_ports)
        ld      e,a
        ld      a,(ay_mix)
        or      e
        ld      e,a
        ld      a,7
        ; fall into ay_put

; ay_put: register A = E (keeps A, D, HL)
ay_put: ld      bc,AY_REG
        out     (c),a
        ld      b,AY_DATA / 256
        out     (c),e
        ret

; ay_voice: voice HL on channel D
ay_voice:
        ld      a,(hl)
        and     15
        ld      e,a
        ld      a,(hl)
        and     $C0
        jr      nz,av_loud
        ld      e,a
av_loud:
        ld      a,d
        add     a,8
        call    ay_put
        inc     e
        dec     e
        ret     z
        ld      b,(hl)
        inc     hl
        push    bc
        bit     TONE,b
        jr      z,av_noise
        ld      e,(hl)
        ld      a,d
        add     a,a
        call    ay_put
        inc     hl
        ld      e,(hl)
        dec     hl
        inc     a
        call    ay_put
        ld      e,$FE                   ; (the tone's bit of the mixer: 1 << D)
        call    ay_open
av_noise:
        pop     bc
        bit     NOISE,b
        ret     z
        inc     hl
        inc     hl
        ld      e,(hl)
        ld      a,6
        call    ay_put
        ld      e,$F7                   ; (the noise's: 8 << D)
ay_open:
        ld      a,d
        or      a
        jr      z,ao_done
        ld      b,a
ao_shift:
        rlc     e
        djnz    ao_shift
ao_done:
        ld      a,(ay_mix)
        and     e
        ld      (ay_mix),a
        ret

; sl_step: slot IX: its step's time, or its next step
sl_step:
        ld      a,(ix+S_ON)
        or      a
        ret     z
        ld      a,(ix+S_LEFT)
        or      a
        jr      z,ss_next
        dec     a
        ld      (ix+S_LEFT),a
        jr      z,ss_next
        dec     a                       ; (the fifth frame's other sixtieth: never a step's last)
        ret     z
        ld      a,(zx_fifth)
        cp      5
        ret     nz
        dec     (ix+S_LEFT)
        ret
ss_next:
        ld      l,(ix+S_NEXT)
        ld      h,(ix+S_NEXT+1)
        ld      a,(hl)
        ld      (ix+S_VOICE),a
        or      a
        jr      nz,ss_take
        ld      (ix+S_ON),a             ; (it is over)
        ret
ss_take:
        ld      c,a
        inc     hl
        ld      a,(hl)
        ld      (ix+S_VOICE+1),a
        inc     hl
        ld      a,(hl)
        and     15
        ld      (ix+S_VOICE+2),a
        ld      a,(hl)
        rrca
        rrca
        rrca
        rrca
        and     15
        ld      (ix+S_LEFT),a
        inc     hl
        bit     NOISE,c
        jr      z,ss_keep
        ld      a,(hl)
        ld      (ix+S_VOICE+3),a
        inc     hl
ss_keep:
        ld      (ix+S_NEXT),l
        ld      (ix+S_NEXT+1),h
        ret

; ---- the tune: a sixtieth of it --------------------------------------------------

tu_start:
        ld      hl,tu_melody
        ld      (tu_lead_at),hl
        ld      hl,tu_bass
        ld      (tu_low_at),hl
        xor     a
        ld      (tu_lead_left),a
        ld      (tu_low_left),a
        ret

tu_step:
        ld      a,(tu_lead_left)
        or      a
        jr      nz,tl_on
        ld      hl,(tu_lead_at)
        ld      a,(hl)
        or      a
        jr      nz,tl_take
        call    tu_start                ; round it goes, both voices at once
        jr      tu_step
tl_take:
        inc     hl
        ld      (tu_lead_at),hl
        ld      c,a
        rrca                            ; the rows, eight sixtieths each
        rrca
        and     $38
        ld      (tu_lead_left),a
        ld      a,c
        and     31
        cp      TU_HOLD
        jr      z,tl_on
        ld      hl,tu_lead_age
        ld      (hl),0
        ld      hl,tu_lead
        ld      de,tu_lead_add
        call    tu_note
tl_on:  ld      hl,tu_lead_age          ; louder at first
        ld      a,(hl)
        inc     (hl)
        jr      nz,tl_young
        dec     (hl)
tl_young:
        srl     a
        cp      5
        jr      c,tl_soft
        ld      a,5
tl_soft:
        cpl
        add     a,14                    ; (13 less that)
        ld      hl,tu_lead
        call    tu_loud
        ld      hl,tu_lead_left         ; and a gap before the next note, unless it is held on
        dec     (hl)
        jr      nz,tu_two
        ld      hl,(tu_lead_at)
        ld      a,(hl)
        and     31
        cp      TU_HOLD
        jr      z,tu_two
        xor     a
        ld      (tu_lead),a
        ld      hl,0
        ld      (tu_lead_add),hl

; the bass and the drums
tu_two: ld      a,(tu_low_left)
        or      a
        jr      nz,tb_on
        ld      hl,(tu_low_at)
        ld      a,(hl)
        inc     hl
        ld      (tu_low_at),hl
        ld      (tu_beat),a
        ld      a,TU_BASS
        ld      (tu_low_left),a
        xor     a
        ld      (tu_low_age),a
tb_on:  ld      hl,tu_low_left
        dec     (hl)
        ld      hl,tu_low_age
        ld      b,(hl)                  ; B: how old the beat is
        inc     (hl)
        ld      a,(tu_beat)
        ld      c,a
        ld      a,b
        cp      2
        jr      nc,tb_note
        bit     7,c
        jr      nz,tb_kick
        bit     6,c
        jr      nz,tb_hat
tb_note:
        jr      z,tb_begin              ; (after the drum, or a beat's first)
        ld      a,b
        or      a
        jr      nz,tb_hold
tb_begin:
        ld      a,c
        and     31
        ld      hl,tu_low
        ld      de,tu_low_add
        push    bc
        call    tu_note
        pop     bc
tb_hold:
        ld      a,b
        srl     a
        cp      6
        jr      c,tb_soft
        ld      a,6
tb_soft:
        cpl
        add     a,13                    ; (12 less that)
        ld      hl,tu_low
        jp      tu_loud
tb_kick:
        ld      hl,TU_KICK_AY1
        ld      de,TU_KICK_ADD1
        ld      bc,TU_KICK_FRAME1
        or      a
        jr      z,tb_drum
        ld      hl,TU_KICK_AY2
        ld      de,TU_KICK_ADD2
        ld      bc,TU_KICK_FRAME2
tb_drum:
        ld      (tu_low + 1),hl
        ld      (tu_low_add),de
        ld      (tu_low_frame),bc
        ld      a,$40 | 14
        ld      (tu_low),a
        ret
tb_hat: ld      e,$80 | 10
        or      a
        jr      z,tb_hiss
        ld      e,$80 | 6
tb_hiss:
        ld      hl,tu_low
        ld      (hl),e
        ld      hl,tu_low + 3
        ld      (hl),3
        ld      hl,0
        ld      (tu_low_add),hl
        ret

; tu_loud: voice HL as loud as A, if it sounds
tu_loud:
        bit     TONE,(hl)
        ret     z
        or      $40
        ld      (hl),a
        ret

; tu_note: note A (0: silence) in voice HL, its step for the beeper at DE
tu_note:
        or      a
        jr      z,tn_none
        ld      (hl),$40 | 12
        inc     hl
        push    de
        push    hl
        dec     a
        add     a,a
        ld      l,a
        add     a,a
        add     a,l
        ld      l,a
        ld      h,0
        ld      de,tu_notes             ; (six bytes each)
        add     hl,de
        pop     de
        ldi
        ldi
        pop     de
        ldi
        ldi
        ldi
        ldi
        ret
tn_none:
        ld      (hl),a
        ld      (de),a
        inc     de
        ld      (de),a
        ret

; ---- the beeper ----------------------------------------------------------------

; beep: this frame's burst: the shot's voice, or the screens', whichever is
; louder; or the tune's hat
beep:   ld      a,(tu_on)
        or      a
        jr      z,bp_cues
        ld      hl,tu_low
        bit     NOISE,(hl)
        ret     z
        ld      (hl),$80 | 2            ; (short: the melody goes on)
        jr      bp_voice
bp_cues:
        ld      hl,sn_shots + S_VOICE
        ld      a,(sn_screens + S_VOICE)
        and     15
        ld      e,a
        ld      a,(hl)
        and     15
        cp      e
        jr      nc,bp_voice
        ld      hl,sn_screens + S_VOICE
bp_voice:
        ld      a,(hl)
        and     15
        ret     z
        ld      b,a
        bit     NOISE,(hl)
        jr      nz,bp_noise
        ; a tone: half its cycle is period / 2 turns of 32 T-states
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        srl     d
        rr      e
        ld      a,d
        or      e
        jr      nz,bt_long
        inc     e
bt_long:
        ld      h,b                     ; HL: the burst, 64 turns for each step of volume
        ld      l,0
        srl     h
        rr      l
        srl     h
        rr      l
        ld      c,0
bt_half:
        ld      a,c
        xor     SPEAKER
        ld      c,a
        out     (ULA),a
        push    de
bt_turn:
        dec     de
        ld      a,d
        or      e
        nop
        nop
        jp      nz,bt_turn
        pop     de
        or      a
        sbc     hl,de
        jr      nc,bt_half
        ret
bp_noise:
        inc     hl
        inc     hl
        inc     hl
        ld      c,(hl)                  ; C: its period
        ld      d,b                     ; DE: the burst
        ld      e,0
        srl     d
        rr      e
        ld      hl,(bn_seed)
bn_bit: add     hl,hl
        jr      nc,bn_put
        ld      a,l
        xor     $2D
        ld      l,a
bn_put: ld      a,h
        and     SPEAKER
        out     (ULA),a
        ld      b,c
bn_turn:
        djnz    bn_turn
        ld      a,e
        sub     c
        ld      e,a
        jr      nc,bn_more
        dec     d
bn_more:
        sub     5
        ld      e,a
        jr      nc,bn_next
        dec     d
bn_next:
        bit     7,d
        jr      z,bn_bit
        ld      (bn_seed),hl
        ret

_snd_idle:
        ld      a,(_vbi_count)
        ld      c,a
        ld      a,(_zx_ay)
        or      a
        ret     nz
        ld      a,(tu_on)
        or      a
        ret     z
        ld      hl,(tu_lead_wave)
        ld      de,(tu_lead_add)
        exx
        ld      hl,(tu_low_wave)
        ld      de,(tu_low_add)
        exx
        ld      a,(_vbi_count)
        cp      c
        ret     nz                      ; (a frame fell between)
tu_loop:                                ; 117 T-states, the ULA's waits apart
        exx
        add     hl,de
        ld      a,h
        rla
        sbc     a,a
        and     SPEAKER
        out     (ULA),a
        exx
        add     hl,de
        ld      a,h
        rla
        sbc     a,a
        and     SPEAKER
        out     (ULA),a
        ld      a,(_vbi_count)
        cp      c
        jp      z,tu_loop
        ret

        SECTION data_user
bn_seed:        defw    $A53C

        SECTION bss_user
_zx_ay:         defs    1               ; there is an AY
_snd_said:      defs    1               ; the last cue (for the rigs)
ay_ports:       defs    1
ay_mix:         defs    1
sn_shots:       defs    S_SIZE
sn_screens:     defs    S_SIZE
tu_on:          defs    1
tu_lead:        defs    4               ; the melody's voice, as a slot's
tu_lead_add:    defs    2               ; ...for the beeper: what a turn adds,
tu_lead_frame:  defs    2               ;  what a frame does (it is next: tu_note)
tu_lead_wave:   defs    2               ;  and where it is at a frame's start
tu_lead_at:     defs    2
tu_lead_left:   defs    1
tu_lead_age:    defs    1
tu_low:         defs    4               ; the bass and the drums'
tu_low_add:     defs    2
tu_low_frame:   defs    2
tu_low_wave:    defs    2
tu_low_at:      defs    2
tu_low_left:    defs    1
tu_low_age:     defs    1
tu_beat:        defs    1
