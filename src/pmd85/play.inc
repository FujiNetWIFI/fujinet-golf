; play.inc -- a hole: the picture the server drew, the words around it, the
; aim, the club, the swing and the shot's flight (src/play.c's, which says
; why things are as they are).
;
; The gauge: SPACE or SHIFT starts it rising, again takes the power where it
; is (past 100 is an overswing), then a mark falls back to the line, and a
; third on the line strikes the ball true. While it moves nothing else is
; done: no step of the link, so that it runs evenly (main.inc).

P_IDLE  EQU     0
P_AIM   EQU     1
P_UP    EQU     2
P_DOWN  EQU     3
P_SENT  EQU     4
AIM_STEP EQU    4               ; quarter dots a step: a dot
AIM_FIRST EQU   10              ; frames an arrow is held before the mark runs
AIM_MOST EQU    4               ; steps at once, if a pass came late
AIM_SAY EQU     25              ; frames between tellings where the mark is
EDGE_HOLD EQU   20              ; held so long at the picture's edge, it turns the view
TALK_T  EQU     150             ; the commentary stays so long over our help

; MINE: Z if the shot is ours. Clobbers A, HL.
MINE:   LD      A,(MYSEAT)
        CP      NONE
        JP      Z,HST1          ; (NZ)
        LD      HL,ST+O_SUBJECT
        CP      (HL)
        RET
; HERE: Z if the scene the STATE means is whole on the screen. READY: and is
; no map. Clobber A, HL.
READY:  CALL    HERE
        RET     NZ
        LD      A,(SCENE+SN_KIND)
        CP      SK_MAP
        JP      NZ,RDY1
        OR      A               ; (NZ)
        RET
RDY1:   XOR     A
        RET
HERE:   LD      A,(VWHOLE)
        DEC     A
        RET     NZ
        LD      A,(ST+O_SV)
        LD      HL,VSV
        CP      (HL)
        RET

; ---- the scene, as it comes (net.inc calls these) ------------------------------------
; PNEWSC: a new one begins.
PNEWSC: CALL    VBEGIN
        XOR     A
        LD      (VALL),A
        LD      (VCUT),A
        LD      (VWHOLE),A
        LD      (PLACED),A
        CALL    THNONE
        LD      A,(PLAYING)     ; (a shot on the old one is over)
        OR      A
        RET     Z
        XOR     A
        LD      (PLAYING),A
        JP      NDONE

; PFEED: C more bytes of it, at HL: kept, and drawn if the hole is up. One
; too long to be kept loses what has been drawn; it cannot be drawn again
; then, and is asked for instead (PICSCR).
PFEED:  LD      A,(VCUT)
        OR      A
        JP      Z,PFD1
        LD      A,(PICUP)
        OR      A
        RET     Z
PFD1:   PUSH    HL
        PUSH    BC
        CALL    VFEED
        POP     BC
        POP     HL
        JP      NC,PFD2
        LD      A,1
        LD      (VCUT),A
        LD      A,(PICUP)
        OR      A
        RET     Z
        PUSH    HL
        PUSH    BC
        CALL    VCOMP
        POP     BC
        POP     HL
        CALL    VFEED
PFD2:   LD      A,(PICUP)
        OR      A
        RET     Z
        JP      VDRAW
; VCOMP: the scene's bytes from the last row drawn on, moved down to its
; first row's place.
VCOMP:  LD      HL,(VROW)
        LD      DE,SCENE+SCENE_HDR
        CALL    SUBHD
        EX      DE,HL           ; DE: how far
        LD      HL,(VNEXT)
        CALL    SUBHD
        LD      (VNEXT),HL
        LD      HL,(VEND)
        CALL    SUBHD
        LD      (VEND),HL
        LD      DE,-(SCENE+SCENE_HDR)+1 ; (with the byte that stops it)
        ADD     HL,DE
        LD      B,H
        LD      C,L
        LD      HL,(VROW)
        LD      DE,SCENE+SCENE_HDR
        CALL    COPY
        LD      HL,SCENE+SCENE_HDR
        LD      (VROW),HL
        RET

; PDRAWN: all of it is here: the rest of it drawn, and its pin.
PDRAWN: LD      A,(PICUP)
        OR      A
        RET     Z
        CALL    VDRAW
        RET     C
        LD      A,1
        LD      (VWHOLE),A
        JP      THPIN

; PICSCR: the hole's screen, black, and the picture on it from the bytes that
; were kept, as much of it as there is. Its first were not: it is asked for.
PICSCR: CALL    WSCR
        CALL    THNONE
        LD      A,1
        LD      (PICUP),A
        XOR     A
        LD      (PLACED),A
        LD      A,(VCUT)
        OR      A
        JP      NZ,PIC2
        CALL    VAGAIN
        LD      A,(VALL)
        OR      A
        JP      Z,VDRAW         ; (the rest is on its way)
        LD      A,(ST+O_SV)
        LD      HL,VSV
        CP      (HL)
        RET     NZ              ; (the last hole's picture is not this one's)
        JP      PDRAWN
PIC2:   XOR     A
        LD      (VALL),A
        LD      (VSV),A
        LD      (VCUT),A
        CALL    VBEGIN
        JP      NRESYNC

; ---- the words -----------------------------------------------------------------------
; THECLUB: A = the club shown: ours while we aim, else the STATE's.
THECLUB: LD     A,(PMODE)
        OR      A
        LD      A,(ST+O_CLUB)
        RET     Z
        LD      A,(CLUB)
        RET
; PUTTER: Z if it is the putter and the gauge is so many feet.
PUTTER: LD      A,(ST+O_PUTT_FT)
        OR      A
        JP      NZ,PUT1
        INC     A               ; (NZ)
        RET
PUT1:   CALL    CATNCL
        DEC     A
        LD      HL,PUTTMP
        LD      (HL),A
        CALL    THECLUB
        CP      (HL)
        RET
; ARROW2: direction A's arrow (sixteenths of a turn), two letters.
ARROW2: INC     A
        OR      A
        RRA
        AND     7
        ADD     A,A
        LD      HL,ARROWS
        CALL    ADDHA
        LD      A,(HL)
        INC     HL
        CALL    PUTC
        LD      A,(HL)
        JP      PUTC
ARROWS: DB      1CH,20H,1CH,1FH,1FH,20H,1DH,1FH,1DH,20H,1EH,1DH,1EH,20H,1EH,1CH

; HUD: the three rows about the shot.
HUD:    LD      HL,SPHOLE
        LD      DE,R_TOP*256
        LD      C,ST_HEAD
        CALL    SPR
        LD      A,(ST+O_HOLE)
        CALL    NPR8
        LD      HL,SPPAR
        CALL    SPR
        LD      A,(ST+O_PAR)
        CALL    NPR8
        LD      A,' '
        CALL    PUTC
        LD      A,' '
        CALL    PUTC
        LD      HL,(ST+O_YARDS)
        CALL    NPR
        LD      HL,SPYDS
        CALL    SPR
        LD      A,37
        CALL    TABTO
        LD      A,(ST+O_WIND_MPH)
        OR      A
        LD      HL,SPCALM
        JP      Z,HUD1
        LD      HL,SPWIND
        CALL    SPR
        LD      A,(ST+O_WIND_MPH)
        CALL    NPR8
        LD      A,' '
        CALL    PUTC
        LD      A,(ST+O_WIND_DIR)
        CALL    ARROW2
        LD      HL,SNONE
HUD1:   CALL    SPR
        CALL    ROWEND
; whose shot, how far, from what; the shot clock
        LD      DE,R_WHO*256
        LD      C,ST_HI
        LD      A,(ST+O_SUBJECT)
        CP      SEATS
        JP      C,HUD3
        CALL    HERE
        LD      HL,SNONE
        JP      NZ,HUD2
        LD      A,(SCENE+SN_KIND)
        CP      SK_MAP
        JP      NZ,HUD2
        LD      HL,SPABOV
HUD2:   CALL    ROW
        LD      D,R_CLUB
        LD      C,ST_DIM
        JP      CLRROW
HUD3:   LD      A,' '
        CALL    PUTC
        CALL    MINE
        LD      HL,SPYOUR
        JP      Z,HUD4
        PUSH    DE
        LD      A,(ST+O_SUBJECT)
        CALL    SEATAT
        POP     DE
        LD      B,NAME_LEN
        CALL    SPRN
        LD      HL,SPS
HUD4:   CALL    SPR
        LD      HL,SPSHOT
        CALL    SPR
        LD      A,(ST+O_STROKE)
        CALL    NPR8
        LD      A,' '
        CALL    PUTC
        LD      A,21
        CALL    TABTO
        LD      HL,(ST+O_DIST)
        CALL    NPR
        LD      A,(ST+O_UNIT)
        OR      A
        LD      HL,SPYARDS
        JP      Z,HUD5
        LD      HL,SPFEET
HUD5:   CALL    SPR
        LD      A,(ST+O_LIE)
        CALL    CATLIE
        CALL    PRNM
        LD      A,(ST+O_SUB)
        CP      SS_AIM
        JP      NZ,HUD6
        LD      A,(ST+O_CLOCK)
        CP      0FFH
        JP      Z,HUD6
        LD      A,44
        CALL    TABTO
        LD      A,(ST+O_CLOCK)
        CALL    NPR3
HUD6:   CALL    ROWEND
; the club, what it carries; the green's fall
        LD      HL,SPCLUB
        LD      DE,R_CLUB*256
        LD      C,ST_DIM
        CALL    SPR
        CALL    THECLUB
        CALL    CATCLB
        CALL    PRNM
        CALL    PUTTER
        JP      NZ,HUD7
        LD      HL,SPBAR
        CALL    SPR
        LD      A,(ST+O_PUTT_FT)
        CALL    NPR8
        LD      HL,SPFEET
        JP      HUD8
HUD7:   LD      A,' '
        CALL    PUTC
        LD      A,' '
        CALL    PUTC
        CALL    THECLUB
        CALL    CARRY
        CALL    NPR
        LD      HL,SPYARDS
HUD8:   CALL    SPR
        LD      A,(ST+O_UNIT)
        OR      A
        JP      Z,ROWEND
        LD      A,(ST+O_FALL_PCT)
        OR      A
        JP      Z,ROWEND
        LD      A,35
        CALL    TABTO
        LD      HL,SPFALL
        CALL    SPR
        LD      A,(ST+O_FALL_DIR)
        CALL    ARROW2
        LD      A,' '
        CALL    PUTC
        LD      A,(ST+O_FALL_PCT) ; (tenths of a per cent)
        LD      B,'0'-1
HUD9:   INC     B
        SUB     10
        JP      NC,HUD9
        ADD     A,10+'0'
        PUSH    AF
        LD      A,B
        CALL    PUTC
        LD      A,'.'
        CALL    PUTC
        POP     AF
        CALL    PUTC
        JP      ROWEND

; HELPR: the last row: what to do with the swing, its power; the commentary,
; for as long as it is new, or all the time if the shot is not ours.
HELPR:  LD      A,(PMODE)
        LD      HL,SPTAKE
        CP      P_UP
        JP      Z,HLP1
        LD      HL,SPLINE
        CP      P_DOWN
        JP      Z,HLP1
        CP      P_AIM
        JP      NZ,HLP2
        LD      A,(TALKT)
        OR      A
        LD      HL,SPAIM
        JP      Z,HLP3
HLP2:   LD      D,R_HELP
        LD      C,ST_TEXT
; TALKR: the commentary on row D in style C. SAIDR: the server's words at HL:
; a column in, if they are not too long for that.
TALKR:  LD      HL,TALK
SAIDR:  PUSH    HL
        LD      E,1
        LD      B,TEXT_W
TKR1:   LD      A,(HL)
        INC     HL
        OR      A
        JP      Z,TKR2
        DEC     B
        JP      NZ,TKR1
        LD      E,B
TKR2:   LD      A,E
        LD      E,0
        CALL    TABTO
        POP     HL
        CALL    SPR
        JP      ROWEND
HLP3:   LD      D,R_HELP
        LD      C,ST_TEXT
        JP      ROW
HLP1:   CALL    HLP3
; POWERN: the power's number alone.
POWERN: LD      A,(LEVEL)
        LD      (LEVSHN),A
        LD      DE,R_HELP*256+7
        LD      C,ST_HI
        JP      NPR3

; PTEXTEV: the server's words came.
PTEXTEV: LD     A,(CARDUP)
        OR      A
        JP      NZ,CTEXT
        LD      HL,TNEW
        LD      A,(HL)
        LD      (HL),0
        OR      A
        RET     Z
        LD      A,(TALK)
        OR      A
        JP      Z,PTV1
        LD      A,TALK_T
PTV1:   LD      (TALKT),A
        JP      HELPR

; ---- the things on the picture ---------------------------------------------------------
; PSHOW: the things of a shot that is waited for: the ball and the golfer as
; the scene has them, the aim mark. Only with READY, and nothing played.
PSHOW:  CALL    PLACE0
; SHOWAIM: the aim mark where it should be.
SHOWAIM: LD     A,(ST+O_SUBJECT)
        CP      SEATS
        JP      NC,SHA1
        LD      HL,(AIM)
        LD      A,(PMODE)
        OR      A
        JP      NZ,SHA2
        LD      HL,(ST+O_AIMX)
        LD      A,(ST+O_SUB)
        CP      SS_AIM
        JP      Z,SHA2
SHA1:   CALL    AIMOFF
        JP      THSHOW
SHA2:   CALL    AIMAT
        JP      THSHOW

; PPLACE: the scene is whole on the screen: what stands on it.
PPLACE: LD      A,(VSV)
        LD      (PLACED),A
        LD      HL,WAITSV
        CP      (HL)
        JP      Z,PPL1
        LD      (HL),0          ; (the view we waited for)
PPL1:   LD      HL,AIMSV        ; the view turned: the line is its middle again
        CP      (HL)
        JP      Z,PPL2
        LD      (HL),A
        LD      HL,(SCENE+SN_AIMX)
        LD      A,(PMODE)
        CP      P_AIM
        JP      NZ,PPL2
        LD      (AIM),HL
        LD      (AIMSENT),HL
PPL2:   CALL    HUD
        LD      A,(SCENE+SN_KIND)
        SUB     SK_MAP
        LD      A,0
        JP      NZ,PPL3
        INC     A
PPL3:   LD      (WANTMAP),A
        OR      A
        JP      Z,PSHOW
        CALL    PLACE0          ; the map: our ball
        LD      A,(MYSEAT)
        CP      NONE
        RET     Z
        CALL    SEATAT
        LD      A,S_FLAGS
        CALL    ADDHA
        LD      A,(HL)
        AND     SF_USED
        RET     Z
        LD      A,S_MAPX-S_FLAGS
        CALL    ADDHA
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      A,D
        CP      2
        RET     NC
        LD      A,(HL)
        LD      (TW+T_BY),A
        EX      DE,HL
        LD      (TW+T_BX),HL
        LD      A,2
        LD      (TW+T_BS),A
        JP      THSHOW

; ---- the states ------------------------------------------------------------------------
; BEGAIM: it is our shot: the caddie's club and line to begin with.
BEGAIM: LD      A,(PKEY)
        LD      (SHOTKEY),A
        LD      A,P_AIM
        LD      (PMODE),A
        LD      A,(ST+O_CLUB)
        LD      (CLUB),A
        LD      HL,(ST+O_AIMX)
        LD      (AIM),HL
        LD      (AIMSENT),HL
        XOR     A
        LD      (AIMT),A
        LD      (HELD),A
        LD      (TURNT),A
        CALL    GDOWN
        LD      A,UI_TURN
        JP      SNDQUE
; GDOWN: no gauge.
GDOWN:   LD      A,(VWHOLE)
        OR      A
        RET     Z
        JP      SWOFF

PENTER: XOR     A
        LD      (PMODE),A
        LD      (PLAYING),A
        LD      (CARDUP),A
        LD      (WANTMAP),A
        LD      (WAITSV),A
        LD      (SWMODE),A
        LD      (AIMSV),A
        DEC     A
        LD      (SHOTKEY),A
PBACK:  XOR     A               ; (the scorecard closes: the hole again)
        LD      (CARDUP),A
        CALL    PICSCR

; PSTATE: a new STATE.
PSTATE: LD      A,(CARDUP)
        OR      A
        JP      NZ,CDRAW
        LD      A,(ST+O_HOLE)   ; a turn is a seat's stroke on a hole: a new one
        RRCA                    ;  starts our aim
        RRCA
        AND     0C0H
        LD      B,A
        LD      A,(ST+O_SUBJECT)
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,B
        LD      HL,ST+O_STROKE
        ADD     A,(HL)
        LD      (PKEY),A
        CALL    MINE
        JP      NZ,PST2
        LD      A,(ST+O_SUB)
        CP      SS_AIM
        JP      NZ,PST2
        LD      A,(PLAYING)
        LD      HL,SEGRDY
        OR      (HL)
        JP      NZ,PST4
        LD      A,(PMODE)
        OR      A
        JP      NZ,PST1
        LD      A,(PKEY)
        LD      HL,SHOTKEY
        CP      (HL)
        CALL    NZ,BEGAIM
        JP      PST4
PST1:   CP      P_SENT          ; our swing is answered and there is nothing to
        JP      NZ,PST4         ;  play: aim again
        LD      A,(NWAITA)
        OR      A
        CALL    Z,BEGAIM
        JP      PST4
PST2:   LD      A,(PMODE)       ; not ours, or no longer (the clock, or the hole
        OR      A               ;  ended)
        JP      Z,PST4
        CP      P_SENT
        JP      NZ,PST3
        LD      A,(ST+O_SUB)
        CP      SS_FLY
        JP      Z,PST4
PST3:   XOR     A
        LD      (PMODE),A
        LD      (SWMODE),A
        DEC     A               ; (stood up in our turn and sat down again: our
        LD      (SHOTKEY),A     ;  aim begins anew)
        CALL    GDOWN
PST4:   CALL    HUD
        CALL    HELPR
        CALL    READY
        RET     NZ
        LD      A,(PLACED)
        LD      HL,VSV
        CP      (HL)
        RET     NZ
        LD      A,(PLAYING)
        LD      HL,SEGRDY
        OR      (HL)
        RET     NZ
        LD      A,(PMODE)
        CP      P_UP
        RET     NC
        LD      A,(ST+O_SUB)    ; (the next player from the same spot: the ball and
        CP      SS_AIM          ;  the golfer are there again)
        JP      Z,PSHOW
        JP      SHOWAIM

; PESC: K0: NZ if it closed something (the card, the map).
PESC:   LD      A,(CARDUP)
        OR      A
        JP      Z,PES1
        CALL    PBACK
        JP      PES2
PES1:   LD      A,(WANTMAP)
        OR      A
        RET     Z
        XOR     A
        CALL    VIEWAS
PES2:   LD      A,1
        OR      A
        RET
; VIEWAS: the view from the ball (A = 0), or the map (1), asked for.
VIEWAS: LD      (WANTMAP),A
        OR      A
        LD      A,SK_VIEW
        JP      Z,VWA1
        LD      A,SK_MAP
VWA1:   LD      (AARG),A
        LD      BC,ACT_VIEW*256+1
; VIEWACT: an action that changes the view: no swing until that is here.
VIEWACT: CALL   ACTQ
        LD      A,(VSV)
        LD      (WAITSV),A
        XOR     A
        LD      (TURNT),A
        LD      A,UI_TICK
        JP      SNDQUE

; ---- a frame -----------------------------------------------------------------------------
PFRAME: LD      A,(CARDUP)
        OR      A
        JP      Z,PFR1
        LD      A,(SEGRDY)      ; (a shot that we do not look at is seen)
        OR      A
        CALL    NZ,NDONE
        LD      A,(EVKEY)
        CP      'S'
        JP      Z,PBACK
        CALL    GOKEY
        JP      NZ,PBACK
        JP      CFRAME
PFR1:   LD      HL,TALKT        ; the commentary is no longer new
        LD      A,(HL)
        OR      A
        JP      Z,PFR2
        CALL    TDOWN
        LD      A,(HL)
        OR      A
        CALL    Z,HELPR
PFR2:   LD      A,(PLAYING)
        OR      A
        JP      Z,PFR3
        CALL    PLTICK
        OR      A
        RET     NZ
        JP      NDONE
PFR3:   LD      A,(PMODE)
        CP      P_UP
        JP      Z,SWFR
        CP      P_DOWN
        JP      Z,SWFR
        CP      P_SENT
        JP      NC,PFR5
        LD      A,(EVKEY)
        CP      'S'
        JP      NZ,PFR4
        LD      A,1
        LD      (CARDUP),A
        JP      CENTER
PFR4:   CP      'C'
        JP      NZ,PFR4A
        CALL    NEXTCOL
        JP      PBACK
PFR4A:  CP      'M'
        JP      NZ,PFR5
        LD      A,(WANTMAP)
        XOR     1
        CALL    VIEWAS
PFR5:   LD      A,(VWHOLE)      ; (whole before its STATE came)
        OR      A
        JP      NZ,PFR6
        LD      A,(VALL)
        OR      A
        RET     Z
        LD      A,(ST+O_SV)
        LD      HL,VSV
        CP      (HL)
        RET     NZ
        CALL    PDRAWN
        RET
PFR6:   LD      A,(VSV)
        LD      HL,PLACED
        CP      (HL)
        CALL    NZ,PPLACE
        CALL    READY
        JP      NZ,PFR7
        LD      A,(SEGRDY)
        OR      A
        JP      Z,PFR7
        XOR     A               ; a shot to be played
        LD      (PMODE),A
        LD      (SEGRDY),A
        CALL    HELPR
        LD      HL,SCRIPT
        JP      PLSTART
PFR7:   LD      A,(NWAITA)
        OR      A
        JP      NZ,PFR8
        LD      A,(VSV)
        LD      HL,ST+O_SV
        CP      (HL)
        JP      NZ,PFR8
        XOR     A               ; (answered, and there is no other view to come)
        LD      (WAITSV),A
PFR8:   LD      A,(PMODE)
        CP      P_AIM
        RET     NZ
        CALL    READY
        RET     NZ
        LD      A,(WAITSV)
        OR      A
        JP      Z,AIMFR
        LD      HL,VSV
        CP      (HL)
        RET     Z

; AIMFR: a frame of our aim.
AIMFR:
        IF      AUTOB
        JP      AUTOSW
        ENDIF
        LD      A,(INDIR)
        AND     D_LEFT|D_RIGHT
        JP      NZ,AFR1
        LD      (HELD),A
        LD      (TURNT),A
        JP      AFR6
; a press moves the mark a dot; held, it runs
AFR1:   LD      HL,HELD
        LD      A,(HL)
        OR      A
        LD      B,1             ; B: so many steps
        JP      Z,AFR2
        CP      AIM_FIRST
        LD      A,(DT)
        LD      B,A
        JP      NC,AFR1A
        LD      B,0
AFR1A:  LD      A,B
        CP      AIM_MOST
        JP      C,AFR2
        LD      B,AIM_MOST
AFR2:   PUSH    BC
        CALL    TUP
        POP     BC
        LD      A,(INDIR)
        AND     D_RIGHT
        LD      C,A             ; C: not 0, to the right
AFR3:   LD      A,B
        OR      A
        JP      Z,AFR5
        DEC     B
        LD      HL,(AIM)
        LD      A,C
        OR      A
        JP      Z,AFR4
        LD      DE,AIM_STEP
        ADD     HL,DE
        EX      DE,HL
        LD      HL,(SCENE+SN_AIMHI)
        CALL    CMPHD           ; (past the last one?)
        JP      C,AFREDG
        EX      DE,HL
        JP      AFR4A
AFR4:   LD      DE,-AIM_STEP
        ADD     HL,DE
        JP      NC,AFREDG
        EX      DE,HL
        LD      HL,(SCENE+SN_AIMLO)
        EX      DE,HL
        CALL    CMPHD
        JP      C,AFREDG
AFR4A:  LD      (AIM),HL
        XOR     A
        LD      (TURNT),A
        JP      AFR3
AFREDG: LD      HL,TURNT        ; at the edge: after a while the view turns
        PUSH    BC
        CALL    TUP
        POP     BC
        CP      EDGE_HOLD
        JP      C,AFR5
        LD      A,C
        OR      A
        JP      Z,AFTURN
        LD      A,1
; AFTURN: the view turned: A = 1 to the right, 0 to the left.
AFTURN: LD      (AARG),A
        LD      A,(SCENE+SN_KIND)
        CP      SK_VIEW
        RET     NZ
        LD      BC,ACT_TURN*256+1
        JP      VIEWACT
AFR5:   CALL    SHOWAIM
AFR6:   LD      A,(EVKEY)
        CP      ','
        LD      B,0
        JP      Z,AFR7
        CP      '.'
        LD      B,1
        JP      NZ,AFR8
AFR7:   LD      A,B
        JP      AFTURN
AFR8:   LD      A,(EVDIR)       ; the club
        LD      C,A
        LD      HL,CLUB
        AND     D_UP
        JP      Z,AFR9
        LD      A,(HL)
        OR      A
        JP      Z,AFR11
        DEC     (HL)
        JP      AFR10
AFR9:   LD      A,C
        AND     D_DOWN
        JP      Z,AFR11
        CALL    CATNCL
        LD      B,A
        LD      HL,CLUB
        LD      A,(HL)
        INC     A
        CP      B
        JP      NC,AFR11
        LD      (HL),A
AFR10:  LD      A,(HL)
        LD      (AARG),A
        LD      BC,ACT_CLUB*256+1
        CALL    ACTQ
        LD      A,UI_TICK
        CALL    SNDQUE
        CALL    HUD
AFR11:  CALL    GOKEY
        JP      Z,AFR12
        LD      A,P_UP          ; the swing: the gauge goes up
        LD      (PMODE),A
        XOR     A
        LD      (LEVEL),A
        LD      A,UI_SELECT
        CALL    SNDQUE
        CALL    HELPR
        JP      SWUP
AFR12:  LD      HL,AIMT         ; the others see the mark move
        CALL    TUP
        CP      AIM_SAY
        RET     C
        LD      HL,(AIM)
        EX      DE,HL
        LD      HL,(AIMSENT)
        CALL    CMPHD
        RET     Z
        EX      DE,HL
        LD      (AIMSENT),HL
        LD      (AARG),HL
        XOR     A
        LD      (AIMT),A
        LD      BC,ACT_AIM*256+2
        JP      ACTQ

; SWFR: a frame of the swing.
SWFR:   CALL    GOKEY
        CALL    SWTICK
        LD      HL,PMODE
        CP      SW_GONE
        JP      Z,SWF8
        CP      SW_DOWN
        JP      Z,SWF7
        CP      SW_UP
        JP      Z,SWF6
        LD      (HL),P_AIM      ; it fell back: no swing
        JP      HELPR
SWF6:   LD      A,(LEVEL)
        LD      HL,LEVSHN
        CP      (HL)
        RET     Z
        JP      POWERN
SWF7:   LD      A,(HL)
        CP      P_DOWN
        RET     Z
        LD      (HL),P_DOWN     ; the power is taken
        LD      A,UI_SELECT
        CALL    SNDQUE
        JP      HELPR
SWF8:   LD      A,(SNAP)
        OR      A
        LD      A,UI_GO
        JP      Z,SWF9
        LD      A,UI_SELECT
SWF9:   CALL    SNDQUE
; PSWING: the swing to the server: the club, the line, the power, the timing.
PSWING: LD      HL,AARG
        LD      A,(CLUB)
        LD      (HL),A
        INC     HL
        EX      DE,HL
        LD      HL,(AIM)
        EX      DE,HL
        LD      (HL),E
        INC     HL
        LD      (HL),D
        INC     HL
        LD      A,(LEVEL)
        LD      (HL),A
        INC     HL
        LD      A,(SNAP)
        LD      (HL),A
        INC     HL
        LD      A,(VSV)
        LD      (HL),A
        LD      BC,ACT_SWING*256+6
        CALL    ACTQ
        LD      A,P_SENT
        LD      (PMODE),A
        JP      HELPR

        IF      AUTOB
; (the rig's: the shot is played for us: the caddie's club along the caddie's
; line, as hard as the way asks)
AUTOSW: XOR     A
        LD      (SNAP),A
        CALL    PUTTER
        LD      A,(ST+O_PUTT_FT)
        LD      L,A
        LD      H,0
        JP      Z,AUT1
        CALL    THECLUB
        CALL    CARRY
AUT1:   EX      DE,HL           ; DE: full power's way
        LD      HL,(ST+O_DIST)
        CALL    CMPHD
        LD      A,100
        JP      NC,AUT4
        LD      B,H             ; a hundred times it
        LD      C,L
        ADD     HL,HL
        ADD     HL,BC           ; 3
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL           ; 24
        ADD     HL,BC           ; 25
        ADD     HL,HL
        ADD     HL,HL
        LD      C,0
AUT2:   CALL    SUBHD
        JP      C,AUT3
        INC     C
        JP      AUT2
AUT3:   LD      A,C
        ADD     A,2
        CP      4
        JP      NC,AUT4
        LD      A,4
AUT4:   LD      (LEVEL),A
        JP      PSWING
        ENDIF

SPHOLE: DB      " HOLE ",0
SPPAR:  DB      "  PAR ",0
SPYDS:  DB      " YDS",0
SPWIND: DB      "WIND ",0
SPCALM: DB      "CALM",0
SPABOV: DB      " THE HOLE FROM ABOVE",0
SPYOUR: DB      "YOUR",0
SPS:    DB      "'S",0
SPSHOT: DB      " SHOT ",0
SPYARDS: DB     " YARDS  ",0
SPFEET: DB      " FEET  ",0
SPCLUB: DB      " CLUB ",0
SPBAR:  DB      "  THE BAR IS ",0
SPFALL: DB      "FALL ",0
SPTAKE: DB      " POWER    %  SPACE: TAKE IT",0
SPLINE: DB      " POWER    %  SPACE ON THE LINE",0
SPAIM:  DB      " ARROWS:LINE,CLUB  SPACE:SWING  M:MAP  S:CARD",0

        SECTION bss_user
PMODE:  DEFS    1               ; P_*
PLACED: DEFS    1               ; the scene the things are on
CARDUP: DEFS    1               ; the scorecard is over the hole
WANTMAP: DEFS   1
WAITSV: DEFS    1               ; the view that is to be another
AIMSV:  DEFS    1               ; the view AIM is for
CLUB:   DEFS    1
SHOTKEY: DEFS   1               ; the turn we have aimed in
PKEY:   DEFS    1
AIM:    DEFS    2               ; quarter dots
AIMSENT: DEFS   2
AIMT:   DEFS    1
HELD:   DEFS    1               ; frames the arrow has been held
TURNT:  DEFS    1               ;  and has been at the edge
TALKT:  DEFS    1               ; frames the commentary stays over our help
TNEW:   DEFS    1               ; it has just come (net.inc)
LEVSHN: DEFS    1               ; the power as it is on the screen
PUTTMP: DEFS    1
        SECTION code_user
