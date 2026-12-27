; p_wrd.inc -- the two rows of words under the picture (server/internal/
; arcadia words.go is the model of every form of them), and the hole's
; screen. A row is its first cell, which turns it to characters, and 15
; letters in black on cyan.
;
;   12 PAR5 ^12MPH    the hole, its par, the wind ...
;   12 PAR5 ^12  45   ... and the shot clock, when there is one
;   1W 250 412Y TEE   our shot: the club, its carry, the way, the lie
;   PT 40F 18F &2.5   putting: the gauge's feet, the way, the fall
;   THOMAS 142Y FWY   another's shot
;   1W POWER  85%     the gauge up
;   ON THE FAIRWAY    what the last shot did, whose and how far over it
;
; The server's commentary (TALK) has the last shot's place: a line of 15 or
; fewer under the hole's row, one of 16 on both, broken at a space. Our own
; aim and gauge keep the rows; with no words, what the shot did, as before.

WCOLS   EQU     15              ; a row's letters

        BCTA,UN HUD             ; E_HUD
        BCTA,UN PWRNUM          ; E_PWR
        BCTA,UN HSCREEN         ; E_SCREEN

; HSCREEN: 26 rows of block graphics in the hole's colours, all sky, the two
; rows of words blank. Calls one down. Clobbers R0-R3.
HSCREEN: LODA,R0 FLAGS
        IORI,R0 FL_FIELD
        CPUT    FLAGS
        LODI,R0 FBGCOL
        CPUT    BGCB
        EORZ    R0              ; no sprites
        LODI,R3 8
HSC1:   STRA,R0 SPRPOS-1,R3
        BDRR,R3 HSC1
        LODI,R0 CCYNCEL
        LODI,R3 13*16
HSC2:   STRA,R0 SCR-1,R3
        STRA,R0 SCR2-1,R3
        BDRR,R3 HSC2
        LODI,R0 GTEXT
        STRA,R0 SCR2+(HEADROW-13)*16
        STRA,R0 SCR2+(WORDROW-13)*16
        LODI,R0 FGFXMOD
        STRA,R0 GFXMOD
        EORZ    R0              ; (the pot's axis: vertical, as the mux now)
        STRA,R0 AXSEL
        LODI,R0 FBGCOL
        STRA,R0 BGCOL
        LODI,R0 FVPOS
        STRA,R0 VPOS
        LODI,R0 $C0|(CMAGEN<<3)|CWHITE  ; (the ball's white)
        STRA,R0 SPRC23
        LODI,R0 $80             ; multicolour (a sound's pitch comes with it)
        STRA,R0 PITCH
        LODI,R3 16              ; the per cent sign, the dash
HSC3:   LODA,R0 PCTP-1,R3
        STRA,R0 UDC+48-1,R3
        BDRR,R3 HSC3
        EORZ    R0
        RETC,UN

; ---- the rows ---------------------------------------------------------------------
; HUD: both rows, by what is going on. Calls two down. Clobbers R0-R3,
; T0-T3.
HUD:    LODI,R0 WRDI
        STRA,R0 DCOLOR
        LODA,R0 MODE            ; a message, unless the gauge is up
        COMI,R0 P_UP
        BCTR,EQ HUD0
        COMI,R0 P_DOWN
        BCTR,EQ HUD0
        LODA,R0 PLACED          ; ...or the map
        BCTR,EQ HUDA
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_MAP
        BCTR,EQ HUD0
HUDA:   LODA,R0 LEAVEJ
        BCFR,EQ HUD0
        LODA,R0 MSGJ
        BCTR,EQ HUD0
        LODA,R0 TALK            ; no words: what the shot did
        BCTA,EQ MSGHDR
        LODA,R0 MODE            ; words, unless the rows are our shot's; ones
        COMI,R0 P_AIM           ;  too long for one row take both (the short
        BCTR,EQ HUD0            ;  ones go under the hole's: WORDS)
        LODI,R3 TEXT_W-1
        LODA,R0 TALK,R3
        BCFA,EQ TALK2
HUD0:   LODI,R1 HEADROW
        BSTA,UN DPOS
        LODI,R2 0
        LODA,R0 ST+O_HOLE       ; the hole, its par
        BSTA,UN NUMLO
        LODI,R1 4
        BSTA,UN PADTO
        LODI,R3 WPAR-WTXT
        BSTA,UN WPUT
        LODA,R0 ST+O_PAR
        BSTA,UN NUMLO
        EORZ    R0
        BSTA,UN DPUTC
        LODI,R0 $FF             ; T3: the clock ($FF: none)
        STRA,R0 T3
        LODA,R0 ST+O_SUB
        COMI,R0 SS_AIM
        BCFR,EQ HUD1
        LODA,R0 ST+O_CLOCK
        COMI,R0 100
        BCFR,LT HUD1
        STRA,R0 T3
HUD1:   LODA,R0 ST+O_WIND_MPH   ; the wind
        BCFR,EQ HUD2
        LODI,R3 WCALM-WTXT
        BSTA,UN WPUT
        BCTR,UN HUD3
HUD2:   LODA,R0 ST+O_WIND_DIR
        LODI,R1 32
        BSTA,UN ARROW
        LODI,R0 GWIND
        BSTA,UN DPUTC
        LODA,R0 ST+O_WIND_MPH
        BSTA,UN NUMLO
        LODA,R0 T3
        COMI,R0 $FF
        BCFR,EQ HUD3
        LODI,R3 WMPH-WTXT
        BSTA,UN WPUT
HUD3:   LODI,R1 16
        LODA,R0 T3
        COMI,R0 $FF
        BCTR,EQ HUD4
        LODI,R1 14
HUD4:   BSTA,UN PADTO
        LODA,R0 T3
        COMI,R0 $FF
        BCTR,EQ WORDS
        LODI,R1 2
        BSTA,UN DNUM
; the second row
WORDS:  LODI,R1 WORDROW
        BSTA,UN DPOS
        LODI,R2 0
        LODA,R0 PLACED          ; the map
        BCTR,EQ WRD1
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_MAP
        BCFR,EQ WRD1
        LODI,R3 WMAP-WTXT
        BSTA,UN WPUT
        LODI,R3 W_MAP
        BCTA,UN WRDEND
WRD1:   LODA,R0 LEAVEJ          ; a second Clear leaves
        BCTR,EQ WRD2
        LODI,R3 WLEAVE-WTXT
        BSTA,UN WPUT
        LODI,R3 W_LEAVE
        BCTA,UN WRDEND
WRD2:   LODA,R0 MODE            ; the gauge up
        COMI,R0 P_UP
        BCTR,EQ WRD3
        COMI,R0 P_DOWN
        BCFR,EQ WRD4
WRD3:   BSTA,UN CLUBN
        LODI,R3 WPOWER-WTXT
        BSTA,UN WPUT
        LODA,R0 POWER
        LODI,R1 3
        BSTA,UN DNUM
        LODI,R0 GWPCT
        BSTA,UN DPUTC
        LODI,R3 W_POWER
        BCTA,UN WRDEND
WRD4:   LODA,R0 MSGJ            ; the commentary, for a while
        BCTR,EQ WRD4A
        LODA,R0 TALK
        BCTR,EQ WRD4A
        LODA,R0 MODE
        COMI,R0 P_AIM
        BCTR,EQ WRD4A
        BSTA,UN COLON
        LODI,R3 0
        LODI,R1 WCOLS
        BSTA,UN SAYPUT
        LODI,R3 W_SAY
        BCTA,UN WRDEND
WRD4A:  LODA,R1 ST+O_SUBJECT    ; nobody's shot
        LODI,R3 W_NONE
        COMI,R1 SEATS
        BCFA,LT WRDEND
        COMA,R1 MYSEAT
        BCTR,EQ WRD6
        LODZ    R1              ; another's: his name's first 6
        RRL,R0
        RRL,R0
        RRL,R0
        RRL,R0
        STRZ    R3
        LODI,R1 6
WRD5:   LODA,R0 ST+O_SEATS+S_NAME,R3
        BSTA,UN A2G
        BSTA,UN DPUTC
        ADDI,R3 1
        BDRR,R1 WRD5
        EORZ    R0
        BSTA,UN DPUTC
        BSTA,UN DISTW
        BSTA,UN LIEW
        LODI,R3 W_OTHER
        BCTA,UN WRDEND
WRD6:   BSTA,UN CLUBN           ; ours: the club
        EORZ    R0
        BSTA,UN DPUTC
        BSTA,UN CARRYW
        EORZ    R0
        BSTA,UN DPUTC
        BSTA,UN DISTW
        LODA,R0 ST+O_UNIT       ; the green's fall, else the lie
        BCTR,EQ WRD7
        LODA,R0 ST+O_FALL_PCT
        BCTR,EQ WRD7
        BSTA,UN FALLW
        BCTR,UN WRD8
WRD7:   BSTA,UN LIEW
WRD8:   LODI,R3 W_MINE
WRDEND: STRA,R3 T0              ; blanks to the row's end
        LODI,R1 16
        BSTA,UN PADTO
        LODA,R0 T0
        CPUT    WORDSW
        RETC,UN

; TALK2: a line of 16 letters on the two rows, broken at its last space.
TALK2:  BSTR,UN COLON
        LODI,R3 TEXT_W-1
TK1:    LODA,R0 TALK,R3
        COMI,R0 $20
        BCTR,EQ TK2
        SUBI,R3 1
        BCFR,EQ TK1
        LODI,R3 WCOLS
TK2:    STRA,R3 T0
        LODI,R1 HEADROW
        BSTA,UN DPOS
        LODI,R2 0
        LODA,R1 T0
        LODI,R3 0
        BSTA,UN SAYPUT
        LODI,R1 16
        BSTA,UN PADTO
        LODI,R1 WORDROW
        BSTA,UN DPOS
        LODI,R2 0
        LODA,R3 T0
        ADDI,R3 1
        LODI,R1 WCOLS
        BSTA,UN SAYPUT
        LODI,R3 W_SAY
        BCTA,UN WRDEND
; COLON: the words' colon drawn where the green's fall goes (no putt's row
; shows with them). Leaf. Clobbers R0, R3.
COLON:  LODI,R3 8
COL1:   LODA,R0 COLART-1,R3
        STRA,R0 UDC+40-1,R3
        BDRR,R3 COL1
        RETC,UN
COLART: DB      $00,$00,$18,$18,$00,$18,$18,$00

; MSGHDR: what the last shot did: whose, how far, then what.
MSGHDR: LODI,R1 HEADROW
        BSTA,UN DPOS
        LODI,R2 0
        LODA,R3 ST+O_MSG_SEAT
        ANDI,R3 7
        BSTA,UN NAMEAT
        LODA,R0 ST+O_MSG        ; how far, but for a score
        COMI,R0 MSG_GIMME
        BCFR,LT MSH2
        LODA,R0 ST+O_MSG_VAL
        IORA,R0 ST+O_MSG_VAL+1
        BCTR,EQ MSH2
        LODI,R1 12              ; (3 places and the Y at the row's end)
        BSTA,UN PADTO
        LODA,R0 ST+O_MSG_VAL
        LODA,R1 ST+O_MSG_VAL+1
        BSTA,UN NUMR3
        LODI,R0 'Y'
        BSTA,UN DPUTC
MSH2:   LODI,R1 16
        BSTA,UN PADTO
        LODI,R1 WORDROW
        BSTA,UN DPOS
        LODI,R2 0
        LODA,R3 ST+O_MSG
        COMI,R3 CNMSG
        BCFR,LT MSH3
        LODA,R0 CMSGL,R3
        STRZ    R1
        LODA,R0 CMSGH,R3
        BSTA,UN DTXT
MSH3:   LODI,R3 W_MSG
        BCTA,UN WRDEND

; WPUT: the string at WTXT + R3. Calls one down. Clobbers R0, R3.
WPUT:   LODA,R0 WTXT,R3
        COMI,R0 $FF
        RETC,EQ
        BSTA,UN DPUTC
        ADDI,R3 1
        BCTR,UN WPUT

; STICK: R3 = the club the words are about. Leaf. Clobbers R0.
STICK:  LODA,R3 CLUB
        LODA,R0 MODE
        RETC,GT
        LODA,R3 ST+O_CLUB
        RETC,UN
; CLUBN: its name's two letters. Calls one down. Clobbers R0, R3.
CLUBN:  BSTR,UN STICK
        COMI,R3 CNCLUB
        RETC,EQ
        RETC,GT
        RRL,R3
        LODA,R0 CLBNAM,R3
        BSTA,UN DPUTC
        LODA,R0 CLBNAM+1,R3
        BCTA,UN DPUTC
; CARRYW: how far it goes at full power; the putter: the gauge's feet.
CARRYW: BSTR,UN STICK
        COMI,R3 CNCLUB-1
        BCFR,EQ CRW1
        LODA,R0 ST+O_PUTT_FT
        BCTR,EQ CRW1
        BSTA,UN NUMLO
        LODI,R0 'F'
        BCTA,UN DPUTC
CRW1:   LODA,R0 CLBYDH,R3
        STRZ    R1
        LODA,R0 CLBYDL,R3
        BCTA,UN NUMLF
; DISTW: the way to the pin, yards or feet.
DISTW:  LODA,R0 ST+O_DIST
        LODA,R1 ST+O_DIST+1
        BSTA,UN NUMLF
        LODI,R0 'Y'
        LODA,R3 ST+O_UNIT
        BCTA,EQ DPUTC
        LODI,R0 'F'
        BCTA,UN DPUTC

; LIEW: the lie, at the row's end. Calls one down.
LIEW:   LODI,R1 13
        BSTA,UN PADTO
        LODA,R1 ST+O_LIE
        COMI,R1 N_LIES
        RETC,EQ
        RETC,GT
        LODZ    R1
        RRL,R1
        ADDZ    R1
        STRZ    R3
        LODI,R1 3
LIW1:   LODA,R0 LIEN,R3
        BSTA,UN DPUTC
        ADDI,R3 1
        BDRR,R1 LIW1
        RETC,UN

; FALLW: the green's fall at the row's end: its arrow, "2.5". Calls two down.
FALLW:  LODI,R1 12
        BSTA,UN PADTO
        LODA,R0 ST+O_FALL_DIR
        LODI,R1 40
        BSTR,UN ARROW
        LODI,R0 GFALL
        BSTA,UN DPUTC
        LODA,R0 ST+O_FALL_PCT   ; tenths
        LODI,R3 0
FLW1:   COMI,R0 10
        BCTR,LT FLW2
        SUBI,R0 10
        ADDI,R3 1
        BCTR,UN FLW1
FLW2:   STRZ    R1
        LODZ    R3
        IORI,R0 GDIGIT
        BSTA,UN DPUTC
        LODI,R0 GDOT
        BSTA,UN DPUTC
        LODZ    R1
        IORI,R0 GDIGIT
        BCTA,UN DPUTC

; ARROW: the arrow for R0 sixteenths of a turn into the user glyphs at UDC +
; R1. Leaf. Clobbers R0, R1, R3; R2 kept.
ARROW:  ADDI,R0 1               ; (its eighth) x 8
        RRL,R0
        RRL,R0
        ANDI,R0 $38
        STRZ    R3
        STRA,R2 T0
        LODZ    R1
        STRZ    R2
        LODI,R1 8
ARO1:   LODA,R0 ARROWP,R3
        STRA,R0 UDC,R2
        ADDI,R3 1
        ADDI,R2 1
        BDRR,R1 ARO1
        LODA,R2 T0
        RETC,UN

; PWRNUM: the power's number alone, where the row has it. Calls two down.
PWRNUM: LODI,R0 WRDI
        STRA,R0 DCOLOR
        LODI,R1 WORDROW
        BSTA,UN DPOS
        LODI,R2 2+7
        LODA,R0 POWER
        LODI,R1 3
        BCTA,UN DNUM

        INCLUDE "src/num.inc"

WTXT:
WPAR:   DB      "PAR",$FF
WCALM:  DB      "CALM",$FF
WMPH:   DB      "MPH",$FF
WMAP:   DB      "FROM ABOVE",$FF
WLEAVE: DB      "CLEAR TO LEAVE",$FF
WPOWER: DB      " POWER ",$FF
LIEN:   DB      "TEEFWYRGHSNDGRN"
        INCLUDE "arrows.inc"
        INCLUDE "catwrd.inc"
