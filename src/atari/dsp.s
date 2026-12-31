;
; dsp.s -- the display's interrupts. Two kinds of screen:
;
;   text   24 rows of ANTIC 2 (scr.c); each row its own colours from the
;          rw_* tables, loaded by a DLI on the row before
;   view   a row of words, 136 lines of ANTIC E (the picture the server
;          sent, view.s), a blank line and three more rows of words. The
;          picture's four inks change down the screen: the server's bands.
;          A DLI on the line before each band stores its inks; the last is
;          the lower words' colours.
;
; A DLI's stores must fall in the blank between two lines, and the only way
; there is a store to WSYNC, which holds the CPU to the line's end if it
; lands by cycle 103. The interrupt begins at cycle 10 to 16 (whatever
; instruction it meets has to end first), the OS takes 11 cycles to get to
; the handler and the 5200's BIOS 16, and from cycle 20 ANTIC has every
; other cycle for the line's picture: each CPU cycle spent before that
; store costs two. So the store comes first, after a PHA and no more than
; one LDA #: late by a cycle and the colours change a whole line down, on
; that frame only (the rows' and the bands' edges flickered, the 5200's on
; most frames). And after it the stores must be done by cycle 24: a store
; on cycle n shows from colour clock 2n - 1, the picture's first is 48, and
; a later one is the old colour at the left edge.
; tools/atarisim/dlicheck.py holds both, on an emulator that counts ANTIC's
; cycles.
;
; The picture's DLIs are a chain of stubs in RAM, one a band, the inks
; immediate in each, VDSLST moved on by the tail they share: no register to
; save but A, no table to index, and the four inks are in before ANTIC
; fetches the line's first byte.
;
; The VBI stays short (FujiBlast's traps): IRQs go back on first unless it
; came in over an IRQ handler; it writes the registers the OS's second
; stage would copy, and skips that stage (CRITIC). It also places the
; players and missiles from their shadows (pm_*), so a frame never shows
; one moved and another not.
;
        .export _dsp_init, _dsp_mode, _dsp_dma, _dsp_vwait
        .export _dsp_stub, _dsp_swing, _dsp_under, _dsp_lit, _dsp_last
        .export _dl_text, _dl_view, _rw_bk, _rw_c1, _rw_c2
        .export _bd_bk, _bd_p0, _bd_p1, _bd_p2, _zone_col, _hud_bk, _hud_c1, _hud_c2
        .export _pm_x, _pm_col, _pm_size, _pm_sizem, _vbi_count
        .import _snd_vbi
.ifndef __ATARI5200__
        .export _vbi_owed, _vbi_rest
.endif
.ifdef LINK_STATS
        .import _main_beat
        .export _blanks_lost, _marks_main
.endif
        .importzp ptr1
.ifdef __ATARI5200__
        .import vbi_tail        ; (crt0.s: the clock, the pots, then out)
.else
        .constructor clrlow, 30
.endif

        .include "hw.inc"

ROWS    = 24
BANDS   = 46            ; the picture's bands, the bar's zones, the words under it
STUB    = 27            ; a band's interrupt, in bytes (stub, below)
S_P2    = 2             ; where its inks are: COLPF2, COLBK, COLPF1, COLPF0
S_BK    = 10
S_P1    = 15
S_P0    = 20
S_TAIL  = 25            ; ...and where it goes on to

        .segment "PMGFREE"
_dl_text: .res 32       ; the text screen's display list
_dl_view: .res 160      ; the picture's
_rw_bk:  .res ROWS      ; each text row's border, text brightness, background
_rw_c1:  .res ROWS
_rw_c2:  .res ROWS
_bd_bk:  .res BANDS     ; each band's inks: COLBK, COLPF0, COLPF1, COLPF2 (its
_bd_p0:  .res BANDS     ; stub has them once the picture's rows reach it:
_bd_p1:  .res BANDS     ; dsp_lit)
_bd_p2:  .res BANDS
nx_bk:   .res 1
nx_c1:   .res 1
nx_c2:   .res 1

        .segment "ZEROPAGE"
dli_idx: .res 1         ; the text row the next DLI loads

        .segment "BSS"
stubs:   .res BANDS * STUB      ; the picture's DLIs, a band each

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
_zone_col:  .res 2      ; the swing bar's colour (player 2) from its second zone down, its third

.ifndef __ATARI5200__
masked:  .res 1         ; not 0: this VBI interrupted code with IRQs off
twice:   .res 1
_vbi_owed: .res 1       ; $80: the VBI's unhurried half is still to do
.endif
.ifdef LINK_STATS
_blanks_lost: .res 1    ; frames whose chain was not rewound (255 at the most)
ends:    .res 1         ; how often the chain's last stub ran since the VBI
beat:    .res 1         ; the main loop's count when it was last seen to move
still:   .res 1         ; VBIs since
.endif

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

; void dsp_vwait(void): until a vertical blank has passed
_dsp_vwait:
        lda     _vbi_count
@w:     cmp     _vbi_count
        beq     @w
        rts

; ---- the text screen's DLI: the next row's colours, ready since the last --
; Nothing before the WSYNC but the PHA. The three stores are in by cycle 11
; of the row's first line, which ANTIC has to itself from cycle 26.
tdli:   pha
        sta     WSYNC
        lda     nx_c2
        sta     COLPF2
        lda     nx_bk
        sta     COLBK
        lda     nx_c1
        sta     COLPF1
        txa
        pha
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

; ---- the picture's DLIs: a band's four inks ---------------------------------
; A band's stub as dsp_stub copies it to RAM, its inks 0: the band is dark
; until the picture's rows reach it. One ink is loaded before the WSYNC
; (nine cycles in all: the 5200's store still lands eleven cycles before
; the deadline at the worst), and it is COLPF2's, stored where the line
; before is still at the screen's right edge: the border there is COLBK's,
; which goes second, in the blank. The other two follow at once; the last
; is in by cycle 19, and by 21 on the two lines that load ANTIC's memory
; scan counter (their cycles 6 and 7 are ANTIC's too).
; The words under the picture are a text row, whose first line ANTIC takes
; whole from cycle 18: three stores fit before it, not four. That row has
; no use for COLPF0, so COLPF0 is the last and dsp_last cuts it off.
; No CLI in here: this may have interrupted the serial port's IRQ handler
; before it acknowledged its byte, and with IRQs back on the same IRQ would
; be taken again inside, and the byte stored twice.
stub:   pha
        lda     #0
        sta     WSYNC
        sta     COLPF2
        lda     #0
        sta     COLBK
        lda     #0
        sta     COLPF1
        lda     #0
        sta     COLPF0
        jmp     vnext
        .assert * - stub = STUB, error, "the band's stub is not STUB bytes"

; Where a stub goes on to: the next DLI is the next stub's. Two bands change
; the swing bar's colour as well (the bar is at the left edge, drawn by
; then: its colour is a line late, which view.c allows for).
vn_sw:  lda     _zone_col
        jmp     vn_pm
vn_un:  lda     _zone_col+1
vn_pm:  sta     COLPM0+2
vnext:  lda     VDSLST
        clc
        adc     #STUB
        sta     VDSLST
        bcc     vlast
        inc     VDSLST+1
vlast:  pla
        rti

; The chain's end. LINK_STATS (a disk for finding out: make atari
; LINK_STATS=1) counts it: more than once between two VBIs, and one was lost.
vend:
.ifdef LINK_STATS
        inc     ends
        lda     ends
        cmp     #2
        bne     vlast
        inc     _blanks_lost
        bne     vlast
        dec     _blanks_lost
.endif
        jmp     vlast

; ptr1 = band A's stub
sptr:   tax
        lda     #<stubs
        sta     ptr1
        lda     #>stubs
        sta     ptr1+1
        txa
        beq     @x
@a:     lda     ptr1
        clc
        adc     #STUB
        sta     ptr1
        bcc     @n
        inc     ptr1+1
@n:     dex
        bne     @a
@x:     rts

; void __fastcall__ dsp_stub(uint8_t band): its stub, dark. Never while the
; picture's DLIs run (view.c: the display off and a blank passed).
_dsp_stub:
        jsr     sptr
        ldy     #STUB-1
@c:     lda     stub,y
        sta     (ptr1),y
        dey
        bpl     @c
        rts

; void __fastcall__ dsp_swing(uint8_t band), dsp_under(uint8_t band): from
; this band down the swing bar is its second zone's colour, its third's
_dsp_swing:
        jsr     sptr
        lda     #<vn_sw
        ldx     #>vn_sw
        bne     tail
_dsp_under:
        jsr     sptr
        lda     #<vn_un
        ldx     #>vn_un
tail:   ldy     #S_TAIL
        sta     (ptr1),y
        iny
        txa
        sta     (ptr1),y
        rts

; void __fastcall__ dsp_last(uint8_t band): the stub of the words under the
; picture: its inks, and no COLPF0. The chain ends here: it leaves VDSLST on
; itself. Only the VBI rewinds the chain, and a frame whose VBI never came ran
; it on past its end, into memory that held no code: the program stopped, the
; keyboard with it (tools/atarisim/lostblank.py).
_dsp_last:
        pha
        jsr     sptr
        ldy     #S_P0-1
        lda     #$4C            ; jmp vlast
        sta     (ptr1),y
        iny
        lda     #<vend
        sta     (ptr1),y
        iny
        lda     #>vend
        sta     (ptr1),y
        pla
        ; (and its inks: dsp_lit, whose COLPF0 falls in the jmp's place: not that one)
        tax
        bpl     lit3            ; (always: a band's number)

; void __fastcall__ dsp_lit(uint8_t band): its inks, from the bd_* tables
; (a byte at a time: a DLI may run its stub between any two)
_dsp_lit:
        pha
        jsr     sptr
        pla
        tax
        ldy     #S_P0
        lda     _bd_p0,x
        sta     (ptr1),y
lit3:   ldy     #S_P2
        lda     _bd_p2,x
        sta     (ptr1),y
        ldy     #S_BK
        lda     _bd_bk,x
        sta     (ptr1),y
        ldy     #S_P1
        lda     _bd_p1,x
        sta     (ptr1),y
        rts

.ifdef LINK_STATS
; Two figures at the right edge, under the picture and on the text screens'
; last row: the left counts with the main loop, the right with the VBI. When
; the main loop has stood still for two seconds, where it is comes before
; them: the interrupted address, in hexadecimal.
marks:  lda     #0
        sta     ends
        lda     _main_beat
        cmp     beat
        beq     @same
        sta     beat
        lda     #0
        sta     still
@same:  lda     still
        cmp     #120
        bcs     @stop
        inc     still           ; (the main loop shows them: _marks_main)
        rts
@stop:  tsx                     ; the stack: our caller (2), Y X A P PCL PCH
        lda     $0108,x
        ldy     #0
        jsr     hex
        lda     $0107,x
        jsr     hex
_marks_main:
@two:   lda     _main_beat
        ldy     #5
        jsr     fig
        lda     _vbi_count
        iny
fig:    lsr     a
        lsr     a
        lsr     a
        lsr     a
        and     #7
        jmp     digit
hex:    pha
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        jsr     digit
        iny
        pla
        and     #15
        jsr     digit
        iny
        rts
digit:  cmp     #10
        bcc     @d
        adc     #6              ; (carry set: 'A' is 17 past '0')
@d:     adc     #$90            ; (inverse)
        sta     HUD+73,y
        sta     TEXT+23*40+33,y
        rts
.endif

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
.ifdef __ATARI5200__
        bne     @irq
.else
        sta     masked
        bne     @irq
        lda     _vbi_owed       ; (the last one's, if no serial IRQ came to do it)
        sta     twice
        lda     #0
        sta     _vbi_owed
.endif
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
        lda     #<stubs         ; the first band's
        sta     VDSLST
        lda     #>stubs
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
.ifdef __ATARI5200__
        jsr     players
@tail:  jsr     _snd_vbi
.else
; This VBI may have interrupted the serial port's IRQ handler: then no IRQ is
; taken till it returns, and a serial byte lasts 920 cycles. All of it took up
; to 850, and more on PAL: a byte was lost now and then, and with it a piece of
; the course. So then only what the screen needs at once is done here, and
; the rest by the handler as it leaves, IRQs on (nstream.s: owes).
@tail:
.ifdef LINK_STATS
        jsr     marks
.endif
        lda     masked
        beq     @now
        lda     #$80
        sta     _vbi_owed
        bne     @keys
@now:   lda     twice
        beq     @once
        jsr     _snd_vbi
@once:  jsr     _vbi_rest
@keys:
.endif
        jmp     vbi_leave

.ifndef __ATARI5200__
_vbi_rest:
        lda     _dsp_mode
        beq     @snd
        jsr     players
@snd:   jmp     _snd_vbi
.endif

players:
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
        rts

vbi_leave:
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
