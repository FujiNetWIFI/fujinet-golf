' ===========================================================================
' screen.bas -- the text screens' helpers (scr.h's), FujiBarrage's
' (src/intv/screen.bas): 20x12 cards in foreground/background mode, the
' GROM's capitals (a card is (ASCII - 32) * 8 plus its colours: foreground
' 0-7, any background), a row's background its own (a bar); and the waits
' every screen uses.
' ===========================================================================

    CONST MOB_VIS  = $200       ' X: shown
    CONST MOB_ZX   = $400       ' X: twice as wide
    CONST MOB_ZY2  = $100       ' Y: a row two scanlines (a field pixel)
    CONST MOB_YRES = $80        ' Y: 16 rows (two cards)
    CONST MOB_FLIP = $400       ' Y: mirrored left to right
    CONST MOB_BEHIND = $2000    ' A: behind the cards' foreground
    CONST MOB_GRAM = $800       ' A: a GRAM card

    ' text colours on black (a GROM letter's card is (ASCII - 32) * 8 plus these)
    CONST CW_WHITE  = fgbg(STIC_WHITE, STIC_BLACK)
    CONST CW_YELLOW = fgbg(STIC_YELLOW, STIC_BLACK)
    CONST CW_TAN    = fgbg(STIC_TAN, STIC_BLACK)
    CONST CW_RED    = fgbg(STIC_RED, STIC_BLACK)
    CONST CW_GREEN  = fgbg(STIC_GREEN, STIC_BLACK)
    ' on the blue bars
    CONST CB_WHITE  = fgbg(STIC_WHITE, STIC_BLUE)
    CONST CB_YELLOW = fgbg(STIC_YELLOW, STIC_BLUE)
    CONST CB_TAN    = fgbg(STIC_TAN, STIC_BLUE)

    DIM #loc, #clr                 ' where text goes, and its colour word
    DIM #num                     ' gfx_num's number

' gfx_begin: a new screen: black, no MOBs.
gfx_begin: PROCEDURE
    GOSUB mob_hide_all
    CLS
END

' gfx_bar: row `row` all background colour val.
gfx_bar: PROCEDURE
    CALL ROW_FILL(row, fgbg(0, val))
END

' gfx_clear_row: row `row` black.
gfx_clear_row: PROCEDURE
    CALL ROW_FILL(row, 0)
END

' gfx_cstr: the 0-ended text at #adr (cartridge RAM), cnt characters at
' most, at #loc in colour #clr, in capitals (the GROM's are all it has in
' this mode). kdx: how many were written.
gfx_cstr: PROCEDURE
    kdx = USR TXT_PUT(#adr, $200 + #loc, cnt, #clr)
END

' gfx_cstrn: the same, but exactly cnt characters (the rest blank).
gfx_cstrn: PROCEDURE
    CALL TXT_PUTN(#adr, $200 + #loc, cnt, #clr)
END

' gfx_clen: n = the length of the 0-ended text at #a (n at most).
gfx_clen: PROCEDURE
    kdx = 0
    WHILE kdx < cnt
        IF rb(#adr + kdx) = 0 THEN EXIT WHILE
        kdx = kdx + 1
    WEND
    cnt = kdx
END

' gfx_ccentre: the text at #a (n at most) centred on row r, colour #cw.
gfx_ccentre: PROCEDURE
    GOSUB gfx_clen
    #loc = row * 20 + (20 - cnt) / 2
    GOSUB gfx_cstr
END

' gfx_num: #nv in decimal at #p (left to right), colour #cw; n = its digits.
gfx_num: PROCEDURE
    cnt = 0
    kdx = 0                               ' a digit put yet
    FOR jdx = 0 TO 4
        #wrd = pow10(jdx)
        chr = 0
        WHILE #num >= #wrd
            #num = #num - #wrd : chr = chr + 1
        WEND
        IF chr OR kdx OR jdx = 4 THEN
            #BACKTAB(#loc + cnt) = (16 + chr) * 8 + #clr
            cnt = cnt + 1
            kdx = 1
        END IF
    NEXT jdx
END

' gfx_numr: #nv right-aligned to end at #p (the last digit there).
gfx_numr: PROCEDURE
    #adr = #num
    jdx = 1
    WHILE #adr >= 10
        #adr = #adr / 10 : jdx = jdx + 1
    WEND
    #loc = #loc - jdx + 1
    GOSUB gfx_num
END

' ---- the waits -------------------------------------------------------------------

' tick: a frame of a screen: wait, the presses, 0 mutes.
tick: PROCEDURE
    GOSUB frame_wait
    GOSUB input_take
END

' pressed: val = 1 if the disc was pushed the way val (IN_*) since the
' last pass (not held).
pressed: PROCEDURE
    IF ev_dir AND val THEN val = 1 ELSE val = 0
END

' rep: v = 1 if disc bit v went this frame, or has been held long enough
' to repeat (rep_n frames held so far: the caller zeroes it when let go).
    DIM rep_n
rep: PROCEDURE
    IF ev_dir AND val THEN rep_n = 0 : val = 1 : RETURN
    IF (inp_dir AND val) = 0 THEN val = 0 : RETURN
    rep_n = rep_n + 1
    IF rep_n >= 18 AND (rep_n AND 3) = 0 THEN val = 1 ELSE val = 0
END

' message_wait: the screen as the caller drew it, for msg_t frames, or
' (msg_t 0) until fire or ENTER, with PRESS FIRE on row 10.
    DIM msg_t
message_wait: PROCEDURE
    IF msg_t = 0 THEN PRINT AT 205 COLOR CW_WHITE, "PRESS FIRE"
    DO
        GOSUB tick
        IF msg_t THEN
            msg_t = msg_t - 1
            IF msg_t = 0 THEN EXIT DO
        ELSE
            IF ev_btn OR ev_key = KEY_RETURN THEN EXIT DO
        END IF
    LOOP WHILE 1
END

' msg_host: "NO ANSWER FROM" and the host, until fire.
msg_host: PROCEDURE
    GOSUB gfx_begin
    PRINT AT 83 COLOR CW_YELLOW, "NO ANSWER FROM"
    #adr = SRVHOST : cnt = 20 : row = 6 : #clr = CW_WHITE : GOSUB gfx_ccentre
    msg_t = 0 : GOSUB message_wait
END

' ---- the MOBs ------------------------------------------------------------------------

mob_hide_all: PROCEDURE
    FOR idx = 0 TO 7
        SPRITE idx, 0, 0, 0
    NEXT idx
END

