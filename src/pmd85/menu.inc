; menu.inc -- the title, the name, the list of rooms, and PLAY or WATCH
; (src/menus.c's).

; WSCR: a screen of words, empty. The picture is not on the screen.
WSCR:   XOR     A
        LD      (PICUP),A
        LD      (VWHOLE),A
        JP      CLRSCR

; NEXTCOL: the next colour mode, and kept in the appkey. (What is on the
; screen is to be drawn again.)
NEXTCOL: LD     A,(CMODE)
        INC     A
        CP      NMODES
        JP      C,NXC1
        XOR     A
NXC1:   CALL    VMODE
        JP      SAVEPF

; ---- the title --------------------------------------------------------------------
TITLE:  CALL    TUNEON
TTL0:   CALL    WSCR
        LD      HL,TITLET
TTL1:   LD      A,(HL)          ; a row: where, its style, its words
        INC     HL
        CP      0FFH
        JP      Z,TTL2
        LD      D,A
        LD      C,(HL)
        INC     HL
        PUSH    HL
        CALL    CENTRE
        POP     HL
TTL1A:  LD      A,(HL)          ; (past them)
        INC     HL
        OR      A
        JP      NZ,TTL1A
        JP      TTL1
TTL2:   LD      A,(CMODE)       ; the colours there are
        LD      HL,SCOL0
        OR      A
        JP      Z,TTL3
        LD      HL,SCOL1
        DEC     A
        JP      Z,TTL3
        LD      HL,SCOL2
TTL3:   LD      D,17
        LD      C,ST_HI
        CALL    CENTRE
TTL3A:  LD      A,(SNDDEV)      ; and the sound
        LD      HL,SSND0
        OR      A
        JP      Z,TTL3B
        LD      HL,SSND1
        DEC     A
        JP      Z,TTL3B
        LD      HL,SSND2
TTL3B:  LD      D,20
        LD      C,ST_HI
        CALL    CENTRE
TTL4:   CALL    FRAME
        LD      A,(EVKEY)
        CP      'C'
        JP      Z,TTL5
        CP      'S'
        JP      Z,TTL6
        CALL    GOKEY
        JP      Z,TTL4
        CALL    TUNEOFF
        LD      A,UI_GO
        JP      SNDQUE
TTL5:   CALL    NEXTCOL
        JP      TTL0
TTL6:   CALL    NEXTSND
        CALL    SAVEPF
        JP      TTL3A

TITLET: DB      3,ST_HEAD,"F U J I N E T   G O L F",0
        DB      5,ST_HI,"EIGHT PLAYERS, ANY MACHINE",0
        DB      9,ST_TEXT,"PICK A CLUB, FIND YOUR LINE,",0
        DB      10,ST_TEXT,"AND MIND THE WATER.",0
        DB      13,ST_TEXT,"COURSES BY EVERYONE: BUILD YOUR OWN",0
        DB      14,ST_TEXT,"IN THE COURSE EDITOR.",0
        DB      18,ST_TEXT,"C: OTHER COLOURS",0
        DB      21,ST_TEXT,"S: OTHER SOUND",0
        DB      23,ST_HEAD,"PRESS SPACE OR SHIFT",0
        DB      0FFH
SCOL0:  DB      "ONE COLOUR, FULL AND HALF BRIGHT",0
SCOL1:  DB      "RGBM COLOURS",0
SCOL2:  DB      "COLORACE COLOURS",0
SSND0:  DB      "  SOUND: THE BEEPER  ",0
SSND1:  DB      "  SOUND: THE MIF 85  ",0
SSND2:  DB      "     NO SOUND        ",0

; ---- the name ---------------------------------------------------------------------
; NAMEIN: MYNAME typed: up to eight letters and digits, then EOL.
NAMEIN: CALL    WSCR
        LD      HL,SWHAT
        LD      DE,8*256
        LD      C,ST_HEAD
        CALL    CENTRE
        LD      HL,STYPE
        LD      D,16
        LD      C,ST_TEXT
        CALL    CENTRE
NMI1:   LD      HL,MYNAME       ; the name, and a mark after it
        LD      DE,11*256+20
        LD      C,ST_HI
        CALL    SPR
        LD      A,'_'
        CALL    PUTC
        LD      A,30
        CALL    TABTO
NMI2:   CALL    FRAME
        LD      HL,MYNAME       ; HL: its end, B: its length
        LD      B,0
NMI3:   LD      A,(HL)
        OR      A
        JP      Z,NMI4
        INC     HL
        INC     B
        JP      NMI3
NMI4:   LD      A,(EVKEY)
        CP      K_NONE
        JP      Z,NMI2
        CP      K_ENT
        JP      Z,NMI6
        CP      K_BACK
        JP      Z,NMI5
        PUSH    BC
        PUSH    HL
        CALL    UPALNUM
        POP     HL
        POP     BC
        JP      Z,NMI2
        LD      C,A
        LD      A,B
        CP      NAME_LEN
        JP      NC,NMI2
        LD      (HL),C
        INC     HL
        LD      (HL),0
        LD      A,UI_TICK
        CALL    SNDQUE
        JP      NMI1
NMI5:   LD      A,B             ; the last one rubbed out
        OR      A
        JP      Z,NMI2
        DEC     HL
        LD      (HL),0
        JP      NMI1
NMI6:   LD      A,B
        OR      A
        JP      Z,NMI2
        RET
SWHAT:  DB      "WHAT'S YOUR NAME?",0
STYPE:  DB      "TYPE IT, THEN EOL",0

; ---- PLAY or WATCH ------------------------------------------------------------------
; ASKPL: WATCHING as picked. A = 0: K0, back.
ASKPL:  CALL    WSCR
        LD      HL,SGOING
        LD      D,5
        LD      C,ST_HEAD
        CALL    CENTRE
        LD      HL,SRVTBL
        LD      D,7
        LD      C,ST_HI
        CALL    CENTRE
        LD      HL,SARROW
        LD      D,16
        LD      C,ST_TEXT
        CALL    CENTRE
ASK1:   LD      A,(WATCHING)
        OR      A
        LD      HL,SPLAY1
        LD      C,ST_HI
        JP      Z,ASK2
        LD      HL,SPLAY0
        LD      C,ST_TEXT
ASK2:   LD      D,10
        CALL    CENTRE
        LD      A,(WATCHING)
        OR      A
        LD      HL,SWATC0
        LD      C,ST_TEXT
        JP      Z,ASK3
        LD      HL,SWATC1
        LD      C,ST_HI
ASK3:   LD      D,12
        CALL    CENTRE
ASK4:   CALL    FRAME
        LD      A,(EVKEY)
        CP      K_ESC
        LD      A,0
        RET     Z
        CALL    GOKEY
        JP      NZ,ASK6
        LD      A,(EVDIR)
        AND     D_UP|D_DOWN|D_LEFT|D_RIGHT
        JP      Z,ASK4
        AND     D_DOWN|D_RIGHT
        JP      Z,ASK5
        LD      A,1
ASK5:   LD      HL,WATCHING
        CP      (HL)
        JP      Z,ASK4
        LD      (HL),A
        LD      A,UI_TICK
        CALL    SNDQUE
        JP      ASK1
ASK6:   LD      A,UI_GO
        CALL    SNDQUE
        LD      A,1
        RET
SGOING: DB      "GOING INTO",0
SARROW: DB      "ARROWS, THEN SPACE.   K0: BACK",0
SPLAY1: DB      "> PLAY  ",0
SPLAY0: DB      "  PLAY  ",0
SWATC1: DB      "> WATCH ",0
SWATC0: DB      "  WATCH ",0

; ---- the list of rooms ---------------------------------------------------------------
LIST_ASK EQU    50              ; frames between askings, and how many of them
LIST_MAX EQU    12
RR_NAME EQU     8               ; a room's record: its id (ROOM_LEN), its name (12),
RR_IN   EQU     20              ;  who is in, of how many, the phase, the hole
RR_OF   EQU     21
RR_PH   EQU     22
RR_HOLE EQU     23

; TLSTART: the list is asked for. TLTICK: a frame of it: A = 0 go on, 1 one
; is picked (SRVTBL), 2 there is none to be had, 3 K0: back to the title.
TLSTART: XOR    A
        LD      (LCUR),A
        LD      (LUP),A
        LD      (LTIME),A
        LD      (LASKED),A
        LD      (ROOMHAVE),A
        LD      A,0FFH
        LD      (ROOMN),A
        JP      NROOMS
TLTICK: LD      A,(EVKEY)
        CP      K_ESC
        LD      A,3
        RET     Z
        LD      A,(LUP)
        OR      A
        JP      NZ,TLT3
        LD      A,(ROOMN)       ; all of them here?
        CP      0FFH
        JP      Z,TLT1
        OR      A
        LD      B,A
        LD      A,2
        RET     Z
        XOR     A
TLT0:   SCF
        RLA
        DEC     B
        JP      NZ,TLT0
        LD      B,A
        LD      A,(ROOMHAVE)
        AND     B
        CP      B
        JP      Z,TLT2
TLT1:   LD      HL,LTIME        ; not yet: asked for again, so many times
        CALL    TUP
        CP      LIST_ASK
        LD      A,0
        RET     C
        LD      (HL),A
        LD      HL,LASKED
        INC     (HL)
        LD      A,(HL)
        CP      LIST_MAX
        LD      A,2
        RET     NC
        CALL    NROOMS
        XOR     A
        RET
TLT2:   LD      A,1
        LD      (LUP),A
        CALL    WSCR
        LD      HL,SROOMS
        LD      D,1
        LD      C,ST_HEAD
        CALL    CENTRE
        LD      HL,SRHEAD
        LD      D,4
        LD      C,ST_DIM
        CALL    ROW
        LD      HL,SRHELP
        LD      D,21
        LD      C,ST_TEXT
        CALL    CENTRE
        CALL    TLDRAW
TLT3:   CALL    GOKEY
        JP      NZ,TLPICK
        LD      A,(ROOMN)
        LD      B,A
        LD      HL,LCUR
        LD      A,(EVDIR)
        LD      C,A
        AND     D_UP
        JP      Z,TLT4
        LD      A,(HL)
        OR      A
        JP      Z,TLT9
        DEC     (HL)
        JP      TLT5
TLT4:   LD      A,C
        AND     D_DOWN
        JP      Z,TLT9
        LD      A,(HL)
        INC     A
        CP      B
        JP      NC,TLT9
        LD      (HL),A
TLT5:   LD      A,UI_TICK
        CALL    SNDQUE
        CALL    TLDRAW
TLT9:   XOR     A
        RET
TLPICK: LD      A,(LCUR)        ; its id, in small letters
        CALL    ROOMAT
        LD      DE,SRVTBL
        LD      B,ROOM_LEN
TLP1:   LD      A,(HL)
        CP      'A'
        JP      C,TLP2
        CP      'Z'+1
        JP      NC,TLP2
        ADD     A,20H
TLP2:   LD      (DE),A
        INC     HL
        INC     DE
        DEC     B
        JP      NZ,TLP1
        XOR     A
        LD      (DE),A
        LD      (KROOM),A       ; (the lobby's key is to be written)
        LD      A,UI_GO
        CALL    SNDQUE
        LD      A,1
        RET

; the rooms, a row each from row 6
TLDRAW: LD      B,0             ; B: which
TLD1:   LD      A,B
        LD      HL,ROOMN
        CP      (HL)
        RET     NC
        ADD     A,6
        LD      D,A
        LD      E,0
        LD      A,(LCUR)
        CP      B
        LD      C,ST_TEXT
        LD      HL,SBAR0
        JP      NZ,TLD2
        LD      C,ST_HI
        LD      HL,SBAR1
TLD2:   CALL    SPR
        PUSH    BC
        PUSH    DE
        LD      A,B
        CALL    ROOMAT
        POP     DE
        PUSH    HL
        LD      A,RR_NAME
        CALL    ADDHA
        LD      B,12
        CALL    SPRN
        LD      A,18
        CALL    TABTO
        POP     HL
        LD      A,RR_IN
        CALL    ADDHA
        LD      A,(HL)
        INC     HL
        PUSH    HL
        CALL    NPR8
        LD      HL,SOF
        CALL    SPR
        POP     HL
        LD      A,(HL)
        INC     HL
        PUSH    HL
        CALL    NPR8
        LD      A,28
        CALL    TABTO
        POP     HL
        LD      A,(HL)          ; the phase
        INC     HL
        LD      B,(HL)          ; B: the hole
        LD      HL,SPH0
        OR      A
        JP      Z,TLD3
        LD      HL,SPH3
        CP      PH_OVER
        JP      NC,TLD3
        LD      HL,SPH1
        CALL    SPR
        LD      A,B
        CALL    NPR8
        JP      TLD4
TLD3:   CALL    SPR
TLD4:   CALL    ROWEND
        POP     BC
        INC     B
        JP      TLD1
SROOMS: DB      "FUJINET GOLF: THE ROOMS",0
SRHEAD: DB      "    ROOM          PLAYERS",0
SRHELP: DB      "UP/DOWN, THEN SPACE.   K0: BACK",0
SBAR0:  DB      "    ",0
SBAR1:  DB      "  > ",0
SOF:    DB      " OF ",0
SPH0:   DB      "WAITING",0
SPH1:   DB      "ON HOLE ",0
SPH3:   DB      "FINISHING",0

        SECTION bss_user
PICUP:  DEFS    1               ; the hole's screen is up (its picture, or its words)
VWHOLE: DEFS    1               ;  and the picture is whole on it
LCUR:   DEFS    1
LUP:    DEFS    1               ; the list is on the screen
LTIME:  DEFS    1
LASKED: DEFS    1
        SECTION code_user
