; tview.asm -- the server's SCENE (docs/PROTOCOL.md) into the TMS9918A's
; picture, as its bytes come: the hole draws itself from the top.
;
; The scene is a 17-byte header, then rows of runs of classes, 256 pixels a
; row, 136 rows. The server leaves at most two classes in any eight pixels
; that share a cell's row (the display family is cells of 8 by 1), so each
; such piece is one pattern byte and one colour byte: the first class met
; is the paper (0 bits), the other the ink. A row's 32 pieces are gathered,
; then written: in the pattern table a cell's rows are together, so the
; pieces of one picture row lie eight bytes apart.
;
;   tv_begin   A the scene's number: its bytes follow. The old picture
;              goes dark first.
;   tv_feed    HL the bytes, B how many
;   tv_blank   the picture is stale: dark, and no scene held
;   tv_dry     not zero: the screen is showing words. The scene is read
;              (its header, how far it has come) and nothing is drawn.
;
; What the rest of the client reads: _view_sv, _view_whole, _view_hdr.

        INCLUDE "tms.inc"

        SECTION code_user

        PUBLIC  tv_begin, tv_feed, tv_blank, tv_rowp, tv_rowc, tv_dry
        PUBLIC  _view_sv, _view_whole, _view_hdr
        EXTERN  vlock, vfree, vfill, bar_forget

tv_begin:
        ld      (_view_sv),a
        xor     a
        ld      (tv_got),a
        ld      (tv_x),a
        ld      (tv_y),a
        ld      (tv_n),a
        call    tv_blank
        ld      a,1
        ld      (tv_state),a
        ret

; the picture's cells black on black (their colour bytes), a row of cells
; at a time so the frame interrupt is never held back long
tv_blank:
        call    bar_forget
        xor     a
        ld      (_view_whole),a
        ld      (tv_state),a
        ld      a,(tv_dry)
        or      a
        ret     nz
        ld      d,PIC_ROW0+VR_CT/256
        ld      b,PIC_ROWS
tk_1:   push    bc
        push    de
        ld      h,d
        ld      l,0
        ld      a,C_BLACK*17
        ld      bc,256
        call    vlock
        call    vfill
        call    vfree
        pop     de
        pop     bc
        inc     d
        djnz    tk_1
        ret

tv_feed:
        ld      a,b
        or      a
        ret     z
tf_1:   push    bc
        ld      a,(hl)
        inc     hl
        push    hl
        call    tv_byte
        pop     hl
        pop     bc
        djnz    tf_1
        ret

; one byte of the scene, in A
tv_byte:
        ld      c,a
        ld      a,(tv_state)
        dec     a
        jr      z,tb_hdr
        dec     a
        jr      z,tb_row
        dec     a
        jr      z,tb_len
        ret                     ; (no scene is coming)

tb_hdr: ld      a,(tv_got)
        ld      e,a
        ld      d,0
        ld      hl,_view_hdr
        add     hl,de
        ld      (hl),c
        inc     a
        ld      (tv_got),a
        cp      SCENE_HDR
        ret     nz
        ; the header is whole. The colours: a tree's leaves are the rough's
        ; green, which its shade tells apart in a view and nothing does
        ; from above, so the map paints them black.
        ld      hl,tv_cols
        ld      a,(_view_hdr+SN_KIND)
        cp      SK_MAP
        jr      nz,th_1
        ld      hl,tv_cols_map
th_1:   ld      (tv_tab),hl
        ld      a,2
        ld      (tv_state),a
        ret

tb_row: ld      a,c
        and     $F0
        cp      ROW_REPEAT
        jr      z,tb_rep
        ld      a,c
        rrca
        rrca
        rrca
        rrca
        and     15
        ld      b,a             ; the class
        ld      a,c
        and     15
        jr      z,tb_long
        ld      e,a
        ld      d,0
        ld      a,b
        jp      tv_run
tb_long:
        ld      a,b             ; its length is the next byte, less 16
        ld      (tv_ink),a
        ld      a,3
        ld      (tv_state),a
        ret
tb_len: ld      a,2
        ld      (tv_state),a
        ld      l,c
        ld      h,0
        ld      de,16
        add     hl,de
        ex      de,hl
        ld      a,(tv_ink)
        jp      tv_run
tb_rep: ld      a,c             ; the row above again, 1 to 16 times
        and     15
        inc     a
        ld      b,a
tb_r1:  push    bc
        call    tv_flush
        pop     bc
        djnz    tb_r1
        ret

; a run: DE pixels of class A
tv_run: ld      (tv_c),a
tr_loop:
        ld      a,d
        or      e
        ret     z
        ld      a,(tv_n)
        or      a
        jr      nz,tr_part
        ld      a,d             ; at a cell's edge: whole cells go at once
        or      a
        jr      nz,tr_whole
        ld      a,e
        cp      8
        jr      c,tr_part
tr_whole:
        ld      a,(tv_c)
        call    tv_colour
        ld      b,a
        rlca
        rlca
        rlca
        rlca
        or      b
        ld      c,a
        xor     a
        call    tv_cell
        ld      hl,-8
        add     hl,de
        ex      de,hl
        jr      tr_loop
tr_part:
        ld      a,(tv_n)
        ld      b,a             ; pixels the cell has
        ld      a,8
        sub     b
        ld      c,a             ; ...and has room for
        ld      a,d
        or      a
        jr      nz,tp_room
        ld      a,e
        cp      c
        jr      nc,tp_room
        ld      c,a             ; (the run ends first)
tp_room:
        ld      a,b
        or      a
        jr      nz,tp_have
        ld      a,(tv_c)        ; the cell's first class: its paper
        ld      (tv_c0),a
        ld      a,$FF
        ld      (tv_c1),a
        xor     a
        ld      (tv_pat),a
tp_have:
        ld      a,(tv_c0)
        ld      h,a
        ld      a,(tv_c)
        cp      h
        ld      h,0
        jr      z,tp_bits
        ld      (tv_c1),a       ; its other class: the ink
        ld      h,1
tp_bits:
        ld      a,(tv_pat)
        ld      l,c
tp_sh:  add     a,a
        or      h
        dec     l
        jr      nz,tp_sh
        ld      (tv_pat),a
        ld      a,e             ; the run is that much shorter
        sub     c
        ld      e,a
        jr      nc,tp_nb
        dec     d
tp_nb:  ld      a,(tv_n)
        add     a,c
        ld      (tv_n),a
        cp      8
        jp      nz,tr_loop
        xor     a               ; the cell is whole
        ld      (tv_n),a
        ld      a,(tv_c0)
        call    tv_colour
        ld      b,a
        ld      a,(tv_c1)
        cp      $FF
        jr      nz,tp_two
        ld      a,b
        jr      tp_ink
tp_two: call    tv_colour
tp_ink: rlca
        rlca
        rlca
        rlca
        or      b
        ld      c,a
        ld      a,(tv_pat)
        call    tv_cell
        jp      tr_loop

; class A's colour (keeps BC, DE)
tv_colour:
        ld      hl,(tv_tab)
        add     a,l
        ld      l,a
        jr      nc,tc_1
        inc     h
tc_1:   ld      a,(hl)
        ret

; a cell's piece: pattern A, colours C (keeps DE). The row's last writes
; the row.
tv_cell:
        push    de
        ld      b,a
        ld      a,(tv_x)
        ld      e,a
        ld      d,0
        ld      hl,tv_rowp
        add     hl,de
        ld      (hl),b
        ld      hl,tv_rowc
        add     hl,de
        ld      (hl),c
        inc     a
        ld      (tv_x),a
        cp      32
        call    z,tv_flush
        pop     de
        ret

; the row held goes to the screen, and the next row is the one to fill;
; after the last, the scene is whole
tv_flush:
        ld      a,(tv_state)
        or      a
        ret     z
        xor     a
        ld      (tv_x),a
        ld      a,(tv_y)
        ld      l,a
        and     7
        ld      c,a
        ld      a,l
        rrca
        rrca
        rrca
        and     $1F
        add     a,PIC_ROW0
        ld      h,a
        ld      l,c             ; HL: the row's first piece in the patterns
        ld      a,(tv_dry)
        or      a
        jr      nz,tl_dry
        call    vlock
        ld      de,tv_rowp
        call    tv_out
        ld      a,h
        add     a,VR_CT/256
        ld      h,a
        ld      de,tv_rowc
        call    tv_out
        call    vfree
tl_dry:
        ld      a,(tv_y)
        inc     a
        ld      (tv_y),a
        cp      PIC_H
        ret     nz
        xor     a
        ld      (tv_state),a
        inc     a
        ld      (_view_whole),a
        ret

; 32 bytes from DE to HL, HL+8, HL+16 ... (49 T-states from a byte to the
; next address; L comes back as it was)
tv_out: ld      b,32
to_1:   ld      a,l
        out     (VDP_CTRL),a
        ld      a,h
        or      $40
        out     (VDP_CTRL),a
        ld      a,(de)
        out     (VDP_DATA),a
        inc     de
        ld      a,l
        add     a,8
        ld      l,a
        djnz    to_1
        ret

        SECTION rodata_user
; a class's colour: sky, rough, fairway, green, sand, water, leaf, dark,
; trunk, cup (server/internal/look's "tms" is kept the same)
tv_cols:
        defb    C_CYAN, C_DGREEN, C_MGREEN, C_LGREEN, C_LYELLOW, C_DBLUE
        defb    C_DGREEN, C_BLACK, C_DRED, C_BLACK
        defb    C_BLACK, C_BLACK, C_BLACK, C_BLACK, C_BLACK, C_BLACK
tv_cols_map:
        defb    C_CYAN, C_DGREEN, C_MGREEN, C_LGREEN, C_LYELLOW, C_DBLUE
        defb    C_BLACK, C_BLACK, C_DRED, C_BLACK
        defb    C_BLACK, C_BLACK, C_BLACK, C_BLACK, C_BLACK, C_BLACK

        SECTION bss_user
_view_sv:       defs    1       ; the scene held, or coming
_view_whole:    defs    1       ; ...all of it
_view_hdr:      defs    SCENE_HDR
tv_state:       defs    1       ; 0 none, 1 the header, 2 rows, 3 a long run's length
tv_got:         defs    1
tv_ink:         defs    1
tv_x:           defs    1       ; pieces of the row held
tv_y:           defs    1       ; the row being filled
tv_n:           defs    1       ; pixels of the piece being made
tv_pat:         defs    1
tv_c:           defs    1
tv_c0:          defs    1
tv_c1:          defs    1
tv_tab:         defs    2
tv_dry:         defs    1
tv_rowp:        defs    32
tv_rowc:        defs    32
