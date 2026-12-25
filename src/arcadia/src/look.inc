; look.inc -- the colours (server/internal/arcadia; the user chose look A,
; 2026-12-25: cyan and green grounds, black and yellow inks, all fixed).
;
; The text screens are the words' under the picture, black on cyan, with
; red for the cursor and what matters: one ground and one set of four inks
; (BGCOL b3: 0 white/cyan/magenta/blue, 1 yellow/green/red/black).
LOOKBG  EQU     $08|CCYAN
I_YEL   EQU     INK0
I_GRN   EQU     INK1
I_RED   EQU     INK2
I_BLK   EQU     INK3            ; (a blank in it is written $00: DGLYPH)
TXTI    EQU     I_BLK           ; words
USI     EQU     I_RED           ; the cursor, ours, headings

; The hole (26-row block graphics, multicolour): BGCOL ink yellow, ground
; cyan (the border too); GFXMOD ink black, ground green, rows starting in
; block graphics, 26 of them. The words are black on cyan.
FBGCOL  EQU     $80|(CYELLOW<<3)|CCYAN          ; 8x8 cells
FGFXMOD EQU     $C0|(CBLACK<<3)|CGREEN          ; block graphics, 26 rows
WRDI    EQU     $80             ; the words': ink black, ground cyan
; the words' user glyphs (the other four are the sprites')
GWIND   EQU     $3C             ; the wind's arrow, the green's fall
GFALL   EQU     $3D
GWPCT   EQU     $3E             ; %  -
GWDASH  EQU     $3F
