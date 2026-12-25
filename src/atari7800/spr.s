;
; spr.s -- what stands and moves on the picture: the zones' lists made
; again, in the set not shown (maria.s shows it from the next frame).
;
; A zone's list begins with the picture's own three headers (spr_init's),
; then the things in it, the last in front: the pin, the golfer, the
; ball's shadow, the ball, the aim mark, the gauge, its falling mark.
;
; The art (a78tab.s) is strips of eight lines in pages $F0-$F7. Under and
; over them MARIA reads nothing (the holes of H8), so a strip whose top is
; line d of a zone is a header with its page d on there, and one with its
; page 8 - d back in the zone below. (The gauge is in RAM, on whole
; zones.)
;
; MARIA has 426 cycles for a line. The picture takes most of them; what is
; left of a zone's is counted, and a thing it has no time for is left out
; (never in the game: server/internal/look's TestA78Cost).
;
; Rows are as the picture's, 80 more, so that one above it is no less than
; 0. An x is MARIA's: one left of the picture is less than 256 by as much.
;
        .export _spr_init, _spr_build
        .exportzp _sp_ball, _sp_ball_x, _sp_ball_y, _sp_shad_y, _sp_aim_x, _sp_aim_y
        .exportzp _sp_pin_h, _sp_pin_x, _sp_pin_y, _sp_pose, _sp_man_x, _sp_man_y, _sp_bar, _sp_mark_y
        .import slot_lo, slot_hi, _pic_buf
        .import ar_ball_col, ar_ball_wid, ar_ball_cost, ar_shad_col, ar_shad_wid, ar_shad_cost
        .import ar_pin_col, ar_pin_wid, ar_pin_cost, ar_one_col, ar_one_wid, ar_one_cost, ar_pins

        .include "a78.inc"
        .include "a78tab.inc"

UP      = 80            ; a row's 80 more: ten zones
NONE    = $FF

        .segment "ZEROPAGE"
_sp_ball: .res 1        ; its size, 0 none
_sp_ball_x: .res 1
_sp_ball_y: .res 1      ; (its foot, the picture's row; $FF: none)
_sp_shad_y: .res 1      ; $FF: none
_sp_aim_x: .res 1
_sp_aim_y: .res 1       ; $FF: none
_sp_pin_h: .res 1       ; 0: none
_sp_pin_x: .res 1
_sp_pin_y: .res 1
_sp_pose: .res 1        ; $FF: none
_sp_man_x: .res 1
_sp_man_y: .res 1
_sp_bar: .res 1         ; 1: the gauge
_sp_mark_y: .res 1      ; its mark's row, $FF: none
list:   .res 2
s_col:  .res 1          ; a strip: its column, its header's second byte,
s_wid:  .res 1          ; its cycles in its first zone and in the next,
s_cost: .res 1          ; its x, its page
s_tail: .res 1
s_x:    .res 1
s_page: .res 1
temp:   .res 1
strips: .res 1
first:  .res 1          ; the set's first zone in slot_lo

        .segment "CONSBSS"
zlen:   .res NZONES     ; a zone's list so far
zleft:  .res NZONES     ; ...and the cycles it has left

        .rodata
picpage: .repeat NZONES, I
        .byte   PICPG + 8 * (I / 3)
        .endrepeat
picbyte: .repeat NZONES, I
        .byte   80 * (I .mod 3)
        .endrepeat
gpage:  .repeat 16, I
        .byte   PICPG + 8 * (I / 5)
        .endrepeat
gbyte:  .repeat 16, I
        .byte   $F0 + 3 * (I .mod 5)
        .endrepeat

        .code
; void spr_init(void): the picture's headers in every list, and their ends
_spr_init:
        lda     #0
        sta     first
        jsr     @set
        lda     #NZONES
        sta     first
@set:   ldx     #NZONES-1
@z:     txa
        clc
        adc     first
        tay
        lda     slot_lo,y
        sta     list
        lda     slot_hi,y
        sta     list+1
        ldy     #0
        lda     picbyte,x       ; 32 bytes, in 160B from here on
        sta     (list),y
        iny
        lda     #$C0
        sta     (list),y
        iny
        lda     picpage,x
        sta     (list),y
        iny
        lda     #0
        sta     (list),y
        iny
        sta     (list),y
        iny
        lda     picbyte,x       ; 31
        clc
        adc     #32
        sta     (list),y
        iny
        lda     #32-31
        sta     (list),y
        iny
        lda     picpage,x
        sta     (list),y
        iny
        lda     #64
        sta     (list),y
        iny
        lda     picbyte,x       ; 17
        clc
        adc     #63
        sta     (list),y
        iny
        lda     #32-17
        sta     (list),y
        iny
        lda     picpage,x
        sta     (list),y
        iny
        lda     #126
        sta     (list),y
        iny
        lda     #0
        sta     (list),y
        iny
        sta     (list),y
        dex
        bpl     @z
        rts

; a header in zone X's list, if it has the time (s_cost). X is kept.
header: lda     zleft,x
        sec
        sbc     s_cost
        bcc     @no
        sta     zleft,x
        txa
        clc
        adc     first
        tay
        lda     slot_lo,y
        sta     list
        lda     slot_hi,y
        sta     list+1
        ldy     zlen,x
        lda     s_col
        sta     (list),y
        iny
        lda     s_wid
        sta     (list),y
        iny
        lda     s_page
        sta     (list),y
        iny
        lda     s_x
        sta     (list),y
        iny
        tya
        sta     zlen,x
@no:    rts

; a strip whose top is row A - 80
strip:  tax
        and     #7
        sta     temp
        ora     #ARTPG
        sta     s_page
        txa
        lsr     a
        lsr     a
        lsr     a
        sec
        sbc     #UP / 8
        tax
        cpx     #NZONES
        bcs     @above
        jsr     header
@above: lda     temp
        beq     @out
        inx
        cpx     #NZONES
        bcs     @out
        lda     s_page
        sec                     ; (from $F0 + d to $E8 + d)
        sbc     #8
        sta     s_page
        lda     s_tail
        sta     s_cost
        jmp     header
@out:   rts

; void spr_build(void)
_spr_build:
        lda     #0
        ldx     _pic_buf        ; the set not shown
        bne     @s
        lda     #NZONES
@s:     sta     first
        ldx     #NZONES-1
@c:     lda     #SLOT_HDR
        sta     zlen,x
        lda     #ZONE_LEFT
        sta     zleft,x
        dex
        bpl     @c

        ; the pin
        lda     _sp_pin_h
        beq     @nopin
        jsr     pin
@nopin: ; the golfer: five strips
        lda     _sp_pose
        cmp     #NONE
        beq     @noman
        asl     a               ; (40 columns a pose)
        asl     a
        adc     _sp_pose
        asl     a
        asl     a
        asl     a
        sta     s_col
        lda     #$80 | (32 - 8)
        sta     s_wid
        lda     _sp_man_x
        sec
        sbc     #GOLFER_DX
        sta     s_x
        lda     #5
        sta     strips
        lda     _sp_man_y
        clc
        adc     #UP - GOLFER_DY
@man:   pha
        ldx     #8 + 24         ; (two strips in a zone share its bytes)
        stx     s_cost
        ldy     strips
        dey
        beq     @last
        ldx     #8
@last:  stx     s_tail
        jsr     strip
        lda     s_col
        clc
        adc     #8
        sta     s_col
        pla
        clc
        adc     #8
        dec     strips
        bne     @man
@noman: ; the ball's shadow, the ball
        ldy     _sp_ball
        beq     @noball
        dey
        lda     _sp_shad_y
        cmp     #NLINES
        bcs     @noshad
        lda     ar_shad_col,y
        sta     s_col
        lda     ar_shad_wid,y
        sta     s_wid
        lda     ar_shad_cost,y
        sta     s_cost
        sta     s_tail
        lda     _sp_ball_x
        sta     s_x
        lda     _sp_shad_y
        clc
        adc     #UP
        jsr     strip
@noshad:
        lda     _sp_ball_y
        cmp     #NLINES
        bcs     @noball
        ldy     _sp_ball
        dey
        lda     ar_ball_col,y
        sta     s_col
        lda     ar_ball_wid,y
        sta     s_wid
        lda     ar_ball_cost,y
        sta     s_cost
        sta     s_tail
        ldx     _sp_ball_x      ; (its dark edge is a pixel further left,)
        dex
        stx     s_x
        lda     _sp_ball_y      ; (and its foot a row under: 3 + size up)
        clc
        adc     #UP - 1
        sec
        sbc     _sp_ball
        jsr     strip
@noball:
        ; the aim mark
        lda     _sp_aim_y
        cmp     #NLINES
        bcs     @noaim
        ldy     #0
        ldx     _sp_aim_x
        jsr     one
        lda     _sp_aim_y
        clc
        adc     #UP - 6
        jsr     strip
@noaim: ; the gauge, and its mark
        lda     _sp_bar
        beq     @end
        lda     #$80 | (32 - 3)
        sta     s_wid
        lda     #8 + 9
        sta     s_cost
        lda     #GAUGE_COL
        sta     s_x
        ldy     #15
@ga:    sty     temp
        lda     gbyte,y
        sta     s_col
        lda     gpage,y
        sta     s_page
        tya
        tax
        inx
        inx
        jsr     header
        ldy     temp
        dey
        bpl     @ga
        lda     _sp_mark_y
        cmp     #NONE
        beq     @end
        ldy     #1
        ldx     #GAUGE_COL + GAUGE_W
        jsr     one
        lda     _sp_mark_y
        clc
        adc     #UP - 3
        jsr     strip
@end:   ; every list's end
        ldx     #NZONES-1
@e:     txa
        clc
        adc     first
        tay
        lda     slot_lo,y
        sta     list
        lda     slot_hi,y
        sta     list+1
        ldy     zlen,x
        iny
        lda     #0
        sta     (list),y
        dex
        bpl     @e
        rts

; the strip ar_one Y (the aim mark, the falling mark, the pole) at X
one:    stx     s_x
        lda     ar_one_col,y
        sta     s_col
        lda     ar_one_wid,y
        sta     s_wid
        lda     ar_one_cost,y
        sta     s_cost
        sta     s_tail
        rts

; the pin: its pole a strip a zone, from the one under the flag's to its
; foot's; then the flag's strip over it, which has the pole's first rows
; too (a pin of less than eight rows is that strip alone)
pin:    lda     _sp_pin_y
        clc
        adc     #UP + 1
        sec
        sbc     _sp_pin_h
        sta     strips          ; its top row, 80 more
        lda     _sp_pin_h
        cmp     #8
        bcc     @flag
        ldy     #2
        ldx     _sp_pin_x
        jsr     one
        lda     _sp_pin_y       ; the foot's zone first: cut under it
        and     #7
        clc
        adc     #ARTPG - 7
        sta     s_page
        lda     _sp_pin_y
        lsr     a
        lsr     a
        lsr     a
        tax
        lda     strips
        lsr     a
        lsr     a
        lsr     a
        sec
        sbc     #UP / 8
        sta     temp            ; the flag's zone (under 0: above the picture)
@pole:  cpx     temp
        beq     @flag
        jsr     header
        lda     #ARTPG
        sta     s_page
        dex
        bpl     @pole
@flag:  ldx     _sp_pin_h
        cpx     #18
        bcc     @f
        ldx     #18
@f:     ldy     ar_pins,x
        lda     ar_pin_col,y
        sta     s_col
        lda     ar_pin_wid,y
        sta     s_wid
        lda     ar_pin_cost,y
        sta     s_cost
        sta     s_tail
        lda     _sp_pin_x
        sta     s_x
        lda     strips
        jmp     strip
