; p_pic.inc -- the picture: the scene's bytes (docs/PROTOCOL.md) decoded as
; they come and drawn a row of blocks at a time. Nothing of a scene is kept
; but its header (VHDR) and the row under way (ROWRUN, its runs).
;
; A row of runs becomes a row of halves, one a cell: its three blocks'
; colours by class, row and the column's parity (arcgen's FILV, FILP). The
; upper row of a row of cells is kept (TOPB); the lower one makes the cells:
; which of the two grounds and two inks more of the six blocks want, and the
; blocks that get the ink. server/internal/arcadia Code is the model, and
; tools/arcsim/scenecheck.py holds the screen to it.

        BCTA,UN PBYTE           ; E_BYTE: the scene's next byte: R2
        BCTA,UN PNEW            ; E_NEW: a scene begins: R2 its sv

; PNEW: scene R2 begins: what stands on the picture is forgotten, its
; sprites off. Calls one down. Clobbers R0-R3.
PNEW:   LODZ    R2
        CPUT    VSV
        CPUT0   VWHOLE
        CPUT0   VDROP
        LODI,R0 NOBODY
        CPUT    POSED
        CPUT0   GAUGON
        LODI,R0 MK_NONE
        CPUT    AIMON
        CPUT0   PLACED          ; (nothing is placed on it yet)
        EORZ    R0
        STRA,R0 VOFFL
        STRA,R0 VOFFH
        STRA,R0 VROW
        STRA,R0 VCOL
        STRA,R0 VRN
        STRA,R0 VINK
        LODI,R3 8
PNW1:   STRA,R0 SPRPOS-1,R3
        BDRR,R3 PNW1
        RETC,UN

; PBYTE: the scene's next byte (R2). VINK = VBAD: it makes no sense, and
; the scene is asked for again. Calls two down. Clobbers R0-R3, T0-T3.
PBYTE:  LODA,R0 VOFFH
        BCFR,EQ PB2
        LODA,R3 VOFFL
        COMI,R3 SCENE_HDR
        BCFR,LT PB2
        LODZ    R2              ; the header's
        CPUTR   VHDR
        BCTA,UN PBNEXT
PB2:    LODA,R0 VROW            ; past the last row?
        COMI,R0 FIELD_H
        BCFA,LT PBBAD
        STRA,R2 PLEFT
        LODA,R0 VINK
        TMI,R0  $80
        BCFR,EQ PB3
        ANDI,R0 $0F             ; a long run's length less 16
        STRA,R0 PINK
        EORZ    R0
        STRA,R0 VINK
        COMI,R2 FIELD_W-16+1
        BCFA,LT PBBAD
        ADDI,R2 16
        STRA,R2 PLEFT
        BCTR,UN PBRUN
PB3:    LODZ    R2              ; class << 4 | n
        ANDI,R0 $0F
        STRA,R0 PLEFT
        LODZ    R2
        RRR,R0
        RRR,R0
        RRR,R0
        RRR,R0
        ANDI,R0 $0F
        STRA,R0 PINK
        COMI,R0 ROW_REPEAT>>4
        BCTA,EQ PBREP
        COMI,R0 N_CLASSES
        BCFA,LT PBBAD
        LODA,R0 PLEFT
        BCFR,EQ PBRUN
        LODA,R0 PINK            ; n 0: its length comes next
        IORI,R0 $80
        STRA,R0 VINK
        BCTA,UN PBNEXT
; a run of PLEFT blocks of class PINK: into ROWRUN, 15 at most to a byte
PBRUN:  LODA,R0 VCOL
        ADDA,R0 PLEFT
        COMI,R0 FIELD_W
        BCTA,GT PBBAD
        STRA,R0 VCOL
PBR1:   LODA,R0 PLEFT
        COMI,R0 16
        BCTR,LT PBR2
        LODI,R0 15
PBR2:   STRZ    R1
        LODA,R0 PLEFT
        SUBZ    R1
        STRA,R0 PLEFT
        LODA,R0 PINK
        RRL,R0
        RRL,R0
        RRL,R0
        RRL,R0
        IORZ    R1
        LODA,R3 VRN
        CPUTR   ROWRUN
        LODA,R0 VRN
        ADDI,R0 1
        STRA,R0 VRN
        LODA,R0 PLEFT
        BCFR,EQ PBR1
        LODA,R0 VCOL            ; the row whole?
        COMI,R0 FIELD_W
        BCFA,EQ PBNEXT
        LODI,R0 1
PBROW:  STRA,R0 PROWS
        EORZ    R0
        STRA,R0 VCOL
        STRA,R0 VRN
        BSTR,UN PAINT
PBNEXT: LODA,R0 VOFFL
        ADDI,R0 1
        STRA,R0 VOFFL
        RETC,GT                 ; (not 0: no carry)
        RETC,LT
        LODA,R0 VOFFH
        ADDI,R0 1
        STRA,R0 VOFFH
        RETC,UN
; the last row again, PLEFT + 1 times
PBREP:  LODA,R0 VROW            ; (there is one, none is begun)
        BCTR,EQ PBBAD
        LODA,R0 VCOL
        BCFR,EQ PBBAD
        LODA,R0 VROW
        ADDA,R0 PLEFT
        COMI,R0 FIELD_H
        BCFR,LT PBBAD
        LODA,R0 PLEFT
        ADDI,R0 1
        BCTR,UN PBROW
PBBAD:  LODI,R0 VBAD
        STRA,R0 VINK
        RETC,UN

; PAINT: PROWS rows of ROWRUN's runs from row VROW on, VROW moved past
; them. Calls one down. Clobbers R0-R3, T0-T3, NUMV, NUMD, DSTRH, DSTRL,
; DCOLOR, PX.
PAINT:  LODI,R0 $FF             ; no cell made yet
        STRA,R0 LTOP
        STRA,R0 LTOP+1
PT1:    LODA,R0 VROW            ; the row's fills: 20 bytes, by its place in 12
PT2:    COMI,R0 12
        BCTR,LT PT3
        SUBI,R0 12
        BCTR,UN PT2
PT3:    STRZ    R3
        LODI,R1 FILV&$FF
        LODI,R2 FILV>>8
        LODA,R0 *PVKIND
        COMI,R0 SK_PUTT
        BCFR,EQ PT4
        LODI,R1 FILP&$FF
        LODI,R2 FILP>>8
PT4:    LODA,R0 ROW20,R3
        ADDZ    R1
        STRA,R0 PFILL
        TPSL    PSLC
        BCFR,EQ PT5
        ADDI,R2 1
PT5:    STRA,R2 PFILH
        EORZ    R0
        STRA,R0 PCEL
        STRA,R0 PRN
        STRA,R0 PLEFT
        LODA,R0 VROW            ; the upper row of its cells, or the lower
        ANDI,R0 1
        STRA,R0 PODD
        BCFR,EQ PT6
        CPTR    TOPB
        BCTR,UN PTC
PT6:    LODA,R0 VROW
        RRR,R0
        ANDI,R0 $7F
        STRZ    R1
        BSTA,UN DPOS
; the cells: a run's whole ones together, the others put together
PTC:    LODA,R0 PLEFT
        BCFR,EQ PTC1
        BSTA,UN PTRUN
PTC1:   COMI,R0 3
        BCTA,LT PTMIX
        STRZ    R3              ; so many whole cells, so many blocks left
        LODA,R0 THIRD,R3
        STRA,R0 PCNT
        LODA,R0 REST3,R3
        STRA,R0 PLEFT
        LODA,R0 PCEL            ; this cell's half (R1), the next one's (R2)
        ANDI,R0 1
        ADDA,R0 PINK
        STRZ    R3
        LODA,R0 *PFILH,R3
        STRZ    R1
        LODZ    R3
        EORI,R0 1
        STRZ    R3
        LODA,R0 *PFILH,R3
        STRZ    R2
        LODA,R0 PODD
        BCFR,EQ PTR3
        LODA,R0 PCEL            ; the upper ones: into the stream
        ADDA,R0 PCNT
        STRA,R0 PCEL
        LODA,R3 PCNT
PTR1:   LODA,R0 *PRDAT,R1
        SUBI,R3 1
        BCTR,EQ PTR2
        LODA,R0 *PRDAT,R2
        BDRR,R3 PTR1
PTR2:   BCTA,UN PTNX1
PTR3:   LODA,R0 PCEL            ; the lower ones: R2 by the cell's parity, PH0
        ANDI,R0 1               ;  the even cells' half, PH1 the odd ones'
        BCTR,EQ PTR4
        STRA,R1 PH1
        STRA,R2 PH0
        BCTR,UN PTR5
PTR4:   STRA,R1 PH0
        STRA,R2 PH1
PTR5:   STRZ    R2
PTR6:   LODA,R3 PCEL            ; a cell: the same as the last of its parity?
        LODA,R0 *PTOPB,R3
        COMA,R0 LTOP,R2
        BCFR,EQ PTR7
        LODA,R0 PH0,R2
        COMA,R0 LBOT,R2
        BCFR,EQ PTR7
        LODA,R0 LCODE,R2
        STRA,R0 *DROWH,R3
        BCTR,UN PTR8
PTR7:   LODA,R0 PH0,R2
        STRZ    R1
        BSTA,UN PTCELL
PTR8:   LODA,R0 PCEL
        ADDI,R0 1
        STRA,R0 PCEL
        ANDI,R0 1
        STRZ    R2
        LODA,R0 PCNT
        SUBI,R0 1
        STRA,R0 PCNT
        BCFR,EQ PTR6
        BCTA,UN PTNX1
PTMIX:  EORZ    R0
        STRA,R0 PACC
        STRA,R0 PPH
PTM1:   LODA,R0 PLEFT
        BCFR,EQ PTM2
        BSTA,UN PTRUN
PTM2:   SUBI,R0 1
        STRA,R0 PLEFT
        LODA,R0 PCEL
        ANDI,R0 1
        ADDA,R0 PINK
        STRZ    R3
        LODA,R2 PPH
        LODA,R0 *PFILH,R3
        ANDA,R0 PMASK,R2
        IORA,R0 PACC
        STRA,R0 PACC
        ADDI,R2 1
        STRA,R2 PPH
        COMI,R2 3
        BCFR,EQ PTM1
PTHALF: LODA,R3 PODD
        BCFR,EQ PTLOW
        BSTA,UN RAMPUT1         ; the upper: kept
        BCTR,UN PTNEXT
PTLOW:  STRZ    R1              ; the lower: with the upper, a cell
        BSTR,UN PTCELL
PTNEXT: LODA,R0 PCEL
        ADDI,R0 1
        STRA,R0 PCEL
PTNX1:  LODA,R0 PCEL
        COMI,R0 16
        BCFA,EQ PTC
        LODA,R0 PODD
        BCFR,EQ PTN1
        BSTA,UN RAMPEND
PTN1:   LODA,R0 VROW
        ADDI,R0 1
        STRA,R0 VROW
        LODA,R0 PROWS
        SUBI,R0 1
        STRA,R0 PROWS
        BCFA,EQ PT1
        RETC,UN

; PTCELL: cell PCEL of its lower half R1 and its upper (TOPB): the code of
; both, on the screen; kept as the last of its parity. Leaf. Clobbers R0-R3.
PTCELL: LODA,R0 PCEL
        ANDI,R0 1
        STRZ    R3
        LODZ    R1
        STRA,R0 LBOT,R3
        LODA,R2 PCEL
        LODA,R0 *PTOPB,R2
        STRZ    R2
        STRA,R0 LTOP,R3
        IORZ    R1
        ANDI,R0 CUPB
        STRA,R0 PACC            ; (the cup's in it: black)
        ANDI,R1 $3F
        ANDI,R2 $3F
        LODI,R3 0               ; the ground
        LODA,R0 HGND,R1
        ADDA,R0 HGND,R2
        BCFR,GT PTL2
        LODI,R3 $80
PTL2:   LODA,R0 PACC
        BCFR,EQ PTBLK
        LODA,R0 HINK,R1         ; the ink
        ADDA,R0 HINK,R2
        BCFR,GT PTBLK
        LODA,R0 HBIT,R2         ; yellow
        ANDI,R0 $70
        RRR,R0
        RRR,R0
        RRR,R0
        RRR,R0
        IORI,R0 $40
        IORZ    R3
        STRZ    R3
        LODA,R0 HBIT,R1
        ANDI,R0 $70
        RRR,R0
        BCTR,UN PTL3
PTBLK:  LODA,R0 HBIT,R2         ; black
        ANDI,R0 $07
        IORZ    R3
        STRZ    R3
        LODA,R0 HBIT,R1
        ANDI,R0 $07
        RRL,R0
        RRL,R0
        RRL,R0
PTL3:   IORZ    R3
        STRZ    R1
        LODA,R2 PCEL
        STRA,R0 *DROWH,R2
        LODZ    R2
        ANDI,R0 1
        STRZ    R3
        LODZ    R1
        STRA,R0 LCODE,R3
        RETC,UN

; PTRUN: ROWRUN's next run: PINK = its class x 2, R0 = PLEFT = its blocks.
; Leaf. Clobbers R0, R3.
PTRUN:  LODA,R3 PRN
        LODA,R0 *PROWRN,R3
        ADDI,R3 1
        STRA,R3 PRN
        STRZ    R3
        RRR,R0
        RRR,R0
        RRR,R0
        ANDI,R0 $1E
        STRA,R0 PINK
        LODZ    R3
        ANDI,R0 $0F
        STRA,R0 PLEFT
        RETC,UN

PVKIND: DWBE    VHDR+SN_KIND
ROW20:  DB      0,20,40,60,80,100,120,140,160,180,200,220
THIRD:  DB      0,0,0,1,1,1,2,2,2,3,3,3,4,4,4,5
REST3:  DB      0,1,2,0,1,2,0,1,2,0,1,2,0,1,2,0
PMASK:  DB      CUPB|$30,CUPB|$0C,CUPB|$03
        INCLUDE "fills.inc"
