;
; spr.s -- what moves on the NES's picture, as sprites: the ball and its
; shadow, the aim mark, the swing gauge with its falling mark, the golfer,
; the pin, the first in front (server/internal/nes has the same, and
; gen/nes/nestab.s the art and its places, from there). spr_build writes a
; page of them, the one not showing; crt0.s sends it at a frame's start.
;
        .export _spr_build
        .export _sp_ball, _sp_ball_y, _sp_shade, _sp_ball_x, _sp_aim_x, _sp_pin_x, _sp_man_x
        .export _sp_aim_y, _sp_pin_y, _sp_pin_h, _sp_pose, _sp_man_y, _sp_shirt
        .export _sp_bar, _sp_level, _sp_mark, _spr_dirty
        .import _oam, _oam2
        .import man_from, man_num, man_dx, man_dy, man_tile, man_attr
        .import pin_top, pin_next, gauge_tile
        .importzp _oam_show
        .include "nestab.inc"   ; gen/nes: server/cmd/nesgen

PIC_Y   = 16                    ; the picture's first line
PIC_H   = 144

        .segment "ZEROPAGE"
dst:    .res 2
ex:     .res 2                  ; the next sprite's place: x, 16 bits,
ey:     .res 1                  ; and its line on the screen
attr:   .res 1
snum:   .res 1
stmp:   .res 1
gx:     .res 1
pin_left: .res 1

        .segment "BSS"
_sp_ball:   .res 1
_sp_ball_y: .res 1
_sp_shade:  .res 1
_sp_ball_x: .res 2
_sp_aim_x:  .res 2
_sp_pin_x:  .res 2
_sp_man_x:  .res 2
_sp_aim_y:  .res 1
_sp_pin_y:  .res 1
_sp_pin_h:  .res 1
_sp_pose:   .res 1
_sp_man_y:  .res 1
_sp_shirt:  .res 1
_sp_bar:    .res 1
_sp_level:  .res 1
_sp_mark:   .res 1
_spr_dirty: .res 1

        .segment "CODE"

; a sprite of tile A at ex, ey with attr; one off the left by less than its
; width stands at the edge (a sprite can't be cut there), one farther off,
; or off the right, isn't there. Y: the page's next byte.
put:    ldx     ex+1
        beq     @on
        inx
        bne     @no
        ldx     ex
        cpx     #<-7
        bcc     @no
        ldx     #0
        stx     ex
@on:    cpy     #0              ; (64 already)
        bne     @go
        ldx     snum
        bne     @no
@go:    pha
        ldx     ey              ; (a sprite shows from the line after its own)
        dex
        txa
        sta     (dst),y
        iny
        pla
        sta     (dst),y
        iny
        lda     attr
        sta     (dst),y
        iny
        lda     ex
        sta     (dst),y
        iny
        inc     snum
@no:    rts

; uint8_t spr_build(void): the page made (its high byte)
_spr_build:
        lda     #0
        sta     dst
        sta     snum
        sta     attr            ; (palette 0: the things')
        tay
        lda     #>_oam
        cmp     _oam_show
        bne     @pg
        lda     #>_oam2
@pg:    sta     dst+1

        ; the ball, dark round it: its left a pixel before it, its foot on
        ; its row
        lda     _sp_ball
        beq     @aim
        lda     _sp_ball_y
        cmp     #PIC_H
        bcs     @shade
        clc
        adc     #PIC_Y - 1
        sec
        sbc     _sp_ball        ; (row - wide, and it is a pixel wider than its size)
        sta     ey
        lda     _sp_ball_x
        sec
        sbc     #1
        sta     ex
        lda     _sp_ball_x+1
        sbc     #0
        sta     ex+1
        lda     _sp_ball
        clc
        adc     #T_BALL - 1
        jsr     put
@shade: lda     _sp_shade
        cmp     #PIC_H
        bcs     @aim
        adc     #PIC_Y
        sta     ey
        lda     _sp_ball_x
        sta     ex
        lda     _sp_ball_x+1
        sta     ex+1
        lda     _sp_ball
        clc
        adc     #T_SHADE - 1
        jsr     put

@aim:   lda     _sp_aim_y
        cmp     #PIC_H
        bcs     @bar
        adc     #PIC_Y - 7
        sta     ey
        lda     _sp_aim_x
        sta     ex
        lda     _sp_aim_x+1
        sta     ex+1
        lda     #T_AIM
        jsr     put

        ; the gauge: sixteen, from its top; those over the line filled as
        ; far as the level goes
@bar:   lda     _sp_bar
        beq     @man
        lda     #0
        sta     ex+1
        lda     _sp_mark
        cmp     #$80
        beq     @rows
        lda     #GAUGE_COL + 8  ; the falling mark, beside its row
        sta     ex
        lda     #PIC_Y + GAUGE_ZERO - 3
        sec
        sbc     _sp_mark
        sta     ey
        lda     #T_MARK
        jsr     put
@rows:  lda     #GAUGE_COL
        sta     ex
        lda     #PIC_Y + GAUGE_ZERO - GAUGE_MAX
        sta     ey
        lda     #GAUGE_MAX - 8  ; the rows under this sprite
        sta     stmp
        jmp     gauge
@man:   jmp     man

gauge:  ldx     #0              ; X: its nine tiles in the table
@next:  stx     gx
        lda     _sp_level       ; how much of its eight rows
        sec
        sbc     stmp
        bcs     @a
        lda     #0
@a:     cmp     #9
        bcc     @b
        lda     #8
@b:     clc
        adc     gx
        tax
        lda     gauge_tile,x
        ldx     ey              ; (its zone's palette: over 100% the things')
        cpx     #PIC_Y + GAUGE_ZERO - GAUGE_FULL
        ldx     #0
        bcc     @c
        inx
@c:     stx     attr
        jsr     put
        lda     ey
        clc
        adc     #8
        sta     ey
        lda     gx
        clc
        adc     #9
        tax
        lda     stmp
        sec
        sbc     #8
        sta     stmp
        bcs     @next
        lda     #2              ; under the line: always the same
        sta     attr
        ldx     #GAUGE_LOW0
@low:   stx     gx
        lda     gauge_tile,x
        jsr     put
        lda     ey
        clc
        adc     #8
        sta     ey
        ldx     gx
        inx
        cpx     #GAUGE_LOW0 + 4
        bne     @low

        ; the golfer, the ball at his feet
man:    ldx     _sp_pose
        cpx     #MAN_POSES
        bcs     pin
        lda     man_num,x
        sta     stmp
        lda     man_from,x
        tax
@next:  stx     gx
        lda     _sp_man_x
        clc
        adc     man_dx,x
        sta     ex
        lda     _sp_man_x+1
        adc     #$FF            ; (dx is less than 0)
        sta     ex+1
        lda     _sp_man_y
        clc
        adc     man_dy,x        ; (with the picture's first line in it)
        sta     ey
        lda     man_attr,x
        sta     attr
        lda     man_tile,x
        jsr     put
        ldx     gx
        inx
        dec     stmp
        bne     @next

        ; the pin, from its foot up: poles, then the two with the flag
pin:    lda     #0
        sta     attr
        lda     _sp_pin_h
        beq     rest
        cmp     #PIN_MAX + 1
        bcc     @h
        lda     #PIN_MAX
@h:     sta     stmp
        lda     _sp_pin_x
        sta     ex
        lda     _sp_pin_x+1
        sta     ex+1
        lda     _sp_pin_y
        cmp     #PIC_H
        bcs     rest
        adc     #PIC_Y - 7
        sta     ey
        lda     stmp
        sta     pin_left
@next:  cmp     #17             ; A: the rows still to stand
        bcs     @pole
        cmp     #9
        ldx     stmp
        lda     pin_next,x
        bcs     @p1
        lda     pin_top,x
@p1:    jsr     put
        jmp     @up
@pole:  lda     #T_POLE
        jsr     put
@up:    lda     ey
        sec
        sbc     #8
        sta     ey
        bcc     rest
        lda     pin_left
        sec
        sbc     #8
        bcc     rest
        beq     rest
        sta     pin_left
        jmp     @next

rest:   tya                     ; the others off the screen
        beq     @maybe
@off:   lda     #$F8
@o:     sta     (dst),y
        iny
        iny
        iny
        iny
        bne     @o
@done:  lda     dst+1
        ldx     #0
        rts
@maybe: lda     snum            ; (none at all, or all 64)
        beq     @off
        bne     @done
