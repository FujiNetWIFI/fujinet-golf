;
; maria.s -- the 7800's display: MARIA's lists of display lists are in ROM
; (gen/atari7800/a78tab.s, from server/cmd/a78gen), one for each screen, and
; here are the interrupts (DLIs) that go with them and the clock.
;
;   none   nothing but the frame's DLI (a text screen being built)
;   text   24 rows of 320A text, each its own paper and ink (scr.c)
;   pic    a row of words, the picture's 18 zones of 160B, four blank lines,
;          six rows of words: two of these, for the two sets of the zones'
;          lists (spr.s makes the one not shown)
;
; The DLIs, each its own handler (dli_vec): the DLI on an entry comes as
; MARIA ends the DMA of the zone above. A line shows the line after it was
; read, so the entry's first line is two lines on: _nmi waits for one of
; them (its first instruction: the longest lists leave little of the line),
; the handler, with what it stores ready in A and X, for the other. The
; CPU has 7 cycles then before MARIA stops it for that line's DMA: two
; stores, no more.
;
;   row    a text row's paper and ink
;   head   the paper of the words over the picture
;   gap    160B, the picture's paper
;   zoneN  the colors that change there (a78tab.s: the sky and the ground
;          are graded)
;   under  320A again, on the blank lines under the picture
;   frame  under the screen: the next frame's list and first handler, the
;          colors, the clock, the sound
;
; The clock is frame_count in jiffies of 1/60 s however fast the console
; runs (FujiBlast's): NTSC (59.92 Hz) counts one more every 1421 frames,
; PAL (49.86) six for five frames and one more every 523.
;
        .export _m_init, _m_show, _m_wait, _col_set, _col_dark
        .export _m_ntsc, _m_cur, _flip_req, _pic_buf, _col_kind
        .export _r_bg, _r_ink, _shirt, zcol
        .export _frame_count, _vbi_count, _nmi, _irq, dli_under
        .exportzp dli_vec
        .import _snd_vbi, dll_lo, dll_hi, dli_zones
        .import co_regs, co_zones, co_shirts

        .include "a78.inc"
        .include "a78tab.inc"

M_NONE  = 0
M_TEXT  = 1
M_PIC   = 2             ; (3: the other set)

        .segment "ZEROPAGE"
dli_vec: .res 2         ; the next DLI's handler (_nmi: JMP (dli_vec))
mptr:   .res 2

        .segment "CONSBSS"      ; (console RAM: what the DLIs read)
_r_bg:  .res NTROWS
_r_ink: .res NTROWS
regs:   .res 24         ; MARIA's colors as a picture begins
zcol:   .res NCHANGES   ; ...and those that change on its way down
dli_row: .res 1
_m_ntsc: .res 1
_m_cur: .res 1
m_want: .res 1
_flip_req: .res 1       ; 1: the other set of lists from the next frame
_pic_buf: .res 1        ; the set shown (0, 1)
_col_kind: .res 1       ; 0 a view's colors, 1 the flat ones
_shirt: .res 1          ; whose shirt, in the next lists
worn:   .res 1          ; ...and in the ones shown
hudpap: .res 1          ; the paper of the words over the picture
_frame_count: .res 2
_vbi_count: .res 1
fifth:  .res 1
cfix:   .res 2

        .code

; void m_init(void): NTSC or PAL; the blank screen and its frame DLI on.
; Once, at start-up.
_m_init:
        jsr     tvdetect
        lda     #<frame
        sta     dli_vec
        lda     #>frame
        sta     dli_vec+1
        jsr     setlist         ; (m_cur, m_want 0)
        jsr     fixreset
        jsr     _col_dark
        lda     #HUD_PAPER
        ldx     _m_ntsc
        bne     @p
        clc                     ; (PAL's hues are one on)
        adc     #$10
@p:     sta     hudpap
@vb:    bit     MSTAT           ; in a blank: DMA on
        bpl     @vb
        lda     #CT_TEXT
        sta     CTRL
        rts

; NTSC or PAL: the lines from one blank to the next (FujiBlast's)
tvdetect:
        bit     MSTAT
        bpl     tvdetect
@e:     bit     MSTAT
        bmi     @e
        lda     #0
        sta     mptr
        sta     mptr+1
@l:     sta     WSYNC
        inc     mptr
        bne     @n
        inc     mptr+1
@n:     bit     MSTAT
        bpl     @l
        ldx     #1
        lda     mptr+1          ; fewer than 267: NTSC
        cmp     #>267
        bcc     @set
        bne     @pal
        lda     mptr
        cmp     #<267
        bcc     @set
@pal:   dex
@set:   stx     _m_ntsc
        rts

; the list of screen m_want
setlist:
        lda     m_want
        sta     _m_cur
        cmp     #M_PIC
        bne     @l
        ora     _pic_buf
@l:     ldx     _m_ntsc
        bne     @n
        ora     #4              ; (PAL's four after NTSC's)
@n:     tax
        lda     dll_lo,x
        sta     DPPL
        lda     dll_hi,x
        sta     DPPH
        rts

fixreset:
        lda     #<1421
        ldx     #>1421
        ldy     _m_ntsc
        bne     @s
        lda     #<523
        ldx     #>523
@s:     sta     cfix
        stx     cfix+1
        rts

; ---- for C --------------------------------------------------------------------

; void __fastcall__ m_show(uint8_t kind): from the next frame (waits for it)
_m_show:
        sta     m_want
@w:     cmp     _m_cur
        bne     @w
        rts

; void m_wait(void): the next frame's DLI
_m_wait:
        lda     _vbi_count
@w:     cmp     _vbi_count
        beq     @w
        rts

; void col_set(void): col_kind's colors on this console (from the next frame)
_col_set:
        lda     _col_kind
        ldx     _m_ntsc
        bne     @n
        ora     #2
@n:     tax
        lda     regs_lo,x
        sta     mptr
        lda     regs_hi,x
        sta     mptr+1
        ldy     #23
@r:     lda     (mptr),y
        sta     regs,y
        dey
        bpl     @r
        lda     zone_lo,x
        sta     mptr
        lda     zone_hi,x
        sta     mptr+1
        ldy     #NCHANGES-1
@z:     lda     (mptr),y
        sta     zcol,y
        dey
        bpl     @z
        rts

; void col_dark(void): the picture's colors all black; the words' and the
; objects' as they are (set first)
_col_dark:
        jsr     _col_set
        lda     #0
        ldx     #9
@r:     sta     regs,x          ; (colors 1 and 3 of palettes 0 to 3)
        sta     regs+2,x
        dex
        dex
        dex
        bpl     @r
        ldx     #NCHANGES-1
@z:     sta     zcol,x
        dex
        bpl     @z
        rts

        .rodata
regs_lo: .byte  <co_regs, <(co_regs+24), <(co_regs+48), <(co_regs+72)
regs_hi: .byte  >co_regs, >(co_regs+24), >(co_regs+48), >(co_regs+72)
zone_lo: .byte  <co_zones, <(co_zones+NCHANGES), <(co_zones+2*NCHANGES), <(co_zones+3*NCHANGES)
zone_hi: .byte  >co_zones, >(co_zones+NCHANGES), >(co_zones+2*NCHANGES), >(co_zones+3*NCHANGES)

        .code
; ---- the DLIs -----------------------------------------------------------------

_nmi:   sta     WSYNC
        jmp     (dli_vec)
_irq:   rti

; a text row's paper and ink
rowdli: pha
        txa
        pha
        tya
        pha
        ldx     dli_row
        lda     _r_bg,x
        ldy     _r_ink,x
        sta     WSYNC
        sta     BACKGRND
        sty     P0C2
        inx
        stx     dli_row
        cpx     #NTROWS
        bcc     @r
        lda     #<frame
        sta     dli_vec
        lda     #>frame
        sta     dli_vec+1
@r:     pla
        tay
        pla
        tax
        pla
        rti

head:   pha
        lda     hudpap
        sta     WSYNC
        sta     BACKGRND
        lda     #<gap
        sta     dli_vec
        lda     #>gap
        sta     dli_vec+1
        pla
        rti

gap:    pha
        txa
        pha
        lda     #CT_PIC
        ldx     #0
        sta     WSYNC
        sta     CTRL
        stx     BACKGRND
        pla
        tax
        lda     #<dli_zones
        sta     dli_vec
        lda     #>dli_zones
        sta     dli_vec+1
        pla
        rti

dli_under:
        pha
        lda     #CT_TEXT
        sta     WSYNC
        sta     CTRL
        lda     #<frame
        sta     dli_vec
        lda     #>frame
        sta     dli_vec+1
        pla
        rti

; ---- the frame ----------------------------------------------------------------

frame:  pha
        txa
        pha
        tya
        pha
        lda     #CT_TEXT        ; the next frame's top rows: text (or blank)
        sta     CTRL
        lda     #FONTPG
        sta     CHARBASE
        lda     #0
        sta     BACKGRND
        ; the lists and the first handler (before anything long: should this
        ; run on into the next frame's first DLI, it nests in the right one)
        lda     _flip_req
        beq     @nf
        lda     #0
        sta     _flip_req
        lda     _shirt          ; (with them: not on the golfer before)
        sta     worn
        lda     _pic_buf
        eor     #1
        sta     _pic_buf
@nf:    jsr     setlist
        lda     _m_cur
        beq     @none
        cmp     #M_TEXT
        beq     @text
        lda     #<head
        ldy     #>head
        bne     @v              ; (always)
@text:  lda     #0
        sta     dli_row
        lda     #<rowdli
        ldy     #>rowdli
        bne     @v              ; (always)
@none:  lda     #<frame
        ldy     #>frame
@v:     sta     dli_vec
        sty     dli_vec+1
        ; the colors
.repeat 24, I
        lda     regs + I
        sta     P0C1 + (I / 3) * 4 + (I .mod 3)
.endrepeat
        lda     worn
        asl     a
        ldx     _m_ntsc
        bne     @sh
        ora     #16
@sh:    tax
        lda     co_shirts,x
        sta     P0C1 + (SHIRT_REG / 3) * 4 + (SHIRT_REG .mod 3)
        lda     co_shirts+1,x
        sta     P0C1 + ((SHIRT_REG + 1) / 3) * 4 + ((SHIRT_REG + 1) .mod 3)
        inc     _vbi_count
        jsr     clock
        jsr     _snd_vbi
        pla
        tay
        pla
        tax
        pla
        rti

; frame_count: 60 a second
clock:  jsr     @one
        lda     _m_ntsc
        bne     @fix
        inc     fifth           ; PAL: a sixth jiffy every five frames
        lda     fifth
        cmp     #5
        bcc     @fix
        lda     #0
        sta     fifth
        jsr     @one
@fix:   lda     cfix
        bne     @dl
        dec     cfix+1
@dl:    dec     cfix
        lda     cfix
        ora     cfix+1
        bne     @r
        jsr     fixreset
@one:   inc     _frame_count
        bne     @r
        inc     _frame_count+1
@r:     rts
