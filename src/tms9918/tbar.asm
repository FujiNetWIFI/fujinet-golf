; tbar.asm -- the swing gauge, drawn into the picture: the second column of
; cells from the left, from 99 rows over the line (row 102 of the picture)
; to 30 under it. A row of it is one pattern byte and one colour byte, so
; each row has its zone's colour: red over 100%, green below, blue under
; the line; the 50% line yellow, the line itself white. What the gauge
; covers is kept in the VRAM (VR_FREE2) and put back when it goes.
;
; The rows are the Atari's (src/atari/view.c bar_row): two rails, a tick
; every 10% (the gauge's height is the square root of the power), thick
; lines at 50% and 100%, a hatch over and under.
;
;   bar_set   A the rows filled above the line (0-99), C the falling
;             mark's row above the line (signed; $80: none)
;   bar_off   the picture back

        INCLUDE "tms.inc"

        SECTION code_user

        PUBLIC  bar_set, bar_off, bar_forget
        EXTERN  vlock, vfree, vwr, vread, vwrite, tv_rowp

        defc    BAR_G    = 90
        defc    BAR_MAX  = 99
        defc    BAR_LOW  = 30
        defc    BAR_ZERO = 102
        defc    BAR_COL  = 1            ; the cell column
        defc    VR_SAVE  = VR_FREE2     ; 17 cells' patterns, then their colours (272)

bar_off:
        ld      a,(bar_on)
        or      a
        ret     z
        xor     a
        ld      (bar_on),a
        ld      de,VR_SAVE
        ld      hl,PIC_ROW0*256+BAR_COL*8
        ld      b,PIC_ROWS
        call    bo_cells
        ld      hl,PIC_ROW0*256+BAR_COL*8+VR_CT
        ld      b,PIC_ROWS
        ; B cells: eight bytes each from the store at DE back to HL, HL+256...
bo_cells:
        push    bc
        push    hl
        push    de
        ex      de,hl           ; from the store
        ld      de,tv_rowp
        ld      bc,8
        call    vlock
        call    vread
        pop     de
        pop     hl
        push    hl
        push    de
        ld      de,tv_rowp
        ld      bc,8
        call    vwrite
        call    vfree
        pop     de
        ld      hl,8
        add     hl,de
        ex      de,hl
        pop     hl
        inc     h
        pop     bc
        djnz    bo_cells
        ret

; B cells: eight bytes each from HL, HL+256... to the store at DE
bs_cells:
        push    bc
        push    de
        push    hl
        ld      de,tv_rowp
        ld      bc,8
        call    vlock
        call    vread
        pop     hl
        pop     de
        push    de
        push    hl
        ex      de,hl           ; to the store
        ld      de,tv_rowp
        ld      bc,8
        call    vwrite
        call    vfree
        pop     hl
        inc     h
        pop     de
        ex      de,hl
        ld      bc,8
        add     hl,bc
        ex      de,hl
        pop     bc
        djnz    bs_cells
        ret

bar_set:
        ld      (bs_level),a
        ld      a,c
        ld      (bs_cur),a
        ld      a,(bar_on)
        or      a
        jr      nz,bs_have
        inc     a
        ld      (bar_on),a
        ; what it covers, kept
        ld      de,VR_SAVE
        ld      hl,PIC_ROW0*256+BAR_COL*8
        ld      b,PIC_ROWS
        call    bs_cells
        ld      hl,PIC_ROW0*256+BAR_COL*8+VR_CT
        ld      b,PIC_ROWS
        call    bs_cells
        ; the empty gauge
        ld      a,-BAR_LOW
bs_1:   push    af
        ld      c,a
        call    bar_row
        call    bar_put
        pop     af
        inc     a
        cp      BAR_MAX+1
        jr      nz,bs_1
        xor     a
        ld      (bar_fill),a
        ld      a,$80
        ld      (bar_mark),a
bs_have:
        ld      a,(bs_level)
        cp      BAR_MAX+1
        jr      c,bs_2
        ld      a,BAR_MAX
        ld      (bs_level),a
bs_2:   ; the fill is solid; a tick in it shows as a gap
bs_up:  ld      a,(bs_level)
        ld      b,a
        ld      a,(bar_fill)
        cp      b
        jr      nc,bs_down
        inc     a
        ld      (bar_fill),a
        ld      c,a
        call    bar_full
        call    bar_put
        jr      bs_up
bs_down:
        ld      a,(bs_level)
        ld      b,a
        ld      a,(bar_fill)
        cp      b
        jr      z,bs_mark
        ld      c,a
        dec     a
        ld      (bar_fill),a
        call    bar_row
        call    bar_put
        jr      bs_down
bs_mark:
        ; the old mark's row as it was
        ld      a,(bar_mark)
        cp      $80
        jr      z,bs_new
        ld      c,a
        call    bar_as
        call    bar_put
bs_new: ld      a,$80
        ld      (bar_mark),a
        ld      a,(bs_cur)
        cp      $80
        ret     z
        cp      BAR_MAX+1       ; (signed: -30 to 99)
        jr      c,bs_in
        cp      256-BAR_LOW
        ret     c
bs_in:  ld      (bar_mark),a
        ld      c,a
        or      a               ; a gap in the fill, a line elsewhere
        jp      m,bs_line
        jr      z,bs_line
        ld      b,a
        ld      a,(bar_fill)
        cp      b
        jr      c,bs_line
        ld      a,$81
        jp      bar_put
bs_line:
        ld      a,$FF
        jp      bar_put

; a new picture is coming: what the gauge covered is gone with the old one
bar_forget:
        xor     a
        ld      (bar_on),a
        ret

; row C as it shows with the fill where it is, in A
bar_as: ld      a,c
        or      a
        jp      m,bar_row       ; under the line: never filled
        jr      z,bar_row
        ld      b,a
        ld      a,(bar_fill)
        cp      b
        jr      c,bar_row       ; above the fill
        ; fall into bar_full

; row C filled, in A: solid, a gap where the empty gauge has a tick or a
; line (the hatch over 100% fills solid: the overswing shows red)
bar_full:
        call    bar_row
        cp      $BD
        jr      z,bf_gap
        cp      $FF
        ld      a,$FF
        ret     nz
bf_gap: ld      a,$81
        ret

; row C (rows above the line, signed) of the empty gauge, in A
bar_row:
        ld      a,c
        or      a
        jr      z,br_line
        jp      m,br_hatch
        cp      BAR_G
        jr      z,br_line
        cp      BAR_G+1
        jr      z,br_line
        jr      nc,br_hatch
        cp      64
        jr      z,br_line
        cp      63
        jr      z,br_line
        ld      hl,br_ticks
        ld      b,9
br_1:   cp      (hl)
        jr      z,br_tick
        inc     hl
        djnz    br_1
        ld      a,$81
        ret
br_tick:
        ld      a,$BD
        ret
br_line:
        ld      a,$FF
        ret
br_hatch:
        ld      a,c
        rrca
        ld      a,$AB
        ret     nc
        ld      a,$D5
        ret

; the gauge's rows at 10%, 20% ... 90%: 90 times the square root
br_ticks:
        defb    28, 40, 49, 57, 64, 70, 75, 80, 85

; row C of the gauge: pattern A, in its zone's colour
bar_put:
        ld      (bp_pat),a
        ; the colour
        ld      a,c
        or      a
        ld      b,C_WHITE*16+C_BLACK
        jr      z,bp_1
        ld      b,C_LBLUE*16+C_BLACK
        jp      m,bp_1
        ld      b,C_MRED*16+C_BLACK
        cp      BAR_G+1
        jr      nc,bp_1
        ld      b,C_LYELLOW*16+C_BLACK
        cp      64
        jr      z,bp_1
        cp      63
        jr      z,bp_1
        ld      b,C_LGREEN*16+C_BLACK
bp_1:   ; the picture's row: BAR_ZERO less C
        ld      a,BAR_ZERO
        sub     c
        ld      l,a
        and     7
        add     a,BAR_COL*8
        ld      e,a
        ld      a,l
        rrca
        rrca
        rrca
        and     $1F
        add     a,PIC_ROW0
        ld      h,a
        ld      l,e
        call    vlock
        call    vwr
        ld      a,(bp_pat)
        out     (VDP_DATA),a
        ld      a,h
        add     a,VR_CT/256
        ld      h,a
        nop
        nop
        call    vwr
        ld      a,b
        out     (VDP_DATA),a
        jp      vfree

        SECTION bss_user
bar_on:         defs    1
bar_fill:       defs    1
bar_mark:       defs    1
bs_level:       defs    1
bs_cur:         defs    1
bp_pat:         defs    1
