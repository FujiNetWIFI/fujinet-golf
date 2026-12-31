; card.asm -- bank 13: the rows of the waiting room, its settings and the
; scorecard that are drawn from what the client keeps (the STATE's head,
; the seats' flags, the room's id): the vblank's hop of those screens.
; What the decoder writes as it arrives (names, numbers, the course) is
; dec.asm's.
;
; A screen's rows are a list of steps, one a frame while no transaction is
; out: a new screen, or a change in what they show, starts the list again.
; The settings' cursor redraws its two rows alone.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"
        INCLUDE "scrpos.inc"

PARTT   EQU     20              ; ticks a step takes (and the trip home)
CSTEP   EQU     HA              ; the next step ($FF: all done)
CCUR    EQU     HB              ; the settings' cursor as drawn
CHALF   EQU     HC              ; ...its old row is redrawn, its new one is due
COL     EQU     KT0             ; a row: the next column
CK      EQU     KT1             ; a step's own
CN      EQU     BCNT
TP      EQU     KT2             ; (2: KT2, KT3) a text's address
NUML    EQU     BPTR
NUMH    EQU     BPTR+1

        ORG     $1000
CENTRY: lda     MSHOW           ; a new screen: every step is due
        cmp     #$FF
        bne     CE1
        lda     #0
        sta     MSHOW
        sta     CSTEP
        sta     CHALF
        lda     MSEL
        and     #$7F
        sta     CCUR
CE1:    ldx     MSCR            ; what changed: the list again
        lda     RFLAGS
        and     CTRIG-SN_WAIT,x
        beq     CE2
        eor     RFLAGS
        sta     RFLAGS
        lda     #0
        sta     CSTEP
CE2:    lda     #PARTT          ; (the link's transaction done first)
        jsr     TXWAIT
        bcs     CE9
        ldx     MSCR            ; new words from the server: who is watching
        cpx     #SN_WAIT        ;   is in the waiting room's list, the
        bne     CE2A            ;   commentary is the scorecard's last step
        lda     WATF
        beq     CE2C
        lda     #0
        sta     CSTEP
        ldy     #(WATF-OWNOFF)&$FF
        jsr     POKEW
        jmp     CE2C
CE2A:   cpx     #SN_CARD
        bne     CE2C
        lda     TALKF
        bpl     CE2C
        and     #1
        ldy     #(TALKF-OWNOFF)&$FF
        jsr     POKEW
        lda     CSTEP
        cmp     #4
        bcc     CE2C
        lda     #3
        sta     CSTEP
CE2C:   ldx     MSCR
        lda     CSTEP
        cmp     CSTEPS-SN_WAIT,x
        bcs     CE5
        cpx     #SN_WAIT
        bne     CE3
        jsr     WSTEP
        jmp     CE4
CE3:    cpx     #SN_SET
        bne     CE3A
        jsr     SSTEP
        jmp     CE4
CE3A:   jsr     KSTEP
CE4:    bcs     CE9             ; (not in time: again next frame)
        inc     CSTEP
        bne     CE9
; the list is done: the settings' cursor, if it moved
CE5:    cpx     #SN_SET
        bne     CE9
        lda     CCUR
        cmp     MSEL
        beq     CE9
        ldx     CHALF
        bne     CE6
        jsr     SLINE           ; the row it left
        bcs     CE9
        inc     CHALF
        bne     CE9
CE6:    lda     MSEL
        jsr     SLINE
        bcs     CE9
        lda     MSEL
        sta     CCUR
        lda     #0
        sta     CHALF
CE9:    lda     #BKDEC          ; then what the decoder has time for (it
        jmp     MGOTO           ;   hands the frame back)

; POKEW -- the client's byte at offset Y of the third page = A
POKEW:  sty     CBD
        ldy     #OWNHI
        sty     CBD+1
        ldx     #0
        ldy     #FB_POKE
        jmp     TBLIT
; PATHROW -- text row A from the selected path buffer's first TEXTW letters.
; Carry set: not in time.
PATHROW: sta    CBD
        lda     #0
        sta     CBD+1
        lda     #TEXTW
        sta     CBC
        lda     #0
        tax
        ldy     #FB_PATH
        jmp     TBLIT

; HOSTQ -- Z set if we are the host
HOSTQ:  lda     MYSEAT
        cmp     #$FF
        beq     HQ1
        cmp     HEAD+O_HOST
        rts
HQ1:    lda     #1
        rts

; ---------------------------------------------------------------- composing
PUTC:   sta     FNRSEL+FH_TCHR
        inc     COL
        rts
PADTO:  cmp     COL
        beq     PD9
        bcc     PD9
        ldx     #' '
        stx     FNRSEL+FH_TCHR
        inc     COL
        bne     PADTO
PD9:    rts
; ROWAT -- begin row A
ROWAT:  sta     FNRSEL+FH_TROW
        lda     #0
        sta     COL
        rts
; TEXT -- the text X of TEXTS (a column, the letters, 0) into the row
TEXT:   lda     TEXTL,x
        sta     TP
        lda     TEXTH,x
        sta     TP+1
        ldy     #0
        lda     (TP),y
        jsr     PADTO
        ldy     #1
TX1:    lda     (TP),y
        beq     PD9
        sta     FNRSEL+FH_TCHR
        inc     COL
        iny
        bne     TX1
; NAMED -- the length-prefixed name at (TP),Y into the row
NAMED:  lda     (TP),y
        beq     PD9
        tax
ND1:    iny
        lda     (TP),y
        sta     FNRSEL+FH_TCHR
        inc     COL
        dex
        bne     ND1
        rts
; DEC8 -- A in decimal into the row (no leading zeros)
DEC8:   ldx     #0
        cmp     #100
        bcc     D81
        sbc     #100
        pha
        lda     #'1'
        jsr     PUTC
        pla
        ldx     #1
D81:    ldy     #'0'
D82:    cmp     #10
        bcc     D83
        sbc     #10
        iny
        bne     D82
D83:    pha
        cpy     #'0'
        bne     D84
        cpx     #0
        beq     D85
D84:    tya
        jsr     PUTC
D85:    pla
        ora     #'0'
        jmp     PUTC
; CELLAT -- CBD = the cell at row X, column A; CELL -- character A there,
; and CBD on. Carry set: not in time.
CELLAT: clc
        adc     T36L,x
        sta     CBD
        lda     T36H,x
        adc     #0
        sta     CBD+1
        rts
CELL:   ldx     #0
        stx     CBC
        ldy     #FB_TCELL
        jsr     TBLIT
        inc     CBD
        bne     CL9
        inc     CBD+1
CL9:    rts

; ---------------------------------------------------------------- the waiting room
; steps 0-3: the room's id, two letters each; 4-11: a seat's marks each
; ('>' ours: the cartridge's bar; '*' the host's); 12: what the button does;
; 13: whether we play or watch; 14: who is watching. (Two cells a step: the
; real cartridge rewrites a row before it takes the next cell, and a step
; that does not fit its frame starts again.)
WSTEP:  cmp     #4
        bcs     WS2
        asl     a
        sta     CK
        adc     #WAITIDC        ; (carry clear)
        ldx     #0
        jsr     CELLAT
        lda     #2
        sta     CN
WS1:    ldx     CK
        lda     ROOMP,x
        bne     WS1A
        lda     #' '
WS1A:   jsr     CELL
        bcs     WS9
        inc     CK
        dec     CN
        bne     WS1
        clc
WS9:    rts
WS2:    cmp     #12
        bcs     WS5
        sbc     #3              ; (carry clear: the step less 4)
        sta     CK              ; the seat
        clc
        adc     #SEATR0
        tax
        lda     #0
        jsr     CELLAT
        lda     #' '
        ldx     CK
        cpx     MYSEAT
        bne     WS3A
        lda     #'>'
WS3A:   jsr     CELL
        bcs     WS9
        lda     #' '
        ldx     CK
        cpx     HEAD+O_HOST
        bne     WS3B
        ldy     SFLAGS,x
        beq     WS3B
        lda     #'*'
WS3B:   jmp     CELL
WS5:    bne     WS7             ; (the step against 12)
        lda     #WAITHR
        jsr     ROWAT
        ldx     #TX_WATCH
        lda     MYSEAT
        cmp     #$FF
        beq     WS6
        ldx     #TX_HOSTW
        jsr     HOSTQ
        bne     WS6
        ldx     #TX_HOSTP
WS6:    jsr     TEXT
        lda     #C_HEAD
        jmp     VENDR
WS7:    cmp     #13
        bne     WS8
        lda     #WAITYR
        jsr     ROWAT
        ldx     #TX_YOUP
        lda     HEAD+O_SEAT
        cmp     #$FF
        bne     WS7A
        ldx     #TX_YOUW
WS7A:   jsr     TEXT
        lda     #C_HILITE
        jmp     VENDR
WS8:    lda     #PB_STAGE
        sta     FNRSEL+FH_PATHO
        lda     #WAITWR
        jmp     PATHROW

; ---------------------------------------------------------------- the settings
; steps 0-8: the course's cursor, then a line a setting; 9-10: the help;
; 11-15: the course's number, a digit a step
SSTEP:  cmp     #9
        bcc     SLINE
        cmp     #11
        bcs     SNUM
        jmp     SS5
; SLINE -- line A (0 the course's, 1-8 a setting's): its cursor, and what
; a setting is set to. Carry set: not in time.
SLINE:  sta     CK
        cmp     #0
        bne     SL2
        ldx     #SETR0
        lda     #0
        jsr     CELLAT
        lda     #' '
        ldx     MSEL
        bne     SL0
        lda     #'>'
SL0:    jmp     CELL
; SNUM -- the course's number, in cells (the decoder writes its name on the
; row): digit A less 11
SNUM:   sbc     #11             ; (carry set)
        sta     CK
        clc
        adc     #SETNUMC
        ldx     #SETR0
        jsr     CELLAT
        lda     HEAD+O_COURSE
        sta     NUML
        lda     HEAD+O_COURSE+1
        sta     NUMH
        ldx     #3              ; five digits, leading zeros as spaces
        stx     CN
        lda     #' '
        sta     COL             ; (COL: what a zero is written as)
SL1:    ldx     CN
        ldy     #'0'-1
SL1A:   iny
        lda     NUML
        sec
        sbc     P10L,x
        sta     NUML
        lda     NUMH
        sbc     P10H,x
        sta     NUMH
        bcs     SL1A
        lda     NUML
        adc     P10L,x
        sta     NUML
        lda     NUMH
        adc     P10H,x
        sta     NUMH
        tya
        cmp     #'0'
        bne     SL1B
        lda     COL
        bne     SL1C
SL1B:   ldx     #'0'
        stx     COL
SL1C:   ldx     CK              ; (this one?)
        beq     SL1D
        dec     CK
        dec     CN
        bpl     SL1
        lda     NUML
        ora     #'0'
SL1D:   jmp     CELL
; a setting: "> LABEL      VALUE"
SL2:    clc
        adc     #SETR0
        jsr     ROWAT
        lda     #' '
        ldx     CK
        cpx     MSEL
        bne     SL3
        lda     #'>'
SL3:    jsr     PUTC
        lda     #SETLABC
        jsr     PADTO
        ldx     CK
        lda     SETDL-1,x
        sta     TP
        lda     SETDH-1,x
        sta     TP+1
        ldy     #0
        jsr     NAMED
        lda     #SETVALC
        jsr     PADTO
        ldx     CK
        lda     SETOL-1,x       ; its value's name: entry value + 1 of the
        sta     BPTR            ;   setting's names
        lda     SETOH-1,x
        sta     BPTR+1
        ldy     HEAD+O_SET-1,x
        iny
        lda     (BPTR),y
        tay
        jsr     NAMED
        ldx     #C_TEXT
        lda     CK
        cmp     MSEL
        bne     SL4
        ldx     #C_HILITE
SL4:    txa
        jmp     VENDR
SS5:    sbc     #8              ; (carry clear: less 9) the help's two rows: the
        sta     CK              ;   host's are the second pair
        clc
        adc     #SETHR
        jsr     ROWAT
        jsr     HOSTQ
        bne     SS6
        inc     CK
        inc     CK
SS6:    lda     CK
        clc
        adc     #TX_SET0
        tax
        jsr     TEXT
        lda     #C_HEAD
        jmp     VENDR

; ---------------------------------------------------------------- the scorecard
; step 0: whether we play or watch, and how far the round is; 1: the holes'
; numbers; 2: the help; 3: the commentary
KSTEP:  cmp     #0
        bne     KS2
        lda     #1
        jsr     ROWAT
        ldx     #TX_CYOUP
        lda     HEAD+O_SEAT
        cmp     #$FF
        bne     KS0
        ldx     #TX_CYOUW
KS0:    jsr     TEXT
        lda     PHASE
        cmp     #PH_OVER
        bne     KS1
        ldx     #TX_FINAL
        jsr     TEXT
        jmp     KS1E
KS1:    ldx     #TX_HOLE
        jsr     TEXT
        lda     HEAD+O_ROUND_AT ; the hole being played, or just played
        clc
        adc     #1
        jsr     DEC8
        lda     #'/'
        jsr     PUTC
        lda     HEAD+O_ROUND_OF
        jsr     DEC8
KS1E:   lda     #C_HEAD
        jmp     VENDR
KS2:    cmp     #1
        bne     KS4
        lda     #CARDHR
        jsr     ROWAT
        ldx     #TX_HOLES
        jsr     TEXT
        lda     #CARDSC
        jsr     PADTO
        lda     #1
        ldx     CPAGE
        beq     KS3
        lda     #CARDPER+1
KS3:    sta     CK
        lda     #CARDPER
        sta     CN
KS3A:   lda     HEAD+O_ROUND_OF ; (only the holes the round has)
        cmp     CK
        bcc     KS3C
        lda     CK
        cmp     #10
        bcs     KS3T
        lda     #' '
        jsr     PUTC
        lda     CK
        bne     KS3B            ; (always)
KS3T:   lda     #TEEN1          ; 10 to 18: a thin 1 (the client's glyph: two
        jsr     PUTC            ;   digits would run into the next hole's)
        lda     CK
        sec
        sbc     #10
KS3B:   ora     #'0'
        jsr     PUTC
        inc     CK
        dec     CN
        bne     KS3A
KS3C:   lda     #C_HEAD
        jmp     VENDR
; the help: over the hole, how to go back; between holes, the button; and
; the other nine, if the round has them
KS4:    cmp     #2
        bne     KS8
        lda     #CARDHLP+1
        jsr     ROWAT
        ldx     #TX_BACK
        lda     HFLAGS
        and     #HF_CARD
        bne     KS5
        ldx     #TX_WAITO
        lda     MYSEAT
        cmp     #$FF
        beq     KS5
        lda     MSEL
        bmi     KS5
        ldx     #TX_GOON
KS5:    jsr     TEXT
        lda     HEAD+O_ROUND_OF
        cmp     #CARDPER+1
        bcc     KS7
        ldx     #TX_NINE
        jsr     TEXT
KS7:    lda     #C_HEAD
        jmp     VENDR
KS8:    lda     #PB_TALK
        sta     FNRSEL+FH_PATHO
        lda     #CARDHLP
        jmp     PATHROW
        INCLUDE "blit.inc"
        INCLUDE "vbwait.inc"

DSTART:
; what restarts a screen's list (RFLAGS), and how many steps it has
CTRIG:  DB      RF_SEATS,RF_SET|RF_SEATS,RF_STATE|RF_PHASE|RF_SEATS
CSTEPS: DB      15,16,4
T36L:   DB      0,36,72,108,144,180,216,252,288&$FF,324&$FF,360&$FF,396&$FF,432&$FF,468&$FF
T36H:   DB      0,0,0,0,0,0,0,0,1,1,1,1,1,1
P10L:   DB      10,100,1000&$FF,10000&$FF
P10H:   DB      0,0,1000>>8,10000>>8
; the settings' names (settab.inc): each one's table of names (its label,
; then its values) and where each name begins in it
SETDL:  DB      SET0&$FF,SET1&$FF,SET2&$FF,SET3&$FF,SET4&$FF,SET5&$FF,SET6&$FF,SET7&$FF
SETDH:  DB      SET0>>8,SET1>>8,SET2>>8,SET3>>8,SET4>>8,SET5>>8,SET6>>8,SET7>>8
SETOL:  DB      SET0O&$FF,SET1O&$FF,SET2O&$FF,SET3O&$FF,SET4O&$FF,SET5O&$FF,SET6O&$FF,SET7O&$FF
SETOH:  DB      SET0O>>8,SET1O>>8,SET2O>>8,SET3O>>8,SET4O>>8,SET5O>>8,SET6O>>8,SET7O>>8
        INCLUDE "settab.inc"
; the texts: a column, the letters, 0
TX_WATCH EQU    0
TX_HOSTW EQU    1
TX_HOSTP EQU    2
TX_SET0  EQU    3
TX_FINAL EQU    7
TX_HOLE  EQU    8
TX_HOLES EQU    9
TX_BACK  EQU    10
TX_WAITO EQU    11
TX_GOON  EQU    12
TX_NINE  EQU    13
TX_YOUP  EQU    14
TX_YOUW  EQU    15
TX_CYOUP EQU    16
TX_CYOUW EQU    17
TEXTL:  DB      T0&$FF,T1&$FF,T2&$FF,T3&$FF,T4&$FF,T5&$FF,T6&$FF,T7&$FF,T8&$FF,T9&$FF,T10&$FF,T11&$FF,T12&$FF,T13&$FF,T14&$FF,T15&$FF,T16&$FF,T17&$FF
TEXTH:  DB      T0>>8,T1>>8,T2>>8,T3>>8,T4>>8,T5>>8,T6>>8,T7>>8,T8>>8,T9>>8,T10>>8,T11>>8,T12>>8,T13>>8,T14>>8,T15>>8,T16>>8,T17>>8
T0:     DB      24,"SELECT: MORE",0
T1:     DB      1,"WAITING FOR THE HOST   SELECT: MORE",0
T2:     DB      1,"BUTTON: PLAY     SELECT: THE ROUND",0
T3:     DB      1,"THE HOST SETS THESE",0
T4:     DB      1,"SELECT: THE ROOM",0
T5:     DB      1,"STICK: A LINE, AND CHANGE IT",0
T6:     DB      1,"BUTTON: PLAY      SELECT: THE ROOM",0
T7:     DB      30,"FINAL",0
T8:     DB      26,"HOLE ",0
T9:     DB      1,"HOLE",0
T10:    DB      1,"SELECT: BACK TO THE HOLE",0
T11:    DB      1,"WAITING FOR THE OTHERS",0
T12:    DB      1,"BUTTON: GO ON",0
T13:    DB      27,"< >: MORE",0
T14:    DB      1,"YOU: PLAYING    LEFT/RIGHT: WATCH",0
T15:    DB      1,"YOU: WATCHING   LEFT/RIGHT: PLAY",0
T16:    DB      0,"YOU: PLAYING  UP: WATCH",0
T17:    DB      0,"YOU: WATCHING  UP: PLAY",0
        END
