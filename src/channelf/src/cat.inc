; ---------------------------------------------------------------------------
; cat.inc -- the CATALOG (src/cat.c): the words and numbers the server has
; for every client: the clubs, the lies, the settings, the messages. A name
; is its length, then its letters. Resident.
;
; CATCHK walks it once it is whole and keeps where each list is (ATCLUB
; and the rest). The others store a name at DC1, which moves past it; one
; that is not there stores nothing.
; ---------------------------------------------------------------------------

; ATLIST -- DC0 = the list whose address v holds.  Clobbers A, Q.
ATLIST  MACRO v
        DCI v
        LM
        LR QU,A
        LM
        LR QL,A
        LR DC,Q
        ENDM

; ATKEEP -- v = DC0.  Clobbers A, Q; keeps DC0.
ATKEEP  MACRO v
        LR Q,DC
        DCI v
        LR A,QU
        ST
        LR A,QL
        ST
        LR DC,Q
        ENDM

; NSKIP -- DC0 past r1 names.  Leaf.  Clobbers A, r1.
NSKIP:  LR A,1
        NI 0FFH
        BZ NSKX
NSK1:   LM
        ADC
        DS 1
        BNZ NSK1
NSKX:   POP

; NSKIPN -- DC0 at a list (a count, then the names): past it.  Leaf.
;   Clobbers A, r1.
NSKIPN: LM
        LR 1,A
        JMP NSKIP

; CATCHK -- CATOK = 1 once the catalog is all here and its sums are the
;   STATE's; its lists found.  Clobbers A, r0-r5, Q, DCs.
CATCHK: ENTER
        LDB CATOK
        NI 0FFH
        BNZ CTKX
        DCI CATN                ; its length is the state's
        LM
        LR 2,A
        LM
        LR 3,A
        DCI ST+O_CAT_LEN
        LM
        XS 2
        BNZ CTKX
        LM
        XS 3
        BNZ CTKX
        CLR                     ; the sums, over r3:r2 bytes
        LR 0,A
        LR 1,A
        DCI CATBUF
CTK2:   LR A,0
        AM
        LNK
        CI 0FEH
        BC CTK3
        AI 1
CTK3:   LR 0,A
        AS 1
        LNK
        CI 0FEH
        BC CTK4
        AI 1
CTK4:   LR 1,A
        LR A,2                  ; r3:r2 -= 1
        AI 0FFH
        LR 2,A
        BC CTK5
        DS 3
CTK5:   LR A,2
        NI 0FFH
        BNZ CTK2
        LR A,3
        NI 0FFH
        BNZ CTK2
        DCI ST+O_CAT_SUM
        LM
        XS 0
        BNZ CTKX
        LM
        XS 1
        BZ CTK6
CTKX:   LEAVE
CTK6:   DCI CATBUF+1            ; the clubs: a count, then carry16 and a name each
        ATKEEP ATCLUB
        LM
        LR 1,A
CTK7:   LM
        LM
        LM
        ADC
        DS 1
        BNZ CTK7
        ATKEEP ATLIES
        PI NSKIPN
        PI NSKIPN               ; (the bots' tiers: nothing here says them)
        ATKEEP ATSETS
        LM                      ; the settings: a label, then a list each
        LR 2,A
CTK8:   LM
        ADC
        PI NSKIPN
        DS 2
        BNZ CTK8
        ATKEEP ATMSGS
        LIS 1
        STB CATOK
        LEAVE

; CNAME -- the name at DC0 stored at DC1.  Leaf.  Clobbers A, r1; DC0 = what
;   follows the letters stored.
CNAME:  LM
        LR 1,A
        NI 0FFH
        BZ CNM9
CNM1:   LM
        XDC
        ST
        XDC
        DS 1
        BNZ CNM1
CNM9:   XDC
        POP

; CATNTH -- name r1 of the list at DC0 stored at DC1; DC0 = after it.
CATNTH: ENTER
        LM
        LR 0,A                  ; there are more than r1?
        LR A,1
        COM
        AS 0
        BC CTN1
        XDC
        LEAVE
CTN1:   PI NSKIP
        PI CNAME
        LEAVE

; CLUBAT -- DC0 = club r1's record: its carry (LE), its name.  Leaf.
;   Clobbers A, r1, Q.
CLUBAT: ATLIST ATCLUB
        LM
        LR A,1
        NI 0FFH
        BZ CLAX
CLA1:   LM
        LM
        LM
        ADC
        DS 1
        BNZ CLA1
CLAX:   POP

; CLUBNM -- club r1's name stored at DC0, which moves past it.
CLUBNM: ENTER
        XDC
        PI CLUBAT
        LM
        LM
        PI CNAME
        LEAVE

; LIENM -- lie r1's name stored at DC0; MSGNM -- message r1's.
LIENM:  ENTER
        XDC
        ATLIST ATLIES
        PI CATNTH
        LEAVE
MSGNM:  ENTER
        XDC
        ATLIST ATMSGS
        PI CATNTH
        LEAVE

; SETAT -- DC0 = setting r1: its label, then its choices.
;   Clobbers A, r1, r2, Q.
SETAT:  ENTER
        ATLIST ATSETS
        LM
        LR A,1
        LR 2,A
        NI 0FFH
        BZ STA9
STA1:   LM
        ADC
        PI NSKIPN
        DS 2
        BNZ STA1
STA9:   LEAVE

; SETNM -- setting r1's label stored at DC0.
SETNM:  ENTER
        XDC
        PI SETAT
        PI CNAME
        LEAVE

; SETVAL -- setting r1's choice r3 stored at DC0.
SETVAL: ENTER
        XDC
        PI SETAT
        LM
        ADC
        LR A,3
        LR 1,A
        PI CATNTH
        LEAVE

; SETCNT -- r0 = how many choices setting r1 has.
SETCNT: ENTER
        PI SETAT
        LM
        ADC
        LM
        LR 0,A
        LEAVE
