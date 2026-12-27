; ---------------------------------------------------------------------------
; main.inc -- the start and the main loop (src/main.c). Resident.
;
; The lobby's appkeys say who we are and which room; else the title, a
; name, the list of rooms. In a room each pass runs FRAME (the tick, the
; input, the sound) and the link's step (net.inc), then the screen the
; STATE's phase wants: the waiting room, the hole, the scorecard. START
; puts the scorecard over the hole (CARDUP) and takes it off again.
; ---------------------------------------------------------------------------

FL_ROOM  EQU 01H                ; FLAGS: key 0x14 holds our server and room
FL_TEST  EQU 02H                ;   an offline scene (the rigs'): the link is quiet

S_NONE   EQU 0                  ; SHOWN: the screen up
S_WAIT   EQU 1
S_PLAY   EQU 2
S_CARD   EQU 3

; the pages' entries past E_EXTRA (golf.asm)
E_MENU   EQU E_EXTRA            ; BOOT: the title, and a name if none (r0 = 1: new)
E_SAVENM EQU E_EXTRA+3          ;   key 0 = MYNAME
E_CONN   EQU E_EXTRA+6          ;   "CONNECTING", the socket: r0 = 1 open
E_JOIN   EQU E_EXTRA+9          ;   the room kept, "JOINING", the socket
E_CLOSE  EQU E_EXTRA+12         ;   the socket closed
E_CLRRM  EQU E_EXTRA+15         ;   key 0x14 emptied, no room
E_MSG    EQU E_EXTRA+18         ;   message MSGID
E_FAIL   EQU E_EXTRA+21         ;   the socket closed, message MSGID
E_ASK    EQU E_EXTRA+24         ;   PLAY or WATCH: r0 = 1 go in, 0 back
E_BACK   EQU E_EXTRA            ; HOLE: MODE: r0 = 1 if it closed something
E_AGAIN  EQU E_EXTRA+3          ;   shown again after the scorecard
E_TEST   EQU E_EXTRA+6          ;   one of its things drawn for the rigs

M_JOIN   EQU 0                  ; MSGID (b7 on E_FAIL: the room forgotten too)
M_NOANS  EQU 1
M_LOST   EQU 2
M_NOROOM EQU 3
M_VERSION EQU 4
M_CONN   EQU 5
M_QUIET  EQU 6
M_FULL   EQU 7
M_CAPS   EQU 8

; ---- the start ----------------------------------------------------------------
MAIN:   GOPAGE PG_BOOT, E_ENTER         ; the rigs' hook, the appkeys: r0 the scene
        IF TEST
        LR A,0
        NI 0FFH
        BZ MI1
        LDB FLAGS
        OI FL_TEST
        STB FLAGS
        LI NL_LINK+NL_JOINED+NL_HEARD
        STB NLINK
        LDB TESTHK+2                    ; 1: the picture alone; 2: the room's
        CI 1                            ;  loop on the STATE the rig puts there
        BNZ MI0
        PI FSHOW
MTST1:  PI FRAME
        PI NSTEP
        GOPAGE PG_HOLE, E_TEST
        INCB PASSES+1
        BR MTST1
MI0:    JMP ROOM2
        ENDIF
MI1:    LDB SRVTBL                      ; a name and a room: no title
        NI 0FFH
        BZ MI2
        LDB MYNAME
        NI 0FFH
        BNZ TOP
MI2:    PI MENU

; ---- the rooms, when no room is known (menus.c room_list) -----------------------
TOP:    LISU 7                          ; the K-stack empty
        LISL 3
        LI KSTK0
        LR S,A
        LDB SRVTBL
        NI 0FFH
        BZ TOP1
        JMP ROOM
TOP1:   GOPAGE PG_BOOT, E_CONN          ; "CONNECTING", the socket: r0 = 1 open
        LR A,0
        NI 0FFH
        BZ TOPNA
        PI NINIT
        GOPAGE PG_BOOT, E_STATE         ; the list asked for
TOPL:   PI FRAME
        PI NSTEP
        LDB NEVT
        NI EV_LOST
        BNZ TOPNA
        GOPAGE PG_BOOT, E_TICK          ; r0: 0 on, 1 picked, 2 no list, 3 back
        LR A,0
        NI 0FFH
        BZ TOPL
        CI 1
        BZ ROOM
        CI 3
        BNZ TOPNA
        GOPAGE PG_BOOT, E_CLOSE         ; MODE: the title
        BR TOPT
TOPNA:  LIS M_NOANS                     ; (no room to forget)
        STB MSGID
        GOPAGE PG_BOOT, E_FAIL
TOPT:   PI MENU
        JMP TOP

; MENU -- the title, a name if there is none (and it kept).
MENU:   ENTER
        GOPAGE PG_BOOT, E_MENU
        LR A,0
        NI 0FFH
        BZ MENU9
        GOPAGE PG_BOOT, E_SAVENM
MENU9:  LEAVE

; ---- in a room (main.c play_room) -----------------------------------------------
ROOM:   LDB ASKPL                       ; once a room: a link that dropped
        NI 0FFH                         ;  comes back as it was
        BNZ ROOM0
        GOPAGE PG_BOOT, E_ASK
        LR A,0
        NI 0FFH
        BNZ ROOM0
        GOPAGE PG_BOOT, E_CLRRM         ; MODE: the rooms again
        JMP TOP
ROOM0:  GOPAGE PG_BOOT, E_JOIN          ; the room kept, "JOINING", the socket
        LR A,0
        NI 0FFH
        BNZ ROOM1
        JMP TNOANS
ROOM1:  PI NHELLO                       ; the link's counters, STAGE zeroed, HELLO
ROOM2:  CLR                             ; (a rig's STATE comes in here)
        STB SHOWN
        STB CARDUP
MAINLP: LISU 7                          ; the K-stack empty again
        LISL 3
        LI KSTK0
        LR S,A
        PI FRAME
        PI NSTEP                        ; the link's step: NEVT
        LDB NEVT
        NI EV_ERROR
        BZ ML0A
        JMP TERR
ML0A:   LDB NEVT
        NI EV_LOST
        BZ ML0B
        JMP TLOST
ML0B:   LDB NEVT
        NI EV_NOANS
        BZ ML0C
        JMP TNOANS
ML0C:   LDB EVKEY                       ; MODE: back, or out
        CI KEY_LEAVE
        BNZ ML1
        LDB SHOWN
        CI S_PLAY
        BNZ MLOUT
        LDB CARDUP
        NI 0FFH
        BNZ MLCARD                      ; (the scorecard: off)
        GOPAGE PG_HOLE, E_BACK
        LR A,0
        NI 0FFH
        BNZ ML1                         ; (the map: the hole again)
MLOUT:  JMP TLEAVE
MLCARD: JMP ML8
ML1:    LDB NLINK                       ; no state yet: nothing to show
        NI NL_HEARD
        BNZ ML2
        JMP MLEND
ML2:    LDB NEVT
        NI EV_STATE
        BZ ML3
        PI CATCHK
ML3:    LDB CATOK                       ; the words first
        NI 0FFH
        BNZ ML4
        JMP MLEND
ML4:    LDB ST+O_PHASE                  ; the screen it wants: r4
        LR 5,A
        CI PH_OVER
        BC ML4A
        CLR
ML4A:   DCI SCRFOR
        ADC
        LM
        LR 4,A
        LDB SHOWN
        XS 4
        BNZ ML5
        LR A,4                          ; the scorecard again, but the last one now
        CI S_CARD
        BNZ ML6
        LDB SHPHASE
        XS 5
        BZ ML6
ML5:    LR A,4                          ; another screen: drawn afresh
        STB SHOWN
        LR A,5
        STB SHPHASE
        CLR
        STB CARDUP
        LIS E_ENTER
        LR 6,A
        PI SCRCALL
        BR ML7
ML6:    LDB NEVT                        ; the same one: a new state or words
        NI EV_STATE+EV_TEXT
        BZ ML7
        LIS E_STATE
        LR 6,A
        PI SCRCALL
ML7:    LIS E_TICK                      ; and its pass: r0 = 1: the hole wants the
        LR 6,A                          ;  scorecard, or the scorecard the hole
        PI SCRCALL
        LR A,0
        NI 0FFH
        BZ MLEND
        LDB SHOWN
        CI S_PLAY
        BNZ MLEND
        LDB CARDUP
        NI 0FFH
        BNZ ML8
        LIS 1
        STB CARDUP
        LIS E_ENTER
        LR 6,A
        PI SCRCALL
        BR MLEND
ML8:    CLR                             ; the scorecard off, the hole again
        STB CARDUP
        LI E_AGAIN
        LR 6,A
        PI SCRCALL
MLEND:  INCB PASSES+1                   ; (the rigs count the passes)
        BNZ MLE1
        INCB PASSES
MLE1:   JMP MAINLP

; SCRCALL -- entry r6 of the page that runs the screen up: r0 as it leaves
;   it.  Clobbers everything.
SCRCALL: ENTER
        LIS PG_ROOM
        LR 9,A
        LDB CARDUP
        NI 0FFH
        BNZ SCC1
        LDB SHOWN
        CI S_PLAY
        BNZ SCC1
        LIS PG_HOLE
        LR 9,A
SCC1:   PI SELPG
        LI PGWIN>>8                     ; its entry: PGWIN + r6 (PK: PC1 = here,
        LR KU,A                         ;  so its POP comes back; the K-stack
        LR A,6                          ;  keeps our own return)
        LR KL,A
        PK
        LEAVE

SCRFOR: DB S_WAIT, S_PLAY, S_CARD, S_CARD       ; by phase

; the server said no: why, and the room forgotten
TERR:   LDB NERR
        CI ERR_VERSION
        LI M_VERSION+80H
        BZ TFAIL
        LDB NERR
        CI ERR_CAPS
        LI M_CAPS+80H
        BZ TFAIL
        LDB NERR
        CI ERR_FULL
        LI M_FULL+80H
        BZ TFAIL
        LI M_NOROOM+80H
        BR TFAIL
; the link went: say so, then join again (the room kept)
TLOST:  LIS M_LOST
        BR TFAIL
; MODE: our seat given up, BYE (a few passes to get them out), close, the
; room forgotten
TLEAVE: LDB NLINK
        NI NL_JOINED
        BZ TLV1
        LIS ACT_LEAVE
        LR 1,A
        CLR
        LR 2,A
        PI ACTQ
TLV1:   LDB TXF
        OI TX_BYE
        STB TXF
        LI 30
        STB RCOUNT
TLV2:   PI FRAME
        PI NSTEP
        LDB TXF
        NI 0FFH
        BNZ TLV3
        LDB NKIND
        NI 0FFH
        BZ TLV4
TLV3:   DECB RCOUNT
        BNZ TLV2
TLV4:   LI M_QUIET+80H
        BR TFAIL
; no answer: give the room up
TNOANS: LI M_NOANS+80H
; TFAIL -- the socket closed, message A (b7: the room forgotten too), then
; the rooms again.
TFAIL:  STB MSGID
        IF TEST
        LDB FLAGS                       ; (a rig's scene is over too)
        NI 0FFH-FL_TEST
        STB FLAGS
        ENDIF
        CLR
        STB SHOWN
        GOPAGE PG_BOOT, E_FAIL
        JMP TOP
