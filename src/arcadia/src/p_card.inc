; p_card.inc -- the scorecard (src/room.c card_draw): between holes, at the
; end, and over the hole (CARDUP). Its first page is how it stands, then the
; round's holes six a page; the disc turns them.
;
;   STANDINGS     1/4   HOLE 1 2 3 4 5 6
;   (commentary)        PAR  4 4 3 5 4 4
;            THRU PAR   (commentary)
;   THOM        3  +1   THOM 4 5 3 . . .
;   BOT PAR     3   E   BOT  4 4 3 . . .
;   YOU: PLAYING ^v     YOU: PLAYING ^v
;   FIRE:GO ON       <>  FIRE:GO ON    <>
;
; Up or down stands up to watch, or sits down.
;
; Ours is in red on the first page, and so is a score under its hole's par
; on the others; who leads has a mark on the first page.

        BCTA,UN CENTER          ; E_ENTER
        BCTA,UN CDRAW           ; E_STATE
        BCTA,UN CTICK           ; E_TICK

CARDPER EQU     6               ; holes a page
CARDNAM EQU     4               ;  after this much of a name
SEATRW  EQU     3               ; the first seat's row

CENTER: ZBSR    *ZTEXT
        EORZ    R0
        STRA,R0 CPAGE
        STRA,R0 CSENT
        LODA,R0 ST+O_PHASE
        COMI,R0 PH_OVER
        BCFR,EQ CDRAW
        SND     UI_TURN

; CDRAW: the page, each row to its end. Calls three down.
CDRAW:  LODI,R1 0
        BSTA,UN CROWAT
        DCOL    USI
        LODA,R0 CPAGE
        BCFA,EQ CHOLES
        LODI,R3 TCNOW-CTXTS     ; how it stands
        LODA,R0 ST+O_PHASE
        COMI,R0 PH_OVER
        BCFR,EQ CDR1
        LODI,R3 TCFIN-CTXTS
CDR1:   BSTA,UN CPUTS
        BSTA,UN CPAGNO
        DCOL    TXTI
        LODI,R1 2
        BSTA,UN CROWAT
        LODI,R3 TCHEAD-CTXTS
        BSTA,UN CPUTS
        LODI,R1 1
        BSTA,UN CSAY
        EORZ    R0              ; the most holes any has played, the best score of
        STRA,R0 CFULL           ;  those who have
        LODI,R0 $FF
        STRA,R0 CBEST
        LODI,R3 0
CDR2:   LODA,R0 ST+O_SEATS+S_FLAGS,R3
        TMI,R0  SF_USED
        BCFR,EQ CDR4
        LODA,R0 ST+O_SEATS+S_TO_PAR,R3
        ADDI,R0 $80             ; (so that less is less)
        STRZ    R1
        LODA,R0 ST+O_SEATS+S_THRU,R3
        COMA,R0 CFULL
        BCTR,LT CDR4
        BCTR,GT CDR3
        LODZ    R1
        COMA,R0 CBEST
        BCFR,LT CDR4
        LODA,R0 CFULL
CDR3:   STRA,R0 CFULL
        STRA,R1 CBEST
CDR4:   ADDI,R3 SEAT_REC
        COMI,R3 SEATS*SEAT_REC
        BCFR,EQ CDR2
        LODI,R0 SEATRW          ; who plays
        STRA,R0 CROW
        EORZ    R0
        STRA,R0 CSEATX
CDR5:   BSTA,UN CSEATF
        BCFA,EQ CDR9
        LODA,R1 CROW
        BSTA,UN CROWAT
        DCOL    TXTI
        LODA,R0 CSEATX
        COMA,R0 MYSEAT
        BCFR,EQ CDR6
        DCOL    USI
CDR6:   LODA,R3 CSEATX
        BSTA,UN NAMEAT
        BSTA,UN CSEATR          ; the leader's mark
        LODA,R0 ST+O_SEATS+S_THRU,R3
        BCTR,EQ CDR7
        COMA,R0 CFULL
        BCFR,EQ CDR7
        LODA,R0 ST+O_SEATS+S_TO_PAR,R3
        ADDI,R0 $80
        COMA,R0 CBEST
        BCFR,EQ CDR7
        LODI,R0 '<'
        BCTR,UN CDR8
CDR7:   EORZ    R0
CDR8:   BSTA,UN DPUTC
        LODA,R0 ST+O_SEATS+S_THRU,R3
        LODI,R1 2
        BSTA,UN DNUM
        BSTA,UN CSEATR
        LODA,R0 ST+O_SEATS+S_TO_PAR,R3
        BSTA,UN TOPAR
        LODA,R0 CROW
        ADDI,R0 1
        STRA,R0 CROW
CDR9:   LODA,R0 CSEATX
        ADDI,R0 1
        STRA,R0 CSEATX
        COMI,R0 SEATS
        BCFA,EQ CDR5
        BCTA,UN CHELP

; TOPAR: R0 (signed) against par in the row's last five cells: "    E",
; "   +3", "  -12". Calls two down.
TOPAR:  STRA,R0 CTMP
        LODI,R3 '+'
        LODA,R0 CTMP
        BCFR,EQ TPR1
        LODI,R1 15
        BSTA,UN PADTO
        LODI,R0 'E'
        BCTA,UN DPUTC
TPR1:   BCFR,LT TPR2
        EORI,R0 $FF
        ADDI,R0 1
        STRA,R0 CTMP
        LODI,R3 '-'
TPR2:   LODI,R1 14              ; the sign's place, by its digits
        LODA,R0 CTMP
        COMI,R0 10
        BCTR,LT TPR3
        LODI,R1 13
        COMI,R0 100
        BCTR,LT TPR3
        LODI,R1 12
TPR3:   BSTA,UN PADTO
        LODZ    R3
        BSTA,UN DPUTC
        LODA,R0 CTMP
        BCTA,UN NUMLO

; ---- six of the holes ----------------------------------------------------------------
CHOLES: LODI,R3 TCHOLE-CTXTS
        BSTA,UN CPUTS
        BSTA,UN CHBEG
CHO1:   BSTA,UN CHOLE           ; their numbers (R3)
        BCFR,LT CHO2
        LODZ    R3
        ADDI,R0 1
        LODI,R1 2
        BSTA,UN DNUM
CHO2:   BSTA,UN CHNEXT
        BCFR,EQ CHO1
        BSTA,UN CPADRW
        DCOL    TXTI
        LODI,R1 1               ; their pars
        BSTA,UN CROWAT
        LODI,R3 TCPAR-CTXTS
        BSTA,UN CPUTS
        BSTA,UN CHBEG
CHO3:   BSTA,UN CHOLE
        BCFR,LT CHO4
        LODA,R0 ST+O_CARD_PAR,R3
        LODI,R1 2
        BSTA,UN DNUM
CHO4:   BSTA,UN CHNEXT
        BCFR,EQ CHO3
        BSTA,UN CPADRW
        LODI,R1 2
        BSTA,UN CSAY
        LODI,R0 SEATRW          ; who plays
        STRA,R0 CROW
        EORZ    R0
        STRA,R0 CSEATX
CHO5:   BSTA,UN CSEATF
        BCFA,EQ CHO12
        LODA,R1 CROW
        BSTA,UN CROWAT
        DCOL    TXTI
        BSTA,UN CSEATR          ; the name's first four
        LODI,R1 CARDNAM
CHO6:   LODA,R0 ST+O_SEATS+S_NAME,R3
        BSTA,UN A2G
        BSTA,UN DPUTC
        ADDI,R3 1
        BDRR,R1 CHO6
        BSTA,UN CHBEG
CHO7:   DCOL    TXTI
        BSTA,UN CHOLE
        BCFR,LT CHO11
        LODA,R0 ST+O_CARD_PAR,R3 ; its par
        STRA,R0 CTMP
        LODA,R0 CSEATX          ; the strokes: ST+O_CARD + 18 seat + hole
        RRL,R0
        STRZ    R1
        RRL,R0
        RRL,R0
        RRL,R0
        ADDZ    R1
        ADDZ    R3
        STRZ    R3
        LODA,R0 ST+O_CARD,R3
        BCFR,EQ CHO8
        EORZ    R0              ; not played
        BSTA,UN DPUTC
        LODI,R0 '.'
        BSTA,UN DPUTC
        BCTR,UN CHO11
CHO8:   COMA,R0 CTMP
        BCFR,LT CHO9
        STRZ    R3
        DCOL    USI
        LODZ    R3
CHO9:   LODI,R1 2
        BSTA,UN DNUM
CHO11:  BSTA,UN CHNEXT
        BCFA,EQ CHO7
        BSTA,UN CPADRW
        LODA,R0 CROW
        ADDI,R0 1
        STRA,R0 CROW
CHO12:  LODA,R0 CSEATX
        ADDI,R0 1
        STRA,R0 CSEATX
        COMI,R0 SEATS
        BCFA,EQ CHO5

; CHELP: the last two rows: ourselves, what FIRE and the disc do.
CHELP:  DCOL    TXTI
        LODI,R1 11
        BSTA,UN CROWAT
        BSTA,UN YOUPUT
        EORZ    R0
        BSTA,UN DPUTC
        LODI,R0 GUD
        BSTA,UN DPUTC
        BSTA,UN CPADRW
        LODI,R1 12
        BSTA,UN CROWAT
        LODI,R3 TCBACK-CTXTS
        LODA,R0 CARDUP
        BCFR,EQ CHP1
        LODI,R3 TCWAIT-CTXTS
        LODA,R0 CSENT
        BCFR,EQ CHP1
        LODA,R0 MYSEAT
        COMI,R0 SEATS
        BCFR,LT CHP1
        LODI,R3 TCGOON-CTXTS
CHP1:   BSTA,UN CPUTS
        LODI,R1 14
        BSTA,UN PADTO
        LODI,R0 '<'
        BSTA,UN DPUTC
        LODI,R0 '>'
        BCTA,UN DPUTC

; CSAY: the commentary on row R1, the whole row. Calls three down.
CSAY:   BSTA,UN CROWAT
        DCOL    TXTI
        LODI,R3 0
        LODI,R1 TEXT_W
        BCTA,UN SAYPUT          ; tail call
; CHBEG: the page's holes begun; CHNEXT: the next, CC EQ past the last.
; Leaves. Clobber R0.
CHBEG:  EORZ    R0
        STRA,R0 CHOLX
        RETC,UN
CHNEXT: LODA,R0 CHOLX
        ADDI,R0 1
        STRA,R0 CHOLX
        COMI,R0 CARDPER
        RETC,UN
; CHOLE: R3 = the round's hole that is hole CHOLX of the page; CC LT if it
; has one. Leaf. Clobbers R0.
CHOLE:  LODA,R0 CPAGE           ; 6 (page - 1) + hole
        SUBI,R0 1
        RRL,R0
        STRZ    R3
        RRL,R0
        ADDZ    R3
        ADDA,R0 CHOLX
        STRZ    R3
        COMA,R3 ST+O_ROUND_OF
        RETC,UN
; CSEATR: R3 = seat CSEATX's record. CSEATF: the same, CC EQ if it is taken.
; Leaves. Clobber R0.
CSEATR: LODA,R0 CSEATX
        RRL,R0
        RRL,R0
        RRL,R0
        RRL,R0
        STRZ    R3
        RETC,UN
CSEATF: LODA,R0 CSEATX
        RRL,R0
        RRL,R0
        RRL,R0
        RRL,R0
        STRZ    R3
        LODA,R0 ST+O_SEATS+S_FLAGS,R3
        TMI,R0  SF_USED
        RETC,UN
; CPAGNO: "1/4" at the row's end. Calls one down.
CPAGNO: LODI,R1 13
        BSTA,UN PADTO
        LODI,R0 GDIGIT+1
        BSTA,UN DPUTC
        LODI,R0 '/'
        BSTA,UN DPUTC
        BSTR,UN CPAGES
        ADDI,R0 GDIGIT+1
        BCTA,UN DPUTC
; CPAGES: R0 = the pages of holes. Leaf. Clobbers R3.
CPAGES: LODA,R0 ST+O_ROUND_OF
        LODI,R3 0
CPG1:   ADDI,R3 1
        COMI,R0 CARDPER+1
        BCTR,LT CPG2
        SUBI,R0 CARDPER
        BCTR,UN CPG1
CPG2:   LODZ    R3
        RETC,UN
CROWAT: BSTA,UN DPOS
        LODI,R2 $FF
        RETC,UN
CPADRW: COMI,R2 15
        RETC,EQ
        EORZ    R0
        BSTA,UN DPUTC
        BCTR,UN CPADRW
CPUTS:  LODA,R0 CTXTS,R3
        COMI,R0 $FF
        RETC,EQ
        BSTA,UN DPUTC
        ADDI,R3 1
        BCTR,UN CPUTS

CTXTS:
TCNOW:  DB      "STANDINGS",$FF
TCFIN:  DB      "FINAL SCORE",$FF
TCHEAD: DB      "       THRU  PAR",$FF
TCHOLE: DB      "HOLE",$FF
TCPAR:  DB      "PAR ",$FF
TCBACK: DB      "FIRE:BACK",$FF
TCGOON: DB      "FIRE:GO ON",$FF
TCWAIT: DB      "PLEASE WAIT",$FF

; ---- a frame of it (card_frame): R0 = 1: over the hole, and 0 or FIRE takes it off -------
CTICK:  LODA,R0 CARDUP
        BCTR,EQ CTK1
        LODA,R0 EVBTN
        BCFR,EQ CTK0
        LODA,R0 EVKEY
        COMI,R0 KEY_CARD
        BCFR,EQ CTK1
CTK0:   LODI,R0 1
        RETC,UN
CTK1:   LODA,R0 SAID            ; new words
        BCTR,EQ CTK1A
        CPUT0   SAID
        BSTA,UN CDRAW
CTK1A:  LODA,R1 PRVDIR          ; the disc: up, down: ourselves
        EORI,R1 $FF
        LODA,R0 INDIR
        ANDZ    R1
        STRZ    R1
        ANDI,R1 D_UP|D_DOWN
        BCTR,EQ CTK1B
        STRA,R0 CTMP
        BSTA,UN CHANGE
        LODA,R0 CTMP
CTK1B:  TMI,R0  D_RIGHT         ;  left, right: the other pages
        BCFR,EQ CTK2
        BSTA,UN CPAGES
        STRZ    R1
        LODA,R0 CPAGE
        ADDI,R0 1
        COMZ    R1
        BCFR,GT CTK4            ; (past the last: the first again)
        EORZ    R0
        BCTR,UN CTK4
CTK2:   TMI,R0  D_LEFT
        BCFR,EQ CTK5
        LODA,R0 CPAGE
        BCTR,EQ CTK5
        SUBI,R0 1
CTK4:   STRA,R0 CPAGE
        ZBSR    *ZTEXT
        SND     UI_TICK
        BSTA,UN CDRAW
CTK5:   LODA,R0 CARDUP          ; FIRE: seen
        BCFR,EQ CTK9
        IF      TEST
        LODA,R0 FLAGS           ; (the rigs: seen for us)
        TMI,R0  FL_AUTO
        BCTR,EQ CTK6
        ENDIF
        LODA,R0 EVBTN
        BCTR,EQ CTK9
CTK6:   LODA,R0 CSENT
        BCFR,EQ CTK9
        LODA,R0 MYSEAT
        COMI,R0 SEATS
        BCFR,LT CTK9
        LODI,R0 1
        STRA,R0 CSENT
        LODI,R1 ACT_DONE
        LODI,R2 0
        BSTA,UN ACTQ
        SND     UI_SELECT
        BSTA,UN CHELP
CTK9:   EORZ    R0
        RETC,UN
        INCLUDE "src/num.inc"
