; p_room.inc -- the waiting room (src/room.c): the course and who is here,
; then the host's eight settings (p_sets.inc), under one cursor (CUR). Up
; and down move it, left and right change what it is on, FIRE starts the
; round. Who is not the host only looks.
;
;   ROOM MAIN           SETTINGS
;   DEV1     18H P72
;   >12 BY THOM         HOLES        ALL
;   CARTRIDGE CREEK     PLAY>    IN TURN
;   1 THOM              BOTS           1
;   2 BOT PAR           ...
;   YOU: PLAYING <>
;   FIRE:PLAY <>PICK    FIRE:PLAY <>PICK
;
; Ourselves (YOUL): left or right stands up to watch, or sits down. The
; host's cursor goes to it after the settings; who is not host is on it
; always (CUR 0, or 1: looking at the settings). The last row turns about
; with who is watching, if anyone is.

        BCTA,UN RENTER          ; E_ENTER
        BCTA,UN RDRAW           ; E_STATE
        BCTA,UN RTICK           ; E_TICK

L_YOU   EQU     1+N_SETTINGS    ; CUR: the course, the settings, ourselves
NLINES  EQU     2+N_SETTINGS
SEATRW  EQU     3               ; the first seat's row
YOURW   EQU     11              ; "YOU: PLAYING", the last row: help, watchers

RENTER: ZBSR    *ZTEXT
        EORZ    R0
        STRA,R0 CUR
        STRA,R0 ASKED
        STRA,R0 PEND

; RDRAW: the screen CUR is on,
;        each row to its end (nothing is cleared, so nothing flickers).
; Calls three down.
RDRAW:  BSTA,UN HOSTME          ; (host no more: off the settings' lines)
        BCTR,EQ RDR0
        LODA,R0 CUR
        COMI,R0 2
        BCTR,LT RDR0
        EORZ    R0
        STRA,R0 CUR
        ZBSR    *ZTEXT
RDR0:   LODA,R0 CUR
        BCTR,EQ RDR1
        COMI,R0 L_YOU
        BCTR,EQ RDR1
        FARPG   PG_SETS,E_SALL
        RETC,UN
RDR1:   DCOL    USI             ; the room, how long
        LODI,R1 0
        BSTA,UN ROWAT
        LODI,R0 SRVTBL>>8
        LODI,R1 SRVTBL&$FF
        LODI,R3 ROOM_LEN
        BSTA,UN PUTASC
        DCOL    TXTI
        LODI,R1 9
        BSTA,UN PADTO
        LODA,R0 ST+O_CHOLES
        BSTA,UN NUMLO
        LODI,R3 TXHPAR-RTXT
        BSTA,UN RPUT
        LODA,R0 ST+O_CPAR
        BSTA,UN NUMLO
        BSTA,UN PADROW
        LODI,R1 1               ; the course: its number, whose it is; the cursor
        BSTA,UN ROWAT           ;  on it if we are the host
        DCOL    TXTI
        BSTA,UN HOSTME
        BCFR,EQ RDR2
        LODA,R0 CUR
        BCTR,EQ RDR2H
RDR2:   LODI,R0 GSPACE
        BCTR,UN RDR2A
RDR2H:  DCOL    USI
        LODI,R0 '>'
RDR2A:  BSTA,UN DPUTC
        LODA,R0 ST+O_COURSE
        LODA,R1 ST+O_COURSE+1
        BSTA,UN NUMLF
        LODI,R3 TXBY-RTXT
        BSTA,UN RPUT
        LODI,R0 (ST+O_CAUTHOR)>>8
        LODI,R1 (ST+O_CAUTHOR)&$FF
        LODI,R3 AUTHOR_LEN
        BSTA,UN PUTASC
        BSTA,UN PADROW
        DCOL    TXTI
        LODI,R1 2               ; its name
        BSTA,UN ROWAT
        LODI,R0 (ST+O_CNAME)>>8
        LODI,R1 (ST+O_CNAME)&$FF
        LODI,R3 COURSE_NAME
        BSTA,UN PUTASC
        BSTA,UN PADROW
        EORZ    R0              ; the seats: ours in red
        STRA,R0 WI
RDR3:   DCOL    TXTI
        LODA,R0 WI
        COMA,R0 MYSEAT
        BCFR,EQ RDR4
        DCOL    USI
RDR4:   LODA,R1 WI
        ADDI,R1 SEATRW
        BSTA,UN ROWAT
        LODA,R0 WI
        ADDI,R0 GDIGIT+1
        BSTA,UN DPUTC
        EORZ    R0
        BSTA,UN DPUTC
        LODA,R3 WI
        LODZ    R3
        RRL,R0
        RRL,R0
        RRL,R0
        RRL,R0
        STRZ    R1
        LODA,R0 ST+O_SEATS+S_FLAGS,R1
        TMI,R0  SF_USED
        BCFR,EQ RDR5
        BSTA,UN NAMEAT
RDR5:   BSTA,UN PADROW
        LODA,R0 WI
        ADDI,R0 1
        STRA,R0 WI
        COMI,R0 SEATS
        BCFA,EQ RDR3
        DCOL    TXTI            ; ourselves: red under the cursor
        BSTA,UN HOSTME
        BCFR,EQ RDR6
        LODA,R0 CUR
        COMI,R0 L_YOU
        BCFR,EQ RDR7
RDR6:   DCOL    USI
RDR7:   LODI,R1 YOURW
        BSTA,UN ROWAT
        BSTA,UN HOSTME          ; (the host's cursor: his mark; he is seated,
        BCFR,EQ RDR8            ;  so it fits)
        LODA,R0 CUR
        COMI,R0 L_YOU
        BCFR,EQ RDR8
        LODI,R0 '>'
        BSTA,UN DPUTC
RDR8:   BSTA,UN YOUPUT
        EORZ    R0
        BSTA,UN DPUTC
        LODI,R0 '<'
        BSTA,UN DPUTC
        LODI,R0 '>'
        BSTA,UN DPUTC
        BSTA,UN PADROW
; RHELP: the last row: what we can do; who is watching, in turn with it.
RHELP:  DCOL    TXTI
        LODI,R1 12
        BSTA,UN ROWAT
        LODA,R0 ROTPH
        BCTR,EQ RHP0
        LODA,R0 WATCHW
        BCTR,EQ RHP0
        BCTR,UN RHPW
RHP0:   LODI,R3 TXHOST-RTXT
        BSTA,UN HOSTME
        BCTR,EQ RHP1
        LODI,R3 TXWAIT-RTXT
        LODA,R0 MYSEAT
        COMI,R0 SEATS
        BCTR,LT RHP1
        LODA,R0 WATCHW          ; (a spectator: who else, said above)
        BCFR,EQ RHPW
        LODI,R3 TXNONE-RTXT
RHP1:   BSTA,UN RPUT
        BCTA,UN PADROW
RHPW:   LODI,R3 TEXT_W+1        ; WATCHW: the whole row
        LODI,R1 TEXT_W
        LODI,R2 $FF
        BCTA,UN SAYPUT          ; tail call

; ROWAT: the display at row R1's first cell. Calls one down.
ROWAT:  BSTA,UN DPOS
        LODI,R2 $FF
        RETC,UN
; PADROW: spaces to the row's end (R2 $FF: a whole row).
PADROW: COMI,R2 15
        RETC,EQ
        EORZ    R0
        BSTA,UN DPUTC
        BCTR,UN PADROW
; RPUT: the string at RTXT + R3. Calls one down. Clobbers R0, R3.
RPUT:   LODA,R0 RTXT,R3
        COMI,R0 $FF
        RETC,EQ
        BSTA,UN DPUTC
        ADDI,R3 1
        BCTR,UN RPUT
; PUTASC: R3 ASCII characters at R0:R1, to a NUL. Calls one down. Clobbers
; R0, R1, R3.
PUTASC: STRA,R0 DSTRH
        STRA,R1 DSTRL
        LODZ    R3
        STRZ    R1
        LODI,R3 0
PTA1:   LODA,R0 *DSTRH,R3
        RETC,EQ
        BSTA,UN A2G
        BSTA,UN DPUTC
        ADDI,R3 1
        BDRR,R1 PTA1
        RETC,UN
; HOSTME: CC EQ if we are the host. Leaf. Clobbers R0.
HOSTME: LODA,R0 MYSEAT
        COMI,R0 SEATS
        BCFR,LT HSM1            ; (watching: not EQ)
        COMA,R0 ST+O_HOST
        RETC,UN
HSM1:   LODI,R0 1
        RETC,UN

RTXT:
TXROOM: DB      "ROOM ",$FF
TXBY:   DB      " BY ",$FF
TXHPAR: DB      "H P",$FF
TXHOST: DB      "FIRE:PLAY <>PICK",$FF
TXWAIT: DB      "WAITING FOR HOST",$FF
TXNONE: DB      $FF

; ---- a frame of it (wait_frame) ---------------------------------------------------
RTICK:  LODA,R1 PRVDIR          ; the disc as it is pushed
        EORI,R1 $FF
        LODA,R0 INDIR
        ANDZ    R1
        STRA,R0 WMV
        LODA,R0 SAID            ; new words
        BCTR,EQ RTKW
        CPUT0   SAID
        BCTR,UN RTKR
RTKW:   LODA,R0 FRML            ; the last row turns about
        ANDI,R0 $80
        COMA,R0 ROTPH
        BCTR,EQ RTKH
        CPUT    ROTPH
RTKR:   LODA,R0 CUR             ; (on the room's screen only)
        BCTR,EQ RTKR1
        COMI,R0 L_YOU
        BCFR,EQ RTKH
RTKR1:  BSTA,UN RHELP
RTKH:   BSTA,UN HOSTME
        BCTA,EQ RTK2
        LODA,R1 WMV             ; only looking: ourselves, the two screens
        TMI,R1  D_LEFT
        BCTR,EQ RTKY
        TMI,R1  D_RIGHT
        BCFR,EQ RTKS
RTKY:   LODA,R0 CUR
        BCFA,EQ RTK0
        BSTA,UN CHANGE
        BCTA,UN RTK0
RTKS:
        LODI,R0 1
        TMI,R1  D_DOWN
        BCTR,EQ RTK1
        LODI,R0 0
        TMI,R1  D_UP
        BCFA,EQ RTK0
RTK1:   COMA,R0 CUR
        BCTA,EQ RTK0
        STRA,R0 CUR
        ZBSR    *ZTEXT
        BSTA,UN RDRAW
RTK0:   EORZ    R0
        RETC,UN
RTK2:   LODA,R0 ASKED           ; the host wants the list of courses
        BCFR,EQ RTK3
        STRA,R0 CRSAT
        STRA,R0 CRSAT+1
        LODI,R0 1
        STRA,R0 ASKED
        FARPG   PG_NET,E_LIST
RTK3:   LODA,R0 PEND            ; the page we stepped onto came?
        BCTR,EQ RTK5
        LODA,R1 CRSN
        COMI,R1 $FF
        BCTR,EQ RTK5
        LODA,R0 PEND
        LODI,R2 0
        STRA,R2 PEND
        COMI,R1 0
        BCTR,EQ RTK5
        LODI,R3 0               ; stepped on: its first; back: its last
        COMI,R0 1
        BCTR,EQ RTK4
        LODZ    R1
        SUBI,R0 1
        STRZ    R3
RTK4:   BSTA,UN PICK
RTK5:   LODA,R0 EVBTN           ; FIRE: play
        BCTR,EQ RTK6
        LODI,R1 ACT_START
        LODI,R2 0
        BSTA,UN ACTQ
        SND     UI_GO
        BCTA,UN RTK0
RTK6:   LODA,R1 WMV             ; the cursor
        LODA,R2 CUR
        TMI,R1  D_UP
        BCFR,EQ RTK7
        COMI,R2 0
        BCTA,EQ RTK0
        SUBI,R2 1
        BCTR,UN RTK8
RTK7:   TMI,R1  D_DOWN
        BCFA,EQ RTK9
        COMI,R2 NLINES-1
        BCTA,EQ RTK0
        ADDI,R2 1
RTK8:   LODA,R0 CUR
        STRA,R0 WOLD
        STRA,R2 CUR
        SND     UI_TICK
        LODA,R0 WOLD            ; from a setting to a setting: their two lines
        BCTR,EQ RTK8A
        LODA,R0 CUR
        BCTR,EQ RTK8A
        COMI,R0 L_YOU
        BCTR,EQ RTK8A
        LODA,R0 WOLD
        COMI,R0 L_YOU
        BCTR,EQ RTK8A
        LODA,R0 CUR
        SUBI,R0 1
        STRA,R0 WI
        FARPG   PG_SETS,E_SLINE
        LODA,R0 WOLD
        SUBI,R0 1
        STRA,R0 WI
        FARPG   PG_SETS,E_SLINE
        BCTA,UN RTK0
RTK8A:  ZBSR    *ZTEXT          ; the other screen
        BSTA,UN RDRAW
        BCTA,UN RTK0
RTK9:   ANDI,R1 D_LEFT|D_RIGHT
        BCTA,EQ RTK0
        LODA,R0 CUR
        BCTR,EQ RTK10
        COMI,R0 L_YOU
        BCFR,EQ RTK9S
        BSTA,UN CHANGE
        BCTA,UN RTK0
RTK9S:  LODZ    R1
        STRZ    R2
        FARPG   PG_SETS,E_SCHG  ; the setting's next choice, or the one before
        BCTA,UN RTK0
RTK10:  BSTA,UN NEIGHB          ; the next course of the list, or the one before
        BCTA,UN RTK0

; PICK: course R3 (0-7) of the page held asked for. Calls two down.
PICK:   LODZ    R3
        RRL,R0
        STRA,R0 WVAL
        CPTR    AARGS
        LODA,R3 WVAL
        LODA,R0 CRSES,R3
        BSTA,UN RAMPUT1
        ADDI,R3 1
        LODA,R0 CRSES,R3
        BSTA,UN RAMPUT1
        BSTA,UN RAMPEND
        LODI,R1 ACT_COURSE
        LODI,R2 2
        BSTA,UN ACTQ
        SND     UI_TICK
        RETC,UN

; NEIGHB: the course next to ours in the list, the way the disc went (WMV),
; asked for; one on another page: that page is (PEND). Calls three down.
NEIGHB: LODA,R0 CRSN
        RETC,EQ
        COMI,R0 $FF
        RETC,EQ
        STRZ    R2              ; ours: which of the page is it
        LODI,R3 0
NGB1:   LODA,R0 CRSES,R3
        ADDI,R3 1
        COMA,R0 ST+O_COURSE
        BCFR,EQ NGB2
        LODA,R0 CRSES,R3
        COMA,R0 ST+O_COURSE+1
        BCTR,EQ NGB3
NGB2:   ADDI,R3 1
        BDRR,R2 NGB1
        LODI,R3 0               ; not on it: its first
        BCTA,UN PICK
NGB3:   RRR,R3                  ; (2 n + 1)
        ANDI,R3 $7F
        LODA,R0 WMV
        TMI,R0  D_RIGHT
        BCFR,EQ NGB5
        ADDI,R3 1               ; the next one
        LODZ    R3
        COMA,R0 CRSN
        BCTA,LT PICK
        PPSL    PSLWC           ; ... is on the next page, if there is one
        CPSL    PSLC
        LODA,R0 CRSAT
        ADDA,R0 CRSN
        STRZ    R2
        LODA,R0 CRSAT+1
        ADDI,R0 0
        CPSL    PSLWC
        COMA,R0 CRSTOT+1
        BCFR,EQ NGB4
        LODZ    R2
        COMA,R0 CRSTOT
        RETC,EQ
NGB4:   LODA,R0 CRSAT
        LODA,R1 CRSAT+1
        PPSL    PSLWC
        CPSL    PSLC
        ADDI,R0 COURSE_PAGE
        ADDI,R1 0
        CPSL    PSLWC
        LODI,R2 1
        BCTR,UN NGB7
NGB5:   SUBI,R3 1               ; the one before
        BCFA,LT PICK
        LODA,R0 CRSAT           ; ... is on the page before
        IORA,R0 CRSAT+1
        RETC,EQ
        LODA,R0 CRSAT
        LODA,R1 CRSAT+1
        PPSL    PSLWC|PSLC
        SUBI,R0 COURSE_PAGE
        SUBI,R1 0
        CPSL    PSLWC
        LODI,R2 2
NGB7:   STRA,R0 CRSAT
        STRA,R1 CRSAT+1
        STRA,R2 PEND
        FARPG   PG_NET,E_LIST
        RETC,UN
        INCLUDE "src/num.inc"
