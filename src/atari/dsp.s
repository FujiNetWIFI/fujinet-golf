;
; dsp.s -- the display's interrupts. Two kinds of screen:
;
;   text   24 rows of ANTIC 2 (scr.c); each row its own colours from the
;          rw_* tables, loaded by a DLI on the row before
;   view   a row of words, 136 lines of ANTIC E (the picture the server
;          sent, view.s), a blank line and three more rows of words. The
;          picture's four inks change down the screen: the server's bands.
;          A DLI on the line before each band loads its inks from the bd_*
;          tables; the last entry is the lower words' colours.
;
; The VBI stays short (FujiBlast's traps): IRQs go back on first unless it
; came in over an IRQ handler; it writes the registers the OS's second
; stage would copy, and skips that stage (CRITIC). It also places the
; players and missiles from their shadows (pm_*), so a frame never shows
; one moved and another not.
;
        .export _dsp_init, _dsp_mode, _dsp_dma
        .export _dl_text, _dl_view, _rw_bk, _rw_c1, _rw_c2
        .export _bd_bk, _bd_p0, _bd_p1, _bd_p2, _bd_pm, _hud_bk, _hud_c1, _hud_c2
        .export _pm_x, _pm_col, _pm_size, _pm_sizem, _vbi_count
        .import _snd_vbi
.ifdef __ATARI5200__
        .import vbi_tail        ; (crt0.s: the clock, the pots, then out)
.else
        .constructor clrlow, 30
.endif

        .include "hw.inc"

ROWS    = 24
BANDS   = 46            ; the picture's bands, the bar's zones, the words under it

        .segment "PMGFREE"
_dl_text: .res 32       ; the text screen's display list
_dl_view: .res 160      ; the picture's
_rw_bk:  .res ROWS      ; each text row's border, text brightness, background
_rw_c1:  .res ROWS
_rw_c2:  .res ROWS
_bd_bk:  .res BANDS     ; each band's inks: COLBK, COLPF0, COLPF1, COLPF2
_bd_p0:  .res BANDS
_bd_p1:  .res BANDS
_bd_p2:  .res BANDS
_bd_pm:  .res BANDS     ; ...and the swing bar's colour (player 2) from there down
nx_bk:   .res 1
nx_c1:   .res 1
nx_c2:   .res 1

        .segment "ZEROPAGE"
dli_idx: .res 1         ; the band the next DLI loads

        .segment "BSS2"
_dsp_dma:   .res 1      ; SDMCTL: 0 while a screen is built
_dsp_mode:  .res 1      ; 0 text, 1 view
_hud_bk:    .res 1      ; the words' colours over and under the picture
_hud_c1:    .res 1
_hud_c2:    .res 1
_pm_x:      .res 8      ; HPOSP0-3, HPOSM0-3
_pm_col:    .res 4      ; COLPM0-3
_pm_size:   .res 4      ; SIZEP0-3
_pm_sizem:  .res 1
_vbi_count: .res 1

        .code

.ifndef __ATARI5200__          ; (the 5200's crt0 clears all its RAM)
; Low memory ($0480-$09FF: LOWBSS, BSS2) holds variables cc65 doesn't
; clear; picoboot used part of it while loading.
clrlow: lda     #0
        tax
@a:     sta     $0480,x
        sta     $0580,x
        sta     $0680,x
        sta     $0780,x
        sta     $0880,x
        inx
        bne     @a
        ldx     #$7F
@b:     sta     $0980,x
        dex
        bpl     @b
        rts
.endif

; void dsp_init(void)
_dsp_init:
        lda     #0
        sta     NMIEN
        lda     #<tdli
        sta     VDSLST
        lda     #>tdli
        sta     VDSLST+1
.ifdef __ATARI5200__
        lda     #$F8            ; the BIOS's font (the crt0 left CHBASE 0)
        sta     CHBASE
        lda     #<vbi
        sta     VVBLKI
        lda     #>vbi
        sta     VVBLKI+1
.else
        lda     #6              ; immediate VBI
        ldy     #<vbi
        ldx     #>vbi
        jsr     SETVBV
.endif
        lda     #$C0
        sta     NMIEN
        rts

; ---- the text screen's DLI: the next row's colours, ready since the last --
tdli:   pha
        txa
        pha
        lda     nx_c2
        ldx     nx_bk
        sta     WSYNC
        sta     COLPF2
        stx     COLBK
        lda     nx_c1
        sta     COLPF1
        jsr     prep
        pla
        tax
        pla
        rti

prep:   ldx     dli_idx
        inx
        stx     dli_idx
        cpx     #ROWS
        bcc     @ok
        ldx     #ROWS-1
@ok:    lda     _rw_bk,x
        sta     nx_bk
        lda     _rw_c1,x
        sta     nx_c1
        lda     _rw_c2,x
        sta     nx_c2
        rts

; ---- the picture's DLI: the next band's four inks ---------------------------
; Little may come before the WSYNC: one register is loaded, no more. With
; two loaded and Y saved as well, the 800's store to WSYNC came after the
; line's end was already past, the CPU slept through the next line too, and
; netstream's bytes were overrun wherever a picture had many bands (the
; map: a frame in two was damaged). The 5200's NMI takes five cycles longer
; still to get here. The four inks are written in the blank before the next
; line's first pixel; the gauge's colour after them (the gauge is at the
; left edge, already drawn by then: its colour is a line late, which view.c
; allows for). No CLI in here: this may have interrupted the serial port's
; IRQ handler before it acknowledged its byte, and with IRQs back on the
; same IRQ would be taken again inside, and the byte stored twice (it was:
; every scene with bands near busy rows came with doubled bytes).
vdli:   pha
        txa
        pha
        ldx     dli_idx
        lda     _bd_bk,x
        sta     WSYNC
        sta     COLBK
        lda     _bd_p0,x
        sta     COLPF0
        lda     _bd_p1,x
        sta     COLPF1
        lda     _bd_p2,x
        sta     COLPF2
        lda     _bd_pm,x
        sta     COLPM0+2
        inc     dli_idx
        pla
        tax
        pla
        rti

; ---- the VBI ----------------------------------------------------------------
vbi:
.ifdef __ATARI5200__
        pha                     ; (the 5200's BIOS pushes nothing: as the OS does)
        txa
        pha
        tya
        pha
.endif
        tsx                     ; the stack: Y X A P PCL PCH
        lda     $0104,x
        and     #$04
        bne     @irq
        cli
@irq:   lda     #0
        sta     ATRACT
        sta     dli_idx
        inc     _vbi_count
        lda     _dsp_dma
        sta     SDMCTL
        sta     DMACTL
        lda     _dsp_mode
        bne     @view
        ; text: row 0's colours, the DLI from row 1 on
        lda     #<_dl_text
        sta     DLISTL
        lda     #>_dl_text
        sta     DLISTL+1
        lda     #<tdli
        sta     VDSLST
        lda     #>tdli
        sta     VDSLST+1
        lda     _rw_bk
        sta     COLBK
        lda     _rw_c1
        sta     COLPF1
        lda     _rw_c2
        sta     COLPF2
        lda     #0
        sta     PRIOR
.ifndef __ATARI5200__
        sta     GPRIOR
.endif
        sta     GRACTL          ; no players on text (they'd keep their last byte)
        jsr     prep
        jmp     @tail
@view:  lda     #<_dl_view
        sta     DLISTL
        lda     #>_dl_view
        sta     DLISTL+1
        lda     #<vdli
        sta     VDSLST
        lda     #>vdli
        sta     VDSLST+1
        lda     _hud_bk
        sta     COLBK
        lda     _hud_c1
        sta     COLPF1
        lda     _hud_c2
        sta     COLPF2
        lda     #$01            ; players over the picture
        sta     PRIOR
.ifndef __ATARI5200__
        sta     GPRIOR
.endif
        lda     #3
        sta     GRACTL
        ldx     #7
@hp:    lda     _pm_x,x
        sta     HPOSP0,x
        dex
        bpl     @hp
        ldx     #3
@pc:    lda     _pm_col,x
        sta     COLPM0,x
        lda     _pm_size,x
        sta     SIZEP0,x
        dex
        bpl     @pc
        lda     _pm_sizem
        sta     SIZEM
@tail:  jsr     _snd_vbi
.ifdef __ATARI5200__
        lda     #1              ; the crt0's shadows not copied (see above)
        sta     CRITIC
        jmp     vbi_tail
.else
        lda     KEYDEL          ; the keyboard's debounce, stage 2's job
        beq     @kd
        dec     KEYDEL
@kd:    lda     #1              ; no stage 2 (see above)
        sta     CRITIC
        jmp     SYSVBV
.endif
