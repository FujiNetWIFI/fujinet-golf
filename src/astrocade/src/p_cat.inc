; p_cat.inc -- the CATALOG (src/cat.c's part): the clubs, the lies, the
; bots' tiers, the settings and the messages, in this ROM (cat.inc, from
; `golfd -catalog` by tools/astro/mkcat.py: a name is its length, then its
; letters). The STATE names its length and sum: main.inc holds ours to it.
; A page cannot read another's bytes, so a name asked for is copied into
; WORK, NUL-ended.

        JP      CSTR            ; E_CSTR: a name into WORK: B the list (CL_*), C
                                ;  its number (D: the setting, for a choice);
                                ;  A = its length (0: none)
        JP      CNUMB           ; E_CNUM: B 0 the clubs' count (A), 1 club C's
                                ;  carry (HL), 2 setting C's choices (A)

CSTR:   XOR     A
        LD      (WORK),A
        LD      A,B
        OR      A
        JR      Z,CSCLUB
        DEC     A
        LD      HL,CATALOG+AT_LIES
        JR      Z,CSNTH
        DEC     A
        LD      HL,CATALOG+AT_TIERS
        JR      Z,CSNTH
        DEC     A
        LD      HL,CATALOG+AT_MSGS
        JR      Z,CSNTH
        DEC     A
        JR      Z,CSLBL
        LD      A,D             ; a setting's choice
        CP      NSETS
        JR      NC,CSNONE
        PUSH    BC
        CALL    SETAT
        POP     BC
        LD      E,(HL)          ; past its label: the choices' count, the names
        LD      D,0
        INC     HL
        ADD     HL,DE
        JR      CSNTH
CSLBL:  LD      A,C             ; a setting's label
        CP      NSETS
        JR      NC,CSNONE
        CALL    SETAT
        JR      CSEMIT
CSCLUB: LD      A,C
        LD      HL,CATALOG+AT_CLUBS
        CP      (HL)
        JR      NC,CSNONE
        CALL    CLUBAT
        INC     HL
        INC     HL
        JR      CSEMIT
; name C of the list at HL (its count first)
CSNTH:  LD      A,C
        CP      (HL)
        JR      NC,CSNONE
        INC     HL
        LD      B,A
        CALL    CNSKIP
; the name at HL into WORK
CSEMIT: LD      A,(HL)
        INC     HL
        CP      20              ; (never so long: WORK's first half)
        JR      C,CSE1
        LD      A,19
CSE1:   LD      DE,WORK
        OR      A
        JR      Z,CSE2
        LD      C,A
        LD      B,0
        PUSH    AF
        LDIR
        POP     AF
CSE2:   EX      DE,HL
        LD      (HL),0
        RET
CSNONE: XOR     A
        RET

CNUMB:  LD      A,B
        OR      A
        JR      NZ,CNM1
        LD      A,(CATALOG+AT_CLUBS)
        RET
CNM1:   DEC     A
        JR      NZ,CNM2
        LD      A,C             ; a club's carry (0: none such)
        LD      HL,CATALOG+AT_CLUBS
        CP      (HL)
        LD      HL,0
        RET     NC
        CALL    CLUBAT
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        RET
CNM2:   LD      A,C             ; a setting's choices
        CP      NSETS
        JR      NC,CSNONE
        CALL    SETAT
        LD      E,(HL)
        LD      D,0
        INC     HL
        ADD     HL,DE
        LD      A,(HL)
        RET

; CNSKIP: HL past B names. Clobbers A, DE.
CNSKIP: LD      A,B
        OR      A
        RET     Z
CNS1:   LD      E,(HL)
        LD      D,0
        INC     HL
        ADD     HL,DE
        DJNZ    CNS1
        RET
; CLUBAT: HL = club A's entry (its carry16, then its name). Clobbers A, B, DE.
CLUBAT: LD      HL,CATALOG+AT_CLUBS+1
        OR      A
        RET     Z
        LD      B,A
CLA1:   INC     HL
        INC     HL
        LD      E,(HL)
        LD      D,0
        INC     HL
        ADD     HL,DE
        DJNZ    CLA1
        RET
; SETAT: HL = setting A's entry (its label, its count, its choices).
SETAT:  LD      HL,CATALOG+AT_SETS+1
        OR      A
        RET     Z
        LD      C,A
STA1:   LD      E,(HL)          ; past the label
        LD      D,0
        INC     HL
        ADD     HL,DE
        LD      B,(HL)          ; ...and its choices
        INC     HL
        CALL    CNSKIP
        DEC     C
        JR      NZ,STA1
        RET

        INCLUDE "cat.inc"
