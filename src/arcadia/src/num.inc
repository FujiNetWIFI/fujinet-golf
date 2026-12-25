; num.inc -- numbers at the next cells, for the pages that write them.
; NUMLO: R0 in decimal from the next cell on, no wider than it is. NUMLF:
; R1:R0 (0-999). NUMR3: the same in three places. Calls two down. Clobbers
; R0, R1, R3, T1, T2.
NUMLO:  LODI,R1 0
NUMLF:  LODI,R3 0
        BCTR,UN NUM1
NUMR3:  LODI,R3 1
NUM1:   STRA,R0 T1
        STRA,R3 T2              ; (1: its leading places are spaces)
        LODI,R3 0               ; hundreds
NUM2:   COMI,R1 0
        BCFR,EQ NUM3
        LODA,R0 T1
        COMI,R0 100
        BCTR,LT NUM4
NUM3:   LODA,R0 T1
        COMI,R0 100
        BCFR,LT NUM3A
        SUBI,R1 1
NUM3A:  SUBI,R0 100
        STRA,R0 T1
        ADDI,R3 1
        BCTR,UN NUM2
NUM4:   LODA,R0 T1
        COMI,R3 0
        BCTR,EQ NUM5
        LODZ    R3              ; over 99: its hundreds, then two places
        IORI,R0 GDIGIT
        BSTA,UN DPUTC
        LODA,R0 T1
        LODI,R1 10
        LODI,R3 1               ; (a 0 shows)
        STRA,R0 NUMV
        BSTA,UN DNPL
        BCTA,UN DNU3
NUM5:   LODA,R3 T2
        BCTR,EQ NUM6
        LODI,R1 3
        BCTA,UN DNUM
NUM6:   LODI,R1 1
        COMI,R0 10
        BCTA,LT DNUM
        LODI,R1 2
        BCTA,UN DNUM
