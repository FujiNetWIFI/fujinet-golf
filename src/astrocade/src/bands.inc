; bands.inc -- the colours of the screens of words (resident: the frame
; interrupt reads them whatever page is mapped). A screen of words is all
; the right-hand registers (the boundary at 0): R0 its ground, black, and
; R1-R3 its inks, which a band (a row, TXH lines, or a run of rows) sets:
; HORCB, R3, R2, R1, L1, then the next band's scanline (TBLINE), TFRSCAN
; after the last. Inks: 3 white, 2 yellow, 1 cyan unless a table says
; otherwise.

; the kept colours: L0, L2, L3, R0 (black)
P_TEXT: DB      00H,00H,00H,00H

; the picture's first band while no picture shows: black, and no band
; after it
BLKTOP: DB      0,0,0,0,0,0,0,0,0,UNDSCAN

; plain: white, yellow, cyan on black
B_PLAIN: DB     0,07H,6FH,0D6H,0,TFRSCAN
B_MSG   EQU     B_PLAIN

; a list: the heading (row 0) yellow; the rows white, the cursor's cyan;
; the hints (rows 11-12) yellow
B_MENU: DB      0,6FH,07H,0D6H,0
        TBLINE  1*TXH
        DB      0,07H,6FH,0D6H,0
        TBLINE  11*TXH
        DB      0,6FH,07H,0D6H,0
        DB      TFRSCAN

; the title: the name (row 2) in the greens of a fairway, two lines a band;
; the rest white, yellow, cyan
TLOGO   EQU     2*TXH
B_TITLE: DB     0,07H,6FH,0D6H,0
        TBLINE  TLOGO
        DB      0,0AFH,6FH,0D6H,0
        TBLINE  TLOGO+2
        DB      0,0ADH,6FH,0D6H,0
        TBLINE  TLOGO+4
        DB      0,0ABH,6FH,0D6H,0
        TBLINE  TLOGO+6
        DB      0,07H,6FH,0D6H,0
        DB      TFRSCAN
