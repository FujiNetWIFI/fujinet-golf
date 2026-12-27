' ===========================================================================
' play.bas -- a hole, as src/play.c: the picture the server drew, the two
' rows of words, the aim, the club, the swing gauge and the shot's flight.
'
' The gauge: FIRE starts it rising, FIRE again takes the power where it is
' (past 100 is an overswing: mistakes count for more), then a mark falls
' back to the line at the gauge's foot and a third FIRE on the line hits
' the ball straight: early hooks it, late slices it. It is timed in
' sixtieths of a second on every machine; here a pass of the main loop
' can take more than one, so a press is taken at the jiffy the frame
' handler saw it (#fire_at), not at the pass that found it.
'
' The words (twenty letters a row; server/internal/intv/words.go has
' them too, for refview's pictures):
'   HOLE 12 PAR 5 >12 45     the hole, its par, the wind, the shot clock
'   1W 250Y 412Y FAIRWAY     our shot: the club, its carry, the way to the
'                            pin, the lie on the lie's colour
'   PT 40FT 18FT >2.5        ...on the green: the gauge's length, the way
'                            to the cup, the green's fall
'   THOM    142Y   ROUGH     another's: the name on the seat's colour
'   1W 250Y POWER  85%       the gauge up
'   ON THE FAIRWAY 235Y      what the last shot did, on its seat's colour
'   BOGEY IS IN FOR 4        ...or the server's commentary, on blue: it
'                            takes the result's place, never our aim's
' ===========================================================================

    CONST P_IDLE = 0
    CONST P_AIM  = 1
    CONST P_UP   = 2
    CONST P_DOWN = 3
    CONST P_SENT = 4

    CONST BAR_SPEED  = $180     ' the gauge's rows a sixtieth, 8.8: the line to 100% in a second
    CONST SNAP_LATE  = 8        ' this late (or early) is the whole mistake, sixtieths
    CONST AIM_STEP   = 4        ' quarter pixels a step: a pixel
    CONST AIM_FIRST  = 12       ' passes the disc is held before the mark runs
    CONST SWING_FRAMES = 10     ' the golfer's downswing
    CONST EDGE_HOLD  = 24       ' the disc held at the picture's edge this long turns the view
    CONST MSG_SHOW   = 150      ' passes a shot's result stays in the row of words,
    CONST TALK_SHOW  = 240      ' and the commentary's new line
    ' The header and the row of words are made in a buffer (HUDB) and put on
    ' the screen whole: a row cleared and printed where it is shows half
    ' made for a frame, every second while a shot clock runs.
    CONST HUD_AT     = HUDB - $200      ' the buffer's first card, as a place on the screen
    CONST WORDS_AT   = HUD_AT           ' (the words' row is made there,
    CONST WORDS_SCR  = WORDS_ROW * 20   '  and is here on the screen)

    DIM plmode, placed, card_up, want_map
    DIM club, shot_key, wait_sv, turn_t, held, aim_t
    DIM level, bar_dir, fall_t, fall_n, bar_rows, sw_snap
    DIM hud_n, msg_left, hud_putt, wind_dir, fall_dir
    DIM playing, n_fly, n_wait, size, swing_t, vbl_seen
    DIM posed, posed_s, play_auto
    DIM mine, rdy               ' this pass: the shot is ours; the scene the state means is here, and a view
    DIM hdc, hdk, hds, hdt, pfd, pfp, pfw
    DIM #aim, #aim_sent         ' quarter pixels
    DIM #bar_p, #bar_at         ' the gauge's height, rows 8.8; the jiffy it last moved
    DIM late, early             ' the falling mark: jiffies past the line, or short of it
    DIM #bx8, #by8, #sy8        ' the ball's x, its y and its shadow's y, 8.8
    DIM #pc                     ' the script: its next byte
    UNSIGNED #aim, #aim_sent, #bar_p, #bar_at, #bx8, #by8, #sy8, #pc

    DEF FN hdr16(off) = (rb(VHDR + (off)) + rb(VHDR + (off) + 1) * 256)
    DEF FN seatb(sno, fld) = rb(ST + O_SEATS + (sno) * SEAT_REC + (fld))

' play_vars: what the state and the scene say, for this pass.
play_vars: PROCEDURE
    mine = 0
    IF my_seat <> NONE THEN
        IF rb(ST + O_SUBJECT) = my_seat THEN mine = 1
    END IF
    rdy = 0
    IF view_whole THEN
        IF view_sv = rb(ST + O_SV) THEN
            IF rb(VHDR + SN_KIND) <> SK_MAP THEN rdy = 1
        END IF
    END IF
END

' ---- the words ---------------------------------------------------------------

' hud_head: the header.
hud_head: PROCEDURE
    CALL HUD_NEW
    PRINT AT HUD_AT COLOR CW_WHITE, "HOLE"
    #loc = HUD_AT + 5 : #clr = CW_YELLOW : #num = rb(ST + O_HOLE) : GOSUB gfx_num
    PRINT AT HUD_AT + 8 COLOR CW_WHITE, "PAR"
    #loc = HUD_AT + 12 : #num = rb(ST + O_PAR) : GOSUB gfx_num
    hdt = rb(ST + O_WIND_MPH)
    IF hdt THEN
        hdc = ((rb(ST + O_WIND_DIR) + 1) / 2) AND 7
        IF hdc <> wind_dir THEN
            wind_dir = hdc
            val = USR GRAM_PUT(G_WIND, 1, VARPTR arrow_art(0) + hdc * 4)
        END IF
        #BACKTAB(HUD_AT + 14) = G_WIND * 8 + MOB_GRAM + CW_YELLOW
        #loc = HUD_AT + 15 : #num = hdt : GOSUB gfx_num
    ELSE
        PRINT AT HUD_AT + 14 COLOR CW_WHITE, "CALM"
    END IF
    GOSUB hud_clock
    CALL HUD_PUT(0)
END

' hud_clock: the shot clock, at the header's end, while a seat aims.
hud_clock: PROCEDURE
    hdt = rb(ST + O_CLOCK)
    IF hdt = 255 THEN RETURN
    IF rb(ST + O_SUB) <> SS_AIM THEN RETURN
    #loc = HUD_AT + 19 : #clr = CW_WHITE : #num = hdt : GOSUB gfx_numr
END

' hud_unit: after the number gfx_num just wrote (cnt digits from #loc):
' Y, or FT when hdt is not 0.
hud_unit: PROCEDURE
    IF hdt THEN
        #BACKTAB(#loc + cnt) = 38 * 8 + #clr
        #BACKTAB(#loc + cnt + 1) = 52 * 8 + #clr
    ELSE
        #BACKTAB(#loc + cnt) = 57 * 8 + #clr
    END IF
END

' hud_club: the club in hand and how far it carries (the putter: the feet
' a full gauge rolls the ball), at the row's start. hud_putt: it is the
' putter on a green.
hud_club: PROCEDURE
    hdk = club
    IF plmode = P_IDLE THEN hdk = rb(ST + O_CLUB)
    val = hdk : GOSUB cat_club
    #adr = STXT : cnt = 2 : #loc = WORDS_AT : #clr = CW_WHITE : GOSUB gfx_cstr
    GOSUB cat_clubs
    hud_putt = 0
    IF rb(ST + O_PUTT_FT) <> 0 THEN
        IF hdk + 1 = cnt THEN hud_putt = 1
    END IF
    IF hud_putt THEN
        #num = rb(ST + O_PUTT_FT) : hdt = 1
    ELSE
        val = hdk : GOSUB cat_carry
        #num = #val : hdt = 0
    END IF
    #loc = WORDS_AT + 3 : #clr = CW_WHITE : GOSUB gfx_num
    GOSUB hud_unit
END

' hud_dist: how far the pin is, in the row's middle.
hud_dist: PROCEDURE
    #loc = WORDS_AT + 8 : #clr = CW_YELLOW : #num = st16(O_DIST) : GOSUB gfx_num
    hdt = rb(ST + O_UNIT)
    GOSUB hud_unit
END

' hud_lie: the lie's name at the row's end, on the lie's colour.
hud_lie: PROCEDURE
    hdc = rb(ST + O_LIE)
    IF hdc >= N_LIES THEN RETURN
    val = hdc : GOSUB cat_lie
    IF cnt > 7 THEN cnt = 7
    #adr = STXT : #loc = WORDS_AT + 20 - cnt : #clr = lie_clr(hdc) : GOSUB gfx_cstr
END

' hud_fall: which way the green falls and how steeply, where the lie goes.
hud_fall: PROCEDURE
    hdt = rb(ST + O_FALL_PCT)
    IF hdt = 0 THEN RETURN
    IF rb(ST + O_UNIT) = 0 THEN RETURN
    hdc = ((rb(ST + O_FALL_DIR) + 1) / 2) AND 7
    IF hdc <> fall_dir THEN
        fall_dir = hdc
        val = USR GRAM_PUT(G_FALL, 1, VARPTR arrow_art(0) + hdc * 4)
    END IF
    #BACKTAB(WORDS_AT + 13) = G_FALL * 8 + MOB_GRAM + CW_YELLOW
    #loc = WORDS_AT + 14 : #clr = CW_YELLOW : #num = hdt / 10 : GOSUB gfx_num
    #BACKTAB(#loc + cnt) = 14 * 8 + CW_YELLOW
    #BACKTAB(#loc + cnt + 1) = (16 + hdt % 10) * 8 + CW_YELLOW
END

' hud_msg: what the last shot did, in the row's middle, the row its
' seat's colour.
hud_msg: PROCEDURE
    hds = rb(ST + O_MSG_SEAT)
    #clr = seat_clr(hds)
    FOR hdc = 0 TO 19
        #BACKTAB(WORDS_AT + hdc) = #clr
    NEXT hdc
    val = rb(ST + O_MSG) : GOSUB cat_msg
    hdk = cnt                           ' its length, and its yards' (a space, the digits, Y)
    #num = 0
    IF rb(ST + O_MSG) < MSG_GIMME THEN #num = st16(O_MSG_VAL)
    hdt = 0
    IF #num THEN
        hdt = 3
        IF #num > 9 THEN hdt = 4
        IF #num > 99 THEN hdt = 5
    END IF
    hdc = 0
    IF hdk + hdt < 20 THEN hdc = (20 - hdk - hdt) / 2
    #adr = STXT : cnt = 20 - hdc : #loc = WORDS_AT + hdc : GOSUB gfx_cstr
    IF hdt THEN
        #loc = WORDS_AT + hdc + hdk + 1 : GOSUB gfx_num
        #BACKTAB(#loc + cnt) = 57 * 8 + #clr
    END IF
END

' hud_talk: the commentary, centred.
hud_talk: PROCEDURE
    FOR hdc = 0 TO 19
        #BACKTAB(WORDS_AT + hdc) = CB_WHITE
    NEXT hdc
    #adr = TALKB : cnt = 20 : GOSUB gfx_clen
    #loc = WORDS_AT + (20 - cnt) / 2 : #clr = CB_WHITE : GOSUB gfx_cstr
END

' power_row: the power's number alone.
power_row: PROCEDURE
    #BACKTAB(WORDS_SCR + 15) = 0 : #BACKTAB(WORDS_SCR + 16) = 0
    #loc = WORDS_SCR + 17 : #clr = CW_YELLOW : #num = level : GOSUB gfx_numr
    #BACKTAB(WORDS_SCR + 18) = 5 * 8 + CW_YELLOW
END

' hud_words: the row under the picture.
hud_words: PROCEDURE
    CALL HUD_NEW
    GOSUB hud_make
    CALL HUD_PUT(WORDS_ROW)
    IF plmode = P_UP OR plmode = P_DOWN THEN GOSUB power_row
END

' hud_make: what the row of words says, into the buffer.
hud_make: PROCEDURE
    IF plmode = P_UP OR plmode = P_DOWN THEN
        GOSUB hud_club
        PRINT AT WORDS_AT + 8 COLOR CW_WHITE, "POWER"
        RETURN
    END IF
    IF msg_left THEN
        IF rb(TALKB) <> 0 THEN
            IF plmode <> P_AIM THEN GOSUB hud_talk : RETURN
        ELSE
            IF rb(ST + O_MSG) <> 0 THEN
                IF rb(ST + O_MSG_SEAT) < SEATS THEN GOSUB hud_msg : RETURN
            END IF
            msg_left = 0
        END IF
    END IF
    hds = rb(ST + O_SUBJECT)
    IF hds >= SEATS THEN
        IF view_whole THEN
            IF rb(VHDR + SN_KIND) = SK_MAP THEN PRINT AT WORDS_AT COLOR CW_WHITE, "THE HOLE FROM ABOVE"
        END IF
        RETURN
    END IF
    IF mine THEN
        GOSUB hud_club
        GOSUB hud_dist
        IF hud_putt THEN GOSUB hud_fall ELSE GOSUB hud_lie
    ELSE
        #clr = seat_clr(hds) : #adr = ST + O_SEATS + hds * SEAT_REC + S_NAME : cnt = NAME_LEN
        #loc = WORDS_AT : GOSUB gfx_cstrn
        GOSUB hud_dist
        GOSUB hud_lie
    END IF
END

' ---- the things on the picture -------------------------------------------------

show_aim: PROCEDURE
    pmy = 255
    IF rdy THEN
        IF rb(ST + O_SUBJECT) <> NONE THEN
            IF rb(ST + O_SUB) = SS_AIM OR plmode <> P_IDLE THEN
                pmy = rb(VHDR + SN_AIMROW)
                IF plmode = P_IDLE THEN #pmx = st16(O_AIMX) ELSE #pmx = #aim
            END IF
        END IF
    END IF
    GOSUB pm_aim
END

' pose: the golfer in pose tmp (he wears the colour of whose shot it is).
pose: PROCEDURE
    IF tmp = posed THEN RETURN
    posed = tmp
    posed_s = rb(ST + O_SUBJECT)
    IF rb(VHDR + SN_KIND) <> SK_VIEW THEN RETURN
    IF hdr16(SN_BALLX) = $FFFF THEN RETURN
    golf_col = seat_col(0)
    IF posed_s < SEATS THEN golf_col = seat_col(posed_s)
    #pmx = hdr16(SN_BALLX) : pmy = rb(VHDR + SN_BALLY) : pmz = posed : GOSUB pm_golfer
END

' place: the scene is whole: the pin, the ball and the golfer go on it.
place: PROCEDURE
    placed = view_sv
    GOSUB pm_bar_off
    pmz = 255 : GOSUB pm_golfer
    IF rb(VHDR + SN_KIND) = SK_MAP THEN
        ' the map: the pin, and our ball
        #pmx = hdr16(SN_PINX) : pmy = rb(VHDR + SN_PINY) : pmz = 5 : GOSUB pm_pin
        pmy = 255 : GOSUB pm_aim
        pmz = 0 : pms = 255
        IF my_seat <> NONE THEN
            IF seatb(my_seat, S_FLAGS) AND SF_USED THEN
                #pmx = seatb(my_seat, S_MAPX) + seatb(my_seat, S_MAPX + 1) * 256
                pmy = seatb(my_seat, S_MAPY) : pmz = 2
            END IF
        END IF
        GOSUB pm_ball
        RETURN
    END IF
    #pmx = hdr16(SN_PINX) : pmy = rb(VHDR + SN_PINY) : pmz = rb(VHDR + SN_PINH) : GOSUB pm_pin
    posed = 255
    pmz = 0 : pms = 255
    IF hdr16(SN_BALLX) <> $FFFF THEN
        #pmx = hdr16(SN_BALLX) : pmy = rb(VHDR + SN_BALLY) : pmz = 2
        GOSUB pm_ball
        tmp = 0 : GOSUB pose
    ELSE
        GOSUB pm_ball
    END IF
    GOSUB show_aim
END

' begin_aim: it is our shot: the caddie's club and line to begin with.
begin_aim: PROCEDURE
    plmode = P_AIM
    club = rb(ST + O_CLUB)
    #aim = st16(O_AIMX)
    #aim_sent = #aim
    level = 0
    msg_left = 0
    GOSUB pm_bar_off
    sid = UI_TURN : GOSUB snd_cue
END

play_enter: PROCEDURE
    GOSUB gfx_begin
    plmode = P_IDLE
    playing = 0
    card_up = 0 : want_map = 0
    placed = 0
    shot_key = 255
    wait_sv = 0
    wind_dir = 255 : fall_dir = 255
    msg_left = 0
    hud_n = rb(ST + O_MSG_N)
    IF view_sv <> rb(ST + O_SV) THEN GOSUB view_blank
    GOSUB view_show
    GOSUB play_state
END

' play_state: a new state came.
play_state: PROCEDURE
    IF my_seat = NONE THEN              ' watching: no shot of ours, and none remembered
        shot_key = 255
        IF plmode <> P_IDLE THEN plmode = P_IDLE : GOSUB pm_bar_off
    END IF
    IF card_up THEN GOSUB card_draw : RETURN
    GOSUB play_vars
    ' a turn is a seat's stroke on a hole: a new one starts our aim
    hdk = (rb(ST + O_SUBJECT) * 16 + rb(ST + O_STROKE) + rb(ST + O_HOLE) * 64) AND 255
    hdt = 0                             ' ours, and to be aimed
    IF mine THEN
        IF rb(ST + O_SUB) = SS_AIM THEN hdt = 1
    END IF
    IF hdt THEN
        IF plmode = P_IDLE AND playing = 0 AND hdk <> shot_key THEN
            shot_key = hdk
            GOSUB begin_aim
        END IF
    ELSEIF plmode <> P_IDLE THEN
        ' no longer ours (the clock, or the hole ended): unless our swing is in the air
        hdc = 1
        IF plmode = P_SENT THEN
            IF rb(ST + O_SUB) = SS_FLY THEN hdc = 0
        END IF
        IF hdc THEN plmode = P_IDLE : GOSUB pm_bar_off
    END IF
    IF plmode = P_SENT AND hdt <> 0 AND net_acked <> 0 AND playing = 0 AND seg_ready = 0 AND hdk <> shot_key THEN
        shot_key = hdk
        GOSUB begin_aim
    END IF
    GOSUB hud_head
    IF hud_n <> rb(ST + O_MSG_N) THEN
        hud_n = rb(ST + O_MSG_N)
        IF rb(ST + O_MSG) <> 0 THEN msg_left = MSG_SHOW
    END IF
    GOSUB hud_words
    IF rdy <> 0 AND placed = view_sv AND playing = 0 THEN
        ' the next player from the same spot: the picture is the same one,
        ' the golfer is not (his colour; at address)
        hds = rb(ST + O_SUBJECT)
        IF hds <> NONE AND hds <> posed_s AND plmode < P_UP THEN
            posed = 255
            tmp = 0 : GOSUB pose
        END IF
        GOSUB show_aim
    END IF
END

' play_restore: the hole's screen again, after a screen of words.
play_restore: PROCEDURE
    GOSUB gfx_begin
    placed = 0                          ' (its things go back on at the next pass)
    wind_dir = 255 : fall_dir = 255
    GOSUB view_show
    GOSUB play_state                    ' (the seat, or the turn, may be another by now)
END

' play_text: the server's words came.
play_text: PROCEDURE
    IF card_up THEN GOSUB card_text : RETURN
    IF (net_said AND 1) = 0 THEN RETURN
    IF rb(TALKB) <> 0 THEN msg_left = TALK_SHOW
    IF plmode <> P_UP AND plmode <> P_DOWN THEN GOSUB hud_words
END

' play_esc: val = 1 if ESC closed something.
play_esc: PROCEDURE
    val = 0
    IF card_up THEN
        card_up = 0
        GOSUB play_restore
        val = 1
        RETURN
    END IF
    IF want_map THEN
        want_map = 0
        POKE RAWB + 3, SK_VIEW
        na_act = ACT_VIEW : na_n = 1 : GOSUB net_act
        val = 1
    END IF
END

' ---- the script ----------------------------------------------------------------

' play_script: a segment is ready: play it (play_frame starts it once the
' scene is whole).
play_script: PROCEDURE
    GOSUB play_vars
    IF card_up THEN RETURN              ' (the scorecard's: play_frame starts it after)
    IF seg_ready = 0 OR rdy = 0 OR playing <> 0 THEN RETURN
    #pc = SCRIPT
    playing = 1
    n_fly = 0 : n_wait = 0
    vbl_seen = vbl
    IF plmode <> P_IDLE THEN
        plmode = P_IDLE
        GOSUB pm_bar_off
    END IF
    pmy = 255 : GOSUB pm_aim
    msg_left = 0
    GOSUB hud_words
END

draw_ball: PROCEDURE
    #pmx = #bx8 / 256 : pmy = #by8 / 256 : pmz = size AND $7F
    pms = 255
    IF (size AND SIZE_NO_SHADOW) = 0 THEN pms = #sy8 / 256
    GOSUB pm_ball
END

fly: PROCEDURE
    #bx8 = #bx8 + PEEK(SC_VX)
    #by8 = #by8 + PEEK(SC_VY)
    #sy8 = #sy8 + PEEK(SC_VS)
END

' script_frame: one frame of the script.
script_frame: PROCEDURE
    IF swing_t THEN
        swing_t = swing_t - 1
        IF swing_t = SWING_FRAMES / 2 THEN tmp = 3 : GOSUB pose
        IF swing_t = 0 THEN tmp = 4 : GOSUB pose
        RETURN
    END IF
    IF n_fly THEN
        n_fly = n_fly - 1
        GOSUB fly
        GOSUB draw_ball
        RETURN
    END IF
    IF n_wait THEN n_wait = n_wait - 1 : RETURN
    DO
        chr = rb(#pc) : #pc = #pc + 1
        IF chr = OP_SET THEN
            ' x 16.8 (a picture's is under 256: its low two bytes), y and the shadow's y 8.8
            #bx8 = rb(#pc) + rb(#pc + 1) * 256
            #by8 = rb(#pc + 3) + rb(#pc + 4) * 256
            #sy8 = rb(#pc + 5) + rb(#pc + 6) * 256
            #pc = #pc + 7
            GOSUB draw_ball
        ELSEIF chr = OP_FLY THEN
            n_fly = rb(#pc) - 1
            POKE SC_VX, rb(#pc + 1) + rb(#pc + 2) * 256
            POKE SC_VY, rb(#pc + 3) + rb(#pc + 4) * 256
            POKE SC_VS, rb(#pc + 5) + rb(#pc + 6) * 256
            #pc = #pc + 7
            GOSUB fly
            GOSUB draw_ball
            RETURN
        ELSEIF chr = OP_SIZE THEN
            size = rb(#pc) : #pc = #pc + 1
            GOSUB draw_ball
        ELSEIF chr = OP_SOUND THEN
            sid = rb(#pc) : #pc = #pc + 1
            GOSUB snd_cue
        ELSEIF chr = OP_WAIT THEN
            n_wait = rb(#pc) - 1 : #pc = #pc + 1
            RETURN
        ELSEIF chr = OP_SWING THEN
            swing_t = SWING_FRAMES
            tmp = 2 : GOSUB pose
            RETURN
        ELSE
            ' OP_END, or not a script: end it
            playing = 0
            GOSUB net_done
            RETURN
        END IF
    LOOP WHILE 1
END

' ---- our shot --------------------------------------------------------------------

' swing: the club, where the aim mark was, the power, the timing's
' mistake (sw_snap, a signed byte) and the scene it was aimed in.
swing: PROCEDURE
    POKE RAWB + 3, club
    POKE RAWB + 4, #aim AND 255
    POKE RAWB + 5, #aim / 256
    POKE RAWB + 6, level
    POKE RAWB + 7, sw_snap
    POKE RAWB + 8, view_sv
    na_act = ACT_SWING : na_n = 6 : GOSUB net_act
    plmode = P_SENT
    GOSUB hud_words
END

' power_at: level = the power a gauge bar_rows high is: its height squared.
power_at: PROCEDURE
    #val = bar_rows * bar_rows / (GAUGE_FULL * GAUGE_FULL / 100)
    IF #val > 120 THEN #val = 120
    level = #val
END

' bar_frame: the gauge goes by the clock (sixtieths), not by how often we
' get here: a slow pass moves it further, never slower. A FIRE found this
' pass was pressed at #fire_at: the gauge is played up to that jiffy, the
' press taken there, and the jiffies since go to what the press began.
bar_frame: PROCEDURE
    #val = #frame_count - #bar_at
    #bar_at = #frame_count
    IF #val > 6 THEN #val = 6
    pfd = #val                          ' jiffies to play,
    pfp = 255                           ' ...those of them before the press (255: none)
    IF ev_btn AND BTN_FIRE THEN
        #val = #frame_count - #fire_at
        IF #val > pfd THEN #val = pfd
        pfp = pfd - #val
    END IF
    IF plmode = P_UP THEN
        pfw = level
        cnt = pfd
        IF pfp <> 255 THEN cnt = pfp
        WHILE cnt
            cnt = cnt - 1
            IF bar_dir THEN
                #bar_p = #bar_p + BAR_SPEED
                IF #bar_p >= GAUGE_MAX * 256 THEN #bar_p = GAUGE_MAX * 256 : bar_dir = 0
            ELSEIF #bar_p <= BAR_SPEED THEN
                plmode = P_AIM            ' it fell back: no swing
                GOSUB pm_bar_off
                tmp = 0 : GOSUB pose
                GOSUB hud_words
                RETURN
            ELSE
                #bar_p = #bar_p - BAR_SPEED
            END IF
        WEND
        bar_rows = #bar_p / 256
        GOSUB power_at
        bar_lv = bar_rows : bar_cur = $80 : GOSUB pm_bar
        tmp = 0
        IF bar_rows > 20 THEN tmp = 1
        IF bar_rows > 60 THEN tmp = 2
        GOSUB pose
        IF pfp <> 255 THEN
            ' the power is taken; the mark falls to the line as fast as it rose
            plmode = P_DOWN
            fall_n = (#bar_p + BAR_SPEED - 1) / BAR_SPEED
            fall_t = pfd - pfp
            IF level = 0 THEN level = 1
            sid = UI_SELECT : GOSUB snd_cue
            GOSUB hud_words
        ELSEIF level <> pfw THEN
            GOSUB power_row
        END IF
        RETURN
    END IF
    ' P_DOWN: the mark, a row and a half a jiffy
    IF pfp <> 255 THEN fall_t = fall_t + pfp ELSE fall_t = fall_t + pfd
    late = 0 : early = 0
    IF fall_t >= fall_n THEN late = fall_t - fall_n ELSE early = fall_n - fall_t
    bar_lv = bar_rows
    pfw = late * 3 / 2                  ' rows under the line,
    IF pfw > GAUGE_LOW THEN pfw = GAUGE_LOW
    IF late THEN
        bar_cur = 256 - pfw
    ELSE
        bar_cur = early * 3 / 2         ' or over it
        IF bar_cur > GAUGE_MAX THEN bar_cur = GAUGE_MAX
    END IF
    GOSUB pm_bar
    IF pfp <> 255 OR pfw >= GAUGE_LOW THEN
        IF late > SNAP_LATE THEN late = SNAP_LATE
        IF early > SNAP_LATE THEN early = SNAP_LATE
        IF late = 0 AND early = 0 THEN sid = UI_GO ELSE sid = UI_SELECT
        GOSUB snd_cue
        ' the mistake, -100 (early: a hook) to 100 (late: a slice), a signed byte
        sw_snap = late * (100 / SNAP_LATE)
        IF early THEN sw_snap = 256 - early * (100 / SNAP_LATE)
        GOSUB swing
    END IF
END

' auto_swing: a rig's hook: while play_auto is set the shot is played for
' us, the caddie's club along the caddie's line, as hard as the distance
' asks. (2: and the scorecard is passed too. 3: but a putt is left to the
' controller.)
auto_swing: PROCEDURE
    val = club : GOSUB cat_carry        ' #val: the club's carry
    #wrd = st16(O_DIST)
    GOSUB cat_clubs
    IF rb(ST + O_PUTT_FT) <> 0 THEN
        IF club + 1 = cnt THEN #val = rb(ST + O_PUTT_FT) : #wrd = #wrd + 2
    END IF
    level = 100
    IF #val <> 0 THEN
        IF #wrd < #val THEN level = #wrd * 100 / #val
    END IF
    IF level < 4 THEN level = 4
    sw_snap = 0
    GOSUB swing
END

' clubbed: another club in hand: the server and the others told.
clubbed: PROCEDURE
    POKE RAWB + 3, club
    na_act = ACT_CLUB : na_n = 1 : GOSUB net_act
    sid = UI_TICK : GOSUB snd_cue
    msg_left = 0
    GOSUB hud_words
END

aim_frame: PROCEDURE
    IF play_auto THEN
        IF play_auto <> 3 OR hud_putt = 0 THEN GOSUB auto_swing : RETURN
    END IF
    ' a push moves the mark a pixel; held, it runs. Held at the picture's
    ' edge, the view turns.
    IF inp_dir AND (IN_LEFT + IN_RIGHT) THEN
        IF held < 255 THEN held = held + 1
    ELSE
        held = 0
        turn_t = 0
    END IF
    hdt = 255                           ' a turn asked: 0 left, 1 right
    hdc = 0
    IF rb(VHDR + SN_KIND) = SK_VIEW THEN hdc = 1
    IF held = 1 OR held > AIM_FIRST THEN
        IF inp_dir AND IN_LEFT THEN
            IF #aim >= hdr16(SN_AIMLO) + AIM_STEP THEN
                #aim = #aim - AIM_STEP
                turn_t = 0
            ELSE
                turn_t = turn_t + 1
                IF turn_t > EDGE_HOLD AND hdc <> 0 THEN hdt = 0
            END IF
        ELSE
            IF #aim + AIM_STEP <= hdr16(SN_AIMHI) THEN
                #aim = #aim + AIM_STEP
                turn_t = 0
            ELSE
                turn_t = turn_t + 1
                IF turn_t > EDGE_HOLD AND hdc <> 0 THEN hdt = 1
            END IF
        END IF
    END IF
    ' the keypad's 4 and 6, the keyboard's comma and full stop
    IF hdc THEN
        IF ev_key = 52 OR ev_key = 44 THEN hdt = 0
        IF ev_key = 54 OR ev_key = 46 THEN hdt = 1
    END IF
    IF hdt <> 255 THEN
        POKE RAWB + 3, hdt
        na_act = ACT_TURN : na_n = 1 : GOSUB net_act
        wait_sv = view_sv               ' no swing until the turned view is here
        turn_t = 0
        sid = UI_TICK : GOSUB snd_cue
        RETURN
    END IF
    GOSUB cat_clubs
    hdk = cnt
    val = IN_UP : GOSUB pressed
    IF val <> 0 AND club > 0 THEN
        club = club - 1
        GOSUB clubbed
    ELSE
        val = IN_DOWN : GOSUB pressed
        IF val <> 0 AND club + 1 < hdk THEN
            club = club + 1
            GOSUB clubbed
        END IF
    END IF
    #pmx = #aim : pmy = rb(VHDR + SN_AIMROW) : GOSUB pm_aim
    IF #aim <> #aim_sent THEN
        aim_t = aim_t + 1
        IF aim_t >= 30 THEN             ' the others see the mark move
            aim_t = 0
            #aim_sent = #aim
            POKE RAWB + 3, #aim AND 255
            POKE RAWB + 4, #aim / 256
            na_act = ACT_AIM : na_n = 2 : GOSUB net_act
        END IF
    END IF
    IF ev_btn AND BTN_FIRE THEN
        plmode = P_UP
        level = 0
        #bar_p = 0
        bar_dir = 1
        #bar_at = #fire_at
        bar_lv = 0 : bar_cur = $80 : GOSUB pm_bar
        sid = UI_SELECT : GOSUB snd_cue
        msg_left = 0
        GOSUB hud_words
    END IF
END

' play_frame: a pass of the hole.
play_frame: PROCEDURE
    GOSUB play_vars
    IF card_up THEN
        IF ev_key = 83 OR (ev_btn AND (BTN_CARD + BTN_FIRE)) <> 0 THEN
            card_up = 0
            GOSUB play_restore
        ELSE
            GOSUB card_frame
        END IF
        prev_dir = inp_dir
        RETURN
    END IF
    IF ev_key = 48 THEN GOSUB snd_toggle_mute
    hdt = 0                             ' we may look away from the hole: aiming, or idle
    IF plmode <= P_AIM AND playing = 0 THEN hdt = 1
    IF hdt THEN
        IF ev_key = 83 OR (ev_btn AND BTN_CARD) <> 0 THEN
            card_up = 1
            GOSUB view_hide
            GOSUB card_enter
            prev_dir = inp_dir
            RETURN
        END IF
        IF ev_key = 77 OR (ev_btn AND BTN_MAP) <> 0 THEN
            want_map = 1 - want_map
            IF want_map THEN POKE RAWB + 3, SK_MAP ELSE POKE RAWB + 3, SK_VIEW
            na_act = ACT_VIEW : na_n = 1 : GOSUB net_act
            wait_sv = view_sv
            sid = UI_TICK : GOSUB snd_cue
        END IF
    END IF
    IF view_whole <> 0 AND placed <> view_sv THEN
        GOSUB place
        IF wait_sv <> view_sv THEN wait_sv = 0
        want_map = 0
        IF rb(VHDR + SN_KIND) = SK_MAP THEN want_map = 1
        GOSUB play_vars
        GOSUB hud_head
        GOSUB hud_words
        IF plmode = P_AIM THEN            ' the view turned: the line is its middle again
            #aim = hdr16(SN_AIMX)
            #aim_sent = #aim
        END IF
    END IF
    IF msg_left THEN
        msg_left = msg_left - 1
        IF msg_left = 0 THEN GOSUB hud_words
    END IF
    IF playing THEN
        pfd = vbl - vbl_seen
        vbl_seen = vbl_seen + pfd
        IF pfd > 4 THEN pfd = 4
        WHILE pfd
            pfd = pfd - 1
            IF playing THEN GOSUB script_frame
        WEND
        prev_dir = inp_dir
        RETURN
    END IF
    vbl_seen = vbl
    IF seg_ready <> 0 AND rdy <> 0 THEN
        GOSUB play_script
        prev_dir = inp_dir
        RETURN
    END IF
    IF plmode <> P_IDLE THEN
        ' our view is on its way
        IF rdy = 0 THEN prev_dir = inp_dir : RETURN
        IF wait_sv <> 0 AND wait_sv = view_sv THEN prev_dir = inp_dir : RETURN
    END IF
    IF plmode = P_AIM THEN
        GOSUB aim_frame
    ELSEIF plmode = P_UP OR plmode = P_DOWN THEN
        GOSUB bar_frame
    END IF
    prev_dir = inp_dir
END
