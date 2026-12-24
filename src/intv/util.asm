;; ===========================================================================
;; util.asm -- small helpers IntyBASIC is slow or clumsy at: the
;; cartridge's RAM cleared, a catalog byte (two to a word), its sums.
;; ===========================================================================

;; RAM_CLEAR: the cartridge's RAM, $8000 up to RAM_END, to 0: a reset
;; leaves it as it was, and CONFIG ran in it before us.
RAM_CLEAR: PROC
        MVII    #$8000, R4
        CLRR    R0
        MVII    #const_RAM_END - $8000, R1
@@clr:  MVO@    R0, R4
        DECR    R1
        BNEQ    @@clr
        JR      R5
        ENDP

;; CATB(k): USR: byte k of the catalog (CATALOG, two bytes a word, the
;; first in the low byte).
CATB:   PROC
        MOVR    R0, R1
        SLR     R1, 1
        ADDI    #const_CATALOG, R1
        MOVR    R1, R4
        MVI@    R4, R1
        ANDI    #1, R0
        BEQ     @@low
        SWAP    R1
@@low:  ANDI    #255, R1
        MOVR    R1, R0
        JR      R5
        ENDP

;; CATSUM(n): USR: Fletcher-16 (mod 255) of the catalog's first n bytes:
;; the first sum in the low byte, the second in the high one.
CATSUM: PROC
        PSHR    R5
        MOVR    R0, R3                  ; bytes left
        MVII    #const_CATALOG, R4
        CLRR    R1                      ; the sums
        CLRR    R2
        TSTR    R3
        BEQ     @@end
@@wrd:  MVI@    R4, R5                  ; a word: two bytes
        MOVR    R5, R0
        ANDI    #255, R0
        ADDR    R0, R1
        CMPI    #255, R1
        BNC     @@lo1
        SUBI    #255, R1
@@lo1:  ADDR    R1, R2
        CMPI    #255, R2
        BNC     @@lo2
        SUBI    #255, R2
@@lo2:  DECR    R3
        BEQ     @@end
        MOVR    R5, R0
        SWAP    R0
        ANDI    #255, R0
        ADDR    R0, R1
        CMPI    #255, R1
        BNC     @@hi1
        SUBI    #255, R1
@@hi1:  ADDR    R1, R2
        CMPI    #255, R2
        BNC     @@hi2
        SUBI    #255, R2
@@hi2:  DECR    R3
        BNEQ    @@wrd
@@end:  SWAP    R2
        ADDR    R2, R1
        MOVR    R1, R0
        PULR    PC
        ENDP
