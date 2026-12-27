; p_menu.inc -- the screens before a room (src/menus.c): the title, the
; name (a wheel of letters: there is no keyboard), the rooms. FujiBarrage's
; (src/astrocade/src/p_menu.inc), for FujiNet Golf's words.

        JP      MENTER          ; E_ENTER: the title; the name if none (A = 1: a new one)
        JP      TLSTART         ; E_STATE: the room list asked for
        JP      TLTICK          ; E_TICK: its frame: A 0 on, 1 picked, 2 no list, 3 back to the title
        JP      ASKPW           ; E_EXTRA: PLAY or WATCH: A = 1 to go in, 0 back

NMLEN   EQU     MSEL            ; the name: its letters so far,
NMLET   EQU     MTOP            ;  the letter at the cursor (0-35),
NMRPT   EQU     MPEND           ;  the repeat's count

; ---- title -------------------------------------------------------------------------
MENTER: LD      HL,B_TITLE
        CALL    TEXTSCR
        LD      HL,STITLE
        LD      DE,TLOGO*256+(BYTEPL-24)/2
        LD      C,3*4+0
        CALL    BIGAT
        LD      HL,STAG
        LD      D,4*TXH
        LD      C,2*4+0
        CALL    CENTRE
        LD      HL,STAG2
        LD      D,6*TXH
        LD      C,3*4+0
        CALL    CENTRE
        LD      HL,STAG3
        LD      D,7*TXH
        LD      C,3*4+0
        CALL    CENTRE
        LD      HL,STAG4
        LD      D,11*TXH
        LD      C,1*4+0
        CALL    CENTRE
        LD      HL,STAG5
        LD      D,12*TXH
        LD      C,1*4+0
        CALL    CENTRE
        SND     MUS_TITLE
MT6:    CALL    FRAME
        LD      A,(FRAMES)      ; PRESS FIRE: a second on, half off
        AND     3FH
        CP      40
        LD      HL,SPFIRE
        JR      C,MT6A
        LD      HL,SBLANK
MT6A:   LD      D,9*TXH
        LD      C,2*4+0
        CALL    CENTRE
        LD      A,(EVBTN)       ; FIRE or =
        OR      A
        JR      NZ,MT10
        LD      A,(EVKEY)
        CP      K_ENT
        JR      NZ,MT6
MT10:   CALL    SNDOFF          ; the tune off
        SND     UI_GO
        LD      A,(MYNAME)      ; a name: done (A = 0)
        OR      A
        JP      Z,NAMEIN        ; else ask
        XOR     A
        RET

STITLE: DB      "FUJINET GOLF",0
STAG:   DB      "EIGHT PLAYERS, ANY MACHINE",0
STAG2:  DB      "PICK A CLUB, FIND YOUR LINE,",0
STAG3:  DB      "AND MIND THE WATER.",0
STAG4:  DB      "COURSES BY EVERYONE:",0
STAG5:  DB      "BUILD YOUR OWN IN THE EDITOR.",0
SPFIRE: DB      "PRESS FIRE",0
SBLANK: DB      "          ",0

; ---- the name (menus.c name_entry; no keyboard) ------------------------------
; Up and down turn the letter at the cursor through A-Z and 0-9 (held, it
; runs on); FIRE or right takes it, left or C rubs out, = ends (one at
; least). A = 1 (the caller saves it: key 0).
NAMEIN: LD      HL,B_MENU
        CALL    TEXTSCR
        LD      HL,SYNAME
        LD      DE,0*256+3
        LD      C,3*4+0
        CALL    BIGAT
        LD      HL,SNH1
        LD      D,7*TXH
        LD      C,3*4+0
        CALL    CENTRE
        LD      HL,SNH2
        LD      D,8*TXH
        LD      C,3*4+0
        CALL    CENTRE
        LD      HL,SNH3
        LD      D,9*TXH
        LD      C,3*4+0
        CALL    CENTRE
        LD      HL,SNH4
        LD      D,10*TXH
        LD      C,3*4+0
        CALL    CENTRE
        XOR     A
        LD      (NMLEN),A
        LD      (NMLET),A
        LD      (NMRPT),A
        LD      HL,MYNAME
        LD      B,NAME_LEN+1
NM0:    LD      (HL),A
        INC     HL
        DJNZ    NM0
NM1:    CALL    FRAME
        LD      HL,NMRPT
        LD      A,(HL)
        OR      A
        JR      Z,NM2
        DEC     (HL)
NM2:    LD      A,(EVKEY)       ; ends
        CP      K_ENT
        JP      Z,NMEND
        CP      K_CLR           ; rubs out
        JR      Z,NMRUB
        CP      K_BACK
        JR      Z,NMRUB
        LD      A,(NMRPT)
        OR      A
        JR      NZ,NM3
        LD      A,(INDIR)
        BIT     2,A             ; D_LEFT
        JR      NZ,NMRUB
NM3:    LD      A,(EVBTN)       ; takes it
        OR      A
        JR      NZ,NMTAKE
        LD      A,(NMRPT)
        OR      A
        JR      NZ,NMSHOW
        LD      A,(INDIR)
        BIT     3,A             ; D_RIGHT
        JR      NZ,NMTAKE
        BIT     0,A             ; D_UP
        JR      NZ,NMUP
        BIT     1,A             ; D_DOWN
        JR      NZ,NMDN
        JR      NMSHOW
NMRUB:  LD      A,(NMLEN)
        OR      A
        JR      Z,NMSHOW
        DEC     A
        LD      (NMLEN),A
        LD      E,A
        LD      D,0
        LD      HL,MYNAME
        ADD     HL,DE
        LD      (HL),0
        LD      A,12
        LD      (NMRPT),A
        SND     UI_SELECT
        JR      NMSHOW
NMTAKE: LD      A,(NMLEN)
        CP      NAME_LEN
        JR      Z,NMSHOW
        LD      E,A
        LD      D,0
        LD      HL,MYNAME
        ADD     HL,DE
        PUSH    HL
        LD      A,(NMLET)
        LD      E,A
        LD      HL,PICKSET
        ADD     HL,DE
        LD      A,(HL)
        POP     HL
        LD      (HL),A
        LD      HL,NMLEN
        INC     (HL)
        LD      A,12
        LD      (NMRPT),A
        SND     UI_SELECT
        JR      NMSHOW
NMUP:   LD      A,(NMLET)
        SUB     1
        JR      NC,NMUD
        LD      A,35
        JR      NMUD
NMDN:   LD      A,(NMLET)
        INC     A
        CP      36
        JR      NZ,NMUD
        XOR     A
NMUD:   LD      (NMLET),A
        LD      A,8
        LD      (NMRPT),A
NMSHOW: LD      HL,MYNAME       ; the name, big, then the letter blinking
        LD      DE,4*TXH*256+12
        LD      C,3*4+0
        CALL    BIGAT
        LD      A,(NMLEN)
        CP      NAME_LEN
        JR      Z,NMS5
        LD      A,(FRAMES)      ; the cursor: the letter, or a dash
        AND     10H
        LD      A,'-'
        JR      Z,NMS4
        LD      A,(NMLET)
        LD      E,A
        LD      D,0
        LD      HL,PICKSET
        ADD     HL,DE
        LD      A,(HL)
NMS4:   LD      (WORK),A
        LD      A,' '           ; and a space after it
        LD      (WORK+1),A
        XOR     A
        LD      (WORK+2),A
        LD      A,(NMLEN)
        ADD     A,A
        ADD     A,12
        LD      E,A
        LD      D,4*TXH
        LD      HL,WORK
        LD      C,1*4+0
        CALL    BIGAT
NMS5:   JP      NM1
NMEND:  LD      A,(NMLEN)       ; a letter at least
        OR      A
        JP      Z,NM1
        SND     UI_SELECT
        LD      A,1
        RET
PICKSET: DB     "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
SYNAME: DB      "WHAT'S YOUR NAME?",0
SNH1:   DB      "UP/DOWN: LETTER",0
SNH2:   DB      "FIRE: TAKE IT",0
SNH3:   DB      "LEFT: RUB OUT",0
SNH4:   DB      "=: DONE",0

; ---- going into a room (menus.c ask_play) ------------------------------------
; PLAY first; the handle moves, FIRE or = takes it, C goes back.
ASKPW:  LD      HL,WFLG
        RES     0,(HL)          ; WF_WATCH
        LD      HL,B_MENU
        CALL    TEXTSCR
        LD      HL,SGOING
        LD      D,0
        LD      C,3*4+0
        CALL    CENTRE
        LD      HL,SRVTBL
        LD      D,2*TXH
        LD      C,2*4+0
        CALL    CENTRE
        LD      HL,SAHOW
        LD      D,9*TXH
        LD      C,3*4+0
        CALL    CENTRE
        LD      HL,SABACK
        LD      D,11*TXH
        LD      C,3*4+0
        CALL    CENTRE
ASK1:   LD      A,(WFLG)        ; the two, the chosen one marked
        AND     WF_WATCH
        LD      C,1*4+0
        LD      HL,SASPL
        JR      Z,ASK2
        LD      C,3*4+0
        LD      HL,SAPL
ASK2:   LD      DE,4*TXH*256+17
        CALL    TXTAT
        LD      A,(WFLG)
        AND     WF_WATCH
        LD      C,3*4+0
        LD      HL,SAWA
        JR      Z,ASK3
        LD      C,1*4+0
        LD      HL,SASWA
ASK3:   LD      DE,6*TXH*256+17
        CALL    TXTAT
ASK4:   CALL    FRAME
        LD      A,(EVKEY)
        CP      K_CLR
        JR      Z,ASKNO
        CP      K_ENT
        JR      Z,ASKYES
        LD      A,(EVBTN)
        OR      A
        JR      NZ,ASKYES
        LD      A,(PRVDIR)      ; (a push)
        CPL
        LD      B,A
        LD      A,(INDIR)
        AND     B
        LD      B,A
        LD      A,(WFLG)
        LD      C,A
        LD      A,B
        AND     D_DOWN|D_RIGHT
        JR      Z,ASK5
        SET     0,C
ASK5:   LD      A,B
        AND     D_UP|D_LEFT
        JR      Z,ASK6
        RES     0,C
ASK6:   LD      A,(WFLG)
        CP      C
        JR      Z,ASK4
        LD      A,C
        LD      (WFLG),A
        SND     UI_TICK
        JR      ASK1
ASKNO:  XOR     A
        RET
ASKYES: LD      HL,WFLG
        SET     1,(HL)          ; WF_ASKED
        SND     UI_GO
        LD      A,1
        RET
SGOING: DB      "GOING INTO",0
SASPL:  DB      "> PLAY",0
SAPL:   DB      "  PLAY",0
SASWA:  DB      "> WATCH",0
SAWA:   DB      "  WATCH",0
SAHOW:  DB      "HANDLE, THEN FIRE",0
SABACK: DB      "C: BACK",0

; ---- the rooms (menus.c room_list) ---------------------------------------------------
; TLSTART: T asked for (again every 60 frames until the count comes); the
; list drawn once every record is in (600 frames at most); then up and
; down choose, FIRE or = joins: SRVTBL = its id; C: back to the title.
TLSTART: LD     A,0FFH
        LD      (ROOMN),A
        XOR     A
        LD      (ROOMHAVE),A
        LD      (MSEL),A
        LD      (MCNT),A        ; (0: the list not drawn yet)
        LD      HL,0            ; (the frames waited)
        LD      (JOINT),HL
        LD      HL,TXF
        SET     7,(HL)          ; TX_ROOMS
        RET

TLTICK: LD      A,(EVKEY)
        CP      K_CLR
        JR      NZ,TLT0
        LD      A,3
        RET
TLT0:   LD      A,(MCNT)
        OR      A
        JP      NZ,TLUI
        LD      HL,(JOINT)      ; waiting: 600 frames, T every 60
        INC     HL
        LD      (JOINT),HL
        LD      DE,600
        OR      A
        SBC     HL,DE
        JR      C,TL1
TLFAIL: LD      A,2
        RET
TL1:    LD      A,(ROOMN)
        CP      0FFH
        JR      NZ,TL3
        LD      HL,(JOINT)      ; (every 60)
        LD      DE,60
TL2:    OR      A
        SBC     HL,DE
        JR      Z,TL2A
        JR      NC,TL2
        JR      TLON
TL2A:   LD      HL,TXF
        SET     7,(HL)
TLON:   XOR     A
        RET
TL3:    OR      A               ; the count: none is no answer
        JR      Z,TLFAIL
        LD      C,A             ; every record in?
        LD      B,0
        LD      HL,TMASK-1
        ADD     HL,BC
        LD      A,(ROOMHAVE)
        AND     (HL)
        CP      (HL)
        JR      NZ,TLON
        LD      A,C
        LD      (MCNT),A        ; the list
        LD      HL,B_MENU
        CALL    TEXTSCR
        LD      HL,SPICK
        LD      D,0
        LD      C,3*4+0
        CALL    CENTRE
        LD      HL,SFJOIN
        LD      D,11*TXH
        LD      C,3*4+0
        CALL    CENTRE
        LD      C,0
TL4:    PUSH    BC              ; a room a row from row 2
        LD      A,C
        CALL    ROOMAT
        PUSH    HL
        POP     IX
        LD      A,C             ; its line
        ADD     A,2
        CALL    ROWLNM
        LD      E,2
        LD      C,3*4+0         ; its ink: waiting, or playing
        LD      A,(IX+22)
        OR      A
        JR      Z,TL5
        LD      C,2*4+0
TL5:    PUSH    IX              ; its name (12), seated / seats, what it is doing
        POP     HL
        LD      A,L
        ADD     A,8
        LD      L,A
        JR      NC,TL5A
        INC     H
TL5A:   LD      B,14
        CALL    TXTN
        LD      A,(IX+20)
        LD      B,1
        CALL    NUMN
        LD      A,'/'-20H
        CALL    GLYPH
        LD      A,(IX+21)
        LD      B,1
        CALL    NUMN
        LD      A,0
        CALL    GLYPH
        LD      A,0
        CALL    GLYPH
        LD      A,(IX+22)       ; its phase
        AND     3
        LD      HL,SWAITNG
        JR      Z,TL5B
        LD      HL,SONHOLE
        CP      PH_OVER
        JR      NZ,TL5B
        LD      HL,SFINISH
TL5B:   LD      A,(HL)
        OR      A
        JR      Z,TL5C
        INC     HL
        CALL    GLYPHC
        JR      TL5B
TL5C:   LD      A,(IX+22)       ; (playing: which hole)
        DEC     A
        CP      2
        JR      NC,TL5D
        LD      A,0
        CALL    GLYPH
        LD      A,(IX+23)
        LD      B,2
        CALL    NUMN
TL5D:   POP     BC
        INC     C
        LD      A,(MCNT)
        CP      C
        JP      NZ,TL4
        JP      TLON

; ROOMAT: HL = room A's record (ROOMS + 24 A). Clobbers A, DE.
ROOMAT: ADD     A,A
        ADD     A,A
        ADD     A,A
        LD      E,A
        ADD     A,A
        ADD     A,E
        LD      E,A
        LD      D,0
        LD      HL,ROOMS
        ADD     HL,DE
        RET
; ROWLNM: D = text row A's line (6 A). Clobbers A.
ROWLNM: ADD     A,A
        LD      D,A
        ADD     A,A
        ADD     A,D
        LD      D,A
        RET

TLUI:   LD      A,(PRVDIR)      ; up, down (pushed, not held)
        CPL
        LD      B,A
        LD      A,(INDIR)
        AND     B
        LD      (TMP0),A
        BIT     0,A             ; D_UP
        JR      Z,TLU1
        LD      A,(MSEL)
        OR      A
        JR      Z,TLU1
        DEC     A
        LD      (MSEL),A
        SND     UI_TICK
TLU1:   LD      A,(TMP0)
        BIT     1,A             ; D_DOWN
        JR      Z,TLU2
        LD      A,(MSEL)
        INC     A
        LD      HL,MCNT
        CP      (HL)
        JR      Z,TLU2
        LD      (MSEL),A
        SND     UI_TICK
TLU2:   LD      C,0             ; the cursor
TLU3:   LD      A,C
        ADD     A,2
        CALL    ROWLNM
        LD      E,0
        LD      A,(MSEL)
        CP      C
        LD      A,' '
        JR      NZ,TLU4
        LD      A,'>'
TLU4:   PUSH    BC
        LD      C,1*4+0
        CALL    CHRAT
        POP     BC
        INC     C
        LD      A,(MCNT)
        CP      C
        JR      NZ,TLU3
        LD      A,(EVBTN)       ; FIRE or =: that one
        OR      A
        JR      NZ,TLU5
        LD      A,(EVKEY)
        CP      K_ENT
        JP      NZ,TLON
TLU5:   LD      A,(MSEL)        ; SRVTBL = its id
        CALL    ROOMAT
        LD      DE,SRVTBL
        LD      BC,ROOM_LEN
        LDIR
        XOR     A
        LD      (SRVTBL+ROOM_LEN),A
        SND     UI_GO
        LD      A,1
        RET

TMASK:  DB      1,3,7,0FH,1FH,3FH,7FH,0FFH
SPICK:  DB      "FUJINET GOLF: THE ROOMS",0
SFJOIN: DB      "UP/DOWN, THEN FIRE.  C: BACK",0
SWAITNG: DB     "WAITING",0
SONHOLE: DB     "ON HOLE",0
SFINISH: DB     "FINISHING",0
