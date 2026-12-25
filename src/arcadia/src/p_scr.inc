; p_scr.inc -- a shot's flight: the segment in SCRIPT (docs/PROTOCOL.md) a
; jiffy at a time, by the cart's clock, and the ball (sprite 3) with its
; shadow (sprite 2). Runs first in a frame, in the vertical blank.
; PX+6-9 are this page's: it calls the things' page for the golfer.

        BCTA,UN SPASS           ; E_ENTER: a pass of the flight
        BCTA,UN SPLAY           ; E_PLAY
        BCTA,UN SBALL           ; E_BALL

SWINGFR EQU     10              ; the golfer's downswing, jiffies
SJLEFT  EQU     PX+6            ; the pass's jiffies left
SDIRTY  EQU     PX+7            ; the ball has moved
SCNT    EQU     PX+8
BSHD    EQU     PX+8            ; the shadow's row ($FF: none)
YTOP    EQU     256-27

; SPLAY: the segment begins. Calls one down. Clobbers R0-R3.
SPLAY:  CPTR    PLAYNG          ; PLAYNG 1, FLYEND, PC0, NFLY, NWAITJ, SWINGT 0
        LODI,R0 1
        BSTA,UN RAMPUT1
        LODI,R3 5
SPL1:   EORZ    R0
        BSTA,UN RAMPUT1
        BDRR,R3 SPL1
        BCTA,UN RAMPEND
        IF      SWINGT <> PLAYNG+5
        ERROR   "SPLAY: PLAYNG to SWINGT must be one run"
        ENDIF

; SPASS: the jiffies since the last frame (4 at most) of it. Calls four down.
; Clobbers R0-R3, T0-T3, PX.
SPASS:  LODA,R0 DT
        COMI,R0 4
        BCFR,GT SPS1
        LODI,R0 4
SPS1:   STRA,R0 SJLEFT
        EORZ    R0
        STRA,R0 SDIRTY
SPS2:   LODA,R0 SWINGT          ; a jiffy: the golfer's swing
        BCTR,EQ SPS4
        SUBI,R0 1
        STRA,R0 SCNT
        CPUT    SWINGT
        LODI,R2 3
        LODA,R0 SCNT
        COMI,R0 SWINGFR/2
        BCTR,EQ SPS3
        LODI,R2 4
        COMI,R0 0
        BCFA,EQ SPSNX
SPS3:   FARPG   PG_THG,E_GOLF
        BCTA,UN SPSNX
SPS4:   LODA,R0 NFLY            ; a leg of the ball's
        BCTR,EQ SPS5
        SUBI,R0 1
        CPUT    NFLY
        BSTA,UN FLYON
        BCTA,UN SPSNX
SPS5:   LODA,R0 NWAITJ          ; a wait
        BCTR,EQ SOP
        SUBI,R0 1
        CPUT    NWAITJ
        BCTA,UN SPSNX
SOP:    BSTA,UN SBYTE           ; the next op
        COMI,R0 OP_SET
        BCFR,EQ SOP1
        CPTR    BXF             ; where the ball is, and its shadow
        LODI,R3 7
        BSTA,UN SCOPY
        BCTR,UN SOP
SOP1:   COMI,R0 OP_FLY
        BCFR,EQ SOP2
        BSTA,UN SBYTE           ; so many jiffies at these speeds
        SUBI,R0 1
        CPUT    NFLY
        CPTR    VXF
        LODI,R3 6
        BSTA,UN SCOPY
        BSTA,UN FLYON
        BCTA,UN SPSNX
SOP2:   COMI,R0 OP_SIZE
        BCFR,EQ SOP3
        BSTA,UN SBYTE
        CPUT    BSIZE
        LODI,R0 1
        STRA,R0 SDIRTY
        BCTA,UN SOP
SOP3:   COMI,R0 OP_SOUND
        BCFR,EQ SOP4
        BSTA,UN SBYTE
        ZBSR    *ZSNDQ
        BCTA,UN SOP
SOP4:   COMI,R0 OP_WAIT
        BCFR,EQ SOP5
        BSTA,UN SBYTE
        SUBI,R0 1
        CPUT    NWAITJ
        BCTR,UN SPSNX
SOP5:   COMI,R0 OP_SWING
        BCFR,EQ SOP6
        LODI,R0 SWINGFR
        CPUT    SWINGT
        LODI,R2 2
        FARPG   PG_THG,E_GOLF
SPSNX:  LODA,R0 SJLEFT
        SUBI,R0 1
        STRA,R0 SJLEFT
        BCFA,EQ SPS2
SPSDR:  LODA,R0 SDIRTY
        RETC,EQ
        BCTA,UN SDRAW           ; tail call
SOP6:   CPUT0   PLAYNG          ; the end (or no script): the server hears
        LODI,R0 1
        CPUT    FLYEND
        LODA,R0 NPLAYED
        ADDI,R0 1
        CPUT    NPLAYED
        BSTR,UN SPSDR
        FARPG   PG_NET,E_DONE
        RETC,UN

; SBYTE: R0 = the script's next byte. Calls one down. Clobbers R0-R3, T0.
SBYTE:  LODA,R3 PC0
        LODA,R0 *PSCRIPT,R3
        STRA,R0 T0
        LODZ    R3
        ADDI,R0 1
        ANDI,R0 SCRIPT_BUF-1
        CPUT    PC0
        LODA,R0 T0
        RETC,UN
; SCOPY: its next R3 bytes into the stream, closed after. Calls one down.
; Clobbers R0-R3, T0.
SCOPY:  STRA,R3 T0
        LODZ    R3
        STRZ    R1
        LODA,R3 PC0
SCP1:   LODA,R0 *PSCRIPT,R3
        BSTA,UN RAMPUT1
        ADDI,R3 1
        BDRR,R1 SCP1
        BSTA,UN RAMPEND
        STRA,R3 SDIRTY          ; (3 or more: the ball moves)
        LODZ    R3
        CPUT    PC0
        RETC,UN

; FLYON: the ball and its shadow a jiffy on: x 16.8 += 8.8, y and the
; shadow's y 8.8 += 8.8. Calls one down. Clobbers R0-R3.
FV      EQU     VXF-BXF
FLYON:  LODI,R0 1
        STRA,R0 SDIRTY
        CPTR    BXF             ; (written in order, each read before it is)
        CPSL    PSLC
        PPSL    PSLWC
        LODI,R3 FV
        LODA,R0 *PFLT,R3
        LODI,R3 0
        ADDA,R0 *PFLT,R3
        BSTA,UN RAMPUT1
        LODI,R3 FV+1
        LODA,R0 *PFLT,R3
        STRZ    R1
        LODI,R3 1
        ADDA,R0 *PFLT,R3
        BSTA,UN RAMPUT1
        LODI,R0 0               ; its sign on
        COMI,R1 $80
        BCTR,LT FLY1
        LODI,R0 $FF
FLY1:   LODI,R3 2
        ADDA,R0 *PFLT,R3
        BSTA,UN RAMPUT1
        CPSL    PSLC
        LODI,R3 FV+2
        LODA,R0 *PFLT,R3
        LODI,R3 3
        ADDA,R0 *PFLT,R3
        BSTA,UN RAMPUT1
        LODI,R3 FV+3
        LODA,R0 *PFLT,R3
        LODI,R3 4
        ADDA,R0 *PFLT,R3
        BSTA,UN RAMPUT1
        CPSL    PSLC
        LODI,R3 FV+4
        LODA,R0 *PFLT,R3
        LODI,R3 5
        ADDA,R0 *PFLT,R3
        BSTA,UN RAMPUT1
        LODI,R3 FV+5
        LODA,R0 *PFLT,R3
        LODI,R3 6
        ADDA,R0 *PFLT,R3
        BSTA,UN RAMPUT1
        CPSL    PSLWC
        BCTA,UN RAMPEND
        IF      (BXI <> BXF+1) || (BYF <> BXF+3) || (SYF <> BXF+5) || (VYF <> VXF+2) || (VSF <> VXF+4)
        ERROR   "FLYON: the flight's bytes must be one run"
        ENDIF

; SDRAW: the ball where the flight has it. Goes on in SBL1.
SDRAW:  LODI,R3 BXI+1-BXF
        LODA,R0 *PFLT,R3
        BCTR,EQ SDR1
        LODI,R0 $FF             ; nowhere near the picture
        BCTR,UN SDR2
SDR1:   LODI,R3 BXI-BXF
        LODA,R0 *PFLT,R3
SDR2:   STRA,R0 BCOL
        LODI,R3 BYF+1-BXF
        LODA,R0 *PFLT,R3
        STRA,R0 BROW
        LODI,R3 SYF+1-BXF
        LODA,R0 *PFLT,R3
        STRA,R0 BSHD
        LODA,R0 BSIZE
        TMI,R0  SIZE_NO_SHADOW
        BCFR,EQ SDR3
        LODI,R2 $FF
        STRA,R2 BSHD
SDR3:   ANDI,R0 $7F
        STRZ    R2
        BCTR,UN SBL1

; SBALL: the ball at rest on column BCOL, its foot on row BROW, size R2 (0
; off). Calls one down. Clobbers R0-R3.
SBALL:  LODI,R0 $FF
        STRA,R0 BSHD
SBL1:   COMI,R2 0
        BCTA,EQ SBLOFF
        COMI,R2 3
        BCFR,GT SBL2
        LODI,R2 3
SBL2:   LODA,R3 BCOL
        COMI,R3 FIELD_W
        BCFA,LT SBLOFF
        LODA,R0 BROW
        COMI,R0 FIELD_H
        BCFA,LT SBLOFF
        LODA,R0 BLKX,R3
        STRA,R0 SPRPOS+7
        LODA,R0 BROW            ; Y: a size's own, 4 less a row
        RRL,R0
        RRL,R0
        STRZ    R1
        LODA,R0 BALLY-1,R2
        SUBZ    R1
        STRA,R0 SPRPOS+6
        LODZ    R2              ; its picture
        RRL,R0
        RRL,R0
        RRL,R0
        STRZ    R3
        LODI,R2 8
SBL3:   LODA,R0 BALLP-1,R3
        STRA,R0 UDC+24-1,R2
        SUBI,R3 1
        BDRR,R2 SBL3
        LODA,R0 BSHD            ; its shadow
        COMI,R0 FIELD_H
        BCFR,LT SBLNSH
        RRL,R0
        RRL,R0
        STRZ    R1
        LODI,R0 SHADY
        SUBZ    R1
        STRA,R0 SPRPOS+4
        LODA,R0 SPRPOS+7
        STRA,R0 SPRPOS+5
        LODA,R0 AIMON
        COMI,R0 MK_SHAD
        RETC,EQ
        LODI,R3 8
SBL4:   LODA,R0 MARKP-1,R3
        STRA,R0 UDC+16-1,R3
        BDRR,R3 SBL4
        LODI,R0 $C0|(CBLACK<<3)|CWHITE
        STRA,R0 SPRC23
        LODI,R0 MK_SHAD
        CPUT    AIMON
        RETC,UN
SBLOFF: EORZ    R0
        STRA,R0 SPRPOS+6
SBLNSH: LODA,R0 AIMON
        COMI,R0 MK_SHAD
        RETC,LT
        RETC,GT
        EORZ    R0
        STRA,R0 SPRPOS+4
        CPUT    AIMON
        RETC,UN
        INCLUDE "ball.inc"
