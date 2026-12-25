; ---------------------------------------------------------------------------
; disp.inc -- the words and the palettes (FujiBarrage's src/channelf
; disp.inc). Resident.
;
; The words are the 3x5 font (font.inc: $20 to $5F, then the arrows, two
; cells each and the gap between them) in 4x6 cells, 24 columns, on 11 rows: 0-8 a
; screen of words, 9 and 10 the two under the picture. TXS shadows every
; cell (code, ink): a cell drawn again writes only the pixels whose value
; changes between the old letter and the new. Rows 7-8 lie over 9 and 10: a
; screen of words clears those first (DCLS), and the picture's clears 0-8.
;
; A screen row's palette is its columns 125 and 126 (bit 1 of each); PALS
; shadows them and PALSET writes only the columns that change.
; ---------------------------------------------------------------------------

; NOPs after a strobe: PALSET from column 125's to 126's OUTS 1 is 70.
PADP    EQU ((SETTLE-70+3)/4)*(SETTLE>70)
; TXCH from a pixel's strobe to the next's OUTS 1: 96 at the least.
PADT    EQU ((SETTLE-96+3)/4)*(SETTLE>96)

; ---------------------------------------------------------------------------
; DINIT -- the screen cleared (the BIOS: value 0, palette 0 on every row),
;   the shadows to match, no picture, VM_WORDS.
; ---------------------------------------------------------------------------
DINIT:  ENTER
        CLR
        LR 3,A
        PI BCLRSCR
        DCI PALS                ; palette 0 everywhere
        LI 64
        LR 0,A
DIN1:   CLR
        ST
        DS 0
        BNZ DIN1
        DCI TXS                 ; every cell a blank
        LI (NTROWS*TCOLS+255)>>8
        LR 1,A
        LI (NTROWS*TCOLS)&0FFH
        LR 0,A
DIN2:   LI ' '
        ST
        LI CV1
        ST
        DS 0
        BNZ DIN2
        DS 1
        BNZ DIN2
        CLR
        STB VMODE
        LR 1,A
        PI VBLANK
        LEAVE

; ---------------------------------------------------------------------------
; PALSET -- screen rows r0 .. r1 (inclusive, 0-63) in palette r2 (0-3):
;   only the palette columns that change are written.  Leaf.
;   Clobbers A, r0, r3-r8, DC0.
; ---------------------------------------------------------------------------
PALSET: DCI SNDB
        LM
        LR 8,A
PLS1:   LR A,0                  ; the row's palette now
        DCI PALS
        ADC
        LM
        XS 2
        BZ PLS4                 ; the same
        LR 3,A                  ; the bits that change
        LI 0FFH
        ADC
        LR A,2
        ST                      ; PALS = it
        LR A,0                  ; r5 = port 5: tone | ~row
        COM
        NI 03FH
        AS 8
        LR 5,A
        LR A,3                  ; column 125: bit 0
        NI 1
        BZ PLS2
        LR A,2
        NI 1
        LI CV0
        BZ PLS1A
        LI CV2
PLS1A:  OUTS 1
        LI (~PALCOL)&0FFH
        OUTS 4
        LR A,5
        OUTS 5
        LI 060H
        OUTS 0
        LI 050H
        OUTS 0
        NOPS PADP               ; (the settle: column 126 may be next)
PLS2:   LR A,3                  ; column 126: bit 1
        NI 2
        BZ PLS4
        LR A,2
        NI 2
        LI CV0
        BZ PLS2A
        LI CV2
PLS2A:  OUTS 1
        LI (~(PALCOL+1))&0FFH
        OUTS 4
        LR A,5
        OUTS 5
        LI 060H
        OUTS 0
        LI 050H
        OUTS 0
PLS4:   LR A,0
        XS 1
        BZ PLSX
        LR A,0
        INC
        LR 0,A
        BR PLS1
PLSX:   POP

; ---------------------------------------------------------------------------
; Text.
;
; TXCH -- the character r0 in TXINK at text cell (TXX, TXY); TXX moves on.
;   Only the pixels that change are written.  Clobbers A, r0-r8, H, Q, DCs.
; TXSTR -- the string at DC0 (NUL ends it) from (TXX, TXY).
; TXCLR -- text rows r0 .. r1 blank.
; TXAT -- TXX = r0, TXY = r1, TXINK = r2.  Leaf.
; ---------------------------------------------------------------------------
TXAT:   LR A,0
        STB TXX
        LR A,1
        STB TXY
        LR A,2
        STB TXINK
        POP

TXSTR:  ENTER
TXS1:   LM
        LR 0,A
        NI 0FFH
        BZ TXSX
        LR Q,DC
        LR A,QU                 ; (TXCH spends Q: the pointer lives in RAM)
        STB TXPTR
        LR A,QL
        STB TXPTR+1
        PI TXCH
        DCI TXPTR
        LM
        LR QU,A
        LM
        LR QL,A
        LR DC,Q
        BR TXS1
TXSX:   LEAVE

TXCLR:  ENTER
        LR A,0
        STB GT
        LR A,1
        STB GT+1
TXC1:   CLR
        STB TXX
        LDB GT
        STB TXY
TXC2:   LI ' '
        LR 0,A
        PI TXCH
        LDB TXX
        CI TCOLS-1
        BC TXC2
        LDB GT
        LR 0,A
        LDB GT+1
        XS 0
        BZ TXCX
        LR A,0
        INC
        STB GT
        BR TXC1
TXCX:   LEAVE

; each text row's cells in TXS
TXROWS: DW TXS, TXS+48, TXS+96, TXS+144, TXS+192, TXS+240, TXS+288, TXS+336
        DW TXS+384, TXS+432, TXS+480
; the screen line of each text row's top
TROWY:  DB TY0, TY0+6, TY0+12, TY0+18, TY0+24, TY0+30, TY0+36, TY0+42, TY0+48
        DB HUDY0, HUDY1

TXCH:   LDB TXX                 ; past the row's last column: nothing
        CI TCOLS-1
        BC TXCH0
        INC
        STB TXX
        POP
TXCH0:  LR A,0                  ; no such letter: a blank
        CI 020H+FNTCNT-1
        BNC TXH0
        CI ' '-1
        BNC TXH0A
TXH0:   LI ' '
TXH0A:  LR 0,A                  ; r0 = the new code
        LDB TXINK
        LR 1,A                  ; r1 = the new ink
        LDB TXX                 ; the cell: TXROWS[TXY] + 2 col
        SL 1
        LR 2,A
        LDB TXY
        SL 1
        DCI TXROWS
        ADC
        LM
        LR QU,A
        LM
        LR QL,A
        LR DC,Q
        LR A,2
        ADC
        LR Q,DC                 ; Q = the cell
        LM
        LR 3,A                  ; r3 = the old code
        LM
        LR 4,A                  ; r4 = the old ink
        LR A,3
        XS 0
        BNZ TXH1
        LR A,4
        XS 1
        BNZ TXH1
        JMP TXHNX               ; nothing changes
TXH1:   LR DC,Q                 ; the shadow = the new cell
        LR A,0
        ST
        LR A,1
        ST
        ; the pixels: x0 = TX0 + 4 TXX, y0 = TROWY[TXY]
        LDB TXX
        SL 1
        SL 1
        AI TX0
        STB DS0                 ; x0
        LDB TXY
        DCI TROWY
        ADC
        LM
        STB DS0+1               ; y0 (the row we're on)
        LR A,3                  ; H = the old glyph's row 0 (FNTR0 + code - $20)
        AI -32
        DCI FNTR0
        ADC                     ; (0-79: ADC's signed range is enough)
        LR H,DC
        LR A,0                  ; Q = the new one's
        AI -32
        DCI FNTR0
        ADC
        LR Q,DC
        LIS 5
        STB DS0+2               ; rows left
TXH2:   LR DC,H                 ; the old row's bits; the next row FNTCNT on
        LM
        LR 5,A                  ; r5 = old bits
        LI FNTCNT-1
        ADC
        LR H,DC
        LR DC,Q                 ; the new row's
        LM
        LR 6,A                  ; r6 = new bits
        LI FNTCNT-1
        ADC
        LR Q,DC
        LR A,4                  ; the inks the same: what differs is the bits
        XS 1
        LR A,5
        BNZ TXH3
        XS 6
        BR TXH4
TXH3:   LR 7,A                  ; inks differ: every pixel lit in either
        LR A,6
        COM
        NS 7                    ; old & ~new ...
        AS 6                    ; ... + new = old | new
TXH4:   LR 7,A                  ; r7 = the pixels to write (bit 3 = the left)
        NI 0FFH
        BZ TXH9
        DCI SNDB
        LM
        LR 8,A
        LDB DS0+1               ; port 5: tone | ~y
        COM
        NI 03FH
        AS 8
        LR 8,A
        LDB DS0                 ; r2 = ~x of the left pixel
        COM
        LR 2,A
        LIS 8                   ; bit 3 (the left) to 0
        LR 5,A
TXH5:   LR A,7
        NS 5
        BZ TXH7
        LR A,6                  ; lit in the new: the ink, else 0
        NS 5
        LR A,1
        BNZ TXH6
        LI CV0
TXH6:   OUTS 1
        LR A,2
        OUTS 4
        LR A,8
        OUTS 5
        LI 060H
        OUTS 0
        LI 050H
        OUTS 0
        NOPS PADT               ; (the settle)
TXH7:   DS 2                    ; the next column (~x - 1)
        LR A,5
        SR 1
        LR 5,A
        NI 0FFH
        BNZ TXH5
TXH9:   LDB DS0+1               ; the next row
        INC
        STB DS0+1
        DECB DS0+2
        BZ TXHNX
        JMP TXH2
TXHNX:  LDB TXX
        INC
        STB TXX
        POP

; ---------------------------------------------------------------------------
; DCLS -- a clear screen for words: the picture off, every cell blank, every
;   row on palette r0 (0: white on black).
; ---------------------------------------------------------------------------
DCLS:   ENTER
        LR A,0
        STB DS0+12
        PI FHIDE
        CLR
        LR 0,A
        LI NTROWS-1
        LR 1,A
        PI TXCLR
        CLR
        LR 0,A
        LI 63
        LR 1,A
        LDB DS0+12
        LR 2,A
        PI PALSET
        LEAVE

; TXCENT -- the string at DC0 centred on text row r1 in ink r2.
TXCENT: ENTER
        LR Q,DC
        CLR
        LR 0,A
TXCE1:  LM                      ; its length
        NI 0FFH
        BZ TXCE2
        LR A,0
        INC
        LR 0,A
        BR TXCE1
TXCE2:  LR A,0                  ; TXX = (24 - length) / 2
        COM
        INC
        AI TCOLS
        SR 1
        LR 0,A
        PI TXAT
        LR DC,Q
        PI TXSTR
        LEAVE

; WPAL -- the row of words r1 (9 or 10) on palette r2: its six lines, and
;   the last row's also the two under it, which some televisions show.
;   Leaves by PALSET.  Clobbers A, r0, r1, r3-r8, DC0.
WPAL:   LR A,1
        CI HROW0
        BNZ WPAL1
        LI HUDY0-1
        LR 0,A
        LI HUDY1-2
        LR 1,A
        JMP PALSET
WPAL1:  LI HUDY1-1
        LR 0,A
        LI 63
        LR 1,A
        JMP PALSET

; BAND -- the row of words r1 of a screen of words (0-8) on palette r2: its
;   letters' five lines, one over them and one under.  Leaves by PALSET.
;   Clobbers A, r0, r1, r3-r8, DC0.
BAND:   LR A,1
        DCI TROWY
        ADC
        LM
        AI -1
        LR 0,A
        AI 6
        LR 1,A
        JMP PALSET
