;
; a78.inc -- FujiNet Golf on the Atari 7800 (the FujiNet cartridge): the
; chips and the memory map (golf-a78.cfg; a78.h is the C side's copy).
;
; MARIA only: never the TIA (a store to $00-$1F rewrites INPTCTRL, which the
; cartridge keeps unlocked). The sound is the cartridge's POKEY at $0450.
;
; The picture: MARIA's 160B, 160x144 in 18 zones of 8 lines, 80 bytes a
; line. Zone z is in block PICPG + 8 (z / 3), from byte 80 (z % 3); its line
; r (0 the top) on page block + 7 - r (MARIA counts OFFSET down): $4000-
; $6FFF. The 16 bytes each page has left ($F0-$FF) hold the swing gauge,
; three bytes a line: its zone n in block PICPG + 8 (n / 5), from byte
; $F0 + 3 (n % 5).
;
; The console's RAM: $1800-$1FFF the zones' lists (two sets, a78tab.s's
; slot_lo and slot_hi), $2200-$25FF a text screen's characters, $2600-$27FF
; the picture's rows of words, both six rows of 40 a page.
;
BACKGRND = $20
WSYNC    = $24
MSTAT    = $28          ; bit 7: vertical blank
DPPH     = $2C
DPPL     = $30
CHARBASE = $34
OFFSET   = $38
CTRL     = $3C
P0C1     = $21          ; palette n's color c: $20 + 4n + c
P0C2     = $22

BANKSEL  = $8000

CT_TEXT  = $4B          ; DMA on, border BACKGRND, 320A/C, 1-byte characters
CT_PIC   = $48          ; DMA on, border BACKGRND, 160A/B
CT_OFF   = $7F          ; DMA off

PICPG    = $40          ; the picture's first page
FONTPG   = $80          ; the font (REPL: every bank), CHARBASE
ARTPG    = $F0          ; the art, between two holes (H8): $E8, $F8
NZONES   = 18
NLINES   = 144
NBYTES   = 80
NTROWS   = 24           ; a text screen's rows
SLOT_HDR = 13           ; the picture's own three headers in a zone's list
HUD_PAPER = $82         ; row 0's, under white (tables.go's rowInk)
