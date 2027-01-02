; room.inc -- the waiting room: who is here, the course, the host's settings
; (src/room.c's).
;
; The host's bar goes down the course, the settings and YOU; left and right
; change what it is on. Anybody else's is always on YOU, where they stand up
; to watch, or sit down. Digits type a course's number.

RW_CRS  EQU     2
RW_SEAT EQU     5
RW_WATCH EQU    13
RW_SET  EQU     14
RW_YOU  EQU     22
RW_HELP EQU     24
L_CRS   EQU     0               ; what the bar goes down
L_SETS  EQU     1
L_YOU   EQU     L_SETS+N_SETTINGS

; HOST: Z if we are the host. Clobbers A, HL.
HOST:   LD      A,(MYSEAT)
        CP      NONE
        JP      Z,HST1
        LD      HL,ST+O_HOST
        CP      (HL)
        RET
HST1:   OR      A               ; (NZ)
        RET
; BARAT: A = the line the bar is on.
BARAT:  CALL    HOST
        LD      A,(WCUR)
        RET     Z
        LD      A,L_YOU
        RET
; BARROW: row D, which is line A: its mark, its style C (else the one in
; B), E after it. Clobbers A, HL.
BARROW: LD      C,A
        CALL    BARAT
        CP      C
        LD      C,B
        LD      A,' '
        JP      NZ,BRW1
        LD      C,ST_HI
        LD      A,'>'
BRW1:   LD      E,0
        JP      PUTC

WENTER: CALL    WSCR
        LD      HL,SROOM
        LD      DE,0
        LD      C,ST_HEAD
        CALL    SPR
        LD      HL,SRVTBL
        CALL    SPR
        XOR     A
        LD      (WCUR),A
        LD      (TYPEDN),A
        LD      (WPEND),A
        LD      (WASKED),A

; WDRAW: the room as the STATE has it.
WDRAW:  CALL    WCRS
        LD      HL,SBY          ; its author, holes and par
        LD      DE,(RW_CRS+1)*256
        LD      C,ST_TEXT
        CALL    SPR
        LD      HL,ST+O_CAUTHOR
        LD      B,AUTHOR_LEN
        CALL    SPRN
        LD      HL,SCOMMA
        CALL    SPR
        LD      A,(ST+O_CHOLES)
        CALL    NPR8
        LD      HL,SHOLES
        CALL    SPR
        LD      A,(ST+O_CPAR)
        CALL    NPR8
        CALL    ROWEND
        XOR     A
WDR1:   LD      (WIDX),A        ; the seats
        CALL    WSEAT
        LD      A,(WIDX)
        INC     A
        CP      SEATS
        JP      C,WDR1
        XOR     A
WDR2:   LD      (WIDX),A        ; the settings
        CALL    WSET
        LD      A,(WIDX)
        INC     A
        CP      N_SETTINGS
        JP      C,WDR2
        LD      D,RW_YOU
        LD      B,ST_TEXT
        LD      A,L_YOU
        CALL    BARROW
        CALL    YOU
        CALL    HOST
        LD      HL,SHHOST
        JP      Z,WDR3
        LD      A,(MYSEAT)
        CP      NONE
        LD      HL,SHWAT
        JP      Z,WDR3
        LD      HL,SHWAIT
WDR3:   LD      D,RW_HELP
        LD      C,ST_HEAD
        CALL    ROW

; WTEXT: who is watching.
WTEXT:  LD      HL,WATCHW
        LD      D,RW_WATCH
        LD      C,ST_TEXT
        JP      SAIDR

; YOU: are we playing or watching, and how to change that: at D, E in C.
YOU:    LD      A,(MYSEAT)
        CP      NONE
        LD      HL,SYPLAY
        JP      NZ,YOU1
        LD      HL,SYWATCH
YOU1:   CALL    SPR
        JP      ROWEND

; the course's line: its number and name, or the number being typed
WCRS:   LD      D,RW_CRS
        LD      B,ST_HEAD
        LD      A,L_CRS
        CALL    BARROW
        LD      HL,SCOURSE
        CALL    SPR
        LD      A,(TYPEDN)
        OR      A
        JP      Z,WCR1
        LD      HL,(TYPED)
        CALL    NPR
        LD      HL,STAKE
        CALL    SPR
        JP      ROWEND
WCR1:   LD      HL,(ST+O_COURSE)
        CALL    NPR
        LD      A,' '
        CALL    PUTC
        LD      A,' '
        CALL    PUTC
        LD      HL,ST+O_CNAME
        LD      B,COURSE_NAME
        CALL    SPRN
        JP      ROWEND

; seat WIDX's row: its number, its name, the host, us
WSEAT:  LD      A,(WIDX)
        LD      B,A
        CALL    SEATAT
        PUSH    HL
        LD      A,S_FLAGS
        CALL    ADDHA
        LD      A,B
        ADD     A,RW_SEAT
        LD      D,A
        LD      E,0
        LD      A,B
        AND     3
        ADD     A,ST_SEAT
        LD      C,A
        LD      A,(HL)
        AND     SF_USED
        LD      A,0
        JP      NZ,WSE1
        LD      C,ST_DIM
        INC     A
WSE1:   PUSH    AF              ; (NZ: nobody's)
        LD      A,' '
        CALL    PUTC
        LD      A,B
        ADD     A,'1'
        CALL    PUTC
        LD      A,' '
        CALL    PUTC
        POP     AF
        POP     HL
        OR      A
        JP      NZ,ROWEND
        PUSH    BC
        LD      B,NAME_LEN
        CALL    SPRN
        POP     BC
        LD      A,13
        CALL    TABTO
        LD      A,(ST+O_HOST)
        CP      B
        LD      HL,SHOST
        CALL    Z,SPR
        LD      A,(MYSEAT)
        CP      B
        LD      HL,SYOU
        CALL    Z,SPR
        JP      ROWEND

; setting WIDX's row: its label, its value
WSET:   LD      A,(WIDX)
        ADD     A,RW_SET
        LD      D,A
        LD      B,ST_TEXT
        LD      A,(WIDX)
        ADD     A,L_SETS
        CALL    BARROW
        LD      A,3
        CALL    TABTO
        LD      A,(WIDX)
        LD      B,A             ; B: which
        CALL    CATLBL
        CALL    PRNM
        LD      A,16
        CALL    TABTO
        LD      A,B
        LD      HL,ST+O_SET
        CALL    ADDHA
        LD      A,(HL)
        CALL    CATVAL
        CALL    PRNM
        JP      ROWEND

; WESC: K0: a number being typed is dropped (NZ); else Z: the room is left.
WESC:   LD      A,(TYPEDN)
        OR      A
        RET     Z
        XOR     A
        LD      (TYPEDN),A
        CALL    WCRS
        LD      A,1
        OR      A
        RET

; CHGSEAT: sit down, or stand up and watch. The next STATE says if there was
; a seat.
CHGSEAT: LD     A,(MYSEAT)
        CP      NONE
        LD      A,0
        LD      B,ACT_SIT
        JP      Z,CHS1
        INC     A
        LD      B,ACT_LEAVE
CHS1:   LD      (WATCHING),A
        CALL    ACT0
        LD      A,UI_TICK
        JP      SNDQUE

; WFRAME: a frame of it.
WFRAME: LD      A,(EVKEY)
        CP      'W'
        JP      Z,CHGSEAT
        CP      'C'             ; (other colours)
        JP      NZ,WFRA
        CALL    NEXTCOL
        JP      WENTER
WFRA:   CALL    BARAT
        CP      L_YOU
        JP      NZ,WFR0
        LD      A,(EVDIR)
        AND     D_LEFT|D_RIGHT
        JP      NZ,CHGSEAT
WFR0:   CALL    HOST
        RET     NZ
        LD      A,(WASKED)      ; the host wants the list of courses
        OR      A
        JP      NZ,WFR1
        INC     A
        LD      (WASKED),A
        LD      HL,0
        CALL    NCRS
WFR1:   LD      A,(WPEND)       ; the page we stepped onto came?
        OR      A
        JP      Z,WFR3
        LD      B,A
        LD      A,(CN)
        CP      0FFH
        JP      Z,WFR3
        OR      A
        JP      Z,WFR2
        DEC     A               ; (back: its last; on: its first)
        DEC     B
        JP      NZ,WFR1A
        XOR     A
WFR1A:  CALL    CNUMAT
        CALL    PICK
WFR2:   XOR     A
        LD      (WPEND),A
WFR3:   LD      A,(EVKEY)
        SUB     '0'
        CP      10
        JP      NC,WFR5
        LD      C,A             ; a digit: the course's number, typed
        LD      HL,TYPEDN
        LD      A,(HL)
        CP      4
        RET     NC
        INC     (HL)
        OR      A
        LD      HL,0
        JP      Z,WFR4
        LD      HL,(TYPED)
WFR4:   ADD     HL,HL           ; ten times what there was, and it
        LD      D,H
        LD      E,L
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE
        LD      A,C
        CALL    ADDHA
        LD      (TYPED),HL
        XOR     A               ; (on the course's line)
        LD      (WCUR),A
        JP      WDRAW
WFR5:   LD      A,(TYPEDN)
        OR      A
        JP      Z,WFR7
        LD      A,(EVKEY)
        CP      K_BACK
        JP      NZ,WFR6
        LD      HL,TYPEDN       ; the last one rubbed out
        DEC     (HL)
        LD      HL,(TYPED)
        LD      DE,-10
        LD      BC,-1
WFR5A:  INC     BC
        ADD     HL,DE
        JP      C,WFR5A
        LD      H,B
        LD      L,C
        LD      (TYPED),HL
        JP      WCRS
WFR6:   CALL    GOKEY           ; it is picked
        JP      Z,WFR8
        LD      HL,(TYPED)
        CALL    PICK
        XOR     A
        LD      (TYPEDN),A
        JP      WCRS
WFR7:   CALL    GOKEY           ; the round begins
        JP      Z,WFR8
        LD      B,ACT_START
        CALL    ACT0
        LD      A,UI_GO
        JP      SNDQUE
WFR8:   LD      A,(EVDIR)
        LD      C,A
        LD      HL,WCUR
        AND     D_UP
        JP      Z,WFR9
        LD      A,(HL)
        OR      A
        RET     Z
        DEC     (HL)
        JP      WFCUR
WFR9:   LD      A,C
        AND     D_DOWN
        JP      Z,WFR10
        LD      A,(HL)
        CP      L_YOU
        RET     NC
        INC     (HL)
WFCUR:  XOR     A
        LD      (TYPEDN),A
        LD      A,UI_TICK
        CALL    SNDQUE
        JP      WDRAW
WFR10:  LD      A,C
        AND     D_LEFT|D_RIGHT
        RET     Z
        LD      A,(HL)
        OR      A
        JP      NZ,WFSET
        LD      A,C             ; the course next to ours in the list
        AND     D_RIGHT
        CALL    NEIGHB

; PICK: the host picks course HL (0: nothing).
PICK:   LD      A,H
        OR      L
        RET     Z
        LD      (AARG),HL
        LD      BC,ACT_COURSE*256+2
WFACT:  CALL    ACTQ
        LD      A,UI_TICK
        JP      SNDQUE
WFSET:  DEC     A               ; a setting: its next choice, or the one before
        LD      (AARG),A
        PUSH    BC
        CALL    CATCNT
        POP     BC
        LD      B,A             ; B: how many it has
        LD      A,(AARG)
        LD      HL,ST+O_SET
        CALL    ADDHA
        LD      A,C
        AND     D_RIGHT
        LD      A,(HL)
        JP      Z,WFS1
        INC     A
        CP      B
        JP      C,WFS2
        XOR     A
        JP      WFS2
WFS1:   OR      A
        JP      NZ,WFS1A
        LD      A,B
WFS1A:  DEC     A
WFS2:   LD      (AARG+1),A
        LD      BC,ACT_SET*256+2
        JP      WFACT

; CNUMAT: HL = the number of the page's course A.
CNUMAT: ADD     A,A
        LD      HL,CNUM
        CALL    ADDHA
        JP      WORDAT
; NEIGHB: the course after ours (A not 0) or before it, by its number: HL,
; 0 if it is not known (yet): the next page is asked for, then it is picked.
NEIGHB: LD      (WDIR),A
        LD      A,(CN)
        LD      B,A
        INC     A
        JP      Z,NBNONE
        DEC     A
        JP      Z,NBNONE
        LD      C,0             ; C: where ours is in the page
NB1:    LD      A,C
        CALL    CNUMAT
        EX      DE,HL
        LD      HL,(ST+O_COURSE)
        CALL    CMPHD
        JP      Z,NB2
        INC     C
        LD      A,C
        CP      B
        JP      C,NB1
        LD      HL,(CNUM)       ; not on it: its first
        RET
NB2:    LD      A,(WDIR)
        OR      A
        JP      Z,NB4
        LD      A,C
        INC     A
        CP      B
        JP      C,CNUMAT
        LD      HL,(CFIRST)     ; the page after, if there is one
        LD      A,B
        CALL    ADDHA
        EX      DE,HL
        LD      HL,(CTOTAL)
        EX      DE,HL
        CALL    CMPHD
        JP      NC,NBNONE
        LD      A,1
NB3:    LD      (WPEND),A
        CALL    NCRS
NBNONE: LD      HL,0
        RET
NB4:    LD      A,C
        OR      A
        JP      Z,NB5
        DEC     A
        JP      CNUMAT
NB5:    LD      HL,(CFIRST)     ; the page before
        LD      A,H
        OR      L
        JP      Z,NBNONE
        LD      DE,CRS_PAGE
        CALL    SUBHD
        JP      NC,NB6
        LD      HL,0
NB6:    LD      A,2
        JP      NB3

SROOM:  DB      " FUJINET GOLF: ROOM ",0
SCOURSE: DB     "COURSE ",0
STAKE:  DB      "_   (EOL)",0
SBY:    DB      "        BY ",0
SCOMMA: DB      ", ",0
SHOLES: DB      " HOLES, PAR ",0
SHOST:  DB      "HOST ",0
SYOU:   DB      "(YOU)",0
SYPLAY: DB      "YOU: PLAYING   LEFT/RIGHT OR W: WATCH",0
SYWATCH: DB     "YOU: WATCHING   LEFT/RIGHT OR W: PLAY",0
SHHOST: DB      " SPACE: PLAY   ARROWS: CHANGE   0-9: COURSE",0
SHWAT:  DB      " K0: LEAVE",0
SHWAIT: DB      " WAITING FOR THE HOST.   K0: LEAVE",0

        SECTION bss_user
WCUR:   DEFS    1               ; the host's line
WIDX:   DEFS    1
WDIR:   DEFS    1
WASKED: DEFS    1               ; the list of courses has been asked for
WPEND:  DEFS    1               ; a page of it is waited for: 1 after, 2 before
TYPEDN: DEFS    1               ; the digits typed
TYPED:  DEFS    2               ;  and the number they are
        SECTION code_user
