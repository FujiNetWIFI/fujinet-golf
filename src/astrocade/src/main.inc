; main.inc -- src/main.c: the start, the rooms, a room. Page 0's (the boot
; page): every other page is reached by PGCALL, which maps page 0 back.
; FujiBarrage's (src/astrocade/src/main.inc), for FujiNet Golf's screens.
;
; The lobby's appkeys say who we are and where to play; else we ask, and
; list the rooms. In a room each frame runs the link's step (p_net), then
; the screen the state's phase wants: the waiting room (p_room), a hole
; (p_play), the scorecard (p_card): entered when it is another one, told
; of a new state, and run each frame.

; ---- the start ----------------------------------------------------------------
MAININIT:
        IF      TEST
        LD      A,0C3H          ; a rig's offline scene: it pokes TESTHK[0] =
        LD      (TESTHK+1),A    ;  5AH within 20 frames of seeing [1] = C3H
        LD      B,20
MAIN0:  PUSH    BC
        CALL    FRAME
        POP     BC
        LD      A,(TESTHK)
        CP      5AH
        JR      Z,MAINT
        DJNZ    MAIN0
        JR      MAINS
MAINT:  LD      A,0A5H
        LD      (TESTHK),A
        LD      HL,FLAGS
        SET     1,(HL)          ; FL_TEST
        GOPAGE  PG_TEST,E_ENTER ; (it never comes back)
        ENDIF
MAINS:  XOR     A
        LD      (WFLG),A
        GOPAGE  PG_BOOT,E_KEYS  ; the lobby's appkeys
        LD      A,(MYNAME)      ; (a name and a room from the lobby: straight in)
        OR      A
        JR      Z,MAINM
        LD      A,(SRVTBL)
        OR      A
        JR      NZ,TOP
MAINM:  GOPAGE  PG_MENU,E_ENTER ; the title, and a name if none
        OR      A
        JR      Z,TOP
        GOPAGE  PG_BOOT,E_SAVENM ; (a new one: kept)

; ---- the rooms, when no room is known (menus.c room_list) -----------------------
TOP:    LD      A,(SRVTBL)
        OR      A
        JR      NZ,ROOM
        GOPAGE  PG_BOOT,E_CONN  ; "CONNECTING", the socket: A = 1 open
        OR      A
        JR      Z,TOPNA
        GOPAGE  PG_NET,E_INIT
        GOPAGE  PG_MENU,E_STATE ; the list asked for
TOPL:   CALL    FRAME
        GOPAGE  PG_NET,E_ENTER  ; (the link's step)
        LD      A,(NEVT)
        AND     EV_LOST
        JR      NZ,TOPNA
        GOPAGE  PG_MENU,E_TICK  ; A: 0 on, 1 picked, 2 no list, 3 back to the title
        OR      A
        JR      Z,TOPL
        DEC     A
        JR      Z,ROOM
        DEC     A
        JR      Z,TOPNA
        GOPAGE  PG_BOOT,E_CLOSE
        JR      MAINM
TOPNA:  LD      A,M_NOANS       ; (no room to forget)
        JP      TFAIL

; ---- in a room (main.c play_room) ------------------------------------------------
ROOM:   LD      A,(WFLG)        ; PLAY or WATCH: once for a room, not again for a
        AND     WF_ASKED        ;  link that dropped
        JR      NZ,ROOM1
        GOPAGE  PG_MENU,E_EXTRA ; A = 0: back
        OR      A
        JR      NZ,ROOM1
        GOPAGE  PG_BOOT,E_CLRRM
        JP      TOP
ROOM1:  GOPAGE  PG_BOOT,E_JOIN  ; the room kept, "JOINING", the socket
        OR      A
        JP      Z,TNOANS
        GOPAGE  PG_NET,E_INIT
        GOPAGE  PG_NET,E_HELLO  ; the state zeroed, HELLO
        XOR     A
        LD      (SHOWN),A
        LD      (CATOK),A
        LD      H,A
        LD      L,A
        LD      (JOINT),HL
        DEC     A
        LD      (SHPHASE),A
MAINLP: CALL    FRAME
        GOPAGE  PG_NET,E_ENTER  ; the link's step: NEVT
        LD      A,(NEVT)
        BIT     1,A             ; EV_ERROR
        JP      NZ,TERR
        BIT     2,A             ; EV_LOST
        JP      NZ,TLOST
        LD      A,(EVKEY)       ; C: out of a thing on the screen, else out of
        CP      K_CLR           ;  the room
        JR      NZ,ML1
        LD      A,(SHOWN)
        CP      S_PLAY
        JR      NZ,ML0
        GOPAGE  PG_PLAY,E_PESC
        OR      A
        JR      NZ,ML1
        JP      TLEAVE
ML0:    CP      S_WAIT
        JP      NZ,TLEAVE
        GOPAGE  PG_ROOM,E_EXTRA
        OR      A
        JP      Z,TLEAVE
ML1:    LD      A,(NLINK)       ; no state yet: nothing to show
        AND     NL_HEARD
        JR      NZ,ML2
        LD      HL,(JOINT)
        INC     HL
        LD      (JOINT),HL
        LD      DE,JOIN_WAIT
        OR      A
        SBC     HL,DE
        JP      NC,TNOANS
        JR      MAINLP
ML2:    LD      A,(CATOK)       ; the words: ours must be the server's
        OR      A
        CALL    Z,CATCHK
        LD      A,(ST+O_PHASE)  ; the screen the phase wants
        LD      B,S_WAIT
        OR      A
        JR      Z,ML3
        LD      B,S_PLAY
        CP      PH_PLAY
        JR      Z,ML3
        LD      B,S_CARD
ML3:    LD      A,(SHOWN)
        CP      B
        JR      NZ,ML4
        CP      S_CARD          ; (the scorecard again: the round's after a hole's)
        JR      NZ,ML5
        LD      A,(SHPHASE)
        LD      C,A
        LD      A,(ST+O_PHASE)
        CP      C
        JR      Z,ML5
ML4:    LD      A,B             ; another screen: drawn afresh
        LD      (SHOWN),A
        LD      A,(ST+O_PHASE)
        LD      (SHPHASE),A
        LD      HL,E_ENTER
        JR      ML6
ML5:    LD      A,(NEVT)        ; the same one: a new state on it
        AND     EV_STATE
        JR      Z,ML7
        LD      HL,E_STATE
ML6:    CALL    SCRCALL
ML7:    LD      A,(NEVT)        ; the server's words
        AND     EV_TEXT
        LD      HL,E_TEXT
        CALL    NZ,SCRCALL
        LD      HL,E_TICK       ; and its frame
        CALL    SCRCALL
        JP      MAINLP

; SCRCALL: entry HL of the page that draws the screen SHOWN.
SCRCALL: LD     A,(SHOWN)
        ADD     A,SCRPG AND 0FFH
        LD      E,A
        LD      A,SCRPG/256
        ADC     A,0
        LD      D,A
        LD      A,(DE)
        JP      PGCALL
SCRPG:  DB      PG_CAT,PG_ROOM,PG_PLAY,PG_CARD  ; (S_NONE: never called)

; CATCHK: the STATE says the CATALOG's length and sum: ours (in ROM) must
; be that one, or the words here are stale. Said once; the game goes on.
CATCHK: LD      A,1
        LD      (CATOK),A
        LD      HL,(ST+O_CAT_LEN)
        LD      DE,CATLEN
        OR      A
        SBC     HL,DE
        JR      NZ,CCK1
        LD      A,(ST+O_CAT_SUM)
        CP      CATS1
        JR      NZ,CCK1
        LD      A,(ST+O_CAT_SUM+1)
        CP      CATS2
        RET     Z
CCK1:   LD      A,M_STALE
        LD      (MSGID),A
        GOPAGE  PG_BOOT,E_MSG
        XOR     A
        LD      (SHOWN),A       ; (the room's screen is to be drawn again)
        RET

; the server said no
TERR:   LD      A,(NERR)
        LD      B,M_VERSION+80H
        CP      ERR_VERSION
        JR      Z,TER1
        LD      B,M_CAPS+80H
        CP      ERR_CAPS
        JR      Z,TER1
        LD      B,M_NOROOM+80H
TER1:   LD      A,B
        JR      TFAIL
; the link went: say so, then join again (the room kept)
TLOST:  LD      A,M_LOST
        JR      TFAIL
; C: give the seat up, BYE (a few frames to get it out), close
TLEAVE: LD      A,(NLINK)
        AND     NL_JOINED
        JR      Z,TLV1
        LD      BC,ACT_LEAVE*256
        CALL    ACTQ
TLV1:   LD      HL,TXF2
        SET     1,(HL)          ; TX2_BYE
        LD      A,30
        LD      (RCOUNT),A
TLV2:   CALL    FRAME
        GOPAGE  PG_NET,E_ENTER
        LD      A,(TXF)
        LD      HL,TXF2
        OR      (HL)
        LD      HL,NKIND
        OR      (HL)
        JR      Z,TLV4
        LD      HL,RCOUNT
        DEC     (HL)
        JR      NZ,TLV2
TLV4:   LD      A,M_QUIET+80H
        JR      TFAIL
; no answer: give the room up
TNOANS: LD      A,M_NOANS+80H
; TFAIL: the socket closed, message A (b7: the room forgotten too), then
; the rooms again.
TFAIL:  LD      (MSGID),A
        CP      M_LOST          ; (but for a link that dropped, the next room
        JR      Z,TFL1          ;  asks PLAY or WATCH again)
        LD      HL,WFLG
        RES     1,(HL)          ; WF_ASKED
TFL1:
        CALL    SNDOFF
        GOPAGE  PG_BOOT,E_FAIL
        JP      TOP
