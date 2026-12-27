; main.inc -- src/main.c: the start, the rooms, a room (fixed A).
; FujiBarrage's src/arcadia/src/main.inc, for FujiNet Golf.
;
; The lobby's appkeys say who we are and where to play; else we ask, and
; list the rooms. In a room each frame moves the ball if a shot is in the
; air (p_scr.inc), runs the link's step (p_net.inc), then the screen the
; state's phase wants: the waiting room, the hole, the scorecard. Keypad 0
; puts the scorecard over the hole (CARDUP) and takes it off again.

; ---- the start ----------------------------------------------------------------
MAININIT:
        GOPAGE  PG_BOOT,E_ENTER         ; the rigs' test hook, the appkeys
        IF      TEST
        LODA,R0 TESTHK
        COMI,R0 $A5
        BCTA,EQ TSTART
TPLAY:
        ENDIF
        LODA,R0 SRVTBL          ; a name and a room: no title
        BCTR,EQ MI1
        LODA,R0 MYNAME
        BCFR,EQ TOP
MI1:    BSTA,UN MENU
        BCTA,UN TOP

        IF      TEST
TSTART: LODA,R0 TESTHK+2        ; scene 2: the game, our shots by themselves
        COMI,R0 2
        BCFR,EQ TST1
        LODA,R0 FLAGS
        IORI,R0 FL_AUTO
        CPUT    FLAGS
        BCTA,UN TPLAY
TST1:   LODI,R0 FL_TEST
        CPUT    FLAGS
        GOPAGE  PG_TEST,E_ENTER
        ENDIF

; ---- the rooms, when no room is known (menus.c room_list) -----------------------
TOP:    LODA,R0 SRVTBL
        BCFA,EQ ROOM
        GOPAGE  PG_BOOT,E_CONN          ; "CONNECTING", the socket: R0 = 1 open
        COMI,R0 0
        BCTA,EQ TOPNA
        GOPAGE  PG_NET,E_INIT
        GOPAGE  PG_MENU,E_STATE         ; the list asked for
TOPL:   BSTA,UN FRAME
        GOPAGE  PG_NET,E_ENTER          ; (the link's step)
        LODA,R0 NEVT
        TMI,R0  EV_LOST
        BCTA,EQ TOPNA
        GOPAGE  PG_MENU,E_TICK          ; R0: 0 on, 1 picked, 2 no list, 3 back
        COMI,R0 0
        BCTR,EQ TOPL
        COMI,R0 2
        BCTR,LT ROOM
        BCTR,EQ TOPNA
        GOPAGE  PG_BOOT,E_CLOSE         ; Clear: the title
        BSTR,UN MENU
        BCTA,UN TOP
TOPNA:  LODI,R2 M_NOANS         ; (no room to forget)
        BCTA,UN TFAIL

; MENU: the title, a name if there is none (and it kept).
MENU:   GOPAGE  PG_MENU,E_ENTER
        COMI,R0 0
        RETC,EQ
        LODI,R1 PG_BOOT
        LODI,R3 E_SAVENM
        BCTA,UN PGCALL          ; tail call

; ---- in a room (main.c play_room) ------------------------------------------------
ROOM:   LODA,R0 JOINAS          ; (kept: a dropped link comes back as it was)
        BCFR,EQ ROOM1
        GOPAGE  PG_MENU,E_ASK           ; PLAY or WATCH: R0 0 back
        COMI,R0 0
        BCFR,EQ ROOM1
        GOPAGE  PG_BOOT,E_CLRRM
        BCTA,UN TOP
ROOM1:  GOPAGE  PG_BOOT,E_JOIN          ; the room kept, "JOINING", the socket
        COMI,R0 0
        BCTA,EQ TNOANS
        GOPAGE  PG_NET,E_HELLO          ; the link's counters, the state zeroed, HELLO
ROOM2:  CPUT0   SHOWN
        CPUT0   CARDUP
MAINLP: BSTA,UN FRAME
        LODA,R0 PLAYNG          ; the ball, in the vblank
        BCTR,EQ ML0
        GOPAGE  PG_SCR,E_ENTER
ML0:    GOPAGE  PG_NET,E_ENTER          ; the link's step: NEVT
        LODA,R0 CHROW           ; the display seen (a late pass: VBSYNC)
        ANDI,R0 $0F
        COMI,R0 13
        BCTR,EQ ML00
        STRA,R0 VSEEN
ML00:   LODA,R0 NEVT
        TMI,R0  EV_ERROR
        BCTA,EQ TERR
        TMI,R0  EV_LOST
        BCTA,EQ TLOST
        TMI,R0  EV_NOANS        ; (p_net: no state in JOIN_WAIT frames)
        BCTA,EQ TNOANS
        LODA,R0 EVKEY           ; Clear: the scorecard off, the map shut, or out
        COMI,R0 K_CLR
        BCFR,EQ ML1
        LODA,R0 SHOWN
        COMI,R0 S_PLAY
        BCFA,EQ TLEAVE
        LODA,R0 CARDUP
        BCFA,EQ ML8
        GOPAGE  PG_HOLE,E_BACK
        COMI,R0 0
        BCTA,EQ TLEAVE
ML1:    LODA,R0 NLINK           ; no state yet: nothing to show
        TMI,R0  NL_HEARD
        BCFA,EQ MAINLP
        LODA,R0 NEVT            ; a screen is picked only at a commit (ST is
        TMI,R0  EV_STATE        ;  patched as frames come: half a state between)
        BCFA,EQ ML7
        LODA,R2 ST+O_PHASE      ; the screen it wants
        COMI,R2 PH_OVER+1
        BCTR,LT ML4
        LODI,R2 PH_WAIT
ML4:    LODA,R0 SCRFOR,R2
        COMA,R0 SHOWN
        BCFR,EQ ML5
        COMI,R0 S_CARD          ; the scorecard again, but the last one now
        BCFR,EQ ML6
        LODA,R0 ST+O_PHASE
        COMA,R0 SHPHASE
        BCTR,EQ ML6
        LODI,R0 S_CARD
ML5:    CPUT    SHOWN           ; another screen: drawn afresh
        LODA,R0 ST+O_PHASE
        CPUT    SHPHASE
        CPUT0   CARDUP
        LODI,R3 E_ENTER
        BCTR,UN ML6A
ML6:    LODI,R3 E_STATE         ; the same one: the new state on it
ML6A:   BSTR,UN SCRPAGE
ML7:    LODI,R3 E_TICK          ; and its frame: R0 = 1: the hole wants the
        BSTR,UN SCRPAGE         ;  scorecard, or the scorecard the hole
        COMI,R0 1
        BCFA,EQ MAINLP
ML8:    LODA,R0 CARDUP
        EORI,R0 1
        CPUT    CARDUP
        LODA,R0 CARDUP
        LODI,R3 E_ENTER         ; (the hole, asked for again: E_AGAIN)
        COMI,R0 0
        BCFR,EQ ML9
        LODI,R3 E_AGAIN
ML9:    BSTR,UN SCRPAGE
        BCTA,UN MAINLP

; SCRPAGE: entry R3 of the page that runs the screen up. Calls it (one
; return in all). R0 as it leaves it.
SCRPAGE: LODI,R1 PG_CARD
        LODA,R0 CARDUP
        BCFA,EQ PGCALL
        LODA,R2 SHOWN
        LODA,R0 SCRPG,R2
        STRZ    R1
        BCTA,UN PGCALL          ; tail call

; by phase: the screen; by screen: the page that draws it and runs it
SCRFOR: DB      S_WAIT,S_PLAY,S_CARD,S_CARD
SCRPG:  DB      PG_BOOT,PG_ROOM,PG_HOLE,PG_CARD
                                ; (S_NONE: the boot's E_STATE, E_TICK: returns)

; the server said no (the room forgotten)
TERR:   LODA,R0 NERR
        LODI,R2 M_VERSION|$80
        COMI,R0 ERR_VERSION
        BCTA,EQ TFAIL
        LODI,R2 M_CAPS|$80
        COMI,R0 ERR_CAPS
        BCTA,EQ TFAIL
        LODI,R2 M_FULL|$80
        COMI,R0 ERR_FULL
        BCTA,EQ TFAIL
        LODI,R2 M_NOROOM|$80
        BCTA,UN TFAIL
; the link went: say so, then join again (the room kept)
TLOST:  LODI,R2 M_LOST
        BCTA,UN TFAIL
; Clear: give the seat up, BYE (a few frames to get it out), close. (On a
; text screen first: RCOUNT is TZ's.)
TLEAVE: ZBSR    *ZTEXT
        LODA,R0 NLINK
        TMI,R0  NL_JOINED
        BCFR,EQ TLV1
        LODI,R1 ACT_LEAVE
        LODI,R2 0
        BSTA,UN ACTQ
TLV1:   LODA,R0 TXF
        IORI,R0 TX_BYE
        STRA,R0 TXF
        LODI,R0 30
        STRA,R0 RCOUNT
TLV2:   BSTA,UN FRAME
        GOPAGE  PG_NET,E_ENTER
        LODA,R0 TXF
        BCFR,EQ TLV3
        LODA,R0 NKIND
        BCTR,EQ TLV4
TLV3:   LODA,R0 RCOUNT
        SUBI,R0 1
        STRA,R0 RCOUNT
        BCFR,EQ TLV2
TLV4:   LODI,R2 M_QUIET|$80
        BCTR,UN TFAIL
; no answer: give the room up
TNOANS: LODI,R2 M_NOANS|$80
; TFAIL: the socket closed, message R2 (b7: the room forgotten too), then
; the rooms again.
TFAIL:  GOPAGE  PG_BOOT,E_FAIL
        BCTA,UN TOP
