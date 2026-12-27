;
; engine.s -- the IIgs's picture: the 65816 in its native mode, in bank 1
; beside the screen it draws. (The C is in bank 0, in emulation mode; it
; calls with gs_call, gslow.s, and what it hands over is on the direct
; page, gs.inc.)
;
; The screen is bank 1's $2000-$9FFF; the hardware copies every write to
; bank $E1, which is what shows. A pixel is four bits, the left of a byte's
; two high. Each line has a control byte (SCB) that picks one of sixteen
; palettes: the picture's 168 lines have 0-14, made for each scene from its
; horizon (shade), and the four rows of words 15.
;
; The rules are the server's (server/internal/apple2gs, which has them in
; Go), and so are the tables (gen/apple2gs/gs1.s, from server/cmd/gsgen).
;
        .setcpu "65816"
        .include "gs.inc"
        .include "gstab.inc"
        .include "proto.inc"

        .import fix_pal, map_pal, sky_pals, ground_a, ground_b, sky_pal, sky_pair, tree_ends
        .import noise, rowpat, class_pat, class_val, pat_pair, font, spread, gauge
        .import text_scb, word_pal, text_pals
        .import _gs_codes

        .segment "B1CODE"
        .a16
        .i16

; native mode, 16-bit registers; the direct page GDP, the data bank 1; X
; the call. It must be the segment's first.
entry:  jsr     (calls,x)
        rtl
calls:  .addr   init, begin, feed, redraw, clear, wipe, dark, texton, wordson
        .addr   save, rest, rect, golfer, gaugerow, cells, show

; A = a line's address, from its number
rowad:  asl
        asl
        asl
        asl
        asl
        sta     T0              ; 32
        asl
        asl                     ; 128
        clc
        adc     T0
        adc     #SCREEN
        rts

; ---- start-up: the grain ----
; A class with a grain has two rows of its pixels made: one that begins on
; an even pixel of the noise, one on an odd.
init:   stz     T0
        ldy     #PAT_BASE
@pat:   ldx     T0
        stz     T1
        sep     #$20
        .a8
        lda     pat_pair,x
        sta     T2              ; its slot
        lda     pat_pair+1,x
        sta     T3              ; its grain's
        lda     pat_pair+2,x
        sta     T1              ; its noise
        rep     #$20
        .a16
        stz     ACC
@two:   lda     ACC
        sta     LEVEL
        lda     #PAT_LEN
        sta     CNT
@byte:  jsr     pixel
        .a8
        asl
        asl
        asl
        asl
        sta     PART
        rep     #$20
        .a16
        jsr     pixel
        .a8
        ora     PART
        sta     a:0,y
        rep     #$20
        .a16
        iny
        dec     CNT
        bne     @byte
        inc     ACC
        lda     ACC
        cmp     #2
        bne     @two
        lda     T0
        clc
        adc     #4
        sta     T0
        cmp     #PATS*4
        bne     @pat
        stz     SKYIS
        stz     VS
        stz     KN
        stz     ROW
        stz     DRAW
        stz     WHOLE
        stz     LOST
        rts

; the next pixel of the noise, as a slot: returns with an 8-bit A
pixel:  lda     LEVEL
        and     #63
        clc
        adc     T1
        tax
        inc     LEVEL
        sep     #$20
        .a8
        lda     noise,x
        beq     :+
        lda     T3
        rts
:       lda     T2
        rts
        .a16

; ---- a scene ----
; a new one: what is kept is dropped
begin:  stz     KN
        stz     LOST
start:  lda     #2
        sta     VS
        stz     GOT
        stz     COLX
        stz     ROW
        stz     RLEN
        stz     RBAD
        stz     RDONE
        stz     WHOLE
        lda     #SCREEN
        sta     LINEAD
        rts

; the one that is kept, again (after a text screen)
redraw: jsr     start
        lda     #KEPT
        sta     SRC
        lda     #1
        sta     SRC+2
        lda     KN
        sta     TOTAL
        bne     decode
        rts

; PN bytes more of it, at PT
feed:   lda     PN
        beq     @out
        clc
        adc     KN
        cmp     #KEEP+1
        bcs     @lost
        ldx     PT
        lda     KN
        adc     #KEPT           ; (the carry is clear)
        tay
        lda     PN
        dec
        .byte   $54, $01, $00   ; mvn: bank 0 to bank 1
        lda     KN
        clc
        adc     PN
        sta     KN
        bra     :+
@lost:  lda     #1
        sta     LOST
:       lda     PT
        sta     SRC
        stz     SRC+2
        lda     PN
        sta     TOTAL
        bra     decode
@out:   rts

; TOTAL bytes at SRC
decode: stz     POS
next:   ldy     POS
        cpy     TOTAL
        bcs     @out
        lda     [SRC],y
        and     #$FF
        iny
        sty     POS
        ldx     VS
        jsr     (states,x)
        bra     next
@out:   rts
states: .addr   idle, header, rows, runlen
idle:   rts

header: ldx     GOT
        sep     #$20
        .a8
        sta     HDR,x
        rep     #$20
        .a16
        inx
        stx     GOT
        cpx     #SCENE_HDR
        bcc     :+
        lda     #4
        sta     VS
        lda     DRAW
        beq     :+
        jmp     shade
:       rts

rows:   cmp     #ROW_REPEAT
        bcs     repeat
        jsr     keep
        tax
        lsr
        lsr
        lsr
        lsr
        sta     CLS
        txa
        and     #15
        beq     @long
        sta     LEN
        jmp     run
@long:  lda     #6
        sta     VS
        rts
runlen: jsr     keep
        clc
        adc     #16
        sta     LEN
        lda     #4
        sta     VS
        jmp     run

; the row above, 1 to 16 times more: the same runs, a row's own fills
repeat: and     #15
        inc
        sta     AGAIN
@row:   lda     ROW
        cmp     #PICH
        bcs     @out
        lda     DRAW
        beq     @skip
        lda     RDONE
        beq     @skip
        lda     RBAD
        ora     COLX
        beq     @runs
@skip:  jsr     nextrow
        bra     @next
@runs:  ldy     #0
@run:   lda     ROWBUF,y
        iny
        tax
        lsr
        lsr
        lsr
        lsr
        and     #15
        sta     CLS
        txa
        and     #15
        bne     :+
        lda     ROWBUF,y
        iny
        and     #$FF
        clc
        adc     #16
:       sta     LEN
        sty     RPOS
        jsr     run
        ldy     RPOS
        cpy     RLEN
        bcc     @run
@next:  dec     AGAIN
        bne     @row
@out:   rts

; the row's bytes kept, for the rows that repeat it (A is as it was)
keep:   ldx     RDONE
        beq     :+
        stz     RLEN
        stz     RBAD
        stz     RDONE
:       ldx     RLEN
        cpx     #ROW_MAX
        bcs     @bad
        sep     #$20
        .a8
        sta     ROWBUF,x
        rep     #$20
        .a16
        inx
        stx     RLEN
        rts
@bad:   ldx     #1
        stx     RBAD
        rts

; a run: LEN pixels of class CLS
run:    lda     ROW
        cmp     #PICH
        bcs     @out
        lda     #320            ; (a run never passes its row's end)
        sec
        sbc     COLX
        cmp     LEN
        bcs     :+
        sta     LEN
:       lda     DRAW
        beq     @on
        lda     COLX
        bne     :+
        jsr     rowset
:       jsr     fill
@on:    lda     COLX
        clc
        adc     LEN
        sta     COLX
        cmp     #320
        bcc     @out
        stz     COLX
        lda     #1
        sta     RDONE           ; what is kept is all of a row
        bra     nextrow
@out:   rts

nextrow:
        lda     LINEAD
        clc
        adc     #LINE_B
        sta     LINEAD
        inc     ROW
        lda     ROW
        cmp     #PICH
        bcc     :+
        stz     VS
        lda     #1
        sta     WHOLE
:       rts

; a row begins: its palette, its sky, its place in the grain; and the
; clock's blank counted, if one began (gslow.s's frame_tick takes it up)
rowset: lda     ROW
        tax
        and     #63
        asl
        tay
        lda     rowpat,y
        sta     ROWP
        sep     #$20
        .a8
        lda     LINETAB,x
        sta     SCB,x
        lda     SKYTAB,x
        sta     SKYW
        sta     SKYW+1
        lda     $C046
        and     #$08
        beq     :+
        sta     $C047
        inc     VBLS
:       rep     #$20
        .a16
        rts

; LEN pixels of CLS at COLX of the row at LINEAD. A run's first pixel may
; be a byte's second: only then is there anything to keep in that byte (the
; run after puts the last byte's second pixel right).
fill:   lda     COLX
        lsr
        sta     T0
        clc
        adc     LINEAD
        tay
        lda     COLX
        clc
        adc     LEN
        dec
        lsr
        sec
        sbc     T0
        inc
        sta     BM              ; the bytes it is in
        lda     CLS
        cmp     #N_CLASSES
        bcc     :+
        lda     #0
:       asl
        tax
        lda     class_pat,x
        bne     grained
        lda     class_val,x
        cpx     #C_SKY*2
        bne     :+
        lda     SKYW
:       sta     T1
        lda     COLX
        lsr
        bcc     @even
        sep     #$20
        .a8
        lda     T1
        and     #$0F
        sta     T2
        lda     a:0,y
        and     #$F0
        ora     T2
        sta     a:0,y
        rep     #$20
        .a16
        iny
        dec     BM
        beq     @out
@even:  lda     BM
        lsr
        bcc     @words
        sep     #$20
        .a8
        lda     T1
        sta     a:0,y
        rep     #$20
        .a16
        iny
        lda     BM
        lsr
@words: beq     @out
        sta     T2              ; three bytes of code each
        asl
        adc     T2
        eor     #$FFFF
        sec
        adc     #flatend
        sta     JV
        lda     T1
        jmp     (GDP+JV)
@out:   rts

grained:
        clc
        adc     ROWP
        adc     T0
        tax
        lda     COLX
        lsr
        bcc     @even
        sep     #$20
        .a8
        lda     a:0,x
        and     #$0F
        sta     T2
        lda     a:0,y
        and     #$F0
        ora     T2
        sta     a:0,y
        rep     #$20
        .a16
        inx
        iny
        dec     BM
        beq     @out
@even:  lda     BM
        lsr
        bcc     @words
        sep     #$20
        .a8
        lda     a:0,x
        sta     a:0,y
        rep     #$20
        .a16
        inx
        iny
        lda     BM
        lsr
@words: beq     @out
        asl                     ; six bytes of code each
        sta     T2
        asl
        adc     T2
        eor     #$FFFF
        sec
        adc     #copyend
        sta     JV
        jmp     (GDP+JV)
@out:   rts

; up to a line's 80 words of A at Y: entered so many from the end
flat:   .repeat 80, word
        sta     a:2*(79-word),y
        .endrepeat
flatend:
        rts
; ...and copied from X
copy:   .repeat 80, word
        lda     a:2*(79-word),x
        sta     a:2*(79-word),y
        .endrepeat
copyend:
        rts

; ---- a scene's shading, from its header: its palettes, each line's one ----
shade:  lda     HDR+SN_KIND
        and     #$FF
        cmp     #SK_MAP
        bne     @view
        lda     #MAPSKY         ; the map: flat, all the palettes one
        sta     SKY
        ldx     #PALOFF
@pal:   ldy     #map_pal
        lda     #16
        jsr     words
        cpx     #PALOFF+PIC_PALS*32
        bcc     @pal
        ldx     #PICH-2
@flat:  stz     LINETAB,x
        lda     #$FFFF
        sta     SKYTAB,x
        dex
        dex
        bpl     @flat
        jmp     install

@view:  lda     HDR+SN_HORIZON
        and     #$FF
        beq     @none
        cmp     #NO_HORIZON
        beq     @none
        cmp     #PICH-1
        bcc     :+
        lda     #PICH-2
:       sta     HOR
        lda     #SKY_PALS
        sta     SKY
        lda     #GROUND_A
        bra     :+
@none:  stz     HOR
        stz     SKY
        lda     #GROUND_B
:       sta     STEPS
        lda     #PICH-1
        sec
        sbc     HOR
        sta     ROWS

        ldx     #PALOFF         ; the palettes: first the sky's
        lda     SKY
        beq     @ground
        stz     IDX
@sky:   jsr     fixed
        lda     IDX             ; 14 bytes each
        jsr     by14
        adc     #sky_pals
        tay
        jsr     changes
        lda     IDX             ; the trees: (2 idx + 1) horizon / (2 sky (PICH - 1))
        asl
        tay
        lda     HOR
:       dey
        bmi     :+
        clc
        adc     HOR
        bra     :-
:       ldy     #2*SKY_PALS*(PICH-1)
        jsr     trees
        inc     IDX
        lda     IDX
        cmp     #SKY_PALS
        bcc     @sky

@ground:
        stz     IDX
        stz     ACC             ; idx * rows
@near:  jsr     fixed
        lda     IDX
        jsr     by14
        ldy     SKY
        beq     :+
        adc     #ground_a
        bra     :++
:       adc     #ground_b
:       tay
        jsr     changes
        lda     STEPS           ; the trees: (horizon + idx rows / steps) / (PICH - 1)
        sta     DEN
        lda     ACC
        ldy     #12
        jsr     divide
        clc
        adc     HOR
        ldy     #PICH-1
        jsr     trees
        lda     ACC
        clc
        adc     ROWS
        sta     ACC
        inc     IDX
        lda     STEPS
        cmp     IDX
        bcs     @near

        ldx     #0              ; the lines: the sky's, row * (levels - 1) / (horizon - 1)
        stz     ACC
        stz     LEVEL
        lda     HOR
        beq     @land
        dec
        bne     :+
        inc
:       sta     DEN
@row:   txa
        and     #1
        ora     LEVEL           ; (which is twice the level)
        tay
        sep     #$20
        .a8
        lda     sky_pal,y
        sta     LINETAB,x
        lda     sky_pair,y
        sta     SKYTAB,x
        rep     #$20
        .a16
        lda     ACC
        clc
        adc     #SKY_LEVELS-1
:       cmp     DEN
        bcc     :+
        sbc     DEN
        inc     LEVEL
        inc     LEVEL
        bra     :-
:       sta     ACC
        inx
        cpx     HOR
        bcc     @row

@land:  stz     ACC             ; the ground's: (row - horizon) * 4 steps / rows
        stz     LEVEL
        lda     STEPS
        asl
        asl
        sta     NUM
@line:  txa
        and     #3
        tay
        lda     order,y
        and     #$FF
        sta     T0
        lda     LEVEL
        and     #3
        cmp     T0
        beq     :+
        bcs     :++             ; past this line's: the next palette
:       lda     LEVEL
        lsr
        lsr
        bra     :++
:       lda     LEVEL
        lsr
        lsr
        inc
:       clc
        adc     SKY
        sep     #$20
        .a8
        sta     LINETAB,x
        lda     #$FF
        sta     SKYTAB,x
        rep     #$20
        .a16
        lda     ACC
        clc
        adc     NUM
:       cmp     ROWS
        bcc     :+
        sbc     ROWS
        inc     LEVEL
        bra     :-
:       sta     ACC
        inx
        cpx     #PICH
        bcc     @line

; the palettes to the screen. The sky's are the first three when there is a
; sky, so a picture drawn over one of the same kind keeps its colours'
; meaning till it is covered; over another kind the old one goes first.
install:
        lda     SKY
        cmp     SKYIS
        beq     :+
        sta     SKYIS
        jsr     clear
:       ldx     #PIC_PALS*32-2
:       lda     f:PALBUF,x
        sta     PALS,x
        dex
        dex
        bpl     :-
        rts

order:  .byte   0, 2, 1, 3

; A * 14; the carry is clear after
by14:   asl
        sta     T0
        asl
        asl
        asl
        sec
        sbc     T0
        clc
        rts

; at X of the direct page: the colours every palette has (X stays)
fixed:  phx
        ldy     #fix_pal
        lda     #16
        jsr     words
        plx
        rts
; ...and those from Y that change
changes:
        phx
        inx
        inx
        lda     #CHANGES
        jsr     words
        plx
        rts
; A words from Y (bank 1) to X of the direct page, both moved on
words:  sta     CNT
:       lda     a:0,y
        sta     $00,x
        iny
        iny
        inx
        inx
        dec     CNT
        bne     :-
        rts

; the trees' two colours into the palette at X (moved on to the next): they
; are A / Y of the way from far to near
trees:  sty     DEN
        ldy     #20
        jsr     divide
        sta     PART            ; in 256ths
        ldy     #0
        jsr     @tree
        sta     GS_LEAF*2,x
        jsr     @tree
        sta     GS_DARK*2,x
        txa
        clc
        adc     #32
        tax
        rts
@tree:  stz     OUTC
        lda     #3
        sta     CNT
@gun:   lda     tree_ends,y     ; far, and far - near
        and     #$FF
        sta     T0
        lda     tree_ends+1,y
        and     #$FF
        sta     T1
        iny
        iny
        lda     T0
        sec
        sbc     T1
        sta     MUL2
        lda     T0              ; (far as a high byte, for below)
        xba
        sta     T0
        lda     PART
        sta     MUL1
        lda     #0
@mul:   lsr     MUL2
        bcc     :+
        clc
        adc     MUL1
:       asl     MUL1
        phx
        ldx     MUL2
        bne     @more
        plx
        eor     #$FFFF          ; far * 256 + 128 - that
        sec
        adc     #128
        clc
        adc     T0
        xba
        and     #$FF
        clc                     ; to four bits: (v + 8) / 17
        adc     #8
        phy
        ldy     #0
:       cmp     #17
        bcc     :+
        sbc     #17
        iny
        bra     :-
:       sty     T1
        ply
        lda     OUTC
        asl
        asl
        asl
        asl
        ora     T1
        sta     OUTC
        dec     CNT
        bne     @gun
        rts
@more:  plx
        bra     @mul

; A (under 4096) * 2^(Y - 12) / DEN
divide: asl
        asl
        asl
        asl
        sta     NUM+2
        stz     NUM
        lda     #0
@bit:   asl     NUM
        rol     NUM+2
        rol
        cmp     DEN
        bcc     :+
        sbc     DEN
        inc     NUM
:       dey
        bne     @bit
        lda     NUM
        rts

; ---- the whole screen ----
; the picture's lines black
clear:  ldx     #PICH
        bra     blank
; every line
wipe:   ldx     #200
blank:  ldy     #SCREEN
@line:  lda     #0
        jsr     flat
        tya
        clc
        adc     #LINE_B
        tay
        dex
        bne     @line
        rts

; every colour black (nothing shows while a screen is made)
dark:   ldx     #510
:       stz     PALS,x
        dex
        dex
        bpl     :-
        rts

; a text screen's lines and palettes
texton: ldx     #198
:       lda     text_scb,x
        sta     SCB,x
        dex
        dex
        bpl     :-
        ldx     #0
        ldy     #text_pals+32   ; each one's own three
@pal:   phx
        lda     #16
        sta     CNT
        phy
        ldy     #text_pals
:       lda     a:0,y
        sta     PALS,x
        iny
        iny
        inx
        inx
        dec     CNT
        bne     :-
        ply
        plx
        lda     a:0,y
        sta     PALS+WS_PAPER*2,x
        lda     a:2,y
        sta     PALS+WS_BAR*2,x
        lda     a:4,y
        sta     PALS+WS_BAND*2,x
        tya
        clc
        adc     #6
        tay
        txa
        adc     #32
        tax
        cpx     #PIC_PALS*32
        bcc     @pal
        bra     wordpal

; the picture's lines (their palettes come with a scene), the words' lines
wordson:
        ldx     #PICH-2
:       stz     SCB,x
        dex
        dex
        bpl     :-
        ldx     #30
        lda     #(PIC_PALS << 8) | PIC_PALS
:       sta     SCB+PICH,x
        dex
        dex
        bpl     :-
wordpal:
        ldx     #30
:       lda     word_pal,x
        sta     PALS+PIC_PALS*32,x
        dex
        dex
        bpl     :-
        rts

; ---- what moves ----
; A box: PW bytes from byte PX, PH lines from PY. X = its place, T3 what
; is from one line's end to the next
boxad:  lda     #LINE_B
        sec
        sbc     PW
        sta     T3
        lda     PY
        jsr     rowad
        clc
        adc     PX
        rts

; what is under it to PT
save:   jsr     boxad
        tax
        ldy     PT
@line:  lda     PW
        dec
        .byte   $54, $00, $01   ; mvn: bank 1 to bank 0
        txa
        clc
        adc     T3
        tax
        dec     PH
        bne     @line
        pea     $0101
        plb
        plb
        rts
; ...and back
rest:   jsr     boxad
        tay
        ldx     PT
@line:  lda     PW
        dec
        .byte   $54, $01, $00
        tya
        clc
        adc     T3
        tay
        dec     PH
        bne     @line
        rts

; The box as it stands in this bank, copied over itself: with the shadowing
; on again (view.c) that is what puts it on the screen.
show:   jsr     boxad
        tax
        tay
@line:  lda     PW
        dec
        .byte   $54, $01, $01
        txa
        clc
        adc     T3
        tax
        tay
        dec     PH
        bne     @line
        rts

; PW by PH pixels of slot PV at PX, PY
rect:   lda     PV
        asl
        asl
        asl
        asl
        ora     PV
        sta     T1
        lda     PY
        jsr     rowad
        sta     T3
        lda     PX
        lsr
        clc
        adc     T3
        sta     T3
@line:  ldy     T3
        ldx     PW
        lda     PX
        lsr
        sep     #$20
        .a8
        bcc     @even
        lda     T1
        and     #$0F
        sta     T2
        lda     a:0,y
        and     #$F0
        ora     T2
        sta     a:0,y
        iny
        dex
@even:  cpx     #2
        bcc     @tail
        lda     T1
        sta     a:0,y
        iny
        dex
        dex
        bra     @even
@tail:  cpx     #1
        bcc     @done
        lda     T1
        and     #$F0
        sta     T2
        lda     a:0,y
        and     #$0F
        ora     T2
        sta     a:0,y
@done:  rep     #$20
        .a16
        lda     T3
        clc
        adc     #LINE_B
        sta     T3
        dec     PH
        bne     @line
        rts

; The golfer: his pose's runs at PT (gen/apple2gs/gs0.s). His box begins at
; byte PB (it may be off the screen), PA 1 if a pixel in; PW bytes from PX
; and PH lines from PY of it are in the picture, PC lines above it, and
; what is under those is at PS. Each line is made in memory, from what is
; under him and his runs, and put on the screen in one go: nothing blinks.
golfer: lda     PT
        sta     SRC
        stz     SRC+2
        lda     PY
        jsr     rowad
        clc
        adc     PX
        sta     YAT
        lda     PX              ; where the first byte that shows is in his line
        sec
        sbc     PB
        clc
        adc     #GDP+GR
        sta     GX
        stz     ROWI
        ldy     #0
@row:   lda     [SRC],y
        iny
        iny
        sta     T1
        and     #$FF
        clc
        adc     PA
        sta     T0              ; the first run's place
        lda     T1
        xba
        and     #$FF
        sta     RUNS
        lda     ROWI
        cmp     PC
        bcc     @skip
        sbc     PC
        cmp     PH
        bcc     @line
@skip:  tya
        clc
        adc     RUNS
        tay
        jmp     @next
@line:  sty     POS
        ldx     PS
        ldy     GX
        lda     PW
        dec
        .byte   $54, $00, $00
        stx     PS
        ldy     POS
        lda     ROWI            ; which of the codes' two ways this line has them
        clc
        adc     PA
        and     #1
        asl
        asl
        asl
        asl
        asl
        sta     CTAB
        lda     RUNS
        beq     @put
@run:   lda     [SRC],y
        iny
        and     #$FF
        sta     T1
        and     #7
        inc
        sta     T2
        lda     T1
        lsr
        lsr
        lsr
        beq     @clear
        clc
        adc     CTAB
        tax
        lda     f:_gs_codes,x
        sta     T3
        lda     T2
        sta     NLEN
        lda     T0
        lsr
        tax
        sep     #$20
        .a8
        bcc     @even
        lda     T3
        and     #$0F
        sta     T1
        lda     GR,x
        and     #$F0
        ora     T1
        sta     GR,x
        inx
        dec     NLEN
@even:  lda     NLEN
        cmp     #2
        bcc     @tail
        lda     T3
        sta     GR,x
        inx
        dec     NLEN
        dec     NLEN
        bra     @even
@tail:  lda     NLEN
        beq     @done
        lda     T3
        and     #$F0
        sta     T1
        lda     GR,x
        and     #$0F
        ora     T1
        sta     GR,x
@done:  rep     #$20
        .a16
@clear: lda     T0
        clc
        adc     T2
        sta     T0
        dec     RUNS
        bne     @run
@put:   sty     POS
        ldx     GX
        ldy     YAT
        lda     PW
        dec
        .byte   $54, $01, $00
        lda     YAT
        clc
        adc     #LINE_B
        sta     YAT
        ldy     POS
@next:  inc     ROWI
        lda     ROWI
        cmp     #GOLF_H
        bcs     :+
        jmp     @row
:       pea     $0101
        plb
        plb
        rts

; a line of the swing gauge: PY, of kind PV (its zone * GK_KINDS + its kind)
gaugerow:
        lda     PY
        jsr     rowad
        tay
        lda     PV
        asl
        sta     T0
        asl
        adc     T0
        tax
        lda     gauge,x
        sta     a:GAUGE_X/2,y
        lda     gauge+2,x
        sta     a:GAUGE_X/2+2,y
        lda     gauge+4,x
        sta     a:GAUGE_X/2+4,y
        rts

; ---- letters ----
; PN of them at PT, on eight lines from PY and from letter PX across: in
; slot PV on PK; those with their high bit set in PI on PJ. A letter's
; shadow is at its right and under it, in its own cell.
cells:  lda     PK
        ldx     PV
        ldy     #SET0
        jsr     colset
        lda     PJ
        ldx     PI
        ldy     #SET1
        jsr     colset
        lda     PT
        sta     SRC
        stz     SRC+2
        lda     PX
        asl
        asl
        sta     YAT
        lda     PY
        jsr     rowad
        clc
        adc     YAT
        sta     YAT
        stz     CELL
@cell:  ldy     CELL
        cpy     PN
        bcc     :+
        rts
:       lda     [SRC],y
        ldx     #SET0
        bit     #$80
        beq     :+
        ldx     #SET1
:       and     #$7F
        ldy     $00,x
        sty     PAPW
        ldy     $02,x
        sty     DINK
        ldy     $04,x
        sty     DSHD
        ldy     YAT
        cmp     #' '
        bne     @glyph
        ldx     #8
        lda     PAPW
@blank: sta     a:0,y
        sta     a:2,y
        tya
        clc
        adc     #LINE_B
        tay
        lda     PAPW
        dex
        bne     @blank
        jmp     @on
@glyph: sec
        sbc     #$1C
        asl
        asl
        asl
        clc
        adc     #font
        sta     GX
        stz     ABOVE
        lda     #8
        sta     CNT
@line:  ldx     GX
        inc     GX
        lda     a:0,x
        and     #$FF
        sta     BITS
        lda     ABOVE
        lsr
        sta     SHD
        lda     BITS
        sta     ABOVE
        eor     #$FF
        and     SHD
        sta     SHD
        lda     BITS            ; the left four pixels
        lsr
        lsr
        lsr
        and     #$1E
        tax
        lda     spread,x
        and     DINK
        eor     PAPW
        sta     T0
        lda     SHD
        lsr
        lsr
        lsr
        and     #$1E
        tax
        lda     spread,x
        and     DSHD
        eor     T0
        sta     a:0,y
        lda     BITS            ; the right four
        and     #$0F
        asl
        tax
        lda     spread,x
        and     DINK
        eor     PAPW
        sta     T0
        lda     SHD
        and     #$0F
        asl
        tax
        lda     spread,x
        and     DSHD
        eor     T0
        sta     a:2,y
        tya
        clc
        adc     #LINE_B
        tay
        dec     CNT
        bne     @line
@on:    lda     YAT
        clc
        adc     #4
        sta     YAT
        inc     CELL
        jmp     @cell

; a set of three words at Y of the direct page: the paper (slot A), the
; paper to the ink (slot X), the paper to the shadow
colset: stx     T1
        tyx
        jsr     four
        sta     $00,x
        lda     T1
        jsr     four
        eor     $00,x
        sta     $02,x
        lda     #WS_SHADOW*$1111
        eor     $00,x
        sta     $04,x
        rts
; a slot in all four pixels of a word
four:   sta     T0
        asl
        asl
        asl
        asl
        ora     T0
        sta     T0
        xba
        ora     T0
        rts
