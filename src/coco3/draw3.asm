*
* draw3.asm -- the CoCo 3's drawing (src/coco/scr.c, src/coco/view.c): the
* GIME's 320x200 in 16 colours (src/coco3/video.c). A byte is two pixels,
* the left one in the high nibble; HVEN makes a line's stride 256 bytes, so
* line y is in block SCRBLK + y / 32, at $C000 + (y % 32) * 256 once that
* block is in slot 6. Slot 6 goes back to the Disk ROM's block (ROMBLK)
* before anything here returns: DriveWire runs from it.
*
* The picture is the screen's lines 8-175 (TOP: rows of the picture count
* from it). A scene's rows are made in a buffer of 160 bytes (vw_line) and
* copied to the screen a row at a time: a class is one colour whatever its
* row, so a row repeated is the buffer copied again.
*
* CMOC's calls: the arguments on the stack, two bytes each (a byte in the
* low one), the first at 2,s; U and Y kept.
*
        section hicode

        import  _font3
        import  _vw_row,_vw_x,_vw_st,_vw_cls,_vw_dry,_vw_fills,_vw_line
        export  _sc_fill,_tx_run,_tx_same,_vw_feed,_bx_save,_bx_rest,_px_rect,_gf_draw

SCRBLK  equ     $30
ROMBLK  equ     $3E
TOP     equ     8
VIEWW   equ     320
VIEWH   equ     168

* screen line B's block into slot 6; X: its first byte
line_at
        tfr     b,a
        lsra
        lsra
        lsra
        lsra
        lsra
        adda    #SCRBLK
        sta     $FFA6
        andb    #31
        addb    #$C0
        tfr     b,a
        clrb
        tfr     d,x
        rts

rom_back
        lda     #ROMBLK
        sta     $FFA6
        rts

* void sc_fill(uint8_t y, uint8_t n, uint8_t b)
*   screen lines y..y+n-1, all 160 bytes of each, b (two pixels).
*   (After pshs u,y: 7,s y, 9,s n, 11,s b.)
_sc_fill
        pshs    u,y
@next   tst     9,s
        beq     @done
        ldb     7,s
        bsr     line_at
        leau    160,x           ; (filled from the end down: pshu)
        lda     11,s
        tfr     a,b
        tfr     d,x
        tfr     d,y
        lda     #16             ; 16 x 10 bytes
        sta     ,-s
        lda     12,s            ; (b again: the counter moved S)
@fill   pshu    d,x,y
        pshu    d,x
        dec     ,s
        bne     @fill
        leas    1,s
        inc     7,s
        dec     9,s
        bra     @next
@done   bsr     rom_back
        puls    y,u,pc

* void tx_run(uint8_t row, uint8_t col, const uint8_t *chars, uint8_t n,
*             const uint16_t *tab)
*   n cells of text row `row` from column col, their characters at chars
*   (32-127; anything else a space); tab: a glyph row's nibble -> two bytes
*   (four pixels, each the ink or the ground). A cell is 4 bytes by 8
*   lines, and a row never straddles a block.
*   (After pshs u,y: 7,s row, 9,s col, 10,s chars, 13,s n, 14,s tab.)
_tx_run
        pshs    u,y
        tst     13,s
        beq     @x
        ldb     7,s
        lslb
        lslb
        lslb                    ; the row's first line
        bsr     line_at
        ldb     9,s
        lslb
        lslb
        abx
        tfr     x,u             ; U: the first cell's top line
        ldy     14,s
@cell   ldx     10,s
        ldb     ,x+
        stx     10,s
        cmpb    #$20
        bhs     @asc
        cmpb    #$1C
        blo     @asc
        leax    arrows-$1C,pcr  ; the stick's arrows
        ldb     b,x
@asc    subb    #32
        cmpb    #96
        blo     @ok
        clrb
@ok     clra
        lslb
        rola
        lslb
        rola
        lslb
        rola                    ; D = glyph * 8
        addd    #_font3
        tfr     d,x
        lda     #8
        pshs    a
@line   ldb     ,x
        lsrb
        lsrb
        lsrb
        andb    #$1E            ; the high nibble, as a word index
        ldd     b,y
        std     ,u
        ldb     ,x+
        andb    #15
        lslb
        ldd     b,y
        std     2,u
        leau    256,u
        dec     ,s
        bne     @line
        leas    1,s
        leau    -2044,u         ; 8 lines up, a cell on
        dec     13,s
        bne     @cell
@x      lbsr    rom_back
        puls    y,u,pc

arrows  fcb     $7B,$7C,$7D,$7E ; (drawn where the braces, the bar and the tilde were)

* uint8_t tx_same(const uint8_t *cp, const char *s, uint8_t n)
*   how many of s's first n characters the cells at cp hold already
*   (after pshs u: 4,s cp, 6,s s, 9,s n.)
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

* the buffer to the screen as the picture's row vw_row (not when the screen
* is words: vw_dry), and the row counted
emit    tst     _vw_dry
        bne     @skip
        pshs    u,y
        ldb     _vw_row
        addb    #TOP
        lbsr    line_at
        ldu     #_vw_line
        lda     #40             ; 40 x 4 bytes
        pshs    a
@cp     pulu    d,y
        std     ,x++
        sty     ,x++
        dec     ,s
        bne     @cp
        leas    1,s
        lbsr    rom_back
        puls    y,u
@skip   inc     _vw_row
        clra
        clrb
        std     _vw_x
        rts

* a run: class A, vw_n pixels from vw_x (no further than the row's end)
run     ldx     _vw_fills
        lda     a,x
        sta     vw_cc
        ldd     #VIEWW
        subd    _vw_x           ; what the row has left
        cmpd    vw_n
        bhs     @fits
        std     vw_n
@fits   ldx     #_vw_line
        ldd     _vw_x
        lsra
        rorb
        leax    d,x             ; the byte (carry: the pixel is its right one)
        bcc     @even
        lda     ,x
        eora    vw_cc
        anda    #$F0
        eora    vw_cc
        sta     ,x+
        ldd     _vw_x
        addd    #1
        std     _vw_x
        ldd     vw_n
        subd    #1
        std     vw_n
        beq     @end
@even   ldd     vw_n
        addd    _vw_x
        std     _vw_x
        ldd     vw_n
        addd    #1              ; (an odd pixel at the end: its byte whole,
        lsra                    ;  the next run mends the other half)
        rorb
        lda     vw_cc
@fill   sta     ,x+
        decb
        bne     @fill
@end    ldd     _vw_x
        cmpd    #VIEWW
        blo     @ret
        lbsr    emit
@ret    rts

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
@short  clr     vw_n
        stb     vw_n+1
        lbsr    run
        lbra    @loop
@len    clra
        addd    #16
        std     vw_n
        clr     _vw_st
        lda     _vw_cls
        lbsr    run
        lbra    @loop
@rep    andb    #15
        incb
        pshs    b
@again  lda     _vw_row
        cmpa    #VIEWH
        bhs     @repx
        lbsr    emit
        dec     ,s
        bne     @again
@repx   leas    1,s
        lbra    @loop
@out    puls    y,u,pc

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
@row    tst     15,s
        beq     @out
        ldb     11,s
        addb    #TOP
        lbsr    line_at
        ldb     9,s
        abx
        ldb     13,s
        beq     @nx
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
@nx     inc     11,s
        dec     15,s
        bra     @row
@out    lbsr    rom_back
        puls    y,u,pc

* void px_rect(uint16_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c)
*   w pixels by h rows of slot c, from pixel x of the picture's row y.
*   (After pshs u,y: 6,s x, 9,s y, 11,s w, 13,s h, 15,s c.)
_px_rect
        pshs    u,y
        lda     15,s
        lsla
        lsla
        lsla
        lsla
        ora     15,s
        sta     15,s            ; c in both pixels
@row    tst     13,s
        beq     @out
        ldb     9,s
        addb    #TOP
        lbsr    line_at
        ldd     6,s
        lsra
        rorb
        leax    d,x
        ldb     11,s
        beq     @nx
        bcc     @even
        lda     ,x              ; the right pixel of a byte first
        eora    15,s
        anda    #$F0
        eora    15,s
        sta     ,x+
        decb
        beq     @nx
@even   cmpb    #2
        blo     @last
        lda     15,s
@by     sta     ,x+
        subb    #2
        cmpb    #2
        bhs     @by
@last   tstb
        beq     @nx
        lda     ,x              ; the left pixel of the byte after
        eora    15,s
        anda    #$0F
        eora    15,s
        sta     ,x
@nx     inc     9,s
        dec     13,s
        bra     @row
@out    lbsr    rom_back
        puls    y,u,pc

* void gf_draw(const uint8_t *art, uint16_t x, uint8_t row, uint8_t h,
*              const uint8_t *under)
*   the golfer: h rows from the picture's row `row`, his left edge at pixel
*   x (an even one: a pixel of the art is a byte here). The art is 40 rows
*   of 8 bytes, a slot a nibble (0: the picture shows through); the screen
*   has 48 rows for them, so the first of every five is drawn twice. He is
*   made over `under`, the bytes that were there (16 a row), and all 16 are
*   written: a new pose takes the old one's place with nothing between.
*   (After pshs u,y: 6,s art, 8,s x, 11,s row, 13,s h, 14,s under.)
_gf_draw
        pshs    u,y
        ldu     6,s
        ldy     14,s
        clr     gf_six
@row    tst     13,s
        lbeq    @out
        ldb     11,s
        addb    #TOP
        lbsr    line_at
        ldd     8,s
        lsra
        rorb
        leax    d,x
        ldb     #8
@px     lda     ,u
        anda    #$F0
        beq     @u1
        sta     gf_tmp
        lsra
        lsra
        lsra
        lsra
        ora     gf_tmp
        bra     @s1
@u1     lda     ,y
@s1     sta     ,x
        lda     ,u+
        anda    #$0F
        beq     @u2
        sta     gf_tmp
        lsla
        lsla
        lsla
        lsla
        ora     gf_tmp
        bra     @s2
@u2     lda     1,y
@s2     sta     1,x
        leax    2,x
        leay    2,y
        decb
        bne     @px
        lda     gf_six          ; rows 0, 6, 12...: the same art once more
        bne     @adv
        leau    -8,u
@adv    inca
        cmpa    #6
        blo     @keep
        clra
@keep   sta     gf_six
        inc     11,s
        dec     13,s
        lbra    @row
@out    lbsr    rom_back
        puls    y,u,pc

        section bss
vw_n    rmb     2               ; a run's pixels
vw_cc   rmb     1               ; ...its byte
bx_dir  rmb     1
gf_six  rmb     1
gf_tmp  rmb     1
