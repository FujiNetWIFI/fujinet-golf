; p_sets.inc -- the waiting room's settings: a line each, its label and, at
; the row's end, its choice; the cursor's in red with a mark (the host's).

        BCTA,UN SALL            ; E_SALL
        BCTA,UN SLINE           ; E_SLINE
        BCTA,UN SCHG            ; E_SCHG

SETROW  EQU     2               ; the first's row

; SALL: the screen of them. Calls three down.
SALL:   DCOL    USI
        DAT     0,0
        TXTAT   TXSETS
        EORZ    R0
        STRA,R0 WI
SAL1:   BSTA,UN SLINE
        LODA,R0 WI
        ADDI,R0 1
        STRA,R0 WI
        COMI,R0 N_SETTINGS
        BCFR,EQ SAL1
        DCOL    TXTI
        DAT     12,0
        LODA,R0 MYSEAT
        COMI,R0 SEATS
        BCFR,LT SAL2
        COMA,R0 ST+O_HOST
        BCFR,EQ SAL2
        TXTAT   TXSHLP
        RETC,UN
SAL2:   TXTAT   TXSLOOK
        RETC,UN

TXSETS: DB      "SETTINGS",$FF
TXSHLP: DB      "FIRE:PLAY <>PICK",$FF
TXSLOOK: DB     "THE HOST PICKS",$FF

; SLINE: line WI. Calls two down. Clobbers R0-R3, WVAL.
SLINE:  DCOL    TXTI
        LODI,R0 GSPACE
        STRA,R0 WVAL            ; the mark
        LODA,R0 MYSEAT
        COMI,R0 SEATS
        BCFR,LT SLN1
        COMA,R0 ST+O_HOST
        BCFR,EQ SLN1
        LODA,R0 CUR
        SUBI,R0 1
        COMA,R0 WI
        BCFR,EQ SLN1
        DCOL    USI
        LODI,R0 '>'
        STRA,R0 WVAL
SLN1:   LODA,R1 WI
        ADDI,R1 SETROW
        BSTA,UN DPOS
        LODI,R2 $FF
        LODA,R3 WI              ; its label
        LODA,R0 CSETL,R3
        STRZ    R1
        LODA,R0 CSETH,R3
        BSTA,UN DTXT
        LODA,R3 WI              ; its choice's words: ST+O_SET+WI strings on
        LODA,R0 CSCHL,R3
        STRA,R0 DSTRL
        LODA,R0 CSCHH,R3
        STRA,R0 DSTRH
        LODA,R0 ST+O_SET,R3
        STRZ    R1
        LODI,R3 0
        COMI,R1 0
        BCTR,EQ SLN3
SLN2:   LODA,R0 *DSTRH,R3
        ADDI,R3 1
        COMI,R0 $FF
        BCFR,EQ SLN2
        BDRR,R1 SLN2
SLN3:   LODZ    R3              ; its length
        STRZ    R1
SLN4:   LODA,R0 *DSTRH,R1
        ADDI,R1 1
        COMI,R0 $FF
        BCFR,EQ SLN4
        LODZ    R1              ; (n + 1): from column 16 - n, the mark before it
        SUBZ    R3
        STRZ    R1
        LODI,R0 16
        SUBZ    R1
        STRZ    R1
        BSTA,UN PADTO
        LODA,R0 WVAL
        BSTA,UN DPUTC
SLN5:   LODA,R0 *DSTRH,R3
        COMI,R0 $FF
        RETC,EQ
        BSTA,UN DPUTC
        ADDI,R3 1
        BCTR,UN SLN5

; SCHG: the chosen one's next choice (R2 D_RIGHT), or the one before; round
; at the ends. Calls two down.
SCHG:   LODA,R3 CUR
        SUBI,R3 1
        STRA,R3 WVAL
        LODA,R0 ST+O_SET,R3
        STRZ    R1
        LODA,R0 CSETN,R3
        TMI,R2  D_RIGHT
        BCFR,EQ SCH1
        ADDI,R1 1
        COMZ    R1
        BCTR,GT SCH3
        LODI,R1 0
        BCTR,UN SCH3
SCH1:   COMI,R1 0
        BCFR,EQ SCH2
        STRZ    R1
SCH2:   SUBI,R1 1
SCH3:   STRA,R1 WI
        CPTR    AARGS
        LODA,R0 WVAL
        BSTA,UN RAMPUT1
        LODA,R0 WI
        BSTA,UN RAMPUT1
        BSTA,UN RAMPEND
        LODI,R1 ACT_SET
        LODI,R2 2
        BSTA,UN ACTQ
        SND     UI_TICK
        RETC,UN
        INCLUDE "catset.inc"
