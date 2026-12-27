; play.inc -- a hole (src/play.c): the words under the picture, the aim, the
; club, the swing gauge, and what each new state and each pass do.
;
; Keys, either pad: 4 6 aim, 2 8 the club, 5 swing, 1 3 turn the view, 7 the
; map, 9 the scorecard, 0 back.

; mine: D = 0 if the shot is ours.
        RFIT    25
mine:   GETV    MYSEAT
        XRI     NONE
        BZ      min1
        GETS    O_SUBJECT
        STR     R2
        GETV    MYSEAT
        XOR
        FRET
min1:   LDI     1
        FRET

; inhand: D = the club to show: ours, or the subject's.
        RFIT    19
inhand: GETV    MODE
        BZ      inh1
        GETV    CLUB
        FRET
inh1:   GETS    O_CLUB
        FRET

; onmap: D = 0 if the map stands on the screen.
        RFIT    19
onmap:  GETV    SCNWH
        BZ      onm1
        SLD     SCN+SN_KIND
        XRI     SK_MAP
        FRET
onm1:   LDI     1
        FRET

; ---------------------------------------------------------------------------
; hud -- the first three rows:  2 P5 512Y  >12 / SHOT 1  380Y / 1W 250Y  TEE
; ---------------------------------------------------------------------------
        RFIT    196
hud:    FCALL   hl_new
        GETS    O_HOLE
        FCALL   hl_byte
        LDR     R8, s_par
        FCALL   hl_str
        GETS    O_PAR
        FCALL   hl_byte
        LDI     ' '
        FCALL   hl_ch
        GETS    O_YARDS
        PLO     R8
        INC     RB
        LDN     RB
        PHI     R8
        FCALL   hl_num
        LDI     'Y'
        FCALL   hl_ch
        GETS    O_WIND_MPH              ; the wind, if there is any
        BZ      hud1
        GETV    HX
        PUTV    T0
        GETS    O_WIND_DIR
        FCALL   hl_arrow
        GETS    O_WIND_MPH
        FCALL   hl_byte
        GETV    T0
        FCALL   hl_right
hud1:   LDI     0
        FCALL   hl_words
        FCALL   onmap
        BNZ     hud2
        FCALL   hl_new                  ; the map
        LDR     R8, s_map1
        FCALL   hl_str
        LDI     1
        FCALL   hl_words
        FCALL   hl_new
        LDR     R8, s_map2
        FCALL   hl_str
        LDI     2
        FJMP    hl_words
hud2:   GETS    O_SUBJECT               ; nobody's shot
        SMI     SEATS
        BNF     hud3
        FCALL   hl_new
        LDI     1
        FCALL   hl_words
        LDI     2
        FJMP    hl_words
hud3:   FJMP    hud_shot
s_par:  DB      " P", 0
s_map1: DB      "THE HOLE FROM", 0
s_map2: DB      "ABOVE", 0

; hl_arrow: the arrow of a direction in sixteenths of a turn, D. East and
;   west are the font's own.
        RFIT    29
hl_arrow:
        ADI     1
        SHR
        ANI     7
        PLO     R8
        XRI     2
        BNZ     hla1
        LDI     6
        BR      hla3
hla1:   GLO     R8
        XRI     6
        BNZ     hla2
        LDI     7
        BR      hla3
hla2:   GLO     R8
        ORI     80H
hla3:   FJMP    hl_ch

; hud_shot: whose shot and how far, then the club and the lie.
        RFIT    107
hud_shot:
        FCALL   hl_new
        FCALL   mine
        BNZ     hds1
        LDR     R8, s_shot
        FCALL   hl_str
        GETS    O_STROKE
        FCALL   hl_byte
        BR      hds2
hds1:   GETS    O_SUBJECT               ; another's: the seat's number, the name
        FCALL   hl_seat
hds2:   GETV    HX
        PUTV    T0
        GETS    O_DIST
        PLO     R8
        INC     RB
        LDN     RB
        PHI     R8
        FCALL   hl_num
        GETS    O_UNIT
        BZ      hds3
        LDI     'F'
        FCALL   hl_ch
        LDI     'T'
        BR      hds4
hds3:   LDI     'Y'
hds4:   FCALL   hl_ch
        GETV    T0
        FCALL   hl_right
        LDI     1
        FCALL   hl_words
        FJMP    hud_club
s_shot: DB      "SHOT ", 0

; hl_seat: seat D's number, a space, its name.
        RFIT    28
hl_seat:
        PUTV    MRC
        ADI     '1'
        FCALL   hl_ch
        LDI     ' '
        FCALL   hl_ch
        GETV    MRC
        FCALL   seat_rec
        LDI     NAME_LEN
        FJMP    hl_fld

; hud_club: "1W 250Y     TEE"; putting, "PT 20FT FALL>2.5"; while the gauge
;   is up the power at the right.
        RFIT    187
hud_club:
        FCALL   hl_new
        FCALL   inhand
        FCALL   cat_club
        GLO     R8                      ; (its record: the carry, then the name)
        PUTV    T0
        GHI     R8
        PUTV    T1
        INC     R8
        INC     R8
        FCALL   hl_lp
        LDI     ' '
        FCALL   hl_ch
        GETS    O_PUTT_FT               ; the putter: the bar's length
        BZ      hdc1
        FCALL   cat_clubs
        PUTV    T2
        FCALL   inhand
        ADI     1
        STR     R2
        GETV    T2
        XOR
        BNZ     hdc1
        GETS    O_PUTT_FT
        FCALL   hl_byte
        LDI     'F'
        FCALL   hl_ch
        LDI     'T'
        BR      hdc2
hdc1:   GETV    T0
        PLO     R9
        GETV    T1
        PHI     R9
        LDA     R9
        PLO     R8
        LDN     R9
        PHI     R8
        FCALL   hl_num
        LDI     'Y'
hdc2:   FCALL   hl_ch
        GETV    HX
        PUTV    T0
        GETV    MODE                    ; the gauge up: the power
        XRI     P_UP
        BZ      hdc6
        XRI     P_UP!P_DOWN
        BZ      hdc6
        GETS    O_UNIT
        BZ      hdc3
        GETS    O_FALL_PCT
        BZ      hdc3
        FJMP    hud_fall
hdc3:   GETS    O_LIE
        PLO     R9
        LDI     CL_LIES
        FCALL   cat_list
        FCALL   cat_nth
        FCALL   hl_lp
hdc4:   GETV    T0
        FCALL   hl_right
        LDI     2
        FJMP    hl_words
hdc6:   LDI     2
        FCALL   hl_words
        FJMP    pwr_row

; hud_fall: the green's: FALL, which way, how steep.
        RFIT    78
hud_fall:
        LDR     R8, s_fall
        FCALL   hl_str
        GETS    O_FALL_DIR
        FCALL   hl_arrow
        GETS    O_FALL_PCT              ; tenths
        PLO     R8
        LDI     0
        PHI     R8
        LDI     2
        FCALL   num_s
        LDI     HI(NUMB)                ; (two digits: 25 is 2.5; 100 is 10.0)
        PHI     R8
        LDI     LO(NUMB)
        PLO     R8
hfl1:   LDA     R8
        PLO     RC
        LDN     R8
        BZ      hfl2
        GLO     RC
        FCALL   hl_ch
        BR      hfl1
hfl2:   LDI     '.'
        FCALL   hl_ch
        GLO     RC
        FCALL   hl_ch
        GETV    T0
        FCALL   hl_right
        LDI     2
        FJMP    hl_words
s_fall: DB      "FALL", 0

; pwr_row: the power, LEVEL per cent, at the third row's right (four letters).
        RFIT    83
pwr_row:
        GETV    LEVEL
        PLO     R8
        LDI     ' '
        PHI     R8                      ; the hundreds
        GLO     R8
        SMI     100
        BNF     pwr1
        PLO     R8
        LDI     '1'
        PHI     R8
pwr1:   LDI     '0'                     ; the tens
        PLO     R9
        GLO     R8
pwr2:   SMI     10
        BNF     pwr3
        INC     R9
        BR      pwr2
pwr3:   ADI     10+'0'
        PLO     R8
        GLO     R9
        XRI     '0'
        BNZ     pwr4
        GHI     R8                      ; (no zeros in front)
        XRI     ' '
        BNZ     pwr4
        LDI     ' '
        PLO     R9
pwr4:   PARS
        P       48
        P       WORDY+12
        P       TM_SET+TM_SHORT
        GHI     R8
        PD
        GLO     R9
        PD
        GLO     R8
        PD
        P       '%'
        GOP     TOP_PTEXT
        FRET

; ---------------------------------------------------------------------------
; msg_row -- the fourth row: the swing's help; a new message for MSG_J
;   jiffies, then our keys if the shot is ours; else the last message.
; ---------------------------------------------------------------------------
        RFIT    214
msg_row:
        FCALL   hl_new
        GETV    MODE
        XRI     P_UP
        BNZ     msr1
        LDR     R8, s_stops
        BR      msr8
msr1:   XRI     P_UP!P_DOWN
        BNZ     msr2
        LDR     R8, s_line
        BR      msr8
msr2:   GETV    LEAVET                  ; 0 pressed once
        BZ      msr2b
        LDR     R8, s_leave
        BR      msr8
msr2b:  FCALL   onmap                   ; the map we asked for: the way back
        BNZ     msr3
        LDI     0
        FCALL   tx_ptr
        LDN     R8
        BNZ     msr2a
        GETS    O_SUBJECT
        XRI     NONE
        BZ      msr2a
        GETV    MSGT
        BNZ     msr6
msr2a:  LDR     R8, s_back
        BR      msr8
msr3:   FCALL   offer                   ; ours, and the view here?
        BNZ     msr6
        LDI     0                       ; (the keys before the commentary;
        FCALL   tx_ptr                  ;  without it, a new message first)
        LDN     R8
        BNZ     msr3k
        GETV    MSGT
        BNZ     msr6
msr3k:  LDR     R8, s_swing             ; ours: the keys, the shot clock
        FCALL   hl_str
        GETS    O_CLOCK
        XRI     NONE
        BZ      msr4
        LDI     ' '
        FCALL   hl_ch
        LDR     R8, s_7map
        FCALL   hl_str
        GETV    HX
        PUTV    T0
        GETS    O_CLOCK
        FCALL   hl_byte
        BR      msr5
msr4:   LDR     R8, s_7map
        GETV    HX
        PUTV    T0
        FCALL   hl_str
msr5:   GETV    T0
        FCALL   hl_right
        BR      msr9
msr6:   LDI     0                       ; the commentary, or with none the last
        FCALL   tx_ptr                  ;  message
        LDN     R8
        BZ      msr6a
        LDI     0
        FCALL   tx_row
        BR      msr9
msr6a:  FCALL   msg_text
        BR      msr9
msr8:   FCALL   hl_str
msr9:   LDI     3
        FJMP    hl_words
; offer: D = 0 if a swing may begin: our aim, and the view it is for shown.
        RFIT    85
offer:  GETV    PLACED
        STR     R2
        GETS    O_SV
        XOR
        BNZ     off9
        GETV    MODE
        XRI     P_AIM
off9:   FRET
s_leave: DB     "0 AGAIN TO LEAVE", 0
s_stops: DB     "5 STOPS IT", 0
s_line: DB      "5 ON THE LINE", 0
s_swing: DB     "5 SWING", 0
s_7map: DB      "7 MAP", 0
s_back: DB      "7 BACK", 0

; msg_text: the last message: its seat's number, then its words; every other
;   time the yards that go with it.
        RFIT    80
msg_text:
        GETS    O_MSG
        BZ      mst9
        GETS    O_MSG_SEAT
        SMI     SEATS
        BDF     mst9
        ADI     SEATS+'1'
        FCALL   hl_ch
        LDI     ' '
        FCALL   hl_ch
        GETV    MSGH
        BZ      mst2
        FCALL   msg_val
        BZ      mst2
        FCALL   hl_num
        LDR     R8, s_yards
        FJMP    hl_str
mst2:   GETS    O_MSG
        PLO     R9
        LDI     CL_MSGS
        FCALL   cat_list
        FCALL   cat_nth
        FJMP    hl_lp
mst9:   FRET
s_yards: DB     " YARDS", 0

; msg_val: R8 = the message's yards, D != 0 if it has any.
        RFIT    32
msg_val:
        GETS    O_MSG
        SMI     MSG_GIMME
        BDF     msv0
        GETS    O_MSG_VAL
        PLO     R8
        INC     RB
        LDN     RB
        PHI     R8
        BNZ     msv1
        GLO     R8
        FRET
msv0:   LDI     0
        FRET
msv1:   LDI     1
        FRET

; ---------------------------------------------------------------------------
; pl_text: words came.
        RFIT    27
pl_text:
        GETV    CARDUP
        BZ      plx1
        FJMP    card_text
plx1:   GETV    PLACED                  ; (nothing under a picture not there yet)
        BZ      plx9
        GETV    DRAWB
        XRI     NONE
        BNZ     plx9
        FJMP    msg_row
plx9:   FRET

; ---------------------------------------------------------------------------
; aim_show -- the mark under the row it slides along: ours, or the subject's
;   as the server has it; none on the map, with the gauge up, or in flight.
; ---------------------------------------------------------------------------
        RFIT    144
aim_show:
        FCALL   ready
        BZ      aim_hide
        GETV    PLAYING
        BNZ     aim_hide
        GETV    MODE
        XRI     P_AIM
        BZ      ams1
        GETV    MODE
        BNZ     aim_hide
        GETS    O_SUBJECT
        XRI     NONE
        BZ      aim_hide
        GETS    O_SUB
        XRI     SS_AIM
        BNZ     aim_hide
        GETS    O_AIMX
        PLO     R8
        INC     RB
        LDN     RB
        BR      ams2
ams1:   GETV    AIM
        PLO     R8
        GETV    AIM+1
ams2:   SHR                             ; quarter dots: / 4
        PHI     R8
        GLO     R8
        SHRC
        PLO     R8
        GHI     R8
        SHR
        BNZ     aim_hide
        GLO     R8
        SHRC
        SMI     3
        PLO     R9
        PARS
        P       SP_AIM
        P       IM_AIM
        GLO     R9
        PD
        SLD     SCN+SN_AIMROW
        ADI     2
        PD
        P       TM_MASK
        GOP     TOP_SPRITE
        FRET
aim_hide:
        PARS
        P       1<<SP_AIM
        P       0
        GOP     TOP_SPRHIDE
        FRET

; ---------------------------------------------------------------------------
; the hole's screen: entered, and at each new state
; ---------------------------------------------------------------------------
        RFIT    104
pl_enter:
        OPN     TOP_CLS
        SETV    MODE, P_IDLE
        SETV    PLAYING, 0
        SETV    CARDUP, 0
        SETV    WMAP, 0
        SETV    SHKEY, NONE
        SETV    WAITSV, 0
        SETV    DRAWB, NONE
        SETV    PLACED, 0
        SETV    REDRW, 0
        SETV    GTOP, 0
        SETV    POSED, NONE
        SETV    MSGT, 0
        SETV    MSGH, 0
        GETS    O_MSG_N
        PUTV    MSGN
        FJMP    pl_state

        RFIT    220
pl_state:
        GETS    O_MSG_N                 ; a new message
        STR     R2
        GETV    MSGN
        XOR
        BZ      pst1
        LDN     R2
        STR     RA
        SETV    MSGT, MSG_J
        SETV    MSGH, 0
pst1:   GETV    CARDUP
        BZ      pst2
        FJMP    card_draw
pst2:   FCALL   mine                    ; ours to aim?
        BNZ     pst5
        GETS    O_SUB
        XRI     SS_AIM
        BNZ     pst5
        GETV    MODE                    ; a turn is a stroke on a hole: a new
        BZ      pst3                    ;  one starts our aim
        XRI     P_SENT
        BNZ     pst8
pst3:   GETV    PLAYING
        BNZ     pst8
        GETV    SEGRDY
        BNZ     pst8
        FCALL   shotkey
        STR     R2
        GETV    SHKEY
        XOR
        BZ      pst8
        LDN     R2
        STR     RA
        FCALL   aim_begin
        BR      pst8
pst5:   GETV    MODE                    ; no longer ours (the clock, the hole's
        BZ      pst8                    ;  end): unless it is our shot's flight
        XRI     P_SENT
        BNZ     pst6
        GETS    O_SUB
        XRI     SS_FLY
        BZ      pst8
pst6:   SETV    MODE, P_IDLE
        FCALL   gauge_off
        FCALL   posed0
pst8:   GETV    PLACED                  ; (nothing under a picture not there yet)
        BZ      pst9
        GETV    DRAWB
        XRI     NONE
        BNZ     pst9
        FCALL   hud
        FCALL   msg_row
        GETV    PLACED
        STR     R2
        GETS    O_SV
        XOR
        BNZ     pst9
        GETV    PLAYING
        BNZ     pst9
        FCALL   aim_show
        GETV    MODE                    ; the next player from the same spot
        SMI     P_UP
        BDF     pst9
        FCALL   posed0
pst9:   FRET

; posed0: the golfer at the ball again.
posed0: LDI     0
        FJMP    pose

; shotkey: D = the subject's stroke on the hole.
shotkey:
        GETS    O_HOLE                  ; 64 hole + 16 subject + stroke
        SHL
        SHL
        STR     R2
        GETS    O_SUBJECT
        ADD
        SHL
        SHL
        SHL
        SHL
        STR     R2
        GETS    O_STROKE
        ADD
        FRET

; aim_begin: our shot: the caddie's club and line to begin with.
        RFIT    90
aim_begin:
        SETV    MODE, P_AIM
        GETS    O_CLUB
        PUTV    CLUB
        GETS    O_AIMX
        PUTV    AIM
        PUTV    AIMSNT
        GETS    O_AIMX+1
        PUTV    AIM+1
        PUTV    AIMSNT+1
        SETV    LEVEL, 0
        SETV    HELD, 0
        SETV    TURNT, 0
        SETV    AIMT, 0
        FCALL   gauge_off
        SND     UI_TURN
        FRET

; pl_esc: 0 pressed: D != 0 if it closed something (the scorecard, the map).
        RFIT    70
pl_esc: GETV    CARDUP
        BZ      pes1
        SETV    CARDUP, 0
        FCALL   pl_back
        LDI     1
        FRET
pes1:   GETV    WMAP
        BZ      pes9
        SETV    WMAP, 0
        LDI     SK_VIEW
        PLO     R9
        LDI     ACT_VIEW
        FCALL   act1
        LDI     1
pes9:   FRET

; pl_back: the hole again after the scorecard.
pl_back:
        OPN     TOP_CLS
        SETV    REDRW, 1
        SETV    DRAWB, NONE
        SETV    POSED, NONE
        FRET

; ---------------------------------------------------------------------------
; pl_pass -- a pass of the hole
; ---------------------------------------------------------------------------
        RFIT    212
pl_pass:
        IF      TEST
        FCALL   t_hook
        ENDIF
        GETV    CARDUP
        BZ      plq1
        KEYP    9                       ; the scorecard: 9 or 5 puts it away
        BNZ     plq0
        KEYP    5
        BNZ     plq0
        FJMP    card_pass
plq0:   SETV    CARDUP, 0
        FJMP    pl_back
plq1:   GETV    PLAYING
        BNZ     plq4
        GETV    MODE
        SMI     P_UP
        BDF     plq4
        KEYP    9
        BZ      plq2
        SETV    CARDUP, 1
        FJMP    card_enter
plq2:   KEYP    7                       ; the map, or back from it
        BZ      plq4
        GETV    PLACED
        BZ      plq4
        GETV    WMAP
        XRI     1
        STR     RA
        BZ      plq3
        LDI     SK_MAP
plq3:   PLO     R9                      ; (SK_VIEW is 0)
        LDI     ACT_VIEW
        FCALL   act1
        GETV    SCNSV
        PUTV    WAITSV
        SND     UI_TICK
plq4:   GETV    PLAYING                 ; the picture, a band a pass (not under a
        BNZ     plq5                    ;  shot)
        FCALL   draw
        BZ      plq5
        FRET
plq5:   FCALL   msg_tick
        GETV    PLAYING
        BZ      plq6
        FJMP    ply_pass
plq6:   GETV    PLACED
        STR     R2
        GETV    SCNSV
        XOR
        BNZ     plq9
        FCALL   ready
        BZ      plq8
        GETV    SEGRDY
        BZ      plq7
        FJMP    ply_start
plq7:   GETV    WAITSV                  ; a turned view is on its way
        BZ      plq7a
        STR     R2
        GETV    SCNSV
        XOR
        BZ      plq9
plq7a:  GETV    MODE
        XRI     P_AIM
        BNZ     plq7b
        FJMP    aim_pass
plq7b:  XRI     P_AIM!P_UP
        BNZ     plq7c
        FJMP    bar_up
plq7c:  XRI     P_UP!P_DOWN
        BNZ     plq9
        FJMP    bar_down
plq8:   FCALL   onmap
        BNZ     plq9
        FJMP    map_ball
plq9:   FRET

; map_ball: our ball on the map, blinking (nothing there is one dot wide).
        RFIT    73
map_ball:
        GETV    MYSEAT
        XRI     NONE
        BZ      mpb9
        GETV    MYSEAT
        FCALL   seat_rec
        GLO     R8
        ADI     S_FLAGS                 ; (a record is within its 16)
        PLO     R8
        LDN     R8
        ANI     SF_USED
        BZ      mpb9
        SETV    BSIZE, SIZE_NO_SHADOW
        GETV    JIFFY
        ANI     10H
        BZ      mpb5
        SETV    BSIZE, 2+SIZE_NO_SHADOW
        GLO     R8
        ADI     S_MAPX-S_FLAGS
        PLO     R8
        LDA     R8
        PUTV    BX+1
        LDA     R8
        PUTV    BX+2
        LDN     R8
        PUTV    BY+1
mpb5:   FCALL   ball_show
mpb9:   FRET

; msg_tick: a message's time, and its two halves by turns.
        RFIT    93
msg_tick:
        GETV    LEAVET
        BZ      mtk0
        PLO     R9
        GETV    DT
        STR     R2
        GLO     R9
        SM
        BDF     mtk0a
        LDI     0
mtk0a:  PUTV    LEAVET
        BNZ     mtk0
        FCALL   msg_row
mtk0:   GETV    MSGT
        BZ      mtk3
        PLO     R9
        GETV    DT
        STR     R2
        GLO     R9
        SM
        BDF     mtk1
        LDI     0
mtk1:   PUTV    MSGT
        BNZ     mtk3
        FJMP    msg_row
mtk3:   GETV    JIFFY                   ; (every 128 jiffies)
        ANI     80H
        BZ      mtk4
        LDI     1
mtk4:   STR     R2
        GETV    MSGH
        XOR
        BZ      mtk9
        LDN     R2
        STR     RA
        GETV    PLACED
        BZ      mtk9
        FCALL   msg_val
        BZ      mtk9
        FJMP    msg_row
mtk9:   FRET

; ---------------------------------------------------------------------------
; aim_pass -- our aim: the mark (a dot a press; held, it runs, and at the
;   picture's edge it turns the view), the club, the swing.
; ---------------------------------------------------------------------------
        RFIT    143
aim_pass:
        KEYP    1
        BNZ     aip_l
        KEYP    3
        BNZ     aip_r
        KEYP    2                       ; the club before, the next
        BZ      aip1
        GETV    CLUB
        BZ      aip1
        SMI     1
        BR      aip_c
aip1:   KEYP    8
        BZ      aip2
        FCALL   cat_clubs
        STR     R2
        GETV    CLUB
        ADI     1
        SM
        BDF     aip2
        ADD
aip_c:  PUTV    CLUB
        PLO     R9
        LDI     ACT_CLUB
        FCALL   act1
        SND     UI_TICK
        FCALL   hud_club
aip2:   KEYP    5
        BZ      aip3
        SETV    MODE, P_UP              ; the gauge rises
        SETV    LEVEL, 0
        SETV    BSTEP, 0
        SETV    BROWS, 0
        SETV    BDIR, 1
        FCALL   aim_hide
        FCALL   gauge_up
        SND     UI_SELECT
        FCALL   hud_club
        FJMP    msg_row
aip3:   FJMP    aim_move
aip_l:  LDI     0
        BR      aip_t
aip_r:  LDI     1
aip_t:  FJMP    aim_turn

; aim_turn: the view turned (D 0 left, 1 right); no swing until it is here.
        RFIT    45
aim_turn:
        PLO     R9
        SLD     SCN+SN_KIND
        XRI     SK_VIEW
        BNZ     amt9
        LDI     ACT_TURN
        FCALL   act1
        GETV    SCNSV
        PUTV    WAITSV
        SETV    TURNT, 0
        SETV    HELD, 0
        SND     UI_TICK
amt9:   FRET

; aim_move: 4 and 6. T0 the way (0 left, 1 right), T1 the steps.
        RFIT    214
aim_move:
        GETV    KHELD
        ANI     50H                     ; keys 4, 6
        BNZ     amv1
        SETV    HELD, 0
        SETV    TURNT, 0
        FJMP    aim_send
amv1:   ANI     40H
        BZ      amv2
        LDI     1
amv2:   PUTV    T0
        SETV    T1, 1
        GETV    KNOW                    ; a new press: a dot
        ANI     50H
        BZ      amv3
        SETV    HELD, 0
        BR      amv5
amv3:   GETV    DT
        STR     R2
        GETV    HELD
        ADD
        BNF     amv4
        LDI     0FFH
amv4:   STR     RA
        SMI     AIM_FIRST
        BNF     amv9
        LDN     RA                      ; held: a dot every other jiffy
        ANI     1
        STR     R2
        GETV    DT
        ADD
        SHR
        PUTV    T1
        BZ      amv9
amv5:   GETV    T0
        BZ      amv6
        GETV    AIM                     ; right: to SN_AIMHI at most
        ADI     AIM_STEP
        PLO     R9
        GETV    AIM+1
        ADCI    0
        PHI     R9
        SLD     SCN+SN_AIMHI            ; hi - new
        STR     R2
        GLO     R9
        SD
        SLD16   SCN+SN_AIMHI+1
        GHI     R9
        SDB
        BNF     amv8
        BR      amv7
amv6:   GETV    AIM                     ; left: to SN_AIMLO at least
        SMI     AIM_STEP
        PLO     R9
        GETV    AIM+1
        SMBI    0
        PHI     R9
        BNF     amv8
        SLD     SCN+SN_AIMLO            ; new - lo
        STR     R2
        GLO     R9
        SM
        SLD16   SCN+SN_AIMLO+1
        GHI     R9
        SMB
        BNF     amv8
amv7:   GLO     R9
        PUTV    AIM
        GHI     R9
        PUTV    AIM+1
        SETV    TURNT, 0
        GETV    T1
        SMI     1
        STR     RA
        BNZ     amv5
        FCALL   aim_show
amv9:   FJMP    aim_send
amv8:   FJMP    aim_edge

; aim_edge: held at the picture's edge, the view turns.
        RFIT    114
aim_edge:
        FCALL   aim_show
        GETV    DT
        STR     R2
        GETV    TURNT
        ADD
        STR     RA
        SMI     EDGE_HOLD
        BNF     aim_send
        GETV    T0
        FJMP    aim_turn

; aim_send: the others see the mark move, twice a second.
aim_send:
        GETV    AIM
        STR     R2
        GETV    AIMSNT
        XOR
        BNZ     asd1
        GETV    AIM+1
        STR     R2
        GETV    AIMSNT+1
        XOR
        BZ      asd9
asd1:   GETV    DT
        STR     R2
        GETV    AIMT
        ADD
        STR     RA
        SMI     30
        BNF     asd9
        SETV    AIMT, 0
        GETV    AIM
        PUTV    AIMSNT
        PUTV    AARGS
        GETV    AIM+1
        PUTV    AIMSNT+1
        PUTV    AARGS+1
        SETV    ANARG, 2
        LDI     ACT_AIM
        FJMP    act_q
asd9:   FRET

; ---------------------------------------------------------------------------
; the swing: timed by the jiffies that ran, not by the passes. A step is a
; row and a half of the gauge's height: 66 of them to its top.
; ---------------------------------------------------------------------------
        RFIT    14
bar_dt: GETV    DT                      ; D = this pass's jiffies, 6 at most
        SMI     7
        BDF     bdt1
        ADI     7
        FRET
bdt1:   LDI     6
        FRET

        RFIT    165
bar_up: FCALL   bar_dt
        PLO     RC
        BZ      bup5
bup1:   GETV    BDIR
        BZ      bup2
        INCV    BSTEP
        XRI     BAR_N
        BNZ     bup3
        SETV    BDIR, 0
        BR      bup3
bup2:   GETV    BSTEP
        SMI     2
        BNF     bup9                    ; it fell back: no swing
        ADI     1
        STR     RA
bup3:   DEC     RC
        GLO     RC
        BNZ     bup1
        GETV    BSTEP                   ; its height, 1.5 rows a step
        SHR
        STR     R2
        LDN     RA
        ADD
        PUTV    BROWS
        ADI     LO(PWRT)                ; the power that is
        PLO     R8
        LDI     HI(PWRT)
        PHI     R8
        LDN     R8
        STR     R2
        GETV    LEVEL
        XOR
        BZ      bup4
        LDN     R2
        STR     RA
        FCALL   pwr_row
bup4:   FCALL   gauge_to
        FCALL   bar_pose
bup5:   KEYP    5
        BZ      bup8
        SETV    MODE, P_DOWN            ; taken: the mark falls as fast as it rose
        GETV    BSTEP
        PUTV    FALLN
        SETV    FALLT, 0
        GETV    LEVEL
        BNZ     bup6
        SETV    LEVEL, 1
bup6:   SND     UI_SELECT
        FCALL   msg_row
        GETV    BROWS
        FJMP    gauge_mk
bup9:   SETV    MODE, P_AIM
        FCALL   gauge_off
        FCALL   posed0
        FCALL   hud_club
        FCALL   msg_row
        FJMP    aim_show
bup8:   FRET

; bar_pose: the golfer by the gauge's height.
        RFIT    29
bar_pose:
        GETV    BROWS
        SMI     61
        BDF     bps2
        GETV    BROWS
        SMI     21
        BDF     bps1
        LDI     0
        BR      bps3
bps1:   LDI     1
        BR      bps3
bps2:   LDI     2
bps3:   FJMP    pose

        RFIT    233
bar_down:
        FCALL   bar_dt
        STR     R2
        GETV    FALLT
        ADD
        STR     RA
        STR     R2                      ; T0 = |late|, T1 its sign (1: early)
        GETV    FALLN
        SD                              ; FALLT - FALLN
        BDF     bdn1
        SDI     0
        PUTV    T0
        SETV    T1, 1
        BR      bdn2
bdn1:   PUTV    T0
        SETV    T1, 0
bdn2:   GETV    T0                      ; the mark's height: 3/2 of it
        SHR
        STR     R2
        LDN     RA
        ADD
        PLO     R9
        SMI     100                     ; (never past the table)
        BNF     bdn3
        LDI     99
        PLO     R9
bdn3:   GETV    T1
        BNZ     bdn5
        GLO     R9                      ; late: under the line
        SMI     31
        BNF     bdn4
        LDI     30
        PLO     R9
bdn4:   GLO     R9
        SDI     0
        PLO     R9
bdn5:   GLO     R9
        FCALL   gauge_mk
        KEYP    5
        BNZ     bdn6
        GETV    T1                      ; off the gauge's foot: too late
        BNZ     bdn9
        GETV    T0
        SMI     LATE_END
        BNF     bdn9
bdn6:   GETV    T0                      ; the mistake: SNAP_LATE jiffies all of it
        SMI     SNAP_LATE+1
        BNF     bdn7
        SETV    T0, SNAP_LATE
bdn7:   GETV    T0                      ; x 12
        SHL
        SHL
        STR     R2
        SHL
        ADD
        PUTV    AARGS+4
        BZ      bdn8a
        GETV    T1
        BZ      bdn8
        GETV    AARGS+4
        SDI     0
        STR     RA
bdn8:   SND     UI_SELECT
        BR      swing
bdn8a:  SND     UI_GO
swing:  GETV    CLUB                    ; the club, the line, the power, the
        PUTV    AARGS                   ;  timing, the scene it was aimed in
        GETV    AIM
        PUTV    AARGS+1
        GETV    AIM+1
        PUTV    AARGS+2
        GETV    LEVEL
        PUTV    AARGS+3
        GETV    SCNSV
        PUTV    AARGS+5
        SETV    ANARG, 6
        SETV    MODE, P_SENT
        LDI     ACT_SWING
        FCALL   act_q
        FJMP    msg_row
bdn9:   FRET
