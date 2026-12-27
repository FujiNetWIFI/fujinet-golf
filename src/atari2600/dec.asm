; dec.asm -- bank 5: frames in: the STATE (Q, C), the rooms (T), the
; courses (L), an error (E); the catalog's (K) are passed over: it is in
; the ROM. The scene's and the script's frames are the scene bank's
; (dcore.inc hands them over).
;
; The STATE is not kept: each byte goes where it is needed (SDEST). Its
; first 43 bytes (the hole, the shot, the settings, the course's number)
; are kept in the planes, a POKE each when one changes; the seats' flags
; and our ball's place on the map too; the names in a path buffer. The
; rest is written into the screen showing, a cell at a time, as it comes:
; a screen that needs what went by before asks for the STATE again
; (RESYNC_STATE) when it is put up.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"
        INCLUDE "scrpos.inc"

DMYBANK EQU     BKDEC
DUMINT  EQU     12              ; (a step writes up to four cells)
DUMINH  EQU     10              ; (a step writes a byte of the planes)
DCATSKIP EQU    1
DPRE    MACRO
        ENDM

        ORG     $1000
        INCLUDE "dcore.inc"

; EMITB -- a payload byte A, its index Y (from 1).
EMITB:  ldx     DTYP
        cpx     #CS_PATCH
        bne     EB1
        jmp     QBYTE
EB1:    cpx     #CS_ROOM
        bne     EB2
        jmp     TBYTE
EB2:    cpx     #CS_COURSE
        bne     EB3
        jmp     LBYTE
EB3:    cpx     #CS_TEXT
        bne     EB4
        jmp     WBYTE
EB4:    cpx     #CS_ERROR
        bne     EB9
        ldy     #(EERR-OWNOFF)&$FF
        jsr     POKEA
        lda     RFLAGS
        ora     #RF_ERROR
        sta     RFLAGS
EB9:    rts

; FGOODB -- a frame whose sums matched: what it means as a whole.
FGOODB: cmp     #CS_COMMIT
        bne     FG2
        lda     HEAD+O_PHASE    ; the phase it brought, the seat we have
        cmp     PHASE
        beq     FG1
        sta     PHASE
        lda     RFLAGS
        ora     #RF_PHASE
        sta     RFLAGS
FG1:    lda     HEAD+O_SEAT
        sta     MYSEAT
        lda     LFLAGS          ; a whole state: the screens may draw
        ora     #LF_GOT
        sta     LFLAGS
        lda     RFLAGS
        ora     #RF_STATE
        sta     RFLAGS
        rts
FG2:    cmp     #CS_TEXT
        bne     FG3
        jmp     WDONE
FG3:    cmp     #CS_COURSE
        bne     FG9
        jmp     LDONE
FG9:    rts

; ---------------------------------------------------------------------------
; W -- a row of the server's words: the row, its letters. Row 0, the
; commentary, fills its own path buffer, which the cartridge writes a row of
; text from; row 1, who is watching, the start of the stage's, padded to
; TEXTW, so the names it held are gone: the STATE is asked for again.
WBYTE:  cpy     #1
        bne     WB1
        and     #1
        sta     DX1
        jsr     WSEL
        lda     #FP_RST
        sta     FNRSEL+FH_PATHO
        lda     DX1
        beq     WB9
        lda     #' '            ; (column 0, as the rows around it)
        sta     FNRSEL+FH_PATHC
        rts
WB1:    cpy     #TEXTW+2
        bcs     WB9
        pha
        jsr     WSEL
        pla
        sta     FNRSEL+FH_PATHC
WB9:    rts
WSEL:   ldx     #PB_TALK
        lda     DX1
        beq     WS1
        ldx     #PB_STAGE
WS1:    stx     FNRSEL+FH_PATHO
        rts
WDONE:  lda     DX1
        bne     WD1
        lda     DHN             ; (the type, the row, then letters)
        cmp     #3
        lda     #0
        rol     a
        ora     #$80
        ldy     #(TALKF-OWNOFF)&$FF
        jmp     POKEW
WD1:    jsr     WSEL
        lda     #TEXTW+1
        sec
        sbc     DHN
        beq     WD3
        bcc     WD3
        tax
        lda     #' '
WD2:    sta     FNRSEL+FH_PATHC
        dex
        bne     WD2
WD3:    lda     #'/'            ; (the names' FP_POP stops here)
        sta     FNRSEL+FH_PATHC
    lda     LF2
        ora     #LF2_STATE
        sta     LF2
        lda     #1
        ldy     #(WATF-OWNOFF)&$FF
; POKEW -- the client's byte at offset Y of the third page = A
POKEW:  sty     CBD
        ldy     #OWNHI
        sty     CBD+1
        jmp     POKE

; FBADB -- one that did not: in a room, everything again.
FBADB:  lda     LFLAGS
        and     #LF_GOT
        beq     FB9
        lda     LFLAGS
        ora     #LF_RESYNC
        sta     LFLAGS
FB9:    rts

; ---------------------------------------------------------------------------
; Q -- runs of off16, len, bytes. DOFFL/DOFFH the offset, DQLEN the run's
; bytes left; DX0 the run header's phase.
QBYTE:  ldx     DQLEN
        bne     QDATA
        ldx     DX0
        bne     QB1
        sta     DOFFL
        inc     DX0
        rts
QB1:    dex
        bne     QB2
        sta     DOFFH
        inc     DX0
        rts
QB2:    sta     DQLEN
        lda     #0
        sta     DX0
        rts
QDATA:  jsr     SDEST
        dec     DQLEN
        inc     DOFFL
        bne     QD1
        inc     DOFFH
QD1:    rts

; SDEST -- state byte A at offset DOFFH:DOFFL: where it goes.
SDEST:  ldx     DOFFH
        beq     SD0
        ldx     DOFFL           ; 256 on: the card (its bytes from 219)
        pha
        txa
        clc
        adc     #256-O_CARD
        jmp     SDCARD
SD0:    ldx     DOFFL
        cpx     #HEADLEN
        bcs     SD1
; the head: kept. A changed byte is written, and says what to draw again
        cmp     HEAD,x
        beq     SD9
        pha
        lda     HDFL,x
        ora     RFLAGS
        sta     RFLAGS
        txa
        clc
        adc     #(HEAD-OWNOFF)&$FF
        sta     CBD
        lda     #(HEAD-OWNOFF)>>8
        sta     CBD+1
        pla
        jmp     POKE
SD9:    rts
SD1:    cpx     #O_SEATS
        bcs     SD2
        jmp     SDCRS
SD2:    cpx     #O_CARD_PAR
        bcs     SD3
        jmp     SDSEAT
SD3:    pha
        txa
        sec
        sbc     #O_CARD
        bcs     SDCARD
        adc     #O_CARD-O_CARD_PAR ; a hole's par: hole A
        tax
        pla
        ldy     MSCR
        cpy     #SN_CARD
        bne     SD9
        ldy     #CARDPR
        jmp     HOLEN
; a seat's strokes on a hole: (the byte on the stack) entry A of the card,
; eighteen a seat
SDCARD: ldx     #0
SDC1:   cmp     #MAX_HOLES
        bcc     SDC2
        sbc     #MAX_HOLES
        inx
        bne     SDC1
SDC2:   tay                     ; the hole
        pla
        sta     MTMP2           ; the strokes
        lda     MSCR
        cmp     #SN_CARD
        bne     SD9
        lda     SFLAGS,x        ; (an empty seat's row stays empty)
        and     #SF_USED
        beq     SD9
        txa
        clc
        adc     #CARDR0
        sta     MTMP            ; the row
        tya
        tax
        lda     MTMP2
        ldy     MTMP
; HOLEN -- number A (0: a dot) on row Y for hole X, if the page showing has it
HOLEN:  sta     MTMP2
        cpx     HEAD+O_ROUND_OF ; (a hole the round does not have: nothing)
        bcs     HN9
        txa
        ldx     CPAGE
        beq     HN1
        sec
        sbc     #CARDPER
        bcc     HN9
HN1:    cmp     #CARDPER
        bcs     HN9
        asl     a
        adc     #CARDSC         ; (carry clear) its column
        sta     MTMP
        tya
        tax
        lda     MTMP2
        ldy     MTMP
        cmp     #0
        bne     HN2
        lda     #' '
        jsr     SCELL
        lda     #'.'
        jmp     SCELLN
HN2:    cmp     #10
        bcc     NUM2
        cmp     #20
        bcs     NUM2
        sbc     #9              ; (carry clear: ten less) 10 to 19: the thin 1,
        ora     #'0'            ;   so the numbers stand apart
        sta     MTMP2
        lda     #TEEN1
        jsr     SCELL
        lda     MTMP2
        jmp     SCELLN
HN9:    rts
; NUM2 -- A (under 100) at row X, column Y: two cells, no leading zero
NUM2:   stx     KT0
        ldx     #' '
NM1:    cmp     #10
        bcc     NM2
        sbc     #10
        cpx     #' '
        bne     NM1A
        ldx     #'0'
NM1A:   inx
        bne     NM1
NM2:    ora     #'0'
        sta     MTMP2
        txa
        ldx     KT0
        jsr     SCELL
        lda     MTMP2
        jmp     SCELLN

; SDCRS -- offsets 43-72: the course's name, its author, its par and holes;
; the catalog's length and sums.
SDCRS:  cpx     #O_CAT_LEN
        bcs     SDCAT
        ldy     MSCR
        cpx     #O_CAUTHOR
        bcs     SDA1
        pha                     ; a letter of the course's name: where the
        txa                     ;   screen showing has it
        sec
        sbc     #O_CNAME
        cpy     #SN_WAIT
        bne     SDN1
        ldx     #CRSR
        adc     #CRSC-1         ; (carry set)
        bne     SDNP
SDN1:   cpy     #SN_SET
        bne     SDN2
        ldx     #SETR0
        adc     #SETCRSC-1
        bne     SDNP
SDN2:   cpy     #SN_CARD
        bne     SDPOP
        ldx     #0
        adc     #CARDCRC-1
SDNP:   tay
        pla
; LETTER -- letter A (0: a space) at row X, column Y
LETTER: cmp     #0
        bne     LT1
        lda     #' '
LT1:    jmp     SCELL
SDPOP:  pla
SDX9:   rts
SDA1:   cpy     #SN_WAIT        ; the rest is the waiting room's
        bne     SDX9
        cpx     #O_CPAR
        bcs     SDA2
        pha
        txa
        sec
        sbc     #O_CAUTHOR-AUTHC
        tay
        ldx     #AUTHR
        pla
        jmp     LETTER
SDA2:   ldy     #CPARC
        cpx     #O_CPAR
        beq     SDA3
        ldy     #HOLESC
SDA3:   ldx     #AUTHR
        jmp     NUM2
SDCAT:  cmp     CATIS-O_CAT_LEN,x ; the server's words must be the ROM's
        beq     SDX9
        lda     LF2
        ora     #LF2_CAT
        sta     LF2
        rts

; SDSEAT -- a seat's byte: seat = (off - 73) / 16, field = the rest
SDSEAT: sta     MTMP2
        txa
        sec
        sbc     #O_SEATS
        pha
        lsr     a
        lsr     a
        lsr     a
        lsr     a
        sta     KT0             ; the seat
        pla
        and     #$0F
        tay                     ; the field
        cpy     #S_FLAGS
        bcs     SF1
        jmp     NAMEB1
SF1:    bne     SF2
        ldx     KT0             ; the flags: kept
        lda     MTMP2
        cmp     SFLAGS,x
        beq     SFX9
        lda     RFLAGS
        ora     #RF_SEATS
        sta     RFLAGS
        txa
        clc
        adc     #(SFLAGS-OWNOFF)&$FF
        tay
        lda     MTMP2
        jmp     POKEA
SF2:    cpy     #S_TO_PAR
        bne     SF3
        lda     MSCR            ; against par: the card's
        cmp     #SN_CARD
        bne     SFX9
        ldx     KT0
        lda     SFLAGS,x
        and     #SF_USED
        beq     SFX9
        jmp     TOPAR
SF3:    ldx     KT0             ; our ball on the map (its x is under 40)
        cpx     HEAD+O_SEAT
        bne     SFX9
        lda     MTMP2
        cpy     #S_MAPX
        bne     SF4
        ldy     #(MYMAPX-OWNOFF)&$FF
        jmp     POKEA
SF4:    cpy     #S_MAPY
        bne     SFX9
        ldy     #(MYMAPY-OWNOFF)&$FF
        jmp     POKEA
SFX9:   rts

; TOPAR -- seat KT0's score against par MTMP2 on the card: " E", "+n", "-n"
TOPAR:  lda     KT0
        clc
        adc     #CARDR0
        tax
        lda     MTMP2
        bne     TP1
        ldy     #CARDTC
        lda     #' '
        jsr     SCELL
        lda     #'E'
        jsr     SCELLN
        lda     #' '
        jmp     SCELLN
TP1:    ldy     #'+'
        cmp     #$80
        bcc     TP2
        eor     #$FF
        adc     #0              ; (carry set: its two's complement)
        ldy     #'-'
TP2:    sta     MTMP2
        tya
        ldy     #CARDTC
        jsr     SCELL
        lda     MTMP2
        cmp     #10
        bcs     TP3
        ora     #'0'
        jsr     SCELLN
        lda     #' '
        jmp     SCELLN
TP3:    ldy     #'0'
TP4:    iny
        sbc     #10
        cmp     #10
        bcs     TP4
        ora     #'0'
        sta     MTMP2
        tya
        jsr     SCELLN
        lda     MTMP2
        jmp     SCELLN

; NAMEB1 -- a name's byte MTMP2 (seat KT0, index Y): into the names' store
; when it comes in order (a whole STATE's do: the buffer's length says),
; and onto the waiting room's or the scorecard's seat row. A name that
; comes out of order (one seat's, patched) leaves the store stale: the
; STATE is asked for again.
NAMEB1: sty     KT1
        lda     KT0             ; seat * 8 + index
        asl     a
        asl     a
        asl     a
        ora     KT1
        clc
        adc     #NAMEBASE       ; (the names are after who is watching)
        ldx     #PB_STAGE
        stx     FNRSEL+FH_PATHO
        cmp     #NAMEBASE
        bne     NB1
        lda     FNPLNL          ; seat 0's first byte: a new store. The names
        cmp     #NAMEBASE       ;   held come off (popping them one by one is
        beq     NB1A            ;   longer than a step has)
        bcc     NB0P
        ldx     #FP_POP
        stx     FNRSEL+FH_PATHO
        bne     NB1A            ; (the length follows: not asked for here)
NB0P:   ldx     #FP_RST         ; no watching words yet: blanks in their place
        stx     FNRSEL+FH_PATHO
        ldx     #TEXTW
        lda     #' '
NB0P1:  sta     FNRSEL+FH_PATHC
        dex
        bne     NB0P1
        lda     #'/'
        sta     FNRSEL+FH_PATHC
        lda     #NAMEBASE
        bne     NB1A
NB1:    cmp     FNPLNL          ; in order?
        bne     NB2
NB1A:   ldx     MTMP2
        cpx     #'/'            ; (not in the stage: FP_POP stops at one)
        bne     NB1B
        ldx     #'-'
NB1B:   stx     FNRSEL+FH_PATHC
        cmp     #NAMEBASE+SEATS*NAME_LEN-1 ; the last: the words under the picture
        bne     NB3               ;   may have a name in them
        lda     RFLAGS
        ora     #RF_HUD1
        sta     RFLAGS
        bne     NB3
NB2:    lda     LF2
        ora     #LF2_STATE
        sta     LF2
NB3:    ldx     MSCR
        cpx     #SN_WAIT
        bne     NB4
        lda     KT0
        clc
        adc     #SEATR0
        tax
        lda     KT1
        adc     #SEATNC
        bne     NB5
NB4:    cpx     #SN_CARD
        bne     NB9
        lda     KT0
        clc
        adc     #CARDR0
        tax
        lda     KT1
        adc     #CARDNC
NB5:    tay
        lda     MTMP2
        jmp     LETTER
NB9:    rts

; ---------------------------------------------------------------------------
; T -- a room: index, count, record (id 8, name 12, seated, seats, phase,
; hole). The room list's row ROOMR0 + index shows it; the cursor's row
; leaves its id in ROOM (the HELLO's).
TBYTE:  cpy     #1
        bne     TB1
        sta     DX1             ; the index
        rts
TB1:    cpy     #2
        bne     TB2
        cmp     ROOMN           ; how many
        beq     TB9
        ldy     #(ROOMN-OWNOFF)&$FF
        jmp     POKEA
TB2:    ldx     MSCR
        cpx     #SN_ROOMS
        bne     TB9
        ldx     DX1
        cpx     #ROOMMAX
        bcs     TB9
        sta     MTMP2
        tya
        sec
        sbc     #3              ; the record's byte
        cmp     #ROOM_LEN
        bcs     TB3
        sta     MTMP            ; an id byte: the cursor's row keeps it
        lda     MSEL            ;   (bit 7: the button was pressed there)
        and     #$7F
        sta     KT0
        cpx     KT0
        bne     TB9
        lda     MTMP
        clc
        adc     #(ROOMP-OWNOFF)&$FF
        tay
        lda     MTMP2
        jmp     POKEA
TB9:    rts
TB3:    cmp     #20
        bcs     TB4
        sbc     #ROOM_LEN-ROOMNC-1 ; a name byte (carry clear: one more off)
        tay
        txa
        clc
        adc     #ROOMR0
        tax
        lda     MTMP2
        jmp     LETTER
TB4:    pha
        txa
        clc
        adc     #ROOMR0
        tax
        pla
        cmp     #21
        bcs     TB5
        ldy     #ROOMSC         ; people seated
        lda     MTMP2
        ora     #'0'
        jmp     SCELL
TB5:    bne     TB6
        ldy     #ROOMOC         ; "OF", and the seats
        lda     #'O'
        jsr     SCELL
        lda     #'F'
        jsr     SCELLN
        lda     #' '
        jsr     SCELLN
        lda     MTMP2
        ora     #'0'
        jmp     SCELLN
TB6:    cmp     #23
        bcs     TB7
        lda     MTMP2           ; the phase: a word of four letters
        and     #3
        sta     DX2
        asl     a
        asl     a
        sta     KT1
        tay
        lda     PHWORD,y
        ldy     #ROOMPC
        jsr     SCELL
        lda     #3
        sta     KT2
TB6A:   inc     KT1
        ldy     KT1
        lda     PHWORD,y
        jsr     SCELLN
        dec     KT2
        bne     TB6A
        rts
TB7:    lda     DX2             ; the hole, while one is played
        beq     TB8
        cmp     #PH_OVER
        beq     TB8
        lda     MTMP2
        ldy     #ROOMPC+5
        jmp     NUM2
TB8:    rts

; ---------------------------------------------------------------------------
; L -- a course: index16, count16, record (num16, name 16, author 8, holes,
; par). The list is asked for two things (LWANT): where the room's course
; is in it (LW_FIND: the record whose number is the room's; a page of
; eight at a time from LIDX), and the course at a place (LW_STEP: the
; number of the record at LIDX becomes the room's, an action). A frame
; with no record: the list ends before that index.
LBYTE:  cpy     #7
        bcs     LB9
        ldx     LCELL-1,y
        sta     0,x
LB9:    rts
LIXL    EQU     DOFFL           ; the record's index,
LIXH    EQU     DOFFH
LCNL    EQU     DX0             ; how many the list has,
LCNH    EQU     DX1
LNML    EQU     DX2             ; the course's number
LNMH    EQU     DQLEN
LDONE:  lda     LCNL            ; how many: kept for the menu's steps
        cmp     LTOTL
        beq     LD1
        ldy     #(LTOTL-OWNOFF)&$FF
        jsr     POKEA
LD1:    lda     LCNH
        cmp     LTOTH
        beq     LD2
        ldy     #(LTOTH-OWNOFF)&$FF
        jsr     POKEA
LD2:    ldx     LWANT
        beq     LB9
        lda     DHN
        cmp     #7
        bcc     LDEND           ; no record: the list has ended
        cpx     #LW_STEP
        beq     LDSTEP
        lda     LNML            ; LW_FIND: the room's course?
        cmp     HEAD+O_COURSE
        bne     LD3
        lda     LNMH
        cmp     HEAD+O_COURSE+1
        bne     LD3
        lda     LIXL            ; found: its place
        ldx     LIXH
        jmp     LDSET
LD3:    lda     LIXL            ; the list's last record: not in it
        clc
        adc     #1
        tax
        lda     LIXH
        adc     #0
        cmp     LCNH
        bne     LD4
        cpx     LCNL
        beq     LDEND
LD4:    lda     LIDXL           ; the page's last: the next page
        clc
        adc     #7
        cmp     LIXL
        bne     LB9
        lda     LIDXL
        clc
        adc     #8
        pha
        lda     LIDXH
        adc     #0
        tax
        pla
        jsr     LDPUT
        lda     LF2
        ora     #LF2_CRS
        sta     LF2
        rts
LDEND:  lda     #0              ; not found, or past the end: the first
        tax
LDSET:  jsr     LDPUT
        lda     #LW_NONE
LDW:    ldy     #(LWANT-OWNOFF)&$FF
        jmp     POKEA
LDSTEP: lda     LIXL            ; LW_STEP: the record asked for (the page's
        cmp     LIDXL           ;   first) is the room's course now
        bne     LDS9
        lda     LIXH
        cmp     LIDXH
        bne     LDS9
        lda     LACT
        beq     LDS1
LDS9:   rts
LDS1:
        lda     LNML
        sta     LARG
        lda     LNMH
        sta     LARG2
        lda     #ACT_COURSE
        sta     LACT
        lda     #LW_NONE
        beq     LDW
; LDPUT -- LIDX = X:A
LDPUT:  stx     KT0
        cmp     LIDXL
        beq     LP1
        ldy     #(LIDXL-OWNOFF)&$FF
        jsr     POKEA
LP1:    lda     KT0
        cmp     LIDXH
        beq     LP2
        ldy     #(LIDXH-OWNOFF)&$FF
        jmp     POKEA
LP2:    rts

; ---------------------------------------------------------------------------
; POKEA -- the client's byte at plane offset Y (the first page) = A;
; POKE -- the plane byte CBD = A.
POKEA:  sty     CBD
        ldy     #0
        sty     CBD+1
POKE:   ldx     #0
        ldy     #FB_POKE
        jmp     FBLIT

; SCELL -- character A into the cell at row X, column Y; SCELLN -- into the
; cell after the last. (The blit is FBLIT's, here: a call less deep.)
SCELL:  pha
        tya
        clc
        adc     T36L,x
        sta     CBD
        lda     T36H,x
        adc     #0
        sta     CBD+1
        pla
        jmp     SC1
SCELLN: inc     CBD
        bne     SC1
        inc     CBD+1
SC1:    sta     FNRSEL+FH_BSL
        lda     CBD
        sta     FNRSEL+FH_BDL
        lda     CBD+1
        sta     FNRSEL+FH_BDH
        lda     #0
        sta     FNRSEL+FH_BSH
        sta     FNRSEL+FH_BCNT
        lda     FNBGEN
        sta     MTMP
        lda     #FB_TCELL
        sta     FNRSEL+FH_BGO
        ldx     #0
SC2:    lda     FNBGEN
        cmp     MTMP
        bne     SC3
        dex
        bne     SC2
SC3:    rts

        INCLUDE "blit.inc"

DSTART:
; the head's bytes: what to draw again when one changes
HDFL:   DB      0,RF_SEATS,RF_SEATS             ; the phase (the commit's), our seat, the host
        DB      RF_HUD0,0,0,RF_HUD0,0,0         ; the hole, the round, the par, the yards
        DB      RF_HUD0|RF_HUD1,RF_HUD0|RF_HUD1 ; the subject, what it does
        DB      0,0,0                           ; the turn, the scene, the shot
        DB      RF_HUD1,RF_HUD1,RF_HUD1,RF_HUD1 ; the lie, the distance, its unit
        DB      RF_HUD1,0                       ; the club, the stroke
        DB      RF_HUD0,RF_HUD0,0,0             ; the wind, the aim mark
        DB      RF_HUD1,RF_HUD1,RF_HUD1         ; the putting bar, the green's fall
        DB      RF_HUD0                         ; the shot clock
        DB      0,0,0,0,RF_MSG                  ; the message
        DB      RF_SET,RF_SET,RF_SET,RF_SET,RF_SET,RF_SET,RF_SET,RF_SET
        DB      RF_SET,RF_SET                   ; the course
        IF      *-HDFL <> HEADLEN
        ERROR   "HDFL is not the head's length"
        ENDIF
CATIS:  DB      CATLEN&$FF,CATLEN>>8,CATS1,CATS2
LCELL:  DB      LIXL,LIXH,LCNL,LCNH,LNML,LNMH
PHWORD: DB      "WAITHOLEHOLEOVER"
T36L:   DB      0,36,72,108,144,180,216,252,288&$FF,324&$FF,360&$FF,396&$FF,432&$FF,468&$FF
T36H:   DB      0,0,0,0,0,0,0,0,1,1,1,1,1,1
        END
