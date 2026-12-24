; tspr.asm -- what moves over the picture, as TMS9918A sprites: the ball
; and its shadow, the pin, the aim mark and the golfer (two sprites, one
; over the other: his top in his seat's colour).
;
; The sprite table is kept in RAM and written when it has changed
; (sp_flush, once a frame). Four sprites show on a line; the table's order
; says which gives way: the ball last of all, the shadow first.
;
;   sp_wipe     nothing shows
;   sp_ball     HL x, D y (the picture's row its foot is on), E size (1-3;
;               0 hides it), B the shadow's row ($FF: none)
;   sp_aim      HL x in quarter pixels, D the row it stands on ($FF hides)
;   sp_pin      HL x, D its foot's row, E its height in rows (0: none)
;   sp_golfer   A the pose ($FF hides), HL the ball's x, D its row, E the
;               colour of his top
;   sp_flush    the table to the VDP, if it changed

        INCLUDE "tms.inc"

        SECTION code_user

        PUBLIC  sp_wipe, sp_ball, sp_aim, sp_pin, sp_golfer, sp_flush, sp_hidden, sp_dirty
        EXTERN  vlock, vfree, vwrite, vwr, tv_rowp

        defc    OFF_Y = $C0             ; a sprite's Y that shows nothing ($D0 would end the table)

; ---- the table ----
sp_wipe:
        ld      hl,sp_sat
        ld      b,SP_COUNT
sw_1:   ld      (hl),OFF_Y
        inc     hl
        inc     hl
        inc     hl
        inc     hl
        djnz    sw_1
        ld      a,1
        ld      (sp_dirty),a
        ret

sp_flush:
        ld      a,(sp_dirty)
        or      a
        ret     z
        xor     a
        ld      (sp_dirty),a
        call    vlock
        ld      a,(sp_hidden)   ; (a screen of words: none of them)
        or      a
        jr      nz,sf_none
        ld      hl,VR_SAT
        ld      de,sp_sat
        ld      bc,SP_COUNT*4
        call    vwrite
        ld      a,$D0
        out     (VDP_DATA),a
        jp      vfree
sf_none:
        ld      hl,VR_SAT
        call    vwr
        ld      a,$D0
        out     (VDP_DATA),a
        jp      vfree

; sprite A's entry in IX
sp_at:  add     a,a
        add     a,a
        ld      c,a
        ld      b,0
        ld      ix,sp_sat
        add     ix,bc
        ld      a,1
        ld      (sp_dirty),a
        ret

; ---- the ball ----
sp_ball:
        push    hl
        push    de
        ld      a,SP_SHADOW     ; its shadow first
        push    bc
        call    sp_at
        pop     bc
        ld      (ix+0),OFF_Y
        ld      a,b
        cp      PIC_H
        jr      nc,sb_1
        add     a,PIC_Y0-1
        ld      (ix+0),a
        ld      (ix+1),l
        ld      (ix+2),SI_SHADOW*4
        ld      (ix+3),C_BLACK
        ld      a,h
        or      a
        jr      z,sb_1
        ld      (ix+0),OFF_Y    ; (off the picture's right)
sb_1:   ld      a,SP_BALL
        call    sp_at
        pop     de
        pop     hl
        ld      (ix+0),OFF_Y
        ld      a,h
        or      a
        ret     nz
        ld      a,e
        or      a
        ret     z
        ld      a,d
        cp      PIC_H
        ret     nc
        ; size 1: two pixels; 2: two by two; 3: three by three, its foot on the row
        ld      a,e
        cp      4
        jr      c,sb_2
        ld      a,3
sb_2:   ld      e,a
        ld      a,d
        sub     e
        add     a,PIC_Y0        ; (the row less its height less one, plus one, less the VDP's one)
        ld      (ix+0),a
        ld      a,e
        cp      3
        ld      a,l
        jr      c,sb_3
        or      a
        jr      z,sb_3
        dec     a               ; (three wide: about its middle)
sb_3:   ld      (ix+1),a
        ld      a,e
        dec     a
        add     a,a
        add     a,a             ; SI_BALL1 + size - 1, times four
        ld      (ix+2),a
        ld      (ix+3),C_WHITE
        ret

; ---- the aim mark ----
sp_aim: ld      a,SP_AIM
        push    hl
        call    sp_at
        pop     hl
        ld      (ix+0),OFF_Y
        ld      a,d
        cp      PIC_H
        ret     nc
        srl     h               ; quarter pixels
        rr      l
        srl     h
        rr      l
        ld      a,h
        or      a
        ret     nz
        ld      a,d
        cp      5
        jr      nc,sa_1
        ld      a,5
sa_1:   add     a,PIC_Y0-5-1    ; five rows, the last just over its row
        ld      (ix+0),a
        ld      a,l
        sub     2
        jr      nc,sa_2
        xor     a
sa_2:   ld      (ix+1),a
        ld      (ix+2),SI_AIM*4
        ld      (ix+3),C_WHITE
        ret

; ---- the golfer ----
sp_golfer:
        ld      (sg_pose),a
        ld      a,e
        ld      (sg_col),a
        ld      a,SP_GTOP
        push    hl
        call    sp_at
        pop     hl
        ld      (ix+0),OFF_Y
        ld      (ix+4),OFF_Y
        ld      a,(sg_pose)
        cp      $FF
        ret     z
        ; his feet three rows under the ball's row, his club's head at the ball
        ld      a,d
        add     a,3
        sub     32
        jr      nc,sg_1
        xor     a
sg_1:   add     a,PIC_Y0-1
        ld      (ix+0),a
        add     a,16
        ld      (ix+4),a
        ld      de,-15
        add     hl,de           ; his left edge
        ld      c,0
        bit     7,h
        jr      z,sg_2
        ld      de,32           ; off the left: the early clock bit moves a sprite 32 left
        add     hl,de
        ld      c,$80
sg_2:   ld      (ix+1),l
        ld      (ix+5),l
        ld      a,(sg_pose)
        add     a,a
        add     a,SI_GOLFER
        add     a,a
        add     a,a
        ld      (ix+2),a
        add     a,4
        ld      (ix+6),a
        ld      a,(sg_col)
        or      c
        ld      (ix+3),a
        ld      a,C_BLACK
        or      c
        ld      (ix+7),a
        ret

; ---- the pin ----
; The pole is a column of 16-row pieces up from its foot; the piece at the
; top and the flag are drawn for this pin (their images are made here).
sp_pin: ld      (sn_x),hl
        ld      a,d
        ld      (sn_y),a
        ld      a,e
        ld      (sn_h),a
        ; all of it off first
        ld      a,SP_FLAG
        call    sp_at
        ld      (ix+0),OFF_Y
        ld      a,SP_POLE
        call    sp_at
        ld      b,SP_POLES
sn_1:   ld      (ix+0),OFF_Y
        inc     ix
        inc     ix
        inc     ix
        inc     ix
        djnz    sn_1
        ld      a,(sn_h)
        or      a
        ret     z
        ld      a,(sn_x+1)
        or      a
        ret     nz
        ld      a,(sn_y)
        cp      PIC_H
        ret     nc
        ; no taller than the picture above its foot
        ld      b,a
        inc     b
        ld      a,(sn_h)
        cp      b
        jr      c,sn_2
        ld      a,b
        ld      (sn_h),a
sn_2:   ; the flag: a third of the pole, 2 to 12 rows, as wide as it is tall
        ld      b,0
        ld      a,(sn_h)
sn_3:   sub     3
        jr      c,sn_4
        inc     b
        jr      sn_3
sn_4:   ld      a,b
        cp      2
        jr      nc,sn_5
        ld      a,2
sn_5:   cp      13
        jr      c,sn_6
        ld      a,12
sn_6:   ld      (sn_f),a
        call    sn_images
        ; the flag, a pixel right of the pole's top
        ld      a,SP_FLAG
        call    sp_at
        ld      a,(sn_h)
        ld      b,a
        ld      a,(sn_y)
        sub     b
        add     a,PIC_Y0        ; the top row, less the VDP's one
        ld      (ix+0),a
        ld      (sn_top),a
        ld      a,(sn_x)
        inc     a
        jr      nz,sn_7
        dec     a
sn_7:   ld      (ix+1),a
        ld      (ix+2),SI_FLAG*4
        ld      (ix+3),C_MRED
        ; the pole's top piece (the rows over a whole number of sixteens)
        ld      a,SP_POLE
        call    sp_at
        ld      a,(sn_top)
        ld      (ix+0),a
        ld      a,(sn_x)
        ld      (ix+1),a
        ld      (ix+2),SI_POLET*4
        ld      (ix+3),C_WHITE
        ; ...and whole pieces under it
        ld      a,(sn_h)
        and     15
        jr      nz,sn_8
        ld      a,16
sn_8:   ld      c,a             ; the top piece's rows
        ld      a,(sn_h)
        sub     c
        rrca
        rrca
        rrca
        rrca
        and     15
        ret     z
        ld      b,a             ; whole pieces
        ld      a,(sn_top)
        add     a,c
sn_9:   inc     ix
        inc     ix
        inc     ix
        inc     ix
        ld      (ix+0),a
        push    af
        ld      a,(sn_x)
        ld      (ix+1),a
        pop     af
        ld      (ix+2),SI_POLE*4
        ld      (ix+3),C_WHITE
        add     a,16
        djnz    sn_9
        ret

; the two images: the flag (sn_f rows, a pennant narrowing down) and the
; pole's top piece (as many rows as the pin has over a multiple of 16; 16
; if none). Each is 32 bytes: the left eight pixels' rows, then the right.
sn_images:
        ld      hl,tv_rowp      ; (the picture's row buffer is idle: a scene is whole before its pin is put)
        ld      b,32
        xor     a
si_1:   ld      (hl),a
        inc     hl
        djnz    si_1
        ; row j of f: f - j pixels
        ld      a,(sn_f)
        ld      c,a             ; pixels in this row
        ld      ix,tv_rowp
si_2:   ld      a,c
        cp      9
        jr      c,si_3
        ld      (ix+0),$FF
        sub     8
        call    si_mask
        ld      (ix+16),a
        jr      si_4
si_3:   call    si_mask
        ld      (ix+0),a
si_4:   inc     ix
        dec     c
        jr      nz,si_2
        ld      hl,VR_SPT+SI_FLAG*32
        call    si_put
        ; the pole's top: column 0, r rows
        ld      hl,tv_rowp
        ld      b,32
        xor     a
si_5:   ld      (hl),a
        inc     hl
        djnz    si_5
        ld      a,(sn_h)
        and     15
        jr      nz,si_6
        ld      a,16
si_6:   ld      b,a
        ld      hl,tv_rowp
si_7:   ld      (hl),$80
        inc     hl
        djnz    si_7
        ld      hl,VR_SPT+SI_POLET*32
si_put: ld      de,tv_rowp
        ld      bc,32
        call    vlock
        call    vwrite
        jp      vfree

; A (1-8) pixels from the left, as a byte
si_mask:
        ld      b,a
        xor     a
sm_1:   scf
        rra
        djnz    sm_1
        ret

        SECTION bss_user
sp_sat:         defs    SP_COUNT*4
sp_dirty:       defs    1
sp_hidden:      defs    1
sg_pose:        defs    1
sg_col:         defs    1
sn_x:           defs    2
sn_y:           defs    1
sn_h:           defs    1
sn_f:           defs    1
sn_top:         defs    1
