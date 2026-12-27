; p_hole.inc -- a hole (src/play.c; src/channelf's p_hole.inc is the nearest
; client's): the turn, the aim, the club, the gauge. What it draws is the
; other pages': the things (p_thg), the gauge (p_gau), the words (p_wrd), the
; flight (p_scr).
;
; Ours to play: the disc left and right aims (a push a quarter of a block;
; held, the mark runs; held at the picture's edge, the view turns), up and
; down change the club, 1 and 3 turn the view, FIRE starts the gauge. FIRE
; takes the power where it is; a mark falls back to the line, and FIRE on the
; line hits the ball straight: early hooks it, late slices it. ENTER: the
; map, and back. 0: the scorecard. CLEAR: back, or (twice) out.

        BCTA,UN HENTER          ; E_ENTER
        BCTA,UN HSTATE          ; E_STATE
        BCTA,UN HTICK           ; E_TICK
        BCTA,UN HBACK           ; E_BACK
        BCTA,UN HAGAIN          ; E_AGAIN

BAR_SPD EQU     $180            ; the gauge's height a jiffy, 8.8 (view.h's BAR_SPEED)
SNAPLT  EQU     8               ; this late (or early) is the whole mistake, jiffies
AIM_1ST EQU     12              ; passes the disc is held before the mark runs
AIM_RUN EQU     2               ;  and its quarter blocks a pass then
AIM_TELL EQU    30              ; jiffies before the others see it moved
EDGEHLD EQU     24              ; passes at the edge that turn the view
MSGTIME EQU     180             ; a message's jiffies in the words' rows

; ---- questions ------------------------------------------------------------------
; READY: CC EQ if the scene the server means is here, whole, and no map.
; Leaf. Clobbers R0, R3.
READY:  LODA,R0 VWHOLE
        COMI,R0 1
        BCFR,EQ RDYX
        LODA,R0 ST+O_SV
        COMA,R0 VSV
        BCFR,EQ RDYX
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        ANDI,R0 SK_MAP          ; (0 view, 1 putt, 2 map)
RDYX:   RETC,UN
; MINE: CC EQ if the shot is ours. Leaf. Clobbers R0.
MINE:   LODA,R0 MYSEAT
        COMI,R0 SEATS
        BCFR,LT MNX             ; (watching: not EQ)
        COMA,R0 ST+O_SUBJECT
        RETC,UN
MNX:    LODI,R0 1
        RETC,UN

; ---- a hole's screen ---------------------------------------------------------------
; HENTER: afresh. Its scene comes after the state that brought us here; one
; that came while another screen showed was dropped (VDROP): asked for.
HENTER: CPTR    MODE            ; MODE to FALLT 0
        LODI,R3 HOLEVN
HEN1:   EORZ    R0
        BSTA,UN RAMPUT1
        BDRR,R3 HEN1
        BSTA,UN RAMPEND
        LODI,R0 $FF
        CPUT    SHOTKY
        LODA,R0 ST+O_MSG_N      ; (the last hole's message is old)
        CPUT    MSGSN
        FARPG   PG_WRD,E_SCREEN
        BCTA,UN HSTATE

; HAGAIN: it again after the scorecard, which the picture did not outlive.
HAGAIN: LODA,R0 MODE            ; our aim is kept, if it was this picture's
        COMI,R0 P_AIM
        BCFR,EQ HAG1
        LODA,R0 PLACED
        BCTR,EQ HAG1
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_MAP
        BCTR,EQ HAG1
        LODI,R0 1
        CPUT    AIMKP
HAG1:   CPUT0   PLACED
        LODI,R0 SCN_ASK
        CPUT    VDROP
        FARPG   PG_WRD,E_SCREEN
        BCTA,UN HSTATE

; HBACK: Clear: R0 = 1 if it shut the map, or said that another leaves.
HBACK:  LODA,R0 WANTMP
        BCTR,EQ HBK1
        BSTA,UN MAPOFF
        LODI,R0 1
        RETC,UN
HBK1:   LODA,R0 LEAVEJ
        BCTR,EQ HBK2
        EORZ    R0
        RETC,UN
HBK2:   LODI,R0 MSGTIME
        CPUT    LEAVEJ
        FARPG   PG_WRD,E_HUD
        LODI,R0 1
        RETC,UN

; MAPTOG: the map asked for, or the view again. MAPOFF: the view.
MAPTOG: LODA,R0 WANTMP
        BCFR,EQ MAPOFF
        LODA,R0 MODE            ; our aim is kept while we look
        COMI,R0 P_AIM
        BCFR,EQ MPT1
        BSTA,UN READY
        BCFR,EQ MPT1
        LODI,R0 1
        CPUT    AIMKP
MPT1:   LODI,R0 1
        CPUT    WANTMP
        LODI,R0 SK_MAP
        BCTR,UN MPT2
MAPOFF: CPUT0   WANTMP
        LODI,R0 SK_VIEW
MPT2:   CPUT    AARGS
        LODI,R1 ACT_VIEW
        LODI,R2 1
        BSTA,UN ACTQ
        LODA,R0 VSV
        CPUT    WAITSV
        SND     UI_TICK
        RETC,UN

; ---- a new state (play_state) ----------------------------------------------------------
HSTATE: LODA,R1 ST+O_SUBJECT    ; a turn is a seat's stroke on a hole
        RRL,R1
        RRL,R1
        RRL,R1
        RRL,R1
        LODA,R0 ST+O_HOLE
        RRL,R0
        RRL,R0
        ADDZ    R1
        ADDZ    R1
        ADDZ    R1
        ADDA,R0 ST+O_STROKE
        CPUT    NEWKEY
        BSTA,UN MINE
        BCFR,EQ HST2
        LODA,R0 ST+O_SUB
        COMI,R0 SS_AIM
        BCFR,EQ HST2
        LODA,R0 MODE            ; ours: a new one starts our aim ...
        BCTR,EQ HST1
        COMI,R0 P_SENT          ; ... if the last one's flight is over
        BCFA,EQ HST4
        LODA,R0 NACKED
        BCTR,EQ HST4
        LODA,R0 SEGRDY
        BCFR,EQ HST4
HST1:   LODA,R0 PLAYNG
        BCFR,EQ HST4
        LODA,R0 SHOTKY
        COMA,R0 NEWKEY
        BCTR,EQ HST4
        BSTA,UN BEGAIM
        BCTR,UN HST4
HST2:   LODA,R0 MODE            ; not ours (the clock, or the hole ended)
        BCTR,EQ HST4
        COMI,R0 P_SENT
        BCFR,EQ HST3
        LODA,R0 ST+O_SUB
        COMI,R0 SS_FLY
        BCTR,EQ HST4
HST3:   LODI,R0 P_IDLE
        CPUT    MODE
        FARPG   PG_GAU,E_GAUOUT
        FARPG   PG_THG,E_AIMOFF
HST4:   LODA,R0 ST+O_MSG_N      ; something was done: said for a while
        COMA,R0 MSGSN
        BCTR,EQ HST6
        CPUT    MSGSN
        LODI,R1 0
        LODA,R0 ST+O_MSG
        BCTR,EQ HST5
        LODA,R0 ST+O_MSG_SEAT
        COMI,R0 SEATS
        BCFR,LT HST5
        LODI,R1 MSGTIME
HST5:   LODZ    R1
        CPUT    MSGJ
HST6:   FARPG   PG_WRD,E_HUD
        BSTA,UN READY
        BCFA,EQ HSTX
        LODA,R0 VSV
        COMA,R0 PLACED
        BCFA,EQ HSTX
        LODA,R0 PLAYNG
        BCFA,EQ HSTX
        LODA,R0 MODE            ; the next player from the same spot: another
        COMI,R0 P_UP            ;  golfer, the ball back at their feet
        BCFR,LT HST8
        LODA,R0 ST+O_SUBJECT
        COMI,R0 SEATS
        BCFR,LT HST8
        COMA,R0 RESTST
        BCTR,EQ HST8
        BSTA,UN ATREST
HST8:   BSTA,UN SHOAIM
HSTX:   RETC,UN

; BEGAIM: it is our shot: the caddie's club and line to begin with.
BEGAIM: LODA,R0 NEWKEY
        CPUT    SHOTKY
        CPTR    MODE            ; MODE, CLUB, POWER, AIM, AIMSNT, AIMTJ, AIMKP,
        LODI,R0 P_AIM           ;  HELDJ, EDGEJ
        BSTA,UN RAMPUT1
        LODA,R0 ST+O_CLUB
        BSTA,UN RAMPUT1
        EORZ    R0
        BSTA,UN RAMPUT1
        LODA,R0 ST+O_AIMX
        BSTA,UN RAMPUT1
        LODA,R0 ST+O_AIMX
        BSTA,UN RAMPUT1
        LODI,R3 4
BGA1:   EORZ    R0
        BSTA,UN RAMPUT1
        BDRR,R3 BGA1
        BSTA,UN RAMPEND
        IF      (CLUB <> MODE+1) || (POWER <> MODE+2) || (AIM <> MODE+3) || (AIMSNT <> MODE+4) || (EDGEJ <> MODE+8)
        ERROR   "BEGAIM: MODE to EDGEJ must be one run"
        ENDIF
        FARPG   PG_GAU,E_GAUOUT
        SND     UI_TURN
        RETC,UN

; ---- what stands on the picture ------------------------------------------------------------
; PLACE: the scene is whole: the pin, the ball, the golfer on it.
PLACE:  LODA,R0 VSV
        CPUT    PLACED
        LODI,R3 SN_PINH
        LODA,R0 *PVHDR,R3
        STRZ    R2
        FARPG   PG_THG,E_PIN
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_MAP
        BCTR,EQ PLA3
        BSTA,UN ATREST
        BCTA,UN SHOAIM          ; tail call
PLA3:   LODA,R3 MYSEAT          ; the map: our ball
        COMI,R3 SEATS
        RETC,GT
        RETC,EQ
        RRL,R3
        RRL,R3
        RRL,R3
        RRL,R3
        LODA,R0 ST+O_SEATS+S_FLAGS,R3
        TMI,R0  SF_USED
        BCFR,EQ PLAX
        LODA,R0 ST+O_SEATS+S_MAPX+1,R3
        BCFR,EQ PLAX
        LODA,R0 ST+O_SEATS+S_MAPX,R3
        STRA,R0 BCOL
        LODA,R0 ST+O_SEATS+S_MAPY,R3
        STRA,R0 BROW
        LODI,R2 2
        FARPG   PG_SCR,E_BALL
PLAX:   RETC,UN

; ATREST: the ball where the scene has it, the golfer at address beside it;
; none, no ball.
ATREST: LODA,R0 ST+O_SUBJECT
        CPUT    RESTST
        LODI,R3 SN_BALLX
        LODA,R0 *PVHDR,R3
        STRA,R0 BCOL
        LODI,R3 SN_BALLY
        LODA,R0 *PVHDR,R3
        STRA,R0 BROW
        LODI,R2 2
        LODI,R3 SN_BALLX+1
        LODA,R0 *PVHDR,R3
        BCTR,EQ ATR1
        LODI,R2 0
ATR1:   FARPG   PG_SCR,E_BALL
        LODI,R2 NOBODY
        FARPG   PG_THG,E_GOLF
        LODA,R0 ST+O_SUBJECT
        COMI,R0 SEATS
        BCFR,LT ATRX
        LODI,R2 0
        FARPG   PG_THG,E_GOLF
ATRX:   RETC,UN

; SHOAIM: the aim mark where it belongs, or none (show_aim). The gauge's
; falling mark is the same sprite: let be.
SHOAIM: LODA,R0 MODE
        COMI,R0 P_DOWN
        BCTR,EQ SHAX
        COMI,R0 P_SENT
        BCTR,EQ SHAX
        BSTA,UN READY
        BCFR,EQ SHA8
        LODA,R0 ST+O_SUBJECT
        COMI,R0 SEATS
        BCFR,LT SHA8
        LODA,R2 AIM
        LODA,R0 MODE
        BCFR,EQ SHA2
        LODA,R0 ST+O_SUB
        COMI,R0 SS_AIM
        BCFR,EQ SHA8
        LODA,R2 ST+O_AIMX       ; another's: where the server says
SHA2:   FARPG   PG_THG,E_AIM
SHAX:   RETC,UN
SHA8:   FARPG   PG_THG,E_AIMOFF
        RETC,UN

; ---- a pass (play_frame): R0 = 1 for the scorecard -------------------------------------------
HTICK:  LODA,R0 PLAYNG          ; between shots, or aiming: 0 and ENTER
        BCFA,EQ HTK3
        LODA,R0 MODE
        COMI,R0 P_UP
        BCFR,LT HTK3
        LODA,R0 EVKEY
        COMI,R0 KEY_CARD
        BCFR,EQ HTK1
        LODI,R0 1
        RETC,UN
HTK1:   COMI,R0 KEY_MAP
        BCFR,EQ HTK3
        BSTA,UN MAPTOG
HTK3:   LODA,R0 VDROP           ; the scene is not coming: asked for
        BCTR,EQ HTK3B
        LODA,R0 VDROP
        COMI,R0 SCN_ASK
        BCFR,LT HTK3A
        ADDI,R0 1
        CPUT    VDROP
        BCTR,UN HTK3B
HTK3A:  LODI,R0 1
        CPUT    VDROP
        LODA,R0 RHOLD
        IORI,R0 $80
        STRA,R0 RHOLD
HTK3B:  LODA,R0 VWHOLE          ; a new picture whole: what stands on it
        BCTA,EQ HTK6
        LODA,R0 VSV
        COMA,R0 PLACED
        BCTA,EQ HTK6
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_MAP
        BCTR,EQ HTK5
        LODA,R0 MODE            ; the view turned: the line is its middle again
        COMI,R0 P_AIM
        BCFR,EQ HTK4
        LODA,R0 AIMKP
        BCFR,EQ HTK4
        LODI,R3 SN_AIMX
        LODA,R0 *PVHDR,R3
        CPUT    AIM
        LODA,R0 AIM
        CPUT    AIMSNT
HTK4:   CPUT0   AIMKP
        LODI,R0 0
        BCTR,UN HTK5A
HTK5:   LODI,R0 1
HTK5A:  CPUT    WANTMP
        CPUT0   WAITSV
        BSTA,UN PLACE
        FARPG   PG_WRD,E_HUD
HTK6:   BSTA,UN TIMERS
        LODA,R0 SAID            ; new words
        BCTR,EQ HTK6A
        BSTA,UN NEWSAY
HTK6A:
        LODA,R0 PLAYNG          ; a shot in the air: p_scr has it
        BCFA,EQ HTK0
        LODA,R0 FLYEND          ; over: a state that came during it may have
        BCTR,EQ HTK11           ;  begun our aim
        CPUT0   FLYEND
        BSTA,UN SHOAIM
        BCTA,UN HTK0
HTK11:  LODA,R0 SEGRDY          ; a segment to play
        BCTR,EQ HTK12
        BSTA,UN READY
        BCFR,EQ HTK12
        LODA,R0 VSV
        COMA,R0 PLACED
        BCFR,EQ HTK12
        LODI,R0 P_IDLE
        CPUT    MODE
        FARPG   PG_GAU,E_GAUOUT
        FARPG   PG_THG,E_AIMOFF
        FARPG   PG_WRD,E_HUD
        FARPG   PG_SCR,E_PLAY
        BCTR,UN HTK0
HTK12:  LODA,R0 MODE
        BCTR,EQ HTK0
        BSTA,UN READY           ; our view is on its way
        BCFR,EQ HTK0
        LODA,R0 WAITSV
        BCTR,EQ HTK13
        COMA,R0 VSV
        BCTR,EQ HTK0
HTK13:  LODA,R0 MODE
        COMI,R0 P_AIM
        BCFR,EQ HTK14
        BSTA,UN AIMPAS
        BCTR,UN HTK0
HTK14:  COMI,R0 P_SENT
        BCTR,EQ HTK0
        BSTA,UN BARPAS
HTK0:   EORZ    R0
        RETC,UN

; TIMERS: a message's time, and the warning's: over, the words again.
TIMERS: LODA,R0 MSGJ
        BCTR,EQ TMR2
        SUBA,R0 DT
        LODA,R1 DT              ; (none left: 0)
        COMA,R1 MSGJ
        BCTR,LT TMR1
        EORZ    R0
TMR1:   CPUT    MSGJ
        LODA,R0 MSGJ
        BCTR,EQ TMR9
TMR2:   LODA,R0 LEAVEJ
        RETC,EQ
        SUBA,R0 DT
        LODA,R1 DT
        COMA,R1 LEAVEJ
        BCTR,LT TMR3
        EORZ    R0
TMR3:   CPUT    LEAVEJ
        LODA,R0 LEAVEJ
        RETC,GT
        RETC,LT
TMR9:   FARPG   PG_WRD,E_HUD
        RETC,UN

; NEWSAY: a new line of commentary: shown for a while, unless the rows are
; our shot's. Calls two down.
NEWSAY: LODA,R0 SAID
        STRA,R0 T3
        CPUT0   SAID
        LODA,R0 T3
        TMI,R0  1               ; (who is watching is the room's)
        BCFR,EQ NSYX
        LODA,R0 MODE
        BCTR,EQ NSY1
        COMI,R0 P_SENT
        BCFR,EQ NSY2
NSY1:   LODI,R0 TALKTIME
        CPUT    MSGJ
NSY2:   FARPG   PG_WRD,E_HUD
NSYX:   RETC,UN

; ---- our aim (aim_frame) ------------------------------------------------------------------------
AIMPAS:
        IF      TEST
        LODA,R0 FLAGS           ; (the rigs: the shot played for us)
        TMI,R0  FL_AUTO
        BCFR,EQ AMP0
        FARPG   PG_GAU,E_AUTO
        LODZ    R2
        CPUT    POWER
        LODI,R0 0
        BCTA,UN SWING
AMP0:
        ENDIF
        LODA,R0 INDIR           ; any input of ours: the message has been read
        IORA,R0 EVBTN
        BCTR,EQ AMP1
        LODA,R0 MSGJ
        IORA,R0 LEAVEJ
        BCTR,EQ AMP1
        CPUT0   MSGJ
        CPUT0   LEAVEJ
        FARPG   PG_WRD,E_HUD
AMP1:   LODI,R2 0               ; 1 and 3: the view turned
        LODA,R0 EVKEY
        COMI,R0 KEY_L
        BCTA,EQ TURNVW
        LODI,R2 1
        COMI,R0 KEY_R
        BCTA,EQ TURNVW
        LODA,R0 INDIR           ; the disc to the side: a quarter of a block; held,
        ANDI,R0 D_LEFT|D_RIGHT  ;  it runs
        BCFR,EQ AMP2
        LODA,R0 HELDJ           ; (not held)
        IORA,R0 EDGEJ
        BCTA,EQ AMP8
        CPUT0   HELDJ
        CPUT0   EDGEJ
        BCTA,UN AMP8
AMP2:   LODA,R0 HELDJ
        COMI,R0 $FF
        BCTR,EQ AMP3
        ADDI,R0 1
        CPUT    HELDJ
AMP3:   LODI,R1 1
        LODA,R0 HELDJ
        COMI,R0 1
        BCTR,EQ AMP4
        COMI,R0 AIM_1ST
        BCTA,LT AMP8
        LODI,R1 AIM_RUN
AMP4:   LODA,R0 INDIR           ; to the edges the scene has for it
        TMI,R0  D_LEFT
        BCTR,EQ AMP5
        LODA,R0 AIM
        ADDZ    R1
        LODI,R3 SN_AIMHI
        COMA,R0 *PVHDR,R3
        BCTR,GT AMP6
        BCTR,UN AMP5B
AMP5:   LODA,R0 AIM
        COMZ    R1
        BCTR,LT AMP6
        SUBZ    R1
        LODI,R3 SN_AIMLO
        COMA,R0 *PVHDR,R3
        BCTR,LT AMP6
AMP5B:  CPUT    AIM
        CPUT0   EDGEJ
        BCTR,UN AMP8
AMP6:   LODI,R3 SN_KIND         ; at the edge: the view turns after a while
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_VIEW
        BCFR,EQ AMP8
        LODA,R0 EDGEJ
        ADDI,R0 1
        CPUT    EDGEJ
        LODA,R0 EDGEJ
        COMI,R0 EDGEHLD
        BCTR,LT AMP8
        LODI,R2 0
        LODA,R0 INDIR
        TMI,R0  D_LEFT
        BCTA,EQ TURNVW
        LODI,R2 1
        BCTA,UN TURNVW
AMP8:   LODA,R1 PRVDIR          ; up: a longer club; down: a shorter one
        EORI,R1 $FF
        LODA,R0 INDIR
        ANDZ    R1
        STRZ    R1
        TMI,R1  D_UP
        BCFR,EQ AMP9
        LODA,R0 CLUB
        BCTR,EQ AMP11
        SUBI,R0 1
        BCTR,UN AMP10
AMP9:   TMI,R1  D_DOWN
        BCFR,EQ AMP11
        LODA,R0 CLUB
        COMI,R0 CNCLUB-1
        BCFR,LT AMP11
        ADDI,R0 1
AMP10:  CPUT    CLUB
        LODA,R0 CLUB
        CPUT    AARGS
        LODI,R1 ACT_CLUB
        LODI,R2 1
        BSTA,UN ACTQ
        SND     UI_TICK
        FARPG   PG_WRD,E_HUD
AMP11:  BSTA,UN SHOAIM
        LODA,R0 AIM             ; the others see the mark move
        COMA,R0 AIMSNT
        BCTR,EQ AMP13
        LODA,R0 AIMTJ
        ADDA,R0 DT
        CPUT    AIMTJ
        LODA,R0 AIMTJ
        COMI,R0 AIM_TELL
        BCTR,LT AMP13
        CPUT0   AIMTJ
        LODA,R0 AIM
        CPUT    AIMSNT
        CPTR    AARGS
        LODA,R0 AIM
        BSTA,UN RAMPUT1
        EORZ    R0
        BSTA,UN RAMPUT1
        BSTA,UN RAMPEND
        LODI,R1 ACT_AIM
        LODI,R2 2
        BSTA,UN ACTQ
AMP13:  LODA,R0 EVBTN           ; FIRE: the gauge
        RETC,EQ
        LODI,R0 P_UP
        CPUT    MODE
        CPUT0   POWER
        CPTR    BARP            ; at its foot, rising; its clock starts with the
        LODI,R3 2               ;  next pass
        EORZ    R0
AMP14:  BSTA,UN RAMPUT1
        EORZ    R0
        BDRR,R3 AMP14
        LODI,R0 1
        BSTA,UN RAMPUT1
        LODI,R0 1
        BSTA,UN RAMPUT1
        BSTA,UN RAMPEND
        IF      (BARDIR <> BARP+2) || (BARAT <> BARP+3)
        ERROR   "BARP, BARDIR, BARAT must be one run"
        ENDIF
        SND     UI_SELECT
        FARPG   PG_WRD,E_HUD
        LODI,R2 0
        FARPG   PG_GAU,E_GAUGE
        RETC,UN

; TURNVW: the view turned, R2 0 left, 1 right: no swing until it is here.
TURNVW: STRA,R2 T3
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_VIEW
        BCFR,EQ TRVX
        LODA,R0 T3
        CPUT    AARGS
        LODI,R1 ACT_TURN
        LODI,R2 1
        BSTA,UN ACTQ
        LODA,R0 VSV
        CPUT    WAITSV
        CPUT0   EDGEJ
        CPUT0   AIMKP
        SND     UI_TICK
TRVX:   RETC,UN

; ---- the gauge (bar_frame) -----------------------------------------------------------------------
; BARPAS: a pass of it, by the clock, not by how often we get here.
BARPAS: LODA,R3 DT              ; the jiffies gone: 6 at most, 1 the first time
        COMI,R3 6
        BCFR,GT BRP1
        LODI,R3 6
BRP1:   LODA,R0 BARAT
        BCTR,EQ BRP2
        CPUT0   BARAT
        LODI,R3 1
BRP2:   LODA,R0 MODE
        COMI,R0 P_UP
        BCFA,EQ BRPDN
        LODA,R1 BARP            ; its height, R1.R2
        LODA,R2 BARP+1
        LODA,R0 BARDIR
        STRA,R0 T3
BRP3:   LODA,R0 T3
        BCTR,EQ BRP4
        CPSL    PSLC            ; rising
        PPSL    PSLWC
        ADDI,R2 BAR_SPD&$FF
        ADDI,R1 BAR_SPD>>8
        CPSL    PSLWC
        COMI,R1 GGMAX
        BCTR,LT BRP5
        LODI,R1 GGMAX           ; the top: it falls
        LODI,R2 0
        STRA,R2 T3
        BCTR,UN BRP5
BRP4:   PPSL    PSLWC|PSLC      ; falling
        SUBI,R2 BAR_SPD&$FF
        SUBI,R1 BAR_SPD>>8
        CPSL    PSLWC
        TPSL    PSLC
        BCFA,EQ BRPOUT
        LODZ    R1
        IORZ    R2
        BCTA,EQ BRPOUT
BRP5:   BDRR,R3 BRP3
        STRA,R1 T0
        STRA,R2 T1
        CPTR    BARP
        LODA,R0 T0
        BSTA,UN RAMPUT1
        LODA,R0 T1
        BSTA,UN RAMPUT1
        LODA,R0 T3
        BSTA,UN RAMPUT1
        BSTA,UN RAMPEND
        LODA,R2 BARP
        FARPG   PG_GAU,E_GAUGE  ; (R2 the power)
        LODA,R0 POWER
        COMZ    R2
        BCTR,EQ BRP6
        LODZ    R2
        CPUT    POWER
        FARPG   PG_WRD,E_PWR
BRP6:   LODI,R2 0               ; the golfer's backswing
        LODA,R0 BARP
        COMI,R0 21
        BCTR,LT BRP7
        LODI,R2 1
        COMI,R0 61
        BCTR,LT BRP7
        LODI,R2 2
BRP7:   FARPG   PG_THG,E_GOLF
        LODA,R0 EVBTN
        RETC,EQ
        LODI,R2 0               ; the power is taken: the mark falls to the line
        LODA,R1 BARP            ;  as fast as it rose: FALLN jiffies, rounded up
        LODA,R3 BARP+1
BRP10:  LODZ    R1
        IORZ    R3
        BCTR,EQ BRP12
        ADDI,R2 1
        PPSL    PSLWC|PSLC
        SUBI,R3 BAR_SPD&$FF
        SUBI,R1 BAR_SPD>>8
        CPSL    PSLWC
        TPSL    PSLC
        BCTR,EQ BRP10
BRP12:  STRA,R2 T3
        CPTR    FALLN
        LODA,R0 T3
        BSTA,UN RAMPUT1
        EORZ    R0
        BSTA,UN RAMPUT1
        BSTA,UN RAMPEND
        LODI,R0 P_DOWN
        CPUT    MODE
        LODA,R0 POWER
        BCFR,EQ BRP13
        LODI,R0 1
        CPUT    POWER
BRP13:  SND     UI_SELECT
        RETC,UN
        IF      FALLT <> FALLN+1
        ERROR   "FALLN, FALLT must be one run"
        ENDIF
BRPOUT: LODI,R0 P_AIM           ; it fell back: no swing
        CPUT    MODE
        CPUT0   POWER
        FARPG   PG_GAU,E_GAUOUT
        LODI,R2 0
        FARPG   PG_THG,E_GOLF
        FARPG   PG_WRD,E_HUD
        RETC,UN

; the mark falls: LATE jiffies past the line (less than 0: early)
BRPDN:  LODZ    R3
        ADDA,R0 FALLT
        CPUT    FALLT
        LODA,R0 FALLT
        SUBA,R0 FALLN
        STRA,R0 T3
        CPUT    BARDIR
        LODA,R0 T3
        BCTR,LT BRPD1
        RRR,R0                  ; late: under it, late * 3 / 2, at most GGLOW
        ANDI,R0 $7F
        ADDA,R0 T3
        COMI,R0 GGLOW
        BCTR,LT BRPD0
        LODI,R0 GGLOW
BRPD0:  STRZ    R1
        LODI,R0 GGLOW
        SUBZ    R1
        BCTR,UN BRPD2
BRPD1:  EORI,R0 $FF             ; early: over it
        ADDI,R0 1
        STRZ    R1
        RRR,R0
        ANDI,R0 $7F
        ADDZ    R1
        ADDI,R0 GGLOW
BRPD2:  STRZ    R2
        FARPG   PG_GAU,E_FALL
        LODA,R0 EVBTN
        BCFR,EQ BRPD4
        LODA,R0 BARDIR          ; past the gauge's foot: that is the swing
        RETC,LT
        STRZ    R1
        RRR,R0
        ANDI,R0 $7F
        ADDZ    R1
        COMI,R0 GGLOW
        RETC,LT
BRPD4:  LODA,R0 BARDIR          ; at most SNAPLT either way, 12 per cent each
        ADDI,R0 SNAPLT
        COMI,R0 2*SNAPLT+1
        BCTR,LT BRPD6
        LODA,R0 BARDIR
        LODI,R1 0
        COMI,R0 $80
        BCFR,LT BRPD5
        LODI,R1 2*SNAPLT
BRPD5:  LODZ    R1
BRPD6:  SUBI,R0 SNAPLT
        STRZ    R1              ; x 12
        ADDZ    R1
        ADDZ    R1
        STRZ    R1
        ADDZ    R1
        STRZ    R1
        ADDZ    R1
        STRA,R0 T3
        LODI,R2 UI_SELECT
        COMI,R0 0
        BCFR,EQ BRPD7
        LODI,R2 UI_GO
BRPD7:  LODZ    R2
        ZBSR    *ZSNDQ
        LODA,R0 T3
; SWING: the stroke, with a mistake of R0 per cent (signed).
SWING:  STRA,R0 T3
        CPTR    AARGS
        LODA,R0 CLUB
        BSTA,UN RAMPUT1
        LODA,R0 AIM
        BSTA,UN RAMPUT1
        EORZ    R0
        BSTA,UN RAMPUT1
        LODA,R0 POWER
        BSTA,UN RAMPUT1
        LODA,R0 T3
        BSTA,UN RAMPUT1
        LODA,R0 VSV
        BSTA,UN RAMPUT1
        BSTA,UN RAMPEND
        LODI,R1 ACT_SWING
        LODI,R2 6
        BSTA,UN ACTQ
        LODI,R0 P_SENT
        CPUT    MODE
        FARPG   PG_WRD,E_HUD
        RETC,UN
        INCLUDE "gaugequ.inc"
