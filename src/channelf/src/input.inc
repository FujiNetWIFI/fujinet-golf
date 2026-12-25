; ---------------------------------------------------------------------------
; input.inc -- the right hand controller and the console buttons
; (FujiBarrage's src/channelf input.inc, after M.U.L.E.'s clients/channelf).
;
; Read through the video's own ports: write 0 to ports 0 and 1 (port 0 bit 6
; must be clear for the controllers to answer), read, complement: a 1 is a
; press. Port 1 is the right controller: right $01, left $02, back $04,
; forward $08, twist $10/$20, pull up $40, push down $80. Port 0 (low
; nibble) is the console's buttons by their labels: 1 TIME $01, 2 MODE $02,
; 3 HOLD $04, 4 START $08 (MAME's names for 2 and 3 are the other way
; round). A scan writes 0 to ports 0 and 1, so it never runs inside a
; drawing.
;
;   stick       INPDIR (held), INPRS (newly held this pass): IN_*
;   push down   EVBTN: a push this pass
;   twist       INTWS: held, bit 4 counterclockwise, bit 5 clockwise
;   pull up     KEY_MAP: the map, and back; rub out (the name)
;   START       KEY_CARD: the scorecard, and back; done
;   MODE        KEY_LEAVE: back, or out of the room
;   HOLD        KEY_HOLD: nothing yet
;   TIME        sound off and on
; ---------------------------------------------------------------------------

IN_DOWN  EQU 1
IN_RIGHT EQU 2
IN_UP    EQU 4
IN_LEFT  EQU 8
TW_LEFT  EQU 10H
TW_RIGHT EQU 20H

KEY_NONE  EQU 0
KEY_MAP   EQU 1
KEY_CARD  EQU 2
KEY_LEAVE EQU 3
KEY_HOLD  EQU 4

; INPOLL -- every pass.  Clobbers A, r0-r3, DC0.
INPOLL: ENTER
        CLR
        OUTS 0
        OUTS 1
        INS 1
        COM
        LR 1,A                  ; the controller, 1 = pressed
        INS 0
        COM
        NI 00FH
        LR 0,A                  ; the console's buttons
        LR A,1                  ; the stick, in IN_* bits: right and left ...
        NI 003H
        DCI INPMAP
        ADC
        LM
        LR 3,A
        LR A,1                  ; ... back and forward
        NI 00CH
        SR 1
        SR 1
        DCI INPMAP+4
        ADC
        LM
        AS 3
        LR 3,A
        DCI INPDIR              ; what is newly held
        LM
        COM
        NS 3
        STB INPRS
        LR A,3
        STB INPDIR
        LR A,1
        NI TW_LEFT+TW_RIGHT
        STB INTWS
        DCI INPREV              ; pull and push, newly
        LM
        COM
        NS 1
        LR 3,A
        LR A,1
        STB INPREV
        LR A,3
        NI 080H
        STB EVBTN
        LDB INPREV0             ; the console's buttons, newly
        COM
        NS 0
        LR 2,A
        LR A,0
        STB INPREV0
        LR A,3                  ; one key a pass
        NI 040H
        LIS KEY_MAP
        BNZ INPK
        LR A,2
        NI 008H
        LIS KEY_CARD
        BNZ INPK
        LR A,2
        NI 002H
        LIS KEY_LEAVE
        BNZ INPK
        LR A,2
        NI 004H
        LIS KEY_HOLD
        BNZ INPK
        LR A,2
        NI 001H
        BZ INPK0
        PI SNDTMUT              ; TIME: sound on and off
INPK0:  CLR
INPK:   STB EVKEY
        LEAVE

INPMAP: DB 0, IN_RIGHT, IN_LEFT, 0
        DB 0, IN_DOWN, IN_UP, 0
