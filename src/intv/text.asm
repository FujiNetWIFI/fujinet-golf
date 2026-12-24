;; ===========================================================================
;; text.asm -- words onto the screen, and names out of the catalog: what
;; IntyBASIC does a letter at a time in hundreds of cycles. (screen.bas and
;; cat.bas call these.)
;; ===========================================================================

;; TXT_PUT(src, dst, n, clr): USR: the 0-ended text at src (a byte a word),
;; n letters at most, as the GROM's cards from dst (a screen address) in
;; the colours clr, in capitals. Returns how many were written.
TXT_PUT: PROC
        PSHR    R5
        MOVR    R0, R4
        MOVR    R1, R5
        CLRR    R1
        TSTR    R2
        BEQ     @@end
@@chr:  MVI@    R4, R0
        ANDI    #255, R0
        BEQ     @@end
        CMPI    #96, R0
        BNC     @@cap
        SUBI    #32, R0                 ; a small letter: its capital
@@cap:  SUBI    #32, R0
        BC      @@put
        CLRR    R0                      ; (under a space: a blank)
@@put:  SLL     R0, 2
        SLL     R0, 1
        ADDR    R3, R0
        MVO@    R0, R5
        INCR    R1
        DECR    R2
        BNEQ    @@chr
@@end:  MOVR    R1, R0
        PULR    PC
        ENDP

;; TXT_PUTN(src, dst, n, clr): the same, but exactly n cards: blanks after
;; the text's end.
TXT_PUTN: PROC
        PSHR    R5
        MOVR    R0, R4
        MOVR    R1, R5
        TSTR    R2
        BEQ     @@end
@@chr:  MVI@    R4, R0
        ANDI    #255, R0
        BNEQ    @@let
        DECR    R4                      ; its end: a blank, and the end again next time
        MVII    #32, R0
@@let:  CMPI    #96, R0
        BNC     @@cap
        SUBI    #32, R0
@@cap:  SUBI    #32, R0
        BC      @@put
        CLRR    R0
@@put:  SLL     R0, 2
        SLL     R0, 1
        ADDR    R3, R0
        MVO@    R0, R5
        DECR    R2
        BNEQ    @@chr
@@end:  PULR    PC
        ENDP

;; ROW_AT: R4 = the screen address of row R0 (R0 lost; R2 used).
ROW_AT: PROC
        SLL     R0, 2                   ; row * 20 = row * 16 + row * 4
        MOVR    R0, R2
        SLL     R0, 2
        ADDR    R2, R0
        ADDI    #$0200, R0
        MOVR    R0, R4
        JR      R5
        ENDP

;; ROW_FILL(row, word): the row's twenty cards all that word.
ROW_FILL: PROC
        PSHR    R5
        CALL    ROW_AT
        MVII    #20, R2
@@lop:  MVO@    R1, R4
        DECR    R2
        BNEQ    @@lop
        PULR    PC
        ENDP

;; ROW_BG(row, on): the row's cards on blue (on not 0) or on black, their
;; letters as they are: the cursor's bar put on a line, or taken off.
ROW_BG: PROC
        PSHR    R5
        CALL    ROW_AT
        MVII    #20, R2
@@lop:  MVI@    R4, R0
        ANDI    #$C9FF, R0              ; (no colour behind)
        TSTR    R1
        BEQ     @@put
        ADDI    #$0200, R0              ; blue
@@put:  DECR    R4
        MVO@    R0, R4
        DECR    R2
        BNEQ    @@lop
        PULR    PC
        ENDP

;; ROWS_UP(row, n): n rows from row move up a row (the row above is
;; written over; the last stays as it was).
ROWS_UP: PROC
        PSHR    R5
        MOVR    R1, R3
        CALL    ROW_AT                  ; R4: the first row to move
        MOVR    R4, R5
        SUBI    #20, R5
        SLL     R3, 2                   ; n * 20 words
        MOVR    R3, R2
        SLL     R3, 2
        ADDR    R2, R3
@@lop:  MVI@    R4, R0
        MVO@    R0, R5
        DECR    R3
        BNEQ    @@lop
        PULR    PC
        ENDP

;; ROWS_DOWN(row, n): n rows from row move down a row (the last one first,
;; so none is written over before it has moved).
ROWS_DOWN: PROC
        PSHR    R5
        MOVR    R1, R3                  ; rows left
        TSTR    R3
        BEQ     @@end
        ADDR    R1, R0
        DECR    R0                      ; the last row to move
        CALL    ROW_AT
@@row:  MOVR    R4, R5
        ADDI    #20, R5
        MVII    #20, R2
@@lop:  MVI@    R4, R0
        MVO@    R0, R5
        DECR    R2
        BNEQ    @@lop
        SUBI    #40, R4                 ; (R4 is at this row's end: the row above's start)
        DECR    R3
        BNEQ    @@row
@@end:  PULR    PC
        ENDP

;; HUD_NEW: the row being made (HUDB) blank.
HUD_NEW: PROC
        MVII    #const_HUDB, R4
        MVII    #20, R1
        CLRR    R0
@@lop:  MVO@    R0, R4
        DECR    R1
        BNEQ    @@lop
        JR      R5
        ENDP

;; HUD_PUT(row): the row made onto the screen's row, whole.
HUD_PUT: PROC
        PSHR    R5
        CALL    ROW_AT
        MOVR    R4, R5
        MVII    #const_HUDB, R4
        MVII    #20, R1
@@lop:  MVI@    R4, R0
        MVO@    R0, R5
        DECR    R1
        BNEQ    @@lop
        PULR    PC
        ENDP

;; CAT_GET: R0 = the catalog's byte R1 (two bytes a word, the first in the
;; low byte). R1 and R3 are kept; R2 and R4 used.
CAT_GET: PROC
        MOVR    R1, R2
        SLR     R2, 1
        ADDI    #const_CATALOG, R2
        MOVR    R2, R4
        MVI@    R4, R0
        MOVR    R1, R2
        ANDI    #1, R2
        BEQ     @@low
        SWAP    R0
@@low:  ANDI    #255, R0
        JR      R5
        ENDP

;; CAT_NAME(at): USR: the catalog's name at byte `at` (its length, then its
;; letters) to STXT, 0 ended, twenty letters at most. Returns its length.
CAT_NAME: PROC
        PSHR    R5
        MOVR    R0, R1
        CALL    CAT_GET
        CMPI    #21, R0
        BNC     @@len
        MVII    #20, R0
@@len:  MOVR    R0, R3                  ; letters left
        PSHR    R0
        MVII    #const_STXT, R5
        TSTR    R3
        BEQ     @@end
        INCR    R1                      ; the first letter's byte: its word
        MOVR    R1, R2
        SLR     R2, 1
        ADDI    #const_CATALOG, R2
        MOVR    R2, R4
        ANDI    #1, R1
        BEQ     @@low
        MVI@    R4, R0                  ; (it begins in a word's high byte)
        SWAP    R0
        B       @@hig
@@low:  MVI@    R4, R0                  ; a word: its low byte, then its high
        MOVR    R0, R1
        ANDI    #255, R0
        MVO@    R0, R5
        DECR    R3
        BEQ     @@end
        MOVR    R1, R0
        SWAP    R0
@@hig:  ANDI    #255, R0
        MVO@    R0, R5
        DECR    R3
        BNEQ    @@low
@@end:  CLRR    R0
        MVO@    R0, R5
        PULR    R0
        PULR    PC
        ENDP

;; CAT_SKIP(at, n): USR: the byte after the n names that begin at `at`.
CAT_SKIP: PROC
        PSHR    R5
        MOVR    R1, R3
        MOVR    R0, R1
        TSTR    R3
        BEQ     @@end
@@nam:  CALL    CAT_GET
        ADDR    R0, R1
        INCR    R1
        DECR    R3
        BNEQ    @@nam
@@end:  MOVR    R1, R0
        PULR    PC
        ENDP
