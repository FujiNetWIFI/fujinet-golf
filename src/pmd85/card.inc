; card.inc -- the scorecard, nine holes at a time (src/room.c's).

CARD_PER EQU    9
COL_TOP EQU     40              ; the score against par
RC_HOLE EQU     2
RC_SEAT EQU     5
RC_TALK EQU     14
RC_YOU  EQU     16
RC_WATCH EQU    17
RC_HELP EQU     24

CENTER: CALL    WSCR
        XOR     A
        LD      (CSENT),A
        LD      (CPAGE),A
        LD      A,(ST+O_ROUND_AT) ; the nine the round is in
        CP      CARD_PER
        JP      C,CEN3
        LD      A,CARD_PER
        LD      (CPAGE),A
CEN3:   CALL    CDRAW
        LD      A,(ST+O_PHASE)
        CP      PH_OVER
        RET     NZ
        LD      A,UI_TURN
        JP      SNDQUE

; CDRAW: the card as the STATE has it.
CDRAW:  LD      DE,1            ; row 0: the course, where the round is
        LD      C,ST_HEAD
        LD      HL,ST+O_CNAME
        LD      B,COURSE_NAME
        CALL    SPRN
        LD      A,(ST+O_PHASE)
        CP      PH_OVER
        LD      HL,SFINAL
        JP      Z,CDR1
        PUSH    AF
        LD      HL,SAFTER
        CALL    SPR
        POP     AF
        SUB     PH_CARD         ; (the hole just played counts on its card)
        LD      A,(ST+O_ROUND_AT)
        JP      NZ,CDR0
        INC     A
CDR0:   CALL    NPR8
        LD      HL,SOF
        CALL    SPR
        LD      A,(ST+O_ROUND_OF)
        CALL    NPR8
        LD      HL,SNONE
CDR1:   CALL    SPR
        CALL    ROWEND
        LD      A,(CPAGE)       ; CTO: after the page's last hole
        ADD     A,CARD_PER
        LD      HL,ST+O_ROUND_OF
        CP      (HL)
        JP      C,CDR2
        LD      A,(HL)
CDR2:   LD      (CTO),A
        LD      HL,SHOLE        ; the holes
        LD      DE,RC_HOLE*256
        LD      C,ST_HEAD
        CALL    SPR
        LD      A,(CPAGE)
CDR3:   LD      HL,CTO
        CP      (HL)
        JP      NC,CDR4
        INC     A
        PUSH    AF
        CALL    NPR3
        POP     AF
        JP      CDR3
CDR4:   CALL    ROWEND
        LD      HL,SPAR         ; their pars
        LD      DE,(RC_HOLE+1)*256
        LD      C,ST_HEAD
        CALL    SPR
        LD      A,(CPAGE)
CDR5:   LD      HL,CTO
        CP      (HL)
        JP      NC,CDR6
        PUSH    AF
        LD      HL,ST+O_CARD_PAR
        CALL    ADDHA
        LD      A,(HL)
        CALL    NPR3
        POP     AF
        INC     A
        JP      CDR5
CDR6:   CALL    ROWEND
; the lowest score among those who played every hole so far
        LD      HL,ST+O_SEATS+S_FLAGS
        LD      BC,SEATS*256+0  ; C: the most holes, D: the best of them
        LD      D,7FH
CDR7:   LD      A,(HL)
        AND     SF_USED
        JP      Z,CDR9
        PUSH    HL
        INC     HL
        INC     HL              ; (S_TO_PAR, S_THRU)
        LD      E,(HL)
        INC     HL
        LD      A,(HL)
        POP     HL
        CP      C
        JP      C,CDR9
        JP      NZ,CDR8
        LD      A,D             ; (signed: 80H more)
        ADD     A,80H
        PUSH    BC
        LD      B,A
        LD      A,E
        ADD     A,80H
        CP      B
        POP     BC
        JP      NC,CDR9
        LD      A,C
CDR8:   LD      C,A
        LD      D,E
CDR9:   LD      A,SEAT_REC
        CALL    ADDHA
        DEC     B
        JP      NZ,CDR7
        LD      A,C
        LD      (CFULL),A
        LD      A,D
        LD      (CBEST),A
        XOR     A
CDR10:  LD      (WIDX),A
        CALL    CSEAT
        LD      A,(WIDX)
        INC     A
        CP      SEATS
        JP      C,CDR10
        LD      DE,RC_YOU*256
        LD      C,ST_TEXT
        LD      A,(MYSEAT)
        CP      NONE
        LD      HL,SCPLAY
        JP      NZ,CDR11
        LD      HL,SCWAT
CDR11:  CALL    ROW
        CALL    CTEXT
        LD      A,(ST+O_PHASE)
        CP      PH_PLAY
        LD      HL,SCBACK
        JP      Z,CDR12
        LD      HL,SCWAIT
        LD      A,(MYSEAT)
        CP      NONE
        JP      Z,CDR13
        LD      A,(CSENT)
        OR      A
        JP      NZ,CDR13
        LD      HL,SCGO
CDR12:  LD      DE,RC_HELP*256
        LD      C,ST_HEAD
        CALL    SPR
        LD      A,(ST+O_ROUND_OF)
        CP      CARD_PER+1
        LD      HL,SCNINE
        CALL    NC,SPR
        JP      ROWEND
CDR13:  LD      D,RC_HELP
        LD      C,ST_HEAD
        JP      ROW

; CTEXT: the server's words.
CTEXT:  LD      D,RC_TALK
        LD      C,ST_HEAD
        CALL    TALKR
        LD      HL,WATCHW
        LD      D,RC_WATCH
        LD      C,ST_TEXT
        JP      SAIDR

; seat WIDX's row
CSEAT:  LD      A,(WIDX)
        LD      B,A
        ADD     A,RC_SEAT
        PUSH    AF
        LD      A,B
        CALL    SEATAT
        POP     DE              ; D: the row
        PUSH    HL
        LD      A,S_FLAGS
        CALL    ADDHA
        LD      A,(HL)
        AND     SF_USED
        JP      NZ,CSE1
        POP     HL
        LD      C,ST_TEXT
        JP      CLRROW
CSE1:   INC     HL
        INC     HL
        LD      A,(HL)          ; its score: the best of all?
        LD      (CPAR),A
        INC     HL
        LD      E,(HL)
        LD      HL,CBEST
        CP      (HL)
        LD      C,ST_HI
        JP      NZ,CSE2
        LD      A,(CFULL)
        OR      A
        JP      Z,CSE2
        CP      E
        JP      Z,CSE3
CSE2:   LD      A,(MYSEAT)      ; ours?
        CP      B
        LD      C,ST_TEXT
        JP      NZ,CSE3
        LD      A,B
        AND     3
        ADD     A,ST_SEAT
        LD      C,A
CSE3:   POP     HL
        LD      E,0
        LD      A,' '
        CALL    PUTC
        PUSH    BC
        LD      B,NAME_LEN
        CALL    SPRN
        POP     BC
        LD      A,10
        CALL    TABTO
        PUSH    DE              ; HL: its strokes: 18 for each seat
        LD      L,B
        LD      H,0
        ADD     HL,HL
        LD      D,H
        LD      E,L
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE
        LD      DE,ST+O_CARD
        ADD     HL,DE
        LD      A,(CPAGE)
        CALL    ADDHA
        POP     DE
        LD      A,(CPAGE)
        LD      B,A
CSE4:   LD      A,(CTO)
        CP      B
        JP      Z,CSE7
        LD      A,(HL)
        INC     HL
        OR      A
        JP      Z,CSE5
        PUSH    HL
        CALL    NPR3
        POP     HL
        JP      CSE6
CSE5:   PUSH    HL
        LD      HL,SDOT
        CALL    SPR
        POP     HL
CSE6:   INC     B
        JP      CSE4
CSE7:   LD      A,COL_TOP
        CALL    TABTO
        LD      A,(CPAR)        ; against par
        OR      A
        LD      HL,SEVEN
        JP      Z,CSE9
        LD      B,A
        LD      A,'+'
        JP      P,CSE8
        XOR     A
        SUB     B
        LD      B,A
        LD      A,'-'
CSE8:   CALL    PUTC
        LD      A,B
        CALL    NPR8
        JP      ROWEND
CSE9:   CALL    SPR
        JP      ROWEND

; CFRAME: a frame of it.
CFRAME: LD      A,(EVDIR)
        LD      C,A
        AND     D_LEFT|D_RIGHT
        JP      Z,CFR1
        LD      A,(ST+O_ROUND_OF)
        CP      CARD_PER+1
        JP      C,CFR1
        LD      A,(CPAGE)
        XOR     CARD_PER
        LD      (CPAGE),A
        JP      CDRAW
CFR1:   LD      A,C
        AND     D_UP|D_DOWN
        JP      NZ,CHGSEAT
        LD      A,(EVKEY)
        CP      'W'
        JP      Z,CHGSEAT
        CALL    GOKEY
        IF      AUTOB
        LD      A,1
        OR      A
        ENDIF
        RET     Z
        LD      A,(ST+O_PHASE)
        CP      PH_PLAY
        RET     Z
        LD      A,(MYSEAT)
        CP      NONE
        RET     Z
        LD      A,(CSENT)
        OR      A
        RET     NZ
        INC     A
        LD      (CSENT),A
        LD      B,ACT_DONE
        CALL    ACT0
        LD      A,UI_SELECT
        CALL    SNDQUE
        JP      CDRAW

SAFTER: DB      ": AFTER ",0
SFINAL: DB      ": FINAL SCORES",0
SHOLE:  DB      " HOLE     ",0
SPAR:   DB      " PAR      ",0
SDOT:   DB      "  .",0
SEVEN:  DB      " E",0
SCPLAY: DB      " YOU: PLAYING   W: WATCH",0
SCWAT:  DB      " YOU: WATCHING   W: PLAY",0
SCWAIT: DB      " WAITING FOR THE OTHERS",0
SCGO:   DB      " SPACE: GO ON",0
SCBACK: DB      " S: BACK TO THE HOLE",0
SCNINE: DB      "   LEFT/RIGHT: OTHER NINE",0

        SECTION bss_user
CPAGE:  DEFS    1               ; the page's first hole: 0 or 9
CTO:    DEFS    1
CSENT:  DEFS    1               ; we said that we have seen it
CFULL:  DEFS    1
CBEST:  DEFS    1
CPAR:   DEFS    1
        SECTION code_user
