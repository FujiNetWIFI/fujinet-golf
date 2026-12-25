; p_gau.inc -- the swing's gauge: the picture's first column of cells from
; row 2 down, and a cyan strip beside it that its falling mark (the third
; sprite) moves in (server/internal/arcadia gauge.go is the model). In a
; TEST build, the power the rigs' own shots want too.

        BCTA,UN GGAUGE          ; E_GAUGE
        BCTA,UN GOUT            ; E_GAUOUT
        BCTA,UN GFALLM          ; E_FALL
        IF      TEST
        BCTA,UN GAUTO           ; E_AUTO
        ENDIF

GROW    EQU     PX              ; the row of cells, those left
GPOW    EQU     PX+2
GFLEFT  EQU     PX+1            ; blocks filled from this cell's foot up (signed)

; GGAUGE: the gauge filled to height R2 (0 to GGMAX); its falling mark off.
; What it covers is kept as it comes up. Calls two down. Clobbers R0-R3, PX.
; R2 = the power that height is.
GGAUGE: LODA,R0 GGPOWR,R2
        STRA,R0 GPOW
        LODA,R0 GGFILL,R2
        SUBI,R0 GGOVER          ; the first cell's: less what is under it
        STRA,R0 GFLEFT
        LODA,R0 GAUGON
        BCFR,EQ GGA2
        LODI,R0 1
        CPUT    GAUGON
        CPTR    GAUSV
        LODI,R0 0
        STRA,R0 GROW
GGA1:   BSTA,UN GAURW
        LODI,R3 0
        LODA,R0 *DROWH,R3
        BSTA,UN RAMPUT1
        LODI,R3 1
        LODA,R0 *DROWH,R3
        BSTA,UN RAMPUT1
        LODI,R0 GGSIDE
        STRA,R0 *DROWH,R3
        LODA,R0 GROW
        ADDI,R0 1
        STRA,R0 GROW
        COMI,R0 GGROWS
        BCFR,EQ GGA1
        BSTA,UN RAMPEND
GGA2:   LODI,R0 0
        STRA,R0 GROW
GGA3:   BSTA,UN GAURW
        LODA,R0 GROW            ; 3 x the row + 0, 1 or 2 rows of it filled
        RRL,R0
        ADDA,R0 GROW
        STRZ    R3
        LODA,R0 GFLEFT
        BCTR,LT GGA5
        COMI,R0 2
        BCTR,LT GGA4
        LODI,R0 2
GGA4:   ADDZ    R3
        STRZ    R3
GGA5:   LODA,R0 GGCELL,R3
        LODI,R3 0
        STRA,R0 *DROWH,R3
        LODA,R0 GFLEFT
        ADDI,R0 2
        STRA,R0 GFLEFT
        LODA,R0 GROW
        ADDI,R0 1
        STRA,R0 GROW
        COMI,R0 GGROWS
        BCFR,EQ GGA3
        LODA,R2 GPOW
        RETC,UN

; GOUT: the gauge gone, the cells it covered back; its mark off. Calls one
; down. Clobbers R0-R3, PX.
GOUT:   LODA,R0 AIMON
        COMI,R0 MK_FALL
        BCFR,EQ GOU1
        EORZ    R0
        STRA,R0 SPRPOS+4
        CPUT    AIMON
GOU1:   LODA,R0 GAUGON
        RETC,EQ
        CPUT0   GAUGON
        LODI,R0 0
        STRA,R0 GROW
GOU2:   BSTR,UN GAURW
        LODA,R0 GROW
        RRL,R0
        STRZ    R3
        LODA,R0 *PGAUSV,R3
        LODI,R2 0
        STRA,R0 *DROWH,R2
        ADDI,R3 1
        LODA,R0 *PGAUSV,R3
        LODI,R2 1
        STRA,R0 *DROWH,R2
        LODA,R0 GROW
        ADDI,R0 1
        STRA,R0 GROW
        COMI,R0 GGROWS
        BCFR,EQ GOU2
        RETC,UN

; GAURW: the display at the gauge's row GROW. Leaf. Clobbers R0.
GAURW:  LODA,R0 GROW
        COMI,R0 13-GGROW0
        BCTR,LT GRW1
        SUBI,R0 13-GGROW0
        RRL,R0
        RRL,R0
        RRL,R0
        RRL,R0
        STRA,R0 DROWL
        LODI,R0 SCR2>>8
        STRA,R0 DROWH
        RETC,UN
GRW1:   ADDI,R0 GGROW0
        RRL,R0
        RRL,R0
        RRL,R0
        RRL,R0
        STRA,R0 DROWL
        LODI,R0 SCR>>8
        STRA,R0 DROWH
        RETC,UN

; GFALLM: the falling mark at height R2 - GGLOW. Calls one down. Clobbers
; R0-R3.
GFALLM: LODA,R0 GGTOP,R2
        STRA,R0 SPRPOS+4
        LODI,R0 GGMRKX
        STRA,R0 SPRPOS+5
        LODA,R0 AIMON
        COMI,R0 MK_FALL
        RETC,EQ
        LODI,R3 8
GFM1:   LODA,R0 MARKG-1,R3
        STRA,R0 UDC+16-1,R3
        BDRR,R3 GFM1
        LODI,R0 $C0|(CRED<<3)|CWHITE
        STRA,R0 SPRC23
        LODI,R0 MK_FALL
        CPUT    AIMON
        RETC,UN

        IF      TEST
; GAUTO: the rigs' shot: the caddie's club as hard as the distance asks:
; R2 = 100 x the way / what a full swing goes, 4 to 100. Leaf.
GAWAY   EQU     PX              ; (LE pairs)
GAFUL   EQU     PX+2
GAACC   EQU     PX+4
GAN     EQU     PX+6
GAUTO:  LODA,R0 ST+O_DIST
        STRA,R0 GAWAY
        LODA,R0 ST+O_DIST+1
        STRA,R0 GAWAY+1
        LODA,R3 CLUB
        LODA,R0 CLBYDL,R3
        STRA,R0 GAFUL
        LODA,R0 CLBYDH,R3
        STRA,R0 GAFUL+1
        COMI,R3 CNCLUB-1        ; the putter: the gauge's feet; two past the hole
        BCFR,EQ GAU1
        LODA,R0 ST+O_PUTT_FT
        BCTR,EQ GAU1
        STRA,R0 GAFUL
        EORZ    R0
        STRA,R0 GAFUL+1
        LODA,R0 GAWAY
        ADDI,R0 2
        STRA,R0 GAWAY
GAU1:   EORZ    R0
        STRA,R0 GAACC
        STRA,R0 GAACC+1
        LODI,R2 0
        LODI,R0 100
        STRA,R0 GAN
GAU2:   PPSL    PSLWC           ; the way added 100 times, less a full swing
        CPSL    PSLC            ;  whenever there is one
        LODA,R0 GAACC
        ADDA,R0 GAWAY
        STRA,R0 GAACC
        LODA,R0 GAACC+1
        ADDA,R0 GAWAY+1
        STRA,R0 GAACC+1
GAU3:   PPSL    PSLC            ; (no borrow)
        LODA,R0 GAACC
        SUBA,R0 GAFUL
        STRZ    R1
        LODA,R0 GAACC+1
        SUBA,R0 GAFUL+1
        STRZ    R3
        TPSL    PSLC
        BCFR,EQ GAU4
        STRA,R3 GAACC+1
        STRA,R1 GAACC
        CPSL    PSLWC
        ADDI,R2 1
        PPSL    PSLWC
        COMI,R2 100
        BCTR,LT GAU3
        BCTR,UN GAU5
GAU4:   CPSL    PSLWC
        LODA,R0 GAN
        SUBI,R0 1
        STRA,R0 GAN
        BCFA,EQ GAU2
GAU5:   CPSL    PSLWC
        COMI,R2 4
        RETC,GT
        LODI,R2 4
        RETC,UN
        INCLUDE "catclb.inc"
        ENDIF

        INCLUDE "gaugequ.inc"
        INCLUDE "gauge.inc"
