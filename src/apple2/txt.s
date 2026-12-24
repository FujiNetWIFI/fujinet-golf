;
; txt.s -- text on the 40x24 screen (src/apple2/scr.c): a string into a
; row, as the machine's characters. Upper case; $20-$5F, the rest a space;
; normal (| $80) or inverse (& $3F).
;
        .export _txt_put
        .exportzp _txt_dst, _txt_max, _txt_inv

        .zeropage
_txt_dst: .res 2        ; where (a row's cell)
_txt_max: .res 1        ; cells at most
_txt_inv: .res 1        ; 0 normal, else inverse
src:      .res 2

        .segment "LOWCODE"       ; (below the picture: golf.cfg)

; void __fastcall__ txt_put(const char *s)
_txt_put:
        sta     src
        stx     src+1
        ldy     #0
        lda     _txt_max
        beq     @x
@l:     lda     (src),y
        beq     @x
        cmp     #'a'
        bcc     :+
        cmp     #'z'+1
        bcs     :+
        and     #$DF            ; upper case
:       cmp     #$20
        bcc     @sp
        cmp     #$60
        bcs     @sp
        ldx     _txt_inv
        bne     @in
        ora     #$80
        bne     @st
@in:    and     #$3F
        bpl     @st
@sp:    lda     #$A0
        ldx     _txt_inv
        beq     @st
        lda     #$20
@st:    sta     (_txt_dst),y
        iny
        cpy     _txt_max
        bcc     @l
@x:     rts
