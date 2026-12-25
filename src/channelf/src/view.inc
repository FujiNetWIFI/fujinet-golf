; ---------------------------------------------------------------------------
; view.inc -- the picture: the server's scene decoded as it comes
; (docs/PROTOCOL.md, the free family), and the pixels under what moves on
; it. A pixel is written only when what it shows changes. Resident.
;
; The console writes its video memory a pixel at a time: the value to port
; 1, the column to port 4, the row (and the tone bits) to port 5, a $60 then
; $50 strobe to port 0, then no port write for SETTLE clocks (flags.inc; the
; rigs' settle guard fails any run that writes sooner).
;
; PIC (ram.inc) holds a byte a pixel: what shows (bits 7-6, the port-1
; code), what is there under the aim mark, the ball and the gauge (5-4), the
; class of the ground (3-0). While VMODE is VM_PIC the screen shows bits
; 7-6 of it; with a screen of words up only PIC changes, and FSHOW paints it
; whole when the picture comes back.
;
; A class is painted from FILLS (look.inc): for each kind of picture, row
; and 3 and class, eight pixels of it, whole PIC bytes. Those of a run of
; two values go into r16-r23, and the ISAR walks them with the columns: its
; low digit is the column's low three bits, and it wraps by itself.
; ---------------------------------------------------------------------------

VM_WORDS EQU 0                  ; VMODE: a screen of words (or nothing)
VM_PIC   EQU 1                  ;   the picture is on the screen

; NOPs after a strobe: the loops spend 100 and 114 (VROWK's two; the first
; one 150 to the next run's OUTS 1), 76 (FSHOW) and 86 (FHIDE) clocks from
; the $50 to the next pixel's first port write.
PADF    EQU ((SETTLE-100+3)/4)*(SETTLE>100)
PADR    EQU ((SETTLE-120+3)/4)*(SETTLE>120)
PADS    EQU ((SETTLE-76+3)/4)*(SETTLE>76)
PADE    EQU ((SETTLE-86+3)/4)*(SETTLE>86)

; PADDR -- H = DC0 = the pixel (r5, r6) of PIC.  Clobbers A.
PADDR   MACRO
        LR A,6
        SR 1
        AI PIC>>8
        LR 10,A
        LR A,6                  ; row & 1 to bit 7
        SL 4
        SL 1
        SL 1
        SL 1
        AS 5
        LR 11,A
        LR DC,H
        ENDM

; ---------------------------------------------------------------------------
; VBEGIN -- scene r0 begins: whatever was arriving is dropped, and what
;   moves on the picture is as good as gone (every row is drawn again).
;   Leaf.  Clobbers A, DC0.
; ---------------------------------------------------------------------------
VBEGIN: LR A,0
        STB VSV
        CLR                     ; VWHOLE, VHN, VROW, VCOL, VRUNN, VRUNK
        ST
        ST
        ST
        ST
        ST
        ST
        COM                     ; VBIG: none
        ST
        CLR                     ; VOFF
        ST
        ST
        STB PLACED
        STB AIMON
        STB BALLSZ
        STB BLOLD
        STB GAUGON
        COM
        STB POSED
        POP

; ---------------------------------------------------------------------------
; VFEED -- VLEFT bytes of the scene at VPTR: its header into VHDR, then the
;   rows, each drawn as its last run comes.
;     the loop: r6 bytes left + 1, DC1 at them; DC0 RUNBUF at the row's next
;     run, r8 the row's pixels so far, r3 its runs, r4 a long run's class
;     waiting for its length (FF: none), r5 a run's class (x 8)
; ---------------------------------------------------------------------------
VFEED:  ENTER
VFH:    LDB VHN                 ; the header first
        CI SCENE_HDR-1
        BNC VFB
        LDB VLEFT
        NI 0FFH
        BNZ VFH1
        LEAVE
VFH1:   AI -1
        STB VLEFT
        DCI VPTR
        LM
        LR QU,A
        LM
        LR QL,A
        LR DC,Q
        LM
        LR 1,A
        LR Q,DC
        DCI VPTR
        LR A,QU
        ST
        LR A,QL
        ST
        LDB VHN
        LR 2,A
        INC
        STB VHN
        LR A,2
        DCI VHDR
        ADC
        LR A,1
        ST
        BR VFH
VFB:    LDB VROW                ; every row here: the rest is nobody's
        CI FH-1
        BC VFLD
        LEAVE
VFLD:   DCI VPTR                ; the loop's registers
        LM
        LR QU,A
        LM
        LR QL,A
        LM                      ; (VLEFT follows VPTR)
        INC
        LR 6,A
        LR DC,Q
        XDC
        LDB VBIG
        LR 4,A
        DCI VCOL
        LM
        LR 8,A
        LM                      ; (VRUNN follows VCOL)
        LR 3,A
        SL 1
        DCI RUNBUF
        ADCU                    ; (up to 204: past ADC's range)
VF1:    DS 6
        JZ VFOUT
        XDC
        LM
        XDC
        LR 1,A
        LR A,4                  ; a long run's length?
        CI 0FFH
        BNZ VFBIG
        LR A,1
        CI 0EFH
        JNC VFREP               ; F0 on: the row above again
        NI 0F0H
        SR 1
        LR 5,A                  ; class * 8
        LR A,1
        NI 00FH
        BNZ VFRUN
        LR A,5                  ; n 0: its length is the next byte
        LR 4,A
        BR VF1
VFBIG:  LR 5,A
        LI 0FFH
        LR 4,A
        LR A,1
        CI 0EFH                 ; (past 255: no picture is as wide)
        BC VFB1
        LI 0EFH
VFB1:   AI 16
VFRUN:  LR 1,A                  ; r5's run of r1 pixels ...
        LR A,8                  ; ... no more than the row has room for
        COM
        AI FW+1
        LR 0,A
        COM
        AS 1                    ; r1 > room carries
        BNC VFR1
        LR A,0
        LR 1,A
VFR1:   LR A,5
        ST
        LR A,1
        ST
        LR A,3
        INC
        LR 3,A
        LR A,8
        AS 1
        LR 8,A
        CI FW-1
        BC VF1
        LR A,3                  ; the row is whole
        STB VRUNK
        LIS 1
VFDRAW: STB VCOL                ; (VCOL: how many times)
        XDC                     ; what is left, kept across the drawing
        LR Q,DC
        DCI VPTR
        LR A,QU
        ST
        LR A,QL
        ST
        LR A,6
        AI -1
        ST
        LR A,4
        STB VBIG
VFD1:   PI VROWD
        INCB VROW
        CI FH-1
        BNC VFWHOL
        DECB VCOL
        BNZ VFD1
        CLR                     ; the next row begins
        STB VRUNN
        JMP VFLD
VFWHOL: CLR                     ; ... or there is none: the scene is whole
        STB VCOL
        STB VRUNN
        LIS 1
        STB VWHOLE
        LEAVE
VFREP:  LR A,1                  ; F0+k: k+1 times
        NI 00FH
        INC
        BR VFDRAW
VFOUT:  DCI VCOL                ; no more for now
        LR A,8
        ST
        LR A,3
        ST
        LR A,4
        STB VBIG
        CLR
        STB VLEFT
        LEAVE

; ---------------------------------------------------------------------------
; VROWD -- the runs in RUNBUF (VRUNK of them) drawn as row VROW: its palette
;   first, then every pixel whose byte in PIC changes.
; ---------------------------------------------------------------------------
VROWD:  ENTER
        LIS PALLAND             ; its palette: the land's on a map, and from
        LR 2,A                  ;  the horizon down
        LDB VHDR+SN_KIND
        CI SK_MAP
        BZ VRD1
        LDB VROW
        LR 1,A
        LDB VHDR+SN_HORIZON
        CI NO_HORIZON
        BZ VRD1
        COM                     ; row >= horizon: the land
        INC
        BZ VRD1
        AS 1
        BC VRD1
        LIS PALSKY
        LR 2,A
VRD1:   LDB VROW
        DCI PICPAL
        ADC
        LR A,2
        ST
        LDB VMODE
        NI 0FFH
        BZ VRD3
        LDB VROW
        AI FY0
        LR 0,A
        LR 1,A
        CI FY0                  ; (the rows over the picture go with its first)
        BNZ VRD2
        CLR
        LR 0,A
VRD2:   PI PALSET
VRD3:   LDB VHDR+SN_KIND        ; Q = the fills of its kind for row & 3
        CI SK_MAP
        BC VRD4
        CLR
VRD4:   SL 1
        SL 1
        SL 1
        LR 1,A
        LDB VROW
        NI 3
        SL 1
        AS 1
        DCI FILROW
        ADC
        LM
        LR QU,A
        LM
        LR QL,A
        PI VROWK
        LEAVE

; VROWK -- the row's pixels.  Leaf.  Clobbers A, r0-r8, H, DCs, the ISAR.
;   A run of one value (nearly all are) keeps its byte in r1 and the value
;   on port 1: 130 clocks a pixel written, 100 from its strobe to the next
;   OUTS 4. One of two values has its eight pixels in r16-r23: 164, and 120
;   to the next OUTS 1. A pixel that is the same already: 46 and 58.
VROWK:  LDB SNDB                ; the row, once: port 5
        LR 4,A
        LDB VROW
        LR 1,A
        AI FY0
        COM
        NI 03FH
        AS 4
        OUTS 5
        LI 060H
        LR 0,A
        LI 050H
        LR 3,A
        LI (~FX0)&0FFH          ; r2 = ~column
        LR 2,A
        LDB VMODE
        LR 8,A
        LDB VRUNK
        LR 6,A
        LR A,1                  ; DC0 = PIC + 128 row, DC1 = the runs
        SR 1
        AI PIC>>8
        LR 10,A
        LR A,1
        SL 4
        SL 1
        SL 1
        SL 1
        LR 11,A
        DCI RUNBUF
        XDC
        LR DC,H
VK1:    XDC                     ; a run: its class (x 8), its length
        LM
        LR 5,A
        LM
        LR 7,A
        XDC
        LR H,DC
        LR DC,Q                 ; its fill: one value in this row?
        LR A,5
        ADC
        LM
        LR 1,A
        CM
        BNZ VK5
        CM
        BNZ VK5
        CM
        BNZ VK5
        LR DC,H
        LR A,8                  ; not on the screen: PIC alone
        NI 0FFH
        BZ VKM
        LR A,1
        OUTS 1
VK2:    LM
        XS 1
        BZ VK3                  ; the same
        LI 0FFH
        ADC
        LR A,1
        ST
        LR A,2
        OUTS 4
        LR A,0
        OUTS 0                  ; $60
        LR A,3
        OUTS 0                  ; $50: the strobe
        NOPS PADF
VK3:    DS 2
        DS 7
        BNZ VK2
        DS 6
        BNZ VK1
VK4:    NOPS (SETTLE-20+3)/4    ; (the next row's palette may be next)
        POP
VKM:    LR A,1
        ST
        DS 2
        DS 7
        BNZ VKM
        DS 6
        BNZ VK1
        POP
VK5:    LR DC,Q                 ; two values: its eight pixels into r16-r23
        LR A,5
        ADC
        LISU 2
        LISL 0
        LM
        LR I,A
        LM
        LR I,A
        LM
        LR I,A
        LM
        LR I,A
        LM
        LR I,A
        LM
        LR I,A
        LM
        LR I,A
        LM
        LR I,A
        LR DC,H
        LR A,2                  ; the ISAR at this column's: r16 + its low bits
        COM
        AI 0FFH&(-FX0)
        NI 7
        AI 16
        LR IS,A
        LR A,8
        NI 0FFH
        BZ VKN
VK6:    LM
        XS S
        BZ VK8                  ; the same
        NI 0C0H
        BZ VK7                  ; it shows the same
        LI 0FFH
        ADC
        LR A,S
        ST
        OUTS 1
        LR A,2
        OUTS 4
        LR A,0
        OUTS 0
        LR A,3
        OUTS 0
        NOPS PADR
VK8:    LR A,I                  ; the next column
        DS 2
        DS 7
        BNZ VK6
VK9:    DS 6
        JNZ VK1
        BR VK4
VK7:    LI 0FFH
        ADC
        LR A,S
        ST
        BR VK8
VKN:    LR A,I
        ST
        DS 2
        DS 7
        BNZ VKN
        BR VK9

; ---------------------------------------------------------------------------
; VBLANK -- no picture from row r1 (0-46) down: a pale field on the land's
;   palette, only in memory (the screen has words: FSHOW paints it).  Leaf.
;   Clobbers A, r0-r2, H, DC0.
; ---------------------------------------------------------------------------
VBLANK: LR A,1                  ; PIC + 128 row
        SR 1
        AI PIC>>8
        LR 10,A
        LR A,1
        SL 4
        SL 1
        SL 1
        SL 1
        LR 11,A
        LR DC,H
        LR A,1                  ; the rows left
        COM
        AI FH+1
        LR 2,A
        NI 0FFH
        BZ VBLX
        LR 0,A
VBL1:   LI 128
        LR 1,A
VBL2:   LI CV0+(CV0>>2)+C_FAIRWAY
        ST
        DS 1
        BNZ VBL2
        DS 0
        BNZ VBL1
        LR A,2                  ; their palettes
        COM
        INC
        AI FH
        DCI PICPAL
        ADC
VBL3:   LIS PALLAND
        ST
        DS 2
        BNZ VBL3
VBLX:   POP

; ---------------------------------------------------------------------------
; A pixel of the picture (r5, r6), which must be on it.  Leaves.
;   PXPUT  shows code r1 (what moves on the picture)
;   PXOFF  shows what is under it again
;   PXSET  is code r1 from now on, also underneath (the pin, the golfer)
;   Clobber A, r1, r4, H, DC0.  150 clocks and more from one's strobe to
;   the next one's first port write.
; ---------------------------------------------------------------------------
PXOFF:  PADDR
        LM
        LR 4,A
        SL 1
        SL 1
        NI 0C0H
        LR 1,A
        BR PXP1
PXPUT:  PADDR
        LM
        LR 4,A
PXP1:   LR A,4                  ; it shows that already?
        XS 1
        NI 0C0H
        BZ PXPX
        LR A,4
        NI 03FH
        AS 1
PXP2:   LR DC,H
        ST
        DCI VMODE
        LM
        NI 0FFH
        BZ PXPX
        LR A,1
        OUTS 1
        LR A,5
        AI FX0
        COM
        OUTS 4
        DCI SNDB
        LM
        LR 4,A
        LR A,6
        AI FY0
        COM
        NI 03FH
        AS 4
        OUTS 5
        LI 060H
        OUTS 0
        LI 050H
        OUTS 0
PXPX:   POP

PXSET:  PADDR
        LM
        LR 4,A
        NI 00FH                 ; the new byte: the code twice, the class
        AS 1
        LR 0,A
        LR A,1
        SR 1
        SR 1
        AS 0
        LR 0,A
        LR DC,H
        ST
        LR A,4                  ; what shows changes?
        XS 1
        NI 0C0H
        BZ PXPX
        LR A,0
        BR PXP2

; ---------------------------------------------------------------------------
; FSHOW -- the picture onto the screen, whose picture area is all value 0
;   (its rows of words blank): each row's palette, then its pixels that are
;   not value 0; VM_PIC.
; FHIDE -- the picture off it: those pixels 0 again; VM_WORDS.  PIC keeps it.
; ---------------------------------------------------------------------------
FSHOW:  ENTER
        CLR
        LR 6,A
FSH1:   LR A,6                  ; the row's palette (and the rows over the first)
        DCI PICPAL
        ADC
        LM
        LR 2,A
        LR A,6
        AI FY0
        LR 0,A
        LR 1,A
        CI FY0
        BNZ FSH2
        CLR
        LR 0,A
FSH2:   LR A,6
        STB VPTR                ; (PALSET spends r3-r8)
        PI PALSET
        LDB VPTR
        LR 6,A
        PI FROW0
        LI 0FFH                 ; the pixels as they are
        LR 8,A
        PI FROWK
        LR A,6
        INC
        LR 6,A
        CI FH-1
        BC FSH1
        LIS VM_PIC
        STB VMODE
        LEAVE

FHIDE:  ENTER
        LDB VMODE
        NI 0FFH
        BNZ FHD0
        LEAVE
FHD0:   CLR
        LR 6,A
FHD1:   PI FROW0
        PI FROWE
        LR A,6
        INC
        LR 6,A
        CI FH-1
        BC FHD1
        CLR
        STB VMODE
        LEAVE

; FROW0 -- row r6 made ready: port 5; r0 $60, r3 $50, r2 ~column, r7 its
;   pixels, DC0 at them.  Leaf.  Clobbers A, r4, H.
FROW0:  LDB SNDB
        LR 4,A
        LR A,6
        AI FY0
        COM
        NI 03FH
        AS 4
        OUTS 5
        LI 060H
        LR 0,A
        LI 050H
        LR 3,A
        LI (~FX0)&0FFH
        LR 2,A
        LR A,6
        SR 1
        AI PIC>>8
        LR 10,A
        LR A,6
        SL 4
        SL 1
        SL 1
        SL 1
        LR 11,A
        LR DC,H
        LI FW
        LR 7,A
        POP

; FROWK -- its pixels that are not value 0 written.  Leaf.
FROWK:  LM
        NI 0C0H
        CI CV0
        BZ FRK2
        OUTS 1
        LR A,2
        OUTS 4
        LR A,0
        OUTS 0
        LR A,3
        OUTS 0
        NOPS PADS
FRK2:   DS 2
        DS 7
        BNZ FROWK
        NOPS (SETTLE-20+3)/4
        POP

; FROWE -- those pixels written 0.  Leaf.
FROWE:  LM
        NI 0C0H
        CI CV0
        BZ FRE2
        LI CV0
        OUTS 1
        LR A,2
        OUTS 4
        LR A,0
        OUTS 0
        LR A,3
        OUTS 0
        NOPS PADE
FRE2:   DS 2
        DS 7
        BNZ FROWE
        NOPS (SETTLE-20+3)/4
        POP
