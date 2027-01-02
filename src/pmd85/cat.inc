; cat.inc -- the CATALOG: the words and numbers the server has for every
; client (the clubs, the lies, the settings; server/internal/game/catalog.go
; has its layout: a name is its length, then its letters). src/cat.c's part.
;
; CATCHK finds its lists once it is all here; no screen is drawn before.

C_CLUBS EQU     CATP            ; where each list's count is
C_LIES  EQU     CATP+2
C_TIERS EQU     CATP+4
C_SETS  EQU     CATP+6
C_MSGS  EQU     CATP+8

; CATCHK: CATOK = 1 if all of it is here. Clobbers everything.
CATCHK: LD      HL,(CATLEN)
        LD      A,H
        OR      L
        RET     Z
        EX      DE,HL
        LD      HL,(ST+O_CAT_LEN)
        CALL    CMPHD
        RET     NZ
        LD      HL,CATALOG+1    ; (after its version)
        LD      (C_CLUBS),HL
        LD      B,(HL)
        INC     HL
        LD      D,0
CK1:    INC     HL              ; (what a club carries)
        INC     HL
        LD      E,(HL)
        INC     HL
        ADD     HL,DE
        DEC     B
        JP      NZ,CK1
        LD      (C_LIES),HL
        LD      B,(HL)
        INC     HL
        CALL    CNSKIP
        LD      (C_TIERS),HL
        LD      B,(HL)
        INC     HL
        CALL    CNSKIP
        LD      (C_SETS),HL
        LD      C,(HL)
        INC     HL
CK2:    CALL    SETSKP
        DEC     C
        JP      NZ,CK2
        LD      (C_MSGS),HL
        LD      A,1
        LD      (CATOK),A
        RET

; CNSKIP: HL past B names. SETSKP: past a setting (its label, its count, its
; choices). Clobber A, B, DE.
SETSKP: LD      B,1
        CALL    CNSKIP
        LD      B,(HL)
        INC     HL
CNSKIP: LD      A,B
        OR      A
        RET     Z
        LD      D,0
CNS1:   LD      E,(HL)
        INC     HL
        ADD     HL,DE
        DEC     B
        JP      NZ,CNS1
        RET

; All of these give HL, the place of a name (for PRNM), and keep BC and DE:
; CATCLB club A's, CATLIE lie A's, CATLBL setting A's label, CATVAL the
; setting B's choice A. What there is not has no letters.
CATCLB: CALL    CLUBAT
        INC     HL
        INC     HL
        RET
CATLIE: LD      HL,(C_LIES)
CNTH:   CP      (HL)            ; name A of the list at HL
        JP      NC,CNONE
        INC     HL
        PUSH    BC
        PUSH    DE
        LD      B,A
        CALL    CNSKIP
        POP     DE
        POP     BC
        RET
CNONE:  LD      HL,CNUL
        RET
CATVAL: PUSH    AF
        LD      A,B
        CALL    SETVAL
        POP     AF
        JP      CNTH
CATLBL: LD      HL,(C_SETS)
        CP      (HL)
        JP      NC,CNONE
        INC     HL
        OR      A
        RET     Z
        PUSH    BC
        PUSH    DE
        LD      C,A
CLB1:   CALL    SETSKP
        DEC     C
        JP      NZ,CLB1
        POP     DE
        POP     BC
        RET
; SETVAL: HL = where setting A's choices are counted.
SETVAL: CALL    CATLBL
        LD      A,(HL)
        INC     HL
        JP      ADDHA
; CATCNT: A = how many choices setting A has. CATNCL: how many clubs there are.
CATCNT: CALL    SETVAL
        LD      A,(HL)
        RET
CATNCL: LD      HL,(C_CLUBS)
        LD      A,(HL)
        RET
; CARRY: HL = what club A carries, yards.
CARRY:  CALL    CLUBAT
        JP      WORDAT
CLUBAT: LD      HL,(C_CLUBS)
        CP      (HL)
        JP      NC,CNONE
        INC     HL
        OR      A
        RET     Z
        PUSH    BC
        PUSH    DE
        LD      B,A
        LD      D,0
CLA1:   INC     HL
        INC     HL
        LD      E,(HL)
        INC     HL
        ADD     HL,DE
        DEC     B
        JP      NZ,CLA1
        POP     DE
        POP     BC
        RET
CNUL:   DB      0,0,0

; PRNM: the name at HL (its length first) at D, E in style C; E goes on.
; Keeps BC, D.
PRNM:   LD      A,(HL)
        INC     HL
        OR      A
        RET     Z
        PUSH    BC
        LD      B,A
PNM1:   LD      A,(HL)
        INC     HL
        CALL    PUTC
        DEC     B
        JP      NZ,PNM1
        POP     BC
        RET

        SECTION bss_user
CATOK:  DEFS    1
        SECTION code_user
