' ===========================================================================
' main.bas -- FujiNet Golf for the Intellivision and the FujiNet cartridge:
' a round of golf for up to eight, as src/main.c.
'
' The lobby's appkeys say who we are and where to play (appkey.bas); else
' the title, a name and the list of rooms. In a room, the server's state
' says which screen to show: the waiting room, the hole, the scorecard.
'
' There is no C compiler for the CP1610, so this is the client again in
' IntyBASIC 1.5 (src/intv/Makefile builds it) with its hot paths in
' CP1610 assembly, after FujiBarrage's Intellivision client. Memory:
' memory.bas.
' ===========================================================================

    OPTION MAP 2
    OPTION EXPLICIT ON
    ASM CFGVAR "name" = "FujiNet Golf"
    ASM CFGVAR "short_name" = "FujiNet Golf"
    ASM CFGVAR "year" = 2026

    GOTO boot

    INCLUDE "memory.bas"
    INCLUDE "proto.bas"
    INCLUDE "opts.bas"
    ' MAP 2's windows (the Makefile cuts them to what checkcfg.py allows):
    '   5 $4810-$4FFF  the tables, the default server, the tune
    '   0 $5000-$6FFF  the link, input, sound, the appkeys, the main loop
    '   1 $A000-$B7FF  the screens of words
    '   2 $C040-$DFFF  the picture and what moves on it, the hole, the scorecard
    '   4 $7100-$7FFF  the test scenes (TEST=1 only: the ECS's ROM, so never on a console)
    '   3 $F000-$F7FF  the catalog; IntyBASIC's own (its epilogue)
    SEGMENT 5
    INCLUDE "tab.bas"
    INCLUDE "config.bas"
    INCLUDE "music.bas"
    SEGMENT 0
    INCLUDE "fujinet.bas"
    INCLUDE "nstrans.bas"
    INCLUDE "net.bas"
    INCLUDE "isr.bas"
    INCLUDE "input.bas"
    INCLUDE "sound.bas"
    INCLUDE "appkey.bas"
    ASM INCLUDE "netasm.asm"
    ASM INCLUDE "io.asm"
    ASM INCLUDE "sfx.asm"
    ASM INCLUDE "text.asm"
    SEGMENT 3
    INCLUDE "cat.bas"
    ASM INCLUDE "util.asm"
    SEGMENT 1
    INCLUDE "screen.bas"
    SEGMENT 2
    INCLUDE "view.bas"
    ASM INCLUDE "view.asm"
    INCLUDE "play.bas"
    SEGMENT 1
    INCLUDE "menus.bas"
    INCLUDE "room.bas"
    SEGMENT 2
    INCLUDE "card.bas"
    ' the test scenes and their fixture: SEGMENT 4 ($7100-$7FFF, the ECS's
    ' ROM: free in jzIntv's runs with none) in a TEST=1 build, else 2 (stubs)
    INCLUDE "testseg.bas"
    INCLUDE "fixture.bas"
    INCLUDE "test.bas"
    SEGMENT 0

    CONST JOIN_WAIT = 900       ' frames for the first state before giving up
    CONST S_NONE    = 0
    CONST S_WAIT    = 1
    CONST S_PLAY    = 2
    CONST S_CARD    = 3
    DIM shown, want, shown_ph
    DIM #pr_t
    DIM pa_done                 ' PLAY or WATCH, asked of this room

screen_for: PROCEDURE
    chr = rb(ST + O_PHASE)
    IF chr = PH_PLAY THEN
        want = S_PLAY
    ELSEIF chr = PH_CARD OR chr = PH_OVER THEN
        want = S_CARD
    ELSE
        want = S_WAIT
    END IF
END

' room_upper: SRVTBL in capitals at STXT (the GROM has no small letters here).
room_upper: PROCEDURE
    FOR idx = 0 TO ROOM_LEN
        chr = rb(SRVTBL + idx)
        IF chr >= 97 AND chr <= 122 THEN chr = chr - 32
        POKE STXT + idx, chr
        IF chr = 0 THEN EXIT FOR
    NEXT idx
END

' play_room: play in SRVTBL. pr_ret = 1: come back to it (the link
' dropped); 0: we left, or it would not have us.
play_room: PROCEDURE
    GOSUB snd_tune_off
    GOSUB gfx_begin
    GOSUB view_hide
    PRINT AT 86 COLOR CW_YELLOW, "JOINING"
    GOSUB room_upper
    #adr = STXT : cnt = 20 : row = 6 : #clr = CW_WHITE : GOSUB gfx_ccentre
    GOSUB net_open
    IF link = 0 THEN GOSUB msg_host : pr_ret = 0 : RETURN
    GOSUB net_hello
    shown = S_NONE : shown_ph = 255 : #pr_t = 0 : my_seat = NONE
    DO
        GOSUB frame_wait
pt_a:                                   ' (a pass, for intvsim's prof: pt_a-pt_b)
        GOSUB input_take
        dec_budget = DECODE_MOST
        GOSUB net_poll
        GOSUB view_step
pt_n:
        IF net_r = NET_ERROR THEN
            GOSUB snd_stop
            GOSUB net_close
            GOSUB gfx_begin
            PRINT AT 81 COLOR CW_YELLOW, "THE SERVER SAID NO"
            IF net_err = ERR_VERSION THEN
                PRINT AT 120 COLOR CW_WHITE, "UPDATE FUJINET GOLF"
            ELSEIF net_err = ERR_CAPS THEN
                PRINT AT 120 COLOR CW_WHITE, "NOT SERVED HERE"
            ELSE
                PRINT AT 124 COLOR CW_WHITE, "NO SUCH ROOM"
            END IF
            msg_t = 0 : GOSUB message_wait
            pr_ret = 0 : RETURN
        END IF
        IF net_r = NET_LOST THEN
            GOSUB snd_stop
            GOSUB gfx_begin
            PRINT AT 82 COLOR CW_YELLOW, "CONNECTION LOST"
            PRINT AT 124 COLOR CW_WHITE, "TRYING AGAIN"
            msg_t = 120 : GOSUB message_wait
            pr_ret = 1 : RETURN
        END IF
        IF ev_key = KEY_ESC THEN
            val = 0
            IF shown = S_PLAY THEN GOSUB play_esc
            IF shown = S_WAIT THEN GOSUB wait_esc
            IF val = 0 THEN
                GOSUB snd_stop
                GOSUB net_leave
                GOSUB net_close
                pr_ret = 0 : RETURN
            END IF
        END IF
        IF net_heard = 0 THEN
            #pr_t = #pr_t + 1
            IF #pr_t > JOIN_WAIT THEN
                GOSUB net_close
                GOSUB msg_host
                pr_ret = 0 : RETURN
            END IF
        ELSE
            IF net_r = NET_STATE THEN
                my_seat = rb(ST + O_SEAT)
                GOSUB cat_check
            END IF
            IF cat_ok AND st_whole THEN         ' (the words first; and a state that is whole)
                GOSUB screen_for
                IF want <> shown OR (want = S_CARD AND rb(ST + O_PHASE) <> shown_ph) THEN
                    shown = want
                    shown_ph = rb(ST + O_PHASE)
                    IF want = S_WAIT THEN
                        GOSUB wait_enter
                    ELSEIF want = S_PLAY THEN
                        GOSUB play_enter
                    ELSE
                        GOSUB card_enter
                    END IF
                ELSEIF net_r = NET_STATE THEN
                    IF shown = S_WAIT THEN
                        GOSUB wait_state
                    ELSEIF shown = S_PLAY THEN
                        GOSUB play_state
                    ELSE
                        GOSUB card_state
                    END IF
                END IF
            END IF
            IF net_said <> 0 AND shown <> S_NONE THEN
                IF shown = S_WAIT THEN
                    GOSUB wait_text
                ELSEIF shown = S_PLAY THEN
                    GOSUB play_text
                ELSE
                    GOSUB card_text
                END IF
                net_said = 0
            END IF
            IF net_r = NET_SCRIPT THEN
                IF shown = S_PLAY THEN GOSUB play_script ELSE GOSUB net_done
            END IF
            IF shown = S_WAIT THEN
                GOSUB wait_frame
            ELSEIF shown = S_PLAY THEN
                GOSUB play_frame
            ELSEIF shown = S_CARD THEN
                GOSUB card_frame
            END IF
        END IF
pt_b:
    LOOP WHILE 1
END

' ---------------------------------------------------------------------------
boot:
    CALL RAM_CLEAR              ' (the cartridge's RAM: what a reset or CONFIG left)
    ' the rigs' hook: a test scene asked for (test.bas); then off, whatever
    ' the RAM held (a rig turns it on once the first frame has come)
    test_req = 0
    IF rb(TEST_HOOK + 2) = $5A THEN
        IF rb(TEST_HOOK + 3) = $A5 THEN test_req = rb(TEST_HOOK + 4)
    END IF
    FOR idx = 0 TO 15
        POKE TEST_HOOK + idx, 0
    NEXT idx
    WAIT
    ON FRAME GOSUB frame_isr
    MODE 1
    BORDER 0
    CLS
    SOUND 4, 1, $38
    my_seat = NONE
    IF ECS.AVAILABLE THEN kb_on = 1
    wind_dir = 255 : fall_dir = 255
    ready = 1
    GOSUB view_init
    GOSUB test_check
    GOSUB fn_wait_mailbox
    IF fn_ok = 0 THEN
        PRINT AT 82 COLOR CW_YELLOW, "NO FUJINET FOUND"
        PRINT AT 120 COLOR CW_WHITE, "IS THE CARTRIDGE IN?"
        DO
            WAIT
        LOOP WHILE 1
    END IF
    GOSUB appkey_load
    IF rb(MYNAME) = 0 OR rb(SRVTBL) = 0 THEN
        GOSUB title
        IF rb(MYNAME) = 0 THEN
            GOSUB name_entry
            GOSUB appkey_save_name
        END IF
    END IF
main_loop:
    IF rb(SRVTBL) = 0 THEN
        pa_done = 0
        GOSUB room_list
        GOSUB net_close
        IF val = 0 THEN GOSUB title : GOTO main_loop
        GOSUB appkey_save_room
    END IF
    IF pa_done = 0 THEN           ' (once: a link that dropped comes back as it was)
        GOSUB ask_play
        IF val = 0 THEN GOSUB appkey_clear_room : GOTO main_loop
        pa_done = 1
    END IF
    GOSUB play_room
    IF pr_ret = 0 THEN GOSUB appkey_clear_room
    GOTO main_loop
