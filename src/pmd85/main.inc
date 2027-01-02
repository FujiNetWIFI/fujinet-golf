; main.inc -- who we are, which room, and in it the screen the server's STATE
; wants: the waiting room, the hole, the scorecard (src/main.c's).

JOIN_WAIT EQU   15              ; seconds for the first STATE before giving up
S_NONE  EQU     0
S_WAIT  EQU     1
S_PLAY  EQU     2
S_CARD  EQU     3

START:  CALL    VBEGIN
        LD      HL,SCONN
        LD      DE,SNONE
        CALL    MSGUP
        CALL    AKLOAD
        IF      ROOMB           ; (the rig's: straight into a room)
        LD      DE,SRVTBL
        LD      HL,DEVROOM
        CALL    SPSTR
        LD      DE,MYNAME
        LD      HL,SRIG
        CALL    SPSTR
        LD      A,WATCHB
        LD      (WATCHING),A
        LD      A,1
        LD      (ASKED),A
        JP      ROOM
SRIG:   DB      "PMD",0
        ENDIF
        LD      A,(MYNAME)
        LD      HL,SRVTBL
        OR      A
        JP      Z,STA1
        LD      A,(HL)
        OR      A
        JP      NZ,TOP
STA1:   CALL    TITLE
        LD      A,(MYNAME)
        OR      A
        JP      NZ,TOP
        CALL    NAMEIN
        CALL    SAVENM

; ---- the rooms ------------------------------------------------------------------------
TOP:    LD      A,(SRVTBL)
        OR      A
        JP      NZ,ROOM
        CALL    CONN
        OR      A
        JP      Z,TOPNA
        CALL    NINIT
        CALL    TLSTART
TOPL:   CALL    FRAME
        CALL    NSTEP
        LD      A,(NEVT)
        AND     EV_LOST
        JP      NZ,TOPLOST
        CALL    TLTICK
        OR      A
        JP      Z,TOPL
        DEC     A
        JP      Z,TOPR
        DEC     A
        JP      Z,TOPNA
TOPT:   CALL    SCLOSE
        CALL    TITLE
        JP      TOP
TOPLOST: LD     A,(LUP)         ; the link went with the list up: the title, no
        OR      A               ;  words about it (as src/menus.c)
        JP      NZ,TOPT
        JP      TOPNA
TOPR:   CALL    SCLOSE
        JP      ROOM
TOPNA:  CALL    SCLOSE
        LD      HL,SNOANS
        LD      DE,SFROM
        CALL    MSGKEY
        CALL    TITLE
        JP      TOP

; ---- in a room ----------------------------------------------------------------------------
ROOM:   LD      A,(ASKED)       ; PLAY or WATCH: once for a room, not again for a
        OR      A               ;  link that dropped
        JP      NZ,ROOM1
        CALL    ASKPL
        LD      (ASKED),A
        OR      A
        JP      NZ,ROOM1
        CALL    CLRROOM
        JP      TOP
ROOM1:  CALL    JOIN
        OR      A
        JP      Z,TNOANS
        CALL    NINIT
        CALL    NHELLO
        XOR     A
        LD      (SHOWN),A
        LD      (CATOK),A
        LD      (DTHELD),A
        LD      HL,(_pmd_frames)
        LD      (JOINT),HL
MAINLP: CALL    FRAME
        LD      A,(SHOWN)       ; while the gauge moves, the link waits
        CP      S_PLAY
        JP      NZ,ML1
        LD      A,(PMODE)
        CP      P_UP
        JP      Z,ML0
        CP      P_DOWN
        JP      NZ,ML1
ML0:    LD      HL,DTHELD       ; (its clocks go on after)
        CALL    TUP
        XOR     A
        LD      (NEVT),A
        CALL    PFRAME
        JP      MAINLP
ML1:    LD      HL,DTHELD
        LD      A,(HL)
        LD      (HL),0
        LD      HL,DT
        PUSH    HL
        LD      B,(HL)
        PUSH    BC
        ADD     A,(HL)
        JP      NC,ML2
        LD      A,255
ML2:    LD      (HL),A
        CALL    NSTEP
        POP     BC
        POP     HL
        LD      (HL),B
        LD      A,(NEVT)
        LD      B,A
        AND     EV_ERROR
        JP      NZ,TERR
        LD      A,B
        AND     EV_LOST
        JP      NZ,TLOST
        LD      A,(EVKEY)       ; K0: out of a thing on the screen, else out of
        CP      K_ESC           ;  the room
        JP      NZ,ML5
        LD      A,K_NONE
        LD      (EVKEY),A
        LD      A,(SHOWN)
        CP      S_PLAY
        JP      NZ,ML3
        CALL    PESC
        JP      NZ,ML5
        JP      TLEAVE
ML3:    CP      S_WAIT
        JP      NZ,TLEAVE
        CALL    WESC
        JP      Z,TLEAVE
ML5:    LD      A,(NLINK)
        AND     NL_HEARD
        JP      Z,ML6
        LD      A,(CATOK)       ; the words first
        OR      A
        CALL    Z,CATCHK
        LD      A,(CATOK)
        OR      A
        JP      NZ,ML7
ML6:    LD      HL,(JOINT)      ; nothing to show yet
        EX      DE,HL
        LD      HL,(_pmd_frames)
        CALL    SUBHD
        LD      DE,JOIN_WAIT*50
        CALL    CMPHD
        JP      NC,TNOANS
        JP      MAINLP
ML7:    LD      A,(ST+O_PHASE)  ; the screen the phase wants
        LD      B,S_WAIT
        OR      A
        JP      Z,ML8
        LD      B,S_PLAY
        CP      PH_PLAY
        JP      Z,ML8
        LD      B,S_CARD
ML8:    LD      C,A
        LD      A,(SHOWN)
        CP      B
        JP      NZ,ML9
        CP      S_CARD          ; (the round's scorecard after a hole's)
        JP      NZ,ML10
        LD      A,(SHPHASE)
        CP      C
        JP      Z,ML10
ML9:    LD      A,B             ; another screen
        LD      (SHOWN),A
        LD      A,C
        LD      (SHPHASE),A
        XOR     A
        LD      (PLAYING),A
        LD      HL,SCRENT
        CALL    SCRCALL
        JP      ML11
ML10:   LD      HL,SCRST        ; the same one: a new STATE on it
        LD      A,(NEVT)
        AND     EV_STATE
        CALL    NZ,SCRCALL
ML11:   LD      HL,SCRTXT
        LD      A,(NEVT)
        AND     EV_TEXT
        CALL    NZ,SCRCALL
        LD      HL,SCRFR
        CALL    SCRCALL
        JP      MAINLP

; SCRCALL: of the table at HL, what is the screen SHOWN's.
SCRCALL: LD     A,(SHOWN)
        DEC     A
        ADD     A,A
        CALL    ADDHA
        CALL    WORDAT
        JP      (HL)
SCRENT: DW      WENTER,PENTER,CENTER
SCRST:  DW      WDRAW,PSTATE,CDRAW
SCRTXT: DW      WTEXT,PTEXTEV,CTEXT
SCRFR:  DW      WFRAME,PFRAME,CFRAME

; ---- out of it ------------------------------------------------------------------------------
TERR:   CALL    SCLOSE
        LD      A,(NERR)
        LD      DE,SUPDATE
        CP      ERR_VERSION
        JP      Z,TER1
        LD      DE,SFULL
        CP      ERR_FULL
        JP      Z,TER1
        LD      DE,SNOTSRV
        CP      ERR_CAPS
        JP      Z,TER1
        LD      DE,SNOROOM
TER1:   LD      HL,SSAIDNO
        JP      TFAIL
; the link went: joined again, the room kept
TLOST:  CALL    SCLOSE
        LD      HL,SLOST
        LD      DE,SAGAIN
        CALL    MSGFOR
        JP      TOP
TNOANS: CALL    SCLOSE
        LD      HL,SNOANS
        LD      DE,SFROM
TFAIL:  CALL    MSGKEY
TFORGET: XOR    A
        LD      (ASKED),A
        CALL    CLRROOM
        JP      TOP
; we leave: the seat given up
TLEAVE: LD      B,ACT_LEAVE
        CALL    ACT0
        CALL    NBYE
        CALL    NFLUSH
        CALL    SCLOSE
        JP      TFORGET

        SECTION bss_user
ASKED:  DEFS    1               ; PLAY or WATCH is answered
SHOWN:  DEFS    1               ; the screen that is up (S_*),
SHPHASE: DEFS   1               ;  and the phase it was drawn for
JOINT:  DEFS    2
DTHELD: DEFS    1               ; frames the link has not been told of
        SECTION code_user
