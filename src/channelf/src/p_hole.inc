; ---------------------------------------------------------------------------
; p_hole.inc -- a hole (src/play.c): the words under the picture, the aim,
; the club, the gauge, the shot's flight. Page HOLE.
;
; Ours to play: right and left aim (held, the mark runs; held at the
; picture's edge, the view turns), a twist aims by a quarter of a pixel,
; forward and back change the club, a push starts the gauge. A push takes
; the power where it is; a mark falls back to the line, and a push on the
; line hits the ball straight: early hooks it, late slices it. Pull: the
; map, and back. START: the scorecard.
; ---------------------------------------------------------------------------

P_IDLE  EQU 0                   ; MODE: not our shot
P_AIM   EQU 1                   ;   aiming
P_UP    EQU 2                   ;   the gauge rising
P_DOWN  EQU 3                   ;   its mark falling
P_SENT  EQU 4                   ;   hit: the flight is on its way

W_NONE  EQU 0                   ; WORDSW: what the second row says
W_MAP   EQU 1
W_POWER EQU 2
W_MSG   EQU 3
W_MINE  EQU 4
W_OTHER EQU 5
W_TALK  EQU 6

BAR_SPD EQU 180H                ; the gauge's rows a jiffy, 8.8 (view.h's BAR_SPEED)
SNAPLT  EQU 8                   ; this late (or early) is the whole mistake, jiffies
SNAPPC  EQU 12                  ;   and what each of them is, per cent
AIM_STP EQU 4                   ; quarter pixels a step of the stick's
AIM_1ST EQU 12                  ; passes it is held before the mark runs
AIM_TELL EQU 30                 ; jiffies before the others see it moved
EDGEHLD EQU 24                  ; passes at the edge that turn the view
SWINGFR EQU 10                  ; the golfer's downswing, jiffies
MSGTIME EQU 180                 ; a message's time in the words' row, jiffies
WHITE   EQU CV1                 ; the words' ink on black

; ---------------------------------------------------------------------------
; READY -- Z if the scene the server means is here, whole, and no map.
; MINE -- Z if the shot is ours.
; Leaves.  Clobber A, r0, DC0.
; ---------------------------------------------------------------------------
READY:  LDB VWHOLE
        CI 1
        BNZ RDYX
        LDB ST+O_SV
        LR 0,A
        LDB VSV
        XS 0
        BNZ RDYX
        LDB VHDR+SN_KIND
        SR 1
RDYX:   POP

MINE:   LDB MYSEAT
        LR 0,A
        LDB ST+O_SUBJECT
        XS 0
        BNZ MNX
        LR A,0                  ; (watching: FF)
        NI 080H
MNX:    POP

; COLOF -- r1 = the column r1 with its high byte r2 (signed), or 128 if it is
;   nowhere near the picture.  Leaf.  Clobbers A.
COLOF:  LR A,1
        NI 080H
        LR A,2
        BZ COF1
        INC
COF1:   NI 0FFH
        BZ COFX
        LI 128
        LR 1,A
COFX:   POP

; ---------------------------------------------------------------------------
; HENTER -- a hole's screen (play_enter).
; HAGAIN -- it again after the scorecard.
; HSTATE -- a new state.
; HBACK -- MODE pushed: r0 = 1 if the map closed.
; ---------------------------------------------------------------------------
HENTER: ENTER
        CLR
        STB MODE
        STB PLAYNG
        STB WANTMP
        STB WAITSV
        STB MSGJ
        STB HELDJ
        STB EDGEJ
        STB TWISTJ
        STB SWINGT
        STB PLACED
        COM
        STB SHOTKY
        LDB ST+O_MSG_N          ; (the last hole's message is old)
        STB MSGSN
        CLR
        LR 0,A
        PI DCLS
        LDB ST+O_SV             ; the last hole's picture is not this one's
        LR 0,A
        LDB VSV
        XS 0
        BNZ HEN1
        LDB VWHOLE
        NI 0FFH
        BNZ HEN3
        LDB VROW                ; this one's rows so far are
        BR HEN2
HEN1:   CLR
        STB VWHOLE
HEN2:   LR 1,A
        PI VBLANK
        CLR                     ; nothing stands on it
        STB AIMON
        STB BALLSZ
        STB BLOLD
        STB GAUGON
        COM
        STB POSED
HEN3:   PI FSHOW
        PI HSTATE
        LEAVE

HAGAIN: ENTER
        CLR
        LR 0,A
        PI DCLS
        PI FSHOW
        PI HSTATE
        LEAVE

HBACK:  ENTER
        LDB WANTMP
        LR 0,A
        NI 0FFH
        BZ HBKX
        CLR
        STB WANTMP
        PI ASKVW
        LIS 1
        LR 0,A
HBKX:   LEAVE

; ASKVW -- the server asked for the map (WANTMP) or the view.
ASKVW:  ENTER
        LDB WANTMP
        NI 0FFH
        LIS SK_VIEW
        BZ ASV1
        LIS SK_MAP
ASV1:   STB AARGS
        LIS ACT_VIEW
        LR 1,A
        LIS 1
        LR 2,A
        PI ACTQ
        LEAVE

; ---------------------------------------------------------------------------
; HSTATE -- the state as it is now on the screen (play_state).
; ---------------------------------------------------------------------------
HSTATE: ENTER
        LDB MYSEAT              ; up from our seat: our aim again if we sit
        CI NO_SEAT              ;  back for the same stroke
        BNZ HST0
        STB SHOTKY
HST0:   LDB ST+O_SUBJECT        ; a turn is a seat's stroke on a hole
        SL 4
        LR 1,A
        LDB ST+O_STROKE
        AS 1
        LR 1,A
        LDB ST+O_HOLE
        SL 4
        SL 1
        SL 1
        AS 1
        STB NEWKEY
        PI MINE
        BNZ HST2
        LDB ST+O_SUB
        CI SS_AIM
        BNZ HST2
        LDB MODE                ; ours: a new one starts our aim ...
        CI P_IDLE
        BZ HST1
        CI P_SENT               ; ... if the last one's flight is over
        BNZ HST4
        LDB NACKED
        NI 0FFH
        BZ HST4
        LDB SEGRDY
        NI 0FFH
        BNZ HST4
HST1:   LDB PLAYNG
        NI 0FFH
        BNZ HST4
        LDB SHOTKY
        LR 0,A
        LDB NEWKEY
        XS 0
        BZ HST4
        PI BEGAIM
        BR HST4
HST2:   LDB MODE                ; not ours (the clock, or the hole ended)
        CI P_IDLE
        BZ HST4
        CI P_SENT
        BNZ HST3
        LDB ST+O_SUB
        CI SS_FLY
        BZ HST4
HST3:   CLR
        STB MODE
        PI GAUOUT
HST4:   LDB ST+O_MSG_N          ; something was done: said for a while
        LR 0,A
        LDB MSGSN
        XS 0
        BZ HST6
        LR A,0
        STB MSGSN
        LDB ST+O_MSG
        NI 0FFH
        BZ HST5
        LDB ST+O_MSG_SEAT
        CI SEATS-1
        BNC HST5
        LI MSGTIME
        BR HST5A
HST5:   CLR
HST5A:  STB MSGJ
HST6:   PI HUD
        PI READY
        BNZ HST9
        LDB VSV
        LR 0,A
        LDB PLACED
        XS 0
        BNZ HST9
        LDB PLAYNG
        NI 0FFH
        BNZ HST9
        LDB MODE                ; the next player from the same spot: another
        CI P_UP-1               ;  golfer, the ball back at his feet
        BNC HST8
        LDB ST+O_SUBJECT
        LR 0,A
        CI NO_SEAT
        BZ HST8
        LDB RESTST
        XS 0
        BZ HST8
        PI ATREST
HST8:   PI SHOAIM
HST9:   LEAVE

; BEGAIM -- it is our shot: the caddie's club and line to begin with.
BEGAIM: ENTER
        LDB NEWKEY
        STB SHOTKY
        LIS P_AIM
        STB MODE
        LDB ST+O_CLUB
        STB CLUB
        LDW 0, 1, ST+O_AIMX
        STW 0, 1, AIM
        STW 0, 1, AIMSNT
        CLR
        STB POWER
        STB HELDJ
        STB EDGEJ
        STB TWISTJ
        STB AIMTJ
        PI GAUOUT
        SND UI_TURN
        LEAVE

; ---------------------------------------------------------------------------
; What stands on the picture.
;
; PLACE -- the scene is whole: the pin, the ball, the golfer on it (place).
; SHOAIM -- the aim mark where it belongs, or none (show_aim).
; POSE -- the golfer in pose r0, in the clothes of whose shot it is.
; ---------------------------------------------------------------------------
PLACE:  ENTER
        LDB VSV
        STB PLACED
        PI GAUOUT
        LIS NOBODY
        LR 0,A
        CLR
        LR 1,A
        PI GOLFER
        LDW 1, 2, VHDR+SN_PINX
        PI COLOF
        LR A,1
        LR 5,A
        LDB VHDR+SN_PINY
        LR 6,A
        LDB VHDR+SN_KIND
        CI SK_MAP
        BZ PLA3
        LDB VHDR+SN_PINH
        LR 3,A
        PI PIN
        PI ATREST
        PI SHOAIM
        LEAVE
PLA3:   LIS 5                   ; the map: the hole, our ball
        LR 3,A
        PI PIN
        PI AIMOUT
        LDB MYSEAT
        CI NO_SEAT
        BZ PLA9
        SL 4
        DCI ST+O_SEATS+S_FLAGS
        ADC
        LM
        NI SF_USED
        BZ PLA9
        LI S_MAPX-S_FLAGS-1
        ADC
        LM
        LR 1,A
        LM
        LR 2,A
        PI COLOF
        LDB MYSEAT
        SL 4
        DCI ST+O_SEATS+S_MAPY
        ADC
        LM
        LR 2,A
        PI PLBALL
PLA9:   LEAVE

; ATREST -- the ball where the scene has it, the golfer at address beside it;
;   none, no ball.
ATREST: ENTER
        LDB ST+O_SUBJECT
        STB RESTST
        LDW 1, 2, VHDR+SN_BALLX
        LR A,1
        NS 2
        CI 0FFH
        BNZ ATR1
        CLR
        LR 0,A
        PI BALL
        LEAVE
ATR1:   PI COLOF
        LDR 2, VHDR+SN_BALLY
        PI PLBALL
        CLR
        LR 0,A
        PI POSE
        LEAVE

; PLBALL -- the ball at rest on column r1, row r2.
PLBALL: ENTER
        LIS 2
        LR 0,A
        LI 0FFH
        LR 3,A
        PI BALL
        LEAVE

SHOAIM: ENTER
        PI READY
        BNZ SHA8
        LDB ST+O_SUBJECT
        CI NO_SEAT
        BZ SHA8
        LDB MODE
        CI P_IDLE
        BNZ SHA1
        LDB ST+O_SUB
        CI SS_AIM
        BNZ SHA8
        DCI ST+O_AIMX           ; another's: where the server says
        BR SHA2
SHA1:   DCI AIM
SHA2:   LM                      ; r0: its left column, quarter / 4 - 2
        LR 0,A
        LM
        SL 4
        SL 1
        SL 1
        LR 1,A
        LR A,0
        SR 1
        SR 1
        AS 1
        AI -(AIMW/2)
        LR 0,A
        LDB VHDR+SN_KIND
        CI SK_PUTT
        BZ SHA4
        LDB VHDR+SN_AIMROW      ; its tip in the sky, over the horizon
        CI AIMOVR+AIMH-1
        BC SHA3
        AI -AIMOVR
        BR SHA3A
SHA3:   LIS AIMH-1
SHA3A:  LR 1,A
        LI 0FFH
        LR 2,A
        BR SHA5
SHA4:   LDB VHDR+SN_AIMROW      ; putting: on its head, under the cup
        AI AIMOFF
        LR 1,A
        LIS 1
        LR 2,A
SHA5:   PI AIMAT
        LEAVE
SHA8:   PI AIMOUT
        LEAVE

POSE:   ENTER
        LDB VHDR+SN_KIND
        CI SK_VIEW
        BNZ POSX
        DCI VHDR+SN_BALLX
        LM
        LR 1,A
        LM
        NS 1
        CI 0FFH
        BZ POSX
        LDB ST+O_SUBJECT
        LR 1,A
        PI GOLFER
POSX:   LEAVE

; ---------------------------------------------------------------------------
; The words.
;
; HUD -- both rows (hud, message_row).
; WORDS -- the second, by what is going on: WORDSW.
; STICK -- r1 = the club the words are about.  Leaf.  Clobbers A, DC0.
; ---------------------------------------------------------------------------
HUD:    ENTER
        CLR                     ; HOLE 12 PAR 5 >>12MPH 45
        LR 1,A
        PI LNEW
        ATCOL 0
        PSTR TXHOLE
        LDR 1, ST+O_HOLE
        ATCOL 5
        PI DIG2S
        ATCOL 8
        PSTR TXPAR
        LDR 1, ST+O_PAR
        ATCOL 12
        PI DIG2S
        LDB ST+O_WIND_MPH
        NI 0FFH
        BNZ HUD1
        ATCOL 14
        PSTR TXCALM
        BR HUD2
HUD1:   LDR 1, ST+O_WIND_DIR
        ATCOL 14
        PI ARRTWO
        LDR 1, ST+O_WIND_MPH
        ATCOL 16
        PI DIG2S
        PSTR TXMPH
HUD2:   LDB ST+O_SUB            ; the shot clock
        CI SS_AIM
        BNZ HUD4
        LDB ST+O_CLOCK
        LR 1,A
        CI 99
        BNC HUD4                ; (FF: none)
        CI 9
        ATCOL 22
        BNC HUD3
        ATCOL 23
HUD3:   PI DIG2S
HUD4:   LIS HROW0
        LR 1,A
        LI WHITE
        LR 2,A
        PI LINE
        PI WORDS
        LEAVE

STICK:  LDB MODE
        CI P_IDLE
        BZ STK1
        LDR 1, CLUB
        POP
STK1:   LDR 1, ST+O_CLUB
        POP

; ARRTWO -- an arrow's two letters at DC0, for r1 sixteenths of a turn.  Leaf.
;   Clobbers A.
ARRTWO: LR A,1
        INC
        NI 0EH
        AI ARROW
        ST
        INC
        ST
        POP

WORDS:  ENTER
        CLR
        LR 1,A
        PI LNEW
        LDB PLACED              ; the map
        NI 0FFH
        BZ WRD1
        LDB VHDR+SN_KIND
        CI SK_MAP
        BNZ WRD1
        ATCOL 2
        PSTR TXMAP
        LIS W_MAP
        LR 0,A
        JMP WRDBLK
WRD1:   LDB MODE                ; the gauge up
        CI P_UP
        BZ WRD2
        CI P_DOWN
        BNZ WRD3
WRD2:   PI CLUBW
        ATCOL 9
        PSTR TXPOWR
        LDR 0, POWER
        ATCOL 15
        PI DECB3
        LI '%'
        ST
        LIS W_POWER
        LR 0,A
        JMP WRDBLK
WRD3:   LDB MODE                ; aiming: our own row, and words or no,
        CI P_AIM
        BNZ WRD3A
        LDB TALK
        NI 0FFH
        BNZ WRD6
        LDB MSGJ
        NI 0FFH
        BZ WRD6
        BR WRD3M
WRD3A:  LDB TALK                ; else the commentary, its time; with nobody's
        NI 0FFH                 ;  shot it stays
        BZ WRD3B
        LDB TALKJ
        NI 0FFH
        BNZ WRD3T
        LDB ST+O_SUBJECT
        CI NO_SEAT
        BNZ WRD4                ; (in place of the result too)
WRD3T:  DCI TALK
        PI CENTRE
        PI LNEW
        PI PUTQ
        LIS W_TALK
        LR 0,A
        JMP WRDBLK
WRD3B:  LDB MSGJ                ; no words: what was just done
        NI 0FFH
        BZ WRD4
WRD3M:  PI MSGW
        LDR 1, ST+O_MSG_SEAT
        LIS W_MSG
        LR 0,A
        JMP WRDGRY
WRD4:   LDB ST+O_SUBJECT        ; nobody's shot
        CI NO_SEAT
        BNZ WRD5
        CLR                     ; (W_NONE)
        LR 0,A
        JMP WRDBLK
WRD5:   PI MINE
        BZ WRD6
        PI OTHERW               ; another's
        LDR 1, ST+O_SUBJECT
        LIS W_OTHER
        LR 0,A
        BR WRDGRY
WRD6:   PI CLUBW                ; ours
        PI DISTW
        LDB ST+O_FALL_PCT       ; the green's fall
        NI 0FFH
        BZ WRD7
        LDB ST+O_UNIT
        NI 0FFH
        BZ WRD7
        PI FALLW
        BR WRD8
WRD7:   PI LIEW
WRD8:   LIS W_MINE
        LR 0,A
WRDBLK: LR A,0                  ; r0: which. White on black
        STB WORDSW
        LIS HROW0+1
        LR 1,A
        LIS PALW
        LR 2,A
        PI WPAL
        LI WHITE
        BR WRD9
WRDGRY: LR A,0                  ; r1: whose: that seat's ink on light grey
        STB WORDSW
        LR A,1
        NI 7
        STB HTMP
        LIS HROW0+1
        LR 1,A
        LIS PALGREY
        LR 2,A
        PI WPAL
        LDB HTMP
        LR 1,A
        SL 1
        AS 1
        DCI GFWEAR
        ADC
        LM
WRD9:   LR 2,A
        LIS HROW0+1
        LR 1,A
        PI LINE
        LEAVE

; CLUBW -- "1W 250Y" or "PT 40FT" at the row's start.
CLUBW:  ENTER
        PI STICK
        ATCOL 0
        PI CLUBNM
        PI STICK                ; the last club putts: the gauge's feet
        ATLIST ATCLUB
        LM
        LR 0,A
        LR A,1
        INC
        XS 0
        BNZ CBW1
        LDB ST+O_PUTT_FT
        LR 0,A
        NI 0FFH
        BZ CBW1
        CLR
        LR 1,A
        ATCOL 3
        PI NUM16
        PSTR TXFT
        LEAVE
CBW1:   PI CLUBAT
        LM
        LR 0,A
        LM
        LR 1,A
        ATCOL 3
        PI NUM16
        LI 'Y'
        ST
        LEAVE

; DISTW -- how far the pin is, from column 9.
DISTW:  ENTER
        LDW 0, 1, ST+O_DIST
        ATCOL 9
        PI NUM16
        XDC
        LDB ST+O_UNIT
        XDC
        NI 0FFH
        BNZ DSW1
        LI 'Y'
        ST
        LEAVE
DSW1:   PSTR TXFT
        LEAVE

; FALLW -- how the green falls: "FALL>>2.5" from column 15.
FALLW:  ENTER
        ATCOL 15
        PSTR TXFALL
        LDR 1, ST+O_FALL_DIR
        ATCOL 19
        PI ARRTWO
        LDR 1, ST+O_FALL_PCT    ; tenths of a per cent
        CLR
        LR 2,A
FLW1:   LR A,1
        CI 9
        BC FLW2
        AI -10
        LR 1,A
        LR A,2
        INC
        LR 2,A
        BR FLW1
FLW2:   ATCOL 21
        LR A,2
        AI '0'
        ST
        LI '.'
        ST
        LR A,1
        AI '0'
        ST
        LEAVE

; LIEW -- the lie, at the row's end.
LIEW:   ENTER
        LDR 1, ST+O_LIE
        DCI CWORD
        PI LIENM
        CLR
        ST
        PI WLEN
        LR A,0
        COM
        AI TCOLS+1
        LR 1,A
        PI WPUT
        LEAVE

; OTHERW -- "THOM     142Y      ROUGH".
OTHERW: ENTER
        LDB ST+O_SUBJECT
        SL 4                    ; (up to 112)
        DCI ST+O_SEATS+S_NAME
        ADC
        XDC
        ATCOL 0
        LIS NAME_LEN
        LR 2,A
        PI PUTF
        PI DISTW
        PI LIEW
        LEAVE

; MSGW -- what the last shot did, in the row's middle.
MSGW:   ENTER
        LDR 1, ST+O_MSG
        DCI CWORD
        PI MSGNM
        LR H,DC
        LDB ST+O_MSG            ; how far
        CI MSG_GIMME-1
        BNC MGW1
        LDW 0, 1, ST+O_MSG_VAL
        LR A,0
        NI 0FFH
        BNZ MGW0
        LR A,1
        NI 0FFH
        BZ MGW1
MGW0:   LR DC,H
        LI ' '
        ST
        PI NUM16
        LI 'Y'
        ST
        LR H,DC
MGW1:   LR DC,H
        CLR
        ST
        PI WLEN
        LR A,0
        COM
        AI TCOLS+1
        SR 1
        LR 1,A
        PI WPUT
        LEAVE

; WLEN -- r0 = CWORD's letters (at most a row's).  Leaf.  Clobbers A, DC0.
WLEN:   CLR
        LR 0,A
        DCI CWORD
WLN1:   LM
        NI 0FFH
        BZ WLN2
        LR A,0
        INC
        LR 0,A
        CI TCOLS
        BNZ WLN1
WLN2:   POP

; WPUT -- CWORD into LINEB from column r1.  Goes on in PUTS.
WPUT:   DCI CWORD
        XDC
        DCI LINEB
        LR A,1
        ADC
        JMP PUTS

TXHOLE: DB "HOLE",0
TXPAR:  DB "PAR",0
TXCALM: DB "CALM",0
TXMPH:  DB "MPH",0
TXMAP:  DB "THE HOLE FROM ABOVE",0
TXPOWR: DB "POWER",0
TXFT:   DB "FT",0
TXFALL: DB "FALL",0

; PWRNUM -- the power's number alone, where WORDS put it (power_row).
PWRNUM: ENTER
        LDR 0, POWER
        DCI CWORD
        PI DECB3
        CLR
        ST
        LIS 15
        LR 0,A
        LIS HROW0+1
        LR 1,A
        LI WHITE
        LR 2,A
        PI TXAT
        DCI CWORD
        PI TXSTR
        LEAVE

; ---------------------------------------------------------------------------
; HTICK -- a pass (play_frame): r0 = 1 for the scorecard.
; ---------------------------------------------------------------------------
HTICK:  ENTER
        LDB PLAYNG              ; START and a pull: between shots, or aiming
        NI 0FFH
        BNZ HTK3
        LDB MODE
        CI P_AIM
        BNC HTK3
        LDB EVKEY
        CI KEY_CARD
        BNZ HTK1
        LIS 1
        LR 0,A
        LEAVE
HTK1:   CI KEY_MAP
        BNZ HTK3
        LDB WANTMP
        NI 0FFH
        LIS 1
        BZ HTK2
        CLR
HTK2:   STB WANTMP
        PI ASKVW
        LDB VSV
        STB WAITSV
        SND UI_TICK
HTK3:   LDB VWHOLE              ; a new picture whole: what stands on it
        NI 0FFH
        BZ HTK6
        LDB VSV
        LR 0,A
        LDB PLACED
        XS 0
        BZ HTK6
        LDB MODE                ; the view turned: the line is its middle again
        CI P_AIM
        BNZ HTK3A
        LDW 0, 1, VHDR+SN_AIMX
        STW 0, 1, AIM
        STW 0, 1, AIMSNT
HTK3A:  PI PLACE
        LDB VSV
        LR 0,A
        LDB WAITSV
        XS 0
        BZ HTK4
        CLR
        STB WAITSV
HTK4:   LDB VHDR+SN_KIND
        CI SK_MAP
        LIS 1
        BZ HTK5
        CLR
HTK5:   STB WANTMP
        PI WORDS
HTK6:   LDB TALKJ               ; the commentary's time
        NI 0FFH
        BZ HTK6M
        LR 1,A
        LDB DT
        COM
        INC
        AS 1
        BC HTK6T
        CLR
HTK6T:  LR 1,A
        STB TALKJ
        LR A,1
        NI 0FFH
        BNZ HTK6M
        PI WORDS
HTK6M:  LDB MSGJ                ; a message's time
        NI 0FFH
        BZ HTK8
        LR 1,A
        LDB DT
        COM
        INC
        AS 1                    ; (MSGJ - DT; it carries if any is left or 0)
        BC HTK7
        CLR
HTK7:   LR 1,A
        STB MSGJ
        LR A,1
        NI 0FFH
        BNZ HTK8
        PI WORDS
HTK8:   LDB PLAYNG
        NI 0FFH
        BZ HTK11
        LDB DT                  ; the flight, by the clock (4 jiffies a pass
        CI 4                    ;  at most)
        BC HTK9
        LIS 4
HTK9:   STB RCOUNT
HTK10:  PI SFRAME
        LDB PLAYNG
        NI 0FFH
        BZ HTK10A
        DECB RCOUNT
        BNZ HTK10
        BR HTK19
HTK10A: PI SHOAIM               ; over: a state that came during it may have
HTK19:  CLR                     ;  ended the aiming
        LR 0,A
        LEAVE
HTK11:  LDB SEGRDY              ; a segment to play
        NI 0FFH
        BZ HTK12
        PI READY
        BNZ HTK12
        PI PSCRPT
        BR HTK19
HTK12:  LDB MODE
        CI P_IDLE
        BZ HTK19
        PI READY                ; our view is on its way
        BNZ HTK19
        LDB WAITSV
        NI 0FFH
        BZ HTK13
        LR 0,A
        LDB VSV
        XS 0
        BZ HTK19
HTK13:  LDB MODE
        CI P_AIM
        BNZ HTK14
        PI AIMPAS
        BR HTK19
HTK14:  CI P_SENT
        BZ HTK19
        PI BARPAS
        BR HTK19

; ---------------------------------------------------------------------------
; AIMPAS -- a pass of our aim (aim_frame).
; ---------------------------------------------------------------------------
AIMPAS: ENTER
        IF TEST
        LDB TESTHK+3            ; (the rigs: the shot played for us)
        NI 0FFH
        BZ AMP0
        PI AUTOSW
        LEAVE
AMP0:
        ENDIF
        LDB INPDIR              ; any input of ours: the message has been read
        LR 1,A
        LDB INTWS
        AS 1
        LR 1,A
        LDB EVBTN
        AS 1
        BZ AMP1
        LDB MSGJ
        NI 0FFH
        BZ AMP1
        CLR
        STB MSGJ
        PI WORDS
AMP1:   LDB INPDIR              ; the stick to the side: a pixel; held, it runs
        NI IN_LEFT+IN_RIGHT
        BNZ AMP2
        STB HELDJ
        STB EDGEJ
        BR AMP5
AMP2:   LDB HELDJ
        CI 0FEH
        BNC AMP3
        INC
        STB HELDJ
AMP3:   LDB HELDJ
        CI 1
        BZ AMP4
        CI AIM_1ST
        BC AMP5
AMP4:   LDB INPDIR
        NI IN_LEFT
        LIS AIM_STP
        BZ AMP4A
        LI -AIM_STP
AMP4A:  LR 0,A
        PI AIMMOV
        LR A,1
        NI 0FFH
        BZ AMP4B
        LDB VHDR+SN_KIND        ; at the edge: the view turns after a while
        CI SK_VIEW
        BNZ AMP5
        INCB EDGEJ
        CI EDGEHLD
        BC AMP5
        PI TURNVW
        LEAVE
AMP4B:  STB EDGEJ
AMP5:   LDB INTWS               ; a twist: a quarter of one
        NI TW_LEFT+TW_RIGHT
        BNZ AMP6
        STB TWISTJ
        BR AMP8
AMP6:   LDB TWISTJ
        CI 0FEH
        BNC AMP7
        INC
        STB TWISTJ
AMP7:   LDB TWISTJ
        CI 1
        BZ AMP7A
        CI AIM_1ST
        BC AMP8
AMP7A:  LDB INTWS
        NI TW_LEFT
        LIS 1
        BZ AMP7B
        LI 0FFH
AMP7B:  LR 0,A
        PI AIMMOV
AMP8:   LDB INPRS               ; forward: a longer club; back: a shorter one
        NI IN_UP
        BZ AMP9
        LDB CLUB
        NI 0FFH
        BZ AMP11
        AI -1
        BR AMP10
AMP9:   LDB INPRS
        NI IN_DOWN
        BZ AMP11
        ATLIST ATCLUB
        LM
        LR 0,A
        LDB CLUB
        INC
        XS 0
        BZ AMP11
        LDB CLUB
        INC
AMP10:  STB CLUB
        STB AARGS
        LIS ACT_CLUB
        LR 1,A
        LIS 1
        LR 2,A
        PI ACTQ
        SND UI_TICK
        PI WORDS
AMP11:  PI SHOAIM
        LDW 0, 1, AIM           ; the others see the mark move
        DCI AIMSNT
        LM
        XS 0
        BNZ AMP12
        LM
        XS 1
        BZ AMP13
AMP12:  LDB DT
        LR 2,A
        LDB AIMTJ
        AS 2
        STB AIMTJ
        CI AIM_TELL-1
        BC AMP13
        CLR
        STB AIMTJ
        STW 0, 1, AIMSNT
        STW 0, 1, AARGS
        LIS ACT_AIM
        LR 1,A
        LIS 2
        LR 2,A
        PI ACTQ
AMP13:  LDB EVBTN               ; a push: the gauge
        NI 0FFH
        BNZ AMP14
        LEAVE
AMP14:  LIS P_UP
        STB MODE
        CLR
        STB POWER
        STB BARP
        STB BARP+1
        LIS 1
        STB BARDIR
        SND UI_SELECT
        PI WORDS
        CLR
        LR 0,A
        COM
        LR 1,A
        PI GAUGE
        PI TICKRD               ; its clock starts now that it is up: JIFFY and
        LDB FRAMES              ;  what has gone since this pass began
        COM
        INC
        AS 0
        LR 0,A
        LDB JIFFY
        AS 0
        STB BARAT
        LEAVE

; AIMMOV -- the aim r0 quarter pixels on (signed), if the picture's edges
;   leave room: r1 = 0; else 1.  Leaf.  Clobbers A, r2-r7, DC0.
AIMMOV: LR A,0
        LR 2,A
        NI 080H
        LIS 0
        BZ AMV1
        LI 0FFH
AMV1:   LR 3,A                  ; r3:r2 the step
        DCI AIM
        LM
        AS 2
        LR 4,A                  ; r5:r4 where it would be
        LM
        LNK
        AS 3
        LR 5,A
        LR A,4
        COM
        LR 6,A
        LR A,5
        COM
        LR 7,A
        DCI VHDR+SN_AIMLO       ; lo > it: no
        LM
        AS 6
        ADCM 7
        BC AMVNO
        LM                      ; (SN_AIMHI follows) it > hi: no
        COM
        LR 2,A
        LM
        COM
        LR 3,A
        LR A,4
        AS 2
        ADC3 5,3
        BC AMVNO
        STW 4, 5, AIM
        CLR
        LR 1,A
        POP
AMVNO:  LIS 1
        LR 1,A
        POP

; TURNVW -- the view turned the way the stick is held: no swing until it is
;   here.
TURNVW: ENTER
        LDB INPDIR
        NI IN_LEFT
        CLR
        BNZ TRV1
        LIS 1
TRV1:   STB AARGS
        LIS ACT_TURN
        LR 1,A
        LIS 1
        LR 2,A
        PI ACTQ
        LDB VSV
        STB WAITSV
        CLR
        STB EDGEJ
        SND UI_TICK
        LEAVE

; ---------------------------------------------------------------------------
; BARPAS -- a pass of the gauge (bar_frame): by the clock, not by how often
;   we get here.
; ---------------------------------------------------------------------------
BARPAS: ENTER
        LDB JIFFY               ; the jiffies since it last moved: r3
        LR 1,A
        LDB BARAT
        COM
        INC
        AS 1
        LR 3,A
        LR A,1
        STB BARAT
        LR A,3
        CI 6
        BC BRP1
        LIS 6
        LR 3,A
BRP1:   LDB MODE
        CI P_UP
        BZ BRP2
        JMP BRPDN
BRP2:   LDW 0, 1, BARP          ; its height, r1.r0
        LR A,3
        NI 0FFH
        BZ BRP6
BRP3:   LDB BARDIR
        NI 0FFH
        BZ BRP4
        LR A,0                  ; rising
        AI BAR_SPD&0FFH
        LR 0,A
        LR A,1
        LNK
        AI BAR_SPD>>8
        LR 1,A
        CI GGMAX-1
        BC BRP5
        LI GGMAX                ; the top: it falls
        LR 1,A
        CLR
        LR 0,A
        STB BARDIR
        BR BRP5
BRP4:   LR A,0                  ; falling
        AI (-BAR_SPD)&0FFH
        LR 0,A
        LR A,1
        LNK
        AI ((-BAR_SPD)>>8)&0FFH
        LR 1,A
        BNC BRPOUT
        AS 0
        BZ BRPOUT
BRP5:   DS 3
        BNZ BRP3
BRP6:   STW 0, 1, BARP
        LR A,1
        DCI GGPOWR
        ADC
        LM
        LR 2,A
        LDB POWER
        XS 2
        STB HTMP+14             ; (it changed)
        LR A,2
        STB POWER
        LR A,1
        LR 0,A
        LI 0FFH
        LR 1,A
        PI GAUGE
        LDB BARP+1              ; the golfer's backswing
        LR 1,A
        CLR
        LR 0,A
        LR A,1
        CI 20
        BC BRP7
        LIS 1
        LR 0,A
        LR A,1
        CI 60
        BC BRP7
        LIS 2
        LR 0,A
BRP7:   PI POSE
        LDB EVBTN
        NI 0FFH
        BNZ BRP8
        LDB HTMP+14
        NI 0FFH
        BZ BRP9
        PI PWRNUM
BRP9:   LEAVE
BRPOUT: LIS P_AIM               ; it fell back: no swing
        STB MODE
        CLR
        STB POWER
        PI GAUOUT
        CLR
        LR 0,A
        PI POSE
        PI WORDS
        LEAVE
BRP8:   LIS P_DOWN              ; the power is taken: the mark falls to the line
        STB MODE                ;  as fast as it rose
        LDW 0, 1, BARP
        CLR
        LR 2,A
BRP10:  LR A,1                  ; FALLN = its height in jiffies, rounded up
        NI 0FFH
        BNZ BRP11
        LR A,0
        NI 0FFH
        BZ BRP12
BRP11:  LR A,2
        INC
        LR 2,A
        LR A,0
        AI (-BAR_SPD)&0FFH
        LR 0,A
        LR A,1
        LNK
        AI ((-BAR_SPD)>>8)&0FFH
        LR 1,A
        BC BRP10
BRP12:  LR A,2
        STB FALLN
        CLR
        STB FALLT
        LDB POWER
        NI 0FFH
        BNZ BRP13
        LIS 1
        STB POWER
BRP13:  SND UI_SELECT
        PI WORDS
        LEAVE

BRPDN:  LDB FALLT               ; the mark: so late (r4, signed)
        AS 3
        STB FALLT
        LR 1,A
        LDB FALLN
        COM
        INC
        AS 1
        LR 4,A
        LR 1,A                  ; its height over the line: -(late * 3 / 2)
        NI 080H
        BZ BRPD1
        LR A,4                  ; early: over it
        COM
        INC
        LR 1,A
        SR 1
        LR 2,A                  ; (n + n/2, and the half both dropped is 0 or 1:
        LR A,1                  ;  3n/2 = n + n/2 whole)
        AS 2
        BR BRPD3
BRPD1:  LR A,4                  ; late: under it
        SR 1
        AS 4
        CI GGLOW
        BC BRPD2
        LI GGLOW
BRPD2:  COM
        INC
BRPD3:  AI GGLOW                ; the picture's row of that
        DCI GGROW
        ADCU
        LM
        STB HTMP+13
        LR A,4
        STB HTMP+14
        LDB HTMP+13
        LR 1,A
        LDB BARP+1
        LR 0,A
        PI GAUGE
        LDB EVBTN
        NI 0FFH
        BNZ BRPD4
        LDB HTMP+14             ; past the gauge's foot: that is the swing
        LR 4,A
        NI 080H
        BNZ BRPD9
        LR A,4
        SR 1
        AS 4
        CI GGLOW-1
        BC BRPD9
BRPD4:  LDB HTMP+14             ; at most SNAPLT either way
        LR 4,A
        AI SNAPLT
        CI 2*SNAPLT
        BC BRPD6
        LR A,4
        NI 080H
        LIS SNAPLT
        BZ BRPD5
        LI -SNAPLT
BRPD5:  LR 4,A
BRPD6:  LR A,4                  ; times SNAPPC (12)
        SL 1
        AS 4
        SL 1
        SL 1
        STB HTMP+12
        NI 0FFH
        BNZ BRPD7
        SND UI_GO
        BR BRPD8
BRPD7:  SND UI_SELECT
BRPD8:  LDB HTMP+12
        LR 0,A
        PI SWING
BRPD9:  LEAVE

; SWING -- the stroke, with a mistake of r0 per cent (signed).
SWING:  ENTER
        LDB VSV
        LR 3,A
        LDB POWER
        LR 2,A
        LDB CLUB
        LR 1,A
        LDW 4, 5, AIM
        DCI AARGS
        LR A,1
        ST
        LR A,4
        ST
        LR A,5
        ST
        LR A,2
        ST
        LR A,0
        ST
        LR A,3
        ST
        LIS ACT_SWING
        LR 1,A
        LIS 6
        LR 2,A
        PI ACTQ
        LIS P_SENT
        STB MODE
        PI WORDS
        LEAVE

        IF TEST
; AUTOSW -- the rigs' shot: the caddie's club along the caddie's line, as hard
;   as the distance asks (auto_swing).
AUTOSW: ENTER
        LDW 4, 5, ST+O_DIST     ; r5:r4 the way, r3:r2 what a full swing goes
        PI STICK
        PI CLUBAT
        LM
        LR 2,A
        LM
        LR 3,A
        LDB ST+O_PUTT_FT
        LR 1,A
        NI 0FFH
        BZ ASW1
        ATLIST ATCLUB
        LM
        LR 0,A
        LDB CLUB
        INC
        XS 0
        BNZ ASW1
        LR A,1
        LR 2,A
        CLR
        LR 3,A
        LR A,4
        AI 2
        LR 4,A
        LR A,5
        LNK
        LR 5,A
ASW1:   LR A,2                  ; r3:r2 = ~full
        COM
        LR 2,A
        LR A,3
        COM
        LR 3,A
        CLR                     ; the power, r6: 100 x way / full
        LR 6,A
        LR 0,A
        LR 1,A
        LI 100
        LR 7,A
ASW2:   LR A,0                  ; r1:r0 += way, 100 times, less full when it can
        AS 4
        LR 0,A
        ADC3 1,5
        LR 1,A
ASW3:   LR A,0                  ; >= full (r1:r0 + ~full carries, or is FFFF)
        AS 2
        LR 8,A
        ADC3 1,3
        LR 9,A
        BC ASW4
        LR A,8
        NS 9
        CI 0FFH
        BNZ ASW6
ASW4:   LR A,8                  ; ... + 1
        INC
        LR 0,A
        LR A,9
        LNK
        LR 1,A
        LR A,6
        CI 99
        BNC ASW6
        INC
        LR 6,A
        BR ASW3
ASW6:   DS 7
        BNZ ASW2
        LR A,6
        CI 3
        BNC ASW7
        LIS 4
ASW7:   STB POWER
        CLR
        LR 0,A
        PI SWING
        LEAVE
        ENDIF

; ---------------------------------------------------------------------------
; The flight.
;
; PSCRPT -- the segment in SCRIPT begins (play_script).
; SFRAME -- a jiffy of it (script_frame).
; DRAWB -- the ball where the flight has it.
; ---------------------------------------------------------------------------
PSCRPT: ENTER
        LI SCRIPT>>8
        STB PC0
        LI SCRIPT&0FFH
        STB PC0+1
        CLR
        STB NFLY
        STB NWAITJ
        STB SWINGT
        STB MODE
        LIS 1
        STB PLAYNG
        PI GAUOUT
        PI AIMOUT
        PI WORDS
        LEAVE

SFRAME: ENTER
        LDB SWINGT              ; the golfer's swing
        NI 0FFH
        BZ SFR2
        AI -1
        STB SWINGT
        LR 1,A
        LIS 3
        LR 0,A
        LR A,1
        CI SWINGFR/2
        BZ SFR1
        LIS 4
        LR 0,A
        LR A,1
        NI 0FFH
        BZ SFR1
        LEAVE
SFR1:   PI POSE
        LEAVE
SFR2:   LDB NFLY                ; a leg of the ball's
        NI 0FFH
        BZ SFR3
        AI -1
        STB NFLY
        PI FLYON
        PI DRAWB
        LEAVE
SFR3:   LDB NWAITJ
        NI 0FFH
        BZ SFOP
        AI -1
        STB NWAITJ
        LEAVE
SFOP:   PI SCRBYT               ; the next op: r0
        LR A,0
        CI OP_SET
        BNZ SFO1
        DCI BXF                 ; where the ball is, and its shadow
        LIS 7
        LR 7,A
        PI SCRCPY
        PI DRAWB
        BR SFOP
SFO1:   CI OP_FLY
        BNZ SFO2
        PI SCRBYT               ; so many jiffies at these speeds
        LR A,0
        AI -1
        STB NFLY
        DCI VXF
        LIS 6
        LR 7,A
        PI SCRCPY
        PI FLYON
        PI DRAWB
        LEAVE
SFO2:   CI OP_SIZE
        BNZ SFO3
        PI SCRBYT
        LR A,0
        STB BSIZE
        PI DRAWB
        BR SFOP
SFO3:   CI OP_SOUND
        BNZ SFO4
        PI SCRBYT
        PI SNDPLAY
        BR SFOP
SFO4:   CI OP_WAIT
        BNZ SFO5
        PI SCRBYT
        LR A,0
        AI -1
        STB NWAITJ
        LEAVE
SFO5:   CI OP_SWING
        BNZ SFO6
        LIS SWINGFR
        STB SWINGT
        LIS 2
        LR 0,A
        PI POSE
        LEAVE
SFO6:   CLR                     ; the end (or no script): the server hears
        STB PLAYNG
        PI NDONE
        LEAVE

; SCRBYT -- r0 = the script's next byte.  Leaf.  Clobbers A, Q, DC0.
SCRBYT: ATLIST PC0
        LM
        LR 0,A
        LR Q,DC
        BR SCRKP

; SCRCPY -- its next r7 bytes to DC0.  Leaf.  Clobbers A, r7, Q, DCs.
SCRCPY: XDC
        ATLIST PC0
SCRC1:  LM
        XDC
        ST
        XDC
        DS 7
        BNZ SCRC1
        LR Q,DC
SCRKP:  DCI PC0
        LR A,QU
        ST
        LR A,QL
        ST
        POP

; FLYON -- the ball and its shadow a jiffy on.  Leaf.  Clobbers A, r0-r5, DC0.
FLYON:  LDW 0, 1, VXF           ; 16.8 += 8.8
        LR A,1
        NI 080H
        LIS 0
        BZ FLY1
        LI 0FFH
FLY1:   LR 2,A
        DCI BXF
        LM
        AS 0
        LR 3,A
        ADCM 1
        LR 4,A
        ADCM 2
        LR 5,A
        DCI BXF
        LR A,3
        ST
        LR A,4
        ST
        LR A,5
        ST
        LDW 0, 1, VYF           ; 8.8 += 8.8, twice
        DCI BYF
        LM
        AS 0
        LR 3,A
        ADCM 1
        LR 4,A
        LDW 0, 1, VSF
        DCI SYF
        LM
        AS 0
        LR 2,A
        ADCM 1
        LR 5,A
        DCI BYF
        LR A,3
        ST
        LR A,4
        ST
        LR A,2
        ST
        LR A,5
        ST
        POP

DRAWB:  ENTER
        LDW 1, 2, BXI
        PI COLOF
        LDB SYF+1
        LR 3,A
        LDB BSIZE
        LR 0,A
        NI SIZE_NO_SHADOW
        BZ DRB1
        LI 0FFH
        LR 3,A
DRB1:   LDB BYF+1
        LR 2,A
        LR A,0
        NI 07FH
        LR 0,A
        CI 3
        BC DRB2
        LIS 3
        LR 0,A
DRB2:   PI BALL
        LEAVE

        IF TEST
; ---------------------------------------------------------------------------
; HTEST -- the rigs' (tools/chfsim "things"): one of the things drawn, by
;   TCMD: 1 the pin, 2 the golfer, 3 the ball, 4 the aim mark, 5 it gone,
;   6 the gauge, 7 it gone; its registers in TREGS.
; ---------------------------------------------------------------------------
HTEST:  ENTER
        LDB TCMD
        LR 7,A
        NI 0FFH
        BNZ HTS0
        LEAVE
HTS0:   DCI TREGS
        LM
        LR 0,A
        LM
        LR 1,A
        LM
        LR 2,A
        LM
        LR 3,A
        LR A,7
        CI 1
        BNZ HTS2
        LR A,0                  ; column, foot, -, rows
        LR 5,A
        LR A,1
        LR 6,A
        PI PIN
HTS2:   LDB TCMD
        CI 2
        BNZ HTS3
        PI GOLFER
HTS3:   LDB TCMD
        CI 3
        BNZ HTS4
        PI BALL
HTS4:   LDB TCMD
        CI 4
        BNZ HTS5
        PI AIMAT
HTS5:   LDB TCMD
        CI 5
        BNZ HTS6
        PI AIMOUT
HTS6:   LDB TCMD
        CI 6
        BNZ HTS7
        PI GAUGE
HTS7:   LDB TCMD
        CI 7
        BNZ HTS8
        PI GAUOUT
HTS8:   LDB TCMD                ; a sound
        CI 8
        BNZ HTS9
        PI SNDPLAY
HTS9:   CLR
        STB TCMD
        LEAVE
        ENDIF
