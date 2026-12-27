;
; lowlevel.s -- the Apple II's hardware under the game: the clock, the
; display's switches, the paddles, the speaker. (FujiBarrage's, from
; FujiBlast's and M.U.L.E.'s.)
;
; The clock: the game counts 60ths of a second (frame_count; vbi_count is
; the display's frames, the script's clock). Nothing interrupts the
; program, so frame_tick is called often (every loop that draws calls it)
; and counts what passed:
;   3  a Mockingboard: its first 6522's timer 1 counts down every cycle,
;      unasked, so the cycles since the last call are known exactly (17030
;      a jiffy) if calls come less than 65536 cycles apart;
;   0  a //e: the vertical blank's flag ($C019), polled: a jiffy is lost
;      when no call falls in a blank;
;   1  a IIgs: the same flag, the other way up;
;   2  a //c: the flag latches (read through IOUDIS), so none is lost;
;   4  none of them (a II or II+ with no Mockingboard): plat.c counts its
;      own passes, and times the swing gauge by the cycles its loop takes.
; Where the blank comes 50 times a second (clk_pal) every fifth one counts
; two jiffies, and vbi_count stays the display's.
;
        .export         _clk_init, _frame_tick, _mb_detect, _vbl_pal
        .export         _gr_on, _text_on, _joy_read, _spk_tone, _jiffy, _spin
        .export         _frame_count, _vbi_count, _clk_pal
        .exportzp       _joy_x, _joy_y, _btn_latch, _btn_use, _mb_slot, _clk_mode
        .import         popa, _snd_tick
        .importzp       tmp1, tmp2

RDVBLBAR  := $C019
PTRIG     := $C070
PADDL0    := $C064
PADDL1    := $C065
BUTN0     := $C061
BUTN1     := $C062
SPKR      := $C030
ENVBL     := $C05B
IOUDISON  := $C07E
IOUDISOFF := $C07F
JIFFY     = 17030               ; cycles

        .zeropage
_joy_x:     .res 1
_joy_y:     .res 1
_btn_latch: .res 1      ; a button went down since input.c last looked ($80)
_btn_use:   .res 2      ; $80 for each of the two buttons that is one, else 0
_mb_slot:   .res 1      ; the Mockingboard's page ($C1-$C7), 0 none
_clk_mode:  .res 1
mbp:        .res 2

        .data                   ; (not BSS: the constructor runs first)
_frame_count: .word 0
_vbi_count:   .byte 0
_clk_pal:     .byte 0           ; the blank is 50 a second
pal_n:        .byte 0
last:         .byte 0           ; the VBL flag as last seen
t1last:       .word 0           ; timer 1 as last read
acc:          .word 0           ; cycles counted towards the next jiffy
dtmp:         .byte 0

        .segment "LOWCODE"

; void __fastcall__ clk_init(uint8_t mode): the clock's source (3: the
; Mockingboard in mb_slot). The //c's VBL flag is enabled with the CPU's
; IRQs masked (the game takes none) and IOUDIS left on (the flag is read
; through it).
.proc   _clk_init
        sta     _clk_mode
        sei
        cmp     #2
        bne     :+
        sta     IOUDISOFF
        bit     ENVBL
        sta     IOUDISON
        bit     PTRIG
:       cmp     #3
        bne     :+
        lda     _mb_slot        ; timer 1's counter at $Cn04 (low), $Cn05 (high)
        sta     t1h+2
        sta     t1l+2
        sta     t1h2+2
        sta     t1l2+2
        jsr     t1read
        sta     t1last
        stx     t1last+1
:       rts
.endproc

; A, X = timer 1's count (low, high), read so a carry between the bytes
; can't tear it
t1read:
t1h:    ldx     $C405
t1l:    lda     $C404
t1h2:   cpx     $C405
        beq     :+
t1l2:   lda     $C404           ; (the high byte moved: the low again, with it)
        dex
:       rts

; void frame_tick(void): the jiffies since the last call counted
_frame_tick:
        lda     _clk_mode
        beq     iie
        cmp     #3
        bne     :+
        jmp     mb
:       cmp     #2
        beq     iic
        cmp     #4
        beq     buttons         ; no clock: plat.c's
        lda     RDVBLBAR        ; the IIgs
        eor     #$80
        and     #$80            ; $00 in the blank
        cmp     last
        beq     buttons
        sta     last
        tax
        bne     buttons
        beq     blank
iie:    lda     RDVBLBAR        ; the //e, the usual case: no edge, out at once
        and     #$80
        cmp     last
        beq     buttons
        sta     last
        tax
        bne     buttons         ; drawing began
        beq     blank
iic:    bit     RDVBLBAR
        bpl     buttons
        bit     PTRIG
blank:  inc     _vbi_count      ; a frame of the display: a jiffy, or (50 a
        jsr     tick            ; second) every fifth one two
        lda     _clk_pal
        beq     buttons
        inc     pal_n
        lda     pal_n
        cmp     #5
        bcc     buttons
        lda     #0
        sta     pal_n
        jsr     tick
buttons:
        lda     BUTN0           ; (a button that is no button is masked: input.c)
        and     _btn_use
        sta     dtmp
        lda     BUTN1
        and     _btn_use+1
        ora     dtmp
        ora     _btn_latch
        sta     _btn_latch
        rts
mb:     jsr     t1read          ; the cycles since: last - now (it counts down)
        sta     mbp
        stx     mbp+1
        sec
        lda     t1last
        sbc     mbp
        tay
        lda     t1last+1
        sbc     mbp+1
        tax
        lda     mbp
        sta     t1last
        lda     mbp+1
        sta     t1last+1
        tya                     ; acc += them (17 bits: a carry is a jiffy's worth)
        clc
        adc     acc
        sta     acc
        txa
        adc     acc+1
        sta     acc+1
        bcc     @j
        lda     acc             ; (past 65535: 65536 - 17030 left over, and the
        clc                     ;  jiffy it held)
        adc     #<(65536-JIFFY)
        sta     acc
        lda     acc+1
        adc     #>(65536-JIFFY)
        sta     acc+1
        jsr     _jiffy
@j:     lda     acc+1           ; each 17030 a jiffy
        cmp     #>JIFFY
        bcc     buttons
        bne     @s
        lda     acc
        cmp     #<JIFFY
        bcc     buttons
@s:     lda     acc
        sec
        sbc     #<JIFFY
        sta     acc
        lda     acc+1
        sbc     #>JIFFY
        sta     acc+1
        jsr     _jiffy
        jmp     @j

; void jiffy(void): a sixtieth and a frame of the display (the clocks that
; are not the blank's: one is the other)
_jiffy: inc     _vbi_count
tick:   inc     _frame_count
        bne     :+
        inc     _frame_count+1
:       jmp     _snd_tick       ; (snd.s: the sound's sixtieth)

; uint8_t vbl_pal(void): 1 when the blank comes 50 times a second (a //e
; or a IIgs: clk_mode 0 or 1). A frame's picture is 192 lines either way,
; its blank 70 of 262 at 60 a second and 120 of 312 at 50: twice the blank
; is more than the picture only at 50, however fast the processor runs (a
; IIgs's is 2.8 times a //e's, and //e's have accelerators).
.proc   _vbl_pal
        lda     #0
        ldx     _clk_mode
        beq     :+
        lda     #$80            ; (the IIgs's flag is the other way up)
:       sta     dtmp
w1:     jsr     drawing         ; the picture, then a blank's start
        beq     w1
w2:     jsr     drawing
        bne     w2
        jsr     zero
p1:     jsr     one             ; through the blank
        jsr     drawing
        beq     p1
        lda     tmp1            ; twice it
        asl
        sta     t1last
        lda     tmp2
        rol
        sta     t1last+1
        jsr     zero
p2:     jsr     one             ; through the picture
        jsr     drawing
        bne     p2
        ldx     #0
        lda     tmp1
        cmp     t1last
        lda     tmp2
        sbc     t1last+1
        lda     #0
        bcs     :+
        lda     #1
:       rts
zero:   lda     #0
        sta     tmp1
        sta     tmp2
        rts
one:    inc     tmp1
        bne     :+
        inc     tmp2
:       rts
; A: $80 while the picture is drawn, 0 in the blank
drawing:
        lda     RDVBLBAR
        eor     dtmp
        and     #$80
        rts
.endproc

; uint8_t mb_detect(void): the Mockingboard's slot page ($C1-$C7) or 0. A
; 6522's data direction register reads back what is written to it (an
; empty slot reads the floating bus, a card's ROM itself), and its timer 1
; counts down every cycle: two reads 109 cycles apart differ by about that
; (emulators' timers move in steps). It is left running: the clock's.
.proc   _mb_detect
        lda     #$C7
@slot:  sta     mbp+1
        lda     #0
        sta     mbp
        ldy     #3              ; DDRA
        lda     #$55
        sta     (mbp),y
        cmp     (mbp),y
        bne     @no
        lda     #$AA
        sta     (mbp),y
        cmp     (mbp),y
        bne     @no
        lda     #0
        sta     (mbp),y         ; port A's pins inputs again
        ldy     #4              ; start timer 1 (emulators' 6522s don't count
        lda     #$FF            ; until it is; a real one always does)
        sta     (mbp),y
        iny
        sta     (mbp),y
        dey
        lda     (mbp),y         ; (5 cycles: read on the last)
        sta     dtmp            ; 4
        ldx     #20             ; 2
:       dex                     ; 20 x 5 - 1 = 99
        bne     :-
        lda     (mbp),y         ; 5: about 109 cycles after
        eor     #$FF            ; dtmp - A, the cycles it counted
        sec
        adc     dtmp
        sec
        sbc     #100            ; 100..120: a 6522 counting
        cmp     #21
        bcs     @no
        lda     mbp+1
        sta     _mb_slot
        ldx     #0
        rts
@no:    lda     mbp+1
        sec
        sbc     #1
        cmp     #$C0
        bne     @slot
        lda     #0
        sta     _mb_slot
        tax
        rts
.endproc

; void gr_on(void): the picture. Hi-res: page 1 over mixed mode's four
; text rows; 80STORE off, 40 columns, AN3 on (not double hi-res). Double
; hi-res: the whole screen, 80 columns and AN3 off; 80STORE on, so PAGE2
; picks the auxiliary memory's half of the page for vw.s (and is left on
; the main one).
.proc   _gr_on
.ifdef DHGR
        sta     $C001           ; 80STORE on
        sta     $C00D           ; 80 columns
        sta     $C05E           ; AN3 off: double hi-res
        sta     $C057           ; hi-res
        sta     $C054           ; the main half
        sta     $C052           ; the whole screen
        sta     $C050           ; graphics
.else
        sta     $C000           ; 80STORE off
        sta     $C00C           ; 40 columns
        sta     $C05F           ; AN3 on
        sta     $C057           ; hi-res
        sta     $C054           ; page 1
        sta     $C053           ; mixed
        sta     $C050           ; graphics
.endif
        rts
.endproc

; void text_on(void): the 40x24 text page 1. (Double hi-res: hi-res stays
; switched on under the text, or PAGE2 would not pick the picture's halves.)
.proc   _text_on
.ifdef DHGR
        sta     $C001
        sta     $C057
.else
        sta     $C000
.endif
        sta     $C00C           ; 40 columns
        sta     $C054
        sta     $C051           ; text
        rts
.endproc

; void joy_read(void): both paddle timers in one loop, into joy_x and joy_y
; (timers still running are waited out first)
.proc   _joy_read
        ldy     #0
:       lda     PADDL0
        ora     PADDL1
        bpl     :+
        dey
        bne     :-
:       lda     #0
        sta     _joy_x
        sta     _joy_y
        tax
        lda     PTRIG
loop:   lda     PADDL0
        bpl     :+
        inc     _joy_x
:       lda     PADDL1
        bpl     :+
        inc     _joy_y
:       inx
        beq     done
        lda     PADDL0
        ora     PADDL1
        bmi     loop
done:   rts
.endproc

; void __fastcall__ spk_tone(uint8_t delay, uint8_t n): n clicks of the
; speaker, delay x 14 cycles apart (a square wave of 1020000 / (28 * delay)
; Hz)
.proc   _spk_tone
        sta     tmp1
        jsr     popa
        sta     tmp2
        lda     tmp1
        beq     done
loop:   bit     SPKR
        ldx     tmp2
:       pha
        pla
        nop
        dex
        bne     :-
        dec     tmp1
        bne     loop
done:   rts
.endproc

; void __fastcall__ spin(uint8_t n): n times 256 cycles go by (a machine
; with no clock paces its passes with it: plat.c)
.proc   _spin
        tax
        beq     done
outer:  ldy     #50             ; 50 x 5 - 1, and 7 around it
:       dey
        bne     :-
        dex
        bne     outer
done:   rts
.endproc

; plat.c's plat_boot runs as a constructor: before main, in the ONCE
; segment (BSS takes the room after). First both stacks' free room is
; filled with $A5 (the 6502's below what is in use, the C stack's page but
; its top 32 bytes): a rig counts what is left of them (the deepest use).
        .import         _plat_boot
        .segment "ONCE"
boot:   tsx
        txa
        sec
        sbc     #16
        tax
        lda     #$A5
:       sta     $0100,x
        dex
        bne     :-
        sta     $0100
        ldx     #0
:       sta     $BE00,x
        inx
        cpx     #$E0
        bne     :-
        jmp     _plat_boot
        .constructor    boot
