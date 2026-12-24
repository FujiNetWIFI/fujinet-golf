;
; view.s -- the picture: the server's rows of runs written into ANTIC mode
; E's memory (two bits a pixel, the high bits leftmost, 40 bytes a line,
; the 136 lines one run of memory: golf.cfg).
;
;   vw_home()         start at the picture's first pixel
;   vw_run(ink, n)    n more pixels of ink 0-3, left to right, top to bottom
;   vw_rep(n)         n more lines, each the line above
;   vw_clear()        every pixel ink 0
;
; view.c reads the stream and calls these.
;
        .export _vw_home, _vw_run, _vw_rep, _vw_clear, _vw_row
        .importzp ptr1, ptr2, tmp1, tmp2, tmp3
        .import popa

        .include "hw.inc"

        .segment "ZEROPAGE"
vp:     .res 2          ; the byte being written
vbit:   .res 1          ; the pixel in it, 0-3

        .segment "BSS2"
_vw_row: .res 1         ; the line being written
vx:     .res 1          ; pixels of it written

        .rodata
keep:   .byte   $3F, $CF, $F3, $FC      ; a byte without pixel 0, 1, 2, 3
solid:  .byte   $00, $55, $AA, $FF      ; a byte of each ink

        .code

; void vw_home(void)
_vw_home:
        lda     #<PICTURE
        sta     vp
        lda     #>PICTURE
        sta     vp+1
        lda     #0
        sta     vbit
        sta     vx
        sta     _vw_row
        rts

; void vw_clear(void)
_vw_clear:
        lda     #<PICTURE
        sta     ptr1
        lda     #>PICTURE
        sta     ptr1+1
        ldx     #>(PLINES * 40)         ; whole pages, then the rest
        lda     #0
        tay
@pg:    sta     (ptr1),y
        iny
        bne     @pg
        inc     ptr1+1
        dex
        bne     @pg
@last:  cpy     #<(PLINES * 40)
        beq     @done
        sta     (ptr1),y
        iny
        bne     @last
@done:  rts

; void __fastcall__ vw_run(uint8_t ink, uint16_t n)
; (n in A/X, ink on the C stack). Pixels past the picture's end are dropped.
_vw_run:
        sta     tmp1            ; n, low
        stx     tmp2            ; n, high
        jsr     popa
        and     #3
        tax
        lda     solid,x
        sta     tmp3            ; the ink in every pixel of a byte
        ldy     #0
@next:  lda     tmp1
        ora     tmp2
        beq     @done
        lda     _vw_row
        cmp     #PLINES
        bcs     @done
        ldx     vbit
        bne     @one
        lda     tmp2            ; at a byte's start with four or more to go:
        bne     @byte           ; the whole byte
        lda     tmp1
        cmp     #4
        bcc     @one
@byte:  lda     tmp3
        sta     (vp),y
        inc     vp
        bne     @b1
        inc     vp+1
@b1:    lda     tmp1
        sec
        sbc     #4
        sta     tmp1
        bcs     @b2
        dec     tmp2
@b2:    lda     vx
        clc
        adc     #4
        bne     @col            ; (always: a line is 160)
@one:   lda     tmp3            ; one pixel
        eor     (vp),y
        and     keep,x
        eor     tmp3            ; = (old & keep) | (ink & ~keep)
        sta     (vp),y
        inx
        cpx     #4
        bcc     @o1
        ldx     #0
        inc     vp
        bne     @o1
        inc     vp+1
@o1:    stx     vbit
        lda     tmp1
        bne     @o2
        dec     tmp2
@o2:    dec     tmp1
        lda     vx
        clc
        adc     #1
@col:   cmp     #160
        bcc     @keepx
        inc     _vw_row
        lda     #0
@keepx: sta     vx
        jmp     @next
@done:  rts

; void __fastcall__ vw_rep(uint8_t n): n lines, each a copy of the line above
_vw_rep:
        tax
        beq     @done
@line:  lda     _vw_row
        beq     @done           ; (no line above the first)
        cmp     #PLINES
        bcs     @done
        lda     vp
        sec
        sbc     #40
        sta     ptr1
        lda     vp+1
        sbc     #0
        sta     ptr1+1
        ldy     #39
@cp:    lda     (ptr1),y
        sta     (vp),y
        dey
        bpl     @cp
        lda     vp
        clc
        adc     #40
        sta     vp
        bcc     @n1
        inc     vp+1
@n1:    inc     _vw_row
        dex
        bne     @line
@done:  rts
