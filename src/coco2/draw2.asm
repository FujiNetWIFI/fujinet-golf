*
* draw2.asm -- the CoCo 1/2's drawing (src/coco/scr.c, src/coco/view.c):
* PMODE 3 at $1000 (src/coco2/video.c). A byte is four pixels, two bits
* each, the leftmost in the high bits; a line is 32 bytes.
*
* The picture is the screen's lines 8-143 (TOP: rows of the picture count
* from it). A class is a fill four pixels wide and four rows high
* (gen/coco/tab2.asm: a byte for each of the four rows), so a row repeated
* is not the bytes above again but the same runs with the next row's
* bytes: the row's bytes of the stream are kept for that (vw_keep). A run
* is drawn to its byte's end whatever its length: the run after it draws
* over what was not its own, and a row is always drawn left to right.
*
* CMOC's calls: the arguments on the stack, two bytes each (a byte in the
* low one), the first at 2,s; U and Y kept.
*
        section hicode

        import  _font2
        import  _vw_row,_vw_x,_vw_st,_vw_cls,_vw_dry,_vw_fills,_vw_keep,_vw_kn,_vw_kdone
        export  _sc_fill,_tx_run,_tx_same,_vw_feed,_bx_save,_bx_rest,_px_rect,_gf_draw

SCREEN  equ     $1000
TOP     equ     8
VIEWW   equ     128
VIEWH   equ     136
KEEPN   equ     144             ; vw_keep (src/coco/view.c): a row is 129 bytes at most

* X: the first byte of screen line B
line_at lda     #32
        mul
        addd    #SCREEN
        tfr     d,x
        rts

* void sc_fill(uint8_t y, uint8_t n, uint8_t b)
*   screen lines y..y+n-1, all 32 bytes of each, b (four pixels).
*   (3,s y, 5,s n, 7,s b.)
_sc_fill
        ldb     3,s
        bsr     line_at
        lda     5,s
        beq     @x
        ldb     #32
        mul                     ; the bytes: 6144 at most
        pshs    u
        tfr     d,u
        lda     9,s             ; (b: U's two bytes deeper)
@fill   sta     ,x+
        leau    -1,u
        cmpu    #0
        bne     @fill
        puls    u
@x      rts

* void tx_run(uint8_t row, uint8_t col, const uint8_t *chars, uint8_t n,
*             const uint8_t *tab)
*   n cells of text row `row` from column col, their characters at chars
*   (32-95; lower case as upper, the stick's arrows, anything
*   else a space); tab: a glyph row's nibble -> a byte (three pixels and a
*   gap, each the ink or the ground). A cell is a byte by 8 lines.
*   (After pshs u,y: 7,s row, 9,s col, 10,s chars, 13,s n, 14,s tab.)
_tx_run
        pshs    u,y
        tst     13,s
        beq     @x
        ldb     7,s
        lslb
        lslb
        lslb
        bsr     line_at
        ldb     9,s
        abx
        tfr     x,u             ; U: the first cell's top line
        ldy     14,s
@cell   ldx     10,s
        ldb     ,x+
        stx     10,s
        cmpb    #$1C
        blo     @sp
        cmpb    #$20
        bhs     @asc
        leax    arrows-$1C,pcr
        ldb     b,x
@asc    cmpb    #96
        blo     @up
        subb    #32             ; lower case as upper
@up     subb    #32
        cmpb    #64
        blo     @ok
@sp     clrb
@ok     clra
        lslb
        rola
        lslb
        rola
        lslb
        rola                    ; D = glyph * 8
        addd    #_font2
        tfr     d,x
        lda     #8
@line   ldb     ,x+             ; the row's nibble
        ldb     b,y             ; its byte
        stb     ,u
        leau    32,u
        deca
        bne     @line
        leau    -255,u          ; 8 lines up, a cell on
        dec     13,s
        bne     @cell
@x      puls    y,u,pc

arrows  fcb     $5E,$5C,$3C,$3E ; ^ and \ are drawn as arrows up and down; < and >

* uint8_t tx_same(const uint8_t *cp, const char *s, uint8_t n)
*   how many of s's first n characters the cells at cp hold already
*   (2,s cp, 4,s s, 7,s n.)
_tx_same
        pshs    u
        ldx     4,s
        ldu     6,s
        ldb     9,s
        beq     @x
@l      lda     ,u+
        cmpa    ,x+
        bne     @x
        decb
        bne     @l
@x      negb                    ; n less those left
        addb    9,s
        puls    u,pc

* ---- the picture ----

* a run: class A, B pixels from vw_x (no further than the row's end), in
* the row's bytes of the class's fill
run     sta     vw_c
        lda     #VIEWW
        suba    _vw_x           ; what the row has left
        sta     vw_n
        cmpb    vw_n
        bhs     @fits
        stb     vw_n
@fits   tst     _vw_dry
        bne     @adv
        lda     vw_c
        lsla
        lsla
        sta     vw_c
        lda     _vw_row
        anda    #3
        adda    vw_c
        ldx     _vw_fills
        lda     a,x
        sta     vw_c            ; the fill's byte for this row
        ldb     _vw_row
        addb    #TOP
        lbsr    line_at
        ldb     _vw_x
        lsrb
        lsrb
        abx                     ; the byte
        ldb     _vw_x
        andb    #3
        beq     @whole
        leay    keepl,pcr       ; from a pixel inside a byte: to its end
        lda     ,x
        eora    vw_c
        anda    b,y
        eora    vw_c
        sta     ,x+
        negb
        addb    #4              ; the pixels that was
        stb     vw_t
        ldb     vw_n
        subb    vw_t
        bls     @adv            ; (no more than them)
        bra     @cnt
@whole  ldb     vw_n
@cnt    addb    #3              ; the bytes the rest are in, each whole
        lsrb
        lsrb
        lda     vw_c
@fill   sta     ,x+
        decb
        bne     @fill
@adv    ldb     _vw_x
        addb    vw_n
        stb     _vw_x
        cmpb    #VIEWW
        blo     @ret
        clr     _vw_x
        inc     _vw_row
        lda     #1
        sta     _vw_kdone       ; what is kept is a whole row
@ret    rts

* the bits of a byte a run starting at its pixel 1, 2 or 3 keeps
keepl   fcb     $00,$C0,$F0,$FC

* a byte of the stream kept, for the rows that repeat this one
keep    tst     _vw_kdone
        beq     @on
        clr     _vw_kdone       ; the first of a new row
        clr     _vw_kn
@on     lda     _vw_kn
        cmpa    #KEEPN
        bhs     @x
        ldx     #_vw_keep
        stb     a,x
        inc     _vw_kn
@x      rts

* void vw_feed(const uint8_t *p, uint8_t n)
*   n bytes of a scene's rows: a run is class << 4 | length (1-15), or
*   class << 4 and then length - 16; $F0 | k is the row above k + 1 times
*   more. (After pshs u,y: 6,s p, 9,s n.)
_vw_feed
        pshs    u,y
        ldu     6,s
@loop   lda     9,s
        beq     @out
        deca
        sta     9,s
        lda     _vw_row
        cmpa    #VIEWH
        bhs     @out            ; whole: the rest is nothing
        ldb     ,u+
        tst     _vw_st
        bne     @len
        cmpb    #$F0
        bhs     @rep
        bsr     keep
        tfr     b,a
        lsra
        lsra
        lsra
        lsra
        andb    #15
        bne     @short
        sta     _vw_cls         ; the length follows
        inc     _vw_st
        bra     @loop
@short  lbsr    run
        bra     @loop
@len    bsr     keep
        clr     _vw_st
        lda     _vw_cls
        addb    #16
        bcc     @run
        ldb     #255            ; (more than a row has)
@run    lbsr    run
        bra     @loop
@rep    andb    #15
        incb
        pshs    b
@again  lda     _vw_row
        cmpa    #VIEWH
        bhs     @repx
        bsr     replay
        dec     ,s
        bne     @again
@repx   leas    1,s
        bra     @loop
@out    puls    y,u,pc

* the row kept, as the next row (no row kept: a row passed over)
replay  tst     _vw_kdone
        bne     @go
        inc     _vw_row
        rts
@go     ldy     #_vw_keep
        lda     _vw_kn
        pshs    a
@next   tst     ,s
        beq     @x
        dec     ,s
        ldb     ,y+
        tfr     b,a
        lsra
        lsra
        lsra
        lsra
        andb    #15
        bne     @put
        tst     ,s
        beq     @x
        dec     ,s
        ldb     ,y+
        addb    #16
        bcc     @put
        ldb     #255
@put    pshs    y
        lbsr    run
        puls    y
        lda     _vw_x           ; (the row ended: no more of it)
        bne     @next
@x      leas    1,s
        tst     _vw_x           ; (a row cut short: ended all the same)
        beq     @r
        clr     _vw_x
        inc     _vw_row
@r      rts

* ---- what moves ----

* void bx_save(uint8_t *buf, uint8_t col, uint8_t row, uint8_t w, uint8_t h)
* void bx_rest(const uint8_t *buf, ...)
*   a box of the picture, w bytes from byte col, h rows from row, into buf
*   or back from it. (bx_rest with h 1 puts a row of anything.)
*   (After pshs u,y: 6,s buf, 9,s col, 11,s row, 13,s w, 15,s h.)
_bx_save
        clr     bx_dir
        bra     box
_bx_rest
        lda     #1
        sta     bx_dir
box     pshs    u,y
        ldu     6,s
        ldb     11,s
        addb    #TOP
        lbsr    line_at
        ldb     9,s
        abx
@row    tst     15,s
        beq     @out
        ldb     13,s
        beq     @out
        pshs    x
        tst     bx_dir
        bne     @rest
@sv     lda     ,x+
        sta     ,u+
        decb
        bne     @sv
        bra     @nx
@rest   lda     ,u+
        sta     ,x+
        decb
        bne     @rest
@nx     puls    x
        leax    32,x
        dec     15,s
        bra     @row
@out    puls    y,u,pc

* void px_rect(uint16_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c)
*   w pixels by h rows of colour c, from pixel x of the picture's row y.
*   (After pshs u,y: 7,s x, 9,s y, 11,s w, 13,s h, 15,s c.)
_px_rect
        pshs    u,y
        ldb     15,s
        lda     #$55
        mul
        stb     15,s            ; c in all four pixels
        leau    keepp,pcr
@row    tst     13,s
        beq     @out
        ldb     9,s
        addb    #TOP
        lbsr    line_at
        ldb     7,s
        lsrb
        lsrb
        abx                     ; the byte
        ldb     7,s
        andb    #3              ; the pixel in it
        lda     11,s
        beq     @nx
        pshs    a
@px     lda     ,x
        eora    16,s            ; (c: the counter's byte deeper)
        anda    b,u
        eora    16,s
        sta     ,x
        incb
        cmpb    #4
        blo     @same
        clrb
        leax    1,x
@same   dec     ,s
        bne     @px
        leas    1,s
@nx     inc     9,s
        dec     13,s
        bra     @row
@out    puls    y,u,pc

* the bits of a byte a pixel leaves alone
keepp   fcb     $3F,$CF,$F3,$FC

* void gf_draw(const uint8_t *art, uint16_t x, uint8_t row, uint8_t h,
*              const uint8_t *under)
*   the golfer: h rows from the picture's row `row`, his left edge at pixel
*   x. A row of the art is four bytes of colour (0 where he is not) and
*   four of mask (his pixels set). He is made over `under`, the bytes that
*   were there (five a row, from the byte x is in), and all five are
*   written: a new pose takes the old one's place with nothing between.
*   A pixel inside a byte: each byte times 64, 16 or 4 is the part that
*   stays (the high byte) and the part for the byte after (the low one).
*   (After pshs u,y: 6,s art, 9,s x, 11,s row, 13,s h, 14,s under.)
_gf_draw
        pshs    u,y
        ldb     9,s
        andb    #3
        leax    gfmul,pcr
        lda     b,x
        sta     gf_mul          ; 0: no shift
        ldb     11,s
        addb    #TOP
        lbsr    line_at
        ldb     9,s
        lsrb
        lsrb
        abx                     ; X: the screen
        ldu     6,s             ; U: the art
        ldy     14,s            ; Y: what is under
@row    tst     13,s
        beq     @out
        clr     gf_cc           ; what the byte before left for this one
        clr     gf_cm
        lda     #4
        sta     gf_n
@byte   lda     4,u             ; the mask
        ldb     gf_mul
        beq     @m0
        mul
        bra     @m1
@m0     clrb
@m1     ora     gf_cm
        stb     gf_cm
        coma
        anda    ,y+             ; what shows through
        sta     gf_t
        lda     ,u+             ; the colour
        ldb     gf_mul
        beq     @c0
        mul
        bra     @c1
@c0     clrb
@c1     ora     gf_cc
        stb     gf_cc
        ora     gf_t
        sta     ,x+
        dec     gf_n
        bne     @byte
        lda     gf_cm           ; the fifth byte: what was left over
        coma
        anda    ,y+
        ora     gf_cc
        sta     ,x
        leax    28,x            ; the next line, four bytes back
        leau    4,u             ; (past the masks)
        dec     13,s
        bra     @row
@out    puls    y,u,pc

gfmul   fcb     0,64,16,4

        section bss
vw_n    rmb     1               ; a run's pixels
vw_c    rmb     1               ; ...its class, then its byte
vw_t    rmb     1
bx_dir  rmb     1
gf_mul  rmb     1
gf_cc   rmb     1
gf_cm   rmb     1
gf_n    rmb     1
gf_t    rmb     1
