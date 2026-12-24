' ===========================================================================
' cat.bas -- the CATALOG: the words and numbers the server has for every
' client (the clubs, the lies, the bots' tiers, the settings, the
' messages), as src/cat.c. Its layout is server/internal/game/catalog.go's:
' a name is its length, then its letters. It sits in CATALOG two bytes a
' word (CATB reads a byte); CATIDX holds where its five lists start.
'
' The routines take an index in val and leave a name at STXT, 0 ended, its
' length in cnt (0: there is none).
' ===========================================================================

    CONST CI_CLUBS = CATIDX
    CONST CI_LIES  = CATIDX + 1
    CONST CI_TIERS = CATIDX + 2
    CONST CI_SETS  = CATIDX + 3
    CONST CI_MSGS  = CATIDX + 4
    CONST CI_SET0  = CATIDX + 5         ' (each setting's label: N_SETTINGS of them)

' cat_names: #adr past cnt names.
cat_names: PROCEDURE
    #adr = USR CAT_SKIP(#adr, cnt)
END

' cat_name: the name at #adr to STXT; cnt its length (20 at most).
cat_name: PROCEDURE
    cnt = USR CAT_NAME(#adr)
END

' cat_check: once the catalog is whole (its length and sums are the
' state's), find its lists. cat_ok = 1 when it can be used.
cat_check: PROCEDURE
    IF cat_ok THEN RETURN
    IF #cat_len = 0 THEN RETURN
    IF #cat_len <> st16(O_CAT_LEN) THEN RETURN
    #val = USR CATSUM(#cat_len)
    IF (#val AND 255) <> rb(ST + O_CAT_SUM) THEN RETURN
    IF (#val / 256) <> rb(ST + O_CAT_SUM + 1) THEN RETURN
    POKE CI_CLUBS, 1
    #adr = 2
    tmp = USR CATB(1)
    WHILE tmp
        chr = USR CATB(#adr + 2)
        #adr = #adr + 3 + chr
        tmp = tmp - 1
    WEND
    POKE CI_LIES, #adr
    cnt = USR CATB(#adr) : #adr = #adr + 1 : GOSUB cat_names
    POKE CI_TIERS, #adr
    cnt = USR CATB(#adr) : #adr = #adr + 1 : GOSUB cat_names
    POKE CI_SETS, #adr
    tmp = USR CATB(#adr) : #adr = #adr + 1
    jdx = 0
    WHILE tmp
        IF jdx < N_SETTINGS THEN POKE CI_SET0 + jdx, #adr
        jdx = jdx + 1
        chr = USR CATB(#adr)
        #adr = #adr + 1 + chr
        cnt = USR CATB(#adr) : #adr = #adr + 1 : GOSUB cat_names
        tmp = tmp - 1
    WEND
    POKE CI_MSGS, #adr
    cat_ok = 1
END

' cat_nth: name val of the list whose start is at #adr (a count, then the
' names) to STXT.
cat_nth: PROCEDURE
    POKE STXT, 0
    cnt = 0
    IF cat_ok = 0 THEN RETURN
    chr = USR CATB(#adr)
    IF val >= chr THEN RETURN
    #adr = #adr + 1
    cnt = val : GOSUB cat_names
    GOSUB cat_name
END

cat_lie: PROCEDURE
    #adr = PEEK(CI_LIES) : GOSUB cat_nth
END

cat_tier: PROCEDURE
    #adr = PEEK(CI_TIERS) : GOSUB cat_nth
END

cat_msg: PROCEDURE
    #adr = PEEK(CI_MSGS) : GOSUB cat_nth
END

' cat_clubs: cnt = how many clubs (the putter is the last).
cat_clubs: PROCEDURE
    cnt = 0
    IF cat_ok THEN cnt = USR CATB(PEEK(CI_CLUBS))
END

' cat_club_at: #adr = club val's record (its carry, 2 bytes; its name).
' tmp = 0 if there is no such club.
cat_club_at: PROCEDURE
    tmp = 0
    IF cat_ok = 0 THEN RETURN
    #adr = PEEK(CI_CLUBS)
    chr = USR CATB(#adr)
    IF val >= chr THEN RETURN
    #adr = #adr + 1
    tmp = val
    WHILE tmp
        chr = USR CATB(#adr + 2)
        #adr = #adr + 3 + chr
        tmp = tmp - 1
    WEND
    tmp = 1
END

' cat_carry: #val = club val's carry, yards at full power.
cat_carry: PROCEDURE
    #val = 0
    GOSUB cat_club_at
    IF tmp = 0 THEN RETURN
    chr = USR CATB(#adr)
    #val = USR CATB(#adr + 1)
    #val = #val * 256 + chr
END

' cat_club: club val's name to STXT.
cat_club: PROCEDURE
    POKE STXT, 0
    cnt = 0
    GOSUB cat_club_at
    IF tmp = 0 THEN RETURN
    #adr = #adr + 2
    GOSUB cat_name
END

' cat_set_at: #adr = setting val's label. tmp = 0 if there is none.
cat_set_at: PROCEDURE
    tmp = 0
    IF cat_ok = 0 THEN RETURN
    IF val >= N_SETTINGS THEN RETURN
    #adr = PEEK(CI_SET0 + val)
    tmp = 1
END

' cat_label: setting val's label to STXT.
cat_label: PROCEDURE
    POKE STXT, 0
    cnt = 0
    GOSUB cat_set_at
    IF tmp THEN GOSUB cat_name
END

' cat_count: cnt = how many choices setting val has.
cat_count: PROCEDURE
    cnt = 0
    GOSUB cat_set_at
    IF tmp = 0 THEN RETURN
    chr = USR CATB(#adr)
    #adr = #adr + 1 + chr
    cnt = USR CATB(#adr)
END

' cat_value: choice kdx of setting val to STXT.
cat_value: PROCEDURE
    POKE STXT, 0
    cnt = 0
    GOSUB cat_set_at
    IF tmp = 0 THEN RETURN
    chr = USR CATB(#adr)
    #adr = #adr + 1 + chr
    val = kdx
    GOSUB cat_nth
END
