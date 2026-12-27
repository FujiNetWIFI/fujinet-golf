' ===========================================================================
' card.bas -- the scorecard, as src/room.c's, for twenty letters a row: six
' holes a page (two letters a hole, white and yellow in turn), the eight
' seats (five letters of a name, on its seat's colour), each one's score
' against par at the row's end; the leader's is on yellow. The disc's left
' and right turn the pages; FIRE goes on to the next hole (or, asked for
' in the middle of one, back to it). Up and down (or W) change between
' playing and watching. The line that says which, the commentary and who
' is watching go on the rows of seats nobody has; in a full room the line
' of ours takes turns with the help at the foot.
' ===========================================================================

    CONST CARD_PER  = 6                 ' holes a page
    DIM cd_page, sent_done, cd_best, cd_full, cd_from, cd_to
    DIM cd_you, cd_talk, cd_watch       ' their rows (255: none)
    DIM cd_free, cd_flip, cd_seat

' card_two: #num in the two cards at #loc, in #clr (a blank before one digit).
card_two: PROCEDURE
    IF #num > 9 THEN
        #BACKTAB(#loc) = (16 + #num / 10) * 8 + #clr
    ELSE
        #BACKTAB(#loc) = #clr
    END IF
    #BACKTAB(#loc + 1) = (16 + #num % 10) * 8 + #clr
END

card_draw: PROCEDURE
    IF my_seat <> cd_seat THEN cd_seat = my_seat : sent_done = 0
    rmv = rb(ST + O_ROUND_OF)           ' the round's holes; this page's
    cd_from = cd_page * CARD_PER
    cd_to = cd_from + CARD_PER
    IF cd_to > rmv THEN cd_to = rmv
    ' the course, and how far the round is
    row = 0 : val = STIC_BLUE : GOSUB gfx_bar
    #adr = ST + O_CNAME : cnt = 13 : #loc = 0 : #clr = CB_WHITE : GOSUB gfx_cstr
    IF rb(ST + O_PHASE) = PH_OVER THEN
        PRINT AT 15 COLOR CB_YELLOW, "FINAL"
    ELSE
        #num = rb(ST + O_ROUND_AT)
        IF rb(ST + O_PHASE) = PH_CARD THEN #num = #num + 1
        #loc = 14 : #clr = CB_YELLOW : GOSUB gfx_num
        #BACKTAB(14 + cnt) = 15 * 8 + CB_YELLOW
        #loc = 15 + cnt : #num = rmv : GOSUB gfx_num
    END IF
    row = 1 : GOSUB gfx_clear_row
    row = 2 : GOSUB gfx_clear_row
    PRINT AT 20 COLOR CW_TAN, "HOLE"
    PRINT AT 40 COLOR CW_TAN, "PAR"
    rmk = cd_from
    WHILE rmk < cd_to
        #clr = CW_WHITE
        IF (rmk - cd_from) AND 1 THEN #clr = CW_YELLOW
        #loc = 25 + (rmk - cd_from) * 2 : #num = rmk + 1 : GOSUB card_two
        #loc = 45 + (rmk - cd_from) * 2 : #num = rb(ST + O_CARD_PAR + rmk) : GOSUB card_two
        rmk = rmk + 1
    WEND
    ' the lowest score among those who have played every hole so far
    cd_full = 0
    FOR rmi = 0 TO SEATS - 1
        IF seatb(rmi, S_FLAGS) AND SF_USED THEN
            IF seatb(rmi, S_THRU) >= cd_full THEN cd_full = seatb(rmi, S_THRU)
        END IF
    NEXT rmi
    cd_best = 127                       ' (a score against par is a signed byte: + 128 orders them)
    FOR rmi = 0 TO SEATS - 1
        IF seatb(rmi, S_FLAGS) AND SF_USED THEN
            IF seatb(rmi, S_THRU) = cd_full THEN
                IF ((seatb(rmi, S_TO_PAR) + 128) AND 255) < ((cd_best + 128) AND 255) THEN cd_best = seatb(rmi, S_TO_PAR)
            END IF
        END IF
    NEXT rmi
    FOR rmi = 0 TO SEATS - 1
        rmr = 3 + rmi
        row = rmr : GOSUB gfx_clear_row
        IF seatb(rmi, S_FLAGS) AND SF_USED THEN
            #clr = seat_clr(rmi)
            #adr = ST + O_SEATS + rmi * SEAT_REC + S_NAME : cnt = 5 : #loc = rmr * 20 : GOSUB gfx_cstrn
            rmk = cd_from
            WHILE rmk < cd_to
                #clr = CW_WHITE
                IF (rmk - cd_from) AND 1 THEN #clr = CW_YELLOW
                #loc = rmr * 20 + 5 + (rmk - cd_from) * 2
                #num = rb(ST + O_CARD + rmi * MAX_HOLES + rmk)
                IF #num THEN
                    GOSUB card_two
                ELSE
                    #BACKTAB(#loc) = #clr
                    #BACKTAB(#loc + 1) = 14 * 8 + #clr
                END IF
                rmk = rmk + 1
            WEND
            ' against par, at the row's end: E, +n, -n
            rmk = seatb(rmi, S_TO_PAR)
            #clr = CW_WHITE
            IF cd_full <> 0 AND seatb(rmi, S_THRU) = cd_full AND rmk = cd_best THEN #clr = fgbg(STIC_BLACK, STIC_YELLOW)
            #BACKTAB(rmr * 20 + 17) = #clr
            #BACKTAB(rmr * 20 + 18) = #clr
            IF rmk = 0 THEN
                #BACKTAB(rmr * 20 + 19) = 37 * 8 + #clr
            ELSE
                rms = 11                ' +
                IF rmk > 127 THEN rms = 13 : rmk = 256 - rmk
                IF rmk > 9 THEN
                    #BACKTAB(rmr * 20 + 17) = rms * 8 + #clr
                    #BACKTAB(rmr * 20 + 18) = (16 + rmk / 10) * 8 + #clr
                ELSE
                    #BACKTAB(rmr * 20 + 18) = rms * 8 + #clr
                END IF
                #BACKTAB(rmr * 20 + 19) = (16 + rmk % 10) * 8 + #clr
            END IF
        END IF
    NEXT rmi
    ' the rows nobody has: from the foot up, who is watching (if there are
    ' three), do we play, the commentary
    cd_you = 255 : cd_talk = 255 : cd_watch = 255
    cd_free = 0
    FOR rmi = 0 TO SEATS - 1
        IF (seatb(rmi, S_FLAGS) AND SF_USED) = 0 THEN cd_free = cd_free + 1
    NEXT rmi
    IF cd_free > 3 THEN cd_free = 3
    rmk = 0
    rmi = SEATS
    WHILE rmi > 0 AND rmk < cd_free
        rmi = rmi - 1
        IF (seatb(rmi, S_FLAGS) AND SF_USED) = 0 THEN
            tmp = 3 + rmi
            IF cd_free = 3 AND rmk = 0 THEN
                cd_watch = tmp
            ELSEIF cd_you = 255 THEN
                cd_you = tmp
            ELSE
                cd_talk = tmp
            END IF
            rmk = rmk + 1
        END IF
    WEND
    IF cd_you <> 255 THEN
        row = cd_you : #clr = CW_WHITE : GOSUB card_you
    END IF
    GOSUB card_text
END

' card_you: do we play, and how to change it, on row `row` in #clr.
card_you: PROCEDURE
    #loc = row * 20
    IF my_seat = NONE THEN
        PRINT AT #loc COLOR #clr, "YOU: WATCHING ^ PLAY"
    ELSE
        PRINT AT #loc COLOR #clr, "YOU: PLAYING ^ WATCH"
    END IF
END

' card_text: the server's words on their rows, and the help.
card_text: PROCEDURE
    IF cd_talk <> 255 THEN
        #adr = TALKB : cnt = 20 : #loc = cd_talk * 20 : #clr = CW_YELLOW : GOSUB gfx_cstrn
    END IF
    IF cd_watch <> 255 THEN
        #adr = WATCHB : cnt = 20 : #loc = cd_watch * 20 : #clr = CW_TAN : GOSUB gfx_cstrn
    END IF
    GOSUB card_help
END

' card_help: row 11. With no row of its own, ours takes turns with it (and
' "THE ROOM IS FULL" with ours, when sitting down was refused).
card_help: PROCEDURE
    row = 11 : val = STIC_BLUE : GOSUB gfx_bar
    IF cd_you = 255 AND cd_flip <> 0 THEN
        IF rb(WATCHB) = 84 THEN         ' (T: not "WATCHING: ...")
            #adr = WATCHB : cnt = 20 : #loc = 220 : #clr = CB_WHITE : GOSUB gfx_cstr
        ELSE
            #clr = CB_WHITE : GOSUB card_you
        END IF
        RETURN
    END IF
    IF rb(ST + O_PHASE) = PH_PLAY THEN
        IF rb(ST + O_ROUND_OF) > CARD_PER THEN
            PRINT AT 220 COLOR CB_WHITE, "DISC:HOLES FIRE:BACK"
        ELSE
            PRINT AT 220 COLOR CB_WHITE, "FIRE: BACK TO IT"
        END IF
    ELSEIF my_seat = NONE OR sent_done <> 0 THEN
        PRINT AT 220 COLOR CB_WHITE, "WAITING FOR OTHERS"
    ELSEIF rb(ST + O_ROUND_OF) > CARD_PER THEN
        PRINT AT 220 COLOR CB_WHITE, "FIRE:ON  DISC:HOLES"
    ELSE
        PRINT AT 220 COLOR CB_WHITE, "FIRE: GO ON"
    END IF
END

card_enter: PROCEDURE
    GOSUB gfx_begin
    GOSUB view_hide
    cd_page = rb(ST + O_ROUND_AT) / CARD_PER
    IF cd_page * CARD_PER >= rb(ST + O_ROUND_OF) THEN cd_page = 0
    sent_done = 0 : cd_seat = my_seat
    cd_flip = 0
    GOSUB card_draw
    IF rb(ST + O_PHASE) = PH_OVER THEN sid = UI_TURN : GOSUB snd_cue
END

card_state: PROCEDURE
    GOSUB card_draw
END

card_frame: PROCEDURE
    rmv = rb(ST + O_PHASE)
    IF play_auto = 2 AND rmv <> PH_PLAY AND sent_done = 0 THEN ev_btn = BTN_FIRE
    IF cd_you = 255 THEN                ' about two seconds each
        tmp = 0
        IF #frame_count AND 128 THEN tmp = 1
        IF tmp <> cd_flip THEN cd_flip = tmp : GOSUB card_help
    END IF
    val = 0
    IF ev_dir = IN_UP OR ev_dir = IN_DOWN THEN
        IF (inp_dir AND (IN_LEFT + IN_RIGHT)) = 0 THEN val = 1
    END IF
    IF val <> 0 OR ev_key = 87 THEN GOSUB seat_change
    val = IN_RIGHT : GOSUB pressed
    IF val THEN
        IF (cd_page + 1) * CARD_PER < rb(ST + O_ROUND_OF) THEN
            cd_page = cd_page + 1
            GOSUB card_draw
        ELSEIF cd_page THEN             ' past the last: the first again
            cd_page = 0
            GOSUB card_draw
        END IF
    ELSE
        val = IN_LEFT : GOSUB pressed
        IF val <> 0 AND cd_page > 0 THEN
            cd_page = cd_page - 1
            GOSUB card_draw
        END IF
    END IF
    IF rmv <> PH_PLAY AND my_seat <> NONE AND sent_done = 0 THEN
        IF (ev_btn AND BTN_FIRE) <> 0 OR ev_key = KEY_RETURN THEN
            na_act = ACT_DONE : na_n = 0 : GOSUB net_act
            sent_done = 1
            sid = UI_SELECT : GOSUB snd_cue
            GOSUB card_draw
        END IF
    END IF
    prev_dir = inp_dir
END
