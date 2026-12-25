; mus.asm -- the Master System's sound: sound.h for the client's C (the cues
; are src/sn76489/snd.asm's, as the Adam's, at this console's port), and
; the title's tune, a jiffy at a time from the frame's interrupt out of a ROM
; bank (tools/sms/mktune.py's streams).
;
; With a YM2413 (a Japanese console, a Mark III's FM unit: found at start-up,
; port F2h keeps what is written to it) the tune is the FM stream; else the
; PSG's. Any cue ends it: the title has none but the one that leaves it.

        SECTION code_user

        PUBLIC  mus_frame, _snd_init, _snd_cue, _snd_stop, _snd_tune, _fm_on
        EXTERN  snd_init, snd_cue, snd_stop, _nmi_pal

        defc    MUS_BANK = 3
        defc    MP_CTL = $FFFC
        defc    MP_SLOT2 = $FFFF
        defc    SN = $7F
        defc    FM_ADDR = $F0
        defc    FM_DATA = $F1
        defc    FM_CTL = $F2

; void snd_init(void)
_snd_init:
        di
        call    snd_init
        xor     a
        ld      (tu_on),a
        ld      (_fm_on),a
        ld      b,3                     ; a YM2413? what is written comes back
si_look:
        ld      a,b
        out     (FM_CTL),a
        in      a,(FM_CTL)
        and     3
        cp      b
        jr      nz,si_none              ; (an export console: the pad's port)
        dec     b
        jp      p,si_look
        ld      a,1
        ld      (_fm_on),a
        ld      a,3                     ; both chips heard
        out     (FM_CTL),a
        call    fm_quiet
si_none:
        ei
        ret

; void snd_cue(uint8_t id, uint8_t size)
_snd_cue:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        push    af
        call    tu_stop
        pop     af
        jp      snd_cue

; void snd_stop(void)
_snd_stop:
        call    tu_stop
        di
        call    snd_stop
        ei
        ret

; void snd_tune(void): from its beginning
_snd_tune:
        di
        xor     a
        ld      (tu_at+1),a             ; (no place yet)
        ld      (tu_wait),a
        inc     a
        ld      (tu_on),a
        ei
        ret

; tu_stop: the tune over, its chip quiet
tu_stop:
        ld      a,(tu_on)
        or      a
        ret     z
        di
        xor     a
        ld      (tu_on),a
        ld      a,(_fm_on)
        or      a
        call    nz,fm_quiet
        call    snd_stop
        ei
        ret

; mus_frame: a frame; a 50 Hz console's fifth is two jiffies (the interrupt
; puts slot 2 back)
mus_frame:
        ld      a,(tu_on)
        or      a
        ret     z
        xor     a
        ld      (MP_CTL),a
        ld      a,MUS_BANK
        ld      (MP_SLOT2),a
        ld      a,(_nmi_pal)
        or      a
        jr      z,mu_jiffy
        ld      hl,tu_five
        inc     (hl)
        ld      a,(hl)
        cp      5
        jr      c,mu_jiffy
        ld      (hl),0
        call    mu_jiffy
mu_jiffy:
        ld      a,(tu_wait)
        or      a
        jr      z,mu_go
        dec     a
        ld      (tu_wait),a
        ret
mu_go:  ld      hl,(tu_at)
        ld      a,h
        or      a
        jr      nz,mu_next
        ld      a,(_fm_on)              ; the beginning: the bank's first word or its second
        add     a,a
        ld      l,a
        ld      h,$80
mu_jump:
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
mu_next:
        ld      a,(hl)
        inc     hl
        cp      $FE
        jr      z,mu_jump
        sub     $80
        jr      nc,mu_wait
        add     a,$80
        ld      b,a
        ld      a,(_fm_on)
        or      a
        jr      nz,mu_fm
mu_psg: ld      a,(hl)
        inc     hl
        out     (SN),a
        ex      (sp),hl                 ; (32 of its clocks a write)
        ex      (sp),hl
        djnz    mu_psg
        jr      mu_next
mu_fm:  ld      c,b
        ld      a,(hl)
        inc     hl
        call    fm_out
        jr      mu_next
mu_wait:
        ld      (tu_wait),a
        ld      (tu_at),hl
        ret

; fm_out: the YM2413's register C = A (it wants 12 cycles after a number, 84
; after a value). B goes
fm_out: ld      b,a
        ld      a,c
        out     (FM_ADDR),a
        ld      a,b
        nop
        nop
        out     (FM_DATA),a
        ld      b,6
fo_l:   djnz    fo_l
        ret

; fm_quiet: every note let go, the drums too
fm_quiet:
        ld      c,$20
fq_l:   xor     a
        call    fm_out
        inc     c
        ld      a,c
        cp      $29
        jr      c,fq_l
        ld      c,$0E
        ld      a,$20
        jp      fm_out

        SECTION bss_user
_fm_on:         defs    1               ; there is a YM2413
tu_on:          defs    1               ; the tune plays
tu_at:          defs    2               ; its next event (high byte 0: from the start)
tu_wait:        defs    1
tu_five:        defs    1
