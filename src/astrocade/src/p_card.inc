; p_card.inc -- the scorecard: nine holes across the 40 columns, on as
; many pages as that takes; a seat a row, in its colour, its score against
; par at the row's end. (src/room.c's, by way of src/coleco/card.asm.)

        JP      CENTER          ; E_ENTER
        JP      CSTATE          ; E_STATE
        JP      CFRAME          ; E_TICK
        RET                     ; E_EXTRA
        NOP
        NOP
        JP      CTALK           ; E_TEXT

CARD_PER EQU    9
COL_NUM EQU     9               ; where the holes' columns begin (three each)
COL_PAR EQU     36              ; where the score against par is
ROW_CSEAT EQU   3
ROW_CHELP EQU   11
CFULL   EQU     MTYPED          ; the most holes anyone has played,
CBEST   EQU     MTYPED+1        ;  and the best score among those

CENTER: LD      HL,B_CARD
        CALL    TEXTSCR
        LD      A,(ST+O_ROUND_AT) ; the page the round is on
        LD      B,0
CEN1:   SUB     CARD_PER
        JR      C,CEN2
        INC     B
        JR      CEN1
CEN2:   LD      A,B
        LD      (CPAGE),A
        XOR     A
        LD      (CSENT),A
        CALL    CSUM
        CALL    CDRAW
        LD      A,(ST+O_PHASE)
        CP      PH_OVER
        RET     NZ
        SND     UI_TURN
        RET

; CSTATE: a new STATE came: the card again, if what it shows is not what
; it showed. (The card is some five hundred glyphs, a fifth of a second in
; which no key is looked at: and a shot clock makes a STATE every second.)
CSTATE: CALL    CSUM
        RET     Z
        JP      CDRAW
; CSUM: Z if the seats, the card and where the round is are as they were
; when the card was last drawn (their sum: HSUM, the play screen's rows'
; own while the hole is up).
CSUM:   LD      DE,0
        LD      HL,ST+O_SEATS
        LD      BC,STATE_LEN-O_SEATS
CSM1:   LD      A,(HL)
        ADD     A,E
        LD      E,A
        ADD     A,D
        LD      D,A
        INC     HL
        DEC     BC
        LD      A,B
        OR      C
        JR      NZ,CSM1
        LD      HL,ST+O_PHASE   ; (the phase, the host, the hole, the round's two)
        LD      B,O_ROUND_OF+1
CSM2:   LD      A,(HL)
        ADD     A,E
        LD      E,A
        ADD     A,D
        LD      D,A
        INC     HL
        DJNZ    CSM2
        LD      A,(MYSEAT)
        ADD     A,E
        LD      E,A
        LD      HL,(HSUM)
        OR      A
        SBC     HL,DE
        LD      (HSUM),DE
        RET

; CDRAW: the card as the STATE has it.
CDRAW:  LD      HL,ST+O_CNAME   ; the title: the course, and how far the round is
        LD      DE,WORK
        LD      BC,COURSE_NAME
        LDIR
        XOR     A
        LD      (DE),A
        LD      HL,WORK
        LD      DE,0*256+1
        LD      C,3*4+0
        CALL    CTXT
        LD      A,(ST+O_PHASE)
        CP      PH_OVER
        JR      NZ,CDR1
        LD      HL,SFINAL
        LD      C,3*4+0
        LD      B,20
        CALL    TXTN
        JR      CDR2
CDR1:   LD      HL,SAFTER
        LD      C,3*4+0
        CALL    CTXT
        LD      A,(ST+O_PHASE)
        CP      PH_CARD
        LD      A,(ST+O_ROUND_AT)
        JR      NZ,CDR1A
        INC     A
CDR1A:  CALL    CNUMP
        LD      HL,SOF
        LD      C,3*4+0
        CALL    CTXT
        LD      A,(ST+O_ROUND_OF)
        CALL    CNUMP
        LD      HL,SNONE3       ; (and nothing after it)
        LD      C,3*4+0
        LD      B,6
        CALL    TXTN
CDR2:   LD      A,(CPAGE)       ; the page: holes CFROM to CTO - 1
        LD      B,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,B             ; x9
        LD      (CFROM),A
        ADD     A,CARD_PER
        LD      B,A
        LD      A,(ST+O_ROUND_OF)
        CP      B
        JR      C,CDR3
        LD      A,B
CDR3:   LD      (CTO),A
        LD      HL,SHOLE        ; HOLE and PAR
        LD      DE,1*TXH*256+0
        LD      C,2*4+0
        CALL    TXTAT
        LD      HL,SPAR
        LD      DE,2*TXH*256+0
        LD      C,2*4+0
        CALL    TXTAT
        LD      C,0             ; C: the column on the page
CDR4:   PUSH    BC
        LD      A,(CFROM)
        ADD     A,C
        LD      HL,CTO
        CP      (HL)
        JR      NC,CDR4B
        INC     A               ; the hole's number
        LD      D,1*TXH
        CALL    CCOL
        LD      B,2
        LD      C,2*4+0
        CALL    NUMAT
        POP     BC
        PUSH    BC
        LD      A,(CFROM)       ; its par
        ADD     A,C
        LD      E,A
        LD      D,0
        LD      HL,ST+O_CARD_PAR
        ADD     HL,DE
        LD      A,(HL)
        LD      D,2*TXH
        CALL    CCOL
        LD      B,2
        LD      C,3*4+0
        CALL    NUMAT
        JR      CDR4C
CDR4B:  LD      D,1*TXH         ; (past the round's last: blank)
        CALL    CCOL
        LD      HL,SNONE3
        LD      B,3
        LD      C,3*4+0
        CALL    TXTN
        POP     BC
        PUSH    BC
        LD      D,2*TXH
        CALL    CCOL
        LD      HL,SNONE3
        LD      B,3
        LD      C,3*4+0
        CALL    TXTN
CDR4C:  POP     BC
        INC     C
        LD      A,C
        CP      CARD_PER
        JR      NZ,CDR4
        ; the leader: the lowest score against par of those who have
        ; played the most holes
        XOR     A
        LD      (CFULL),A
        LD      A,7FH
        LD      (CBEST),A
        XOR     A
CDR5:   LD      (TMP0),A
        CALL    CSEATR
        LD      A,(IX+S_FLAGS)
        AND     SF_USED
        JR      Z,CDR6
        LD      A,(CFULL)
        LD      B,A
        LD      A,(IX+S_THRU)
        CP      B
        JR      C,CDR6
        LD      (CFULL),A
CDR6:   LD      A,(TMP0)
        INC     A
        CP      SEATS
        JR      C,CDR5
        XOR     A
CDR7:   LD      (TMP0),A
        CALL    CSEATR
        LD      A,(IX+S_FLAGS)
        AND     SF_USED
        JR      Z,CDR8
        LD      A,(CFULL)
        LD      B,A
        LD      A,(IX+S_THRU)
        CP      B
        JR      NZ,CDR8
        LD      A,(CBEST)       ; signed: this seat's less than the best so far?
        LD      B,A
        LD      A,(IX+S_TO_PAR)
        SUB     B
        JP      PE,CDR7A
        JP      P,CDR8
        JR      CDR7B
CDR7A:  JP      M,CDR8
CDR7B:  LD      A,(IX+S_TO_PAR)
        LD      (CBEST),A
CDR8:   LD      A,(TMP0)
        INC     A
        CP      SEATS
        JR      C,CDR7
        XOR     A               ; a row a seat
CDR9:   LD      (TMP0),A
        CALL    CROW
        LD      A,(TMP0)
        INC     A
        CP      SEATS
        JR      C,CDR9
        LD      A,(ST+O_ROUND_OF) ; (more pages than one: the handle turns them)
        CP      CARD_PER+1
        JR      C,CDR14
        LD      A,86H
        LD      DE,1*TXH*256+37
        LD      C,3*4+0
        CALL    CHRAT
        LD      A,82H
        LD      DE,1*TXH*256+38
        LD      C,3*4+0
        CALL    CHRAT
CDR14:  CALL    CTALK
        LD      D,(ROW_CHELP+1)*TXH ; we play or watch, and what to do
        LD      C,TXH
        CALL    CLRLN
        LD      A,(MYSEAT)
        CP      NONE
        LD      HL,SCYPL
        LD      DE,SUWA
        JR      NZ,CDR15
        LD      HL,SCYWA
        LD      DE,SUPL
CDR15:  PUSH    DE
        LD      DE,(ROW_CHELP+1)*TXH*256+0
        LD      C,2*4+0
        CALL    TXTAT
        POP     HL
        LD      DE,(ROW_CHELP+1)*TXH*256+14
        LD      C,1*4+0
        CALL    TXTAT
        LD      A,(ST+O_PHASE)
        CP      PH_PLAY
        LD      HL,SCBACK
        JR      Z,CDR17
        LD      HL,SCWAITO
        LD      A,(MYSEAT)
        CP      NONE
        JR      Z,CDR17
        LD      A,(CSENT)
        OR      A
        JR      NZ,CDR17
        LD      HL,SCGO
CDR17:  LD      DE,(ROW_CHELP+1)*TXH*256+29
        LD      C,3*4+0
        JP      TXTAT

; CTALK: row 11: the commentary.
CTALK:  LD      D,ROW_CHELP*TXH
        LD      C,TXH
        CALL    CLRLN
        LD      HL,TALKT
        LD      D,ROW_CHELP*TXH
        LD      C,3*4+0
        JP      CENTRE

; CNUMP: A (0-99) at line D, column E, in yellow, in as many places as it
; has; E = the column after it, D kept.
CNUMP:  LD      B,1
        CP      10
        JR      C,CNM0
        INC     B
CNM0:   PUSH    DE
        PUSH    BC
        LD      C,2*4+0
        CALL    NUMAT
        POP     BC
        POP     DE
        LD      A,E
        ADD     A,B
        LD      E,A
        RET
; CTXT: the string at HL at line D, column E, pair C; E = the column after
; it, D kept.
CTXT:   PUSH    DE
        CALL    STRLEN
        POP     DE
        PUSH    DE
        PUSH    AF
        CALL    TXTAT
        POP     AF
        POP     DE
        ADD     A,E
        LD      E,A
        RET
; CCOL: E = the column of the page's column C's number (two places, after
; a space). Preserves A, D.
CCOL:   PUSH    AF
        LD      A,C
        ADD     A,A
        ADD     A,C
        ADD     A,COL_NUM+1
        LD      E,A
        POP     AF
        RET
; CSEATR: IX = seat TMP0's record.
CSEATR: LD      A,(TMP0)
        LD      L,A
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      BC,ST+O_SEATS
        ADD     HL,BC
        PUSH    HL
        POP     IX
        RET

; CROW: seat TMP0's row: its name and its strokes on the page's holes in
; its colour (a hole not played yet: a dot), and at the row's end its
; score against par (the leader's in yellow), with a mark before ours.
CROW:   CALL    CSEATR
        LD      A,(TMP0)
        ADD     A,ROW_CSEAT
        ADD     A,A
        LD      D,A
        ADD     A,A
        ADD     A,D
        LD      D,A             ; D: the row's line
        LD      A,(IX+S_FLAGS)
        AND     SF_USED
        JR      NZ,CRW1
        LD      E,0             ; nobody: blank
        LD      HL,SNONE3
        LD      C,1*4+0
        LD      B,TCOLS
        JP      TXTN
CRW1:   PUSH    DE
        PUSH    IX
        POP     HL
        LD      DE,WORK
        LD      BC,NAME_LEN
        LDIR
        XOR     A
        LD      (DE),A
        POP     DE
        LD      HL,WORK
        LD      E,0
        LD      C,1*4+0
        LD      B,NAME_LEN+1
        PUSH    DE
        CALL    TXTN
        POP     DE
        LD      A,(TMP0)        ; its strokes: ST + O_CARD + seat x 18 + hole
        LD      L,A
        LD      H,0
        ADD     HL,HL
        LD      B,H
        LD      C,L
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,BC
        LD      BC,ST+O_CARD
        ADD     HL,BC
        LD      A,(CFROM)
        LD      C,A
        LD      B,0
        ADD     HL,BC
        LD      C,0
CRW2:   PUSH    BC
        PUSH    HL
        LD      A,(CFROM)
        ADD     A,C
        LD      B,A
        LD      A,(CTO)
        LD      E,A
        LD      A,B
        CP      E
        JR      NC,CRW2B        ; (past the round's last: blank)
        LD      A,(HL)
        OR      A
        JR      Z,CRW2A
        CALL    CCOL
        LD      B,2
        LD      C,1*4+0
        PUSH    DE
        CALL    NUMAT
        POP     DE
        JR      CRW2C
CRW2A:  CALL    CCOL            ; not played yet
        LD      HL,SDOT
        LD      C,1*4+0
        PUSH    DE
        CALL    TXTAT
        POP     DE
        JR      CRW2C
CRW2B:  CALL    CCOL
        LD      HL,SNONE3
        LD      C,1*4+0
        LD      B,2
        PUSH    DE
        CALL    TXTN
        POP     DE
CRW2C:  POP     HL
        INC     HL
        POP     BC
        INC     C
        LD      A,C
        CP      CARD_PER
        JR      NZ,CRW2
        LD      C,3*4+0         ; against par: E, +n, -n; the leader's lit
        LD      A,(CFULL)
        OR      A
        JR      Z,CRW3
        LD      B,A
        LD      A,(IX+S_THRU)
        CP      B
        JR      NZ,CRW3
        LD      A,(CBEST)
        LD      B,A
        LD      A,(IX+S_TO_PAR)
        CP      B
        JR      NZ,CRW3
        LD      C,2*4+0
CRW3:   LD      A,(MYSEAT)      ; ours: a mark before it
        LD      B,A
        LD      A,(TMP0)
        CP      B
        LD      A,' '
        JR      NZ,CRW3A
        LD      A,'>'
CRW3A:  LD      E,COL_PAR
        PUSH    BC
        PUSH    DE
        LD      C,1*4+0
        CALL    CHRAT
        POP     DE
        POP     BC
        LD      A,(IX+S_TO_PAR)
        OR      A
        JR      NZ,CRW4
        LD      HL,SEVEN
        LD      E,COL_PAR+1
        JP      TXTAT
CRW4:   LD      B,'+'
        JP      P,CRW5
        NEG
        LD      B,'-'
CRW5:   PUSH    AF
        LD      A,B
        LD      E,COL_PAR+1
        PUSH    BC
        PUSH    DE
        CALL    CHRAT
        POP     DE
        POP     BC
        POP     AF
        LD      E,COL_PAR+2
        CP      10
        JR      NC,CRW6
        LD      B,1             ; (one place, then a blank)
        PUSH    BC
        PUSH    DE
        CALL    NUMAT
        POP     DE
        POP     BC
        LD      E,COL_PAR+3
        LD      A,' '
        JP      CHRAT
CRW6:   LD      B,2
        JP      NUMAT

CFRAME: LD      A,(PLAUTO)      ; (the rigs: the card passed for us)
        CP      2
        JR      NZ,CFR0
        LD      A,(ST+O_PHASE)
        CP      PH_PLAY
        JR      Z,CFR0
        LD      A,(CSENT)
        OR      A
        JR      NZ,CFR0
        INC     A
        LD      (EVBTN),A
CFR0:   LD      A,(PRVDIR)      ; (a push: this frame's, not the last's)
        CPL
        LD      C,A
        LD      A,(INDIR)
        AND     C
        LD      C,A
        AND     D_UP|D_DOWN     ; stand up to watch, or sit down
        JR      Z,CFR0A
        PUSH    BC
        CALL    CHGSEAT
        POP     BC
CFR0A:  LD      A,C
        AND     D_RIGHT
        JR      Z,CFR2
        LD      A,(CPAGE)       ; the next page; past the last, the first
        INC     A
        LD      B,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,B
        LD      B,A
        LD      A,(ST+O_ROUND_OF)
        DEC     A
        CP      B
        LD      A,(CPAGE)
        JR      C,CFR1
        INC     A
        JR      CFPG
CFR1:   OR      A
        JR      Z,CFR3
        XOR     A
        JR      CFPG
CFR2:   LD      A,C
        AND     D_LEFT
        JR      Z,CFR3
        LD      A,(CPAGE)
        OR      A
        JR      Z,CFR3
        DEC     A
CFPG:   LD      (CPAGE),A
        CALL    CDRAW
CFR3:   LD      A,(EVBTN)
        OR      A
        JR      NZ,CFR4
        LD      A,(EVKEY)
        CP      K_ENT
        RET     NZ
CFR4:   LD      A,(ST+O_PHASE)  ; seen: go on (not while the hole is played: there
        CP      PH_PLAY         ; the card was asked for, and the button closes it)
        RET     Z
        LD      A,(MYSEAT)
        CP      NONE
        RET     Z
        LD      A,(CSENT)
        OR      A
        RET     NZ
        INC     A
        LD      (CSENT),A
        LD      BC,ACT_DONE*256
        CALL    ACTQ
        SND     UI_SELECT
        JP      CDRAW

SFINAL: DB      ": FINAL SCORES",0
SAFTER: DB      ": AFTER ",0
SOF:    DB      " OF ",0
SHOLE:  DB      "HOLE",0
SPAR:   DB      "PAR",0
SEVEN:  DB      "E  ",0
SDOT:   DB      " .",0
SNONE3: DB      0
SCYPL:  DB      "YOU: PLAYING",0
SCYWA:  DB      "YOU: WATCHING",0
SCBACK: DB      "=: BACK",0
SCWAITO: DB     "WAITING",0
SCGO:   DB      "FIRE: GO ON",0
SUWA:   DB      "UP/DOWN: WATCH",0
SUPL:   DB      "UP/DOWN: PLAY",0
