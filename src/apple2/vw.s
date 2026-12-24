;
; vw.s -- the picture on the Apple II, hi-res or (DHGR) double hi-res: the
; server's rows of runs of classes become the page's bytes, and what moves
; over the picture is saved under, stamped and put back.
;
; A row is built in a line of bytes, seven dots each, and copied to the
; screen when it is full: forty bytes in hi-res; eighty in double hi-res,
; the even ones the auxiliary memory's (80STORE is on there, so PAGE2
; picks whose $2000-$3FFF is seen). A class's fill is a table of bytes by
; the row and the byte's place (gen/apple2/*-tab.s, written from
; server/internal/apple2, which the reference pictures are drawn with):
; a byte two classes share has each one's dots, and in hi-res the palette
; bit of either (the server keeps classes of both halves out of one byte).
;
;   vw_home()            start at the picture's first row
;   vw_run(class, n)     n more pixels of a class, left to right (hi-res: a
;                        pixel is a dot; double hi-res: four dots)
;   vw_dup()             the row above again, as it is on the screen
;   vw_clear()           the picture black
;   box_save(buf), box_rest(buf)   the bytes of a box (bx_col, bx_row, bx_w
;                        bytes or byte pairs, bx_h rows)
;   mk_rect(x)           the box and the masks for st_n pixels from x
;   stamp()              the box's bytes ANDed and ORed with the masks
;   golfer(art)          a pose's 40 rows of 16 pixels, black, from gl_x, gl_y,
;                        over the bytes kept at gl_sv
;   gauge_put(row, k)    a row of the swing gauge
;   dh_char(col, row, c) (DHGR) a letter of the words under the picture
;
        .export _vw_home, _vw_run, _vw_dup, _vw_clear
        .export _box_save, _box_rest, _mk_rect, _stamp, _golfer, _gauge_put
        .export _vw_row, _vw_fills
        .exportzp _vw_col, _bx_col, _bx_row, _bx_w, _bx_h
        .exportzp _st_n, _st_e, _st_c, _gl_x, _gl_y, _gl_sv
        .import _line_lo, _line_hi, _fill_tab, _gauge_tab
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3, tmp4
        .import popa
.ifdef DHGR
        .export _dh_char
        .import _colour_tab, _font, _wide_aux, _wide_main
.endif

.ifdef DHGR
ROWBYTES = 80
UNIT     = 4                    ; dots a pixel
BOXMAX   = 6                    ; a mask's bytes at most (three pairs)
.else
ROWBYTES = 40
UNIT     = 1
BOXMAX   = 4
.endif
ROWS     = 160
.ifdef DHGR
GDOTS    = 4                    ; dots a pixel of the golfer's art
.else
GDOTS    = 2
.endif
AUXPAGE  := $C055               ; (80STORE on) $2000-$3FFF is the auxiliary memory's
MAINPAGE := $C054

        .zeropage
vline:    .res 2        ; a screen line's first byte (plus a box's column)
vfp:      .res 2        ; the run's fill, this row's eight bytes
_vw_col:  .res 1        ; the byte of the row being made
vbit:     .res 1        ; dots of it made
vacc:     .res 1        ; those dots
vn:       .res 2        ; dots left of the run
_bx_col:  .res 1        ; a box: its first byte (pair), its first row,
_bx_row:  .res 1
_bx_w:    .res 1        ; its bytes (pairs) across, its rows
_bx_h:    .res 1
_st_n:    .res 1        ; mk_rect: pixels across
_st_e:    .res 1        ; hi-res: 1 a black dot at each side; +$80: no white (all black)
_st_c:    .res 1        ; double hi-res: the colour
_gl_x:    .res 2        ; the golfer's left pixel, his top row
_gl_y:    .res 1
_gl_sv:   .res 2        ; ...and the bytes kept from under him

        .bss
_vw_row:   .res 1       ; the row being made
_vw_fills: .res 2       ; the fill table in use
linebuf:   .res ROWBYTES
fld:       .res 14      ; a row's dots as a field of bytes (mk_rect, golfer)
st_and:    .res BOXMAX  ; stamp: what each byte keeps, what it gains
st_or:     .res BOXMAX
gl_rows:   .res 1
gl_s:      .res 1
gl_k:      .res 1
gl_n:      .res 1

        .rodata
lowmask:  .byte   $00, $01, $03, $07, $0F, $1F, $3F, $7F
dotbit:   .byte   $01, $02, $04, $08, $10, $20, $40
.ifdef DHGR
cls_lo:   .byte   0, 16, 32, 48, 64, 80, 96, 112, 128, 144
r4div:    .byte   0, 0, 1, 1, 2, 2, 3   ; 4r / 7 and 4r mod 7, r 0-6
r4mod:    .byte   0, 4, 1, 5, 2, 6, 3
.else
cls_lo:   .byte   <0, <32, <64, <96, <128, <160, <192, <224, <256, <288
cls_hi:   .byte   >0, >32, >64, >96, >128, >160, >192, >224, >256, >288
.endif

        .segment "LC"           ; (the language card: golf.cfg)

; void vw_home(void)
_vw_home:
        lda     #0
        sta     _vw_row
clrrow: lda     #0
        sta     _vw_col
        sta     vbit
        sta     vacc
        rts

; void __fastcall__ vw_run(uint8_t class, uint16_t n)
.proc   _vw_run
        sta     vn
        stx     vn+1
.ifdef DHGR
        asl     vn
        rol     vn+1
        asl     vn
        rol     vn+1
.endif
        jsr     popa
        tax
        lda     _vw_row         ; the fill's row: its eight bytes
.ifdef DHGR
        and     #1
.else
        and     #3
.endif
        asl
        asl
        asl
        clc
        adc     cls_lo,x        ; (no carry: a class's block is 32 or 16)
        clc
        adc     _vw_fills
        sta     vfp
.ifdef DHGR
        lda     #0
.else
        lda     cls_hi,x
.endif
        adc     _vw_fills+1
        sta     vfp+1

loop:   lda     vn
        ora     vn+1
        bne     :+
        jmp     done
:       lda     _vw_col         ; (a run past the row's end is dropped)
        cmp     #ROWBYTES
        bcc     :+
        jmp     done
:       lda     vbit
        bne     part            ; in the middle of a byte
        lda     vn+1
        bne     full
        lda     vn
        cmp     #7
        bcc     part
full:   ldx     _vw_col         ; whole bytes while seven dots are left
f1:     txa
        and     #7
        tay
        lda     (vfp),y
        sta     linebuf,x
        inx
        sec
        lda     vn
        sbc     #7
        sta     vn
        bcs     :+
        dec     vn+1
:       lda     vn+1
        bne     f1
        lda     vn
        cmp     #7
        bcc     :+
        cpx     #ROWBYTES
        bcc     f1
:       stx     _vw_col
        jmp     loop

part:   sec                     ; the dots this byte has room for, or the run's
        lda     #7
        sbc     vbit
        sta     tmp1
        lda     vn+1
        bne     take
        lda     vn
        cmp     tmp1
        bcs     take
        sta     tmp1
take:   ldx     vbit
        txa
        clc
        adc     tmp1
        tay
        lda     lowmask,y       ; their bits
        eor     lowmask,x
.ifndef DHGR
        ora     #$80            ; and the class's palette bit
.endif
        sta     tmp2
        sty     vbit
        lda     _vw_col
        and     #7
        tay
        lda     (vfp),y
        and     tmp2
        ora     vacc
        sta     vacc
        sec
        lda     vn
        sbc     tmp1
        sta     vn
        bcs     :+
        dec     vn+1
:       lda     vbit
        cmp     #7
        beq     :+
        jmp     loop
:       ldx     _vw_col
        lda     vacc
        sta     linebuf,x
        inc     _vw_col
        lda     #0
        sta     vacc
        sta     vbit
        jmp     loop

done:   lda     _vw_col
        cmp     #ROWBYTES
        bcc     :+
        jsr     flush
:       rts
.endproc

; the row is whole: onto the screen
.proc   flush
        ldx     _vw_row
        cpx     #ROWS
        bcs     skip
        lda     _line_lo,x
        sta     vline
        lda     _line_hi,x
        sta     vline+1
.ifdef DHGR
        sta     AUXPAGE
        ldx     #ROWBYTES-2
        ldy     #39
:       lda     linebuf,x
        sta     (vline),y
        dex
        dex
        dey
        bpl     :-
        sta     MAINPAGE
        ldx     #ROWBYTES-1
        ldy     #39
:       lda     linebuf,x
        sta     (vline),y
        dex
        dex
        dey
        bpl     :-
.else
        ldy     #39
:       lda     linebuf,y
        sta     (vline),y
        dey
        bpl     :-
.endif
        inc     _vw_row
skip:   jmp     clrrow
.endproc

; void vw_dup(void): the row above again, byte for byte (a row too long to
; keep for redrawing: view.c)
.proc   _vw_dup
        ldx     _vw_row
        beq     out
        cpx     #ROWS
        bcs     out
        lda     _line_lo,x
        sta     vline
        lda     _line_hi,x
        sta     vline+1
        dex
        lda     _line_lo,x
        sta     ptr1
        lda     _line_hi,x
        sta     ptr1+1
.ifdef DHGR
        sta     AUXPAGE
        jsr     copy
        sta     MAINPAGE
.endif
        jsr     copy
        inc     _vw_row
out:    rts
copy:   ldy     #39
:       lda     (ptr1),y
        sta     (vline),y
        dey
        bpl     :-
        rts
.endproc

; void vw_clear(void)
.proc   _vw_clear
        ldx     #0
row:    lda     _line_lo,x
        sta     vline
        lda     _line_hi,x
        sta     vline+1
        lda     #0
.ifdef DHGR
        sta     AUXPAGE
        ldy     #39
:       sta     (vline),y
        dey
        bpl     :-
        sta     MAINPAGE
.endif
        ldy     #39
:       sta     (vline),y
        dey
        bpl     :-
        inx
        cpx     #ROWS
        bne     row
        rts
.endproc

; vline = row X's line, from the box's column
setline:
        clc
        lda     _line_lo,x
        adc     _bx_col
        sta     vline
        lda     _line_hi,x
        adc     #0
        sta     vline+1
        rts

; void __fastcall__ box_save(uint8_t *buf): the box's bytes into buf, row
; by row (double hi-res: a row's auxiliary bytes, then its main ones)
.proc   _box_save
        sta     ptr1
        stx     ptr1+1
        lda     _bx_h
        beq     out
        sta     tmp1
        ldx     _bx_row
row:    jsr     setline
.ifdef DHGR
        sta     AUXPAGE
        jsr     copy
        sta     MAINPAGE
.endif
        jsr     copy
        inx
        dec     tmp1
        bne     row
out:    rts
copy:   ldy     _bx_w
        dey
:       lda     (vline),y
        sta     (ptr1),y
        dey
        bpl     :-
        clc
        lda     ptr1
        adc     _bx_w
        sta     ptr1
        bcc     :+
        inc     ptr1+1
:       rts
.endproc

; void __fastcall__ box_rest(uint8_t *buf): and back
.proc   _box_rest
        sta     ptr1
        stx     ptr1+1
        lda     _bx_h
        beq     out
        sta     tmp1
        ldx     _bx_row
row:    jsr     setline
.ifdef DHGR
        sta     AUXPAGE
        jsr     copy
        sta     MAINPAGE
.endif
        jsr     copy
        inx
        dec     tmp1
        bne     row
out:    rts
copy:   ldy     _bx_w
        dey
:       lda     (ptr1),y
        sta     (vline),y
        dey
        bpl     :-
        clc
        lda     ptr1
        adc     _bx_w
        sta     ptr1
        bcc     :+
        inc     ptr1+1
:       rts
.endproc

; A, X (a pixel across, low and high: under 512) divided by seven: A the
; quotient, Y what is left over
.proc   div7
        ldy     #0
        cpx     #0
        beq     low
        clc                     ; 256 + A, less 36 sevens (252)
        adc     #4
        ldy     #36
low:    cmp     #7
        bcc     out
        sbc     #7
        iny
        bne     low
out:    sta     tmp4
        tya
        ldy     tmp4
        rts
.endproc

; fld's first X+1 bytes clear
.proc   fldclr
        lda     #0
:       sta     fld,x
        dex
        bpl     :-
        rts
.endproc

; fld: A dots set, from dot Y of byte X on
.proc   fldset
        sta     tmp3
        cmp     #0
        beq     out
:       lda     fld,x
        ora     dotbit,y
        sta     fld,x
        iny
        cpy     #7
        bne     :+
        ldy     #0
        inx
:       dec     tmp3
        bne     :--
out:    rts
.endproc

; void __fastcall__ mk_rect(uint16_t x): the box (bx_col, bx_w) and the
; masks for a rectangle st_n pixels wide from pixel x. Hi-res: white dots,
; with a black dot at each side when st_e is 1 (x is then one in from the
; picture's edge, at least); all black with st_e's high bit. Double hi-res:
; st_n pixels of colour st_c.
.proc   _mk_rect
.ifdef DHGR
        jsr     div7            ; the pixel's byte and dot: four dots a pixel
        asl
        asl
        clc
        adc     r4div,y
        sta     tmp1            ; the first byte, of the row's eighty
        lda     r4mod,y
        sta     tmp2            ; its first dot
        lda     tmp1
        lsr
        sta     _bx_col
        ldx     #BOXMAX-1
        jsr     fldclr
        lda     tmp1            ; a main byte: the pair's second
        and     #1
        tax
        ldy     tmp2
        lda     _st_n
        asl
        asl
        jsr     fldset
        cpy     #0              ; X: the last byte touched (the next, if it ended whole)
        bne     :+
        dex
:       txa
        lsr
        clc
        adc     #1
        sta     _bx_w           ; pairs
        lda     _bx_col         ; the colour's bytes repeat every four
        asl
        and     #3
        sta     tmp3
        lda     _st_c
        asl
        asl
        sta     tmp4
        ldx     #BOXMAX-1
mk:     txa
        clc
        adc     tmp3
        and     #3
        ora     tmp4
        tay
        lda     _colour_tab,y
        and     fld,x
        sta     st_or,x
        lda     fld,x
        eor     #$7F
        sta     st_and,x
        dex
        bpl     mk
        rts
.else
        sta     tmp1
        stx     tmp2
        lda     _st_e
        and     #1
        beq     :++             ; no edge: from x itself
        lda     tmp1            ; the edge's dot first: x - 1
        bne     :+
        dec     tmp2
:       dec     tmp1
:       lda     tmp1
        ldx     tmp2
        jsr     div7
        sta     _bx_col
        sty     tmp2            ; the first dot
        ldx     #BOXMAX-1
        jsr     fldclr
        lda     _st_e           ; the dots made black: the rectangle and its edges
        and     #1
        asl
        clc
        adc     _st_n
        ldx     #0
        ldy     tmp2
        jsr     fldset
        cpy     #0
        bne     :+
        dex
:       inx
        stx     _bx_w
        ldx     #BOXMAX-1
:       lda     fld,x
        eor     #$FF            ; (the palette bit is kept)
        sta     st_and,x
        lda     #0
        sta     st_or,x
        dex
        bpl     :-
        bit     _st_e
        bmi     out             ; all black
        ldx     #BOXMAX-1
        jsr     fldclr
        lda     _st_e           ; the white dots: inside the edge
        and     #1
        clc
        adc     tmp2
        tay
        ldx     #0
        cpy     #7
        bcc     :+
        ldy     #0
        inx
:       lda     _st_n
        jsr     fldset
        ldx     #BOXMAX-1
:       lda     fld,x
        sta     st_or,x
        dex
        bpl     :-
out:    rts
.endif
.endproc

; void stamp(void): every row of the box takes the masks
.proc   _stamp
        lda     _bx_h
        beq     out
        sta     tmp1
        ldx     _bx_row
row:    jsr     setline
.ifdef DHGR
        sta     AUXPAGE
        ldy     _bx_w
        dey
saux:   sty     tmp2
        tya
        asl
        tay
        lda     st_and,y
        sta     tmp3
        lda     st_or,y
        ldy     tmp2
        sta     tmp4
        lda     (vline),y
        and     tmp3
        ora     tmp4
        sta     (vline),y
        dey
        bpl     saux
        sta     MAINPAGE
        ldy     _bx_w
        dey
smain:  sty     tmp2
        tya
        asl
        tay
        lda     st_and+1,y
        sta     tmp3
        lda     st_or+1,y
        ldy     tmp2
        sta     tmp4
        lda     (vline),y
        and     tmp3
        ora     tmp4
        sta     (vline),y
        dey
        bpl     smain
.else
        ldy     _bx_w
        dey
:       lda     (vline),y
        and     st_and,y
        ora     st_or,y
        sta     (vline),y
        dey
        bpl     :-
.endif
        inx
        dec     tmp1
        bne     row
out:    rts
.endproc

; void __fastcall__ golfer(const uint8_t *art): a pose, 40 rows of two
; bytes (16 pixels, the high bit leftmost), black where a bit is set: from
; pixel gl_x, row gl_y. A pixel is two dots in hi-res (the art is the
; Atari's, whose pixels are wide) and one pixel in double hi-res. Each row
; is made from the bytes box_save kept (gl_sv: six bytes a row, or six
; pairs) and written whole, so a new pose goes over the last with no
; moment between. The box's columns (bx_col) are set here.
.proc   _golfer
        sta     ptr2
        stx     ptr2+1
        lda     _gl_sv
        sta     ptr1
        lda     _gl_sv+1
        sta     ptr1+1
        lda     _gl_x
        ldx     _gl_x+1
        jsr     div7
.ifdef DHGR
        asl
        asl
        clc
        adc     r4div,y
        sta     gl_k
        lda     r4mod,y
        sta     gl_s
        lda     gl_k
        lsr
        sta     _bx_col
.else
        sta     _bx_col
        sty     gl_s
.endif
        lda     #40
        sta     gl_rows
        ldx     _gl_y
row:    stx     tmp2
        ldx     #11
        jsr     fldclr
        ldy     #0              ; the row's art: nothing in it, the kept bytes alone
        lda     (ptr2),y
        sta     tmp3
        iny
        lda     (ptr2),y
        sta     tmp4
        ora     tmp3
        beq     apply
.ifdef DHGR
        lda     gl_k
        and     #1
        tax
.else
        ldx     #0
.endif
        ldy     gl_s
        lda     #16
        sta     tmp1
gbit:   asl     tmp4            ; (tmp3 the left byte: the high bit first)
        rol     tmp3
        bcc     skip
        lda     #GDOTS          ; a pixel's dots
        sta     gl_n
dot:    lda     fld,x
        ora     dotbit,y
        sta     fld,x
        iny
        cpy     #7
        bne     :+
        ldy     #0
        inx
:       dec     gl_n
        bne     dot
        beq     nb
skip:   tya                     ; past a clear pixel
        clc
        adc     #GDOTS
        tay
        cpy     #7
        bcc     nb
        sbc     #7
        tay
        inx
nb:     dec     tmp1
        bne     gbit
apply:  ldx     tmp2            ; the kept bytes less those dots
        jsr     setline
.ifdef DHGR
        sta     AUXPAGE
        ldy     #5
:       tya
        asl
        tax
        lda     fld,x
        eor     #$7F
        and     (ptr1),y
        sta     (vline),y
        dey
        bpl     :-
        jsr     kept
        sta     MAINPAGE
        ldy     #5
:       tya
        asl
        tax
        lda     fld+1,x
        eor     #$7F
        and     (ptr1),y
        sta     (vline),y
        dey
        bpl     :-
.else
        ldy     #5
:       lda     fld,y
        eor     #$FF
        and     (ptr1),y
        sta     (vline),y
        dey
        bpl     :-
.endif
        jsr     kept
        clc
        lda     ptr2
        adc     #2
        sta     ptr2
        bcc     :+
        inc     ptr2+1
:       ldx     tmp2
        inx
        cpx     #ROWS
        bcs     out
        dec     gl_rows
        beq     out
        jmp     row
out:    rts
kept:   clc                     ; the next six kept bytes
        lda     ptr1
        adc     #6
        sta     ptr1
        bcc     :+
        inc     ptr1+1
:       rts
.endproc

; void __fastcall__ gauge_put(uint8_t row, uint8_t k): a row of the swing
; gauge at the picture's left edge, from gauge_tab's entry k (a zone's
; kind: two bytes in hi-res, four in double hi-res)
.proc   _gauge_put
.ifdef DHGR
        asl
.endif
        asl
        sta     tmp1
        jsr     popa
        tax
        lda     _line_lo,x
        sta     vline
        lda     _line_hi,x
        sta     vline+1
        ldx     tmp1
        ldy     #0
.ifdef DHGR
        sta     AUXPAGE
        lda     _gauge_tab,x
        sta     (vline),y
        iny
        lda     _gauge_tab+2,x
        sta     (vline),y
        sta     MAINPAGE
        dey
        lda     _gauge_tab+1,x
        sta     (vline),y
        iny
        lda     _gauge_tab+3,x
        sta     (vline),y
.else
        lda     _gauge_tab,x
        sta     (vline),y
        iny
        lda     _gauge_tab+1,x
        sta     (vline),y
.endif
        rts
.endproc

.ifdef DHGR
; void __fastcall__ dh_char(uint8_t col, uint8_t row, uint8_t c): a letter
; of the words under the picture (text row 20 + row): the font's dots
; doubled, seven to the auxiliary byte and seven to the main one
.proc   _dh_char
        sec
        sbc     #$20
        cmp     #$40
        bcc     :+
        lda     #0
:       sta     ptr1            ; the letter's eight rows: font + c * 8
        lda     #0
        asl     ptr1
        rol
        asl     ptr1
        rol
        asl     ptr1
        rol
        sta     ptr1+1
        clc
        lda     ptr1
        adc     #<_font
        sta     ptr1
        lda     ptr1+1
        adc     #>_font
        sta     ptr1+1
        jsr     popa            ; the row: its first screen line
        asl
        asl
        asl
        clc
        adc     #ROWS
        sta     tmp1
        jsr     popa
        sta     _bx_col
        ldy     #0
row:    sty     tmp2
        lda     (ptr1),y
        sta     tmp3
        clc
        tya
        adc     tmp1
        tax
        jsr     setline
        ldx     tmp3
        ldy     #0
        sta     AUXPAGE
        lda     _wide_aux,x
        sta     (vline),y
        sta     MAINPAGE
        lda     _wide_main,x
        sta     (vline),y
        ldy     tmp2
        iny
        cpy     #8
        bne     row
        rts
.endproc
.endif
