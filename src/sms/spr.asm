; spr.asm -- what moves on the Master System's picture, as sprites: the ball
; and its shadow, the aim mark, the swing gauge with its falling mark, the
; golfer, the pin, the first in front (server/internal/sms has the same, and
; gen/sms/smstab.asm the art and its places, from there). At most eight are
; on a line, so nothing blinks.
;
; The chip has SPR_TILES tiles for them: the small things stay, the golfer's
; pose and the pin's top are written with the sprites that show them, in the
; blank (smsint.asm), the gauge's as it fills.
;
;   void sp_build(void)         the sprites made again from what _sp_* say;
;                               they go up when sat_req is set
;   void sp_gauge(void)         the gauge's tiles as sp_level has them
;   void sp_none(void)          none, at once (not while the words have the chip)
;   void sp_load(void)          the art again (the words had the chip's memory)

        INCLUDE "smstab.inc"

        SECTION code_user

        PUBLIC  _sp_build, _sp_gauge, _sp_load, _sp_none
        PUBLIC  _sp_ball, _sp_ball_y, _sp_shade, _sp_ball_x, _sp_aim_x, _sp_pin_x, _sp_man_x
        PUBLIC  _sp_aim_y, _sp_pin_y, _sp_pin_h, _sp_pose, _sp_man_y, _sp_shirt
        PUBLIC  _sp_bar, _sp_level, _sp_mark
        PUBLIC  sat_y, sat_xt, sat_n, man_new, man_list, pin_new, pin_art
        EXTERN  vdp_wr, sms_ram0, _view_dry
        EXTERN  st_man_from, st_man_num, st_man_dx, st_man_dy, st_man_art
        EXTERN  st_pin_top, st_pin_next, st_gauge_full, st_gauge_empty, st_art

        defc    MP_CTL = $FFFC
        defc    MP_SLOT2 = $FFFF
        defc    ART_BANK = 2

; the tiles, as sprites count them (from 256)
        defc    S_BALL = PIC_TILES + HUD_TILES - 256
        defc    S_SHADE = S_BALL + 3
        defc    S_AIM = S_BALL + 6
        defc    S_MARK = S_BALL + 7
        defc    S_POLE = S_BALL + 8
        defc    S_TOP = S_BALL + 9      ; the pin's topmost, the one under it
        defc    S_NEXT = S_BALL + 10
        defc    S_GAUGE = S_BALL + 11
        defc    S_MAN = S_BALL + 27
        PUBLIC  VR_TOP, VR_MAN
        defc    VR_TOP = (S_TOP + 256) * 32
        defc    VR_MAN = (S_MAN + 256) * 32
        defc    VR_GAUGE = (S_GAUGE + 256) * 32

; put: a sprite of tile E, its left at HL, on line D + 1. One off the left by
; less than its width stands at the edge (it can't be cut there); one
; farther off, or off the right, is not there
put:    ld      a,h
        or      a
        jr      z,pt_on
        inc     a
        ret     nz
        ld      a,l
        cp      249
        ret     c
        ld      l,0
pt_on:  ld      a,(sat_n)
        cp      64
        ret     nc
        ld      c,a
        ld      b,0
        inc     a
        ld      (sat_n),a
        ld      a,l
        ld      hl,sat_y
        add     hl,bc
        ld      (hl),d
        ld      hl,sat_xt
        add     hl,bc
        add     hl,bc
        ld      (hl),a
        inc     hl
        ld      (hl),e
        ret

_sp_build:
        xor     a
        ld      (sat_n),a
; the ball, dark round it: its left a pixel before it, its foot on its row
        ld      a,(_sp_ball)
        or      a
        jr      z,b_aim
        ld      c,a
        ld      a,(_sp_ball_y)
        cp      PIC_H
        jr      nc,b_shade
        add     a,PIC_Y - 2
        sub     c
        ld      d,a
        ld      a,c
        add     a,S_BALL - 1
        ld      e,a
        ld      hl,(_sp_ball_x)
        dec     hl
        call    put
b_shade:
        ld      a,(_sp_shade)
        cp      PIC_H
        jr      nc,b_aim
        add     a,PIC_Y - 1
        ld      d,a
        ld      a,(_sp_ball)
        add     a,S_SHADE - 1
        ld      e,a
        ld      hl,(_sp_ball_x)
        call    put
b_aim:  ld      a,(_sp_aim_y)
        cp      PIC_H
        jr      nc,b_bar
        add     a,PIC_Y - 8
        ld      d,a
        ld      e,S_AIM
        ld      hl,(_sp_aim_x)
        call    put
; the gauge: its mark, then its sixteen from the top
b_bar:  ld      a,(_sp_bar)
        or      a
        jr      z,b_man
        ld      a,(_sp_mark)
        cp      $80
        jr      z,b_rows
        ld      c,a
        ld      a,PIC_Y + GAUGE_ZERO - 4
        sub     c
        ld      d,a
        ld      e,S_MARK
        ld      hl,GAUGE_COL + 8
        call    put
b_rows: ld      de,(PIC_Y + GAUGE_ZERO - GAUGE_MAX - 1) * 256 + S_GAUGE
b_row:  ld      hl,GAUGE_COL
        call    put
        ld      a,d
        add     a,8
        ld      d,a
        inc     e
        ld      a,e
        cp      S_GAUGE + 16
        jr      nz,b_row
; the golfer, the ball at his feet
b_man:  ld      a,(_sp_pose)
        cp      MAN_POSES
        jr      nc,b_pin
        ld      c,a
        ld      b,0
        ld      hl,st_man_num
        add     hl,bc
        ld      a,(hl)
        ld      (b_left),a
        ld      hl,st_man_from
        add     hl,bc
        ld      l,(hl)
        ld      h,b
        ld      a,(man_have)
        cp      c
        jr      z,b_same
        ld      a,c                     ; another pose: its tiles
        ld      (man_have),a
        push    hl
        ld      de,st_man_art
        add     hl,de
        ld      (man_list),hl
        pop     hl
        ld      a,(b_left)
        ld      (man_new),a
b_same: ld      a,S_MAN
        ld      (b_tile),a
b_part: push    hl
        ld      c,l
        ld      b,0
        ld      hl,st_man_dy
        add     hl,bc
        ld      a,(_sp_man_y)
        add     a,(hl)
        ld      d,a
        ld      hl,b_tile
        ld      e,(hl)
        inc     (hl)
        ld      hl,st_man_dx
        add     hl,bc
        ld      c,(hl)
        ld      b,$FF                   ; (it is less than 0)
        ld      hl,(_sp_man_x)
        add     hl,bc
        call    put
        pop     hl
        inc     hl
        ld      a,(b_left)
        dec     a
        ld      (b_left),a
        jr      nz,b_part
; the pin, from its foot up
b_pin:  ld      a,(_sp_pin_h)
        or      a
        jr      z,b_end
        cp      PIN_MAX + 1
        jr      c,b_high
        ld      a,PIN_MAX
b_high: ld      (b_left),a
        ld      c,a
        ld      b,0
        ld      hl,st_pin_top
        add     hl,bc
        ld      e,(hl)
        ld      hl,st_pin_next
        add     hl,bc
        ld      d,(hl)
        ld      hl,(pin_art)
        or      a
        sbc     hl,de
        jr      z,b_foot
        ld      (pin_art),de
        ld      a,1
        ld      (pin_new),a
b_foot: ld      a,(_sp_pin_y)
        ld      d,a
b_up:   ld      a,(b_left)              ; the rows still to stand
        ld      e,S_TOP
        cp      9
        jr      c,b_put
        ld      e,S_NEXT
        cp      17
        jr      c,b_put
        ld      e,S_POLE
b_put:  ld      hl,(_sp_pin_x)
        call    put
        ld      a,d
        sub     8
        jr      c,b_end
        ld      d,a
        ld      a,(b_left)
        sub     8
        jr      c,b_end
        ld      (b_left),a
        jr      nz,b_up
b_end:  ld      a,(sat_n)               ; the list's end
        cp      64
        ret     nc
        ld      c,a
        ld      b,0
        ld      hl,sat_y
        add     hl,bc
        ld      (hl),$D0
        ret

; ---- the gauge's tiles: the twelve over the line filled as far as the
; level goes, those that changed written ----
_sp_gauge:
        ld      a,(_view_dry)
        or      a
        ret     nz
        ld      bc,0                    ; C: which, from the top
sg_next:
        ld      a,c                     ; the rows under it: 88 - 8 C
        add     a,a
        add     a,a
        add     a,a
        ld      e,a
        ld      a,(_sp_level)
        add     a,e
        sub     GAUGE_MAX - 8
        jr      nc,sg_some
        xor     a
sg_some:
        cp      9
        jr      c,sg_fill
        ld      a,8
sg_fill:
        ld      hl,gauge_have
        add     hl,bc
        cp      (hl)
        jr      z,sg_same
        ld      (hl),a
        push    bc
        call    gauge_tile
        pop     bc
sg_same:
        inc     c
        ld      a,c
        cp      GAUGE_MAX / 8
        jr      nz,sg_next
        ret

; gauge_tile: the gauge's tile C with its lowest A lines filled
gauge_tile:
        ld      (b_tile),a
        ld      a,ART_BANK
        call    art_in
        ld      hl,st_gauge_empty
        add     hl,bc
        ld      a,(hl)
        push    bc
        call    art_at
        ld      de,gt_cell
        ld      bc,32
        ldir
        pop     bc
        push    bc
        ld      hl,st_gauge_full
        add     hl,bc
        ld      a,(hl)
        call    art_at
        ld      a,(b_tile)
        or      a
        jr      z,gt_go
        ld      c,a
        ld      a,8
        sub     c
        add     a,a
        add     a,a                     ; where the filled lines begin
        ld      e,a
        ld      d,0
        add     hl,de
        push    hl
        ld      hl,gt_cell
        add     hl,de
        ex      de,hl
        pop     hl
        sla     c
        sla     c
        ld      b,0
        ldir
gt_go:  call    sms_ram0
        pop     hl                      ; (B is 0: which)
        call    times32
        ld      de,VR_GAUGE
        add     hl,de
        ex      de,hl
        ld      hl,gt_cell
        ld      bc,32
        jp      vdp_wr

; bank A of ROM in slot 2
art_in: push    af
        xor     a
        ld      (MP_CTL),a
        pop     af
        ld      (MP_SLOT2),a
        ret

; art_at: HL the art's tile A (its bank is in). DE goes
art_at: ld      l,a
        ld      h,0
        call    times32
        ld      de,st_art
        add     hl,de
        ret
times32:
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ret

_sp_none:
        ld      a,(_view_dry)
        or      a
        ret     nz
        ld      hl,sn_list
        ld      de,$3F00
        ld      bc,1
        jp      vdp_wr
sn_list:
        defb    $D0

; ---- the art that stays, and all the rest to be written again ----
_sp_load:
        ld      a,ART_BANK
        call    art_in
        ld      hl,st_art               ; the things and the pole: the art's first nine
        ld      de,(S_BALL + 256) * 32
        ld      bc,9 * 32
        call    vdp_wr
        ld      bc,GAUGE_MAX / 8        ; the gauge under its line
sl_low: push    bc
        ld      hl,st_gauge_full
        add     hl,bc
        ld      a,(hl)
        ld      l,c
        ld      h,b
        push    af
        call    times32
        ld      de,VR_GAUGE
        add     hl,de
        pop     af
        push    hl
        call    art_at
        pop     de
        ld      bc,32
        call    vdp_wr
        pop     bc
        inc     c
        ld      a,c
        cp      16
        jr      nz,sl_low
        call    sms_ram0
        ld      a,$FF
        ld      (man_have),a
        ld      (pin_art),a
        ld      (pin_art+1),a
        ld      hl,gauge_have
        ld      b,GAUGE_MAX / 8
sl_g:   ld      (hl),a
        inc     hl
        djnz    sl_g
        ret

        SECTION bss_user
_sp_ball:       defs    1               ; the ball's size (0: none),
_sp_ball_y:     defs    1               ; its row,
_sp_shade:      defs    1               ; its shadow's (0xFF: none)
_sp_ball_x:     defs    2
_sp_aim_x:      defs    2
_sp_pin_x:      defs    2
_sp_man_x:      defs    2
_sp_aim_y:      defs    1               ; 0xFF: none
_sp_pin_y:      defs    1
_sp_pin_h:      defs    1               ; 0: none
_sp_pose:       defs    1               ; 0xFF: none
_sp_man_y:      defs    1
_sp_shirt:      defs    1               ; whose colours he has
_sp_bar:        defs    1               ; 0: none
_sp_level:      defs    1
_sp_mark:       defs    1               ; 0x80: none
b_left:         defs    1
b_tile:         defs    1
gt_cell:        defs    32
gauge_have:     defs    GAUGE_MAX / 8   ; the lines filled of each, as the chip has them
man_have:       defs    1               ; the pose in the chip's tiles
man_new:        defs    1               ; parts to write (0: none)
man_list:       defs    2               ; ...the first's place in st_man_art
pin_new:        defs    1
pin_art:        defs    2
sat_n:          defs    1
sat_y:          defs    64
sat_xt:         defs    128
