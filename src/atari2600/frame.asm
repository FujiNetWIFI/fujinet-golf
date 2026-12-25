; frame.asm -- bank 2: the picture's frame. Its vblank: the sound, the
; hole's logic in its own bank, the shot's script, the kernel's pointers
; (here: PTRS) and what the decoder has time for; then the things set down,
; and the kernel bank.
; The kernel bank comes back here for the overscan: the input and the
; menus' bank, the rows of words, the link.
;
; While no scene is whole in the planes the picture is blank and its time
; is the hops' (a frame's chain is then one: the overscan's and the
; vblank's work together): a scene that takes most of a second to decode
; beside a picture takes a sixth of one. The two rows of words stay. A
; write too long for an overscan gets such a frame too (ENLINK).
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "ktab.inc.equ"

; The seam sets the players down with RESP0 and RESP1 three cycles apart and
; a late HMOVE, which moves an object (HM ^ $80) >> 4 clocks left.
SEAMH0  EQU     $90             ; one left: the golfer's left half on GOLFX
SEAMH1  EQU     $A0             ; two left: his right half eight on

        ORG     $1000
FENTRY: lda     MENT
        cmp     #ENWORK
        bne     FE0
        jsr     SOUND           ; the sound's hop: then the hole's rows of
        ldx     #BKNET          ;   words, and the link
        lda     MSCR
        cmp     #SN_HOLE
        bne     FES
        ldx     #BKWORDS
FES:    txa
        jmp     MGOTO
FE0:    cmp     #ENPTRS
        bne     FE00
        jsr     PTRS            ; the kernel's pointers: then the decoder
        lda     #ENVB
        sta     MENT
        lda     #BKDEC
        jmp     MGOTO
FE00:   cmp     #ENOVER
        beq     OVER
        cmp     #ENVB
        bne     FE1
        jmp     VBACK
FE1:    cmp     #ENLINK
        bne     FRAME
        lda     HFLAGS          ; the link asks for a blank picture's time
        ora     #HF_LOAD
        sta     HFLAGS
        jmp     FRAME

; ---------------------------------------------------------------- the overscan
; From the kernel bank, its timer running. After a blank picture the hops
; have had their turn.
OVER:   lda     HFLAGS
        and     #HF_LOAD
        beq     OV1
        eor     HFLAGS
        sta     HFLAGS
        lda     MSCR            ; a screen of words was asked for meanwhile:
        and     #$10            ;   it begins with the next frame
        bne     FRAME
        lda     #ENENTER
        sta     MENT
        lda     #BKSCR
        jmp     MGOTO
OV1:    lda     #(BKFRAME<<4)|ENFRAME
        sta     MRET
        lda     #ENWORK
        sta     MENT
        lda     #BKPLAY
        jmp     MGOTO

; ---------------------------------------------------------------- a frame
FRAME:  bit     TIMINT          ; (nothing between the timer's end and the
        bpl     FRAME           ;   WSYNC: a frame of words ends here too, and
        sta     WSYNC           ;   its timer ends late in its line)
        lda     #2
        sta     VSYNC
        sta     WSYNC
        sta     WSYNC
        sta     WSYNC
        lda     #0
        sta     VSYNC
        inc     MFRAME
        lda     #(BKFRAME<<4)|ENVB
        sta     MRET
        bit     VFLAGS          ; no scene whole: a blank picture
        bpl     FLOAD
        lda     HFLAGS
        and     #HF_LOAD
        bne     FLOAD2
        lda     #VBTIM
        sta     TIM64T
        jsr     SOUND           ; (a picture's overscan is its rows of words')
        lda     #ENVB
        sta     MENT
        lda     #BKHOLE
        jmp     MGOTO
FLOAD:  lda     HFLAGS
        ora     #HF_LOAD
        sta     HFLAGS
FLOAD2: lda     #PICTIM         ; the picture's time first, the hops in it
        sta     TIM64T
        lda     #ENWORK
        sta     MENT
        lda     #BKPLAY
        jmp     MGOTO

; ---------------------------------------------------------------- the hops are back
VBACK:  lda     HFLAGS
        and     #HF_LOAD
        beq     SETUP
VB1:    bit     TIMINT          ; a blank picture: its time out, the vblank's
        bpl     VB1             ;   after it, then the words
        sta     WSYNC
        lda     #VBTIM
        sta     TIM64T
        lda     #ENWORDS
        sta     MENT
        lda     #BKKERN
        jmp     MGOTO

; POSAT -- one line: object X (0 P0, 1 P1, 2 M0, 3 M1) to colour clock A.
; The classic divide by 15; the HMOVE that finishes it is the caller's.
POSAT:  sec
        sbc     POSOFF,x
        bcs     PA1
        adc     #160
PA1:    sta     WSYNC
        sec
POS1:   sbc     #15
        bcs     POS1
        eor     #7
        asl     a
        asl     a
        asl     a
        asl     a
        sta     HMP0,x
        sta     RESP0,x
        rts
        IF      (POS1>>8) <> ((POS1+3)>>8)
        ERROR   "POSAT's loop crosses a page: a cycle more an iteration"
        ENDIF
POSOFF: DB      3,3,2,2

; ---------------------------------------------------------------- the set-up
; the TIA as the picture's kernel wants it
SETUP:  lda     #0
        sta     CTRLPF
        sta     VDELP0
        sta     VDELP1
        sta     REFP0
        sta     REFP1
        sta     GRP0
        sta     GRP1
        sta     ENAM0
        sta     ENAM1
        sta     ENABL
        sta     PF0
        sta     PF1
        sta     PF2
        sta     COLUBK
        sta     COLUPF
        lda     DOTW            ; player 0 single, the dot as wide as it is
        and     #$30
        ldx     KMODE
        beq     VN1
        lda     #$35            ; the gauge: player 0 doubled, its mark eight wide
VN1:    sta     NUSIZ0
        lda     PINW
        sta     NUSIZ1
        lda     DOTC
        sta     COLUP0
        lda     #C_FLAG
        sta     COLUP1

; the things' places: the flag and the pole on the pin, the dot. (A doubled
; player is drawn a colour clock to the right of where a single one is.)
        lda     PINX
        ldx     PINW
        beq     VP0
        sec
        sbc     #1
VP0:    ldx     #1
        jsr     POSAT
        lda     PINX
        ldx     #3
        jsr     POSAT
        lda     DOTX
        ldx     KMODE
        beq     VP1
        lda     #MARKX
VP1:    ldx     #2
        jsr     POSAT
        lda     #GLEFT-1        ; (the gauge is doubled)
        ldx     #0
        jsr     POSAT
        sta     WSYNC
        sta     HMOVE
        sta     WSYNC           ; (the motions must stand while it runs)
        lda     #SEAMH0         ; what the seam's late HMOVE will find
        sta     HMP0
        lda     #SEAMH1
        sta     HMP1
        lda     #$80
        sta     HMM0
        sta     HMM1
        sta     HMBL

        lda     #ENFRAME
        sta     MENT
        lda     #BKKERN
        ldx     KMODE
        beq     VK1
        lda     #BKSWING
VK1:    jmp     MGOTO

; ---------------------------------------------------------------- the pointers
; PTRS -- the kernel's pointers, from where the things are: a hop of the
; vblank's after the hole's logic and the shot's script, before the decoder
; (which keeps the set-up's time on the timer: the less the set-up has to
; do, the more the decoder may).
PTRS:
; the kernel's pointers. A strip: its start, plus its zeros, less the top row
        ldx     #(FLAGT)&255    ; no pin: a strip's zeros
        ldy     #(FLAGT)>>8
        lda     PINTOP
        cmp     #$FF
        beq     VF2
        lda     PINW            ; a near pin's flag is the taller strip
        beq     VF1
        ldy     #(FLAGN)>>8
        lda     #(FLAGN+PICROWS)&255
        bne     VF0
VF1:    lda     #(FLAGT+PICROWS)&255
VF0:    sec
        sbc     PINTOP
        tax
VF2:    stx     FLAGP
        sty     FLAGP+1
        lda     KMODE
        bne     VS0
; the dot: the aim mark, three rows standing on its row, or the ball, one
        lda     DOTW
        lsr     a
        bcs     VD2
        ldx     #(DOT3)&255
        ldy     #(DOT3)>>8
        lda     DOTY
        cmp     #$FF
        beq     VD1
        lda     #(DOT3+PICROWS+AIMROWS-1)&255
        bne     VD3
VD2:    ldx     #(DOT1)&255
        ldy     #(DOT1)>>8
        lda     DOTY
        cmp     #$FF
        beq     VD1
        lda     #(DOT1+PICROWS)&255
VD3:    sec
        sbc     DOTY
        tax
VD1:    stx     DOTP
        sty     DOTP+1
        jmp     VS9
; the gauge: its fill from the level's row down; its mark's row, if it falls
VS0:    ldx     GLEVEL
        lda     #(FILLT+ZONELOW)&255
        sec
        sbc     GROWUP,x
        sta     FILLP
        lda     #(FILLT)>>8
        sta     FILLP+1
        ldx     #(DOT1)&255     ; no mark: the strip's zeros
        lda     GMARKH
        cmp     #$80
        beq     VS2
        tay
        bmi     VS1
        lda     GROWUP,y        ; above the line
        bpl     VS3
VS1:    eor     #$FF            ; under it: GROWDN's first is a height of -1
        tay
        lda     GROWDN,y
VS3:    sta     MTMP
        lda     #(DOT1+PICROWS)&255
        sec
        sbc     MTMP
        tax
VS2:    stx     DOTP
        lda     #(DOT1)>>8
        sta     DOTP+1
VS9:
; the golfer: his pose's halves, his seat's colour. No golfer ($FF): the
; ball at rest alone, white; $FE: not that either.
        ldx     POSE
        cpx     #GOLFPOSES
        bcc     VG1
        lda     #C_WHITE
        sta     LOWC
        ldx     #GOLFPOSES
        lda     POSE
        cmp     #$FE
        bne     VG3
        lda     GRLO,x
        ldy     GRHI,x
        bne     VG4
VG1:    ldy     SEATI
        lda     SEATC,y
        sta     LOWC
VG3:    lda     GBLO,x
        ldy     GBHI,x
VG4:    sta     GOLFP1
        sty     GOLFP1+1
        lda     GLLO,x
        sta     GOLFP0
        lda     GLHI,x
        sta     GOLFP0+1
        rts

        INCLUDE "sound.inc"

DSTART:
        INCLUDE "ftab.inc"
        END
