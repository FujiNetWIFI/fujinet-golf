' ===========================================================================
' menus.bas -- the screens before a room, as src/menus.c: the title, the
' name, the rooms. Twenty letters a row, twelve rows.
'
' A name is picked a letter at a time with the disc (the hand controller
' has no letters; FujiBlast's picker): up and down turn through A-Z and
' 0-9, right or FIRE takes the letter, left or CLEAR takes one back, a
' keypad digit is taken at once, ENTER is done. With an ECS, its keyboard
' types it: letters and digits, the left arrow takes one back, RTN is done.
'
' The title's tune plays from the title until a room is entered. 0 turns
' the sound off and on (not where a digit is a letter).
' ===========================================================================

    DIM mnt, mnp

' menu_tune: the title's tune, if it is not playing.
menu_tune: PROCEDURE
    IF mus_on THEN RETURN
    IF snd_off THEN RETURN
    #val = T_TITLE1 : #wrd = T_TITLE2 : GOSUB snd_tune
END

' title: until FIRE or ENTER.
title: PROCEDURE
    GOSUB gfx_begin
    GOSUB view_hide
    row = 1 : val = STIC_DKGREEN : GOSUB gfx_bar
    row = 2 : val = STIC_DKGREEN : GOSUB gfx_bar
    PRINT AT 23 COLOR fgbg(STIC_WHITE, STIC_DKGREEN), "FUJINET   GOLF"
    PRINT AT 44 COLOR fgbg(STIC_YELLOW, STIC_DKGREEN), "ON ANY MACHINE"
    PRINT AT 83 COLOR CW_WHITE, "EIGHT PLAYERS,"
    PRINT AT 101 COLOR CW_WHITE, "COURSES BY EVERYONE"
    ' a strip of fairway: the golfer at his swing, the pin
    row = 7 : val = STIC_GREEN : GOSUB gfx_bar
    row = 8 : val = STIC_GREEN : GOSUB gfx_bar
    PRINT AT 205 COLOR CW_YELLOW, "PRESS FIRE"
    PRINT AT 226 COLOR CW_TAN, "0: SOUND"
    GOSUB menu_tune
    #pmx = 116 : pmy = 61 : pmz = 13 : GOSUB pm_pin
    #pmx = 72 : pmy = 61 : pmz = 2 : pms = 255 : GOSUB pm_ball
    golf_col = STIC_RED
    mnt = 0 : mnp = 255
    DO
        GOSUB tick
        GOSUB view_step
        mnt = mnt + 1
        ' his swing, over and over: address, back, the top, through, the finish
        tmp = title_pose(mnt / 16 AND 15)
        IF tmp <> mnp THEN
            mnp = tmp
            #pmx = 72 : pmy = 61 : pmz = tmp : GOSUB pm_golfer
        END IF
        IF ev_key = 48 THEN
            GOSUB snd_toggle_mute
            GOSUB menu_tune
        END IF
        IF (ev_btn AND BTN_FIRE) <> 0 OR ev_key = KEY_RETURN THEN EXIT DO
    LOOP WHILE 1
    sid = UI_GO : GOSUB snd_cue
    GOSUB pm_wipe
END

title_pose:
    DATA 0, 0, 0, 0, 0, 1, 2, 2, 3, 4, 4, 4, 4, 4, 0, 0

' name_entry: MYNAME, 1 to 8 letters and digits.
    DIM ne_n, ne_c, ne_rep
name_entry: PROCEDURE
    GOSUB gfx_begin
    GOSUB view_hide
    row = 1 : val = STIC_BLUE : GOSUB gfx_bar
    PRINT AT 21 COLOR CB_WHITE, "WHAT IS YOUR NAME?"
    IF kb_on THEN
        PRINT AT 141 COLOR CW_TAN, "TYPE IT, THEN RTN"
        PRINT AT 180 COLOR CW_TAN, "OR, WITH THE DISC:"
    END IF
    PRINT AT 200 COLOR CW_TAN, "UP/DOWN, FIRE: TAKE"
    PRINT AT 220 COLOR CW_TAN, "CLEAR:BACK ENTER:OK"
    ne_n = 0 : ne_c = 65 : ne_rep = 0
    POKE MYNAME, 0
    prev_dir = 0
    DO
        row = 4 : GOSUB gfx_clear_row
        #adr = MYNAME : cnt = NAME_LEN : #loc = 86 : #clr = CW_WHITE : GOSUB gfx_cstr
        IF ne_n < NAME_LEN THEN
            ' the letter in hand, and a dash in turn
            IF #frame_count AND 16 THEN
                #BACKTAB(86 + ne_n) = (ne_c - 32) * 8 + CW_YELLOW
            ELSE
                #BACKTAB(86 + ne_n) = 13 * 8 + CW_YELLOW
            END IF
        END IF
        GOSUB tick
        val = 0
        IF ev_dir AND (IN_UP + IN_DOWN) THEN
            val = 1 : ne_rep = 18
        ELSEIF inp_dir AND (IN_UP + IN_DOWN) THEN
            ne_rep = ne_rep - 1
            IF ne_rep = 0 THEN val = 1 : ne_rep = 5
        END IF
        IF val THEN
            IF (ev_dir OR inp_dir) AND IN_UP THEN GOSUB ne_next ELSE GOSUB ne_prev
            sid = UI_TICK : GOSUB snd_cue
        END IF
        tmp = 0                         ' a letter to add
        val = IN_RIGHT : GOSUB pressed
        IF val <> 0 OR (ev_btn AND BTN_FIRE) <> 0 THEN tmp = ne_c
        IF ev_key >= 48 AND ev_key <= 57 THEN tmp = ev_key
        IF ev_key >= 65 AND ev_key <= 90 THEN tmp = ev_key
        IF tmp <> 0 AND ne_n < NAME_LEN THEN
            POKE MYNAME + ne_n, tmp : ne_n = ne_n + 1 : POKE MYNAME + ne_n, 0
            sid = UI_SELECT : GOSUB snd_cue
        END IF
        val = IN_LEFT : GOSUB pressed
        IF ev_key = KEY_BACK THEN val = 1
        IF ev_key = KEY_ESC THEN val = 1
        IF val <> 0 AND ne_n > 0 THEN
            ne_n = ne_n - 1 : POKE MYNAME + ne_n, 0
        END IF
        prev_dir = inp_dir
        IF ev_key = KEY_RETURN AND ne_n >= 1 THEN EXIT DO
    LOOP WHILE 1
END

' the letters run A-Z then 0-9
ne_next: PROCEDURE
    ne_c = ne_c + 1
    IF ne_c = 91 THEN ne_c = 48
    IF ne_c = 58 THEN ne_c = 65
END
ne_prev: PROCEDURE
    ne_c = ne_c - 1
    IF ne_c = 64 THEN ne_c = 57
    IF ne_c = 47 THEN ne_c = 90
END

' room_list: the rooms on the server, one picked into SRVTBL (val = 1),
' or val = 0 (no answer, or CLEAR). A room: its name, people seated, and
' W (waiting) or the hole being played.
    DIM rl_sel, rl_row
room_list: PROCEDURE
    GOSUB gfx_begin
    GOSUB view_hide
    PRINT AT 82 COLOR CW_YELLOW, "ASKING FOR ROOMS"
    #adr = SRVHOST : cnt = 20 : row = 6 : #clr = CW_WHITE : GOSUB gfx_ccentre
    GOSUB net_rooms
    IF room_n = 0 THEN
        GOSUB net_close
        GOSUB msg_host
        val = 0
        RETURN
    END IF
    GOSUB gfx_begin
    row = 0 : val = STIC_BLUE : GOSUB gfx_bar
    PRINT AT 1 COLOR CB_WHITE, "FUJINET GOLF: ROOMS"
    FOR rl_row = 0 TO room_n - 1
        #adr = ROOMS + rl_row * ROOM_REC + 8
        #loc = (2 + rl_row) * 20 + 1 : cnt = 12 : #clr = CW_WHITE : GOSUB gfx_cstrn
        #adr = ROOMS + rl_row * ROOM_REC
        #loc = (2 + rl_row) * 20 + 14
        #num = rb(#adr + 20) : #clr = CW_YELLOW : GOSUB gfx_num
        tmp = rb(#adr + 22)
        IF tmp = PH_WAIT THEN
            #BACKTAB((2 + rl_row) * 20 + 17) = 55 * 8 + CW_TAN          ' W
        ELSE
            #BACKTAB((2 + rl_row) * 20 + 16) = 40 * 8 + CW_GREEN        ' H(ole)
            #loc = (2 + rl_row) * 20 + 17 : #num = rb(#adr + 23) : #clr = CW_GREEN : GOSUB gfx_num
        END IF
    NEXT rl_row
    row = 11 : val = STIC_BLUE : GOSUB gfx_bar
    PRINT AT 220 COLOR CB_WHITE, "DISC:PICK FIRE:JOIN"
    rl_sel = 0
    prev_dir = 0
    DO
        FOR rl_row = 0 TO room_n - 1
            IF rl_row = rl_sel THEN
                #BACKTAB((2 + rl_row) * 20) = 30 * 8 + CW_YELLOW
            ELSE
                #BACKTAB((2 + rl_row) * 20) = 0
            END IF
        NEXT rl_row
        GOSUB tick
        GOSUB net_poll
        IF net_r = NET_LOST THEN val = 0 : RETURN
        IF ev_key = KEY_ESC THEN val = 0 : RETURN
        IF ev_key = 48 THEN
            GOSUB snd_toggle_mute
            GOSUB menu_tune
        END IF
        val = IN_UP : GOSUB rep
        IF val <> 0 AND rl_sel > 0 THEN rl_sel = rl_sel - 1 : sid = UI_TICK : GOSUB snd_cue
        val = IN_DOWN : GOSUB rep
        IF val <> 0 AND rl_sel + 1 < room_n THEN rl_sel = rl_sel + 1 : sid = UI_TICK : GOSUB snd_cue
        prev_dir = inp_dir
        IF (ev_btn AND BTN_FIRE) <> 0 OR ev_key = KEY_RETURN THEN EXIT DO
    LOOP WHILE 1
    sid = UI_GO : GOSUB snd_cue
    FOR idx = 0 TO ROOM_LEN - 1
        chr = rb(ROOMS + rl_sel * ROOM_REC + idx)
        IF chr >= 65 AND chr <= 90 THEN chr = chr + 32
        POKE SRVTBL + idx, chr
    NEXT idx
    POKE SRVTBL + ROOM_LEN, 0
    val = 1
END

' ask_play: PLAY or WATCH, asked going into a room (SRVTBL): watching.
' val = 0: back.
    DIM ap_was
ask_play: PROCEDURE
    GOSUB gfx_begin
    GOSUB view_hide
    row = 0 : val = STIC_BLUE : GOSUB gfx_bar
    PRINT AT 5 COLOR CB_WHITE, "GOING INTO"
    GOSUB room_upper
    #adr = STXT : cnt = ROOM_LEN : row = 2 : #clr = CW_YELLOW : GOSUB gfx_ccentre
    PRINT AT 182 COLOR CW_TAN, "DISC, THEN FIRE"
    PRINT AT 224 COLOR CW_TAN, "CLEAR: BACK"
    watching = 0 : ap_was = 255
    DO
        IF watching <> ap_was THEN
            ap_was = watching
            row = 4 : val = STIC_BLUE * (1 - watching) : GOSUB gfx_bar
            row = 6 : val = STIC_BLUE * watching : GOSUB gfx_bar
            IF watching THEN #clr = CW_WHITE ELSE #clr = CB_WHITE
            PRINT AT 88 COLOR #clr, "PLAY"
            IF watching THEN #clr = CB_WHITE ELSE #clr = CW_WHITE
            PRINT AT 127 COLOR #clr, "WATCH"
        END IF
        GOSUB tick
        IF ev_key = 48 THEN
            GOSUB snd_toggle_mute
            GOSUB menu_tune
        END IF
        IF ev_key = KEY_ESC THEN val = 0 : RETURN
        val = IN_UP + IN_LEFT : GOSUB pressed
        IF val <> 0 OR ev_key = 80 THEN watching = 0                    ' P
        val = IN_DOWN + IN_RIGHT : GOSUB pressed
        IF val <> 0 OR ev_key = 87 THEN watching = 1                    ' W
        IF watching <> ap_was THEN sid = UI_TICK : GOSUB snd_cue
    LOOP WHILE (ev_btn AND BTN_FIRE) = 0 AND ev_key <> KEY_RETURN
    sid = UI_GO : GOSUB snd_cue
    prev_dir = inp_dir
    val = 1
END
