; h19feed.asm -- the runs of a scene into the picture's characters
; (src/h89/view.c's view_feed, which in C was a third of the time a scene
; took to come: a thousand cycles a byte of it).
;
;   void view_runs(void)
;       vf_ptr[0..vf_n): a scene's runs, three bytes each (cells, card,
;       inks: its class over, in the low four bits, the background's). A
;       run's character is worked out once (the class's, vf_fill; or the
;       card's quarters, vf_quad, where the two classes are the terminal's
;       white and black; else whichever has more of the cell) and put in
;       the picture from vf_cell on, a row's share at a time. A blank cell
;       of the horizon's row is the horizon's line. A row that is whole is
;       shown (view.c's show_row), unless a screen of words is up. After
;       the last row vf_whole is 1 and the rest is left.
;
; The state is view.c's: a run may end in the next call's bytes.
; AF, BC, DE, HL are ours to use (zsdcc).

        SECTION code_user

        PUBLIC  _view_runs
        EXTERN  _vf_ptr, _vf_n, _vf_run, _vf_got, _vf_fill, _vf_quad, _vf_pats, _vf_pat
        EXTERN  _vf_row, _vf_col, _vf_cell, _vf_edge, _view_whole, _scr_up
        EXTERN  _show_row

        defc    BLANK = ' '
        defc    SOLID = ' ' + $80
        defc    EDGE = 'z'              ; (gen/h89/h19tab.h's H19_EDGE: view.c checks they agree)
        defc    CLASSES = 10            ; (src/proto.h's N_CLASSES: the same)
        defc    PIC_COLS = 64
        defc    PIC_ROWS = 22

_view_runs:
        ld      hl,(_vf_ptr)
        ld      a,(_vf_n)
        or      a
        ret     z
        ld      b,a                     ; B: bytes left; HL: the next
vr_byte:
        ld      a,(_vf_got)
        or      a
        jr      nz,vr_part
        ld      a,b                     ; a run all here: read where it lies
        cp      3
        jr      c,vr_part
        ld      de,_vf_run
        ld      a,(hl)
        ld      (de),a
        inc     hl
        inc     de
        ld      a,(hl)
        ld      (de),a
        inc     hl
        dec     b
        dec     b
        jr      vr_inks
vr_part:
        ld      a,(_vf_got)
        cp      2
        jr      z,vr_third
        ld      e,a                     ; the run's first two bytes are kept
        ld      d,0
        inc     a
        ld      (_vf_got),a
        ld      a,(hl)
        inc     hl
        push    hl
        ld      hl,_vf_run
        add     hl,de
        ld      (hl),a
        pop     hl
        djnz    vr_byte
        ret
vr_third:
        xor     a
        ld      (_vf_got),a
vr_inks:
        ld      a,(hl)                  ; its inks
        inc     hl
        push    hl
        push    bc
        call    glyph
        call    fill
        pop     bc
        pop     hl
        ld      a,(_view_whole)
        or      a
        ret     nz
        djnz    vr_byte
        ret

; The character of a run: A its inks, vf_run[1] its card. To A.
glyph:
        ld      c,a                     ; C: the inks
        and     15
        ld      e,a
        ld      d,0
        ld      hl,_vf_fill
        add     hl,de
        ld      b,(hl)                  ; B: the background's character
        ld      a,(_vf_run+1)
        or      a
        jr      z,gl_back               ; no card: all the background
        ld      e,a
        ld      a,(_vf_pats)
        cp      e
        jr      c,gl_back               ; (a card the scene has not)
        ld      a,c
        rrca
        rrca
        rrca
        rrca
        and     15
        cp      CLASSES
        jr      nc,gl_back              ; (no such class)
        ld      l,a
        ld      h,0
        push    de
        ld      de,_vf_fill
        add     hl,de
        pop     de
        ld      c,(hl)                  ; C: the foreground's character
        dec     e                       ; the card's quarters
        ld      hl,_vf_pat
        add     hl,de
        ld      e,(hl)                  ; E: a bit a quarter (D is 0)
        ld      a,c
        cp      SOLID
        jr      nz,gl_other
        ld      a,b
        cp      BLANK
        jr      nz,gl_more
gl_quad:
        ld      hl,_vf_quad             ; white on black: the quarters' own character
        add     hl,de
        ld      a,(hl)
        ret
gl_other:
        cp      BLANK
        jr      nz,gl_more
        ld      a,b
        cp      SOLID
        jr      nz,gl_more
        ld      a,e                     ; black on white: the other quarters'
        xor     15
        ld      e,a
        jr      gl_quad
gl_more:
        ld      hl,quarters             ; neither: whichever has more of the cell (the
        add     hl,de                   ; foreground, at two quarters each)
        ld      a,(hl)
        cp      2
        ld      a,c
        ret     nc
gl_back:
        ld      a,b
        ret

; quarters set in each of a cell's sixteen patterns
quarters:
        defb    0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4

; A, vf_run[0] times, into the picture from vf_cell on.
fill:
        ld      c,a                     ; C: the character
        ld      a,(_vf_run)
        or      a
        ret     z
        ld      b,a                     ; B: cells left
fi_row:
        ld      a,(_vf_row)
        cp      PIC_ROWS
        ret     nc                      ; (past the picture: left)
        ld      d,a
        ld      e,c                     ; E: the character in this row
        ld      a,c
        cp      BLANK
        jr      nz,fi_share
        ld      a,(_vf_edge)
        cp      d
        jr      nz,fi_share
        ld      e,EDGE                  ; (the horizon's row: its line)
fi_share:
        ld      a,(_vf_col)
        ld      d,a
        ld      a,PIC_COLS
        sub     d                       ; the cells the row has left
        cp      b
        jr      c,fi_part
        ld      a,b                     ; (the run ends in this row)
fi_part:
        ld      d,a                     ; D: this row's share
        ld      hl,(_vf_cell)
        push    bc
        ld      b,d
fi_put:
        ld      (hl),e
        inc     hl
        djnz    fi_put
        pop     bc
        ld      (_vf_cell),hl
        ld      a,b
        sub     d
        ld      b,a
        ld      a,(_vf_col)
        add     a,d
        ld      (_vf_col),a
        cp      PIC_COLS
        jr      nz,fi_next
        xor     a                       ; the row is whole: on the screen, and the next
        ld      (_vf_col),a
        push    bc
        ld      a,(_scr_up)
        or      a
        jr      nz,fi_hidden
        ld      a,(_vf_row)
        ld      l,a
        call    _show_row
fi_hidden:
        pop     bc
        ld      a,(_vf_row)
        inc     a
        ld      (_vf_row),a
        cp      PIC_ROWS
        jr      c,fi_next
        ld      a,1
        ld      (_view_whole),a
        ret
fi_next:
        ld      a,b
        or      a
        jr      nz,fi_row
        ret
