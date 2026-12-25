; crt0.s -- FujiNet Golf on the NES: start-up, the frame's interrupts, the
; display and the PPU's queue. From FujiBarrage's src/nes/crt0.s.
;
; The picture (DM_PIC): 32 by 18 tiles, each its own, from line 16. Its
; tiles are in CHR-RAM twice (a copy is five banks of 2K, 128 tiles, four
; rows each; banks 0-9 and 10-19 in MMC3's 1K units): one copy shows while
; the next picture is written to the other, then they change places at a
; frame's start with the palettes and the blocks' (flip). R0 and R1 take
; the bands in turn, switched while the other one shows; the words under
; the picture are the HUD font's (banks 24-27), in the same name table.
;
;   NMI        R0 band 0, R1 the HUD's font (its blank: lines 0-15)
;   line  27   R1 band 1           (band 0 shows: lines 16-47)
;         59   R0 band 2           (band 1: 48-79)
;         91   R1 band 3           (band 2: 80-111)
;        123   R0 band 4           (band 3: 112-143)
;        151   R1 the HUD's font   (band 4: 144-159)
;        158   the split: rendering off in the blank after 159, the HUD's
;              palettes (the gap is black), R0 the HUD's font, rendering on
;              for line 168, without the sprites
;        223   off: from here to the end of the vertical blank the PPU is
;              free: the queue is drained, then the picture's tiles
;
; Text (DM_TEXT): the other name table, rows 3-26, in the text font (banks
; 28-31), one interrupt at line 215 for the drain. DM_OFF: the display off.
; Neither screen is drawn over the other: a scorecard in the middle of a
; hole is only another mode.
;
; Rendering going off mid-screen can spoil the sprites' memory: they are
; not shown again before the next frame's DMA, which is always done. The
; sprites are 8x8 from $1000 (banks 20-23), so MMC3's counter is clocked
; once a line.
;
; The NMI counts the frames (the server's 60 Hz: one NES frame in
; CLK_EVERY isn't counted), and when the IRQ's drain isn't running, drains,
; writes the palettes, sends the sprites and puts the display back; when it
; is, the IRQ does that after. Game code never touches the PPU while it
; shows a picture. While a text screen is drawn, ppu_direct is set: the NMI
; turns the display off and the game writes the PPU itself.
;
; MMC3's bank select register is shared: whoever writes it notes it in
; mmc3_sel first, and the interrupts put it back.
;
        .export         __STARTUP__ : absolute = 1
        .export         _exit
        .export         _ppu_drain, _prg_r6, _nmi_hook
        .exportzp       _qhead, _qtail, _ppu_direct, _mmc3_sel, _ppu_off
        .exportzp       _oam_show, _oam_next, _disp_mode, _r6_bank, _nes_region, _nes_count
        .export         _frame_count, _nes_frames, _ppuq, _oam, _oam2
        .export         _pal_pic, _pal_hud, _pal_text, _pal_spr, _pal_spr_dirty
        .export         _pal_new, _attr_new, _flip_shirt
        .exportzp       _strip_full, _flip_req, _pic_base, _pic_next, _oam_flip
        .export         _strip_bank, _strip_hi, _strips
        .export         _vbi_count
_vbi_count = _nes_frames
        .export         _irq_hits, _drain_left
        .import         initlib, donelib, callmain, zerobss, copydata
        .include        "zeropage.inc"

PPUCTRL   = $2000
PPUMASK   = $2001
PPUSTATUS = $2002
OAMADDR   = $2003
PPUSCROLL = $2005
PPUADDR   = $2006
PPUDATA   = $2007
OAMDMA    = $4014

CTRL_ON   = $88                 ; NMI, 8x8 sprites at $1000, background at $0000
MASK_ALL  = $1E                 ; background and sprites, no clipping
MASK_TEXT = $0A                 ; the background alone

DM_OFF    = 0
DM_TEXT   = 1
DM_PIC    = 2

SPR_BANK  = 20                  ; the sprites' 4K (1K units)
HUD_FONT  = 24                  ; the words' under the picture
TEXT_FONT = 28                  ; the text screens'
COPY_1    = 10                  ; the picture's second copy
HUD_ROW   = 21                  ; the HUD's first name row
HUD_LINES = 56
SLOTS     = 4                   ; the strips of tiles waiting: 512 bytes each

; The first interrupt: the counter is reloaded with the latch at the first
; line it is clocked on, and goes off at the end of the line before it has
; counted down; each sets the next (lines to it, less one).
PIC_FIRST   = 28
TEXT_FIRST  = 215

; Drain budgets, in units of 16 cycles, counted from the code below at its
; slowest: a copy of n bytes is 15n + 120 cycles, a fill 9n + 130, a tile
; 300 (its bank switched); a move of n VRAM bytes 33n + 150, a map of n
; cells 85n + 140 (n at most 16: scr.c). No command costs more than the
; IRQ's budget (or it would never be taken). It was 19 for every read
; until 2026-11-27: a shop's scroll ran the drain into the picture, and the
; writes corrupted the font. tools/nessim/nesrun's PPU guard watches for
; that now. The IRQ's starts at line 220 and the display must be back on
; by the pre-render line's dot 280 (or it isn't scrolled to the top): its
; budget is what leaves time for the NMI's work (the palettes, the DMA,
; show: ~1000 cycles) after. The NMI's own has the vertical blank before
; that work.
IRQ_BUDGET = 200                 ; (the text screens': from line 216)
PIC_BUDGET = 168                 ; (from line 224)
NMI_BUDGET = 70
NMI_OFF_BUDGET = 250            ; (DM_OFF: ~4000 cycles, well inside a frame)
OFF_DELAY  = 8                  ; the IRQ's wait before rendering goes off (dot ~150)
CLK_EVERY  = 608                ; 60.0988 * 607 / 608 = 60.000 Hz

Q_TILE    = $00                 ; queue ops: a tile (16 bytes)
Q_MAP     = 1                   ; op $80's: a read, remap, write of cells
Q_MOVE    = 2                   ; and a copy of VRAM
QBUF      = $0100               ; (the stack page's bottom: their buffer, 32 bytes)
                                ; $01-$7F: a copy of n bytes; $81-$FF: a fill of n & $7F

; ---------------------------------------------------------------------------
; The header: NES 2.0, mapper 4, 256K PRG, 32K CHR-RAM, 8K PRG-RAM.
.segment "HEADER"
        .byte   "NES", $1A
        .byte   16              ; PRG: 16 x 16K
        .byte   0               ; CHR-ROM: none (RAM)
        .byte   $40             ; mapper 4 (low); MMC3 sets the mirroring
        .byte   $08             ; NES 2.0
        .byte   0, 0            ; mapper high, submapper; ROM size high
        .byte   $07             ; PRG-RAM 64 << 7 = 8K
        .byte   $09             ; CHR-RAM 64 << 9 = 32K
        .byte   0, 0, 0, 0

; ---------------------------------------------------------------------------
.segment "ZEROPAGE"
_qhead:      .res 1             ; the queue: where the game writes next
_qtail:      .res 1             ; where the drain reads next
_ppu_direct: .res 1
_mmc3_sel:   .res 1             ; the game's bank select (6)
_r6_bank:    .res 1             ; and R6's bank
_disp_mode:  .res 1             ; DM_*, from the next frame
_ppu_off:    .res 1             ; the NMI has turned the display off
_oam_show:   .res 1             ; the sprites' page the NMI sends
_oam_next:   .res 1             ; the page to send from now on (0: none)
_strip_full: .res 1             ; strips decoded and not yet all in CHR-RAM
strip_tail:  .res 1             ; the slot being sent
strip_col:   .res 1             ; and its next tile
_flip_req:   .res 1             ; the picture is whole: show it when the last strip is there
_oam_flip:   .res 1             ; with the sprites' page made for it
_pic_base:   .res 1             ; the copy that shows (its first bank)
_pic_next:   .res 1             ; and the other
budget:      .res 1
irq_step:    .res 1
tmp_irq:     .res 1
in_drain:    .res 1             ; the IRQ's drain is going
nmi_late:    .res 1             ; and the NMI came meanwhile
cur_mode:    .res 1             ; the mode this frame shows
op:          .res 1
tmp:         .res 1
ahi:         .res 1
alo:         .res 1
cnt:         .res 1
qx:          .res 1
clk_n:       .res 2             ; frames to the next one not counted
_nes_count:  .res 2             ; (the count itself: tools/nessim)
_nes_region: .res 1             ; 0 NTSC, 1 PAL, 2 a Dendy (50 Hz, NTSC's lines)
pal5:        .res 1             ; (50 Hz: frames to the fifth, counted twice)
split_vec:   .res 2             ; the split for the console's lines

.segment "BSS"
_frame_count: .res 2            ; the game's 60 Hz (cleared by zerobss)
_nes_frames:  .res 2            ; every NMI
_pal_pic:     .res 16           ; the picture's palettes
_pal_text:    .res 16           ; the text screens'
_pal_new:     .res 16           ; the next picture's, and its blocks' (the
_attr_new:    .res 40           ; attribute table's first five rows)
_flip_shirt:  .res 1            ; the golfer's shirt in the sprites' next page
_strip_bank:  .res SLOTS        ; a strip's CHR bank and address (high)
_strip_hi:    .res SLOTS
_pal_hud:     .res 16           ; the HUD's, from the split
_pal_spr:     .res 16           ; the sprites'
_pal_spr_dirty: .res 1          ; written at the next NMI
_irq_hits:    .res 1            ; interrupts this frame (tools/nessim)
_drain_left:  .res 1            ; queue bytes left when the last drain stopped
_nmi_hook:    .res 2            ; called each NMI, after the PPU (the sound), if set

.segment "PPUQ"
_ppuq:       .res 256

; a strip: eight lines of the picture, plane 0 then plane 1, 32 bytes a line
.segment "STRIPS"
_strips:     .res 512 * SLOTS

.segment "OAM"
_oam:        .res 256

.segment "OAM2"
_oam2:       .res 256

; ---------------------------------------------------------------------------
.segment "STARTUP"

start:
        sei
        cld
        ldx     #$FF
        txs
        inx
        stx     PPUCTRL         ; NMI off
        stx     PPUMASK
        stx     $4010           ; no DMC interrupt
        lda     #$40
        sta     $4017           ; no APU frame interrupt
        stx     $E000           ; no MMC3 interrupt
        bit     PPUSTATUS
@v1:    bit     PPUSTATUS
        bpl     @v1

        ; MMC3: PRG mode 0 ($8000 R6, $A000 R7, $C000 fixed), CHR mode 0
        ldy     #0
@mm:    sty     $8000
        lda     mmc3_init,y
        sta     $8001
        iny
        cpy     #8
        bne     @mm
        lda     #$80
        sta     $A001           ; WRAM on, writable
        lda     #0
        sta     $A000           ; two name tables: the picture's, the text's

        ; the cartridge's 8K: all of it zero (BSS2, HIGH and the rest that
        ; zerobss doesn't clear come up as the RAM powered on)
        lda     #0
        sta     $00
        tay
        ldx     #$60
@wram:  stx     $01
@wb:    sta     ($00),y
        iny
        bne     @wb
        inx
        cpx     #$80
        bne     @wram

        ; RAM: all of it zero (the stack's page too: nothing is on it yet)
        lda     #0
        tax
@clr:   sta     $00,x
        sta     $0100,x
        sta     $0200,x
        sta     $0300,x
        sta     $0400,x
        sta     $0500,x
        sta     $0600,x
        sta     $0700,x
        inx
        bne     @clr
        lda     #6
        sta     _mmc3_sel
        sta     $8000
        lda     mmc3_init+6
        sta     _r6_bank

        ; sprites all off the screen
        lda     #$F8
@ofs:   sta     _oam,x
        sta     _oam2,x
        inx
        bne     @ofs
        lda     #>_oam
        sta     _oam_show
        lda     #COPY_1
        sta     _pic_next

@v2:    bit     PPUSTATUS
        bpl     @v2

        ; the console: a loop's passes (12 cycles each) from this vertical
        ; blank to the next: NTSC ~2482 ($9xx), PAL ~2771 ($Axx), a Dendy
        ; (50 Hz, NTSC's lines) ~2955 ($Bxx); a blank missed: again
@reg:   bit     PPUSTATUS       ; (a fresh blank's start: the flag stays up
@rf:    bit     PPUSTATUS       ; till read, so the last wait's may be old)
        bpl     @rf
        ldx     #0
        ldy     #0
@rc:    inx
        bne     @rb
        iny
@rb:    bit     PPUSTATUS
        bpl     @rc
        .assert >@rc = >*, error, "the console's count: a branch across a page (13 cycles)"
        stx     _nes_count
        sty     _nes_count+1
        cpy     #$0C
        bcs     @reg
        lda     #0              ; NTSC
        cpy     #$0A
        bcc     @rs
        lda     #1              ; PAL
        cpy     #$0B
        bcc     @rs
        lda     #2              ; Dendy
@rs:    sta     _nes_region
        lda     #5
        sta     pal5
        ldx     #<split         ; the HUD's split: PAL's lines are shorter (a
        ldy     #>split         ; Dendy's are NTSC's)
        lda     _nes_region
        cmp     #1
        bne     @sv
        ldx     #<split_pal
        ldy     #>split_pal
@sv:    stx     split_vec
        sty     split_vec+1

        jsr     zerobss
        jsr     copydata
        lda     #<(__CSTACK_START__ + __CSTACK_SIZE__)
        ldx     #>(__CSTACK_START__ + __CSTACK_SIZE__)
        sta     c_sp
        stx     c_sp+1
        lda     #1
        sta     _ppu_direct     ; the display stays off until the game shows one
        lda     #CTRL_ON
        sta     PPUCTRL         ; the frame clock
        cli                     ; (the scanline interrupts)
        jsr     initlib
        jsr     callmain
_exit:  jsr     donelib
        jmp     start

        .import __CSTACK_START__, __CSTACK_SIZE__

mmc3_init:
        .byte   0, 2                    ; CHR: the picture's
        .byte   SPR_BANK, SPR_BANK+1, SPR_BANK+2, SPR_BANK+3
        .byte   1, 0                    ; PRG: R6, R7 (golf-nes.cfg)

; ---------------------------------------------------------------------------
.segment "CODE"

; prg_r6(bank): the window at $8000 gets PRG bank A.
_prg_r6:
        ldx     #6
        stx     _mmc3_sel
        sta     _r6_bank
        stx     $8000
        sta     $8001
        rts

; chr(reg, bank): an interrupt's bank switch, the game's select put back.
; (Anything that writes the select notes it in mmc3_sel first: an NMI
; between the select and the bank puts the select back from there.)
.macro  chr_set reg, bank
        lda     _mmc3_sel
        pha
        lda     reg
        sta     _mmc3_sel
        sta     $8000
        lda     bank
        sta     $8001
        pla
        sta     _mmc3_sel
        sta     $8000
.endmacro

; ---------------------------------------------------------------------------
; The display for the next frame (in the vertical blank, or after the
; IRQ's drain): the mode's banks, palettes, scroll and first interrupt.
show:
        lda     _disp_mode
        sta     cur_mode
        bne     @on
        lda     #0              ; DM_OFF
        sta     PPUMASK
        sta     $E000
        rts
@on:    ; the palettes: the mode's (the split wrote the HUD's over them), the
        ; sprites' if they changed
        bit     PPUSTATUS
        ldx     #$3F
        stx     PPUADDR
        ldx     #0
        stx     PPUADDR
        cmp     #DM_PIC
        bne     @pt
@pb:    lda     _pal_pic,x
        sta     PPUDATA
        inx
        cpx     #16
        bne     @pb
        beq     @sd
@pt:    lda     _pal_text,x
        sta     PPUDATA
        inx
        cpx     #16
        bne     @pt
@sd:    lda     _pal_spr_dirty
        beq     @ps
        lda     #0
        sta     _pal_spr_dirty
        ldx     #0
@sp:    lda     _pal_spr,x
        sta     PPUDATA
        inx
        cpx     #16
        bne     @sp
@ps:    lda     #0              ; the interrupt off (acknowledged)
        sta     $E000
        sta     irq_step
        sta     _irq_hits
        lda     cur_mode
        cmp     #DM_PIC
        bne     @text
        chr_set #0, _pic_base   ; R0 band 0, R1 the font's blank
        chr_set #1, #HUD_FONT+2
        bit     PPUSTATUS
        lda     #CTRL_ON
        sta     PPUCTRL
        lda     #0
        sta     PPUSCROLL
        sta     PPUSCROLL
        lda     #PIC_FIRST
        ldx     #MASK_ALL
        bne     @go
@text:  chr_set #0, #TEXT_FONT
        chr_set #1, #TEXT_FONT+2
        bit     PPUSTATUS
        lda     #CTRL_ON | 1
        sta     PPUCTRL
        lda     #0
        sta     PPUSCROLL
        sta     PPUSCROLL
        lda     #TEXT_FIRST
        ldx     #MASK_TEXT
@go:    sta     $C000
        sta     $C001
        sta     $E001
        stx     PPUMASK
        rts

; The sprites' DMA, from the page the game last finished.
oam_send:
        lda     _oam_next
        beq     @dma
        sta     _oam_show
        lda     #0
        sta     _oam_next
        lda     _flip_shirt     ; whose shirt the page is for
        cmp     _pal_spr + 13
        beq     @dma
        sta     _pal_spr + 13
        sta     _pal_spr_dirty
@dma:   lda     #0
        sta     OAMADDR
        lda     _oam_show
        sta     OAMDMA
        rts

nmi:
        pha
        txa
        pha
        tya
        pha
        inc     _nes_frames
        bne     @nf
        inc     _nes_frames+1
@nf:    lda     _nes_region     ; 50 Hz: every fifth frame counts twice
        beq     @ntsc
        dec     pal5
        bne     @p1
        lda     #5
        sta     pal5
        inc     _frame_count
        bne     @p1
        inc     _frame_count+1
@p1:    inc     _frame_count
        bne     @c
        inc     _frame_count+1
        jmp     @c
@ntsc:  lda     clk_n           ; (one frame in CLK_EVERY isn't counted)
        bne     @cl
        lda     clk_n+1
        bne     @ch
        lda     #<(CLK_EVERY - 1)
        sta     clk_n
        lda     #>(CLK_EVERY - 1)
        sta     clk_n+1
        jmp     @c
@ch:    dec     clk_n+1
@cl:    dec     clk_n
        inc     _frame_count
        bne     @c
        inc     _frame_count+1
@c:     lda     _ppu_direct
        bne     @direct
        lda     in_drain
        bne     @late
        lda     #NMI_BUDGET
        ldx     cur_mode        ; (the display off and staying off: no picture
        bne     @nb             ; to keep, and no interrupt's drain: room for
        ldx     _disp_mode      ; any command)
        bne     @nb
        lda     #NMI_OFF_BUDGET
@nb:    jsr     _ppu_drain
        jsr     oam_send
        jsr     show
        jmp     @hook
@late:  lda     #1              ; the IRQ's drain shows it when done, and
        sta     nmi_late        ; calls the hook then (the drain may be mid
        jmp     @x              ; bank switch: the hook switches R6)
@direct:
        lda     #0
        sta     PPUMASK
        sta     $E000
        lda     #1
        sta     _ppu_off
@hook:  jsr     hook
@x:     pla
        tay
        pla
        tax
        pla
        rti

; the frame's hook (the sound: src/nes/snd.s), if set
hook:   lda     _nmi_hook+1
        beq     @x
        jmp     (_nmi_hook)
@x:     rts

; ---------------------------------------------------------------------------
; The scanline interrupt's steps (see the top). The field's: a bank
; register, its bank and the latch for the next; then the split, then off.
PIC_SWAPS = 5
irq_reg:  .byte 1, 0, 1, 0, 1
irq_band: .byte 2, 4, 6, 8, 0           ; (in the copy that shows; the last is the font)
irq_next: .byte 31, 31, 31, 27, 6

irq:
        pha
        txa
        pha
        tya
        pha
        inc     _irq_hits
        sta     $E000           ; acknowledged, off
        lda     cur_mode
        cmp     #DM_PIC
        bne     @off
        ldx     irq_step
        inc     irq_step
        cpx     #PIC_SWAPS
        bcs     @split
        lda     irq_next,x      ; (well before dot 260 of this line, where the
        sta     $C000           ; counter takes it: the next is n + 1 lines on)
        sta     $C001
        sta     $E001
        lda     irq_band,x
        beq     @font
        clc
        adc     _pic_base
        bne     @bank
@font:  lda     #HUD_FONT+2
@bank:  sta     tmp_irq
        chr_set {irq_reg,x}, tmp_irq
        jmp     @ret
@split: bne     @off            ; (step 7: the drain)
        jmp     (split_vec)     ; (the region's: start-up chose it)
        ; the end of the picture: off at dot ~150 of the next line, and
        ; the queue
        ; (in_drain first: an NMI from here until the display is back
        ; leaves the drain and the display to this; the picture's wait is
        ; no shorter than before, the text's the same)
@off:   lda     #1
        sta     in_drain
        lda     cur_mode
        cmp     #DM_PIC
        beq     @fo
        ldy     #OFF_DELAY - 1
@dl:    dey
        bne     @dl
@fo:    lda     #0
        sta     PPUMASK
        sta     $E000
        lda     #IRQ_BUDGET
        ldx     cur_mode
        cpx     #DM_PIC
        bne     @bud
        lda     #PIC_BUDGET
@bud:   jsr     _ppu_drain
@fin:   lda     #0              ; done: an NMI meanwhile is shown now
        sta     in_drain
        lda     nmi_late
        beq     @ret
        lda     #1
        sta     in_drain
        lda     #0
        sta     nmi_late
        jsr     oam_send
        jsr     show
        jsr     hook
        jmp     @fin
@ret:   pla
        tay
        pla
        tax
        pla
        rti

; ---------------------------------------------------------------------------
; The split (see the top). The interrupt comes at dot ~260 of the picture's
; last line but one (158). Rendering goes off in the blank after the last,
; so nothing of a sprite shows in the gap, then the
; video address is parked on palette entry 4, which no tile shows and is
; always black (with rendering off the screen shows the colour the address
; points at). The HUD's palettes go in one burst a line, each in a
; horizontal blank: the backdrop (then the address parked again), then a
; palette's three colours, which leave the address on entry 8, 12 or 16
; (the backdrop: black by then); a burst shows colours for 16 cycles at
; most, of the blank's 28. The bursts are a line apart (113.67 cycles: 114,
; 113, 114, 114); then the address for the HUD's name row and rendering on
; in line 167's blank. The counter isn't clocked meanwhile.

; delay n: exactly n cycles (n >= 2), a loop that stays in its page
.macro  delay n
        .local  lp
        .if n = 2
        nop
        .elseif n = 3
        bit     $00
        .elseif n = 4
        nop
        nop
        .elseif n = 5
        nop
        bit     $00
        .elseif n = 6
        nop
        nop
        nop
        .elseif n = 7
        nop
        nop
        bit     $00
        .else
        ; 5k + 1 cycles, k >= 1, then 2..6 more
        .local  k, r
        k = (n - 3) / 5
        r = n - (5 * k + 1)
        ldy     #k
lp:     dey
        bne     lp
        .assert >lp = >*, error, "delay: a loop across a page"
        .if r = 2
        nop
        .elseif r = 3
        bit     $00
        .elseif r = 4
        nop
        nop
        .elseif r = 5
        nop
        bit     $00
        .elseif r = 6
        nop
        nop
        nop
        .endif
        .endif
.endmacro

; Tuned in MesenCE with tools/nessim/scenecheck.py: every screen of it is
; right for SPLIT_D0 78-82 (PAL's 62-64), whatever the game was doing when
; the interrupt came; SPLIT_DR keeps the resume where it is (their sum).
.ifndef SPLIT_OFF
SPLIT_OFF = 58                  ; to rendering off, in the blank after line 159
.endif
.ifndef SPLIT_DP
SPLIT_DP = 93                   ; rendering off to the park (in the blank; the
                                ; IRQ's jmp (split_vec) is 2 cycles of 33)
.endif
.ifndef SPLIT_D0
SPLIT_D0 = 80                   ; the park to the first burst
.endif
.ifndef SPLIT_DR
SPLIT_DR = 185                  ; the last burst to the resume
.endif

; the split's body: rendering off, the park, the bursts a line apart
; (s0-s3: the cycles from one burst's reference write to the next's), the
; resume; dp, d0, dr as SPLIT_DP, SPLIT_D0, SPLIT_DR
.macro  split_body off, dp, d0, s0, s1, s2, s3, dr
        delay   off
        lda     #0
        sta     PPUMASK         ; rendering off (the gap row's tile is the
        delay   dp              ; backdrop's colour: the line is one)
        bit     PPUSTATUS       ; then in the blank,
        lda     #$3F
        sta     PPUADDR
        lda     #$04
        sta     PPUADDR         ; parked on entry 4
        lda     #HUD_LINES-1    ; the drain's interrupt: the HUD's lines after the resume
        sta     $C000
        sta     $C001
        sta     $E001
        chr_set #0, #HUD_FONT   ; (32 cycles; the gap's tile is the other half's)
        delay   (d0 - 32)       ; (it takes Y)
        lda     #$3F
        ldx     #$00
        ldy     _pal_hud
        ; burst 0: the backdrop (14 cycles from its address to parked)
        sta     PPUADDR
        stx     PPUADDR         ; <- the reference: v on entry 0
        sty     PPUDATA
        sta     PPUADDR
        lda     #$04
        sta     PPUADDR         ; parked
        delay   (s0 - 34)       ; (14 + d + 20 = s0)
        .repeat 2, p            ; (the words have two palettes)
        ldx     _pal_hud + 4 * p + 1
        ldy     _pal_hud + 4 * p + 2
        lda     #$3F
        sta     PPUADDR
        lda     #4 * p + 1
        sta     PPUADDR         ; <- the reference
        stx     PPUDATA
        sty     PPUDATA
        lda     _pal_hud + 4 * p + 3
        sta     PPUDATA         ; v on entry 4p+4: black
        .if p = 0
        delay   (s1 - 36)
        .endif
        .endrepeat
        delay   (s2 + s3 + dr)
        bit     PPUSTATUS
        lda     #0
        ldx     #>(HUD_ROW * 32)  ; (v, not an address: $2000 would be fine Y 2)
        ldy     #<(HUD_ROW * 32)
        sta     PPUSCROLL       ; (fine X 0; both, the toggle is $2006's too)
        sta     PPUSCROLL
        stx     PPUADDR
        sty     PPUADDR
        lda     #MASK_TEXT      ; (no sprites: what the chip had fetched of one
        sta     PPUMASK         ; when it was turned off would show here)
        pla
        tay
        pla
        tax
        pla
        rti
.endmacro

; PAL's lines are 106.5625 cycles (3.2 dots a cycle): the bursts 107, 106,
; 107 apart, the first earlier. Tuned in nesrun (NESRUN_REGION=pal) with
; its `events`, every write of the park and the bursts in a blank.
.ifndef SPLITP_OFF
SPLITP_OFF = 51
.endif
.ifndef SPLITP_DP
SPLITP_DP = 95
.endif
.ifndef SPLITP_D0
SPLITP_D0 = 63
.endif
.ifndef SPLITP_DR
SPLITP_DR = 171
.endif

.segment "SPLIT"                ; (a page of its own: no loop branches across one)
split:
        split_body SPLIT_OFF, SPLIT_DP, SPLIT_D0, 114, 113, 114, 114, SPLIT_DR
        .assert >split = >*, error, "split: more than a page"
.segment "SPLIT2"               ; (PAL's: a page of its own too)
split_pal:
        split_body SPLITP_OFF, SPLITP_DP, SPLITP_D0, 107, 106, 107, 106, SPLITP_DR
        .assert >split_pal = >*, error, "split_pal: more than a page"
.segment "CODE"

; ---------------------------------------------------------------------------
; ppu_drain(budget): run queued commands while the budget lasts (255: all
; of them). Only with the PPU free: from the interrupts, or the game while
; ppu_direct is set. A command: its op (Q_TILE, a copy's length, or a
; fill's with bit 7), a CHR bank for R0 ($FF: none), the address (high,
; low), then the bytes (a fill's: one). Op $80 is one of two that read
; VRAM first (its "bank" says which; the text screens', src/nes/scr.c),
; through a buffer at the stack page's bottom (QBUF):
;   Q_MAP   hi, lo, n, map[4]: n cells' tiles t become (t & 63) | map[t >> 6]
;   Q_MOVE  hi, lo, n, shi, slo: n bytes from shi:slo to hi:lo
_ppu_drain:
        sta     budget
@next:  ldx     _qtail
        cpx     _qhead
        bne     @have
        lda     #0
        sta     _drain_left
        jmp     strips
@have:  lda     _ppuq,x
        beq     @ctile
        bmi     @cfill
        clc                     ; a copy: (15n + 120) / 16 ~ n + 8
        adc     #8
        bcc     @chk
@cfill: and     #$7F            ; a fill: (9n + 130) / 16 ~ n/2 + 9
        beq     @cread
        lsr     a
        adc     #9
        bne     @chk
@ctile: lda     #20             ; a tile: 300 / 16
        bne     @chk
        ; op $80: its kind at +1, a read's n at +4 (the queue wraps)
@cread: txa
        tay
        iny
        lda     _ppuq,y         ; which
        iny
        iny
        iny
        cmp     #Q_MOVE
        lda     _ppuq,y         ; n
        bcc     @cmap
        asl     a               ; a move: (33n + 150) / 16 ~ 2n + 12
        adc     #12
        bne     @chk
@cmap:  sta     tmp             ; a map: (85n + 140) / 16 ~ 5.5n + 10
        asl     a               ; (n is 16 at most: scr.c)
        asl     a
        adc     tmp
        sta     cnt
        lda     tmp
        lsr     a
        adc     cnt
        adc     #10
@chk:   ldy     budget
        cpy     #255
        beq     @go
        cmp     budget
        beq     @take
        bcc     @take
        txa                     ; not this frame
        eor     #$FF
        sec
        adc     _qhead
        sta     _drain_left
        rts
@take:  sta     tmp
        lda     budget
        sec
        sbc     tmp
        sta     budget
@go:    lda     _ppuq,x
        sta     op
        inx
        lda     _ppuq,x         ; the bank, for R0 (op $80's: which)
        inx
        cmp     #$FF
        beq     @addr
        ldy     op
        cpy     #$80
        beq     @addr
        ldy     _mmc3_sel       ; (chr_set's protocol)
        sty     tmp
        ldy     #0
        sty     _mmc3_sel
        sty     $8000
        sta     $8001
        lda     tmp
        sta     _mmc3_sel
        sta     $8000
@addr:  bit     PPUSTATUS
        lda     _ppuq,x
        sta     ahi
        sta     PPUADDR
        inx
        lda     _ppuq,x
        sta     alo
        sta     PPUADDR
        inx
        lda     op
        bne     @nt
        jmp     @tile
@nt:    bmi     @fill
@copy:  tay
@cl:    lda     _ppuq,x
        sta     PPUDATA
        inx
        dey
        bne     @cl
        stx     _qtail
        lda     ahi             ; a palette's: the address off it (with the
        cmp     #$3F            ; display off, the colour it points at is
        bne     @cn             ; what the screen shows)
        sty     PPUADDR
        sty     PPUADDR
@cn:    jmp     @next
@fill:  and     #$7F
        beq     @read
        tay
        lda     _ppuq,x
        inx
@fl:    sta     PPUDATA
        dey
        bne     @fl
        stx     _qtail
        jmp     @next
@read:  dex                     ; (back to the "bank": which)
        dex
        dex
        lda     _ppuq,x
        inx
        inx
        inx
        cmp     #Q_MOVE
        beq     @move
        ; Q_MAP: n cells read, remapped, written back
        lda     _ppuq,x         ; n
        sta     cnt
        inx
        stx     qx              ; (the map)
        lda     PPUDATA         ; (the first read is the old buffer's)
        ldy     #0
@mr:    lda     PPUDATA
        sta     QBUF,y
        iny
        cpy     cnt
        bne     @mr
        ldy     #0
@mm:    lda     QBUF,y          ; t & 63 | map[t >> 6]
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        clc
        adc     qx
        tax
        lda     _ppuq,x
        sta     tmp
        lda     QBUF,y
        and     #$3F
        ora     tmp
        sta     QBUF,y
        iny
        cpy     cnt
        bne     @mm
        bit     PPUSTATUS       ; and back
        lda     ahi
        sta     PPUADDR
        lda     alo
        sta     PPUADDR
        ldy     #0
@mw:    lda     QBUF,y
        sta     PPUDATA
        iny
        cpy     cnt
        bne     @mw
        lda     qx              ; past the map
        clc
        adc     #4
        sta     _qtail
        jmp     @next
@move:  lda     _ppuq,x         ; n
        sta     cnt
        inx
        bit     PPUSTATUS       ; from shi:slo
        lda     _ppuq,x
        sta     PPUADDR
        inx
        lda     _ppuq,x
        sta     PPUADDR
        inx
        stx     _qtail
        lda     PPUDATA
        ldy     #0
@vr:    lda     PPUDATA
        sta     QBUF,y
        iny
        cpy     cnt
        bne     @vr
        bit     PPUSTATUS       ; to hi:lo
        lda     ahi
        sta     PPUADDR
        lda     alo
        sta     PPUADDR
        ldy     #0
@vw:    lda     QBUF,y
        sta     PPUDATA
        iny
        cpy     cnt
        bne     @vw
        jmp     @next
@tile:  .repeat 16
        lda     _ppuq,x
        sta     PPUDATA
        inx
        .endrepeat
        stx     _qtail
        jmp     @next

; ---------------------------------------------------------------------------
; The picture's tiles, with what is left of the budget: a strip's 32, eight
; lines of two planes each. A tile is 135 cycles (budget: 9); then, when the
; last strip of a whole picture is there, the flip.
.macro  strip_tiles buf             ; Y tiles from column X
        .local  lp
lp:
        .repeat 2, plane
        .repeat 8, line
        lda     buf + plane * 256 + line * 32,x
        sta     PPUDATA
        .endrepeat
        .endrepeat
        inx
        dey
        bne     lp
        rts
.endmacro

.segment "CODE2"                ; (R7's bank is never switched)
strip0: strip_tiles _strips
strip1: strip_tiles _strips + 512
strip2: strip_tiles _strips + 1024
strip3: strip_tiles _strips + 1536
strip_lo: .byte <(strip0-1), <(strip1-1), <(strip2-1), <(strip3-1)
strip_go: .byte >(strip0-1), >(strip1-1), >(strip2-1), >(strip3-1)
.segment "CODE"

strips:
@next:  lda     _strip_full
        bne     @some
        lda     _flip_req
        beq     @x
        lda     budget
        cmp     #56
        bcc     @x
        jmp     flip
@x:     rts
@some:  lda     budget          ; how many tiles: (budget - 14) / 9.1
        cmp     #24
        bcc     @x
        sbc     #14
        lsr     a
        lsr     a
        lsr     a
        sta     cnt
        lsr     a
        lsr     a
        lsr     a
        eor     #$FF
        sec
        adc     cnt
        beq     @x
        sta     cnt             ; (n - n / 8)
        lda     #32
        sec
        sbc     strip_col
        cmp     cnt
        bcs     @n
        sta     cnt
@n:     lda     cnt             ; their cost: 9n + 14
        asl     a
        asl     a
        asl     a
        adc     cnt
        adc     #14
        sta     tmp
        lda     budget
        sec
        sbc     tmp
        bcs     @b
        lda     #0
@b:     sta     budget
        ldy     strip_tail
        lda     _strip_bank,y
        sta     tmp
        chr_set #0, tmp
        bit     PPUSTATUS       ; the address: strip_hi, the column's 16 bytes
        lda     strip_col
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        ora     _strip_hi,y
        sta     PPUADDR
        lda     strip_col
        asl     a
        asl     a
        asl     a
        asl     a
        sta     PPUADDR
        ldx     strip_tail
        jsr     @send           ; (X the column, Y the tiles there)
        lda     strip_col
        clc
        adc     cnt
        sta     strip_col
        cmp     #32
        bne     @more
        lda     #0
        sta     strip_col
        ldx     strip_tail
        inx
        txa
        and     #SLOTS-1
        sta     strip_tail
        dec     _strip_full
@more:  jmp     @next
@send:  lda     strip_go,x
        pha
        lda     strip_lo,x
        pha
        ldx     strip_col
        ldy     cnt
        rts

; the next picture is the one that shows: its blocks' palettes (40 bytes of
; the attribute table), its colours, its copy, its sprites (~870 cycles)
flip:   lda     budget
        sec
        sbc     #56
        sta     budget
        bit     PPUSTATUS
        lda     #$23
        sta     PPUADDR
        lda     #$C0
        sta     PPUADDR
        ldx     #0
@at:    lda     _attr_new,x
        sta     PPUDATA
        inx
        cpx     #40
        bne     @at
        ldx     #15
@pl:    lda     _pal_new,x
        sta     _pal_pic,x
        dex
        bpl     @pl
        lda     _pic_base
        ldx     _pic_next
        stx     _pic_base
        sta     _pic_next
        lda     _oam_flip
        sta     _oam_next
        lda     #0
        sta     _flip_req
        rts

; ---------------------------------------------------------------------------
.segment "VECTORS"
        .word   nmi
        .word   start
        .word   irq

.segment "CLAIM"
        .byte   "FUJI"
