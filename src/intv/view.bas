' ===========================================================================
' view.bas -- the picture the server sends and what moves over it (view.h's).
'
' The picture is the screen's rows 1 to 10: twenty cards by ten, each one
' class or one of forty patterns the server made for this scene (view.asm
' decodes them and loads GRAM). Over it, as MOBs: the ball and its shadow,
' the aim mark, the pin (a flag and a pole), the golfer (two, side by
' side), the gauge's falling mark. The gauge itself is the picture's first
' column of cards. Where each goes, and every card's bits, is as
' server/internal/intv has it: tools/intvsim/refcheck.py holds the screen
' to that package's, word for word.
'
' A MOB's place: the picture's (x, row) is the STIC's (x + 8, row + 16):
' its field begins eight pixels left of the screen and eight above, and
' the header's row is over the picture.
' ===========================================================================

    CONST MOB_ZY1  = $100       ' Y: a row of its picture is one pixel (none: half of one)
    CONST PIC_AT   = 20         ' the picture's first card on the screen

    DIM pic_on                  ' the hole's screen is up (not a screen of words)
    DIM vw_pats                 ' the scene's patterns queued for GRAM so far
    DIM bar_on, bar_top         ' the gauge is up; the picture's row its fill reaches
    DIM bar_due, pin_due        ' its column, the pin's MOBs: shown once their cards are in GRAM
    DIM bar_lv, bar_cur         ' pm_bar's: the fill and the mark, rows above the line
    DIM golf_col                ' the golfer's colour
    DIM pmy, pmz, pms           ' a thing's row; its size, height or pose; the ball's shadow's row
    DIM #pmx                    ' ...and its x
    DIM vwi, vwc, vwt           ' (these routines' own counters)

' view_init: the cards that never change (the ball's sizes, the aim mark;
' the gauge's mark, loaded with the pin's cards).
view_init: PROCEDURE
    FOR vwi = 0 TO 3
        POKE PINC + 4 + vwi, mark_art(vwi)
    NEXT vwi
    val = USR GRAM_PUT(G_BALL, 4, VARPTR fixed_art(0))
    val = USR GRAM_PUT(G_FLAG, 4, PINC)
END

' view_begin: a new scene's first bytes follow.
view_begin: PROCEDURE
    view_whole = 0
    vw_pats = 0
    CALL VIEW_RESET
    IF pic_on THEN
        GOSUB pm_wipe
        CALL PIC_FLAT
    END IF
END

' view_feed: val bytes of it, at NBUF + 5.
view_feed: PROCEDURE
    CALL VIEW_FEED(val)
END

' view_step: every pass: the scene's patterns to GRAM once they are all
' here; the picture shown once its cells are, and its cards are loaded;
' and what waited for cards of its own.
view_step: PROCEDURE
    IF pin_due OR bar_due THEN
        IF USR GRAM_BUSY = 0 THEN
            IF pin_due THEN
                pin_due = 0
                SPRITE M_POLE, PEEK(PIN_X), PEEK(PIN_Y), G_POLE * 8 + MOB_GRAM + STIC_WHITE
                SPRITE M_FLAG, PEEK(PIN_X), PEEK(PIN_F), G_FLAG * 8 + MOB_GRAM + STIC_RED
            END IF
            IF bar_due THEN
                bar_due = 0
                FOR vwi = 0 TO PIC_ROWS - 1
                    #BACKTAB(PIC_AT + vwi * 20) = gauge_cell(vwi)
                NEXT vwi
            END IF
        END IF
    END IF
    IF view_whole THEN RETURN
    vwt = PEEK(VW_ST)
    IF vwt < 3 THEN RETURN
    vwc = PEEK(VW_CNT)
    WHILE vw_pats < vwc                 ' sixteen cards a frame's blank
        vwi = vwc - vw_pats
        IF vwi > 16 THEN vwi = 16
        val = USR GRAM_PUT(G_POOL + vw_pats, vwi, PATS + vw_pats * 4)
        IF val = 0 THEN RETURN          ' (the queue is full: the next pass)
        vw_pats = vw_pats + vwi
    WEND
    IF vwt < 4 THEN RETURN
    IF USR GRAM_BUSY THEN RETURN
    view_whole = 1
    IF pic_on THEN CALL PIC_SHOW(bar_on)
END

' view_show: the hole's screen comes up: the picture as far as it is here.
view_show: PROCEDURE
    pic_on = 1
    IF view_whole THEN CALL PIC_SHOW(bar_on) ELSE CALL PIC_BLACK
END

' view_hide: a screen of words takes its place.
view_hide: PROCEDURE
    pic_on = 0
    bar_on = 0 : bar_due = 0 : pin_due = 0
END

' view_blank: the picture is stale: clear it.
view_blank: PROCEDURE
    view_whole = 0
    view_sv = 0
    vw_pats = 0
    CALL VIEW_RESET
    GOSUB pm_wipe
    IF pic_on THEN CALL PIC_BLACK
END

' ---- what moves ----------------------------------------------------------------

' pm_wipe: nothing over the picture.
pm_wipe: PROCEDURE
    FOR vwi = 0 TO 7
        SPRITE vwi, 0, 0, 0
    NEXT vwi
    pin_due = 0
    IF bar_on THEN GOSUB pm_bar_off
END

' pm_ball: the ball with its foot on (#pmx, pmy): size pmz 1 to 3, 0
' hides it; its shadow on row pms (255: none). A scanline a row of its
' card, its foot in the card's last: the card's top is three rows up.
pm_ball: PROCEDURE
    IF pms < VIEW_H THEN
        SPRITE M_SHADOW, #pmx + 8 + MOB_VIS, pms + 13, G_BALL * 8 + MOB_GRAM + STIC_BLACK
    ELSE
        SPRITE M_SHADOW, 0, 0, 0
    END IF
    IF pmz >= 1 AND pmz <= 3 AND pmy < VIEW_H THEN
        SPRITE M_BALL, #pmx + 8 + MOB_VIS, pmy + 13, (G_BALL + pmz - 1) * 8 + MOB_GRAM + STIC_WHITE
    ELSE
        SPRITE M_BALL, 0, 0, 0
    END IF
END

' pm_aim: the aim mark at #pmx (quarter pixels) standing on row pmy (255
' hides it). White; black over a green, where all behind it is light.
pm_aim: PROCEDURE
    IF pmy = 255 THEN SPRITE M_AIM, 0, 0, 0 : RETURN
    IF pmy < 3 THEN pmy = 3
    vwc = STIC_WHITE
    IF rb(VHDR + SN_KIND) = SK_PUTT THEN vwc = STIC_BLACK
    SPRITE M_AIM, #pmx / 4 + 8 + MOB_VIS, pmy + 12, G_AIM * 8 + MOB_GRAM + vwc
END

' pm_pin: the pin with its foot on (#pmx, pmy), pmz rows tall (0: none):
' a white pole (one MOB: more than sixteen rows of it are drawn two or
' four to a row of its card) and a red flag at its top. Their cards are
' made here and loaded; the MOBs show when they are (view_step).
pm_pin: PROCEDURE
    SPRITE M_FLAG, 0, 0, 0
    SPRITE M_POLE, 0, 0, 0
    pin_due = 0
    IF pmz = 0 OR pmy >= VIEW_H THEN RETURN
    vwt = pmz                           ' its height: no taller than its row allows
    IF vwt > pmy + 1 THEN vwt = pmy + 1
    row = 8 : kdx = 1 : #val = MOB_ZY1  ' its card's rows, the picture's rows each, the size's bits
    IF vwt > 32 THEN
        row = 16 : kdx = 4 : #val = MOB_YRES + $300
    ELSEIF vwt > 16 THEN
        row = 16 : kdx = 2 : #val = MOB_YRES + $200
    ELSEIF vwt > 8 THEN
        row = 16 : kdx = 1 : #val = MOB_YRES + MOB_ZY1
    END IF
    cnt = (vwt + kdx - 1) / kdx         ' the rows of its card that are lit
    IF cnt > row THEN cnt = row
    WHILE cnt * kdx > pmy + 1
        cnt = cnt - 1
    WEND
    jdx = cnt * kdx                     ' the rows it covers
    FOR vwi = 0 TO 7                    ' the pole's two cards: two rows a word
        #wrd = 0
        IF vwi * 2 < cnt THEN #wrd = $80
        IF vwi * 2 + 1 < cnt THEN #wrd = #wrd + $8000
        POKE PINC + 8 + vwi, #wrd
    NEXT vwi
    vwc = jdx / 3                       ' the flag: a third as tall, 2 to 6 rows; 4 wide, 7 on a tall pin
    IF vwc < 2 THEN vwc = 2
    IF vwc > 6 THEN vwc = 6
    #wrd = $F0
    IF jdx > 14 THEN #wrd = $FE
    FOR vwi = 0 TO 3
        #adr = 0
        IF vwi * 2 < vwc THEN #adr = #wrd
        IF vwi * 2 + 1 < vwc THEN #adr = #adr + #wrd * 256
        POKE PINC + vwi, #adr
    NEXT vwi
    val = USR GRAM_PUT(G_FLAG, 4, PINC)
    POKE PIN_X, #pmx + 8 + MOB_VIS
    POKE PIN_Y, pmy + 17 - jdx + #val
    POKE PIN_F, pmy + 17 - jdx + MOB_ZY1
    pin_due = 1
END

' pm_golfer: the golfer in pose pmz (255 takes him away) beside the ball
' on (#pmx, pmy), in golf_col: to its left, his feet on its row.
pm_golfer: PROCEDURE
    IF pmz = 255 THEN
        SPRITE M_GOLFER, 0, 0, 0
        SPRITE M_GOLFER + 1, 0, 0, 0
        RETURN
    END IF
    val = USR GRAM_PUT(G_GOLFER, 4, VARPTR golfer_art(0) + pmz * 16)
    #val = 1                            ' his left edge, as the STIC counts it
    IF #pmx > 9 THEN #val = #pmx - 8
    vwt = 0
    IF pmy > GOLFER_FEET THEN vwt = pmy - GOLFER_FEET
    #wrd = MOB_GRAM + (golf_col AND 7) + (golf_col AND 8) * $200
    SPRITE M_GOLFER, #val + MOB_VIS, vwt + 16 + MOB_YRES + MOB_ZY1, G_GOLFER * 8 + #wrd
    SPRITE M_GOLFER + 1, #val + 8 + MOB_VIS, vwt + 16 + MOB_YRES + MOB_ZY1, (G_GOLFER + 2) * 8 + #wrd
END

' ---- the swing gauge ---------------------------------------------------------------
' The gauge is every client's: GAUGE_FULL rows from the line to 100%,
' GAUGE_MAX to its top, GAUGE_LOW under the line. Here it is the
' picture's first column, a GRAM card a cell, each remade when the fill
' passes through it (GAUGE_CARD); gauge_row and gauge_low say which of
' the picture's rows a height is drawn on.

' pm_bar: the gauge filled bar_lv rows above the line; its falling mark
' at bar_cur rows above the line (a signed byte: under it, negative;
' $80: none).
pm_bar: PROCEDURE
    vwt = bar_lv
    IF vwt > GAUGE_MAX THEN vwt = GAUGE_MAX
    vwt = gauge_row(vwt)                ' the picture's row the fill reaches
    IF bar_on = 0 THEN
        bar_on = 1
        bar_top = vwt
        FOR vwi = 0 TO PIC_ROWS - 1
            CALL GAUGE_CARD(vwi, vwt)
        NEXT vwi
        val = USR GRAM_PUT(G_GAUGE, PIC_ROWS, GAUGEC)
        bar_due = 1
    ELSEIF vwt <> bar_top THEN          ' the cards the fill moved through
        vwi = vwt / 8 : vwc = bar_top / 8
        IF vwi > vwc THEN vwi = bar_top / 8 : vwc = vwt / 8
        bar_top = vwt
        cnt = vwi
        WHILE cnt <= vwc
            CALL GAUGE_CARD(cnt, vwt)
            cnt = cnt + 1
        WEND
        val = USR GRAM_PUT(G_GAUGE + vwi, vwc - vwi + 1, GAUGEC + vwi * 4)
    END IF
    IF bar_cur = $80 THEN
        SPRITE M_MARK, 0, 0, 0
    ELSE
        IF bar_cur < $80 THEN
            vwt = bar_cur
            IF vwt > GAUGE_MAX THEN vwt = GAUGE_MAX
            vwt = gauge_row(vwt)
        ELSE
            vwt = 256 - bar_cur
            IF vwt > GAUGE_LOW THEN vwt = GAUGE_LOW
            vwt = gauge_low(vwt)
        END IF
        SPRITE M_MARK, 8 + MOB_VIS, vwt + 16 + MOB_ZY1, G_MARK * 8 + MOB_GRAM + STIC_WHITE
    END IF
END

' pm_bar_off: the gauge away: the picture's first column back.
pm_bar_off: PROCEDURE
    SPRITE M_MARK, 0, 0, 0
    IF bar_on = 0 THEN RETURN
    bar_on = 0 : bar_due = 0
    IF pic_on = 0 THEN RETURN
    FOR vwi = 0 TO PIC_ROWS - 1
        IF view_whole THEN
            #BACKTAB(PIC_AT + vwi * 20) = PEEK(PICW + vwi * 20)
        ELSE
            #BACKTAB(PIC_AT + vwi * 20) = 0
        END IF
    NEXT vwi
END
