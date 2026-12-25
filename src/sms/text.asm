; text.asm -- letters in the Master System's tiles: the rows of words round
; the picture (hud_text), and the screens of words' font.
;
; Round the picture there are HUD_TILES tiles for letters. A letter in one
; of the three forms (gen/sms/smstab.asm: an ink on a paper) is made when it
; is first wanted; when there is no room, the tiles of letters no longer on
; the screen are free again. What each cell says is kept (hud_have), so only
; what changed is written, and the words come back after a screen of words.
;
;   void hud_text(uint8_t row, uint8_t col, const char *text)
;   void hud_clear(uint8_t row)
;   void hud_init(void)         blank rows, no letters
;   void hud_load(void)         all of them to the chip again
;   void tx_font(void)          the screens' six forms of 64, from tile 0 (the
;                               display is off)

        INCLUDE "smstab.inc"

        SECTION code_user

        PUBLIC  _hud_text, _hud_clear, _hud_init, _hud_load, _tx_font, _hud_short
        EXTERN  vdp_wr, _view_dry, st_codes, st_hud_rows, st_hud_forms, st_text_forms, st_font

        defc    VDP_DATA = $BE
        PUBLIC  _st_codes
        defc    _st_codes = st_codes
        defc    VR_NAMES = $3800
        defc    COLS = 32
        defc    ROWS = 7
        defc    UNDER = 17              ; the screen's row of row 1, less one
        defc    NONE = $FF

_hud_init:
        ld      hl,hud_have
        ld      de,hud_have + 1
        ld      bc,ROWS * COLS - 1
        ld      (hl),0
        ldir
        jr      forget

; forget: no letter has a tile
forget: ld      hl,let_tile
        ld      de,let_tile + 1
        ld      bc,192 + HUD_TILES - 1
        ld      (hl),NONE
        ldir
        ret

_hud_clear:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
hc_row: cp      ROWS
        ret     nc
        ld      c,0
        call    row_in
        ld      b,COLS
hc_l:   xor     a
        push    bc
        call    cell
        pop     bc
        djnz    hc_l
        ret

_hud_text:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        inc     hl
        ld      c,(hl)
        inc     hl
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        cp      ROWS
        ret     nc
        push    de
        call    row_in
        pop     de
        ld      a,(ht_col)
        ld      b,a
        ld      a,COLS
        sub     b
        ret     c
        ret     z
        ld      b,a
ht_l:   ld      a,(de)
        or      a
        ret     z
        inc     de
        push    bc
        push    de
        and     127
        ld      e,a
        ld      d,0
        ld      hl,st_codes
        add     hl,de
        ld      a,(hl)
        call    cell
        pop     de
        pop     bc
        djnz    ht_l
        ret

; row_in: row A from column C: its cells' place kept, on the screen and in
; hud_have, its form and its palette
row_in: ld      e,a
        ld      d,0
        ld      hl,st_hud_rows
        add     hl,de
        ld      b,(hl)
        ld      a,b
        rrca                            ; the form's letters are from 64 times it
        rrca
        and     $C0
        ld      (ht_form),a
        ld      a,b
        rlca
        and     1
        rlca
        rlca
        rlca                            ; bit 11 of a name: the other palette
        ld      (ht_pal),a
        ld      a,c
        ld      (ht_col),a
        ld      a,e                     ; (A: the row, to the end)
        ld      l,e
        ld      h,d
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      b,0
        add     hl,bc
        push    hl
        ld      de,hud_have
        add     hl,de
        ld      (ht_have),hl
        pop     hl
        add     hl,hl
        or      a
        jr      z,ri_top
        ld      de,UNDER * 64
        add     hl,de
ri_top: ld      de,VR_NAMES
        add     hl,de
        ld      (ht_at),hl
        ret

; cell: the next cell says the letter A (0-63)
cell:   ld      hl,ht_form
        or      (hl)
        ld      hl,(ht_have)
        cp      (hl)
        ld      (hl),a
        inc     hl
        ld      (ht_have),hl
        jr      z,ce_on
        ld      c,a
        ld      a,(_view_dry)
        or      a
        jr      nz,ce_on
        ld      a,c
        call    letter                  ; HL: its tile
        ld      a,(ht_pal)
        or      h
        ld      h,a
        ld      (ht_name),hl
        ld      hl,ht_name
        ld      de,(ht_at)
        ld      bc,2
        call    vdp_wr
ce_on:  ld      hl,(ht_at)
        inc     hl
        inc     hl
        ld      (ht_at),hl
        ret

; letter: HL the tile of letter A (its form << 6 | its code), made if there is
; none. The blank of the forms on black is tile 0
letter: ld      hl,0
        cp      0
        ret     z
        cp      64
        ret     z
        ld      e,a
        ld      d,0
        ld      hl,let_tile
        add     hl,de
        ld      a,(hl)
        cp      NONE
        jr      nz,le_have
        ld      a,e
        ld      (le_what),a
        call    room
        jr      nc,le_room
        call    sweep
        call    room
        jr      nc,le_room
        ld      hl,_hud_short           ; (more letters than there can be)
        inc     (hl)
        ld      hl,0
        ret
le_room:                                ; C: its place, HL its owner's
        ld      a,(le_what)
        ld      (hl),a
        ld      e,a
        ld      d,0
        ld      hl,let_tile
        add     hl,de
        ld      (hl),c
        push    bc
        call    make
        pop     bc
        push    bc
        ld      a,c
        call    le_have                 ; HL: the tile
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ex      de,hl
        ld      hl,le_cell
        ld      bc,32
        call    vdp_wr
        pop     bc
        ld      a,c
le_have:
        ld      l,a
        ld      h,0
        ld      de,PIC_TILES
        add     hl,de
        ret

; room: C a place no letter has, HL its owner's; C set: none
room:   ld      hl,let_own
        ld      bc,HUD_TILES * 256
rm_l:   ld      a,(hl)
        inc     a
        ret     z                       ; (NC: INC leaves it as CP left it, clear)
        inc     hl
        inc     c
        djnz    rm_l
        scf
        ret

; sweep: the letters that are not on the screen give up their tiles
sweep:  ld      hl,let_tile             ; bit 7: not on it
        ld      b,192
sw_1:   ld      a,(hl)
        inc     a
        jr      z,sw_2
        set     7,(hl)
sw_2:   inc     hl
        djnz    sw_1
        ld      hl,hud_have
        ld      b,ROWS * COLS
sw_3:   ld      e,(hl)
        inc     hl
        push    hl
        ld      d,0
        ld      hl,let_tile
        add     hl,de
        ld      a,(hl)
        inc     a
        jr      z,sw_4
        res     7,(hl)
sw_4:   pop     hl
        djnz    sw_3
        ld      hl,let_tile
        ld      b,192
sw_5:   ld      a,(hl)
        bit     7,a
        jr      z,sw_6
        cp      NONE
        jr      z,sw_6
        ld      (hl),NONE
        and     127
        ld      e,a
        ld      d,0
        push    hl
        ld      hl,let_own
        add     hl,de
        ld      (hl),NONE
        pop     hl
sw_6:   inc     hl
        djnz    sw_5
        ret

; make: letter A into le_cell
make:   ld      e,a
        and     63
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      bc,st_font
        add     hl,bc
        push    hl
        ld      a,e
        rlca
        rlca
        and     3
        add     a,a
        ld      e,a
        ld      d,0
        ld      hl,st_hud_forms
        add     hl,de
        ld      d,(hl)                  ; the ink
        inc     hl
        ld      e,(hl)                  ; the paper
        pop     hl
        ld      bc,le_cell
        ld      a,8
mk_line:
        ld      (mk_n),a
        push    de
        ld      a,4
mk_plane:
        ld      (mk_p),a
        xor     a
        rr      d
        jr      nc,mk_paper
        ld      a,(hl)
mk_paper:
        rr      e
        jr      nc,mk_put
        push    de
        ld      d,a
        ld      a,(hl)
        cpl
        or      d
        pop     de
mk_put: ld      (bc),a
        inc     bc
        ld      a,(mk_p)
        dec     a
        jr      nz,mk_plane
        pop     de
        inc     hl
        ld      a,(mk_n)
        dec     a
        jr      nz,mk_line
        ret

; ---- all the rows again ----
_hud_load:
        call    forget
        xor     a
hl_row: push    af
        ld      c,0
        call    row_in
        ld      hl,(ht_have)
        ld      b,COLS
hl_l:   push    bc
        ld      a,(hl)
        inc     hl
        push    hl
        call    letter
        ld      a,(ht_pal)
        or      h
        ld      h,a
        ld      (ht_name),hl
        ld      hl,ht_name
        ld      de,(ht_at)
        ld      bc,2
        call    vdp_wr
        call    ce_on
        pop     hl
        pop     bc
        djnz    hl_l
        pop     af
        inc     a
        cp      ROWS
        jr      nz,hl_row
        ret

; ---- the screens' font ----
_tx_font:
        ld      hl,st_text_forms
        ld      b,6
        di                              ; (nothing else is wanted of the chip now)
        xor     a
        out     ($BF),a
        ld      a,$40
        out     ($BF),a
tf_form:
        push    bc
        ld      d,(hl)
        inc     hl
        ld      e,(hl)
        inc     hl
        push    hl
        ld      hl,tf_ink               ; each plane's part in the ink, and in the paper
        ld      b,4
tf_mask:
        rr      d
        sbc     a,a
        ld      (hl),a
        inc     hl
        rr      e
        sbc     a,a
        ld      (hl),a
        inc     hl
        djnz    tf_mask
        ld      hl,st_font
        ld      bc,512
tf_line:
        push    bc
        ld      e,(hl)
        inc     hl
        push    hl
        ld      hl,tf_ink
        ld      b,4
tf_plane:
        ld      a,e
        and     (hl)
        ld      d,a
        inc     hl
        ld      a,e
        cpl
        and     (hl)
        or      d
        inc     hl
        out     (VDP_DATA),a
        djnz    tf_plane
        pop     hl
        pop     bc
        dec     bc
        ld      a,b
        or      c
        jr      nz,tf_line
        pop     hl
        pop     bc
        djnz    tf_form
        ei
        ret

        SECTION bss_user
hud_have:       defs    ROWS * COLS     ; what each cell says: a form << 6 | a letter
let_tile:       defs    192             ; each letter's tile (NONE), then
let_own:        defs    HUD_TILES       ; ...whose each tile is
ht_form:        defs    1
ht_pal:         defs    1
ht_col:         defs    1
ht_have:        defs    2
ht_at:          defs    2
ht_name:        defs    2
le_what:        defs    1
le_cell:        defs    32
mk_n:           defs    1
mk_p:           defs    1
tf_ink:         defs    8
_hud_short:     defs    1               ; (for the rigs: letters there was no tile for)
