; thing.asm -- what stands and moves on the ZX Spectrum's picture: the pin,
; the aim mark, the golfer, the ball and its shadow, the swing's gauge.
;
; Nothing is drawn over the screen and later put back. A cell is always made
; whole, in SQ, from the clean picture (view.asm's) and the things that are
; on it now, always in that order, and then written: so what a thing leaves
; is exactly what was there. The rules are server/internal/zx/things.go's,
; and the rigs hold the screen to it.
;
; The C (zxview.c) says where each thing is, in the _zt_ variables below,
; and marks the cells it left and came to. A marked cell has the top bit of
; its attribute in the clean picture set (no colour uses FLASH) and is on
; the list; zt_flush makes them, once a frame.
;
;   void zt_mark(const struct zx_box *box)  its cells are to be made again
;   void zt_flush(void)                     ...now
;
; IX and IY are not used.

        INCLUDE "zxtab.inc"

        SECTION code_user

        PUBLIC  _zt_mark, _zt_flush
        PUBLIC  _zt_pin_on, _zt_pin_top, _zt_pin_end, _zt_pin_col, _zt_pin_head, _zt_pin_foot
        PUBLIC  _zt_pin_pole, _zt_pin_flag
        PUBLIC  _zt_aim_on, _zt_aim_row, _zt_aim_col, _zt_aim_wide, _zt_aim_bits
        PUBLIC  _zt_man_on, _zt_man_row, _zt_man_col, _zt_man_art, _zt_man_ink, _zt_man_stripe
        PUBLIC  _zt_ball_on, _zt_ball_row, _zt_ball_col, _zt_ball_line, _zt_ball_high, _zt_ball_mask
        PUBLIC  _zt_dark_on, _zt_dark_row, _zt_dark_col, _zt_dark_line, _zt_dark_mask
        PUBLIC  _zt_bar_on, _zt_bar_level, _zt_bar_mark
        EXTERN  _zv_dry, zt_plain, zt_gauge_attr, zt_gauge_rows

        defc    LISTED = 128            ; cells the list holds
        defc    GREEN = 4
        defc    RED = 2
        defc    BRIGHT = $40
        defc    ROW_EMPTY = $81

; ---- the list ----

_zt_mark:                               ; (fastcall: HL: row, column, rows, columns)
        ld      a,(_zv_dry)
        or      a
        ret     nz                      ; (words are up: all of it is drawn when they go)
        ld      b,(hl)
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      e,(hl)
        inc     d
tm_row: dec     d
        ret     z
        ld      a,b
        inc     b
        cp      ZX_PIC_R
        jr      nc,tm_row               ; (over the picture, or under it)
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      a,c
        and     31
        or      l
        ld      l,a
        ld      a,h
        add     a,ZX_CLEAN_ATTR / 256
        ld      h,a
        push    bc
        push    de
        ld      b,e
        inc     b
        jr      tm_step
tm_cell:
        ld      a,c
        cp      32
        jr      nc,tm_past              ; (beside it)
        bit     7,(hl)
        jr      nz,tm_past              ; (marked already)
        push    hl
        ld      de,(list_end)
        ld      hl,list + 2 * LISTED
        or      a
        sbc     hl,de
        pop     hl
        jr      nz,tm_room
        push    bc                      ; (full: what is on it now)
        push    hl
        call    _zt_flush
        pop     hl
        pop     bc
        ld      de,list
tm_room:
        set     7,(hl)
        ex      de,hl
        ld      (hl),e
        inc     hl
        ld      (hl),d
        inc     hl
        ld      (list_end),hl
        ex      de,hl
tm_past:
        inc     hl
        inc     c
tm_step:
        djnz    tm_cell
        pop     de
        pop     bc
        jr      tm_row

_zt_flush:
        ld      hl,(list_end)
        ld      de,list
        or      a
        sbc     hl,de
        ret     z
        ld      b,l                     ; (its bytes, 256 at most: twice the cells)
        srl     h
        rr      b
        ld      hl,list
        ld      (list_end),hl
        ld      a,(_zv_dry)
        or      a
        ret     nz
tf_next:
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        push    hl
        push    bc
        ex      de,hl
        call    cell
        pop     bc
        pop     hl
        djnz    tf_next
        ret

; ---- a cell ----

; cell: the one whose attribute is at HL, made and shown
cell:   ld      a,(hl)
        and     $7F
        ld      (hl),a
        ld      (sq_attr),a
        ld      a,l
        and     31
        ld      (sq_col),a
        ld      a,h
        sub     ZX_CLEAN_ATTR / 256
        add     a,a
        add     a,a
        add     a,a
        ld      b,a
        ld      a,l
        rlca
        rlca
        rlca
        and     7
        or      b
        ld      (sq_row),a
        add     a,ZX_CLEAN / 256
        ld      h,a
        ld      a,l
        add     a,a
        add     a,a
        add     a,a
        ld      l,a
        ld      de,sq_bits
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi

; the pin: its pole, and its flag to the right of it
        ld      de,(sq_col)             ; E the column, D the row
        ld      a,(_zt_pin_on)
        or      a
        jp      z,ce_aim
        ld      a,(_zt_pin_end)
        cp      d
        jp      c,ce_aim
        ld      hl,_zt_pin_col
        ld      a,e
        sub     (hl)
        cp      3
        jp      nc,ce_aim
        ld      c,a                     ; C: the column of the pin's own three
        ld      hl,_zt_pin_top
        ld      a,d
        sub     (hl)
        jp      c,ce_aim
        cp      2
        jr      nc,pn_pole
        add     a,a                     ; the flag's two rows of cells
        add     a,a
        add     a,a
        ld      b,a
        ld      a,c
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        add     a,b
        ld      l,a
        ld      h,0
        ld      de,_zt_pin_flag
        add     hl,de
        ld      e,l
        ld      d,h
        xor     a
        ld      b,8
pn_any: or      (hl)
        inc     hl
        djnz    pn_any
        jr      z,pn_pole
        push    bc                      ; the flag is in it: red on what the cell mostly is
        push    de
        ld      c,RED
        call    ground
        add     a,a
        add     a,a
        add     a,a
        or      BRIGHT | RED
        ld      (sq_attr),a
        pop     hl
        ld      de,sq_bits
        ld      bc,8
        ldir
        pop     bc
        ld      hl,_zt_pin_pole
        ld      b,0
        add     hl,bc
        ld      c,(hl)
        jr      pn_turn
pn_pole:
        ld      hl,_zt_pin_pole
        ld      b,0
        add     hl,bc
        ld      a,(hl)
        or      a
        jr      z,ce_aim
        ld      c,a
        ld      a,(sq_attr)             ; (lost among dots, and in a tree: the cell goes plain)
        cp      ZX_ROUGH
        jr      z,pn_free
        cp      ZX_GRASS_TREE
        jr      nz,pn_turn
pn_free:
        push    bc
        call    plain
        pop     bc
; the pole's pixels C turned over, on the lines it has in this cell
pn_turn:
        ld      a,(sq_row)
        add     a,a
        add     a,a
        add     a,a
        ld      b,a
        ld      a,(_zt_pin_foot)
        sub     b
        cp      8
        jr      c,pn_last
        ld      a,7
pn_last:
        ld      d,a
        ld      a,(_zt_pin_head)
        sub     b
        jr      nc,pn_first
        xor     a
pn_first:
        ld      e,a
        ld      a,d
        sub     e
        inc     a
        ld      b,a                     ; how many lines
        ld      a,e
        call    line_at
pn_line:
        ld      a,(hl)
        xor     c
        ld      (hl),a
        inc     hl
        djnz    pn_line

; the aim mark
ce_aim: ld      de,(sq_col)
        ld      a,(_zt_aim_on)
        or      a
        jr      z,ce_man
        ld      a,(_zt_aim_row)
        cp      d
        jr      nz,ce_man
        ld      hl,_zt_aim_col
        ld      a,e
        sub     (hl)
        ld      hl,_zt_aim_wide
        cp      (hl)
        jr      nc,ce_man
        add     a,a
        add     a,a
        add     a,a
        ld      l,a
        ld      h,0
        ld      de,_zt_aim_bits
        add     hl,de
        push    hl
        call    plain
        pop     de
        ld      hl,sq_bits
        ld      b,8
am_line:
        ld      a,(de)
        xor     (hl)
        ld      (hl),a
        inc     de
        inc     hl
        djnz    am_line

; the golfer: his colour to the belt, black under it, on what the cell
; mostly is
ce_man: ld      a,(_zt_man_on)
        or      a
        jp      z,ce_dark
        ld      de,(sq_col)
        ld      hl,_zt_man_row
        ld      a,d
        sub     (hl)
        cp      ZX_GOLFER_ROWS
        jp      nc,ce_dark
        ld      d,a
        ld      hl,_zt_man_col
        ld      a,e
        sub     (hl)
        cp      ZX_GOLFER_COLS
        jp      nc,ce_dark
        add     a,d                     ; (row * 3 + column) * 8
        add     a,d
        add     a,d
        add     a,a
        add     a,a
        add     a,a
        ld      l,a
        ld      h,0
        ld      bc,(_zt_man_art)
        add     hl,bc
        push    hl
        xor     a
        ld      b,8
mn_any: or      (hl)
        inc     hl
        djnz    mn_any
        pop     hl
        jr      z,ce_dark               ; (nothing of him in it)
        push    hl
        ld      c,0
        ld      a,d
        cp      ZX_SHIRT_ROWS
        jr      nc,mn_ink
        ld      a,(_zt_man_ink)
        ld      c,a
mn_ink: push    de
        call    ground
        pop     de
        cp      c
        jr      nz,mn_show
        ld      c,0                     ; (a white shirt in a bunker)
mn_show:
        add     a,a
        add     a,a
        add     a,a
        or      c
        or      BRIGHT
        ld      (sq_attr),a
        ld      a,d
        pop     hl
        ld      de,sq_bits
        ld      bc,8
        ldir
        cp      ZX_SHIRT_ROWS - 1
        jr      nz,ce_dark
        ld      a,(_zt_man_stripe)
        or      a
        jr      z,ce_dark
        xor     a
        ld      (sq_bits + 3),a
        ld      (sq_bits + 7),a

; the ball's shadow (never in the ball's own cell): black
ce_dark:
        ld      de,(sq_col)
        ld      a,(_zt_dark_on)
        or      a
        jr      z,ce_ball
        ld      a,(_zt_dark_row)
        cp      d
        jr      nz,ce_ball
        ld      a,(_zt_dark_col)
        cp      e
        jr      nz,ce_ball
        ld      hl,sq_bits
        xor     a
        ld      b,8
dk_any: or      (hl)
        inc     hl
        djnz    dk_any
        ld      a,(sq_attr)
        ld      c,a
        jr      nz,dk_draw
        and     $38                     ; a cell of one colour: its other is black
        jr      z,dk_draw
        or      BRIGHT
        ld      (sq_attr),a
        ld      c,a
dk_draw:
        ld      a,(_zt_dark_line)
        call    line_at
        ld      a,(_zt_dark_mask)
        ld      b,a
        ld      a,c
        and     7
        jr      nz,dk_paper
        ld      a,(hl)
        or      b
        jr      dk_put
dk_paper:
        ld      a,c
        and     $38
        jr      nz,dk_turn
        ld      a,b
        cpl
        and     (hl)
        jr      dk_put
dk_turn:
        ld      a,(hl)
        xor     b
dk_put: ld      (hl),a

; the ball
ce_ball:
        ld      de,(sq_col)
        ld      a,(_zt_ball_on)
        or      a
        jr      z,ce_bar
        ld      a,(_zt_ball_row)
        cp      d
        jr      nz,ce_bar
        ld      a,(_zt_ball_col)
        cp      e
        jr      nz,ce_bar
        ld      a,(sq_attr)             ; (the treeline stays: the ball shows on it)
        cp      ZX_SKY_TREE
        jr      z,bl_draw
        cp      ZX_TREE_SKY
        call    nz,plain
bl_draw:
        ld      a,(_zt_ball_line)
        call    line_at
        ld      a,(_zt_ball_high)
        ld      b,a
        ld      a,(_zt_ball_mask)
        ld      c,a
bl_line:
        ld      a,(hl)
        xor     c
        ld      (hl),a
        inc     hl
        djnz    bl_line

; the swing's gauge
ce_bar: ld      a,(_zt_bar_on)
        or      a
        jr      z,ce_put
        ld      de,(sq_col)
        ld      a,e
        cp      ZX_GAUGE_COL
        jr      nz,ce_put
        ld      a,d
        cp      ZX_GAUGE_TOP
        jr      c,ce_put
        ld      e,d
        ld      d,0
        ld      hl,zt_gauge_attr
        add     hl,de
        ld      c,(hl)
        ld      hl,sq_attr
        ld      (hl),c
        add     a,a
        add     a,a
        add     a,a
        ld      e,a
        ld      a,ZX_GAUGE_ZERO
        sub     e
        ld      b,a                     ; B: how far over the line, a row at a time
        ld      hl,zt_gauge_rows + ZX_GAUGE_ZERO + ZX_GAUGE_LOW
        or      a
        sbc     hl,de                   ; HL: the empty gauge's row
        ld      de,sq_bits
gg_line:
        ld      a,(_zt_bar_level)
        ld      c,a
        ld      a,b
        dec     a
        cp      c                       ; carry: filled
        ld      a,(hl)
        ld      c,$FF                   ; (what the mark is here)
        jr      nc,gg_mark
        ld      c,0
        cp      $FF                     ; a line or a tick is a gap in what is filled
        jr      z,gg_gap
        cp      ZX_ROW_TICK
        ld      a,$FF
        jr      nz,gg_mark
gg_gap: ld      a,ROW_EMPTY
gg_mark:
        ld      (de),a
        ld      a,(_zt_bar_mark)
        neg
        add     a,b
        cp      2
        jr      nc,gg_next
        ld      a,c
        ld      (de),a
gg_next:
        inc     de
        dec     hl
        dec     b
        ld      a,e
        cp      (sq_bits + 8) & $FF
        jr      nz,gg_line

; ...and on the screen
ce_put: ld      de,(sq_col)
        ld      a,d
        add     a,ZX_PIC_ROW
        ld      d,a
        and     $18
        or      $40
        ld      h,a
        ld      a,d
        rrca
        rrca
        rrca
        ld      d,a
        and     $E0
        or      e
        ld      l,a
        ld      bc,sq_bits
        REPT    8
        ld      a,(bc)
        ld      (hl),a
        inc     bc
        inc     h
        ENDR
        ld      a,d                     ; (the row over eight)
        and     3
        or      $58
        ld      h,a
        ld      a,(sq_attr)
        ld      (hl),a
        ret

; line_at: HL = line A of the cell
line_at:
        ld      hl,sq_bits
        add     a,l
        ld      l,a
        ret     nc
        inc     h
        ret

; plain: the cell all of the colour it mostly is, the other of its two the
; one that shows best on that
plain:  ld      c,$FF
        call    ground
        ld      hl,zt_plain
        add     a,l
        ld      l,a
        jr      nc,pl_attr
        inc     h
pl_attr:
        ld      a,(hl)
        ld      hl,sq_attr
        ld      (hl),a
        xor     a
        ld      hl,sq_bits
        ld      b,8
pl_line:
        ld      (hl),a
        inc     hl
        djnz    pl_line
        ret

; ground: A = the colour the cell mostly is, for a thing in colour C to stand
; on (its other one if that is C; $FF: any); keeps C
ground: ld      a,(sq_attr)
        cp      ZX_ROUGH
        ld      a,GREEN
        ret     z
        ld      hl,sq_bits
        ld      e,0                     ; E: pixels in ink
        ld      b,8
gr_line:
        ld      a,(hl)
        inc     hl
        or      a
        jr      z,gr_next
gr_dot: add     a,a
        jr      nc,gr_dot
        inc     e
        or      a
        jr      nz,gr_dot
gr_next:
        djnz    gr_line
        ld      a,(sq_attr)
        ld      d,a
        rrca
        rrca
        rrca
        and     7
        ld      b,a                     ; B: the paper
        ld      a,d
        and     7
        ld      d,a                     ; D: the ink
        ld      a,e
        cp      33
        jr      c,gr_more
        ld      a,b                     ; (more of it is ink)
        ld      b,d
        ld      d,a
gr_more:
        ld      a,b
        cp      c
        ret     nz
        ld      a,e                     ; the thing's own colour: the other, if there is one
        or      a
        ld      a,b
        ret     z
        ld      a,e
        cp      64
        ld      a,b
        ret     z
        ld      a,d
        ret

        SECTION data_user
list_end:       defw    list            ; past the last cell on it

        SECTION bss_user
sq_col:         defs    1               ; the cell being made: its column, its row
sq_row:         defs    1
sq_attr:        defs    1
sq_bits:        defs    8

_zt_pin_on:     defs    1
_zt_pin_top:    defs    1               ; its first row of cells, its last
_zt_pin_end:    defs    1
_zt_pin_col:    defs    1               ; the first of its three columns
_zt_pin_head:   defs    1               ; its top row, its foot's
_zt_pin_foot:   defs    1
_zt_pin_pole:   defs    3               ; the pole's pixels in each column
_zt_pin_flag:   defs    48              ; the flag's: sixteen rows for each column

_zt_aim_on:     defs    1
_zt_aim_row:    defs    1
_zt_aim_col:    defs    1
_zt_aim_wide:   defs    1               ; columns it is in: one or two
_zt_aim_bits:   defs    16

_zt_man_on:     defs    1
_zt_man_row:    defs    1
_zt_man_col:    defs    1
_zt_man_art:    defs    2               ; his pose's cells
_zt_man_ink:    defs    1               ; his shirt
_zt_man_stripe: defs    1

_zt_ball_on:    defs    1
_zt_ball_row:   defs    1
_zt_ball_col:   defs    1
_zt_ball_line:  defs    1
_zt_ball_high:  defs    1
_zt_ball_mask:  defs    1

_zt_dark_on:    defs    1
_zt_dark_row:   defs    1
_zt_dark_col:   defs    1
_zt_dark_line:  defs    1
_zt_dark_mask:  defs    1

_zt_bar_on:     defs    1
_zt_bar_level:  defs    1               ; rows filled
_zt_bar_mark:   defs    1               ; the falling mark's row over the line ($80: none)

list:           defs    2 * LISTED
