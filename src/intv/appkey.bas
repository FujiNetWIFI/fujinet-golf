' ===========================================================================
' appkey.bas -- the lobby's handoff, as src/appkey.c (FujiBarrage's
' appkey.bas). The FujiNet lobby keeps its keys under creator 1, app 1:
'   key 0     the player's name, shared by every FujiNet game
'   key 0x14  FujiNet Golf's server: tcp://host:port/?table=id
' Without them we ask for a name and list the default server's rooms; the
' room picked goes back in key 0x14, so a reset sits down there again.
' ===========================================================================

    CONST AK_NAME   = 0
    CONST AK_SERVER = GOLF_APPKEY

' ak_get: key ak_key into AKBUF (ak_len bytes, 0 ended). The first read can
' come too soon after power-up: it gets a second try.
ak_get: PROCEDURE
    GOSUB nst_quiet
    ak_mode = 0
    GOSUB ak_open
    IF fn_ok = 0 THEN GOSUB ak_open
    ak_len = 0
    POKE AKBUF, 0
    IF fn_ok = 0 THEN RETURN
    GOSUB ak_read
    GOSUB ak_close
END

' ak_put: AKBUF's ak_len bytes into key ak_key.
ak_put: PROCEDURE
    GOSUB nst_quiet
    val = ak_len
    ak_mode = 1
    GOSUB ak_open
    IF fn_ok = 0 THEN RETURN
    ak_len = val
    GOSUB ak_write
    GOSUB ak_close
END

' parse_url: AKBUF's "tcp://host:port/?table=id" (or host:port) into
' SRVHOST, #srv_port and SRVTBL (letters and digits, lower case). v = 0 if
' there is no host.
parse_url: PROCEDURE
    tmp = 0                               ' after "://", if there is one
    kdx = 0
    WHILE rb(AKBUF + kdx) <> 0 AND kdx < 64
        IF rb(AKBUF + kdx) = 58 AND rb(AKBUF + kdx + 1) = 47 AND rb(AKBUF + kdx + 2) = 47 THEN tmp = kdx + 3 : EXIT WHILE
        kdx = kdx + 1
    WEND
    cnt = 0
    WHILE cnt < 60
        chr = rb(AKBUF + tmp)
        IF chr = 0 OR chr = 58 OR chr = 47 OR chr = 63 THEN EXIT WHILE
        POKE SRVHOST + cnt, chr
        cnt = cnt + 1 : tmp = tmp + 1
    WEND
    POKE SRVHOST + cnt, 0
    val = cnt
    #srv_port = 0
    IF rb(AKBUF + tmp) = 58 THEN
        tmp = tmp + 1
        chr = rb(AKBUF + tmp)
        WHILE chr >= 48 AND chr <= 57
            #srv_port = #srv_port * 10 + chr - 48
            tmp = tmp + 1
            chr = rb(AKBUF + tmp)
        WEND
    END IF
    IF #srv_port = 0 THEN #srv_port = GOLF_PORT
    POKE SRVTBL, 0
    ' "table="
    WHILE rb(AKBUF + tmp) <> 0 AND tmp < 64
        FOR kdx = 0 TO 5
            IF rb(AKBUF + tmp + kdx) <> table_eq(kdx) THEN EXIT FOR
        NEXT kdx
        IF kdx = 6 THEN
            tmp = tmp + 6
            cnt = 0
            WHILE cnt < ROOM_LEN
                chr = rb(AKBUF + tmp + cnt)
                IF chr >= 65 AND chr <= 90 THEN chr = chr + 32
                IF (chr < 97 OR chr > 122) AND (chr < 48 OR chr > 57) THEN EXIT WHILE
                POKE SRVTBL + cnt, chr
                cnt = cnt + 1
            WEND
            POKE SRVTBL + cnt, 0
            RETURN
        END IF
        tmp = tmp + 1
    WEND
END

table_eq:
    DATA 116, 97, 98, 108, 101, 61      ' table=

appkey_load: PROCEDURE
    ak_key = AK_NAME
    GOSUB ak_get
    cnt = 0
    kdx = 0
    WHILE cnt < ak_len AND kdx < NAME_LEN
        chr = rb(AKBUF + cnt)
        IF chr >= 97 AND chr <= 122 THEN chr = chr - 32
        IF (chr >= 65 AND chr <= 90) OR (chr >= 48 AND chr <= 57) THEN POKE MYNAME + kdx, chr : kdx = kdx + 1
        cnt = cnt + 1
    WEND
    POKE MYNAME + kdx, 0
    ak_key = AK_SERVER
    GOSUB ak_get
    IF ak_len > 4 THEN
        GOSUB parse_url
        IF val THEN RETURN
    END IF
    ' the default server, and no room
    idx = 0
    DO
        chr = default_srv(idx)
        POKE AKBUF + idx, chr
        idx = idx + 1
    LOOP WHILE chr <> 0
    GOSUB parse_url
    POKE SRVTBL, 0
END

appkey_save_name: PROCEDURE
    ak_len = 0
    WHILE rb(MYNAME + ak_len) <> 0
        POKE AKBUF + ak_len, rb(MYNAME + ak_len)
        ak_len = ak_len + 1
    WEND
    ak_key = AK_NAME
    GOSUB ak_put
END

' ak_add: the 0-ended text at #a onto AKBUF at ak_len (cartridge RAM).
ak_add: PROCEDURE
    WHILE rb(#adr) <> 0
        POKE AKBUF + ak_len, rb(#adr)
        ak_len = ak_len + 1
        #adr = #adr + 1
    WEND
END

appkey_save_room: PROCEDURE
    ak_len = 0
    FOR idx = 0 TO 5
        POKE AKBUF + ak_len, url_tcp(idx) : ak_len = ak_len + 1
    NEXT idx
    #adr = SRVHOST : GOSUB ak_add
    POKE AKBUF + ak_len, 58 : ak_len = ak_len + 1
    ' the port, in decimal (put_num writes onto FN_TX: borrow its end)
    #fn_txlen = 200
    #val = #srv_port : GOSUB put_num
    FOR idx = 200 TO #fn_txlen - 1
        POKE AKBUF + ak_len, rb(FN_TX + idx) : ak_len = ak_len + 1
    NEXT idx
    FOR idx = 0 TO 7
        POKE AKBUF + ak_len, url_table(idx) : ak_len = ak_len + 1
    NEXT idx
    #adr = SRVTBL : GOSUB ak_add
    ak_key = AK_SERVER
    GOSUB ak_put
END

appkey_clear_room: PROCEDURE
    ak_len = 0
    ak_key = AK_SERVER
    GOSUB ak_put
    POKE SRVTBL, 0
END

url_tcp:
    DATA 116, 99, 112, 58, 47, 47       ' tcp://
url_table:
    DATA 47, 63, 116, 97, 98, 108, 101, 61      ' /?table=
