;
; view.s -- the picture's decoder on the NES (view.h; docs/PROTOCOL.md's
; tile family). The scene's bytes come in pieces of any size: the header,
; the class every palette shares, four palettes of three classes, a palette
; a block, then rows of runs of slots (0 the shared, 1-3 the block's).
;
; A slot is the two bits a pixel has in the picture chip's tiles, so a run
; only fills bits in two planes. Eight lines make a strip: 32 tiles, 512
; bytes of the cartridge's RAM, one of four; crt0.s sends the strips on to
; the copy of the picture that does not show, as frames go by. When all
; four wait to be sent, view_feed waits for one.
;
        .export _view_begin, _view_feed
        .export _view_sv, _view_whole, _view_hdr, _view_done
        .import popax
        .import _strips, _strip_bank, _strip_hi, _pal_new, _attr_new
        .import _nes_class
        .importzp _strip_full, _pic_next, _flip_req
        .importzp ptr1

SLOTS   = 4
HDR     = 17
BLOCKS  = 36                    ; bytes of the blocks' palettes: 9 rows of 4
ROWS    = 144

        .segment "ZEROPAGE"
src:    .res 2                  ; the piece
left:   .res 1
vstate: .res 1
vn:     .res 1                  ; bytes taken in this state
vx:     .res 1                  ; the next pixel
vrow:   .res 1
d0:     .res 2                  ; the row's bytes: plane 0, plane 1
d1:     .res 2
e0:     .res 2                  ; the row above's
e1:     .res 2
slot:   .res 1
run:    .res 1
f0:     .res 1                  ; what fills the planes: $00 or $FF
f1:     .res 1
vtmp:   .res 1
vtmp2:  .res 1

        .segment "BSS"
_view_sv:    .res 1
_view_whole: .res 1
_view_done:  .res 1
_view_hdr:   .res HDR
fill_slot:   .res 1             ; the strip being written

        .segment "CODE"

; the pixels from b on, of eight
right:  .byte   $FF, $7F, $3F, $1F, $0F, $07, $03, $01
; (from b on, not: the ones before)
before: .byte   $00, $80, $C0, $E0, $F0, $F8, $FC, $FE

; void __fastcall__ view_begin(uint8_t sv)
_view_begin:
        pha
@w:     lda     _flip_req       ; the last picture goes up first, and any
        ora     _strip_full     ; strips of one given up go where it went
        bne     @w
        pla
        sta     _view_sv
        lda     #0
        sta     _view_whole
        sta     _view_done
        sta     vstate
        sta     vn
        sta     vx
        sta     vrow
        sta     d0
        sta     d1
        ldx     fill_slot       ; (strips go in turn, as crt0.s takes them)
        jsr     aim_slot
        rts

; the next strip is slot X
aim_slot:
        txa
        asl     a
        adc     #>_strips
        sta     d0+1
        adc     #1
        sta     d1+1
        rts

; void __fastcall__ view_feed(const uint8_t *p, uint8_t n)
_view_feed:
        sta     left
        jsr     popax
        sta     src
        stx     src+1
next:   lda     left
        beq     @out
        dec     left
        ldy     #0
        lda     (src),y
        inc     src
        bne     @s
        inc     src+1
@s:     ldx     vstate
        cpx     #3
        bcc     @head
        jmp     rows
@head:  cpx     #1
        beq     @pal
        bcs     pick
        ldx     vn              ; the header
        sta     _view_hdr,x
        inx
        stx     vn
        cpx     #HDR
        bne     next
        beq     up
@out:   rts

@pal:   and     #15             ; the shared class, then the palettes'
        tax
        lda     _nes_class,x
        ldx     vn
        bne     @three
        sta     _pal_new        ; (the four palettes' first colours are the shared one's)
        inc     vn
        bne     next
@three: ldy     pal_at-1,x
        sta     _pal_new,y
        inx
        stx     vn
        cpx     #13
        bne     next
        lda     #$0F            ; (entries 4, 8 and 12 show nowhere: crt0.s's split
        sta     _pal_new+4      ; wants them black)
        sta     _pal_new+8
        sta     _pal_new+12
        ldx     #39             ; the blocks' palettes begin
        lda     #0
@z:     sta     _attr_new,x
        dex
        bpl     @z
up:     inc     vstate
        lda     #0
        sta     vn
        jmp     next

; a byte of four blocks' palettes, the leftmost in the low bits: two bytes
; of the attribute table get two blocks each (the picture's first row of
; blocks is the lower half of the table's first)
pick:  sta     vtmp
        lda     vn
        and     #3
        asl     a
        sta     vtmp2           ; the column of its first byte there
        lda     vn
        clc
        adc     #4              ; (a row of blocks down)
        and     #$FC            ; 4 (block row + 1)
        lsr     a
        lsr     a
        lsr     a               ; C: the lower half
        php
        asl     a
        asl     a
        asl     a
        ora     vtmp2
        tax
        plp
        lda     vtmp
        bcc     @hi
        asl     a
        asl     a
        asl     a
        asl     a
        ora     _attr_new,x
        sta     _attr_new,x
        lda     vtmp
        and     #$F0
        ora     _attr_new+1,x
        sta     _attr_new+1,x
        jmp     @pn
@hi:    and     #$0F
        sta     _attr_new,x
        lda     vtmp
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     _attr_new+1,x
@pn:    inc     vn
        lda     vn
        cmp     #BLOCKS
        beq     up
        jmp     next

rows:  beq     @run            ; 3: a run, 4: its long count, 5: nothing more
        cpx     #5
        bcs     @more
        adc     #16             ; (C clear; 256 is 0)
        sta     run
        dec     vstate
        jmp     draw
@more:  jmp     next
@run:   tax                     ; ink << 4 | n
        and     #$0F
        sta     run
        txa
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        cmp     #$0F
        beq     repeat
        sta     slot
        lda     run
        bne     draw
        inc     vstate          ; (its count is the next byte)
        jmp     next

pal_at: .byte   1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15

; the row above, run + 1 times
repeat: ldy     #31
@c:     lda     (e0),y
        sta     (d0),y
        lda     (e1),y
        sta     (d1),y
        dey
        bpl     @c
        jsr     row_done
        dec     run
        bpl     repeat
        jmp     next

; run pixels of slot from vx on
draw:   lda     slot
        lsr     a
        ldx     #0
        bcc     @a
        dex
@a:     stx     f0
        lsr     a
        ldx     #0
        bcc     @b
        dex
@b:     stx     f1
        lda     vx
        lsr     a
        lsr     a
        lsr     a
        tay                     ; Y the byte
        lda     vx
        and     #7
        beq     @whole
        tax                     ; some of a byte that has pixels already
        eor     #7
        sec
        adc     #0              ; 8 - b: the pixels it has room for
        sta     vtmp
        lda     run
        beq     @full           ; (256)
        cmp     vtmp
        bcs     @full
        lda     right,x         ; within the byte: from b to b + run
        sta     vtmp2
        txa
        clc
        adc     run
        tax
        lda     before,x
        and     vtmp2
        jsr     or_in
        lda     vx
        clc
        adc     run
        sta     vx
        jmp     next
@full:  lda     right,x
        jsr     or_in
        iny
        lda     run
        sec
        sbc     vtmp
        sta     run
        lda     vx
        clc
        adc     vtmp
        sta     vx
        beq     @end            ; (the row is full)
        lda     run
        beq     @end
@whole: lda     vx              ; whole bytes
        clc
        adc     run
        sta     vx
        lda     run
        lsr     a
        lsr     a
        lsr     a
        tax
        bne     @w
        lda     run
        bne     @rest
        ldx     #32             ; (256: the row)
@w:     lda     f0
        sta     (d0),y
        lda     f1
        sta     (d1),y
        iny
        dex
        bne     @w
@rest:  lda     run
        and     #7
        beq     @end
        tax                     ; and a byte's first pixels
        lda     before,x
        sta     vtmp
        and     f0
        sta     (d0),y
        lda     vtmp
        and     f1
        sta     (d1),y
@end:   lda     vx
        bne     @n
        jsr     row_done
@n:     jmp     next

; the pixels of A (a mask) in byte Y become the slot
or_in:  sta     vtmp2
        and     f0
        ora     (d0),y
        sta     (d0),y
        lda     vtmp2
        and     f1
        ora     (d1),y
        sta     (d1),y
        rts

; a row is whole: on to the next; eight are a strip, for crt0.s to send
row_done:
        lda     d0
        sta     e0
        sta     e1
        lda     d0+1
        sta     e0+1
        lda     d1+1
        sta     e1+1
        inc     vrow
        lda     d0
        clc
        adc     #32
        sta     d0
        sta     d1
        bne     @x
        ldx     fill_slot
        lda     vrow            ; the row of tiles it was: (vrow - 8) / 8
        sec
        sbc     #8
        lsr     a
        lsr     a
        and     #$FE            ; twice that
        tay
        and     #6              ; its address in its bank: 512 a row
        sta     _strip_hi,x
        tya
        lsr     a               ; its bank: 2 a band of four rows
        lsr     a
        and     #$FE
        clc
        adc     _pic_next
        sta     _strip_bank,x
        inx
        txa
        and     #SLOTS-1
        sta     fill_slot
        tax
        inc     _strip_full
        lda     vrow
        cmp     #ROWS
        beq     @all
@w:     lda     _strip_full
        cmp     #SLOTS
        beq     @w
        jmp     aim_slot
@all:   lda     #5
        sta     vstate
        lda     #1
        sta     _view_whole
        sta     _view_done
@x:     rts
