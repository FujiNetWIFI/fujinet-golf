; p_thg.inc -- what stands on the picture: the pin, the golfer, the aim mark
; (server/internal/arcadia things.go is the model; things.inc its tables).
; Sprites: 0 the golfer's shirt, 1 the flag, both 16 lines high; 2 the
; mark, 3 the ball, 8 high. A sprite's Y is 229 less its line on the
; picture, its X its dot + 43 (BLKX).
; PX+0-5 are this page's: the flight's (p_scr.inc) are the rest.

        BCTA,UN TPIN            ; E_PIN
        BCTA,UN TGOLF           ; E_GOLF
        BCTA,UN TAIM            ; E_AIM

; TAIMOFF: the third sprite off (E_AIMOFF). Calls one down. Clobbers R0-R3.
TAIMOFF: LODA,R0 AIMON
        RETC,EQ
        EORZ    R0
        STRA,R0 SPRPOS+4
        CPUT    AIMON
        RETC,UN

YTOP    EQU     256-27          ; a sprite's Y on the picture's first line
SPRUDC  EQU     UDC

; ---- the aim mark ----------------------------------------------------------------
; TAIM: at R2 quarter blocks along the scene's aim row: over it, pointing
; down; putting, under it, pointing up. Calls one down. Clobbers R0-R3, PX.
TAIM:   COMI,R2 4*FIELD_W
        BCFR,LT TAIMOFF
        LODA,R0 AIMX,R2
        STRA,R0 SPRPOS+5
        LODI,R3 SN_AIMROW
        LODA,R0 *PVHDR,R3
        RRL,R0
        RRL,R0
        ANDI,R0 $FC
        STRZ    R1              ; its row's line
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_PUTT
        BCTR,EQ TAI2
        LODZ    R1              ; a view: AIMOVR lines over it
        SUBI,R0 AIMOVR
        COMI,R1 AIMOVR
        BCFR,LT TAI1
        EORZ    R0
TAI1:   LODI,R3 8+8
        BCTR,UN TAI3
TAI2:   LODZ    R1
        ADDI,R0 AIMOFF
        LODI,R3 16+8
TAI3:   STRZ    R1
        LODI,R0 YTOP
        SUBZ    R1
        STRA,R0 SPRPOS+4
        LODA,R0 AIMON
        COMI,R0 MK_AIM
        RETC,EQ
        LODI,R2 8               ; its picture, its colour
TAI4:   LODA,R0 MARKP-1,R3
        STRA,R0 SPRUDC+16-1,R2
        SUBI,R3 1
        BDRR,R2 TAI4
        LODI,R0 $C0|(CMAGEN<<3)|CWHITE
        STRA,R0 SPRC23
        LODI,R0 MK_AIM
        CPUT    AIMON
        RETC,UN

; ---- the pin ---------------------------------------------------------------------
PNCOL   EQU     PX
PNROW   EQU     PX+1
PNTALL  EQU     PX+2
; TPIN: the pin, R2 rows high (0: none), its foot where the scene has it: the
; flag and four rows of its pole a sprite, the rest yellow blocks. Calls one
; down. Clobbers R0-R3, PX.
TPIN:   STRA,R2 PNTALL
        COMI,R2 0
        BCTA,EQ TPNOFF
        LODI,R3 SN_PINX+1
        LODA,R0 *PVHDR,R3
        BCFA,EQ TPNOFF
        LODI,R3 SN_PINX
        LODA,R0 *PVHDR,R3
        COMI,R0 FIELD_W
        BCFA,LT TPNOFF
        STRA,R0 PNCOL
        STRZ    R3
        LODA,R0 BLKX,R3
        STRA,R0 SPRPOS+3
        LODI,R3 SN_PINY
        LODA,R0 *PVHDR,R3
        STRA,R0 PNROW
        LODI,R0 YTOP-4          ; Y = 229 - 4 (row - tall + 1)
        LODA,R1 PNROW
        BCTR,EQ TPN2
TPN1:   SUBI,R0 4
        BDRR,R1 TPN1
TPN2:   LODA,R1 PNTALL
TPN3:   ADDI,R0 4
        BDRR,R1 TPN3
        STRA,R0 SPRPOS+2
        LODA,R0 PNTALL          ; its picture, by its height
        COMI,R0 FLAGR
        BCFR,GT TPN4
        LODI,R0 FLAGR
TPN4:   RRL,R0
        RRL,R0
        RRL,R0
        STRZ    R3
        LODI,R2 8
TPN5:   LODA,R0 FLAGP-1,R3
        STRA,R0 SPRUDC+8-1,R2
        SUBI,R3 1
        BDRR,R2 TPN5
        LODA,R1 ST+O_SUBJECT    ; red (and the shirt's colour: write only)
        ANDI,R1 7
        LODA,R0 SEATT,R1
        STRA,R0 SPRC01
TPN6:   LODA,R0 PNTALL          ; the rest of its pole
        COMI,R0 FLAGR+1
        RETC,LT
        SUBI,R0 1
        STRA,R0 PNTALL
        LODA,R0 PNROW
        COMI,R0 FIELD_H
        BCFR,LT TPN9            ; (its foot is under the picture)
        RRR,R0
        ANDI,R0 $7F
        STRZ    R1
        BSTA,UN DPOS
        LODA,R3 PNCOL           ; its cell, its block there
        LODA,R0 COLCEL,R3
        STRZ    R2
        ANDI,R0 $0F
        STRZ    R3
        LODZ    R2
        RRR,R0
        RRR,R0
        RRR,R0
        RRR,R0
        ANDI,R0 $07
        STRZ    R2
        LODA,R0 PNROW
        ANDI,R0 1
        BCTR,EQ TPN7
        RRL,R2
        RRL,R2
        RRL,R2
TPN7:   LODA,R0 *DROWH,R3       ; a cell in the other ink gives its blocks up
        TMI,R0  $40
        BCTR,EQ TPN8
        ANDI,R0 $80
        IORI,R0 $40
TPN8:   IORZ    R2
        STRA,R0 *DROWH,R3
TPN9:   LODA,R0 PNROW
        BCTR,EQ TPN10
        SUBI,R0 1
        STRA,R0 PNROW
        BCTA,UN TPN6
TPN10:  RETC,UN
TPNOFF: EORZ    R0
        STRA,R0 SPRPOS+2
        RETC,UN

; ---- the golfer ------------------------------------------------------------------
GOLPH   EQU     PX              ; his pose's masks, the one drawn, its cell
GOLPL   EQU     PX+1
GOLN    EQU     PX+2
GOLPOS  EQU     PX+3            ; the pose wanted
; TGOLF: the golfer in pose R2 beside the ball at rest, in the shirt of whose
; shot it is; NOBODY: gone, the cells under him back. Only behind the ball in
; a view. Calls two down. Clobbers R0-R3, PX.
TGOLF:  LODA,R0 POSED
        COMZ    R2
        RETC,EQ
        STRA,R2 GOLPOS
        COMI,R0 NOBODY
        BCFA,EQ TGO5            ; he stands there: the new pose
        LODI,R3 SN_KIND
        LODA,R0 *PVHDR,R3
        COMI,R0 SK_VIEW
        RETC,LT
        RETC,GT
        LODI,R3 SN_BALLX+1
        LODA,R0 *PVHDR,R3
        BCFA,EQ TGO9            ; (no ball)
        LODI,R3 SN_BALLY        ; his top row: the ball's - 13, 0 to 34
        LODA,R0 *PVHDR,R3
        SUBI,R0 GOLFR-1
        BCFR,LT TGO1
        EORZ    R0
TGO1:   COMI,R0 FIELD_H-GOLFR
        BCFR,GT TGO2
        LODI,R0 FIELD_H-GOLFR
TGO2:   STRA,R0 GOLN
        ADDI,R0 SHIRTR          ; the shirt's Y
        RRL,R0
        RRL,R0
        STRZ    R1
        LODI,R0 YTOP
        SUBZ    R1
        STRA,R0 SPRPOS
        LODA,R0 GOLN
        RRR,R0
        ANDI,R0 $7F
        CPUT    GOLFRW
        LODA,R0 GOLN
        ANDI,R0 1
        BCTR,EQ TGO3
        LODI,R0 32
TGO3:   CPUT    GOLFOD
        LODI,R3 SN_BALLX        ; his first column: the ball's cell less 4 (12
        LODA,R0 *PVHDR,R3       ;  blocks, rounded toward 0 as the model's)
        COMI,R0 FIELD_W
        BCFA,LT TGO9
        STRZ    R3
        LODA,R0 COLCEL,R3
        STRZ    R1
        ANDI,R0 $0F
        SUBI,R0 GOLFC
        COMI,R3 GOLFW
        BCFR,LT TGO3B
        TMI,R1  $40             ; (over the left edge: a cell more, but on a third)
        BCTR,EQ TGO3B
        ADDI,R0 1
TGO3B:  STRA,R0 GOLN
        CPUT    GOLFCL
        LODI,R0 0               ; the shirt's X: off with him nearly off
        LODA,R1 GOLN
        ADDI,R1 1
        BCTR,LT TGO4
        LODZ    R1
        RRL,R0
        ADDZ    R1
        STRZ    R3
        LODA,R0 BLKX,R3
TGO4:   STRA,R0 SPRPOS+1
        LODA,R1 ST+O_SUBJECT    ; its colour, its stripes
        ANDI,R1 7
        LODA,R0 SEATT,R1
        STRA,R0 SPRC01
        LODI,R3 8
TGO4A:  LODI,R0 $FF
        STRA,R0 SPRUDC-1,R3
        BDRR,R3 TGO4A
        LODA,R0 SEATS1,R1
        BCTR,EQ TGO4B
        EORZ    R0
        STRA,R0 SPRUDC+2
        STRA,R0 SPRUDC+5
TGO4B:  BSTA,UN GOLSAVE
; his cells: what is under him, with this pose's blocks in black
TGO5:   LODA,R0 GOLPOS
        CPUT    POSED
        LODI,R0 GOLFM>>8        ; the masks: GOLFM + 64 pose + GOLFOD
        STRA,R0 GOLPH
        LODA,R0 GOLPOS
        COMI,R0 NOBODY
        BCFR,EQ TGO5A
        EORZ    R0
        STRA,R0 SPRPOS          ; (gone: the shirt too)
TGO5A:  RRR,R0
        RRR,R0
        STRZ    R1
        ANDI,R0 $3F
        ADDA,R0 GOLPH
        STRA,R0 GOLPH
        LODZ    R1
        ANDI,R0 $C0
        IORA,R0 GOLFOD
        ADDI,R0 GOLFM&$FF
        STRA,R0 GOLPL
        TPSL    PSLC
        BCFR,EQ TGO5B
        LODA,R0 GOLPH
        ADDI,R0 1
        STRA,R0 GOLPH
TGO5B:  EORZ    R0
        STRA,R0 GOLN
TGO6:   BSTA,UN GOLCEL          ; R2 its column, CC LT: on the screen
        BCFR,LT TGO8
        LODA,R3 GOLN
        LODA,R0 *PGOLSV,R3
        STRZ    R1
        LODA,R0 GOLPOS
        COMI,R0 NOBODY
        BCTR,EQ TGO7
        LODA,R0 *GOLPH,R3
        BCTR,EQ TGO7
        STRZ    R3
        TMI,R1  $40             ; over yellow: its blocks given up
        BCFR,EQ TGO6A
        ANDI,R1 $80
TGO6A:  LODZ    R3
        IORZ    R1
        STRZ    R1
TGO7:   LODZ    R1
        STRA,R0 *DROWH,R2
TGO8:   LODA,R0 GOLN
        ADDI,R0 1
        STRA,R0 GOLN
        COMI,R0 GOLFC*GOLFCR
        BCFR,EQ TGO6
        RETC,UN
TGO9:   RETC,UN

; GOLSAVE: the cells under him kept. Calls one down. Clobbers R0-R3, GOLN.
GOLSAVE: CPTR   GOLSV
        EORZ    R0
        STRA,R0 GOLN
GSV1:   BSTR,UN GOLCEL
        BCFR,LT GSV1A
        LODA,R0 *DROWH,R2
        BCTR,UN GSV2
GSV1A:  LODI,R0 0
GSV2:   BSTA,UN RAMPUT1
        LODA,R0 GOLN
        ADDI,R0 1
        STRA,R0 GOLN
        COMI,R0 GOLFC*GOLFCR
        BCFR,EQ GSV1
        BCTA,UN RAMPEND

; GOLCEL: his cell GOLN (0-31): the display pointed at its row, R2 its
; column, CC LT if it is on the screen. Leaf. Clobbers R0-R2.
GOLCEL: LODA,R0 GOLN            ; (DPOS, here: one call less)
        RRR,R0
        RRR,R0
        ANDI,R0 $07
        ADDA,R0 GOLFRW
        LODI,R1 SCR>>8
        COMI,R0 13
        BCTR,LT GOC1
        SUBI,R0 13
        LODI,R1 SCR2>>8
GOC1:   STRA,R1 DROWH
        RRL,R0
        RRL,R0
        RRL,R0
        RRL,R0
        STRA,R0 DROWL
        LODA,R0 GOLN
        ANDI,R0 3
        ADDA,R0 GOLFCL
        STRZ    R2
        COMI,R2 16
        RETC,UN

; a block's column: its cell, and 16 x its bit in the cell's upper half
COLCEL: DB      $40,$20,$10,$41,$21,$11,$42,$22,$12,$43,$23,$13
        DB      $44,$24,$14,$45,$25,$15,$46,$26,$16,$47,$27,$17
        DB      $48,$28,$18,$49,$29,$19,$4A,$2A,$1A,$4B,$2B,$1B
        DB      $4C,$2C,$1C,$4D,$2D,$1D,$4E,$2E,$1E,$4F,$2F,$1F
        INCLUDE "things.inc"
        INCLUDE "ball.inc"
