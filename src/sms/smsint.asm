; smsint.asm -- the Master System's frame: the VDP's interrupt (IM 1:
; z88dk's crt0 reads the status and calls the handlers in raster_procs;
; sms_frame is the only one). From FujiBarrage's src/sms/smsint.asm.
;
; In a frame's blank, when they were asked for: the golfer's and the pin's
; new tiles, the sprites (sat_req); then a new picture's names (flip_req),
; which go up faster than the beam comes down to them, so a picture and
; what stands on it change in one frame. Then the clocks, the pad's Pause
; button being the crt0's, and the sound's step.
;
;   vbi_count     +1 a frame of the display (the scripts' clock)
;   frame_count   +1 a sixtieth of a second (a 50 Hz console counts every
;                 fifth frame twice)
;
; The rest of the program sets the VDP's address and streams its bytes with
; the interrupt off (vdp.asm), each burst its own, so whatever is done to
; the address here spoils nothing. The crt0 keeps AF, HL, BC and DE; this
; keeps IX, IY, the other set and what is in slot 2.

        INCLUDE "smstab.inc"

        SECTION code_user

        PUBLIC  _sms_int_init, _sms_pal_probe
        PUBLIC  _frame_count, _vbi_count, _nmi_pal, _sat_req, _flip_req, _sp_seat
        EXTERN  raster_procs
        EXTERN  sms_ram0, vw_names
        EXTERN  sat_y, sat_xt, sat_n, man_new, man_list, pin_new, pin_art, VR_TOP, VR_MAN
        EXTERN  st_art, st_shirts
        EXTERN  snd_frame, mus_frame

        defc    VDP_DATA = $BE
        defc    VDP_CTRL = $BF
        defc    MP_CTL = $FFFC
        defc    MP_SLOT2 = $FFFF
        defc    ART_BANK = 2
        defc    COMING = $8440          ; (view.asm)
        defc    VR_NAMES = $3800
        defc    VR_SAT = $3F00

_sms_int_init:
        di
        xor     a
        ld      (_sat_req),a
        ld      (_flip_req),a
        ld      (_nmi_pal),a
        ld      hl,sms_frame
        ld      (raster_procs),hl
        ld      a,5
        ld      (hz50_n),a
        ei
        ret

; 1 (in L) on a 50 Hz console: a frame there is 71364 Z80 cycles, on a
; 60 Hz one 59736, so the passes of a 25-cycle loop between two frames
; are about 2850 or 2390.
_sms_pal_probe:
        ld      hl,_vbi_count
        ld      a,(hl)
probe_w:
        cp      (hl)                    ; a frame begins
        jr      z,probe_w
        ld      a,(hl)
        ld      bc,0
probe_n:
        inc     bc                      ; 6
        cp      (hl)                    ; 7
        jr      z,probe_n               ; 12
        ld      hl,2620
        or      a
        sbc     hl,bc
        ld      l,0
        ret     nc
        inc     l
        ret

sms_frame:
        ld      hl,_vbi_count
        inc     (hl)
        push    ix
        push    iy
        ex      af,af'
        push    af
        exx
        push    bc
        push    de
        push    hl
        ld      a,(MP_CTL)              ; (the RAM's mirrors)
        ld      (sf_was),a
        ld      a,(MP_SLOT2)
        ld      (sf_was+1),a
        ld      a,(_flip_req)           ; (a picture takes its sprites with it)
        ld      hl,_sat_req
        or      (hl)
        call    nz,sprites
        ld      a,(_flip_req)
        or      a
        call    nz,flip
        ld      hl,(_frame_count)
        inc     hl
        ld      a,(_nmi_pal)
        or      a
        jr      z,sf_count
        ld      a,(hz50_n)
        dec     a
        jr      nz,sf_five
        inc     hl                      ; the fifth fiftieth: two sixtieths
        ld      a,5
sf_five:
        ld      (hz50_n),a
sf_count:
        ld      (_frame_count),hl
        call    mus_frame
        call    snd_frame
        ld      a,(sf_was+1)
        ld      (MP_SLOT2),a
        ld      a,(sf_was)
        ld      (MP_CTL),a
        pop     hl
        pop     de
        pop     bc
        exx
        pop     af
        ex      af,af'
        pop     iy
        pop     ix
        ret

; vaddr: the address DE, to write (A 40h: the chip's memory, C0h: colours)
vaddr:  ld      c,a
        ld      a,e
        out     (VDP_CTRL),a
        ld      a,d
        or      c
        out     (VDP_CTRL),a
        ret

; ---- what moves ----
sprites:
        xor     a
        ld      (_sat_req),a
        ld      (MP_CTL),a
        ld      a,ART_BANK
        ld      (MP_SLOT2),a
        ld      a,(man_new)
        or      a
        jr      z,sp_pin
        ld      b,a
        xor     a
        ld      (man_new),a
        ld      de,VR_MAN
        ld      a,$40
        call    vaddr
        ld      ix,(man_list)
sp_part:
        ld      a,(ix+0)
        inc     ix
        call    art_out
        djnz    sp_part
sp_pin: ld      a,(pin_new)
        or      a
        jr      z,sp_list
        xor     a
        ld      (pin_new),a
        ld      de,VR_TOP
        ld      a,$40
        call    vaddr
        ld      a,(pin_art)
        call    art_out
        ld      a,(pin_art+1)
        call    art_out
sp_list:
        ld      a,(_sp_seat)            ; his shirt
        and     7
        add     a,a
        ld      e,a
        ld      d,0
        ld      hl,st_shirts
        add     hl,de
        ld      de,SHIRT_INK
        ld      a,$C0
        call    vaddr
        ld      a,(hl)
        inc     hl
        out     (VDP_DATA),a
        ld      a,(hl)
        nop
        out     (VDP_DATA),a
        ld      de,VR_SAT               ; the lines and the list's end
        ld      a,$40
        call    vaddr
        ld      hl,sat_y
        ld      a,(sat_n)
        cp      64
        jr      nc,sp_full
        inc     a
sp_full:
        ld      b,a
        ld      c,VDP_DATA
        otir
        ld      a,(sat_n)
        or      a
        ret     z
        add     a,a
        ld      l,a
        ld      de,VR_SAT + 128
        ld      a,$40
        call    vaddr
        ld      b,l
        ld      hl,sat_xt
        ld      c,VDP_DATA
        otir
        ret

; art_out: the art's tile A to the chip (B kept)
art_out:
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,st_art
        add     hl,de
        ld      d,b
        ld      c,VDP_DATA
        REPT    32
        outi
        ENDR
        ld      b,d
        ret

; ---- a new picture's names ----
; (26 cycles a byte, the least the chip takes while it draws: the beam may be
; on by the time the last go)
flip:   xor     a
        ld      (_flip_req),a
        call    sms_ram0
        ld      de,VR_NAMES + 64
        ld      a,$40
        call    vaddr
        ld      hl,COMING
        ld      c,VDP_DATA
        ld      d,17
fl_row: ld      b,64
fl_byte:
        outi
        jp      nz,fl_byte
        nop
        dec     d
        jr      nz,fl_row
        ret

        SECTION bss_user
_frame_count:   defs    2
_vbi_count:     defs    1
_nmi_pal:       defs    1               ; a 50 Hz console
_sat_req:       defs    1
_flip_req:      defs    1
_sp_seat:       defs    1               ; whose shirt the sprites made last have
hz50_n:         defs    1
sf_was:         defs    2
