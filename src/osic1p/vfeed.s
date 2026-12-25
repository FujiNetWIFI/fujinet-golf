; vfeed.s -- the scene's cells into the picture, for src/osic1p/view.c.
;
;   void view_runs(void)
;       vf_ptr[0..vf_n): a scene's runs, three bytes each (cells, pattern,
;       inks: the class over, high, and the class under). A run's character
;       and colour are worked out once and put in the picture (pic_g,
;       pic_h) from vf_row, vf_col on, and on the screen too unless a text
;       screen is up. After the last row view_whole is 1 and what is left
;       is let be. A run may end in the next call's bytes (vf_run, vf_got).
;   void view_blit(void)
;       The whole picture to the screen.
;
; A cell of two classes is one the server drew as a pattern of the one on
; the other; the tables (gen/osic1p: server/cmd/osigen, from the server's
; internal/osi, which refview draws with) say which of the two can be the
; character's set dots, and in what hue. Where neither can, or the one that
; keeps its colour has three quarters of the cell, the cell is all one
; class. The 6502 has its indexed reads and writes to itself here: neither
; the picture nor the screen minds being read.

        .export _view_runs, _view_blit
        .import _vf_ptr, _vf_n, _vf_run, _vf_got, _vf_pats, _vf_pat, _vf_set
        .import _vf_row, _vf_col, _view_whole, _scr_up, _osi_color
        .import _pic_g, _pic_h
        .import ot_glyph, ot_hue, ot_pairlo, ot_pairhi, ot_rank, ot_near, ot_popc

.if OSI_LAYOUT = 48
COLS    = 48
ROWS    = 9
STRIDE  = 64
SCREEN  = $D000 + $8B + STRIDE  ; (the picture's row 0 is the screen's row 1)
PIXELS  = 8                     ; a cell's
.else
COLS    = 24
ROWS    = 19
STRIDE  = 32
SCREEN  = $D000 + $85 + STRIDE
PIXELS  = 4
.endif
CLASSES = 10

.segment "ZEROPAGE"
zsrc:   .res 2
zpg:    .res 2                  ; the row: its characters, its colours,
zph:    .res 2
zvr:    .res 2                  ; and where both are on the screen
zcr:    .res 2
zpair:  .res 2
zg:     .res 1                  ; the run's character and colour
zh:     .res 1
zpat:   .res 1
zover:  .res 1
zunder: .res 1
zrule:  .res 1
zshow:  .res 1                  ; bit 7: to the screen; bit 6: its colours too
zleft:  .res 1

.segment "RODATA"
pglo:   .repeat ROWS, row
        .byte <(_pic_g + row * COLS)
        .endrepeat
pghi:   .repeat ROWS, row
        .byte >(_pic_g + row * COLS)
        .endrepeat
phlo:   .repeat ROWS, row
        .byte <(_pic_h + row * COLS)
        .endrepeat
phhi:   .repeat ROWS, row
        .byte >(_pic_h + row * COLS)
        .endrepeat
sclo:   .repeat ROWS, row
        .byte <(SCREEN + row * STRIDE)
        .endrepeat
schi:   .repeat ROWS, row
        .byte >(SCREEN + row * STRIDE)
        .endrepeat
tens:   .byte 0, 10, 20, 30, 40, 50, 60, 70, 80, 90

.segment "CODE"

; row X's places
place:  lda pglo,x
        sta zpg
        lda pghi,x
        sta zpg+1
        lda phlo,x
        sta zph
        lda phhi,x
        sta zph+1
        lda sclo,x
        sta zvr
        sta zcr
        lda schi,x
        sta zvr+1
        clc
        adc #4
        sta zcr+1
        rts

; zshow, as the screen is
shown:  lda #0
        ldx _scr_up
        bne @set
        lda #$80
        ldx _osi_color
        beq @set
        lda #$C0
@set:   sta zshow
        rts

_view_runs:
        lda _view_whole
        bne @out
        jsr shown
        lda _vf_ptr
        sta zsrc
        lda _vf_ptr+1
        sta zsrc+1
        ldx _vf_row
        jsr place
@byte:  lda _vf_n
        beq @out
        dec _vf_n
        ldy #0
        lda (zsrc),y
        inc zsrc
        bne :+
        inc zsrc+1
:       ldx _vf_got
        sta _vf_run,x
        inx
        cpx #3
        bcs @run
        stx _vf_got
        bcc @byte
@run:   lda #0
        sta _vf_got
        jsr look
        jsr fill
        lda _view_whole
        beq @byte
@out:   rts

; The run's character and colour: zg, zh.
look:   lda _vf_run+2
        and #15
        cmp #CLASSES
        bcc :+
        lda #0
:       sta zunder
        ldy _vf_run+1
        beq under               ; no pattern: all of it the class under
        cpy _vf_pats
        beq :+
        bcs under               ; (one the scene has not)
:       lda _vf_pat-1,y
        beq under
        sta zpat
        lda _vf_run+2
        lsr a
        lsr a
        lsr a
        lsr a
        cmp #CLASSES
        bcs under
        sta zover
        ldx _vf_set             ; the look's table for this kind of scene
        lda ot_pairlo,x
        sta zpair
        lda ot_pairhi,x
        sta zpair+1
        ldx zover
        lda tens,x
        clc
        adc zunder
        tay
        lda (zpair),y
        beq most
        sta zrule
        asl a                   ; the class under's dots are the set ones
        bpl :+
        lda zpat
        eor #(1 << PIXELS) - 1
        sta zpat
:       lda zrule
        and #$20
        bne @char
        ldx zpat
        lda ot_popc,x
        cmp #PIXELS * 3 / 4
        bcs whole
@char:  ldx zpat
        lda ot_near,x
        sta zg
        lda zrule
        and #$0E
        sta zh
        rts
whole:  bit zrule               ; all of it whose dots those are
        bvs under
over:   ldx zover
        .byte $2C               ; (BIT abs: skips the ldx)
under:  ldx zunder
        ; class X's fill
        txa
        ldy _vf_set
        clc
        adc tens,y
        tax
        lda ot_glyph,x
        sta zg
        lda ot_hue,x
        sta zh
        rts
most:   ldx zpat                ; the class with more of it
        lda ot_popc,x
        cmp #PIXELS / 2
        bcc under
        bne over
        ldx zover               ; half each: the one of the higher rank
        ldy zunder
        lda ot_rank,x
        cmp ot_rank,y
        beq under
        bcs over
        bcc under

; vf_run[0] cells of zg, zh from vf_row, vf_col on.
fill:   lda _vf_run
        beq @done
        sta zleft
        ldy _vf_col
@cell:  lda zg
        sta (zpg),y
        bit zshow
        bpl @hue
        sta (zvr),y
@hue:   lda zh
        sta (zph),y
        bit zshow
        bvc @next
        sta (zcr),y
@next:  iny
        cpy #COLS
        bcs @row
@more:  dec zleft
        bne @cell
        sty _vf_col
@done:  rts
@row:   ldx _vf_row
        inx
        stx _vf_row
        cpx #ROWS
        bcs @last
        jsr place
        ldy #0
        beq @more
@last:  lda #1
        sta _view_whole
        rts

_view_blit:
        jsr shown
        ldx #0
@row:   stx zleft
        jsr place
        ldy #COLS - 1
@cell:  lda (zpg),y
        sta (zvr),y
        bit zshow
        bvc :+
        lda (zph),y
        sta (zcr),y
:       dey
        bpl @cell
        ldx zleft
        inx
        cpx #ROWS
        bcc @row
        rts
