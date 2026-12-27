; gs.inc -- where the IIgs's assembly keeps its own (engine.s, gslow.s,
; snd.s). Bank 0's page GDP is the engine's direct page, and how the C
; hands it what to do (gs.h has the same offsets).

GDP     = $2000                 ; bank 0: the engine's direct page
PALBUF  = $2100                 ; bank 0: a scene's palettes, being made (512)
; ...the same, from the direct page (dp,x with a 16-bit x goes past it)
PALOFF  = PALBUF - GDP

; bank 1, under the screen
LINETAB = $1100                 ; each picture line's palette (168)
SKYTAB  = $1200                 ; each picture line's two pixels of sky (168)
ROWBUF  = $1300                 ; the row's runs as they came (320)
ROW_MAX = 320
KEPT    = $1440                 ; the scene as it came
KEEP    = $2000 - KEPT
; the screen (bank 1's writes go to bank $E1 as well: the shadow)
SCREEN  = $2000
SCB     = $9D00
PALS    = $9E00

PICH    = 168
LINE_B  = 160
MAPSKY  = $80

; ---- the direct page: what the C hands over ----
PT      = $00                   ; an address in bank 0
PN      = $02
PX      = $04
PY      = $06
PW      = $08
PH      = $0A
PV      = $0C
PK      = $0E
PI      = $10
PJ      = $12
PS      = $14                   ; the golfer: where what is under him is kept
PC      = $16                   ; ...the rows of him above the picture
PA      = $18                   ; ...1: he begins on a byte's second pixel
PB      = $1A                   ; ...his first byte across the screen (signed)
; ...and what it reads
DRAW    = $1C                   ; 0: the picture is not on the screen: only decode
VBLS    = $1E                   ; blanks counted while drawing (a byte)
WHOLE   = $20                   ; the scene is all here
LOST    = $22                   ; it was longer than KEEP
KN      = $24                   ; bytes of it kept
SKYIS   = $26                   ; the sky's palettes on the screen (0, 3, MAPSKY)
ROW     = $28                   ; rows whole
; the decoder
VS      = $2A
GOT     = $2C
INK     = $2E
COLX    = $30
LINEAD  = $32
RLEN    = $34
RBAD    = $36
RDONE   = $38
CLS     = $3A
LEN     = $3C
ROWP    = $3E
HDR     = $40                   ; the scene's header (17: view_hdr)
SRC     = $52                   ; 24 bits
CNT     = $56
POS     = $58
SKYW    = $5A
JV      = $5C
T0      = $5E
T1      = $60
T2      = $62
T3      = $64
BM      = $66
HOR     = $68
SKY     = $6A
STEPS   = $6C
ROWS    = $6E
ACC     = $70
LEVEL   = $72
IDX     = $74
NUM     = $76                   ; 32 bits
DEN     = $7A
PART    = $7C
MUL1    = $7E
GR      = $80                   ; a row of the golfer: 21 bytes
MUL2    = $98
OUTC    = $9A
AGAIN   = $9C
RPOS    = $9E
PAPW    = $A0                   ; a letter's: its paper; its paper to its ink, to its shadow
DINK    = $A2
DSHD    = $A4
SET0    = $A6                   ; the three for a letter, and for an inverse one
SET1    = $AC
GX      = $B2
ABOVE   = $B4
BITS    = $B6
SHD     = $B8
CELL    = $BA
YAT     = $BC
ROWI    = $BE
CTAB    = $C0
RUNS    = $C2
NLEN    = $C4
TOTAL   = $C6
