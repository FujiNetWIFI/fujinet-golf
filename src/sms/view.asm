; view.asm -- the server's SCENE (docs/PROTOCOL.md) into the Master System's
; tiles, as its bytes come.
;
; A picture is 32 by 17 cells and the chip has room for PIC_TILES tiles of
; them, so cells that look the same share one. The rows of runs fill eight
; lines of numbers (LINES, two pixels a byte); then each cell of the row is
; either all one colour (a tile that is always there) or is made into the
; chip's four planes (vw_cell) and looked for among the tiles held, which
; are kept in the cartridge's RAM too, chained by a sum of their bytes.
;
; The last picture stays up while the next is made: its tiles are not
; given away while a cell of it shows them. When the new one is whole its
; names go up in one frame (smsint.asm). When the two do not fit, the new
; one is drawn over the old from the top (vw_over): its rows so far go up,
; which frees what they covered; and if that is not enough the old rows
; under it go dark, one at a time.
;
;   void view_begin(uint8_t sv)     a scene's bytes follow
;   void view_feed(const uint8_t *from, uint8_t count)
;   void vw_init(void)              no picture, no tiles
;   void vw_settle(void)            the new picture is up: the old one's tiles go
;   void vw_dark(void)              the picture is stale: dark cells (one that is
;                                   coming keeps coming)
;   void vw_upload(void)            the tiles and the names to the chip again
;
; The cartridge's RAM is in slot 2, half 0 always but in here, where half 1
; comes in and goes again. IX and IY are the compiler's; the other set of
; registers is used (smsint.asm keeps it).

        INCLUDE "smstab.inc"
        INCLUDE "proto.inc"

        SECTION code_user

        PUBLIC  _view_begin, _view_feed, _vw_init, _vw_settle, _vw_dark, _vw_upload
        PUBLIC  _view_sv, _view_whole, _view_hdr, _view_done, _view_dry
        PUBLIC  _vw_over, _vw_short, vw_names
        EXTERN  sms_ram0, sms_ram1, vdp_wr, st_ink, _flip_req, _sat_req, _spr_hold, _sp_none

        defc    VDP_LINE = $7E          ; the line the beam is on
        defc    LINES = $D900           ; eight lines of 128 bytes (mkrom.py keeps it clear)
        defc    VR_NAMES = $3800

; half 0: the names of what shows, and of what is being made, 17 rows of 64
        defc    SHOWN = $8000
        defc    COMING = $8440
        defc    vw_names = SHOWN
; half 1: the tiles, then for each its use, what it holds, its chain
        defc    TILES = $8000
        defc    T_REFS = TILES + PIC_TILES * 32 ; the cells that show it (255: that or more)
        defc    T_FLAG = T_REFS + PIC_TILES     ; bit 0: the coming picture has it; bit 1: it is in a chain
        defc    T_SUM = T_FLAG + PIC_TILES
        defc    T_NEXT = T_SUM + PIC_TILES      ; the next in its chain, 0 none (tile 0 is in none)
        defc    HEADS = T_NEXT + PIC_TILES * 2  ; 256 chains

        defc    ROWS = 17

; ---- start-up ----
_vw_init:
        xor     a
        ld      (_view_dry),a
        ld      (_view_done),a
        ld      (_view_whole),a
        ld      (_vw_over),a
        ld      (_vw_short),a
        ld      (vw_due),a
        ld      (vw_state),a
        ld      hl,SHOWN
        ld      de,SHOWN + 1
        ld      bc,ROWS * 128 - 1
        ld      (hl),a
        ldir
        call    sms_ram1
        ld      hl,TILES
        ld      de,TILES + 1
        ld      bc,$2FFF
        ld      (hl),0
        ldir
        ld      hl,SOLIDS
        ld      (vw_try),hl
        ; tile N is all colour N
        ld      hl,TILES
        ld      c,0
vi_tile:
        ld      b,8
vi_line:
        ld      d,c
        ld      e,4
vi_plane:
        rr      d
        sbc     a,a
        ld      (hl),a
        inc     hl
        dec     e
        jr      nz,vi_plane
        djnz    vi_line
        inc     c
        ld      a,c
        cp      SOLIDS
        jr      nz,vi_tile
        jp      sms_ram0

; ---- a scene begins ----
_view_begin:
        ld      hl,2
        add     hl,sp
        ld      a,(hl)
        ld      (_view_sv),a
vb_up:  ld      a,(_flip_req)           ; (the last one goes up first)
        or      a
        jr      nz,vb_up
        call    _vw_settle
        call    unmark                  ; (one given up)
        xor     a
        ld      (_view_whole),a
        ld      (_view_done),a
        ld      (_vw_over),a
        ld      (vw_due),a
        ld      (vw_got),a
        ld      (vw_row),a
        ld      (vw_line),a
        ld      (vw_slots),a
        ld      (vw_last),a
        ld      (vw_x),a
        ld      hl,LINES
        ld      (vw_at),hl
        ld      a,1
        ld      (vw_state),a
        ret

; unmark: no tile is the coming picture's
unmark: call    sms_ram1
        ld      hl,T_FLAG
        ld      bc,PIC_TILES
um_l:   res     0,(hl)
        inc     hl
        dec     c
        jr      nz,um_l
        dec     b
        jp      p,um_l
        jp      sms_ram0

; ---- its bytes ----
_view_feed:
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
        ld      a,(vw_state)
        dec     a
        jr      z,vf_head
        dec     a
        jr      z,vf_runs
        dec     a
        ret     nz                      ; (no scene is coming)
        call    vf_place
        exx                             ; a long run's length was still to come
        ld      a,2
        ld      (vw_state),a
        jp      vf_long

vf_head:
        ld      a,(vw_got)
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
        ld      a,(vw_got)
        inc     a
        ld      (vw_got),a
        cp      SCENE_HDR
        jr      z,vh_done
        djnz    vh_byte
        ret
vh_done:
        ld      a,2
        ld      (vw_state),a
        dec     b
        ret     z

; the rows. In the other set of registers, from one byte to the next:
;   HL  the byte of LINES the row has come to
;   E   the pixel
;   C   the run's colour, D its pixels (0: 256)
vf_runs:
        call    vf_place
        exx
vf_next:
        ld      a,(hl)
        inc     hl
        cp      ROW_REPEAT
        jp      nc,vf_again
        ld      c,a
        rrca
        rrca
        rrca
        rrca
        and     15
        ld      de,st_ink
        add     a,e
        ld      e,a
        jr      nc,vf_ink
        inc     d
vf_ink: ld      a,(de)
        ld      e,a                     ; its colour
        ld      a,c
        and     15
        jr      z,vf_more
        ld      c,a
        ld      a,e
        exx
        ld      c,a
        exx
        ld      a,c
        exx
        ld      d,a
        jr      draw

vf_more:                                ; its length is the next byte's, and 16
        ld      a,e
        exx
        ld      c,a
        exx
        dec     b
        jr      z,vf_wait
vf_long:
        ld      a,(hl)
        inc     hl
        add     a,16
        exx
        ld      d,a

; draw: D pixels of colour C from pixel E on, at HL (the other set in)
draw:   bit     0,e
        jr      z,dr_even
        ld      a,(hl)                  ; the right one of a byte's two
        and     $F0
        or      c
        ld      (hl),a
        inc     hl
        inc     e
        dec     d
        jr      z,dr_end
dr_even:
        ld      a,d
        dec     a
        srl     a
        inc     a
        ld      b,a                     ; the bytes it has a pixel in
        ld      a,e
        add     a,d
        ld      e,a
        ld      a,c
        rlca
        rlca
        rlca
        rlca
        or      c
        ld      d,a
        ld      a,b
        and     7
        jr      z,dr_whole
dr_one: ld      (hl),d
        inc     hl
        dec     a
        jr      nz,dr_one
dr_whole:
        ld      a,b
        rrca
        rrca
        rrca
        and     31
        jr      z,dr_filled
        ld      b,a
        ld      a,d
dr_eight:
        ld      (hl),a
        inc     hl
        ld      (hl),a
        inc     hl
        ld      (hl),a
        inc     hl
        ld      (hl),a
        inc     hl
        ld      (hl),a
        inc     hl
        ld      (hl),a
        inc     hl
        ld      (hl),a
        inc     hl
        ld      (hl),a
        inc     hl
        djnz    dr_eight
dr_filled:
        bit     0,e                     ; half a byte too many: the next run has the rest of it
        jr      z,dr_end
        dec     hl
dr_end: ld      a,e
        or      a
        call    z,line_in
        exx
        dec     b
        jp      nz,vf_next
vf_keep:
        exx
        ld      (vw_at),hl
        ld      a,e
        ld      (vw_x),a
        ld      a,c
        ld      (vw_ink),a
        exx
        ret
vf_wait:
        ld      a,3
        ld      (vw_state),a
        jr      vf_keep

; vf_place: the other set's registers as they were left (that set is in)
vf_place:
        exx
        ld      hl,(vw_at)
        ld      a,(vw_x)
        ld      e,a
        ld      a,(vw_ink)
        ld      c,a
        ret

; the row above again, 1 to 16 times: it is counted, not copied, but for the
; first of eight, whose row above is the last eight's
vf_again:
        and     15
        inc     a
        exx
        ld      b,a                     ; the rows still to come
va_more:
        ld      a,(vw_line)
        or      a
        jr      nz,va_count
        ld      a,(vw_last)
        or      a
        jr      z,va_first
        ld      h,a                     ; that row into the first place
        ld      l,0
        srl     h
        rr      l
        ld      de,LINES
        add     hl,de
        ld      a,8
va_16:  push    bc
        ld      bc,16
        ldir
        pop     bc
        dec     a
        jr      nz,va_16
va_first:
        ld      hl,LINES + 128
        ld      a,1
        ld      (vw_slots),a
        ld      (vw_line),a
        ld      (vw_many),a
        djnz    va_count
        jr      va_done
va_count:
        ld      a,(vw_line)
        ld      c,a
        ld      a,8
        sub     c                       ; what the eight still want
        cp      b
        jr      c,va_fill
        ld      a,b
va_fill:
        ld      c,a                     ; this many of them here
        push    hl
        ld      de,(vw_slots)           ; (a byte: the next is vw_zero)
        ld      hl,vw_many - 1
        add     hl,de
        ld      a,(hl)
        add     a,c
        ld      (hl),a
        pop     hl
        ld      a,(vw_line)
        add     a,c
        ld      (vw_line),a
        ld      e,a
        ld      a,b
        sub     c
        ld      b,a
        ld      a,e
        cp      8
        call    z,li_eight
        ld      a,b
        or      a
        jp      nz,va_more
va_done:
        ld      e,0
        exx
        dec     b
        jp      nz,vf_next
        jp      vf_keep

; line_in: a row of runs is whole; after eight rows, their cells. (HL: the
; next one's place, E: 0. B kept)
line_in:
        push    hl
        ld      hl,vw_slots
        ld      e,(hl)
        inc     (hl)
        ld      d,0
        ld      hl,vw_many
        add     hl,de
        ld      (hl),1
        ld      e,0
        pop     hl
        ld      a,(vw_line)
        inc     a
        ld      (vw_line),a
        cp      8
        ret     nz
li_eight:
        ld      a,(vw_state)            ; (nothing past the last line)
        or      a
        jr      z,li_top
        push    bc
        push    ix
        call    cells
        pop     ix
        pop     bc
li_top: ld      hl,vw_slots
        ld      a,(hl)
        ld      (hl),0
        dec     a
        ld      (vw_last),a
        xor     a
        ld      (vw_line),a
        ld      e,a
        ld      hl,LINES
        ret

; ---- a row of cells ----
cells:  ld      hl,LINES
        ld      de,vw_new
        call    sms_ram1
ce_cell:
        ; all one color?
        push    hl
        ld      a,(hl)
        rrca
        rrca
        rrca
        rrca
        cp      (hl)
        jr      nz,ce_mixed
        ex      af,af'
        ld      a,(vw_slots)
        ld      bc,125
ce_line:
        ex      af,af'
        cp      (hl)
        jr      nz,ce_mixed
        inc     l
        cp      (hl)
        jr      nz,ce_mixed
        inc     l
        cp      (hl)
        jr      nz,ce_mixed
        inc     l
        cp      (hl)
        jr      nz,ce_mixed
        add     hl,bc
        ex      af,af'
        dec     a
        jr      nz,ce_line
        ex      af,af'
        and     15
        ld      (de),a
        inc     de
        xor     a
        ld      (de),a
        inc     de
        jr      ce_next
ce_mixed:
        pop     hl
        push    hl
        push    de
        call    planes
        call    find
        pop     de
        ld      a,l
        ld      (de),a
        inc     de
        ld      a,h
        ld      (de),a
        inc     de
ce_next:
        pop     hl
        inc     l
        inc     l
        inc     l
        inc     l
        ld      a,l
        cp      128
        jp      nz,ce_cell
        call    sms_ram0
        ; its names with the coming picture's
        ld      a,(vw_row)
        call    row_at
        ld      de,COMING
        add     hl,de
        ex      de,hl
        ld      hl,vw_new
        ld      bc,64
        ldir
        ld      a,(_vw_over)
        or      a
        ld      a,(vw_row)
        call    nz,put_up
        ld      a,(vw_row)
        inc     a
        ld      (vw_row),a
        cp      ROWS
        ret     nz
        xor     a
        ld      (vw_state),a
        inc     a
        ld      (_view_whole),a
        ld      (_view_done),a
        ld      (vw_due),a
        ret

; row_at: HL = 64 A (DE kept)
row_at: ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ret

; planes: the cell at HL of LINES into vw_cell as the chip has it, a line
; four bytes, a bit of each pixel in each; a line of one color is that
; color's tile's (half 1 is in), and one that comes again is copied
planes: ld      ix,vw_many
        ld      de,vw_cell
        ld      a,(vw_slots)
pl_line:
        ld      (vw_count),a
        push    hl
        ld      a,(hl)
        inc     hl                      ; (the last cell's page ends)
        cp      (hl)
        jr      nz,pl_mixed
        inc     hl
        cp      (hl)
        jr      nz,pl_mixed
        inc     hl
        cp      (hl)
        jr      nz,pl_mixed
        ld      b,a
        rrca
        rrca
        rrca
        rrca
        cp      b
        jr      nz,pl_mixed
        and     15                      ; (32 times a color: under 256)
        rrca
        rrca
        rrca
        ld      l,a
        ld      h,TILES / 256
        dec     a                       ; (the ninth's is a page on)
        jr      nz,pl_low
        ld      l,a
        inc     h
pl_low: ldi
        ldi
        ldi
        ldi
        jr      pl_again
pl_mixed:
        pop     hl
        push    hl
        push    de
        REPT    4
        ld      a,(hl)
        inc     hl
        rlca
        rl      e
        rlca
        rl      d
        rlca
        rl      c
        rlca
        rl      b
        rlca
        rl      e
        rlca
        rl      d
        rlca
        rl      c
        rlca
        rl      b
        ENDR
        pop     hl
        ld      (hl),b
        inc     hl
        ld      (hl),c
        inc     hl
        ld      (hl),d
        inc     hl
        ld      (hl),e
        inc     hl
        ex      de,hl
pl_again:
        ld      a,(ix+0)
        inc     ix
        dec     a
        jr      z,pl_next
        ld      hl,-4
        add     hl,de
        add     a,a
        add     a,a
        ld      c,a
        ld      b,0
        ldir
pl_next:
        pop     hl
        ld      bc,128
        add     hl,bc
        ld      a,(vw_count)
        dec     a
        jp      nz,pl_line
        ret

; find: the tile that is vw_cell, HL its number: one held, or a new one
; (half 1 is in, and stays)
find:   ld      hl,vw_cell
        xor     a
        ld      b,8
fi_sum: rlca
        add     a,(hl)
        inc     hl
        rlca
        add     a,(hl)
        inc     hl
        rlca
        add     a,(hl)
        inc     hl
        rlca
        xor     (hl)
        inc     hl
        djnz    fi_sum
        ld      (vw_sum),a
        ld      l,a
        ld      h,0
        add     hl,hl
        ld      de,HEADS
        add     hl,de
fi_chain:                               ; HL: where the next one's number is
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        ld      a,d
        or      e
        jr      z,fi_new
        push    de
        ex      de,hl
        call    tile_at                 ; HL: its bytes
        ld      de,vw_cell
        ld      b,32
fi_same:
        ld      a,(de)
        cp      (hl)
        jr      nz,fi_other
        inc     de
        inc     l
        djnz    fi_same
        pop     hl                      ; this one
        ld      de,T_FLAG
        ex      de,hl
        add     hl,de
        set     0,(hl)
        ex      de,hl
        ret
fi_other:
        pop     hl
        add     hl,hl
        ld      de,T_NEXT
        add     hl,de
        jr      fi_chain

fi_new: call    spare                   ; HL: a tile nobody has
        jr      c,fi_none
        push    hl
        call    unchain
        ld      hl,(vw_sum)             ; into its chain, first
        ld      h,0
        add     hl,hl
        ld      de,HEADS
        add     hl,de
        pop     de                      ; DE: the tile
        ld      c,(hl)
        ld      (hl),e
        inc     hl
        ld      b,(hl)
        ld      (hl),d                  ; BC: the one that was
        ld      hl,T_NEXT
        add     hl,de
        add     hl,de
        ld      (hl),c
        inc     hl
        ld      (hl),b
        ld      hl,T_SUM
        add     hl,de
        ld      a,(vw_sum)
        ld      (hl),a
        ld      hl,T_FLAG
        add     hl,de
        ld      (hl),3
        push    de
        ex      de,hl
        call    tile_at
        ex      de,hl
        ld      hl,vw_cell
        ld      bc,32
        ldir
        ld      a,(_view_dry)
        or      a
        jr      nz,fi_made
        pop     hl
        push    hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ex      de,hl
        ld      hl,vw_cell
        ld      bc,32
        call    vdp_wr
fi_made:
        pop     hl
        ret
fi_none:                                ; (more in one picture than there can be: its first pixel's colour)
        ld      hl,_vw_short
        inc     (hl)
        ld      hl,vw_cell
        ld      bc,$0400
fn_bit: ld      a,(hl)
        inc     hl
        rlca
        rr      c
        djnz    fn_bit
        ld      a,c
        rrca
        rrca
        rrca
        rrca
        and     15
        ld      l,a
        ld      h,0
        ret

; tile_at: HL the bytes of tile HL (half 1). DE goes
tile_at:
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,TILES
        add     hl,de
        ret

; unchain: tile HL out of the chain it is in, if any
unchain:
        ld      d,h
        ld      e,l
        ld      bc,T_FLAG
        add     hl,bc
        bit     1,(hl)
        ret     z
        ld      hl,T_SUM
        add     hl,de
        ld      l,(hl)
        ld      h,0
        add     hl,hl
        ld      bc,HEADS
        add     hl,bc
uc_l:   ld      c,(hl)
        inc     hl
        ld      b,(hl)                  ; BC: the next, HL: its high byte's place
        ld      a,c
        cp      e
        jr      nz,uc_no
        ld      a,b
        cp      d
        jr      z,uc_is
uc_no:  ld      a,b
        or      c
        ret     z                       ; (it was not there)
        ld      hl,T_NEXT
        add     hl,bc
        add     hl,bc
        jr      uc_l
uc_is:  push    hl
        ld      hl,T_NEXT
        add     hl,de
        add     hl,de
        ld      c,(hl)
        inc     hl
        ld      b,(hl)
        pop     hl
        ld      (hl),b
        dec     hl
        ld      (hl),c
        ret

; spare: HL a tile that shows nowhere and is not the coming picture's; C:
; there is none, however much of the old picture goes
spare:  call    look
        ret     nc
        ld      a,(_vw_over)
        or      a
        jr      nz,sp_dark
        inc     a
        ld      (_vw_over),a
        ld      (_spr_hold),a           ; (what stands on the old one goes)
        xor     a
        ld      (_sat_req),a
        call    _sp_none
        call    sms_ram0
        ld      a,(vw_row)
        ld      (vw_low),a
        xor     a
sp_row: ld      hl,vw_row
        cp      (hl)
        jr      z,sp_again
        push    af
        call    put_up
        pop     af
        inc     a
        jr      sp_row
sp_dark:
        call    sms_ram0
        ld      hl,vw_row
        ld      a,(vw_low)
        cp      (hl)
        jr      nc,sd_row
        ld      a,(hl)                  ; (those over us are the new one's)
        ld      (vw_low),a
sd_row: cp      ROWS
        jr      nc,sp_none
        ld      hl,vw_going             ; a row of the old picture under us
        ld      b,64
sd_z:   ld      (hl),0
        inc     hl
        djnz    sd_z
        call    replace
        ld      hl,vw_low
        inc     (hl)
sp_again:
        call    sms_ram1
        jr      spare
sp_none:
        call    sms_ram1
        scf
        ret

; look: from after the one it last found to the end, then from the first
look:   ld      hl,PIC_TILES - 1
        ld      de,(vw_try)
        or      a
        sbc     hl,de
        ld      b,h
        ld      c,l
        ld      hl,T_REFS + 1
        add     hl,de
        call    lk_free
        ret     nc
        ld      hl,T_REFS + SOLIDS
        ld      bc,PIC_TILES - SOLIDS
lk_free:                                ; BC of them from HL on: one with no cells, not marked
        ld      a,b
        or      c
        scf
        ret     z
        xor     a
        cpir
        scf
        ret     nz
        ld      de,PIC_TILES - 1
        add     hl,de
        bit     0,(hl)
        jr      z,lk_yes
        or      a
        sbc     hl,de
        jr      lk_free
lk_yes: ld      de,T_FLAG
        or      a
        sbc     hl,de
        ld      (vw_try),hl             ; (NC)
        ret

; put_up: row A of the coming picture is what shows there (half 0 is in)
put_up: push    af
        call    row_at
        ld      de,COMING
        add     hl,de
        ld      de,vw_going
        ld      bc,64
        ldir
        pop     af
; replace: vw_going in place of row A's names, on the screen and in SHOWN,
; and in the counts
replace:
        push    af
        call    row_at
        push    hl
        ld      de,SHOWN
        add     hl,de
        push    hl
        ld      de,vw_gone
        ld      bc,64
        ldir
        pop     de
        ld      hl,vw_going
        ld      bc,64
        ldir
        call    sms_ram1
        ld      hl,vw_going             ; (first: a tile in both is never free)
        call    count_row
        ld      hl,vw_gone
        ld      b,32
rp_less:
        ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        push    hl
        ld      hl,T_REFS
        add     hl,de
        ld      a,(hl)
        inc     a                       ; (255: nobody knows how many)
        jr      z,rp_keep
        dec     (hl)
rp_keep:
        pop     hl
        djnz    rp_less
        call    sms_ram0
        pop     hl
        pop     af
        add     a,a
        add     a,a
        add     a,a
        ld      b,a                     ; its first line less 8
        ld      a,(_view_dry)
        or      a
        ret     nz
rp_beam:                                ; not while the beam is on it or comes to
        in      a,(VDP_LINE)            ; it: 64 bytes take eight lines
        inc     a
        sub     b
        cp      18
        jr      c,rp_beam
        ld      de,VR_NAMES + 64
        add     hl,de
        ex      de,hl
        ld      hl,vw_going
        ld      bc,64
        jp      vdp_wr

; count_row: a cell more for each of the 32 names at HL (half 1)
count_row:
        ld      b,32
cr_l:   ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        push    hl
        ld      hl,T_REFS
        add     hl,de
        inc     (hl)
        jr      nz,cr_ok
        dec     (hl)
cr_ok:  pop     hl
        djnz    cr_l
        ret

; ---- the new picture is up ----
_vw_settle:
        ld      a,(vw_due)
        or      a
        ret     z
        xor     a
        ld      (vw_due),a
        ld      a,(_view_done)          ; (whole, but never shown)
        or      a
        ret     nz
        ld      hl,COMING
        ld      de,SHOWN
        ld      bc,ROWS * 64
        ldir
; the counts made again from what shows
recount:
        call    sms_ram1
        ld      hl,T_REFS
        ld      de,T_REFS + 1
        ld      bc,PIC_TILES - 1
        ld      (hl),0
        ldir
        xor     a
rc_row: push    af
        call    sms_ram0
        pop     af
        push    af
        call    row_at
        ld      de,SHOWN
        add     hl,de
        ld      de,vw_going
        ld      bc,64
        ldir
        call    sms_ram1
        ld      hl,vw_going
        call    count_row
        pop     af
        inc     a
        cp      ROWS
        jr      nz,rc_row
        jp      sms_ram0

; ---- the picture is stale ----
_vw_dark:
        xor     a
        ld      (_flip_req),a
        ld      (vw_due),a
        ld      (_view_done),a
        ld      hl,SHOWN
        ld      de,SHOWN + 1
        ld      bc,ROWS * 64 - 1
        ld      (hl),a
        ldir
        call    recount
        ld      a,(_view_dry)
        or      a
        ret     nz
vd_names:
        ld      hl,SHOWN
        ld      de,VR_NAMES + 64
        ld      bc,ROWS * 64
        jp      vdp_wr

; ---- all of it to the chip ----
_vw_upload:
        call    sms_ram1
        ld      hl,TILES
        ld      de,0
        ld      bc,PIC_TILES * 32
        call    vdp_wr
        call    sms_ram0
        jr      vd_names

        SECTION bss_user
_view_sv:       defs    1               ; the scene held, or coming
_view_whole:    defs    1               ; ...all of it
_view_done:     defs    1               ; ...and not yet asked to be shown
_view_dry:      defs    1               ; the chip's memory is the words'
_view_hdr:      defs    SCENE_HDR
_vw_over:       defs    1               ; the coming picture is drawn over the one that shows
_vw_short:      defs    1               ; (for the rigs: cells there was no tile for)
vw_due:         defs    1               ; a picture is whole and its names not yet SHOWN's
vw_state:       defs    1               ; 0 none, 1 the header, 2 runs, 3 a long run's length
vw_got:         defs    1               ; bytes of the header
vw_at:          defs    2               ; where the row has come to (vf_runs)
vw_x:           defs    1
vw_ink:         defs    1
vw_line:        defs    1               ; the rows of the eight that have come
vw_slots:       defs    1               ; ...and the different ones LINES has for them,
vw_zero:        defs    1
vw_many:        defs    8               ; ...how many times each,
vw_last:        defs    1               ; and which was the last eight's last
vw_row:         defs    1               ; the row of cells
vw_low:         defs    1               ; the old picture's first row that still shows
vw_try:         defs    2
vw_sum:         defs    2               ; (a byte, read as two)
vw_count:       defs    1
vw_cell:        defs    32
vw_new:         defs    64
vw_going:       defs    64
vw_gone:        defs    64
