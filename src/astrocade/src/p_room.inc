; p_room.inc -- the waiting room: who is here, the course, the host's
; settings, on a screen of words. (src/room.c's, by way of
; src/coleco/room.asm, for 40 columns and 13 rows.)
;
;   row 0      the room
;   rows 1-2   the course (the host's cursor may be on it), its author,
;              holes and par
;   rows 3-10  a seat a row on the left, in its colour; a setting a row on
;              the right, its value at the row's end
;   row 11     YOU: PLAYING or WATCHING, the switch, and what to do
;   row 12     who is watching; with nobody, more of what to do
;
; Left and right on row 11 stand up to watch, or sit down: the host's cursor
; goes down to it after the settings, everybody else's is always on it.
;
; The host: up and down move the cursor, left and right change what it is
; on (the course: the list's next, or the one before), the keypad's digits
; type a course's number, FIRE or = takes it, or starts the round.

        JP      WENTER          ; E_ENTER
        JP      WDRAW           ; E_STATE
        JP      WFRAME          ; E_TICK
        JP      WESC            ; E_EXTRA: C: A = 1 if it closed something
        JP      WTEXT           ; E_TEXT

WCUR    EQU     MSEL            ; the host's line: 0 the course, 1-8 a setting, 9 YOU
WASKED  EQU     MVIEW           ; the list of courses has been asked for
ROW_CRS EQU     1
ROW_SEAT EQU    3
ROW_HELP EQU    11
COL_SET EQU     20
L_YOU   EQU     1+N_SETTINGS
NLINES  EQU     2+N_SETTINGS
NUMBUF2 EQU     WORK+20
NUMVAL2 EQU     WORK+28

; HOST: Z if we are the host.
HOST:   LD      A,(MYSEAT)
        CP      NONE
        JR      Z,HST1
        LD      B,A
        LD      A,(ST+O_HOST)
        CP      B
        RET
HST1:   OR      A               ; (NZ)
        RET

WENTER: LD      HL,B_ROOM
        CALL    TEXTSCR
        LD      HL,FLAGS
        SET     7,(HL)          ; FL_LIST
        LD      HL,SROOM
        LD      DE,0*256+1
        LD      C,3*4+0
        CALL    TXTAT
        LD      HL,SRVTBL
        LD      DE,0*256+20
        LD      C,2*4+0
        CALL    TXTAT
        XOR     A
        LD      (WCUR),A
        LD      (MTYPEDN),A
        LD      (MPEND),A
        LD      (WASKED),A
        ; fall into WDRAW

; WDRAW: the room as the STATE has it.
WDRAW:  CALL    WCRS
        LD      HL,SBY          ; its author, holes and par
        LD      DE,(ROW_CRS+1)*TXH*256+2
        LD      C,2*4+0
        CALL    TXTAT
        LD      HL,ST+O_CAUTHOR
        LD      DE,(ROW_CRS+1)*TXH*256+5
        LD      C,3*4+0
        LD      B,AUTHOR_LEN+2
        CALL    TXTN
        LD      A,(ST+O_CHOLES)
        LD      B,2
        LD      DE,(ROW_CRS+1)*TXH*256+16
        LD      C,3*4+0
        CALL    NUMAT
        LD      HL,SHOLES
        LD      DE,(ROW_CRS+1)*TXH*256+19
        LD      C,2*4+0
        CALL    TXTAT
        LD      A,(ST+O_CPAR)
        LD      B,3
        LD      DE,(ROW_CRS+1)*TXH*256+29
        LD      C,3*4+0
        CALL    NUMAT
        XOR     A               ; the seats
WDR1:   LD      (TMP0),A
        CALL    WSEAT
        LD      A,(TMP0)
        INC     A
        CP      SEATS
        JR      C,WDR1
        XOR     A               ; the settings
WDR2:   LD      (TMP0),A
        CALL    WSET
        LD      A,(TMP0)
        INC     A
        CP      N_SETTINGS
        JR      C,WDR2
        CALL    WCURS
        LD      D,ROW_HELP*TXH  ; are we playing or watching, and how to change
        LD      C,TXH
        CALL    CLRLN
        LD      A,(MYSEAT)
        CP      NONE
        LD      HL,SYPL
        LD      DE,SGWA
        JR      NZ,WDR3
        LD      HL,SYWA
        LD      DE,SGPL
WDR3:   PUSH    DE
        LD      DE,ROW_HELP*TXH*256+2
        LD      C,2*4+0
        CALL    TXTAT
        LD      A,86H           ; the handle's left and right
        LD      DE,ROW_HELP*TXH*256+17
        LD      C,1*4+0
        CALL    CHRAT
        LD      A,82H
        LD      DE,ROW_HELP*TXH*256+18
        LD      C,1*4+0
        CALL    CHRAT
        POP     HL
        LD      DE,ROW_HELP*TXH*256+19
        LD      C,1*4+0
        CALL    TXTAT
        CALL    HOST
        LD      HL,SFPLAY
        JR      Z,WDR4
        LD      HL,SCLV
WDR4:   LD      DE,ROW_HELP*TXH*256+29
        LD      C,3*4+0
        CALL    TXTAT
        ; fall into WTEXT

; WTEXT: row 12: who is watching; with nobody, more help.
WTEXT:  LD      D,(ROW_HELP+1)*TXH
        LD      C,TXH
        CALL    CLRLN
        LD      HL,WORK         ; WATCHW, unpacked
        LD      C,0             ; C: the bit
        LD      B,TEXT_W
        LD      E,0             ; E: any letter at all
WTX1:   PUSH    BC
        LD      B,6
        LD      D,0             ; D: the letter's bits
WTX2:   PUSH    HL
        LD      A,C
        RRCA
        RRCA
        RRCA
        AND     1FH
        ADD     A,WATCHW AND 0FFH
        LD      L,A
        LD      A,WATCHW/256
        ADC     A,0
        LD      H,A
        LD      A,C
        AND     7
        LD      L,(HL)
        INC     A
WTX3:   SLA     L               ; the byte's bit (C and 7) into carry
        DEC     A
        JR      NZ,WTX3
        RL      D
        POP     HL
        INC     C
        DJNZ    WTX2
        LD      A,D
        OR      E
        LD      E,A
        LD      A,D
        ADD     A,20H
        LD      (HL),A
        INC     HL
        LD      A,C
        POP     BC
        LD      C,A
        DJNZ    WTX1
        LD      (HL),0
        LD      A,E
        OR      A
        JR      Z,WTX4
        LD      HL,WORK
        LD      DE,(ROW_HELP+1)*TXH*256+0
        LD      C,3*4+0
        JP      TXTAT
WTX4:   CALL    HOST
        LD      HL,SHELP2
        JR      Z,WTX5
        LD      A,(MYSEAT)
        CP      NONE
        RET     Z
        LD      HL,SWAITH
WTX5:   LD      D,(ROW_HELP+1)*TXH
        LD      C,3*4+0
        JP      CENTRE

; WCRS: the course's line: its number and name, or the number being typed.
WCRS:   LD      HL,SCOURSE
        LD      DE,ROW_CRS*TXH*256+2
        LD      C,2*4+0
        CALL    TXTAT
        LD      A,(MTYPEDN)
        OR      A
        JR      Z,WCR1
        LD      HL,(MTYPED)
        CALL    N16
        CALL    STRLEN          ; (the number, then the mark where the next digit goes)
        LD      E,A
        LD      D,0
        ADD     HL,DE
        LD      (HL),'_'
        INC     HL
        LD      (HL),D
        LD      HL,NUMBUF2
        LD      DE,ROW_CRS*TXH*256+9
        LD      C,3*4+0
        LD      B,7
        CALL    TXTN
        LD      HL,STYPING
        LD      DE,ROW_CRS*TXH*256+16
        LD      C,1*4+0
        LD      B,24
        JP      TXTN
WCR1:   LD      HL,(ST+O_COURSE)
        CALL    N16
        LD      DE,ROW_CRS*TXH*256+9
        LD      C,3*4+0
        LD      B,6
        CALL    TXTN
        LD      HL,ST+O_CNAME   ; (sixteen letters, and no NUL after them if it has them all)
        LD      DE,WORK
        LD      BC,COURSE_NAME
        LDIR
        XOR     A
        LD      (DE),A
        LD      HL,WORK
        LD      DE,ROW_CRS*TXH*256+15
        LD      C,3*4+0
        LD      B,25
        JP      TXTN
; N16: HL in decimal at NUMBUF2 (HL = it).
N16:    LD      (NUMVAL2),HL
        LD      HL,0
        LD      (NUMVAL2+2),HL
        LD      HL,NUMVAL2
        LD      DE,NUMBUF2
        CALL    NUM32
        LD      HL,NUMBUF2
        RET

; WSEAT: seat TMP0's row: its number, its name, the host, us; all in the
; seat's colour (the left's one ink).
WSEAT:  LD      A,(TMP0)
        ADD     A,ROW_SEAT
        CALL    ROWLN
        LD      E,0
        LD      A,(TMP0)
        ADD     A,'1'
        LD      C,1*4+0
        PUSH    DE
        CALL    CHRAT
        POP     DE
        LD      A,(TMP0)
        CALL    SEATR
        PUSH    HL
        POP     IX
        LD      A,(IX+S_FLAGS)
        AND     SF_USED
        JR      NZ,WSE1
        LD      HL,SNONE2       ; nobody: blank
        LD      E,2
        LD      C,1*4+0
        LD      B,17
        JP      TXTN
WSE1:   PUSH    DE
        PUSH    IX              ; its name (eight letters, and no NUL after them if
        POP     HL              ;  it has them all)
        LD      DE,WORK
        LD      BC,NAME_LEN
        LDIR
        XOR     A
        LD      (DE),A
        POP     DE
        LD      HL,WORK
        LD      E,2
        LD      C,1*4+0
        LD      B,NAME_LEN+1
        PUSH    DE
        CALL    TXTN
        POP     DE
        LD      HL,SNONE2
        LD      A,(ST+O_HOST)
        LD      B,A
        LD      A,(TMP0)
        CP      B
        JR      NZ,WSE2
        LD      HL,SHOST
WSE2:   LD      E,11
        LD      C,1*4+0
        LD      B,5
        PUSH    DE
        CALL    TXTN
        POP     DE
        LD      HL,SNONE2
        LD      A,(MYSEAT)
        LD      B,A
        LD      A,(TMP0)
        CP      B
        JR      NZ,WSE3
        LD      HL,SYOU
WSE3:   LD      E,16
        LD      C,1*4+0
        LD      B,3
        JP      TXTN
; SEATR: HL = seat A's record.
SEATR:  LD      L,A
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      BC,ST+O_SEATS
        ADD     HL,BC
        RET
; ROWLN: D = text row A's line (6 A). Clobbers A.
ROWLN:  ADD     A,A
        LD      D,A
        ADD     A,A
        ADD     A,D
        LD      D,A
        RET

; WSET: setting TMP0's row: its label, and its value at the row's end.
WSET:   LD      A,(TMP0)
        ADD     A,ROW_SEAT
        CALL    ROWLN
        PUSH    DE
        LD      A,(TMP0)
        LD      C,A
        LD      B,CL_SETL
        GOPAGE  PG_CAT,E_CSTR
        POP     DE
        LD      HL,WORK
        LD      E,COL_SET+1
        LD      C,3*4+0
        LD      B,TCOLS-COL_SET-1
        PUSH    DE
        CALL    TXTN
        LD      A,(TMP0)        ; its value
        LD      E,A
        LD      D,0
        LD      HL,ST+O_SET
        ADD     HL,DE
        LD      C,(HL)
        LD      A,(TMP0)
        LD      D,A
        LD      B,CL_SETV
        GOPAGE  PG_CAT,E_CSTR
        POP     DE
        LD      B,A
        LD      A,TCOLS
        SUB     B
        LD      E,A
        LD      HL,WORK
        LD      C,2*4+0
        JP      TXTAT

; WCURS: the host's cursor: a mark before the line it is on.
WCURS:  CALL    HOST
        LD      A,L_YOU         ; (anybody else's is always on YOU)
        JR      NZ,WCS0
        LD      A,(WCUR)
WCS0:   LD      (TMP1),A
        CP      L_YOU
        LD      A,' '
        JR      NZ,WCS0A
        LD      A,'>'
WCS0A:  LD      DE,ROW_HELP*TXH*256+0
        LD      C,1*4+0
        CALL    CHRAT
        LD      A,(TMP1)        ; the course's line
        OR      A
        LD      A,' '
        JR      NZ,WCS1
        LD      A,'>'
WCS1:   LD      DE,ROW_CRS*TXH*256+0
        LD      C,1*4+0
        CALL    CHRAT
        LD      C,0             ; the settings'
WCS2:   PUSH    BC
        LD      A,C
        ADD     A,ROW_SEAT
        CALL    ROWLN
        LD      E,COL_SET
        LD      A,(TMP1)
        DEC     A
        CP      C
        LD      A,' '
        JR      NZ,WCS3
        LD      A,'>'
WCS3:   LD      C,1*4+0
        CALL    CHRAT
        POP     BC
        INC     C
        LD      A,C
        CP      N_SETTINGS
        JR      NZ,WCS2
        RET

; WESC: C: a number being typed is dropped (A = 1); else 0: the room is left.
WESC:   LD      A,(MTYPEDN)
        OR      A
        RET     Z
        XOR     A
        LD      (MTYPEDN),A
        CALL    WCRS
        LD      A,1
        RET

; NEIGHB: the course next to ours in the list: A = 1 the next, 0 the one
; before. HL = its number, or 0: not known (yet).
NEIGHB: LD      (TMP1),A
        LD      A,(CN)
        CP      0FFH
        JP      Z,NBNONE
        OR      A
        JP      Z,NBNONE
        LD      B,A             ; where ours is in the page
        LD      C,0
        LD      HL,CNUM
NB1:    LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        PUSH    HL
        LD      HL,(ST+O_COURSE)
        OR      A
        SBC     HL,DE
        POP     HL
        JR      Z,NB2
        INC     C
        DJNZ    NB1
        LD      HL,(CNUM)       ; not on this page: its first
        RET
NB2:    LD      A,(TMP1)
        OR      A
        JR      Z,NBBACK
        LD      A,(CN)          ; the next: on the page?
        LD      B,A
        LD      A,C
        INC     A
        CP      B
        JR      NC,NBPAGE
NBAT:   ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,CNUM
        ADD     HL,DE
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        RET
NBPAGE: LD      HL,(CFIRST)     ; the next page, if there is one
        LD      A,(CN)
        LD      E,A
        LD      D,0
        ADD     HL,DE
        LD      DE,(CTOTAL)
        OR      A
        SBC     HL,DE
        JR      NC,NBNONE
        LD      HL,(CFIRST)
        LD      DE,CRS_PAGE
        ADD     HL,DE
        EX      DE,HL
        GOPAGE  PG_NET,E_CRS
        LD      A,1
        LD      (MPEND),A
        JR      NBNONE
NBBACK: LD      A,C
        OR      A
        JR      Z,NBPREV
        DEC     A
        JR      NBAT
NBPREV: LD      HL,(CFIRST)     ; the page before, if there is one
        LD      A,H
        OR      L
        JR      Z,NBNONE
        LD      DE,0-CRS_PAGE
        ADD     HL,DE
        JR      C,NBP1
        LD      HL,0
NBP1:   EX      DE,HL
        GOPAGE  PG_NET,E_CRS
        LD      A,2
        LD      (MPEND),A
NBNONE: LD      HL,0
        RET

; PICK: the host picks course HL (0: nothing).
PICK:   LD      A,H
        OR      L
        RET     Z
        LD      (AARG),HL
        LD      BC,ACT_COURSE*256+2
        CALL    ACTQ
        SND     UI_TICK
        RET

WFRAME: CALL    HOST
        JR      Z,WFR0
        LD      A,(PRVDIR)      ; not the host: left and right change PLAY or WATCH
        CPL
        LD      C,A
        LD      A,(INDIR)
        AND     C
        AND     D_LEFT|D_RIGHT
        RET     Z
        JP      CHGSEAT
WFR0:
        LD      A,(WASKED)      ; the host wants the list of courses
        OR      A
        JR      NZ,WFR1
        INC     A
        LD      (WASKED),A
        LD      DE,0
        GOPAGE  PG_NET,E_CRS
WFR1:   LD      A,(MPEND)       ; the page we stepped onto came
        OR      A
        JR      Z,WFR2
        LD      A,(CN)
        CP      0FFH
        JR      Z,WFR2
        OR      A
        JR      Z,WFR1A
        LD      B,A
        LD      A,(MPEND)
        DEC     A
        LD      A,0
        JR      Z,WFR1B         ; (stepped forward: its first)
        LD      A,B
        DEC     A               ; (back: its last)
WFR1B:  ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,CNUM
        ADD     HL,DE
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        CALL    PICK
WFR1A:  XOR     A
        LD      (MPEND),A
WFR2:   LD      A,(EVKEY)
        CP      10
        JR      NC,WFR3
        LD      C,A             ; a digit: the course's number, typed
        LD      A,(MTYPEDN)
        CP      4
        RET     NC
        OR      A
        LD      HL,0
        JR      Z,WFR2A
        LD      HL,(MTYPED)
        ADD     HL,HL           ; x10
        LD      D,H
        LD      E,L
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE
WFR2A:  LD      B,0
        ADD     HL,BC
        LD      (MTYPED),HL
        LD      HL,MTYPEDN
        INC     (HL)
        XOR     A
        LD      (WCUR),A
        CALL    WCURS
        JP      WCRS
WFR3:   CP      K_ENT
        JR      Z,WFGO
        LD      A,(EVBTN)
        OR      A
        JR      Z,WFR4
WFGO:   LD      A,(MTYPEDN)     ; the number typed is picked; else the round starts
        OR      A
        JR      Z,WFSTART
        LD      HL,(MTYPED)
        CALL    PICK
        XOR     A
        LD      (MTYPEDN),A
        JP      WCRS
WFSTART: LD     BC,ACT_START*256
        CALL    ACTQ
        SND     UI_GO
        RET
WFR4:   LD      A,(PRVDIR)      ; (a push: this frame's, not the last's)
        CPL
        LD      C,A
        LD      A,(INDIR)
        AND     C
        LD      C,A
        AND     D_UP
        JR      Z,WFR5
        LD      A,(WCUR)
        OR      A
        RET     Z
        DEC     A
        JR      WFCUR
WFR5:   LD      A,C
        AND     D_DOWN
        JR      Z,WFR6
        LD      A,(WCUR)
        INC     A
        CP      NLINES
        RET     NC
WFCUR:  LD      (WCUR),A
        LD      A,(MTYPEDN)
        OR      A
        JR      Z,WFC1
        XOR     A
        LD      (MTYPEDN),A
        CALL    WCRS
WFC1:   SND     UI_TICK
        JP      WCURS
WFR6:   LD      A,C
        AND     D_LEFT|D_RIGHT
        RET     Z
        LD      A,(WCUR)
        CP      L_YOU
        JP      Z,CHGSEAT
        OR      A
        JR      NZ,WFSET
        LD      A,C             ; the course line: the list's next or the one before
        AND     D_RIGHT
        JR      Z,WFR6A
        LD      A,1
WFR6A:  CALL    NEIGHB
        JP      PICK
WFSET:  DEC     A               ; a setting: its next choice, or the one before
        LD      (AARG),A
        LD      E,A
        LD      D,0
        LD      HL,ST+O_SET
        ADD     HL,DE
        LD      A,(HL)
        LD      (TMP0),A        ; TMP0: its value now
        PUSH    BC
        LD      A,(AARG)
        LD      C,A
        LD      B,2
        GOPAGE  PG_CAT,E_CNUM
        POP     BC
        LD      E,A             ; E: how many choices
        LD      A,(TMP0)
        LD      B,A
        LD      A,C
        AND     D_RIGHT
        JR      Z,WFDN
        LD      A,B
        INC     A
        CP      E
        JR      C,WFPUT
        XOR     A
        JR      WFPUT
WFDN:   LD      A,B
        OR      A
        JR      NZ,WFDN1
        LD      A,E
WFDN1:  DEC     A
WFPUT:  LD      (AARG+1),A
        LD      BC,ACT_SET*256+2
        CALL    ACTQ
        SND     UI_TICK
        RET

SROOM:  DB      "FUJINET GOLF: ROOM",0
SCOURSE: DB     "COURSE",0
STYPING: DB     "(= TAKES IT, C DROPS IT)",0
SBY:    DB      "BY",0
SHOLES: DB      "HOLES, PAR",0
SHOST:  DB      "HOST",0
SYOU:   DB      "YOU",0
SNONE2: DB      0
SYPL:   DB      "YOU: PLAYING",0
SYWA:   DB      "YOU: WATCHING",0
SGWA:   DB      ": WATCH",0
SGPL:   DB      ": PLAY",0
SFPLAY: DB      "FIRE: PLAY",0
SCLV:   DB      "C: LEAVE",0
SHELP2: DB      "HANDLE: CHANGE   0-9: A COURSE NUMBER",0
SWAITH: DB      "WAIT FOR THE HOST",0
