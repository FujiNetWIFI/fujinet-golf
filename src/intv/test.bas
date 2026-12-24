' ===========================================================================
' test.bas -- the offline scenes, in TEST=1 builds only (the Makefile puts
' an empty test_check in a release): tools/intvsim's "test SCENE" leaves
' $5A, $A5 and the scene at TEST_HOOK + 2; the boot reads it (test_req)
' and comes here before it looks for the cartridge. As src/test.c:
'
'   1-5  one of the fixture's scenes (`make fixture-intv`: refview
'        -fixture), fed to the picture's decoder the way the link feeds
'        it, then placed as the game places it: tools/intvsim/refcheck.py
'        holds the screen to the server's
'   +16  then the fixture's drive is played over it
'   +32  it is our shot (the aim mark, the gauge: the rig's disc)
'   64   every sound, a second and a half apart
'   65   the title's tune
'
' test_done: 1 the scene is up, 2 the script has ended. After a scene,
' test_bar and test_cur show the gauge (filled test_bar - 1 rows, its mark
' at test_cur).
' ===========================================================================

    DIM test_done, test_bar, test_cur
    DIM tsn, tsf, tsk, tsi, tsb
    DIM #tso

test_check: PROCEDURE
    IF test_req = 0 THEN RETURN
    tsf = test_req
    offline = 1
    test_cur = $80
    IF tsf = 64 THEN GOSUB test_sounds
    IF tsf = 65 THEN GOSUB test_tune
    tsn = (tsf AND 15) - 1
    IF tsn >= FX_SCENES THEN tsn = 0
    GOSUB gfx_begin
    GOSUB view_show
    view_sv = tsn + 1
    GOSUB view_begin
    #tso = 0
    WHILE #tso < fx_lens(tsn)           ' a frame's worth a pass
        tsk = 120
        IF fx_lens(tsn) - #tso < 120 THEN tsk = fx_lens(tsn) - #tso
        #adr = fx_tab(tsn) : #val = #tso : cnt = tsk : #wrd = NBUF + 5 : GOSUB test_bytes
        val = tsk : GOSUB view_feed
        #tso = #tso + tsk
        GOSUB tick
        GOSUB view_step
    WEND
    ' the state: a hole being played, the scene the one fed, nobody's shot
    FOR #adr = ST TO ST + STATE_LEN - 1
        POKE #adr, 0
    NEXT #adr
    POKE ST + O_PHASE, PH_PLAY
    POKE ST + O_SV, view_sv
    POKE ST + O_SUBJECT, NONE
    POKE ST + O_SEAT, NONE
    st_whole = 1
    WHILE view_whole = 0
        GOSUB tick
        GOSUB view_step
    WEND
    IF tsf AND 32 THEN
        my_seat = 0
        POKE ST + O_SEAT, 0
        POKE ST + O_SUBJECT, 0
        POKE ST + O_SUB, SS_AIM
        POKE ST + O_AIMX, rb(VHDR + SN_AIMX)
        POKE ST + O_AIMX + 1, rb(VHDR + SN_AIMX + 1)
    END IF
    GOSUB play_enter
    IF tsf AND 16 THEN
        #tso = 0
        WHILE #tso < FX_SCRIPT_LEN
            tsk = 120
            IF FX_SCRIPT_LEN - #tso < 120 THEN tsk = FX_SCRIPT_LEN - #tso
            #adr = VARPTR fx_script(0) : #val = #tso : cnt = tsk : #wrd = SCRIPT + #tso : GOSUB test_bytes
            #tso = #tso + tsk
        WEND
        seg_ready = 1
    END IF
    test_done = 1
    tsb = 0
    DO
        GOSUB tick
        GOSUB view_step
        GOSUB play_frame
        IF test_bar THEN                ' the rig's gauge (never over the player's own: +32)
            bar_lv = test_bar - 1 : bar_cur = test_cur : GOSUB pm_bar
            tsb = 1
        ELSEIF tsb THEN
            GOSUB pm_bar_off
            tsb = 0
        END IF
        IF tsf AND 16 THEN
            IF seg_ready = 0 THEN test_done = 2     ' the script has ended
        END IF
    LOOP WHILE 1
END

' test_bytes: cnt bytes from byte #val of the ROM's words at #adr (two
' bytes a word, the first in the low byte) to the words from #wrd.
test_bytes: PROCEDURE
    tsi = 0
    WHILE tsi < cnt
        #num = PEEK(#adr + (#val + tsi) / 2)
        IF (#val + tsi) AND 1 THEN #num = #num / 256
        POKE #wrd + tsi, #num AND 255
        tsi = tsi + 1
    WEND
END

test_pause: PROCEDURE
    FOR idx = 1 TO 90
        WAIT
    NEXT idx
END

test_sounds: PROCEDURE
    PRINT AT 0 COLOR CW_WHITE, "THE SOUNDS"
    GOSUB test_pause
    FOR tmp = SND_HIT TO SND_CUP
        sid = tmp : GOSUB snd_cue
        GOSUB test_pause
    NEXT tmp
    FOR tmp = UI_TICK TO UI_TURN
        sid = tmp : GOSUB snd_cue
        GOSUB test_pause
    NEXT tmp
    PRINT AT 20 COLOR CW_WHITE, "DONE"
    DO
        WAIT
    LOOP WHILE 1
END

test_tune: PROCEDURE
    PRINT AT 0 COLOR CW_WHITE, "THE TUNE"
    #val = T_TITLE1 : #wrd = T_TITLE2 : GOSUB snd_tune
    DO
        WAIT
    LOOP WHILE 1
END
