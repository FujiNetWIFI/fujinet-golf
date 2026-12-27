' ===========================================================================
' room.bas -- the waiting room (who is here, the course, the host's
' settings), as src/room.c's, for twenty letters a row. (The scorecard is
' card.bas.)
'
' The waiting room: the course, the eight seats in two columns (a name on
' its seat's colour; the host's number yellow, ours marked), two of the
' eight settings at a time, whether we play or watch, and who is watching.
' The host's disc moves its bar down the list, up and down, and changes a
' line left and right. On the course's line they step through the library;
' digits type a course's number, and FIRE or ENTER takes it. FIRE starts
' the round. Anybody else's bar is on the line that says whether they play:
' left and right (or W) change that, up and down show the other settings.
' ===========================================================================

    CONST N_LINES   = 2 + N_SETTINGS    ' the course, the settings, then ours:
    CONST L_YOU     = 1 + N_SETTINGS    ' do we play or watch
    CONST WT_SEATS  = 3                 ' the seats' first row,
    CONST WT_SETS   = 7                 ' the settings',
    CONST WT_SHOWN  = 2                 ' ...and how many are in sight
    CONST WT_YOU    = 9                 ' do we play,
    CONST WT_WATCH  = 10                ' who is watching

    DIM wt_cur, wt_top, typed_n, wt_asked, wt_pend, wt_host, wt_was, wt_new
    DIM wt_due                          ' 1 + the line of the four whose words are still to draw
    DIM rmi, rmk, rmr, rmv, rms
    DIM #typed, #rmn

' wait_line: row rmr as a line of the list: the cursor's, a blue bar;
' #clr is left the colour to write it in.
wait_line: PROCEDURE
    IF rms THEN
        row = rmr : val = STIC_BLUE : GOSUB gfx_bar
        #clr = CB_WHITE
    ELSE
        row = rmr : GOSUB gfx_clear_row
        #clr = CW_WHITE
    END IF
END

' wait_course: the course: its number and name, or the number being
' typed; under it who drew it, its holes and its par.
wait_course: PROCEDURE
    rms = 0
    IF wt_host <> 0 AND wt_cur = 0 THEN rms = 1
    rmr = 1 : GOSUB wait_line
    IF typed_n THEN
        PRINT AT 20 COLOR #clr, "COURSE"
        #loc = 27 : #num = #typed : GOSUB gfx_num
        #BACKTAB(27 + cnt) = 63 * 8 + #clr
    ELSE
        #loc = 20 : #num = st16(O_COURSE) : GOSUB gfx_num
        #loc = 21 + cnt
        #adr = ST + O_CNAME : cnt = 40 - #loc
        IF cnt > COURSE_NAME THEN cnt = COURSE_NAME
        GOSUB gfx_cstr
    END IF
    row = 2 : GOSUB gfx_clear_row
    PRINT AT 40 COLOR CW_TAN, "BY"
    #adr = ST + O_CAUTHOR : cnt = AUTHOR_LEN : #loc = 43 : #clr = CW_TAN : GOSUB gfx_cstr
    #loc = 52 : #num = rb(ST + O_CHOLES) : GOSUB gfx_num
    #BACKTAB(52 + cnt) = 40 * 8 + CW_TAN
    PRINT AT 56 COLOR CW_TAN, "P"
    #loc = 57 : #num = rb(ST + O_CPAR) : GOSUB gfx_num
END

' wait_seats: the seats, two to a row.
wait_seats: PROCEDURE
    FOR rmi = 0 TO SEATS - 1
        #rmn = (WT_SEATS + rmi / 2) * 20 + (rmi AND 1) * 10
        rmk = seatb(rmi, S_FLAGS)
        #clr = CW_WHITE
        IF rmi = rb(ST + O_HOST) THEN #clr = CW_YELLOW
        #BACKTAB(#rmn) = (17 + rmi) * 8 + #clr
        IF rmk AND SF_USED THEN
            #clr = seat_clr(rmi)
            #adr = ST + O_SEATS + rmi * SEAT_REC + S_NAME : cnt = NAME_LEN : #loc = #rmn + 1 : GOSUB gfx_cstrn
            IF rmi = my_seat THEN #BACKTAB(#rmn + 9) = 28 * 8 + CW_WHITE ELSE #BACKTAB(#rmn + 9) = 0
        ELSE
            FOR rmk = 1 TO 9
                #BACKTAB(#rmn + rmk) = 0
            NEXT rmk
        END IF
    NEXT rmi
END

' wait_set: the setting in sight on line rmi (0 on) of them: its
' label, and its value at the row's end.
wait_set: PROCEDURE
    rmv = wt_top + rmi
    rms = 0
    IF wt_cur = rmv + 1 THEN rms = 1
    rmr = WT_SETS + rmi : GOSUB wait_line
    val = rmv : GOSUB cat_label
    #adr = STXT : cnt = 10 : #loc = rmr * 20 : GOSUB gfx_cstr
    val = rmv : kdx = rb(ST + O_SET + rmv) : GOSUB cat_value
    IF cnt > 11 THEN cnt = 11
    #adr = STXT : #loc = rmr * 20 + 20 - cnt
    IF rms = 0 THEN #clr = CW_YELLOW ELSE #clr = CB_YELLOW
    GOSUB gfx_cstr
END

' wait_you: do we play, and how to change it.
wait_you: PROCEDURE
    rms = 0
    IF wt_cur = L_YOU THEN rms = 1
    rmr = WT_YOU : GOSUB wait_line
    IF my_seat = NONE THEN
        PRINT AT WT_YOU * 20 COLOR #clr, "YOU: WATCHING <PLAY>"
    ELSE
        PRINT AT WT_YOU * 20 COLOR #clr, "YOU: PLAYING <WATCH>"
    END IF
END

' wait_text: who is watching (or that the room is full).
wait_text: PROCEDURE
    #adr = WATCHB : cnt = 20 : #loc = WT_WATCH * 20 : #clr = CW_TAN : GOSUB gfx_cstrn
END

' seat_change: sit down, or stand up and watch. The next state says if
' there was a seat.
seat_change: PROCEDURE
    IF my_seat = NONE THEN
        watching = 0 : na_act = ACT_SIT
    ELSE
        watching = 1 : na_act = ACT_LEAVE
    END IF
    na_n = 0 : GOSUB net_act
    sid = UI_TICK : GOSUB snd_cue
END

' side_push: val = 1 if the disc went left or right, and neither up nor
' down with it (a thumb rolling round must not stand us up).
side_push: PROCEDURE
    val = 0
    IF ev_dir = IN_LEFT OR ev_dir = IN_RIGHT THEN
        IF (inp_dir AND (IN_UP + IN_DOWN)) = 0 THEN val = 1
    END IF
END

wait_draw: PROCEDURE
    wt_host = 0
    IF my_seat <> NONE THEN
        IF my_seat = rb(ST + O_HOST) THEN wt_host = 1
    END IF
    IF wt_host = 0 THEN wt_cur = L_YOU : typed_n = 0
    GOSUB wait_course
    GOSUB wait_seats
    GOSUB wait_sets
    GOSUB wait_you
    GOSUB wait_text
    row = 11 : val = STIC_BLUE : GOSUB gfx_bar
    IF wt_host THEN
        PRINT AT 220 COLOR CB_WHITE, "FIRE:PLAY  DISC:SET"
    ELSEIF my_seat = NONE THEN
        PRINT AT 220 COLOR CB_WHITE, "WATCHING  CLEAR:OUT"
    ELSE
        PRINT AT 220 COLOR CB_WHITE, "WAITING FOR THE HOST"
    END IF
END

wait_sets: PROCEDURE
    FOR rmi = 0 TO WT_SHOWN - 1
        GOSUB wait_set
    NEXT rmi
    wt_due = 0
END

' the settings in sight move a row: the rows this pass, the new line's
' words the next (each is most of a frame's work)
wait_down: PROCEDURE
    CALL ROWS_DOWN(WT_SETS, WT_SHOWN - 1)
    CALL ROW_FILL(WT_SETS, fgbg(0, STIC_BLUE * wt_host))
    wt_due = 1
END
wait_up: PROCEDURE
    CALL ROWS_UP(WT_SETS + 1, WT_SHOWN - 1)
    CALL ROW_FILL(WT_SETS + WT_SHOWN - 1, fgbg(0, STIC_BLUE * wt_host))
    wt_due = WT_SHOWN
END

wait_enter: PROCEDURE
    GOSUB gfx_begin
    GOSUB view_hide
    row = 0 : val = STIC_BLUE : GOSUB gfx_bar
    PRINT AT 0 COLOR CB_WHITE, "GOLF ROOM"
    GOSUB room_upper
    #adr = STXT : cnt = ROOM_LEN : #loc = 10 : #clr = CB_YELLOW : GOSUB gfx_cstr
    wt_cur = 0 : wt_top = 0 : typed_n = 0 : wt_pend = 0
    wt_asked = 0
    GOSUB wait_draw
END

wait_state: PROCEDURE
    GOSUB wait_draw
END

' wait_esc: val = 1 if CLEAR took back a number being typed (else it
' leaves the room).
wait_esc: PROCEDURE
    val = 0
    IF typed_n THEN
        typed_n = 0
        GOSUB wait_course
        val = 1
    END IF
END

' wait_near: #rmn = the course next to ours in the list (rmk: 0 the one
' before, 1 the one after), or 0: not known yet (a page was asked for).
wait_near: PROCEDURE
    #rmn = 0
    IF course_n = 255 OR course_n = 0 THEN RETURN
    rmi = 0
    WHILE rmi < course_n
        IF rb(COURSES + rmi * COURSE_REC) + rb(COURSES + rmi * COURSE_REC + 1) * 256 = st16(O_COURSE) THEN EXIT WHILE
        rmi = rmi + 1
    WEND
    IF rmi = course_n THEN              ' not on this page: its first
        #rmn = rb(COURSES) + rb(COURSES + 1) * 256
        RETURN
    END IF
    IF rmk THEN
        IF rmi + 1 < course_n THEN
            #rmn = rb(COURSES + (rmi + 1) * COURSE_REC) + rb(COURSES + (rmi + 1) * COURSE_REC + 1) * 256
        ELSEIF PEEK(NV_CFIRST) + course_n < PEEK(NV_CTOTAL) THEN
            #val = PEEK(NV_CFIRST) + COURSE_PAGE : GOSUB net_courses
            wt_pend = 1
        END IF
        RETURN
    END IF
    IF rmi THEN
        #rmn = rb(COURSES + (rmi - 1) * COURSE_REC) + rb(COURSES + (rmi - 1) * COURSE_REC + 1) * 256
    ELSEIF PEEK(NV_CFIRST) THEN
        #val = 0
        IF PEEK(NV_CFIRST) >= COURSE_PAGE THEN #val = PEEK(NV_CFIRST) - COURSE_PAGE
        GOSUB net_courses
        wt_pend = 2
    END IF
END

' wait_pick: the host picks course #rmn (0: none).
wait_pick: PROCEDURE
    IF #rmn = 0 THEN RETURN
    POKE RAWB + 3, #rmn AND 255
    POKE RAWB + 4, #rmn / 256
    na_act = ACT_COURSE : na_n = 2 : GOSUB net_act
    sid = UI_TICK : GOSUB snd_cue
END

wait_frame: PROCEDURE
    IF wt_due THEN rmi = wt_due - 1 : wt_due = 0 : GOSUB wait_set
    wt_was = wt_cur                     ' the cursor as it was; wt_new: 1 the course's line again
    wt_new = 0
    val = 0
    IF wt_cur = L_YOU THEN GOSUB side_push
    IF val <> 0 OR ev_key = 87 THEN     ' W
        GOSUB seat_change
        prev_dir = inp_dir
        RETURN
    END IF
    IF wt_host = 0 THEN                 ' up and down: the other settings
        val = IN_UP : GOSUB rep
        IF val <> 0 AND wt_top > 0 THEN wt_top = wt_top - 1 : GOSUB wait_down
        val = IN_DOWN : GOSUB rep
        IF val <> 0 AND wt_top + WT_SHOWN < N_SETTINGS THEN wt_top = wt_top + 1 : GOSUB wait_up
        prev_dir = inp_dir
        RETURN
    END IF
    val = IN_UP : GOSUB rep
    IF val <> 0 AND wt_cur > 0 THEN wt_cur = wt_cur - 1
    val = IN_DOWN : GOSUB rep
    IF val <> 0 AND wt_cur + 1 < N_LINES THEN wt_cur = wt_cur + 1
    IF wt_asked = 0 THEN                ' the host wants the list of courses
        wt_asked = 1
        #val = 0 : GOSUB net_courses
    END IF
    IF wt_pend <> 0 AND course_n <> 255 THEN        ' the page we stepped onto came
        IF course_n THEN
            rmi = 0
            IF wt_pend = 2 THEN rmi = course_n - 1
            #rmn = rb(COURSES + rmi * COURSE_REC) + rb(COURSES + rmi * COURSE_REC + 1) * 256
            GOSUB wait_pick
        END IF
        wt_pend = 0
    END IF
    IF ev_key >= 48 AND ev_key <= 57 AND typed_n < 4 THEN
        IF typed_n THEN #typed = #typed * 10 + ev_key - 48 ELSE #typed = ev_key - 48
        typed_n = typed_n + 1
        wt_cur = 0                  ' (the number is typed on the course's line)
        wt_new = 1
    ELSEIF ev_key = KEY_BACK AND typed_n > 0 THEN
        #typed = #typed / 10
        typed_n = typed_n - 1
        wt_new = 1
    ELSEIF (ev_btn AND BTN_FIRE) <> 0 OR ev_key = KEY_RETURN THEN
        IF typed_n THEN
            #rmn = #typed : GOSUB wait_pick
            typed_n = 0
            wt_new = 1
        ELSE
            na_act = ACT_START : na_n = 0 : GOSUB net_act
            sid = UI_GO : GOSUB snd_cue
        END IF
    ELSE
        rmk = 255
        val = IN_LEFT : GOSUB pressed
        IF val THEN rmk = 0
        val = IN_RIGHT : GOSUB pressed
        IF val THEN rmk = 1
        IF rmk <> 255 AND wt_cur <> L_YOU THEN
            IF wt_cur = 0 THEN
                GOSUB wait_near
                GOSUB wait_pick
            ELSE
                val = wt_cur - 1 : GOSUB cat_count
                rmi = rb(ST + O_SET + wt_cur - 1)
                IF rmk THEN
                    rmi = rmi + 1
                    IF rmi >= cnt THEN rmi = 0
                ELSEIF rmi THEN
                    rmi = rmi - 1
                ELSE
                    rmi = cnt - 1
                END IF
                POKE RAWB + 3, wt_cur - 1
                POKE RAWB + 4, rmi
                na_act = ACT_SET : na_n = 2 : GOSUB net_act
                sid = UI_TICK : GOSUB snd_cue
            END IF
        END IF
    END IF
    prev_dir = inp_dir
    IF wt_was <> wt_cur THEN
        IF typed_n <> 0 AND wt_cur <> 0 THEN typed_n = 0
        sid = UI_TICK : GOSUB snd_cue
        ' the cursor's bar off the line it left and onto the one it came
        ' to; the settings in sight follow it, a row at a time
        IF wt_was = 0 THEN
            CALL ROW_BG(1, 0)
        ELSEIF wt_was = L_YOU THEN
            CALL ROW_BG(WT_YOU, 0)
        ELSE
            CALL ROW_BG(WT_SETS + wt_was - 1 - wt_top, 0)
        END IF
        IF wt_cur = 0 THEN
            CALL ROW_BG(1, 1)
            IF wt_top THEN              ' (a number typed from down the list: the first again)
                wt_top = 0
                GOSUB wait_sets
            END IF
        ELSEIF wt_cur = L_YOU THEN
            CALL ROW_BG(WT_YOU, 1)
        ELSEIF wt_cur - 1 >= wt_top AND wt_cur - 1 < wt_top + WT_SHOWN THEN
            CALL ROW_BG(WT_SETS + wt_cur - 1 - wt_top, 1)
        ELSEIF wt_cur = wt_top THEN
            wt_top = wt_cur - 1
            GOSUB wait_down
        ELSEIF wt_cur - 1 = wt_top + WT_SHOWN THEN
            wt_top = wt_cur - WT_SHOWN
            GOSUB wait_up
        ELSE                            ' (it was scrolled away while we watched)
            IF wt_cur > WT_SHOWN THEN wt_top = wt_cur - WT_SHOWN ELSE wt_top = 0
            GOSUB wait_sets
        END IF
    END IF
    IF wt_new THEN GOSUB wait_course
END
