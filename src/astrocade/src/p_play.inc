; p_play.inc -- a hole: the picture the server drew, the words over and
; under it, the aim, the club, the swing gauge and the shot's flight.
; (src/play.c's, by way of src/coleco/play.asm: their comments say why
; things are as they are.)
;
; The gauge: FIRE starts it rising, FIRE again takes the power where it is
; (past 100 is an overswing), then a mark falls back to the line and a
; third FIRE on the line hits the ball straight: early hooks it, late
; slices it. It is timed in sixtieths of a second.
;
; The handle left and right moves the aim mark, and held at the picture's
; edge turns the view; the knob moves the mark finely; up and down change
; the club. The keypad: 4 and 6 turn the view, 5 is the hole from above
; (and back), = the scorecard, C back out of either (then out of the room).
;
; There is one bitmap and the hole's tables lie under a screen of words:
; when the picture has been covered by one (the scorecard asked for in the
; middle of a hole) the server is asked for it again (PICSCR).

        JP      PENTER          ; E_ENTER
        JP      PSTATE          ; E_STATE
        JP      PFRAME          ; E_TICK
        JP      PESC            ; E_PESC: C: A = 1 if it closed something
        JP      PTEXTEV         ; E_TEXT

P_IDLE  EQU     0
P_AIM   EQU     1
P_UP    EQU     2
P_DOWN  EQU     3
P_SENT  EQU     4
BAR_SPEED EQU   180H            ; the gauge's rows a sixtieth, 8.8: the line to 100% in a second
SNAP_LATE EQU   8               ; this late (or early) is the whole mistake, sixtieths
AIM_STEP EQU    4               ; quarter pixels a step
AIM_FIRST EQU   12              ; sixtieths the handle is held before the mark runs
SWING_FRAMES EQU 10             ; the golfer's downswing
EDGE_HOLD EQU   24              ; the handle held at the picture's edge this long turns the view
MSG_SHOW EQU    45              ; what the last shot did stays this long, four frames a count
TALK_SHOW EQU   90              ;  ...the commentary, longer to be read
KNOB_MIN EQU    2               ; the knob's least move that counts
K_MAP   EQU     5               ; the keypad's 5: the hole from above
K_CARD  EQU     K_ENT           ; =: the scorecard
T_WHITE EQU     3*4             ; a row of words' colours (the expander's pair)
T_YELLOW EQU    2*4
T_ACCENT EQU    1*4
NUMBUF  EQU     WORK+20         ; a number's digits
NUMVAL  EQU     WORK+28         ;  and its value (NUM32's four bytes)

; MINE: Z if the shot is ours.
MINE:   LD      A,(MYSEAT)
        CP      NONE
        JR      Z,MIN1
        LD      B,A
        LD      A,(ST+O_SUBJECT)
        CP      B
        RET
MIN1:   OR      A
        RET

; READY: NZ (A = 1) if the scene the server means is here, whole, and a view.
READY:  LD      A,(VWHOLE)
        OR      A
        RET     Z
        LD      A,(ST+O_SV)
        LD      B,A
        LD      A,(VHDR+SN_SV)
        CP      B
        JR      NZ,RDY1
        LD      A,(VHDR+SN_KIND)
        CP      SK_MAP
        JR      Z,RDY1
        LD      A,1
        OR      A
        RET
RDY1:   XOR     A
        RET

; ---- the words -------------------------------------------------------------------------
; A row is drawn only when what it says has changed (a sum of what goes
; into it: a STATE comes often, and a row is forty glyphs).
; SUMA: A into the running sums DE.
SUMA:   ADD     A,E
        LD      E,A
        ADD     A,D
        LD      D,A
        RET
; SUMEND: Z if the sums DE are those at HL (the row as drawn); they are
; kept there (never 0: nothing drawn).
SUMEND: LD      A,D
        OR      E
        JR      NZ,SME1
        INC     E
SME1:   LD      A,(HL)
        CP      E
        JR      NZ,SME2
        INC     HL
        LD      A,(HL)
        DEC     HL
        CP      D
        RET     Z
SME2:   LD      (HL),E
        INC     HL
        LD      (HL),D
        OR      1
        RET

; PTXT: the string at HL at line D, column E, colour pair C. E = the column
; after it; D kept.
PTXT:   PUSH    DE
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
; PNUM: HL in decimal at line D, column E, colour pair C. PNUM8: A. E = the
; column after it; D, C kept.
PNUM8:  LD      L,A
        LD      H,0
PNUM:   PUSH    DE
        PUSH    BC
        LD      (NUMVAL),HL
        LD      HL,0
        LD      (NUMVAL+2),HL
        LD      HL,NUMVAL
        LD      DE,NUMBUF
        CALL    NUM32
        POP     BC
        POP     DE
        LD      HL,NUMBUF
        PUSH    BC
        CALL    PTXT
        POP     BC
        RET
; PCAT: name C of the catalog's list B (D: the setting) into WORK. A = its
; length.
PCAT:   GOPAGE  PG_CAT,E_CSTR
        RET
; ARROW: A = the arrow's glyph for direction A (sixteenths of a turn).
ARROW:  INC     A
        SRL     A
        AND     7
        OR      80H
        RET

; THECLUB: the club shown, in A: ours while we aim, else the STATE's.
THECLUB: LD     A,(PMODE)
        OR      A
        LD      A,(ST+O_CLUB)
        RET     Z
        LD      A,(CLUB)
        RET
; PUTTER: Z if the club shown is the putter and the green's gauge is said.
PUTTER: LD      A,(ST+O_PUTT_FT)
        OR      A
        JR      Z,PUT1
        LD      B,0
        GOPAGE  PG_CAT,E_CNUM
        DEC     A
        LD      C,A
        CALL    THECLUB
        CP      C
        RET
PUT1:   OR      1
        RET

; HUD: the header and the row of words.
HUD:    CALL    HEADER
        JP      WORDS

; HEADER: the hole, its par and length, the wind, the shot clock.
HEADER: LD      DE,0
        LD      A,(ST+O_HOLE)
        CALL    SUMA
        LD      A,(ST+O_PAR)
        CALL    SUMA
        LD      A,(ST+O_YARDS)
        CALL    SUMA
        LD      A,(ST+O_YARDS+1)
        CALL    SUMA
        LD      A,(ST+O_WIND_DIR)
        CALL    SUMA
        LD      A,(ST+O_WIND_MPH)
        CALL    SUMA
        CALL    CLOCKV
        CALL    SUMA
        LD      HL,HSUM
        CALL    SUMEND
        RET     Z
        LD      D,HEADLN
        LD      C,5
        CALL    CLRLN
        LD      A,1
        LD      (TX5),A
        LD      HL,PHOLE
        LD      DE,HEADLN*256+0
        LD      C,T_WHITE
        CALL    TXTAT
        LD      A,(ST+O_HOLE)
        LD      DE,HEADLN*256+5
        LD      C,T_YELLOW
        CALL    PNUM8
        LD      HL,PPAR
        LD      DE,HEADLN*256+9
        LD      C,T_WHITE
        CALL    TXTAT
        LD      A,(ST+O_PAR)
        LD      DE,HEADLN*256+13
        LD      C,T_YELLOW
        CALL    PNUM8
        LD      HL,(ST+O_YARDS)
        LD      DE,HEADLN*256+16
        LD      C,T_YELLOW
        CALL    PNUM
        LD      HL,PYDS
        LD      DE,HEADLN*256+20
        LD      C,T_WHITE
        CALL    TXTAT
        LD      A,(ST+O_WIND_MPH)
        OR      A
        JR      Z,HDR1
        LD      HL,PWIND
        LD      DE,HEADLN*256+27
        LD      C,T_WHITE
        CALL    TXTAT
        LD      A,(ST+O_WIND_DIR)
        CALL    ARROW
        LD      DE,HEADLN*256+32
        LD      C,T_ACCENT
        CALL    CHRAT
        LD      A,(ST+O_WIND_MPH)
        LD      DE,HEADLN*256+33
        LD      C,T_YELLOW
        CALL    PNUM8
        JR      HDR2
HDR1:   LD      HL,PCALM
        LD      DE,HEADLN*256+27
        LD      C,T_WHITE
        CALL    TXTAT
HDR2:   CALL    CLOCKV
        CP      0FFH
        JR      Z,HDR3
        LD      B,2
        LD      DE,HEADLN*256+38
        LD      C,T_WHITE
        CALL    NUMAT
HDR3:   XOR     A
        LD      (TX5),A
        RET
; CLOCKV: A = the shot clock as shown (0FFH: none).
CLOCKV: LD      A,(ST+O_SUB)
        CP      SS_AIM
        LD      A,(ST+O_CLOCK)
        RET     Z
        LD      A,0FFH
        RET

; WORDS: the row under the picture: the gauge up, the power; what the last
; shot did, a while; nobody's shot, nothing (the hole from above says so);
; our shot, the club and what it carries, the way to the pin and the lie
; (on the green: the gauge's length, the way to the cup, the fall);
; another's, the name, the way and the lie.
W_POWER EQU     1
W_MSG   EQU     2
W_NONE  EQU     3
W_MINE  EQU     4
W_OTHER EQU     5
W_TALK  EQU     6
WORDS:  CALL    WKIND
        LD      (TMP0),A        ; TMP0: which it is
        LD      DE,0
        CALL    SUMA
        CALL    THECLUB
        CALL    SUMA
        LD      HL,ST+O_SUBJECT ; O_SUBJECT ... O_DIST + 1
        LD      B,O_UNIT-O_SUBJECT+1
WRD0:   LD      A,(HL)
        CALL    SUMA
        INC     HL
        DJNZ    WRD0
        LD      A,(ST+O_PUTT_FT)
        CALL    SUMA
        LD      A,(ST+O_FALL_DIR)
        CALL    SUMA
        LD      A,(ST+O_FALL_PCT)
        CALL    SUMA
        LD      HL,ST+O_MSG     ; O_MSG ... O_MSG_N
        LD      B,O_MSG_N-O_MSG+1
WRD0A:  LD      A,(HL)
        CALL    SUMA
        INC     HL
        DJNZ    WRD0A
        LD      A,(VHDR+SN_KIND)
        CALL    SUMA
        LD      A,(MYSEAT)
        CALL    SUMA
        LD      HL,HSUM+2
        CALL    SUMEND
        RET     Z
        LD      D,WORDLN
        LD      C,5
        CALL    CLRLN
        LD      A,1
        LD      (TX5),A
        LD      A,(TMP0)
        CP      W_TALK
        JP      Z,WTALK
        CP      W_POWER
        JP      Z,WPOWER
        CP      W_MSG
        JP      Z,WMSG
        CP      W_NONE
        JP      Z,WNONE
        PUSH    AF              ; our shot, or another's: the accents are the
        LD      A,(ST+O_SUBJECT) ;  subject's colour and the lie's
        CALL    SEATCL
        LD      (WORDBLK+2),A
        LD      A,(ST+O_LIE)
        CP      5
        JR      C,WRD1
        XOR     A
WRD1:   LD      E,A
        LD      D,0
        LD      HL,LIEC
        ADD     HL,DE
        LD      A,(HL)
        LD      (WORDBLK+6),A
        POP     AF
        CP      W_MINE
        JR      NZ,WOTHER
        CALL    WCLUB           ; the club and its carry
        CALL    WWAY
        CALL    PUTTER
        JR      NZ,WLIE
        LD      A,(ST+O_FALL_PCT) ; the green's fall: tenths of a per cent
        OR      A
        JP      Z,WEND
        LD      HL,PFALLS
        LD      DE,WORDLN*256+29
        LD      C,T_WHITE
        CALL    TXTAT
        LD      A,(ST+O_FALL_DIR)
        CALL    ARROW
        LD      DE,WORDLN*256+35
        LD      C,T_YELLOW
        CALL    CHRAT
        LD      A,(ST+O_FALL_PCT)
        LD      C,0FFH
WRD2:   INC     C
        SUB     10
        JR      NC,WRD2
        ADD     A,10+'0'
        LD      (NUMBUF+2),A
        LD      A,'.'
        LD      (NUMBUF+1),A
        LD      A,C
        ADD     A,'0'
        LD      (NUMBUF),A
        XOR     A
        LD      (NUMBUF+3),A
        LD      HL,NUMBUF
        LD      DE,WORDLN*256+36
        LD      C,T_YELLOW
        CALL    TXTAT
        JP      WEND
WOTHER: LD      A,(ST+O_SUBJECT) ; another's: the name, in the seat's colour
        CALL    SEATAT
        LD      DE,WORDLN*256+0
        LD      C,T_ACCENT
        LD      B,NAME_LEN
        CALL    TXTN
        CALL    WWAY
; the lie's name at the row's end, in the lie's colour
WLIE:   LD      A,(ST+O_LIE)
        LD      C,A
        LD      B,CL_LIE
        CALL    PCAT
        LD      B,A
        LD      A,TCOLS
        SUB     B
        LD      E,A
        LD      D,WORDLN
        LD      HL,WORK
        LD      C,T_ACCENT
        CALL    TXTAT
        JP      WEND
; nobody's shot: on the hole from above, that it is one
WNONE:  LD      A,(VWHOLE)
        OR      A
        JP      Z,WEND
        LD      A,(VHDR+SN_KIND)
        CP      SK_MAP
        JP      NZ,WEND
        LD      HL,PABOVE
        LD      DE,WORDLN*256+10
        LD      C,T_WHITE
        CALL    TXTAT
        JP      WEND
; the gauge up: the club, and the power taken or rising
WPOWER: CALL    WCLUB
        LD      HL,PPOWER
        LD      DE,WORDLN*256+10
        LD      C,T_WHITE
        CALL    TXTAT
        LD      A,'%'
        LD      DE,WORDLN*256+19
        LD      C,T_YELLOW
        CALL    CHRAT
        CALL    WEND
; POWERN: the power's number alone.
POWERN: LD      A,1
        LD      (TX5),A
        LD      A,(LEVEL)
        LD      B,3
        LD      DE,WORDLN*256+16
        LD      C,T_YELLOW
        CALL    NUMAT
        JR      WEND
; what the last shot did, in the row's middle, in the colour of the seat
; whose shot it was; and how far, where there is that to tell
WMSG:   LD      A,(ST+O_MSG_SEAT)
        CALL    SEATCL
        LD      (WORDBLK+2),A
        LD      (WORDBLK+6),A
        LD      A,(ST+O_MSG)
        LD      C,A
        LD      B,CL_MSG
        CALL    PCAT
        LD      (TMP1),A        ; TMP1: the words' length
        XOR     A
        LD      (NUMBUF),A
        LD      HL,(ST+O_MSG_VAL)
        LD      A,H
        OR      L
        JR      Z,WMS1
        LD      A,(ST+O_MSG)
        CP      MSG_GIMME
        JR      NC,WMS1
        LD      (NUMVAL),HL     ; "235Y"
        LD      HL,0
        LD      (NUMVAL+2),HL
        LD      HL,NUMVAL
        LD      DE,NUMBUF
        CALL    NUM32
        EX      DE,HL
        LD      (HL),'Y'
        INC     HL
        LD      (HL),0
WMS1:   LD      HL,NUMBUF
        CALL    STRLEN
        LD      C,A             ; C: the number's length (0: none)
        OR      A
        JR      Z,WMS2
        INC     A               ; (and a space before it)
WMS2:   LD      B,A
        LD      A,(TMP1)
        ADD     A,B
        LD      B,A
        LD      A,TCOLS
        SUB     B
        JR      NC,WMS3
        XOR     A
WMS3:   SRL     A
        LD      E,A             ; E: where the words begin
        LD      D,WORDLN
        PUSH    BC
        LD      HL,WORK
        LD      C,T_ACCENT
        CALL    PTXT
        POP     BC
        LD      A,C
        OR      A
        JR      Z,WEND
        INC     E
        LD      HL,NUMBUF
        LD      C,T_YELLOW
        CALL    TXTAT
WEND:   XOR     A
        LD      (TX5),A
        RET

; the commentary, in the row's middle
WTALK:  LD      HL,GBSAVE
        LD      D,WORDLN
        LD      C,T_WHITE
        CALL    CENTRE
        JP      WEND
; TALKQ: NZ if there is commentary to show.
TALKQ:  LD      A,(WFLG)
        AND     WF_TALK
        RET     Z
        LD      A,(GBSAVE)
        OR      A
        RET
; PTEXTEV: the server's words came: the commentary is said a while, in the
; place of what the last shot did (our own aim, club and power keep the row).
PTEXTEV: LD     A,(CARDUP)
        OR      A
        JR      Z,PTV1
        GOPAGE  PG_CARD,E_TEXT
        RET
PTV1:   CALL    TALKQ
        JR      Z,PTV2
        LD      A,TALK_SHOW
        LD      (MSGTM),A
PTV2:   LD      HL,0            ; (the row is drawn again, whatever it is)
        LD      (HSUM+2),HL
        JP      WORDS
; WKIND: A = which row of words it is (W_*).
WKIND:  LD      A,(PMODE)
        CP      P_UP
        JR      Z,WKP
        CP      P_DOWN
        JR      NZ,WK1
WKP:    LD      A,W_POWER
        RET
WK1:    LD      A,(MSGTM)
        OR      A
        JR      Z,WK2
        CALL    TALKQ
        JR      Z,WK1A
        LD      A,(PMODE)       ; (our own shot: the row is ours)
        OR      A
        JR      NZ,WK2
        LD      A,W_TALK
        RET
WK1A:   LD      A,(ST+O_MSG)
        OR      A
        JR      Z,WK2
        LD      A,(ST+O_MSG_SEAT)
        CP      SEATS
        JR      NC,WK2
        LD      A,W_MSG
        RET
WK2:    LD      A,(ST+O_SUBJECT)
        CP      SEATS
        JR      C,WK3
        LD      A,W_NONE
        RET
WK3:    CALL    MINE
        LD      A,W_MINE
        RET     Z
        LD      A,W_OTHER
        RET

; WCLUB: the club shown at the row's start, and what it carries: yards at
; full power, or (the putter on the green) the feet a full gauge rolls it.
WCLUB:  CALL    THECLUB
        LD      C,A
        LD      B,CL_CLUB
        CALL    PCAT
        LD      HL,WORK
        LD      DE,WORDLN*256+0
        LD      C,T_WHITE
        CALL    TXTAT
        CALL    PUTTER
        JR      NZ,WCL1
        LD      A,(ST+O_PUTT_FT)
        LD      DE,WORDLN*256+3
        LD      C,T_WHITE
        CALL    PNUM8
        LD      HL,PFT
        JP      PTXT
WCL1:   CALL    THECLUB
        LD      C,A
        LD      B,1
        GOPAGE  PG_CAT,E_CNUM
        LD      DE,WORDLN*256+3
        LD      C,T_WHITE
        CALL    PNUM
        LD      HL,PY
        JP      PTXT
; WWAY: how far the pin is (the cup, in feet, on the green).
WWAY:   LD      HL,(ST+O_DIST)
        LD      DE,WORDLN*256+10
        LD      C,T_YELLOW
        CALL    PNUM
        LD      A,(ST+O_UNIT)
        OR      A
        JR      NZ,WWY1
        LD      HL,PY
        CALL    PTXT
        INC     E
        LD      HL,PTOPIN
        LD      C,T_WHITE
        JP      TXTAT
WWY1:   LD      HL,PFT
        CALL    PTXT
        INC     E
        LD      HL,PTOCUP
        LD      C,T_WHITE
        JP      TXTAT

; SEATAT: HL = seat A's record. SEATCL: A = seat A's colour (white: none
; such).
SEATAT: LD      L,A
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      DE,ST+O_SEATS
        ADD     HL,DE
        RET
SEATCL: CP      SEATS
        JR      C,SCL1
        LD      A,07H
        RET
SCL1:   ADD     A,SEATC AND 0FFH
        LD      L,A
        LD      A,SEATC/256
        ADC     A,0
        LD      H,A
        LD      A,(HL)
        RET

; ---- the things on the picture -----------------------------------------------------------
; AIMWANT: the aim mark as it should be: B = 1 on (0: nowhere), C its
; pixel, D its row.
AIMWANT: LD     BC,0
        LD      D,0
        CALL    READY
        JR      Z,AMW9
        LD      A,(PLAYING)
        OR      A
        JR      NZ,AMW9
        LD      A,(ST+O_SUBJECT)
        CP      NONE
        JR      Z,AMW9
        LD      A,(PMODE)
        OR      A
        JR      NZ,AMW1
        LD      A,(ST+O_SUB)
        CP      SS_AIM
        JR      NZ,AMW9
        LD      HL,(ST+O_AIMX)
        JR      AMW2
AMW1:   LD      HL,(AIM)
AMW2:   SRL     H               ; (quarter pixels)
        RR      L
        SRL     H
        RR      L
        LD      C,L
        LD      B,1
        LD      A,(VHDR+SN_AIMROW)
        LD      D,A
        RET
AMW9:   LD      BC,0
        LD      D,0
        RET
; SHOWAIM: the aim mark where it should be, or nowhere: drawn again only
; if that is not where it is.
SHOWAIM: CALL   AIMWANT
        LD      A,(AMON)
        CP      B
        JR      NZ,SHA1
        OR      A
        RET     Z
        LD      A,(AMX)
        CP      C
        JR      NZ,SHA1
        LD      A,(AMY)
        CP      D
        RET     Z
SHA1:   PUSH    BC
        PUSH    DE
        GOPAGE  PG_VIEW,E_AOFF
        POP     DE
        POP     BC
        LD      A,B
        LD      (AMON),A
        LD      A,C
        LD      (AMX),A
        LD      A,D
        LD      (AMY),A
        GOPAGE  PG_VIEW,E_AON
        RET

; FIXSEAT: the golfer's colour in the picture's bands is that of whose shot
; it was when the scene came: made the colour of whose shot it is.
FIXSEAT: LD     A,(ST+O_SUBJECT)
        CP      SEATS
        RET     NC
        LD      HL,SHSEAT
        CP      (HL)
        RET     Z
        LD      C,A
        LD      A,(HL)
        LD      (HL),C
        CALL    SEATCL
        LD      B,A             ; B: the colour it was
        LD      A,C
        CALL    SEATCL
        LD      C,A             ; C: the colour it is to be
        GOPAGE  PG_VIEW,E_SEAT
        RET

; POSE: the golfer in pose A.
POSE:   LD      HL,POSED
        CP      (HL)
        RET     Z
        LD      (HL),A
        LD      C,A
        LD      A,(ST+O_SUBJECT)
        LD      (POSEDS),A
        LD      A,(GFON)        ; (no golfer on this picture)
        OR      A
        RET     Z
        LD      A,C
        LD      (GFPOSE),A
        GOPAGE  PG_VIEW,E_TOFF
        GOPAGE  PG_VIEW,E_TON
        RET

; PLACE: the scene is whole: the ball, the golfer and the aim mark go on it
; (the pin is in the picture).
PLACE:  LD      A,(VHDR+SN_SV)
        LD      (PLACED),A
        CALL    FIXSEAT
        XOR     A
        LD      (GFON),A
        LD      (AMON),A
        LD      (BLON),A
        DEC     A
        LD      (POSED),A
        LD      A,(VHDR+SN_KIND)
        CP      SK_MAP
        JR      NZ,PLV
        LD      A,(MYSEAT)      ; the map: our ball
        CP      NONE
        JR      Z,PLON
        CALL    SEATAT
        PUSH    HL
        POP     IX
        LD      A,(IX+S_FLAGS)
        AND     SF_USED
        JR      Z,PLON
        LD      A,(IX+S_MAPX+1)
        OR      A
        JR      NZ,PLON
        LD      A,(IX+S_MAPX)
        LD      (BLX),A
        LD      A,(IX+S_MAPY)
        LD      (BLY),A
        LD      A,2
        LD      (BLON),A
        JR      PLON
PLV:    LD      HL,(VHDR+SN_BALLX)
        LD      A,H
        OR      A
        JR      NZ,PLA          ; (none, or off the picture)
        LD      A,L
        LD      (BLX),A
        LD      A,(VHDR+SN_BALLY)
        LD      (BLY),A
        LD      A,2
        LD      (BLON),A
        LD      A,(VHDR+SN_KIND) ; a view: the golfer beside it, at address
        OR      A
        JR      NZ,PLA
        LD      A,(BLX)
        SUB     GOLFDX
        JR      NC,PLV1
        XOR     A
PLV1:   LD      (GFX),A
        LD      A,(BLY)
        SUB     GOLFDY
        JR      NC,PLV2
        XOR     A
PLV2:   LD      (GFY),A
        XOR     A
        LD      (GFPOSE),A
        LD      (POSED),A
        INC     A
        LD      (GFON),A
        LD      A,(ST+O_SUBJECT)
        LD      (POSEDS),A
PLA:    CALL    AIMWANT
        LD      A,B
        LD      (AMON),A
        LD      A,C
        LD      (AMX),A
        LD      A,D
        LD      (AMY),A
PLON:   GOPAGE  PG_VIEW,E_TON
        LD      HL,FLAGS        ; ...and the picture shows, its things on it
        SET     3,(HL)          ; FL_SHOW
        RET

; BEGAIM: it is our shot: the caddie's club and line to begin with.
BEGAIM: LD      A,P_AIM
        LD      (PMODE),A
        LD      A,(ST+O_CLUB)
        LD      (CLUB),A
        LD      HL,(ST+O_AIMX)
        LD      (AIM),HL
        LD      (AIMSENT),HL
        XOR     A
        LD      (LEVEL),A
        LD      A,(KNOB)
        LD      (KNOB0),A
        CALL    BAROFF
        SND     UI_TURN
        RET

; BAROFF: the gauge down. BARSET: up, or drawn again: A its rows, C its
; mark's rows from the line (over it, or under: signed; 80H: no mark).
BAROFF: LD      A,(FLAGS)
        AND     FL_GAUGE
        RET     Z
        GOPAGE  PG_VIEW,E_GDN
        RET
BARSET: LD      B,A
        LD      A,C
        CP      80H
        JR      NZ,BST1
        LD      C,0
        JR      BST4
BST1:   BIT     7,A
        JR      Z,BST2
        CP      0-GLOW          ; (under the gauge's foot: at it)
        JR      NC,BST3
        LD      A,0-GLOW
        JR      BST3
BST2:   CP      GMAX+1
        JR      C,BST3
        LD      A,GMAX
BST3:   ADD     A,GLOW+1
        LD      C,A
BST4:   GOPAGE  PG_VIEW,E_GUP
        RET

; PICSCR: the picture's screen, empty, none of its words drawn. If the
; scene the STATE means has come already (it went by while a screen of
; words was up, or the words went over it) it is asked for again: RESYNC
; brings the state, the scene and any script, whole.
PICSCR: CALL    PLAYUP
        CALL    TALKQ           ; (the commentary that came along: said)
        JR      Z,PIC0
        LD      A,TALK_SHOW
        LD      (MSGTM),A
PIC0:   XOR     A
        LD      (VWHOLE),A
        LD      (TDRAWN),A
        LD      (GFON),A
        LD      (AMON),A
        LD      (BLON),A
        LD      (PLACED),A
        LD      HL,HSUM
        LD      B,4
PIC1:   LD      (HL),A
        INC     HL
        DJNZ    PIC1
        LD      A,VS_OVER       ; (no scene is arriving)
        LD      (VST),A
        LD      A,0FFH
        LD      (PALROW),A
        LD      A,(NVSV)
        OR      A
        RET     Z               ; none yet: it will come
        LD      B,A
        LD      A,(ST+O_SV)
        CP      B
        RET     NZ              ; the one before: this one will come
PICAGN: LD      A,1
        LD      (VWANT),A
        XOR     A
        LD      (VWAIT),A
        LD      (VWHOLE),A
        GOPAGE  PG_NET,E_RESYNC
        RET

PENTER: XOR     A
        LD      (PMODE),A
        LD      (PLAYING),A
        LD      (CARDUP),A
        LD      (WANTMAP),A
        LD      (WAITSV),A
        LD      (SWINGT),A
        LD      (MSGTM),A
        DEC     A
        LD      (SHOTKEY),A
        LD      A,(ST+O_MSG_N)  ; (what was said before we came is not news)
        LD      (HUDN),A
        LD      A,2
        LD      (SIZE),A
        CALL    PICSCR
        ; fall into PSTATE

; PSTATE: a new STATE came.
PSTATE: LD      A,(CARDUP)
        OR      A
        JR      Z,PST0
        GOPAGE  PG_CARD,E_STATE
        RET
PST0:   LD      A,(ST+O_HOLE)   ; a turn is a seat's stroke on a hole: a new one starts our aim
        RRCA
        RRCA
        AND     0C0H
        LD      B,A
        LD      A,(ST+O_SUBJECT)
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,B
        LD      B,A
        LD      A,(ST+O_STROKE)
        ADD     A,B
        LD      (PKEY),A
        CALL    MINE
        JR      NZ,PTOTH
        LD      A,(ST+O_SUB)
        CP      SS_AIM
        JR      NZ,PTOTH
        LD      A,(PMODE)
        OR      A
        JR      NZ,PT2
        LD      A,(PLAYING)
        OR      A
        JR      NZ,PT2
        LD      A,(SHOTKEY)
        LD      B,A
        LD      A,(PKEY)
        CP      B
        JR      Z,PT2
        LD      (SHOTKEY),A
        CALL    BEGAIM
        JR      PT2
PTOTH:  LD      A,(PMODE)       ; no longer ours (the clock, or the hole ended)
        OR      A
        JR      Z,PT2
        CP      P_SENT
        JR      NZ,PT1
        LD      A,(ST+O_SUB)
        CP      SS_FLY
        JR      Z,PT2
PT1:    XOR     A
        LD      (PMODE),A
        DEC     A               ; (stood up in our turn and sat down again: our
        LD      (SHOTKEY),A     ;  aim begins anew)
        CALL    BAROFF
PT2:    LD      A,(PMODE)       ; our swing was answered and there is nothing to play: aim again
        CP      P_SENT
        JR      NZ,PT3
        LD      A,(ST+O_SUB)
        CP      SS_AIM
        JR      NZ,PT3
        CALL    MINE
        JR      NZ,PT3
        LD      A,(ACKED)
        OR      A
        JR      Z,PT3
        LD      A,(PLAYING)
        LD      HL,SEGRDY
        OR      (HL)
        JR      NZ,PT3
        LD      A,(SHOTKEY)
        LD      B,A
        LD      A,(PKEY)
        CP      B
        JR      Z,PT3
        LD      (SHOTKEY),A
        CALL    BEGAIM
PT3:    LD      A,(ST+O_MSG_N)  ; something new happened: said a while
        LD      HL,HUDN
        CP      (HL)
        JR      Z,PT4
        LD      (HL),A
        LD      A,MSG_SHOW
        LD      (MSGTM),A
PT4:    CALL    PLACED_         ; the picture as placed: whose shot it is now
        JR      NZ,PT5
        CALL    FIXSEAT
PT5:    CALL    HUD
        CALL    READY
        RET     Z
        CALL    PLACED_
        RET     NZ
        LD      A,(PLAYING)
        OR      A
        RET     NZ
        LD      A,(ST+O_SUBJECT) ; the next player from the same spot: the picture is the
        CP      NONE            ; same one, the golfer is not (at address)
        JR      Z,PT6
        LD      B,A
        LD      A,(POSEDS)
        CP      B
        JR      Z,PT6
        LD      A,(PMODE)
        CP      P_UP
        JR      NC,PT6
        LD      A,0FFH
        LD      (POSED),A
        XOR     A
        CALL    POSE
PT6:    JP      SHOWAIM
; PLACED_: Z if the scene that is whole is the one the things are on.
PLACED_: LD     A,(VWHOLE)
        OR      A
        JR      Z,PLC1
        LD      A,(VHDR+SN_SV)
        LD      B,A
        LD      A,(PLACED)
        CP      B
        RET
PLC1:   OR      1
        RET

; PBACK: the scorecard closes: the hole again.
PBACK:  XOR     A
        LD      (CARDUP),A
        CALL    PICSCR
        JP      PSTATE

; PESC: C: A = 1 if it closed something (the card, the map).
PESC:   LD      A,(CARDUP)
        OR      A
        JR      Z,PES1
        CALL    PBACK
        LD      A,1
        RET
PES1:   LD      A,(WANTMAP)
        OR      A
        RET     Z
        XOR     A
        LD      (WANTMAP),A
        LD      (AARG),A        ; (SK_VIEW)
        LD      BC,ACT_VIEW*256+1
        CALL    ACTQ
        LD      A,1
        RET

; ---- the script ------------------------------------------------------------------------
; PSCRIPT: a segment is ready: play it, once the scene is whole.
PSCRIPT: LD     A,(SEGRDY)
        OR      A
        RET     Z
        CALL    READY
        RET     Z
        LD      A,(PLAYING)
        OR      A
        RET     NZ
        LD      (SPC),A
        LD      (NFLY),A
        LD      (SCWAIT),A
        INC     A
        LD      (PLAYING),A
        LD      A,(PMODE)
        OR      A
        JR      Z,PSR1
        XOR     A
        LD      (PMODE),A
        CALL    BAROFF
PSR1:   CALL    SHOWAIM         ; (nowhere, while a shot is played)
        JP      WORDS

; DRAWBALL: the ball where the script has it (nowhere: hidden, or off the
; picture).
DRAWBALL: GOPAGE PG_VIEW,E_BOFF
        LD      A,(SIZE)
        AND     7FH
        LD      B,A
        LD      HL,(BXI)
        LD      A,H
        OR      A
        JR      Z,DBL1
        LD      B,0
DBL1:   LD      A,L
        CP      PICW
        JR      C,DBL2
        LD      B,0
DBL2:   LD      (BLX),A
        LD      A,(BYF+1)
        CP      PICH
        JR      C,DBL3
        LD      B,0
DBL3:   LD      (BLY),A
        LD      A,B
        LD      (BLON),A
        GOPAGE  PG_VIEW,E_BON
        RET

; FLY: a frame of flight: x (pixels, and an 8-bit fraction) and y (8.8)
; each by its speed.
FLY:    LD      HL,BXF
        LD      A,(VX)
        ADD     A,(HL)
        LD      (HL),A          ; (the carry is kept to the ADC)
        LD      A,(VX+1)
        LD      E,A
        LD      D,0
        BIT     7,A
        JR      Z,FLY1
        DEC     D
FLY1:   LD      HL,(BXI)
        ADC     HL,DE
        LD      (BXI),HL
        LD      HL,(BYF)
        LD      DE,(VY)
        ADD     HL,DE
        LD      (BYF),HL
        RET

; SFRAME: one frame of the script.
SFRAME: LD      A,(SWINGT)
        OR      A
        JR      Z,SFR1
        DEC     A
        LD      (SWINGT),A
        CP      SWING_FRAMES/2
        JR      NZ,SFR0
        LD      A,3
        CALL    POSE
SFR0:   LD      A,(SWINGT)
        OR      A
        RET     NZ
        LD      A,4
        JP      POSE
SFR1:   LD      A,(NFLY)
        OR      A
        JR      Z,SFR2
        DEC     A
        LD      (NFLY),A
        CALL    FLY
        JP      DRAWBALL
SFR2:   LD      A,(SCWAIT)
        OR      A
        JR      Z,SFOP
        DEC     A
        LD      (SCWAIT),A
        RET
SFOP:   LD      A,(SEGLEN)      ; (past its end: no script)
        LD      B,A
        LD      A,(SPC)
        CP      B
        JP      NC,SFEND
        ADD     A,SCRIPT AND 0FFH
        LD      L,A
        LD      A,SCRIPT/256
        ADC     A,0
        LD      H,A
        PUSH    HL
        POP     IX              ; IX: the op
        LD      A,(IX+0)
        OR      A
        JP      Z,SFEND         ; OP_END
        CP      OP_SET
        JR      NZ,SFR3
        LD      A,(IX+1)        ; x(3) y(2) (and the shadow's y: there is none here)
        LD      (BXF),A
        LD      L,(IX+2)
        LD      H,(IX+3)
        LD      (BXI),HL
        LD      L,(IX+4)
        LD      H,(IX+5)
        LD      (BYF),HL
        LD      A,8
        CALL    SFADV
        CALL    DRAWBALL
        JR      SFOP
SFR3:   CP      OP_FLY
        JR      NZ,SFR4
        LD      A,(IX+1)
        DEC     A
        LD      (NFLY),A
        LD      L,(IX+2)
        LD      H,(IX+3)
        LD      (VX),HL
        LD      L,(IX+4)
        LD      H,(IX+5)
        LD      (VY),HL
        LD      A,8
        CALL    SFADV
        CALL    FLY
        JP      DRAWBALL
SFR4:   CP      OP_SIZE
        JR      NZ,SFR5
        LD      A,(IX+1)
        LD      (SIZE),A
        LD      A,2
        CALL    SFADV
        CALL    DRAWBALL
        JR      SFOP
SFR5:   CP      OP_SOUND
        JR      NZ,SFR6
        LD      A,2
        CALL    SFADV
        LD      A,(IX+1)
        CALL    SNDQUE
        JP      SFOP
SFR6:   CP      OP_WAIT
        JR      NZ,SFR7
        LD      A,(IX+1)
        DEC     A
        LD      (SCWAIT),A
        LD      A,2
        JR      SFADV
SFR7:   CP      OP_SWING
        JR      NZ,SFEND        ; not a script: end it
        LD      A,1
        CALL    SFADV
        LD      A,SWING_FRAMES
        LD      (SWINGT),A
        LD      A,2
        JP      POSE
SFEND:  XOR     A
        LD      (PLAYING),A
        GOPAGE  PG_NET,E_DONE
        RET
; SFADV: the script's place, A bytes on.
SFADV:  LD      HL,SPC
        ADD     A,(HL)
        LD      (HL),A
        RET

; ---- our shot --------------------------------------------------------------------------
; SWING: the shot goes: the club, where the aim mark was, the power, the
; timing (A: signed, 100 the whole mistake) and the scene it was aimed in.
SWING:  LD      (AARG+4),A
        LD      A,(CLUB)
        LD      (AARG),A
        LD      HL,(AIM)
        LD      (AARG+1),HL
        LD      A,(LEVEL)
        LD      (AARG+3),A
        LD      A,(VHDR+SN_SV)
        LD      (AARG+5),A
        LD      BC,ACT_SWING*256+6
        CALL    ACTQ
        LD      A,P_SENT
        LD      (PMODE),A
        RET

; the power a gauge so many rows high is: its height squared
; (rows * rows / 81, 120 at most)
PWTAB:  DB      0,0,0,0,0,0,0,0,0,1
        DB      1,1,1,2,2,2,3,3,4,4
        DB      4,5,5,6,7,7,8,9,9,10
        DB      11,11,12,13,14,15,16,16,17,18
        DB      19,20,21,22,23,25,26,27,28,29
        DB      30,32,33,34,36,37,38,40,41,42
        DB      44,45,47,49,50,52,53,55,57,58
        DB      60,62,64,65,67,69,71,73,75,77
        DB      79,81,83,85,87,89,91,93,95,97
        DB      100,102,104,106,109,111,113,116,118,120

; TICKS: B = the sixtieths since the last pass (six at the most).
TICKS:  LD      A,(DTICK)
        CP      7
        JR      C,TCK1
        LD      A,6
TCK1:   LD      B,A
        RET

; BARF: the gauge goes by the clock (sixtieths), not by how often we get
; here: a slow pass moves it further, never slower.
BARF:   CALL    TICKS
        LD      A,(PMODE)
        CP      P_UP
        JP      NZ,BDOWN
        LD      A,B
        OR      A
        JR      Z,BRF3
BRF1:   PUSH    BC
        LD      HL,(BARP)
        LD      A,(BARDIR)
        OR      A
        JR      Z,BRFDN
        LD      DE,BAR_SPEED
        ADD     HL,DE
        LD      DE,GMAX*256
        OR      A
        SBC     HL,DE
        ADD     HL,DE           ; (CY: under the top)
        JR      C,BRF2
        EX      DE,HL           ; the top: and down again
        XOR     A
        LD      (BARDIR),A
        JR      BRF2
BRFDN:  LD      DE,BAR_SPEED+1
        OR      A
        SBC     HL,DE
        JR      C,BFELL
        INC     HL
BRF2:   LD      (BARP),HL
        POP     BC
        DJNZ    BRF1
BRF3:   LD      A,(LEVEL)
        LD      (TMP1),A        ; TMP1: the level it was
        LD      A,(BARP+1)
        LD      E,A
        LD      D,0
        LD      HL,PWTAB
        ADD     HL,DE
        LD      A,(HL)
        LD      (LEVEL),A
        LD      A,(BARP+1)
        LD      C,80H
        CALL    BARSET
        LD      A,(BARP+1)      ; the golfer's backswing, as the gauge rises
        LD      B,2
        CP      61
        JR      NC,BRF4
        DEC     B
        CP      21
        JR      NC,BRF4
        DEC     B
BRF4:   LD      A,B
        CALL    POSE
        LD      A,(EVBTN)
        OR      A
        JR      Z,BRF6
        LD      A,P_DOWN        ; the power is taken; the mark falls to the line as fast as it rose
        LD      (PMODE),A
        LD      HL,(BARP)
        LD      DE,BAR_SPEED-1
        ADD     HL,DE
        LD      DE,BAR_SPEED
        LD      B,0FFH
BRF5:   INC     B
        OR      A
        SBC     HL,DE
        JR      NC,BRF5
        LD      A,B
        LD      (FALLN),A
        XOR     A
        LD      (FALLT),A
        LD      A,(LEVEL)
        OR      A
        JR      NZ,BRF5A
        INC     A
        LD      (LEVEL),A
BRF5A:  SND     UI_SELECT
        JP      POWERN
BRF6:   LD      A,(LEVEL)
        LD      HL,TMP1
        CP      (HL)
        RET     Z
        JP      POWERN
BFELL:  POP     BC              ; it fell back: no swing
        LD      A,P_AIM
        LD      (PMODE),A
        CALL    BAROFF
        XOR     A
        CALL    POSE
        JP      WORDS
BDOWN:  LD      A,(FALLT)
        ADD     A,B
        LD      (FALLT),A
        LD      HL,FALLN
        SUB     (HL)
        LD      C,A             ; C: how late (sixtieths; early is under 0)
        JP      P,BDN1
        NEG
BDN1:   LD      B,A             ; B: by how much
        ADD     A,A
        ADD     A,B
        SRL     A
        LD      E,A             ; E: the mark's rows from the line
        BIT     7,C
        JR      NZ,BDN2         ; (early: over the line)
        NEG
BDN2:   PUSH    BC
        PUSH    DE
        LD      C,A
        LD      A,(BARP+1)
        CALL    BARSET
        POP     DE
        POP     BC
        LD      A,(EVBTN)
        OR      A
        JR      NZ,BDN3
        BIT     7,C
        RET     NZ
        LD      A,E             ; never caught: at the gauge's foot it goes
        CP      GLOW
        RET     C
BDN3:   LD      A,B
        CP      SNAP_LATE+1
        JR      C,BDN4
        LD      A,SNAP_LATE
BDN4:   LD      B,A
        OR      A
        LD      A,UI_GO
        JR      Z,BDN5
        LD      A,UI_SELECT
BDN5:   PUSH    BC
        CALL    SNDQUE
        POP     BC
        LD      A,B             ; (100 / SNAP_LATE: 12 each)
        ADD     A,A
        ADD     A,B
        ADD     A,A
        ADD     A,A
        BIT     7,C
        JR      Z,BDN6
        NEG
BDN6:   JP      SWING

; AUTOSW (the rigs' hook, PLAUTO): the shot is played for us, the caddie's
; club along the caddie's line, as hard as the distance asks.
AUTOSW: LD      A,(CLUB)
        LD      C,A
        LD      B,1
        GOPAGE  PG_CAT,E_CNUM
        EX      DE,HL           ; DE: the club's carry
        PUSH    DE
        CALL    PUTTER
        POP     DE
        LD      HL,(ST+O_DIST)  ; HL: how far
        JR      NZ,AUT1
        LD      A,(ST+O_PUTT_FT) ; the putter: the gauge is so many feet
        LD      E,A
        LD      D,0
        INC     HL
        INC     HL
AUT1:   LD      A,D
        OR      E
        JR      Z,AUTF
        PUSH    HL
        OR      A
        SBC     HL,DE
        POP     HL
        JR      NC,AUTF
        PUSH    DE              ; how far * 100 / the carry
        LD      D,H
        LD      E,L
        ADD     HL,HL
        ADD     HL,DE
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE           ; x25
        ADD     HL,HL
        ADD     HL,HL
        POP     DE
        LD      B,0FFH
AUT2:   INC     B
        OR      A
        SBC     HL,DE
        JR      NC,AUT2
        LD      A,B
        CP      4
        JR      NC,AUT3
        LD      A,4
        JR      AUT3
AUTF:   LD      A,100
AUT3:   LD      (LEVEL),A
        XOR     A
        JP      SWING

; AIMCLAMP: HL (signed) held to the aim mark's lowest and highest places.
AIMCLAMP: BIT   7,H
        JR      NZ,ACL1
        LD      DE,(VHDR+SN_AIMLO)
        OR      A
        SBC     HL,DE
        ADD     HL,DE
        JR      NC,ACL2
ACL1:   LD      HL,(VHDR+SN_AIMLO)
        RET
ACL2:   EX      DE,HL
        LD      HL,(VHDR+SN_AIMHI)
        OR      A
        SBC     HL,DE
        ADD     HL,DE
        RET     C               ; (past the highest: it)
        EX      DE,HL
        RET

; AIMF: the handle left and right moves the aim mark (held at the
; picture's edge, or the keypad's 4 and 6: the view turns), the knob moves
; it finely, up and down changes the club, FIRE starts the gauge.
AIMF:   LD      A,(PLAUTO)
        OR      A
        JP      NZ,AUTOSW
        LD      A,(KNOB)        ; the knob: a quarter pixel a step
        LD      HL,KNOB0
        SUB     (HL)
        LD      E,A
        JP      P,AMF0
        NEG
AMF0:   CP      KNOB_MIN
        JR      C,AMF0A
        LD      A,(KNOB)
        LD      (HL),A
        LD      D,0
        BIT     7,E
        JR      Z,AMF0B
        DEC     D
AMF0B:  LD      HL,(AIM)
        ADD     HL,DE
        CALL    AIMCLAMP
        LD      (AIM),HL
AMF0A:  LD      A,(INDIR)
        AND     D_LEFT|D_RIGHT
        JR      NZ,AMF1
        XOR     A
        LD      (HELD),A
        LD      (TURNT),A
        JP      AMKEYS
AMF1:   LD      HL,HELD         ; a push moves the mark a pixel; held, it runs
        LD      A,(HL)
        INC     A
        JR      Z,AMF2
        LD      (HL),A
AMF2:   LD      A,(HL)
        CP      1
        JR      Z,AMF3
        CP      AIM_FIRST+1
        JR      C,AMKEYS
AMF3:   LD      A,(INDIR)
        AND     D_LEFT
        JR      Z,AMRIGHT
        LD      HL,(VHDR+SN_AIMLO)
        LD      DE,AIM_STEP
        ADD     HL,DE
        EX      DE,HL
        LD      HL,(AIM)
        OR      A
        SBC     HL,DE
        LD      C,0
        JR      C,AMEDGE
        LD      HL,(AIM)
        LD      DE,0-AIM_STEP
        ADD     HL,DE
        LD      (AIM),HL
        XOR     A
        LD      (TURNT),A
        JR      AMKEYS
AMRIGHT: LD     HL,(AIM)
        LD      DE,AIM_STEP
        ADD     HL,DE
        EX      DE,HL
        LD      HL,(VHDR+SN_AIMHI)
        OR      A
        SBC     HL,DE
        LD      C,1
        JR      C,AMEDGE
        LD      (AIM),DE
        XOR     A
        LD      (TURNT),A
        JR      AMKEYS
AMEDGE: LD      HL,TURNT
        INC     (HL)
        LD      A,(HL)
        CP      EDGE_HOLD+1
        JR      C,AMKEYS
        LD      A,(VHDR+SN_KIND)
        OR      A
        JR      NZ,AMKEYS
        LD      A,C
        JR      AMTURN
AMKEYS: LD      A,(EVKEY)
        CP      4
        JR      Z,AMK1
        CP      6
        JR      NZ,AMCLUB
AMK1:   LD      C,A
        LD      A,(VHDR+SN_KIND)
        OR      A
        JR      NZ,AMCLUB
        LD      A,C
        SUB     4               ; 4: left (0); 6: right (1)
        RRCA
AMTURN: LD      (AARG),A
        LD      BC,ACT_TURN*256+1
        CALL    ACTQ
        LD      A,(VHDR+SN_SV)  ; no swing until the turned view is here
        LD      (WAITSV),A
        XOR     A
        LD      (TURNT),A
        SND     UI_TICK
        RET
AMCLUB: LD      A,(PRVDIR)      ; (a push: this frame's, not the last's)
        CPL
        LD      C,A
        LD      A,(INDIR)
        AND     C
        LD      C,A
        AND     D_UP
        JR      Z,AMC1
        LD      A,(CLUB)
        OR      A
        JR      Z,AMMARK
        DEC     A
        JR      AMC2
AMC1:   LD      A,C
        AND     D_DOWN
        JR      Z,AMMARK
        LD      B,0
        GOPAGE  PG_CAT,E_CNUM
        LD      B,A
        LD      A,(CLUB)
        INC     A
        CP      B
        JR      NC,AMMARK
AMC2:   LD      (CLUB),A
        LD      (AARG),A
        LD      BC,ACT_CLUB*256+1
        CALL    ACTQ
        SND     UI_TICK
        CALL    WORDS
AMMARK: CALL    SHOWAIM
        LD      HL,(AIM)        ; the others see the mark move
        LD      DE,(AIMSENT)
        OR      A
        SBC     HL,DE
        JR      Z,AMFIRE
        LD      HL,AIMT
        INC     (HL)
        LD      A,(HL)
        CP      30
        JR      C,AMFIRE
        LD      A,(AQN)         ; (never ahead of something that matters more)
        OR      A
        JR      NZ,AMFIRE
        LD      (HL),A
        LD      HL,(AIM)
        LD      (AIMSENT),HL
        LD      (AARG),HL
        LD      BC,ACT_AIM*256+2
        CALL    ACTQ
AMFIRE: LD      A,(EVBTN)
        OR      A
        RET     Z
        LD      A,P_UP
        LD      (PMODE),A
        XOR     A
        LD      (LEVEL),A
        LD      H,A
        LD      L,A
        LD      (BARP),HL
        INC     A
        LD      (BARDIR),A
        XOR     A
        LD      C,80H
        CALL    BARSET
        SND     UI_SELECT
        JP      WORDS

; ---- a frame ---------------------------------------------------------------------------
PFRAME: LD      A,(CARDUP)
        OR      A
        JR      Z,PFR1
        LD      A,(EVKEY)       ; the card over the hole: = or the trigger closes it
        CP      K_CARD
        JP      Z,PBACK
        LD      A,(EVBTN)
        OR      A
        JP      NZ,PBACK
        GOPAGE  PG_CARD,E_TICK
        RET
PFR1:   LD      A,(MSGTM)        ; what the last shot did: a while, then the row again
        OR      A
        JR      Z,PFR1A
        LD      A,(FRAMES)
        AND     3
        JR      NZ,PFR1A
        LD      HL,MSGTM
        DEC     (HL)
        CALL    Z,WORDS
PFR1A:  LD      A,(VWANT)       ; the picture asked for again, and not here: ask again
        OR      A
        JR      Z,PFR1B
        LD      HL,VWAIT
        INC     (HL)
        LD      A,(HL)
        CP      240
        JR      C,PFR1B
        LD      (HL),0
        GOPAGE  PG_NET,E_RESYNC
PFR1B:  LD      A,(VWANT)       ; no scene here and none coming, and the one the
        LD      HL,VWHOLE       ;  STATE means has gone by (the STATE came after
        OR      (HL)            ;  it, with words up): asked for again
        JR      NZ,PFR1C
        LD      A,(VST)
        CP      VS_OVER
        JR      NZ,PFR1C
        LD      A,(NVSV)
        OR      A
        JR      Z,PFR1C
        LD      B,A
        LD      A,(ST+O_SV)
        CP      B
        CALL    Z,PICAGN
PFR1C:  LD      A,(PMODE)
        CP      P_AIM+1
        JR      NC,PFR3
        LD      A,(PLAYING)
        OR      A
        JR      NZ,PFR3
        LD      A,(EVKEY)
        CP      K_CARD
        JR      NZ,PFR2
        LD      A,1             ; the scorecard, over the hole
        LD      (CARDUP),A
        GOPAGE  PG_CARD,E_ENTER
        RET
PFR2:   CP      K_MAP
        JR      NZ,PFR3
        LD      A,(WANTMAP)     ; the map, or back from it
        XOR     1
        LD      (WANTMAP),A
        JR      Z,PFR2A
        LD      A,SK_MAP
PFR2A:  LD      (AARG),A
        LD      BC,ACT_VIEW*256+1
        CALL    ACTQ
        LD      A,(VHDR+SN_SV)
        LD      (WAITSV),A
        SND     UI_TICK
PFR3:   LD      A,(VWHOLE)
        OR      A
        JR      Z,PFR5
        CALL    PLACED_
        JR      Z,PFR5
        CALL    PLACE
        LD      A,(VHDR+SN_SV)
        LD      B,A
        LD      A,(WAITSV)
        CP      B
        JR      Z,PFR3A
        XOR     A
        LD      (WAITSV),A
PFR3A:  LD      A,(VHDR+SN_KIND)
        CP      SK_MAP
        LD      A,0
        JR      NZ,PFR3B
        INC     A
PFR3B:  LD      (WANTMAP),A
        CALL    HUD
        LD      A,(PMODE)
        CP      P_AIM
        JR      NZ,PFR5
        LD      HL,(VHDR+SN_AIMX) ; the view turned: the line is its middle again
        LD      (AIM),HL
        LD      (AIMSENT),HL
        CALL    SHOWAIM
PFR5:   LD      A,(PLAYING)
        OR      A
        JR      Z,PFR7
        LD      A,(DTICK)       ; the script goes by the display's frames
        CP      5
        JR      C,PFR6
        LD      A,4
PFR6:   OR      A
        RET     Z
        LD      B,A
PFR6A:  PUSH    BC
        CALL    SFRAME
        POP     BC
        LD      A,(PLAYING)
        OR      A
        RET     Z
        DJNZ    PFR6A
        RET
PFR7:   LD      A,(SEGRDY)
        OR      A
        JR      Z,PFR8
        CALL    READY
        JP      NZ,PSCRIPT
PFR8:   LD      A,(PMODE)
        OR      A
        RET     Z
        CALL    READY
        RET     Z               ; our view is on its way
        LD      A,(WAITSV)
        OR      A
        JR      Z,PFR9
        LD      B,A
        LD      A,(VHDR+SN_SV)
        CP      B
        RET     Z
PFR9:   LD      A,(PMODE)
        CP      P_AIM
        JP      Z,AIMF
        CP      P_UP
        JP      Z,BARF
        CP      P_DOWN
        JP      Z,BARF
        RET

PHOLE:  DB      "HOLE",0
PPAR:   DB      "PAR",0
PYDS:   DB      "YDS",0
PWIND:  DB      "WIND",0
PCALM:  DB      "CALM",0
PABOVE: DB      "THE HOLE FROM ABOVE",0
PY:     DB      "Y",0
PFT:    DB      "FT",0
PTOPIN: DB      "TO THE PIN",0
PTOCUP: DB      "TO THE CUP",0
PFALLS: DB      "FALLS",0
PPOWER: DB      "POWER",0
