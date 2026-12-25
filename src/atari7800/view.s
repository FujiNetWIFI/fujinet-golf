;
; view.s -- the picture: the server's rows of runs written as MARIA's 160B
; (two pixels a byte, 80 bytes a line, the zones of a78.inc), top to bottom
; over the picture before.
;
;   vw_home()       start at the first line
;   vw_feed(from)   vw_left more bytes of the rows, cut anywhere
;   vw_clear()      every pixel the background
;   ga_rows()       the gauge's rows ga_from up to ga_end (0 its top) as
;                   ga_set says, 0 empty, 1 filled
;
; A byte of a row: $F0 up, the line above again (its low four bits, and 1)
; times; else a class and how many pixels, 1 to 15; or 0, and the next byte
; is how many less 16.
;
        .export _cells
        .exportzp _ce_to, _ce_from, _ce_room
        .export _vw_home, _vw_feed, _vw_clear, _vw_row, _ga_rows
        .exportzp _vw_left, _ga_from, _ga_end, _ga_set
        .import vw_both, vw_left, vw_right, ga_empty, ga_full, ga_col0, ga_col1, ga_col2

        .include "a78.inc"

        .segment "ZEROPAGE"
_vw_row: .res 1         ; the line being written
_vw_left: .res 1        ; bytes left to take
from:   .res 2
dest:   .res 2          ; the line's first byte
above:  .res 2          ; the line above's
jump:   .res 2
vcol:   .res 1          ; the byte in the line
half:   .res 1          ; 1: its left pixel is held in pend
pend:   .res 1
long:   .res 1          ; 1: the next byte is a length
class:  .res 1
count:  .res 1
odd:    .res 1
_ce_to: .res 2
_ce_from: .res 2
_ce_room: .res 1
_ga_from: .res 1
_ga_end: .res 1
_ga_set: .res 1

        .exportzp _vw_row
        .rodata
zpage:  .repeat NZONES, I
        .byte   PICPG + 8 * (I / 3)
        .endrepeat
zbyte:  .repeat NZONES, I
        .byte   80 * (I .mod 3)
        .endrepeat
gpage:  .repeat 16, I
        .byte   PICPG + 8 * (I / 5) + 7
        .endrepeat
gbyte:  .repeat 16, I
        .byte   $F0 + 3 * (I .mod 5)
        .endrepeat

        .code
_vw_home:
        lda     #0
        sta     _vw_row
        sta     long
line:   lda     #0              ; vw_row's place
        sta     vcol
        sta     half
        lda     _vw_row
        lsr     a
        lsr     a
        lsr     a
        tax
        lda     _vw_row
        and     #7
        eor     #7
        clc
        adc     zpage,x
        sta     dest+1
        lda     zbyte,x
        sta     dest
        rts

; void __fastcall__ vw_feed(const uint8_t *from)
_vw_feed:
        sta     from
        stx     from+1
next:   lda     _vw_left
        beq     @out
        lda     _vw_row
        cmp     #NLINES
        bcs     @out
        dec     _vw_left
        ldy     #0
        lda     (from),y
        inc     from
        bne     @f
        inc     from+1
@f:     ldx     long
        bne     @long
        cmp     #$F0
        bcc     @run
        jmp     repeat
@run:        tax
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     class
        txa
        and     #15
        bne     run
        inc     long
        bne     next            ; (always)
@out:   rts
@long:  dec     long
        clc
        adc     #16

; A pixels of class
run:    sta     count
        ldx     class
        ldy     vcol
        lda     half
        beq     @even
        lda     pend            ; the right pixel of the byte begun
        ora     vw_right,x
        sta     (dest),y
        iny
        dec     half
        dec     count
        bne     @even
        jmp     filled2
@even:  lda     #0
        lsr     count
        rol     a
        sta     odd
        tya                     ; (never past the line, whatever comes)
        clc
        adc     count
        cmp     #NBYTES + 1
        bcc     @fits
        sty     count
        lda     #NBYTES
        sec
        sbc     count
        sta     count
@fits:  lda     vw_both,x
        ldx     count
        pha
        lda     fill_lo,x
        sta     jump
        lda     fill_hi,x
        sta     jump+1
        pla
        jmp     (jump)
fill:   .repeat NBYTES
        sta     (dest),y
        iny
        .endrepeat
filled: lda     odd
        beq     filled2
        ldx     class
        lda     vw_left,x
        sta     pend
        inc     half
filled2:
        sty     vcol
        cpy     #NBYTES
        bcs     newline
        jmp     next
newline:
        lda     dest
        sta     above
        lda     dest+1
        sta     above+1
        inc     _vw_row
        jsr     line
        jmp     next

; the line above again, (A & 15) + 1 times
repeat: and     #15
        sta     count
@l:     ldy     #NBYTES - 1
@c:     .repeat 5
        lda     (above),y
        sta     (dest),y
        dey
        .endrepeat
        bpl     @c
        lda     dest
        sta     above
        lda     dest+1
        sta     above+1
        inc     _vw_row
        jsr     line
        lda     _vw_row
        cmp     #NLINES
        bcs     @done
        dec     count
        bpl     @l
@done:  jmp     next

        .rodata
fill_lo: .repeat NBYTES + 1, I
        .byte   <(filled - 3 * I)
        .endrepeat
fill_hi: .repeat NBYTES + 1, I
        .byte   >(filled - 3 * I)
        .endrepeat

        .code
_vw_clear:
        lda     #0
        sta     dest
        ldx     #PICPG
@p:     stx     dest+1
        lda     #0
        ldy     #$F0            ; (not the gauge)
@b:     dey
        sta     (dest),y
        dey
        sta     (dest),y
        dey
        sta     (dest),y
        dey
        sta     (dest),y
        bne     @b
        inx
        cpx     #PICPG + $30
        bne     @p
        rts

; void cells(void): the text at ce_from (to its 0, and ce_room characters at
; most) as the font has it, to ce_to
_cells: ldy     #0
@c:     cpy     _ce_room
        beq     @out
        lda     (_ce_from),y
        beq     @out
        tax
        lda     glyphs,x
        sta     (_ce_to),y
        iny
        bne     @c              ; (always)
@out:   rts

        .segment "TABLES"
; a character's glyph: its number less 32; the arrows (1C to 1F) are where
; [ to ^ would be; what the font has not, a blank
glyphs: .repeat 256, I
        .if     I >= $61 && I <= $7A
        .byte   I - 64
        .elseif I >= $1C && I <= $1F
        .byte   I - $1C + ('[' - ' ')
        .elseif I >= $20 && I <= $5F
        .byte   I - $20
        .else
        .byte   0
        .endif
        .endrepeat

        .code
; void ga_rows(void)
_ga_rows:
        ldx     _ga_from
        cpx     _ga_end
        beq     @out
        lda     _ga_set
        bne     @full
        lda     ga_empty,x
        jmp     @put
@full:  lda     ga_full,x
@put:   sta     count
        txa
        lsr     a
        lsr     a
        lsr     a
        tay
        lda     gbyte,y
        sta     jump
        txa
        and     #7
        eor     #$FF
        sec
        adc     gpage,y         ; its page less the line
        sta     jump+1
        ldx     count
        ldy     #0
        lda     ga_col0,x
        sta     (jump),y
        iny
        lda     ga_col1,x
        sta     (jump),y
        iny
        lda     ga_col2,x
        sta     (jump),y
        inc     _ga_from
        jmp     _ga_rows
@out:   rts
