; ---------------------------------------------------------------------------
; things.inc -- what stands and moves on the picture (page HOLE): the pin,
; the golfer, the aim mark, the ball and its shadow, the gauge. The console
; has no sprites: they are pixels, and PIC keeps what is under them.
;
; The pin and the golfer become part of the picture (PXSET; what the golfer
; covers is kept in GUND); the others only show over it (PXPUT, SPAN) and go
; again (PXOFF, SPAN). Each draws what is new before it takes away what is
; old, and touches no pixel that shows the same, so nothing blinks. art.inc
; has their pixels (server internal/chf).
; ---------------------------------------------------------------------------

; ONPIC -- to lab unless (r5, r6) is on the picture.  Clobbers A.
ONPIC   MACRO lab
        LR A,5
        CI FW-1
        BNC lab
        LR A,6
        CI FH-1
        BNC lab
        ENDM

; ---------------------------------------------------------------------------
; SPAN -- r7 pixels of row r6 from column r5 on show the bytes at DC1: a
;   port-1 code each, or 1: what is under. Those off the picture (a column
;   less than 0 is one past 153) are passed over.  Leaf.
;   Clobbers A, r1, r2, r4, r5, r7, r8, H, DCs; keeps r6.
; ---------------------------------------------------------------------------
SPAN:   LR A,6
        CI FH-1
        BNC SPX
SP0:    LR A,5                  ; left of the picture: on to its first column
        CI FW-1
        BC SP1
        XDC
        LM
        XDC
        LR A,5
        INC
        LR 5,A
        DS 7
        BNZ SP0
SPX:    POP
SP1:    COM                     ; no more than the row has
        AI FW+1
        LR 4,A
        COM
        AS 7
        BNC SP2
        LR A,4
        LR 7,A
SP2:    DCI SNDB
        LM
        LR 4,A
        LDB VMODE
        LR 8,A
        LR A,6
        AI FY0
        COM
        NI 03FH
        AS 4
        OUTS 5
        LR A,5
        AI FX0
        COM
        LR 2,A
        PADDR
SP3:    XDC
        LM
        XDC
        LR 1,A
        LM
        LR 4,A
        LR A,1
        NI 1
        BZ SP4
        LR A,4                  ; what is under
        SL 1
        SL 1
        NI 0C0H
        LR 1,A
SP4:    LR A,4
        XS 1
        NI 0C0H
        BZ SP5                  ; it shows that already
        LR A,4
        NI 03FH
        AS 1
        LR 4,A
        LI 0FFH
        ADC
        LR A,4
        ST
        LR A,8
        NI 0FFH
        BZ SP5
        LR A,1
        OUTS 1
        LR A,2
        OUTS 4
        LI 060H
        OUTS 0
        LI 050H
        OUTS 0
SP5:    DS 2
        DS 7
        BNZ SP3
        POP

; ---------------------------------------------------------------------------
; PIN -- the pin: its foot at (r5, r6), r3 rows high (0: none): a pole, a
;   flag at its top, red.
; ---------------------------------------------------------------------------
PIN:    ENTER
        LR A,3
        NI 0FFH
        BNZ PIN1
        LEAVE
PIN1:   LR 2,A
PIN2:   ONPIC PIN3              ; the pole, from its foot up
        LI CV2
        LR 1,A
        PI PXSET
PIN3:   LR A,6
        AI -1
        LR 6,A
        DS 2
        BNZ PIN2
        LR A,3                  ; the flag: how many rows
        CI FLAGMX
        BC PIN4
        LI FLAGMX
PIN4:   DCI FLAGRW
        ADC
        LM
        LR 3,A
        AI -1                   ; its rows' lengths: Q
        LR 1,A
        SL 1
        SL 1
        AS 1
        DCI FLAGWD
        ADC
        LR Q,DC
        LR A,5                  ; r8: the column right of the pole
        INC
        LR 8,A
PIN5:   LR A,6                  ; the next row down
        INC
        LR 6,A
        LR A,8
        LR 5,A
        LR DC,Q
        LM
        LR Q,DC
        LR 2,A
PIN6:   ONPIC PIN7
        LI CV2
        LR 1,A
        PI PXSET
PIN7:   LR A,5
        INC
        LR 5,A
        DS 2
        BNZ PIN6
        DS 3
        BNZ PIN5
        LEAVE

; ---------------------------------------------------------------------------
; GOLFER -- the golfer in pose r0 (NOBODY: gone) and seat r1's clothes,
;   beside the scene's ball.
;     the loop: Q his new pose's marks, DC1 his old one's, r8 the pixel's
;     number, r3 1 if the clothes are the same
; ---------------------------------------------------------------------------
GOLFER: ENTER
        LR A,0
        STB GOLFNP
        LR A,1
        STB GOLFNS
        LR 2,A
        LDB POSED               ; (nobody drawn is FF)
        CI 0FFH
        BNZ GLF1
        DCI GUND                ; (nothing is kept under nobody)
        LI GOLF_W*GOLF_H
        LR 3,A
GLF0:   CLR
        ST
        DS 3
        BNZ GLF0
        LI NOBODY
GLF1:   LR 3,A
        LDB POSEST
        XS 2
        CLR
        BNZ GLF2
        LIS 1
GLF2:   LR 2,A                  ; r2: the clothes are the same
        LR A,0
        XS 3
        BNZ GLF3
        LR A,2
        NI 0FFH
        JNZ GLF9                ; as he stands already
        LR A,0
        CI NOBODY
        JZ GLF9
GLF3:   DCI GFPTR               ; DC1: his old pose
        LR A,3
        SL 1
        ADC
        LM
        LR QU,A
        LM
        LR QL,A
        LR DC,Q
        XDC
        DCI GFPTR               ; Q: his new one
        LR A,0
        SL 1
        ADC
        LM
        LR QU,A
        LM
        LR QL,A
        LR A,2
        LR 3,A
        LDB GOLFNS              ; HTMP: each mark's value, by the seat
        NI 7
        LR 1,A
        SL 1
        AS 1
        DCI GFWEAR
        ADC
        LM
        LR 1,A
        LM
        LR 2,A
        LM
        LR 4,A
        DCI HTMP+1
        LR A,1
        ST
        LR A,2
        ST
        LR A,4
        ST
        LI CV1
        ST
        LI CV2
        ST
        LDB VHDR+SN_BALLX       ; his left column, his top row
        AI -GOLF_W
        LR 5,A
        LDB VHDR+SN_BALLY
        AI 1-GOLF_H
        LR 6,A
        CLR
        LR 8,A
        LR DC,Q
GLF4:   LI GOLF_W               ; a row
        LR 2,A
GLF5:   LM
        LR 4,A                  ; the new mark
        XDC
        LM
        XDC
        LR 7,A                  ; the old one
        XS 4
        BNZ GLF6
        LR A,3
        NI 0FFH
        BNZ GLF8
        LR A,4                  ; other clothes: drawn again where he is
        NI 0FFH
        BZ GLF8
GLF6:   PI GLFDOT
GLF8:   LR A,5
        INC
        LR 5,A
        LR A,8
        INC
        LR 8,A
        DS 2
        BNZ GLF5
        LR A,5
        AI -GOLF_W
        LR 5,A
        LR A,6
        INC
        LR 6,A
        LR A,8
        CI GOLF_W*GOLF_H
        BNZ GLF4
        LDB GOLFNS
        STB POSEST
        LDB GOLFNP
        CI NOBODY
        BNZ GLF10
        LI 0FFH
GLF10:  STB POSED
GLF9:   LEAVE

; GLFDOT -- pixel r8 of the golfer, at (r5, r6): mark r4 where mark r7 was.
;   Keeps DC0, DC1, r2, r3, r5, r6, r8.
GLFDOT: ENTER                   ; (ENTER spends r7: the mark goes by GUND's
        LR Q,DC                 ;  high bit: what is kept is never 0 there)
        ONPIC GLD9
        LR A,4
        NI 0FFH
        BZ GLD3
        DCI GUND                ; new here: what is under him kept
        LR A,8
        ADCU
        LR H,DC
        LM
        NI 0FFH
        BNZ GLD2                ; (it is kept already)
        LR A,10                 ; (PADDR spends H)
        LR 0,A
        LR A,11
        LR 1,A
        PADDR
        LM
        NI 030H
        AI 1
        LR 7,A
        LR A,0
        LR 10,A
        LR A,1
        LR 11,A
        LR DC,H
        LR A,7
        ST
GLD2:   LR A,4
        DCI HTMP
        ADC
        LM
        LR 1,A
        PI PXSET
        BR GLD9
GLD3:   DCI GUND                ; he is off it: what was under him
        LR A,8
        ADCU
        LR H,DC
        LM
        LR 1,A
        LR DC,H
        CLR
        ST
        LR A,1
        NI 030H
        SL 1
        SL 1
        LR 1,A
        PI PXSET
GLD9:   LR DC,Q
        LEAVE

; ---------------------------------------------------------------------------
; BALL -- the ball: r0 its size (0 to 3; 0: gone), r1 its column, r2 its
;   foot's row, r3 its shadow's (FF: none).
; BALLPX -- pixel (r5, r6), if it is on the picture, onto the list BLNEW:
;   value r8 (1: chalk, the value that shows on the ground there).  Leaf.
;   Clobbers A, r0, r1, H, DC0.
; ---------------------------------------------------------------------------
BALL:   ENTER
        DCI BALLSZ              ; there already?
        LM
        XS 0
        BNZ BAL1
        LM
        XS 1
        BNZ BAL1
        LM
        XS 2
        BNZ BAL1
        LM
        XS 3
        BNZ BAL1
        LEAVE
BAL1:   DCI BALLSZ
        LR A,0
        ST
        LR A,1
        ST
        LR A,2
        ST
        LR A,3
        ST
        CLR
        STB BLNEW
        LR A,0
        NI 0FFH
        BZ BAL5
        LR A,3                  ; the shadow, unless the ball is on it
        CI 0FFH
        BZ BAL3
        XS 2
        BZ BAL3
        LR A,0
        CI 3
        BNZ BAL2
        LR A,2
        AI -1
        XS 3
        BZ BAL3
BAL2:   LR A,1
        LR 5,A
        LR A,3
        LR 6,A
        LI CV1
        LR 8,A
        PI BALLPX
BAL3:   LDB BALLX               ; the ball
        LR 5,A
        LM
        LR 6,A
        LIS 1
        LR 8,A
        PI BALLPX
        LDB BALLSZ
        CI 1
        BZ BAL5
        LR A,5
        INC
        LR 5,A
        PI BALLPX
        LDB BALLSZ
        CI 2
        BZ BAL5
        LR A,6
        AI -1
        LR 6,A
        PI BALLPX
        LR A,5
        AI -1
        LR 5,A
        PI BALLPX
BAL5:   LDB BLNEW               ; what is new shown
        LR 8,A
        NI 0FFH
        BZ BAL7
BAL6:   LM
        LR 5,A
        LM
        LR 6,A
        LM
        LR 1,A
        LR Q,DC
        PI PXPUT
        LR DC,Q
        DS 8
        BNZ BAL6
BAL7:   LDB BLOLD               ; what is old gone, unless it is new too
        LR 8,A
        NI 0FFH
        BZ BAL12
BAL8:   LM
        LR 5,A
        LM
        LR 6,A
        LM
        LR Q,DC
        LDB BLNEW
        LR 2,A
        NI 0FFH
        BZ BAL10
BAL9:   LM
        XS 5
        LM
        BNZ BAL9A
        XS 6
        BZ BAL11
BAL9A:  LM
        DS 2
        BNZ BAL9
BAL10:  PI PXOFF
BAL11:  LR DC,Q
        DS 8
        BNZ BAL8
BAL12:  DCI BLNEW
        XDC
        DCI BLOLD
        LI 16
        LR 7,A
        PI CPY
        LEAVE

BALLPX: ONPIC BPX9
        LR A,8
        LR 1,A
        CI 1
        BNZ BPX1
        PADDR                   ; the class there
        LM
        NI 00FH
        DCI CHALK
        ADC
        LM
        LR 1,A
BPX1:   LDB BLNEW               ; its place: BLNEW + 1 + 3 n
        LR 0,A
        INC
        STB BLNEW
        LR A,0
        SL 1
        AS 0
        DCI BLNEW+1
        ADC
        LR A,5
        ST
        LR A,6
        ST
        LR A,1
        ST
BPX9:   POP

; ---------------------------------------------------------------------------
; AIMAT -- the aim mark, its left column r0, its tip's row r1, the way from
;   it to the next row r2 (1 or FF): drawn there, gone from where it was.
; AIMOUT -- gone.
; ---------------------------------------------------------------------------
AIMAT:  ENTER
        LR A,0
        STB ANX
        LR A,1
        STB ANY
        LR A,2
        STB ANS
        LDB AIMON
        NI 0FFH
        BZ AIA3
        LDB AIMY                ; moved along its row, and not far?
        XS 1
        BNZ AIA2
        LDB AIMSTP
        XS 2
        BNZ AIA2
        LDB AIMX
        COM
        INC
        AS 0                    ; how far to the right
        BNZ AIA1
        LEAVE                   ; (it is there)
AIA1:   LR 4,A
        AI 7
        CI 14
        BNC AIA2
        LR A,4                  ; one stretch: where it was and where it is
        NI 080H
        BNZ AIA1A
        LR A,4                  ; to the right: from the old one on
        STB ANO
        AI AIMW
        STB ANW
        LDB AIMX
        STB ANL
        BR AIA4
AIA1A:  CLR                     ; to the left: from the new one on
        STB ANO
        LR A,4
        COM
        INC
        AI AIMW
        STB ANW
        LR A,0
        STB ANL
        BR AIA4
AIA2:   PI AIMOUT               ; elsewhere: off there first
AIA3:   CLR
        STB ANO
        LIS AIMW
        STB ANW
        LDB ANX
        STB ANL
AIA4:   LDB ANX                 ; it is there now
        STB AIMX
        LDB ANY
        STB AIMY
        STB ANR
        LDB ANS
        STB AIMSTP
        LIS 1
        STB AIMON
        PI AIMRWS
        LEAVE

AIMOUT: ENTER
        LDB AIMON
        NI 0FFH
        BZ AIO9
        CLR
        STB AIMON
        LDB ANS                 ; (AIMAT's: kept)
        STB HTMP+15
        LI 0FFH
        STB ANO
        LIS AIMW
        STB ANW
        LDB AIMX
        STB ANL
        LDB AIMY
        STB ANR
        LDB AIMSTP
        STB ANS
        PI AIMRWS
        LDB HTMP+15
        STB ANS
AIO9:   LEAVE

; AIMRWS -- its rows, from ANR by ANS: ANW pixels from column ANL, the mark
;   at ANO in them, what is under round it.
AIMRWS: ENTER
        CLR
        STB ANUP
AIR1:   LDB ANW
        LR 2,A
        DCI HTMP
AIR2:   LIS 1
        ST
        DS 2
        BNZ AIR2
        LDB ANO
        CI 0FFH
        BZ AIR6
        DCI HTMP
        ADC
        XDC
        LDB ANUP                ; its art's row
        LR 1,A
        SL 1
        SL 1
        AS 1
        DCI AIMART
        ADC
        LIS AIMW
        LR 2,A
AIR3:   LM
        XDC
        NI 0FFH
        BZ AIR4
        ST
        BR AIR5
AIR4:   LM                      ; (nothing of it here)
AIR5:   XDC
        DS 2
        BNZ AIR3
AIR6:   DCI HTMP
        XDC
        LDB ANL
        LR 5,A
        LDB ANR
        LR 6,A
        LDB ANW
        LR 7,A
        PI SPAN
        LDB ANS
        AS 6
        STB ANR
        INCB ANUP
        CI AIMH
        BNZ AIR1
        LEAVE

; ---------------------------------------------------------------------------
; GAUGE -- the swing gauge filled to r0 (its height over the line, 0 to
;   GGMAX), its falling mark on the picture's row r1 (FF: none): all of it
;   if it is not up, else only the rows that change.
; GAUOUT -- gone.
; GGDRAW -- its row r6 as GAUGLV and GAUGMK have it.  Keeps r6.
; ---------------------------------------------------------------------------
GAUGE:  ENTER
        LR A,1
        STB GGNMK
        LR A,0                  ; the first row filled
        AI GGLOW
        DCI GGROW
        ADCU
        LM
        LR 3,A
        LDB GAUGON
        NI 0FFH
        BNZ GAU2
        LIS 1                   ; not up: every row
        STB GAUGON
        LR A,3
        STB GAUGLV
        LR A,1
        STB GAUGMK
        LIS GGTOP
        LR 6,A
        LI GGTOP+GGROWS
        STB GGNEND
        PI GGRUN
        LEAVE
GAU2:   LDB GAUGLV              ; the rows its top passed
        LR 4,A
        LR A,3
        STB GAUGLV
        XS 4
        BZ GAU5
        LR A,4                  ; from the higher to the lower
        COM
        AS 3                    ; new > old carries
        BC GAU3
        LR A,3
        LR 6,A
        LR A,4
        STB GGNEND
        BR GAU4
GAU3:   LR A,4
        LR 6,A
        LR A,3
        STB GGNEND
GAU4:   PI GGRUN
GAU5:   LDB GAUGMK              ; the mark's rows, new and old
        LR 4,A
        LDB GGNMK
        LR 3,A
        XS 4
        BZ GAU9
        LR A,4
        STB GGN
        LR A,3
        STB GAUGMK
        CI 0FFH
        BZ GAU6
        AI -1
        LR 6,A
        AI 3
        STB GGNEND
        PI GGRUN
GAU6:   LDB GGN
        CI 0FFH
        BZ GAU9
        AI -1
        LR 6,A
        AI 3
        STB GGNEND
        PI GGRUN
GAU9:   LEAVE

; GGRUN -- its rows r6 to GGNEND - 1.
GGRUN:  ENTER
GGR1:   PI GGDRAW
        LR A,6
        INC
        LR 6,A
        LDB GGNEND
        XS 6
        BNZ GGR1
        LEAVE

GGDRAW: ENTER
        LR A,6                  ; its bits: filled from GAUGLV to the line
        COM
        LR 1,A
        LDB GAUGLV
        AS 1                    ; the top > this row carries
        BC GGD1
        LR A,6
        CI GGLINE-1
        BNC GGD1
        DCI GGFILL-GGTOP
        BR GGD2
GGD1:   DCI GGEMPT-GGTOP
GGD2:   LR A,6
        ADC
        LM
        LR 2,A
        DCI GGINK-GGTOP
        LR A,6
        ADC
        LM
        LR 3,A
        DCI HTMP                ; eight pixels of it
        LIS 8
        LR 4,A
GGD3:   LR A,2
        NI 080H
        LR A,3
        BNZ GGD4
        LI CV0
GGD4:   ST
        LR A,2
        SL 1
        LR 2,A
        DS 4
        BNZ GGD3
        LI CV0                  ; the strip beside it
        ST
        ST
        ST
        ST
        LDB GAUGMK              ; ... with the mark: a point to the left
        CI 0FFH
        BZ GGD6
        COM
        INC
        AS 6                    ; this row - the mark's
        BZ GGD5
        INC
        CI 2
        BNC GGD6
        DCI HTMP+10
        LI CV1
        ST
        ST
        BR GGD6
GGD5:   DCI HTMP+9
        LI CV1
        ST
        ST
        ST
GGD6:   DCI HTMP
        XDC
        CLR
        LR 5,A
        LIS GGWIDE
        LR 7,A
        PI SPAN
        LEAVE

GAUOUT: ENTER
        LDB GAUGON
        NI 0FFH
        BZ GAO9
        CLR
        STB GAUGON
        LIS GGTOP
        LR 6,A
GAO1:   DCI HTMP
        LIS GGWIDE
        LR 7,A
        LR 2,A
GAO2:   LIS 1
        ST
        DS 2
        BNZ GAO2
        DCI HTMP
        XDC
        CLR
        LR 5,A
        PI SPAN
        LR A,6
        INC
        LR 6,A
        CI GGTOP+GGROWS
        BNZ GAO1
GAO9:   LEAVE
