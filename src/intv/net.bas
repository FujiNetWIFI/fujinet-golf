' ===========================================================================
' net.bas -- the stream protocol (docs/PROTOCOL.md) over the link
' (nstrans.bas), as src/net.c, after FujiBarrage's net.bas.
'
' The server keeps four documents for us, at our picture's shape: the
' CATALOG (once; CATPUT packs it), the STATE (patches, then a commit), the
' SCENE (the picture, decoded as it comes: view.bas) and each shot's SCRIPT
' (segments into SCRIPT, one at a time, each after our D for the last). We
' drain the link every pass and say what we took (SC_CREDIT), so it never
' sends more than we hold.
'
' The patches go straight into ST (PATCH, netasm.asm: src/net.c stages
' them, but copying 363 words costs an Intellivision most of a frame).
' st_whole says whether ST is as last committed: the screens act on it
' only then.
' ===========================================================================

    CONST PING_EVERY = 300      ' passes between keepalives (each is answered)
    CONST DEAD_AFTER = 900      ' passes without a frame: the link is gone
    CONST ASK_AGAIN  = 60       ' HELLO, or our D, unanswered: again
    CONST RESYNC_GAP = 30       ' passes between RESYNCs
    CONST QUIET_SAY  = 60       ' passes of silence before a quiet credit
    CONST DECODE_MOST = 160     ' bytes decoded a pass
    CONST NET_NONE   = 0
    CONST NET_STATE  = 1
    CONST NET_ERROR  = 2
    CONST NET_LOST   = 3
    CONST NET_SCRIPT = 4
    CONST MAX_ROOMS  = 8

    DIM link, joined, seq, credited, resync_hold, resync_owed
    DIM d_owed, d_sid, d_seg, q_d
    DIM room_n, room_have
    DIM net_err, net_heard, net_r, net_acked, net_resyncs
    DIM st_whole
    DIM seg_ready, seg_sid, seg_no, seg_flags, dec_budget
    DIM view_sv, view_whole     ' the scene held or coming, and whether all of it is here
    DIM course_n                ' records in the page held (255: asked, not here yet)
    DIM #quiet, q_ask
    DIM #cat_len, #seg_len, #scene_off
    DIM ns_n, ns_t              ' a frame's payload length and type (net_send)

' net_send: frame ns_t with the ns_n bytes at RAWB + 1 into TXQ.
net_send: PROCEDURE
    ns_n = USR SEND(ns_t, ns_n)
END

send_credit: PROCEDURE
    credited = taken
    POKE RAWB + 1, credited
    ns_t = SC_CREDIT : ns_n = 1 : GOSUB net_send
END

' net_resync: something was lost: the state, the scene and the script
' again, whole. We say what we took and how much of the catalog we hold.
net_resync: PROCEDURE
    resync_owed = 1
    IF resync_hold THEN RETURN
    POKE RAWB + 1, taken
    POKE RAWB + 2, #cat_len AND 255
    POKE RAWB + 3, #cat_len / 256
    credited = taken
    ns_t = SC_RESYNC : ns_n = 3 : GOSUB net_send
    net_resyncs = net_resyncs + 1
    #seg_len = 0
    resync_hold = RESYNC_GAP
    resync_owed = 0
END

' net_open: link = 1 if the server answered.
net_open: PROCEDURE
    IF link THEN RETURN
    joined = 0
    credited = 0
    #quiet = 0 : q_ask = 0
    GOSUB nst_open
    link = 1 - nst_dead
END

' HELLO: version, flags, room, name, then our picture's shape
' (docs/PROTOCOL.md): twenty cards by ten, VIEW_CARDS patterns, and the
' classes a pattern's set bits may be (VIEW_FG: those of primary colours).
hello_frame: PROCEDURE
    FOR idx = 1 TO HELLO_LEN_TXT
        POKE RAWB + idx, 0
    NEXT idx
    POKE RAWB + 1, PROTO_VERSION
    IF watching THEN POKE RAWB + 1 + H_FLAGS, HELLO_WATCH
    POKE RAWB + 1 + H_TEXT, TEXT_W
    idx = 0
    WHILE idx < ROOM_LEN
        chr = rb(SRVTBL + idx)
        IF chr = 0 THEN EXIT WHILE
        POKE RAWB + 1 + H_ROOM + idx, chr
        idx = idx + 1
    WEND
    idx = 0
    WHILE idx < NAME_LEN
        chr = rb(MYNAME + idx)
        IF chr = 0 THEN EXIT WHILE
        POKE RAWB + 1 + H_NAME + idx, chr
        idx = idx + 1
    WEND
    POKE RAWB + 1 + H_W, VIEW_W
    POKE RAWB + 1 + H_H, VIEW_H
    POKE RAWB + 1 + H_PAR, VIEW_PAR
    IF NTSC THEN POKE RAWB + 1 + H_HZ, 60 ELSE POKE RAWB + 1 + H_HZ, 50
    POKE RAWB + 1 + H_FAMILY, FAM_CARD
    POKE RAWB + 1 + H_P1, 8
    POKE RAWB + 1 + H_P2, 8
    POKE RAWB + 1 + H_P3, VIEW_CARDS
    POKE RAWB + 1 + H_FG, VIEW_FG AND 255
    POKE RAWB + 2 + H_FG, VIEW_FG / 256
    POKE RAWB + 1 + H_BUF, SCRIPT_BUF AND 255
    POKE RAWB + 2 + H_BUF, SCRIPT_BUF / 256
    POKE RAWB + 1 + H_CAPS, CAP_EXACT + CAP_PLAIN
    POKE RAWB + 1 + H_PLAT, PLAT_INTV
    ns_t = SC_HELLO : ns_n = HELLO_LEN_TXT : GOSUB net_send
END

net_hello: PROCEDURE
    joined = 1
    net_heard = 0
    net_err = 0
    #quiet = 0 : q_ask = 0
    resync_owed = 0
    #cat_len = 0
    cat_ok = 0
    #seg_len = 0 : seg_ready = 0 : seg_sid = 0
    view_sv = 0 : view_whole = 0
    st_whole = 0
    POKE TALKB, 0 : POKE WATCHB, 0 : net_said = 0
    FOR #adr = ST TO ST + STATE_LEN - 1
        POKE #adr, 0
    NEXT #adr
    GOSUB hello_frame
END

net_drop: PROCEDURE
    GOSUB nst_close
    link = 0 : joined = 0
END

' send_d: segment d_seg of shot d_sid is played, and what we took.
send_d: PROCEDURE
    POKE RAWB + 1, d_sid
    POKE RAWB + 2, d_seg
    POKE RAWB + 3, taken
    credited = taken
    ns_t = SC_DONE : ns_n = 3 : GOSUB net_send
    d_owed = 1 : q_d = 0
END

' net_done: the segment in SCRIPT is played.
net_done: PROCEDURE
    seg_ready = 0
    IF offline THEN RETURN              ' (a test scene: nobody to tell)
    d_sid = seg_sid : d_seg = seg_no
    GOSUB send_d
END

' net_poll: a pass of the link. net_r = NET_NONE, NET_STATE (a commit came:
' ST is whole), NET_SCRIPT (a segment is whole in SCRIPT), NET_ERROR
' (net_err) or NET_LOST. Decodes dec_budget bytes at most.
net_poll: PROCEDURE
    net_r = NET_NONE
    IF link = 0 THEN net_r = NET_LOST : RETURN
    GOSUB nst_step
    IF nst_dead THEN GOSUB net_drop : net_r = NET_LOST : RETURN
    IF resync_hold THEN
        resync_hold = resync_hold - 1
    ELSEIF resync_owed THEN
        GOSUB net_resync
    END IF
    dec_left = dec_budget
    WHILE 1
        cnt = USR DECODE
        IF cnt = 0 THEN EXIT WHILE
        #quiet = 0 : q_ask = 0
        d_owed = 0
        IF cnt = 255 THEN
            GOSUB net_resync
        ELSE
            GOSUB net_frame
            IF net_r = NET_ERROR OR net_r = NET_SCRIPT THEN EXIT WHILE
        END IF
    WEND
    IF net_r = NET_ERROR THEN RETURN
    IF ((taken - credited) AND 255) >= 48 THEN GOSUB send_credit
    #quiet = #quiet + 1
    ' Nothing for a second: say so. A byte lost on the way was counted by
    ' the server and never by us; told the link is quiet, the server takes
    ' our count for its own (or the window would stay that much smaller).
    IF (#quiet AND 255) = QUIET_SAY THEN
        credited = taken
        POKE RAWB + 1, credited
        POKE RAWB + 2, CREDIT_QUIET
        ns_t = SC_CREDIT : ns_n = 2 : GOSUB net_send
    END IF
    IF #quiet = PING_EVERY OR #quiet = PING_EVERY * 2 THEN
        GOSUB send_credit
        ns_t = SC_PING : ns_n = 0 : GOSUB net_send
    END IF
    q_ask = q_ask + 1
    IF q_ask = ASK_AGAIN THEN
        q_ask = 0
        IF joined AND net_heard = 0 THEN GOSUB hello_frame
    END IF
    IF d_owed THEN
        q_d = q_d + 1
        IF q_d = ASK_AGAIN THEN GOSUB send_d   ' our D may have been lost
    END IF
    IF #quiet > DEAD_AFTER THEN GOSUB net_drop : net_r = NET_LOST
END

' net_frame: the frame in NBUF (cnt bytes: type, payload).
net_frame: PROCEDURE
    chr = rb(NBUF)
    IF chr = CS_PATCH THEN
        st_whole = 0
        CALL PATCH(cnt)
    ELSEIF chr = CS_COMMIT THEN
        IF joined THEN
            st_whole = 1
            net_heard = 1
            IF rb(NBUF + 1) THEN net_acked = rb(NBUF + 1)
            IF net_r = NET_NONE THEN net_r = NET_STATE
        END IF
    ELSEIF chr = CS_CATALOG THEN
        CALL CATPUT(cnt)
    ELSEIF chr = CS_SCENE THEN
        GOSUB net_scene_frame
    ELSEIF chr = CS_SCRIPT THEN
        GOSUB net_script_frame
    ELSEIF chr = CS_ROOM THEN
        GOSUB net_room
    ELSEIF chr = CS_COURSE THEN
        GOSUB net_course
    ELSEIF chr = CS_TEXT THEN
        GOSUB net_words
    ELSEIF chr = CS_ERROR THEN
        net_err = rb(NBUF + 1)
        net_r = NET_ERROR
    END IF
END

' W: a row, its letters (none: clear it)
net_words: PROCEDURE
    IF cnt < 2 THEN RETURN
    chr = rb(NBUF + 1)
    IF chr >= N_TEXTS THEN RETURN
    #adr = TALKB
    IF chr = TEXT_WATCH THEN #adr = WATCHB
    net_said = net_said OR (chr + 1)
    chr = cnt - 2
    IF chr > TEXT_W THEN chr = TEXT_W
    CALL COPYB(NBUF + 2, #adr, chr)
    POKE #adr + chr, 0
END

' SCENE: sv, flags, off16, bytes, to the picture's decoder as they come
' (view.bas). One out of place: all of it again.
net_scene_frame: PROCEDURE
    IF cnt < 6 THEN RETURN
    #val = rb(NBUF + 3) + rb(NBUF + 4) * 256
    IF #val = 0 THEN
        view_sv = rb(NBUF + 1)
        #scene_off = 0
        GOSUB view_begin
    END IF
    IF rb(NBUF + 1) <> view_sv OR #val <> #scene_off THEN
        GOSUB net_resync                ' a frame of it missing
        RETURN
    END IF
    val = cnt - 5
    GOSUB view_feed
    #scene_off = #scene_off + cnt - 5
END

' SCRIPT: sid, seg, flags, off16, bytes, into SCRIPT. NET_SCRIPT when the
' segment is whole.
net_script_frame: PROCEDURE
    #val = rb(NBUF + 4) + rb(NBUF + 5) * 256
    IF #val = 0 THEN
        #seg_len = 0
        seg_sid = rb(NBUF + 1)
        seg_no = rb(NBUF + 2)
        seg_ready = 0
    END IF
    #wrd = cnt - 6
    IF rb(NBUF + 1) <> seg_sid OR rb(NBUF + 2) <> seg_no OR #val <> #seg_len OR #seg_len + #wrd > SCRIPT_BUF THEN
        GOSUB net_resync                ' a frame of it missing
        RETURN
    END IF
    CALL COPYB(NBUF + 6, SCRIPT + #seg_len, #wrd)
    #seg_len = #seg_len + #wrd
    IF rb(NBUF + 3) AND S_LAST_FRAME THEN
        seg_ready = 1
        seg_flags = rb(NBUF + 3)
        net_r = NET_SCRIPT
    END IF
END

' A room's record (CS_ROOM: index, count, record) into ROOMS.
net_room: PROCEDURE
    IF cnt >= 3 + ROOM_REC THEN
        chr = rb(NBUF + 1)
        IF chr < MAX_ROOMS THEN
            CALL COPYB(NBUF + 3, ROOMS + chr * ROOM_REC, ROOM_REC)
            room_have = room_have OR tbit(chr)
        END IF
    END IF
    IF cnt >= 3 THEN
        room_n = rb(NBUF + 2)
        IF room_n > MAX_ROOMS THEN room_n = MAX_ROOMS
    END IF
END

' A course's record (CS_COURSE: index16, count16, record) into COURSES,
' if it is of the page asked for.
net_course: PROCEDURE
    IF cnt < 5 THEN RETURN
    #val = rb(NBUF + 1) + rb(NBUF + 2) * 256
    POKE NV_CTOTAL, rb(NBUF + 3) + rb(NBUF + 4) * 256
    IF course_n = 255 THEN course_n = 0
    #wrd = PEEK(NV_CFIRST)
    IF cnt >= 5 + COURSE_REC AND #val >= #wrd AND #val < #wrd + COURSE_PAGE THEN
        chr = #val - #wrd
        CALL COPYB(NBUF + 5, COURSES + chr * COURSE_REC, COURSE_REC)
        IF chr >= course_n THEN course_n = chr + 1
    END IF
END

' net_rooms: the room list (waited for, asked again until it comes):
' room_n rooms, 0 if none or no answer.
net_rooms: PROCEDURE
    GOSUB net_open
    IF link = 0 THEN room_n = 0 : RETURN
    room_n = NONE
    room_have = 0
    dec_budget = DECODE_MOST
    FOR #adr = 0 TO 599
        IF room_n = NONE AND (#adr % ASK_AGAIN) = 0 THEN
            ns_t = SC_ROOMS : ns_n = 0 : GOSUB net_send
        END IF
        WAIT
        GOSUB net_poll
        IF net_r = NET_LOST THEN room_n = 0 : RETURN
        IF room_n <> NONE THEN
            val = tbit(room_n) - 1
            IF (room_have AND val) = val THEN RETURN
        END IF
    NEXT #adr
    room_n = 0
END

' net_courses: ask for the page of the course list that starts at #val.
net_courses: PROCEDURE
    POKE NV_CFIRST, #val
    course_n = 255
    POKE RAWB + 1, #val AND 255
    POKE RAWB + 2, #val / 256
    ns_t = SC_COURSES : ns_n = 2 : GOSUB net_send
END

' net_act: act na_act with the na_n bytes at RAWB + 3 (the caller puts
' them there); seq the action's.
    DIM na_act, na_n
net_act: PROCEDURE
    seq = seq + 1
    IF seq = 0 THEN seq = 1
    POKE RAWB + 1, seq
    POKE RAWB + 2, na_act
    ns_t = SC_ACT : ns_n = 2 + na_n : GOSUB net_send
END

net_leave: PROCEDURE
    IF joined THEN na_act = ACT_LEAVE : na_n = 0 : GOSUB net_act
    joined = 0
END

' net_close: goodbye, sent before the link is closed.
net_close: PROCEDURE
    IF link THEN
        IF joined THEN
            ns_t = SC_BYE : ns_n = 0 : GOSUB net_send
            #adr = FRAME
            WHILE txq_len AND FRAME - #adr < 30
                WAIT
                GOSUB nst_step
            WEND
        END IF
        GOSUB net_drop
    END IF
END

tbit:
    DATA 1, 2, 4, 8, 16, 32, 64, 128, 256
