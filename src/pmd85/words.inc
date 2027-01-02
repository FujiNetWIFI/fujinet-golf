; words.inc -- letters on the screen, 48 a row, six dots by eight lines each.
;
; A place is D, its row, and E, its column; C is a style: a pair of
; attributes in WORDS (the hues of this colour mode). Rows 0-25 are a screen
; of words; rows 28-31 are those about a shot, 28 over the picture and three
; under it (HUDTAB's lines).
;
; What letter is where is kept, in the bytes of video RAM that do not show
; (16 to a line: a row's eight lines hold its letters and their styles). A
; letter that is there already is not drawn: a screen is simply written again
; whole whenever something on it may have changed. CLRSCR clears them too.

ROWS_T  EQU     26
TEXT_Y  EQU     2               ; (a screen of words begins so many rows down)
R_TOP   EQU     28              ; the words about a shot
R_WHO   EQU     29
R_CLUB  EQU     30
R_HELP  EQU     31

ST_HEAD EQU     0               ; the styles (tables.go: hues): the rows of words,
ST_HI   EQU     1
ST_DIM  EQU     2
ST_TEXT EQU     3
ST_SEAT EQU     8               ;  and the seats', four of them

; PUTC: letter A at D, E in style C; E goes on. Keeps BC, D, HL.
PUTC:   PUSH    HL
        PUSH    BC
        PUSH    DE
        CP      'a'             ; (small letters as capitals)
        JP      C,PC0
        SUB     20H
PC0:    SUB     20H
        LD      B,A             ; B: the letter as it is kept (a space is 0)
        LD      A,E
        CP      48
        JP      NC,PC9
        AND     30H             ; where it is kept: its style a page on
        ADD     A,A
        ADD     A,A
        LD      L,A
        LD      A,E
        AND     0FH
        OR      30H
        OR      L
        LD      L,A
        LD      A,D
        CP      R_TOP
        JP      NC,PC1
        ADD     A,TEXT_Y
PC1:    ADD     A,A
        ADD     A,VRAM/256
        LD      H,A
        LD      A,(HL)
        CP      B
        JP      NZ,PC2
        OR      A
        JP      Z,PC9           ; (a space has no colour)
        INC     H
        LD      A,(HL)
        DEC     H
        CP      C
        JP      Z,PC9
PC2:    LD      (HL),B
        INC     H
        LD      (HL),C
        DEC     H
        LD      A,D             ; where it shows
        CP      R_TOP
        JP      NC,PC3
        LD      D,H             ; (the row's first line: E is the byte in it)
        JP      PC4
PC3:    LD      HL,HUDTAB-R_TOP
        ADD     A,L
        LD      L,A
        JP      NC,PC3A
        INC     H
PC3A:   LD      A,(HL)          ; its line, times 64
        RRCA
        RRCA
        LD      H,A
        AND     0C0H
        OR      E
        LD      E,A
        LD      A,H
        AND     3FH
        OR      VRAM/256
        LD      D,A
PC4:    LD      A,C             ; its attributes: the even line's, the odd line's
        ADD     A,A
        ADD     A,WORDS&0FFH
        LD      L,A
        LD      A,WORDS/256
        ADC     A,0
        LD      H,A
        LD      A,(HL)
        LD      (PCA1+1),A
        INC     HL
        LD      A,(HL)
        LD      (PCA2+1),A
        LD      A,B             ; its eight lines
        ADD     A,4             ; (the font is from 1CH)
        LD      L,A
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      BC,FONT
        ADD     HL,BC
        LD      C,4
PC5:    LD      A,(HL)
PCA1:   OR      0
        LD      (DE),A
        INC     HL
        LD      A,E
        ADD     A,64            ; (the odd line is in the same page)
        LD      E,A
        LD      A,(HL)
PCA2:   OR      0
        LD      (DE),A
        INC     HL
        LD      A,E
        ADD     A,64
        LD      E,A
        LD      A,D
        ADC     A,0
        LD      D,A
        DEC     C
        JP      NZ,PC5
        CALL    pmd_tick
PC9:    POP     DE
        POP     BC
        POP     HL
        INC     E
        RET
HUDTAB: DB      HUD_Y0,HUD_Y1,HUD_Y2,HUD_Y3

; SPR: the string at HL (0 ends it) at D, E; E goes on, HL is after its 0.
SPR:    LD      A,(HL)
        INC     HL
        OR      A
        RET     Z
        CALL    PUTC
        JP      SPR
; SPRN: the same, but B letters at the most.
SPRN:   LD      A,(HL)
        INC     HL
        OR      A
        RET     Z
        CALL    PUTC
        DEC     B
        JP      NZ,SPRN
        RET
; TABTO: blanks up to column A. ROWEND: to the row's end.
ROWEND: CALL    pmd_tick
        LD      A,48
TABTO:  CP      E
        RET     Z
        RET     C
        PUSH    AF
        LD      A,' '
        CALL    PUTC
        POP     AF
        JP      TABTO
; ROW: the string at HL is row D, from its first column. CLRROW: nothing is.
ROW:    LD      E,0
        CALL    SPR
        JP      ROWEND
CLRROW: LD      E,0
        JP      ROWEND
; CENTRE: the string at HL in the middle of row D, and nothing else there.
CENTRE: PUSH    HL
        LD      E,48
CEN1:   LD      A,(HL)
        INC     HL
        OR      A
        JP      Z,CEN2
        DEC     E
        JP      CEN1
CEN2:   LD      A,E
        OR      A
        RRA
        POP     HL
        LD      E,0
        CALL    TABTO
        CALL    SPR
        JP      ROWEND

; NPR8: A in decimal at D, E, no zeros before it; NPR: HL. Keep BC, D.
NPR8:   LD      L,A
        LD      H,0
NPR:    PUSH    BC
        LD      B,C             ; (the style waits in B)
        XOR     A
        LD      (NPSEEN),A
        PUSH    DE
        LD      DE,-10000
        CALL    NPDIG
        LD      DE,-1000
        CALL    NPDIG
        LD      DE,-100
        CALL    NPDIG
        LD      DE,-10
        CALL    NPDIG
        POP     DE
        LD      A,L
        ADD     A,'0'
        LD      C,B
        CALL    PUTC
        POP     BC
        RET
; (the DE the caller's place is in is under the return address)
NPDIG:  LD      C,'0'-1
NPD1:   INC     C
        ADD     HL,DE
        JP      C,NPD1
        LD      A,E             ; (one too many: back)
        CPL
        LD      E,A
        LD      A,D
        CPL
        LD      D,A
        INC     DE
        ADD     HL,DE
        LD      A,(NPSEEN)
        OR      C
        CP      '0'
        RET     Z               ; (a zero, and nothing before it)
        LD      (NPSEEN),A
        LD      A,C
        POP     DE              ; the return address
        EX      (SP),HL         ; HL: the place, the number on the stack
        EX      DE,HL           ; DE: the place, HL: the return address
        LD      C,B
        CALL    PUTC
        EX      DE,HL
        EX      (SP),HL         ; the place back, the number again
        PUSH    DE
        RET
; NPR2: A (0-99) in two places.
NPR2:   CP      10
        JP      NC,NPR8
        PUSH    AF
        LD      A,' '
        CALL    PUTC
        POP     AF
        JP      NPR8
; NPR3: A in three.
NPR3:   CP      100
        JP      NC,NPR8
        PUSH    AF
        LD      A,' '
        CALL    PUTC
        POP     AF
        JP      NPR2

        SECTION bss_user
NPSEEN: DEFS    1
        SECTION code_user
