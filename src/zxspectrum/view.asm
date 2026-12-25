; view.asm -- the server's SCENE (docs/PROTOCOL.md) into the ZX Spectrum's
; cells, as its bytes come: the hole draws itself from the top, a row of
; cells at a time.
;
; The scene is a header, then rows of runs of classes, 256 pixels a row,
; 136 rows; a run is never longer than its row. The server leaves at most two
; classes in a cell of eight by eight. While a row of cells is gathered, each
; cell is its first class (ONES), its other one (TWOS; $FF: none yet) and
; eight bytes with a bit for each pixel of the other (MASK, a page, 32 bytes
; a line). When its eighth line is in, the tables (gen/zxspectrum/zxtab.asm,
; from server/internal/zx) say what attribute the two classes share and what
; bytes each is.
;
; What comes out is kept clean of all that moves over it, at ZX_CLEAN (a
; cell's eight bytes together, a page a row of cells) and ZX_CLEAN_ATTR:
; thing.asm makes every cell of the screen from it. It is also shown as it
; comes, unless the screen is showing words (_zv_dry).
;
;   void zv_begin(uint8_t sv)       a scene's bytes follow; the old picture goes dark
;   void zv_feed(const uint8_t *from, uint8_t count)
;   void zv_blank(void)             the picture is stale: dark, and no scene held
;   void zv_paint(void)             all of it on the screen again (words were there)
;
; IX and IY are kept: the compiler's. The other set of registers is used (the
; interrupt leaves it alone).

        INCLUDE "zxtab.inc"
        INCLUDE "proto.inc"

        SECTION code_user

        PUBLIC  _zv_begin, _zv_feed, _zv_blank, _zv_paint, _zv_dry
        PUBLIC  _view_sv, _view_whole, _view_hdr
        EXTERN  zt_pair_attr, zt_pair_kinds, zt_mix, zt_one_attr, zt_one_fill

; (the ROM's printer buffer and its variables: nothing calls the ROM)
        defc    MASK = $5B00
        defc    ONES = $5C00
        defc    TWOS = ONES + 32
        defc    PAST = ONES + 96        ; the pixels of a byte from the nth on
        defc    NONE = $FF
        defc    ATTRS = $5800

_zv_begin:                              ; (fastcall: L)
        ld      a,l
        ld      (_view_sv),a
        call    _zv_blank
        ld      hl,PAST
        ld      a,$FF
        ld      b,9
vb_past:
        ld      (hl),a
        inc     hl
        srl     a
        djnz    vb_past
        ld      hl,MASK
        ld      (zv_mask),hl
        xor     a
        ld      (zv_got),a
        ld      (zv_cell),a
        ld      (zv_dot),a
        ld      (zv_row),a
        inc     a
        ld      (zv_state),a
        ret

_zv_blank:
        xor     a
        ld      (_view_whole),a
        ld      (zv_state),a
        ld      hl,ZX_CLEAN_ATTR
        call    dark
        ld      a,(_zv_dry)
        or      a
        ret     nz
        ld      hl,ATTRS + ZX_PIC_ROW * 32
dark:   ld      d,h                     ; the picture's attributes at HL: black on black
        ld      e,l
        inc     de
        ld      bc,ZX_PIC_R * 32 - 1
        ld      (hl),0
        ldir
        ret

_zv_feed:
        ld      hl,2
        add     hl,sp
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        ld      a,(hl)
        or      a
        ret     z
        ld      b,a                     ; B: the bytes left
        ex      de,hl                   ; HL: the next
        push    ix
        push    iy
        ld      a,(zv_state)
        dec     a
        jr      z,vf_head
        dec     a
        jr      z,vf_runs
        dec     a
        jp      nz,vf_none              ; (no scene is coming)
        call    vf_place                ; a long run's length was still to come
        ld      a,2
        ld      (zv_state),a
        exx
        jp      vf_long

; the header
vf_head:
        ld      a,(zv_got)
        ld      e,a
        ld      d,0
        push    hl
        ld      hl,_view_hdr
        add     hl,de
        ex      de,hl
        pop     hl
vh_byte:
        ld      a,(hl)
        inc     hl
        ld      (de),a
        inc     de
        ld      a,(zv_got)
        inc     a
        ld      (zv_got),a
        cp      SCENE_HDR
        jr      z,vh_done
        djnz    vh_byte
        jp      vf_none
vh_done:
        ld      a,2
        ld      (zv_state),a
        dec     b
        jp      z,vf_none

; the rows. In the other set of registers, from one byte to the next:
;   HL  the mask's byte of the cell the row has come to
;   DE  the same cell in ONES
;   B   how many of its pixels are done
;   C   the run's class
; and IXL is how much of the run is left (0: 256).
vf_runs:
        call    vf_place
        exx
vf_next:
        ld      a,(hl)
        inc     hl
        cp      ROW_REPEAT
        jp      nc,vf_again
        ld      c,a
        and     15
        ld      ixl,a
        ld      a,c
        jr      z,vf_more
        rrca
        rrca
        rrca
        rrca
        and     15
        exx
        ld      c,a

; run: IXL pixels of class C, the other set in
run:    ld      a,b
        or      a
        jr      z,rn_cells
        ld      a,8                     ; a cell already begun: the room in it
        sub     b
        cp      ixl
        jr      z,rn_rest
        jr      c,rn_rest
        ld      a,(de)                  ; the run ends in it too
        cp      c
        jr      nz,rn_in
        ld      a,b
        add     a,ixl
        ld      b,a
        jp      rn_out
rn_in:  ld      a,c
        set     5,e
        ld      (de),a
        ld      iyl,e
        ld      a,b
        add     a,ixl
        ld      iyh,a
        add     a,PAST & $FF
        ld      e,a
        ld      a,(de)
        cpl
        ld      ixh,a                   ; (all but the pixels past its end)
        ld      a,b
        add     a,PAST & $FF
        ld      e,a
        ld      a,(de)
        and     ixh
        or      (hl)
        ld      (hl),a
        ld      e,iyl
        res     5,e
        ld      b,iyh
        jp      rn_out

vf_more:                                ; its length is the next byte's, and 16
        rrca
        rrca
        rrca
        rrca
        and     15
        exx
        ld      c,a
        exx
        dec     b
        jr      z,vf_wait
vf_long:
        ld      a,(hl)
        inc     hl
        add     a,16
        ld      ixl,a
        exx
        jp      run
vf_wait:
        ld      a,3
        ld      (zv_state),a
        exx
        jp      vf_keep

rn_rest:                                ; the run goes on past the cell
        neg
        add     a,ixl
        ld      ixl,a
        ld      a,(de)
        cp      c
        jr      z,rr_done
        ld      a,c
        set     5,e
        ld      (de),a
        ld      iyl,e
        ld      a,b
        add     a,PAST & $FF
        ld      e,a
        ld      a,(de)
        or      (hl)
        ld      (hl),a
        ld      e,iyl
        res     5,e
rr_done:
        ld      b,0
        inc     l
        inc     e
        ld      a,ixl
        or      a
        jr      z,rn_end
rn_cells:                               ; from a cell's first pixel
        ld      a,ixl
        dec     a                       ; (0 is 256)
        cp      7
        jr      c,rn_tail
        inc     a
        rrca
        rrca
        rrca
        and     31
        jr      nz,rn_whole
        ld      a,32
rn_whole:
        ld      b,a
        ld      a,l
        cp      32
        jr      nc,rw_cell
rw_new:                                 ; (the first line: the cells begin with it)
        ld      a,c
        ld      (de),a
        set     5,e
        ld      a,NONE
        ld      (de),a
        res     5,e
        ld      (hl),0
        inc     l
        inc     e
        djnz    rw_new
        jr      rw_done
rw_two: ld      a,c
        set     5,e
        ld      (de),a
        res     5,e
        ld      (hl),$FF
        inc     l
        inc     e
        djnz    rw_cell
        jr      rw_done
rw_cell:
        ld      a,(de)
        cp      c
        jr      nz,rw_two
        ld      (hl),0
        inc     l
        inc     e
        djnz    rw_cell
rw_done:
        ld      a,ixl
        and     7
        jr      z,rn_end
        dec     a
rn_tail:                                ; A and one more pixels of the next
        inc     a
        ld      b,a
        ld      a,l
        cp      32
        jr      nc,rt_line
        ld      a,c
        ld      (de),a
        set     5,e
        ld      a,NONE
        ld      (de),a
        res     5,e
rt_same:
        ld      (hl),0
        jr      rn_out
rt_line:
        ld      a,(de)
        cp      c
        jr      z,rt_same
        ld      a,c
        set     5,e
        ld      (de),a
        ld      iyl,e
        ld      a,b
        add     a,PAST & $FF
        ld      e,a
        ld      a,(de)
        cpl
        ld      (hl),a
        ld      e,iyl
        res     5,e
        jr      rn_out

rn_end: bit     5,e                     ; the row's end?
        jr      z,rn_out
        ld      e,0
        ld      a,l
        or      a
        jr      nz,rn_out
        call    made                    ; ...and the row of cells'
        jr      z,vf_none
rn_out: exx
        dec     b
        jp      nz,vf_next
        exx
vf_keep:
        ld      (zv_mask),hl
        ld      a,e
        ld      (zv_cell),a
        ld      a,b
        ld      (zv_dot),a
        ld      a,c
        ld      (zv_class),a
        exx
vf_none:
        pop     iy
        pop     ix
        ret

; vf_place: the other set's registers as they were left (and that set in)
vf_place:
        exx
        ld      hl,(zv_mask)
        ld      d,ONES / 256
        ld      a,(zv_cell)
        ld      e,a
        ld      a,(zv_dot)
        ld      b,a
        ld      a,(zv_class)
        ld      c,a
        ret

; the row above again, 1 to 16 times
vf_again:
        and     15
        inc     a
        exx
        ld      b,a
va_row: push    bc
        ld      a,l
        or      a
        jr      z,va_over
        ld      e,l
        ld      d,h
        sub     32
        ld      l,a
        ld      bc,32
        ldir
        ex      de,hl                   ; (the next line; past the last, the next page)
        ld      h,MASK / 256
        jr      va_line
va_over:
        call    over
va_line:
        ld      de,ONES
        ld      a,l
        or      a
        call    z,made_again
        pop     bc
        jr      z,vf_none               ; (the picture is whole)
        djnz    va_row
        jr      rn_out                  ; (B is 0: a row's start)

made_again:                             ; (Z only at the picture's end)
        call    made
        ret

; over: the line above is the last of the row of cells above: the new cells'
; classes are what that line has, the first pixel's first
over:   ld      ix,ONES
        ld      hl,MASK + 7 * 32
        ld      de,MASK
        ld      b,32
ov_next:
        ld      a,(hl)
        or      a
        jr      z,ov_none               ; all of it class one
        inc     a
        jr      z,ov_two                ; all of it class two
        dec     a
        jp      p,ov_put                ; (class one first: as it is)
        cpl                             ; class two first: they change places
        ld      c,(ix+32)
        push    af
        ld      a,(ix+0)
        ld      (ix+32),a
        ld      (ix+0),c
        pop     af
        jr      ov_put
ov_two: ld      a,(ix+32)
        ld      (ix+0),a
        xor     a
ov_none:
        ld      (ix+32),NONE
ov_put: ld      (de),a
        inc     e
        inc     l
        inc     ix
        djnz    ov_next
        ld      hl,MASK + 32
        ret

; made: a row of cells is in: made, shown, and the next begun (the other set
; as it is at its start). Z: that was the last
made:   exx
        push    hl
        push    bc
        call    make
        pop     bc
        pop     hl
        exx
        ld      hl,MASK
        ld      de,ONES
        ld      b,0
        ld      a,(zv_row)
        inc     a
        ld      (zv_row),a
        cp      ZX_PIC_R
        ret     nz
        xor     a
        ld      (zv_state),a
        inc     a
        ld      (_view_whole),a
        dec     a
        ret

; make: row zv_row of cells, from their classes and masks
make:   ld      a,(zv_row)
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,ZX_CLEAN_ATTR
        add     hl,de
        exx                             ; (HL there: the attributes)
        add     a,ZX_CLEAN / 256
        ld      d,a
        ld      e,0                     ; DE: the clean cells
        ld      ix,ONES
mk_cell:
        ld      a,(ix+32)
        inc     a
        jr      nz,mk_two
        ld      c,(ix+0)                ; one class: its colour, its bytes
        ld      b,0
        ld      hl,zt_one_attr
        add     hl,bc
        ld      a,(hl)
        exx
        ld      (hl),a
        inc     l
        exx
        ld      l,c
        ld      h,b
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      bc,zt_one_fill
        add     hl,bc
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ldi
        ld      a,(hl)
        ld      (de),a
        inc     e
        inc     ixl
        ld      a,ixl
        cp      32
        jp      nz,mk_cell
        jp      mk_done
mk_two: dec     a
        ld      c,a
        ld      a,(ix+0)
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        or      c
        ld      c,a
        ld      b,0
        ld      hl,zt_pair_attr
        add     hl,bc
        ld      a,(hl)
        exx
        ld      (hl),a
        inc     l
        exx
        ld      hl,zt_pair_kinds
        add     hl,bc
        ld      c,(hl)
        ld      hl,zt_mix
        add     hl,bc
        ld      b,h
        ld      c,l                     ; BC: the two kinds' lines
        ld      a,ixl
        ld      l,a
        ld      h,MASK / 256            ; HL: the cell's mask
        REPT    8
        ld      a,(bc)
        inc     bc
        and     (hl)
        ld      iyl,a
        ld      a,(bc)
        inc     bc
        xor     iyl
        ld      (de),a
        inc     e
        ld      a,l
        add     a,32
        ld      l,a
        ENDR
        inc     ixl
        ld      a,ixl
        cp      32
        jp      nz,mk_cell
mk_done:
        ld      a,(_zv_dry)
        or      a
        ret     nz
        ld      a,(zv_row)

; show_row: row A of cells from the clean picture to the screen, its colours last
show_row:
        ld      c,a
        add     a,ZX_CLEAN / 256
        ld      d,a
        ld      e,0
        ld      a,c
        add     a,ZX_PIC_ROW
        ld      b,a
        and     $18
        or      $40
        ld      h,a
        ld      a,b
        rrca
        rrca
        rrca
        and     $E0
        ld      l,a                     ; HL: the row's first byte on the screen
        ld      b,32
ms_cell:
        push    bc
        push    hl
        REPT    8
        ld      a,(de)
        ld      (hl),a
        inc     e
        inc     h
        ENDR
        pop     hl
        pop     bc
        inc     l
        djnz    ms_cell
        ld      l,c
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        push    hl
        ld      de,ATTRS + ZX_PIC_ROW * 32
        add     hl,de
        ex      de,hl
        pop     hl
        ld      bc,ZX_CLEAN_ATTR
        add     hl,bc
        ld      bc,32
        ldir
        ret

_zv_paint:
        xor     a
vp_row: push    af
        call    show_row
        pop     af
        inc     a
        cp      ZX_PIC_R
        jr      nz,vp_row
        ret

        SECTION bss_user
_view_sv:       defs    1               ; the scene held, or coming
_view_whole:    defs    1               ; ...all of it
_view_hdr:      defs    SCENE_HDR
_zv_dry:        defs    1               ; the screen shows words
zv_state:       defs    1               ; 0 none, 1 the header, 2 runs, 3 a long run's length
zv_got:         defs    1               ; bytes of the header
zv_mask:        defs    2               ; where the row has come to (vf_runs)
zv_cell:        defs    1
zv_dot:         defs    1
zv_class:       defs    1
zv_row:         defs    1               ; the row of cells
