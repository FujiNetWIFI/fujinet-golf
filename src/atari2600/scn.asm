; scn.asm -- bank 6: frames in: the SCENE (V) into the planes, a SCRIPT
; segment (S) into its path buffer.
;
; THE SCENE is a header (17 bytes: kept in the planes as sent), a table of
; bands (which two classes a row's inks are, from which row), then eighty
; rows of runs of ink. A row becomes eight bytes of the planes: its two
; colours, and its forty pixels as the playfield's six bytes, whose bits
; are in three different orders. The six are built with no loop over
; pixels: MGE0-MGE5 hold, for each byte, the bits of the pixels from x on,
; and a row is the exclusive-OR of those at each x where the ink changes.
; The eight bytes are staged in a path buffer and one blit (PATHPOKE) puts
; them in the planes: the row changes whole. The pin's pole rides in bit 1
; of a row's left PF0 byte (the TIA ignores it; the kernel stores the byte
; to the pole's missile).
;
; The band table is read back as the rows need it, through three of the
; client's bytes in the planes (BWIN).
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"
        INCLUDE "ktab.inc.equ"

DMYBANK EQU     BKSCN
DUMINT  EQU     9               ; (a step here is a byte taken, or one POKE)
DUMINH  EQU     9
FLUSHT  EQU     10              ; ticks more a row into the planes wants
; rows due (one that filled; the row above again) are written before
; another byte is read, while the timer has the time for one
DPRE    MACRO
        lda     VFLAGS          ; (only a scene coming in has any: while one
        cmp     #VF_OPEN        ;   is whole these cells are the player's)
        bne     DPRE9
        lda     VREP
        beq     DPRE9
        lda     INTIM
        sec
        sbc     #FLUSHT
        bcc     DPRE8
        cmp     DMIN
        bcc     DPRE8
        jsr     FLUSH
        dec     VREP
        jmp     DC1
DPRE8:  jmp     DC9
DPRE9:
        ENDM

        ORG     $1000
        INCLUDE "dcore.inc"

; EMITB -- a payload byte A, its index Y (from 1).
EMITB:  ldx     DTYP
        cpx     #CS_SCENE
        beq     VBYTE
        jmp     SBYTE

; FGOODB -- a frame whose sums matched.
FGOODB: cmp     #CS_SCENE
        bne     FGS
        lda     VFLAGS          ; the scene's last frame, and all eighty rows
        and     #VF_OPEN        ;   are in the planes: it is whole
        beq     FG9
        lda     DX2
        and     #V_LAST
        beq     FG9
        lda     VPART
        cmp     #VP_ROWS
        bne     VLOST
        lda     VROW
        cmp     #PICROWS
        bne     VLOST
        ldx     #VF_WHOLE
        lda     VHDR+SN_KIND
        cmp     #SK_MAP
        bne     FG1
        ldx     #VF_WHOLE|VF_MAP
FG1:    cmp     #SK_PUTT
        bne     FG2
        ldx     #VF_WHOLE|VF_PUTT
FG2:    lda     VHDR+SN_BALLX+1 ; a ball at rest (x 65535: none)
        cmp     #$FF
        beq     FG3
        txa
        ora     #VF_REST
        tax
FG3:    stx     VFLAGS
        lda     #VP_DONE
        sta     VPART
        lda     RFLAGS
        ora     #RF_HUD0|RF_HUD1
        sta     RFLAGS
FG9:    rts
FGS:    jmp     SDONE

; FBADB -- one that did not: a scene's or a script's, everything again.
FBADB:  cmp     #CS_SCENE
        bne     FBS
; VLOST -- a frame of the scene is missing
VLOST:  lda     #VP_BAD
        sta     VPART
        lda     #0
        sta     VREP
        beq     FBR
FBS:    lda     LF2
        ora     #LF2_SBAD
        sta     LF2
FBR:    lda     LFLAGS
        ora     #LF_RESYNC
        sta     LFLAGS
        rts

; ---------------------------------------------------------------------------
; V -- sv, flags, off16, the scene's bytes from there. DX1 the sv, DX2 the
; flags, DX0 the offset's low byte until its high one comes; DOFFL/DOFFH
; count the scene's bytes taken.
VBYTE:  cpy     #5
        bcs     VDATA
        cpy     #1
        bne     VB1
        sta     DX1
        rts
VB1:    cpy     #2
        bne     VB2
        sta     DX2
        rts
VB2:    cpy     #3
        bne     VB3
        sta     DX0
        rts
VB3:    sta     MTMP            ; the offset is whole
        ora     DX0
        bne     VB5
; 0: a new scene. What was in the planes is on its way out: no picture
; until this one is whole, and no script (one is played in a whole scene)
        lda     DX1
        sta     VSV
        lda     #VF_OPEN
        sta     VFLAGS
        lda     #VP_HDR
        sta     VPART
        lda     #0
        sta     DOFFL
        sta     DOFFH
        sta     VREP
        lda     HFLAGS
        and     #(~HF_PLAY)&$FF
        sta     HFLAGS
        lda     LF2
        and     #(~LF2_SEG)&$FF
        sta     LF2
        rts
VB5:    lda     VFLAGS          ; more of it: it must follow what came
        and     #VF_OPEN
        beq     VB9             ; (none begun: a new one will come)
        lda     VPART
        cmp     #VP_BAD
        beq     VB9
        lda     DX1
        cmp     VSV
        bne     VB8
        lda     DX0
        cmp     DOFFL
        bne     VB8
        lda     MTMP
        cmp     DOFFH
        bne     VB8
        rts
VB8:    jmp     VLOST
VB9:    rts

; a byte of the scene: by the part it is in
VDATA:  ldx     VFLAGS
        cpx     #VF_OPEN
        bne     VB9
        ldx     VPART
        cpx     #VP_ROWS
        bne     VD1
        inc     DOFFL
        bne     VD0
        inc     DOFFH
VD0:    jmp     VRUN
VD1:    cpx     #VP_HDR
        bne     VD2
        ldx     DOFFL           ; the header: as sent, into the planes
        pha
        txa
        clc
        adc     #(VHDR-OWNOFF)&$FF
        sta     CBD
        lda     #0
        sta     CBD+1
        pla
        ldx     #0
        ldy     #FB_POKE
        jsr     FBLIT
        inc     DOFFL
        lda     DOFFL
        cmp     #SCENE_HDR
        bne     VB9
        inc     VPART
        rts
VD2:    inc     DOFFL
        bne     VD2A
        inc     DOFFH
VD2A:   cpx     #VP_NB
        bne     VD3
        sta     VBN             ; how many bands: three bytes each
        cmp     #0
        beq     VB8
        asl     a
        adc     VBN
        sta     VLEFT
        lda     #PB_BANDS
        sta     FNRSEL+FH_PATHO
        lda     #FP_RST
        sta     FNRSEL+FH_PATHO
        inc     VPART
        rts
VD3:    cpx     #VP_BAND
        bne     VB9
        ldx     #PB_BANDS
        stx     FNRSEL+FH_PATHO
        sta     FNRSEL+FH_PATHC
        dec     VLEFT
        bne     VB9
; the table is whole: the rows begin. The pin's shape, from the header:
; its top row, and a near pin's doubled player and missile
        inc     VPART
        lda     #0
        sta     VROW
        sta     VXP
        sta     VINK
        lda     #$FF
        sta     VBK
        sta     PINTOP
        lda     #0
        sta     PINW
        lda     VHDR+SN_PINX    ; its colour clock: a little in from its
        asl     a               ;   pixel's left edge
        asl     a
        adc     #1              ; (carry clear: x is under 40)
        sta     PINX
        lda     VHDR+SN_PINH
        beq     VD9
        ldx     VHDR+SN_PINY
        cpx     #PICROWS
        bcs     VD9
        inx                     ; no taller than the rows above its foot
        stx     MTMP
        cmp     MTMP
        bcc     VD4
        lda     MTMP
VD4:    cmp     #FLAGNEAR_TALL
        bcc     VD5
        ldx     #$15
        stx     PINW
VD5:    sta     MTMP2
        lda     MTMP
        sec
        sbc     MTMP2
        sta     PINTOP
VD9:    rts

; ---------------------------------------------------------------------------
; a byte of the rows: ink << 4 | n pixels (n 0: the next byte is the run's
; length less 16); F0 | k: the row above again, k + 1 times.
VRUN:   ldx     VROW
        cpx     #PICROWS
        bcs     VD9             ; (past the picture: nothing)
        ldx     VINK
        bpl     VRN
        jmp     VLONG
VRN:    cmp     #ROW_REPEAT
        bcc     VR0
        and     #$0F            ; the row above, again (the decoder's loop
        adc     #0              ;   writes them: carry set, k + 1)
        clc
        adc     VREP
        sta     VREP
        rts
VR0:    ldx     VXP             ; a row's first run: its bytes begin empty
        bne     VR0A
        stx     VINK
        stx     ROWBUF
        stx     ROWBUF+1
        stx     ROWBUF+2
        stx     ROWBUF+3
        stx     ROWBUF+4
        stx     ROWBUF+5
VR0A:   sta     MTMP
        and     #$0F
        beq     VLNG0
        sta     MTMP2           ; the run's pixels
        lda     MTMP
        lsr     a
        lsr     a
        lsr     a
        lsr     a
; VR1 -- a run of MTMP2 pixels in ink A
VR1:    eor     VINK
        lsr     a
        bcc     VR2             ; the ink it was: nothing to do
        ldx     VXP             ; the ink changes here: every pixel from
        lda     ROWBUF          ;   here on changes
        eor     MGE0,x
        sta     ROWBUF
        lda     ROWBUF+1
        eor     MGE1,x
        sta     ROWBUF+1
        lda     ROWBUF+2
        eor     MGE2,x
        sta     ROWBUF+2
        lda     ROWBUF+3
        eor     MGE3,x
        sta     ROWBUF+3
        lda     ROWBUF+4
        eor     MGE4,x
        sta     ROWBUF+4
        lda     ROWBUF+5
        eor     MGE5,x
        sta     ROWBUF+5
        lda     VINK
        eor     #1
        sta     VINK
VR2:    lda     VXP
        clc
        adc     MTMP2
        sta     VXP
        cmp     #40
        bcc     VR9
        lda     #0              ; the row is full: into the planes, before
        sta     VXP             ;   the next byte is read
        inc     VREP
VR9:    rts
VLNG0:  lda     MTMP            ; a long run: its ink waits for its length
        and     #$10
        asl     a
        asl     a               ; (bit 6)
        ora     #$80
        ora     VINK
        sta     VINK
        rts
VLONG:  clc
        adc     #16
        sta     MTMP2
        lda     VINK
        and     #1
        sta     VINK
        txa                     ; (X: VINK as it was)
        asl     a
        asl     a               ; its bit 6: the run's ink, into the carry
        lda     #0
        rol     a
        jmp     VR1

; ---------------------------------------------------------------------------
; FLUSH -- row VROW's bytes (ROWBUF, and its band's colours) into the
; planes, and VROW on.
FLUSH:  ldx     VROW
        cpx     #PICROWS
        bcc     FL0
        rts
; its band: the next one begins on this row?
FL0:    ldx     VBK
        inx
        cpx     VBN
        bcs     FL2             ; (the last band already)
        cpx     #0
        beq     FL1             ; (none read yet: the first)
        lda     BWIN+2
        cmp     VROW
        beq     FL1
        bcs     FL2
FL1:    stx     VBK             ; band X: its two classes and the next one's
        txa                     ;   first row, from 3X + 1 of the table
        asl     a
        adc     VBK
        adc     #1              ; (carry clear: under 240)
        pha
        lda     #PB_BANDS
        sta     FNRSEL+FH_PATHO
        lda     #(BWIN-OWNOFF)&$FF
        sta     CBD
        lda     #0
        sta     CBD+1
        lda     #3
        sta     CBC
        pla
        ldx     #0
        ldy     #FB_PPOKE
        jsr     FBLIT
        jmp     FL0
FL2:    lda     #PB_STAGE       ; staged after whatever the buffer holds
        sta     FNRSEL+FH_PATHO ;   (the seats' names)
        lda     FNPLNL
        sta     VSTG
        ldx     BWIN
        lda     CLASSC,x
        sta     FNRSEL+FH_PATHC
        sta     MTMP2           ; (row 24's is wanted again below)
        ldx     BWIN+1
        lda     CLASSC,x
        sta     FNRSEL+FH_PATHC
        ldy     #0              ; the pole stands on the rows from the pin's
        ldx     VROW            ;   top to its foot
        cpx     PINTOP
        bcc     FL3
        lda     VHDR+SN_PINY
        cmp     VROW
        bcc     FL3
        ldy     #POLEBIT
FL3:    tya
        ora     ROWBUF
        sta     FNRSEL+FH_PATHC
        lda     ROWBUF+1
        sta     FNRSEL+FH_PATHC
        lda     ROWBUF+2
        sta     FNRSEL+FH_PATHC
        lda     ROWBUF+3
        sta     FNRSEL+FH_PATHC
        lda     ROWBUF+4
        sta     FNRSEL+FH_PATHC
        lda     ROWBUF+5
        sta     FNRSEL+FH_PATHC
; where the row is in the planes: 8 * row + 64, and 64 more from the third
; zone on (the client's own bytes are before it)
        lda     VROW
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     CBD+1
        lda     VROW
        asl     a
        asl     a
        asl     a
        clc
        adc     #64
        bcc     FL4
        inc     CBD+1
FL4:    ldx     VROW
        cpx     #ZONELOW
        bcc     FL5
        clc
        adc     #64
        bcc     FL5
        inc     CBD+1
FL5:    sta     CBD
        lda     #ROWLEN
        sta     CBC
        lda     VSTG
        ldx     #0
        ldy     #FB_PPOKE
        jsr     FBLIT
        lda     #FP_POPCH       ; the staged bytes off again
        ldx     #ROWLEN
FL6:    sta     FNRSEL+FH_PATHO
        dex
        bne     FL6
        lda     VROW            ; zone B's first row: its colour behind is
        cmp     #ZONEMID        ;   kept at the planes' first byte too, where
        bne     FL7             ;   the kernel's zone A reads its "next row"
        lda     #0
        sta     CBD
        sta     CBD+1
        lda     MTMP2
        ldx     #0
        ldy     #FB_POKE
        jsr     FBLIT
FL7:    inc     VROW
        rts

; ---------------------------------------------------------------------------
; S -- a segment's frame: sid, seg, flags, off16, data. Its data goes into
; PB_SCRIPT as it comes (off16 0: a new segment; else it must follow what
; the buffer holds, or the segment is bad until the server sends it again
; from its start: R). A whole segment (S_LAST_FRAME, sums good, nothing
; lost) is the player's (LF2_SEG).
SBYTE:  cpy     #6
        bcs     SB6
        cpy     #1
        bne     SB1
        sta     DX1             ; the shot
        rts
SB1:    cpy     #2
        bne     SB2
        sta     DX2             ; the segment
        rts
SB2:    cpy     #3
        bne     SB3
        sta     DX0             ; the flags
        rts
SB3:    cpy     #4
        bne     SB4
        sta     DOFFL
        rts
SB4:    sta     DOFFH           ; off16 complete
        ldx     #PB_SCRIPT
        stx     FNRSEL+FH_PATHO
        ldx     #0
        stx     DQLEN           ; (1: its data is taken)
        ora     DOFFL
        bne     SB5
        lda     #FP_RST         ; 0: a new segment
        sta     FNRSEL+FH_PATHO
        lda     DX1
        sta     DSID
        lda     DX2
        sta     DSEG
        lda     LF2
        and     #(~(LF2_SBAD|LF2_SEG))&$FF
        sta     LF2
        lda     HFLAGS          ; (one playing is cut: it comes again whole)
        and     #(~HF_PLAY)&$FF
        sta     HFLAGS
        inc     DQLEN
        rts
SB5:    lda     LF2             ; it must follow
        and     #LF2_SBAD
        bne     SB9
        lda     DX1
        cmp     DSID
        bne     SBBAD
        lda     DX2
        cmp     DSEG
        bne     SBBAD
        lda     DOFFL
        cmp     FNPLNL
        bne     SBBAD
        lda     FNPLNH
        cmp     DOFFH
        bne     SBBAD
        inc     DQLEN
        rts
SBBAD:  jmp     FBS
SB9:    rts
SB6:    ldx     DQLEN           ; data
        beq     SB9
        ldx     #PB_SCRIPT
        stx     FNRSEL+FH_PATHO
        sta     FNRSEL+FH_PATHC
        rts
SDONE:  lda     DX0
        and     #S_LAST_FRAME
        beq     SB9
        lda     DQLEN
        beq     SB9
        lda     LF2
        and     #LF2_SBAD
        bne     SB9
        lda     LF2             ; whole: the player's
        and     #(~LF2_LAST)&$FF
        ora     #LF2_SEG
        sta     LF2
        lda     DX0
        and     #S_LAST_SEG
        beq     SB9
        lda     LF2
        ora     #LF2_LAST
        sta     LF2
        rts

        INCLUDE "blit.inc"

DSTART:
        INCLUDE "stab.inc"
        END
