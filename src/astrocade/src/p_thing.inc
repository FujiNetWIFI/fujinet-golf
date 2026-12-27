; p_thing.inc -- what is drawn on the picture: the golfer, the aim mark,
; the ball, the swing gauge and its mark. (The view's page: after p_view.inc.)
;
; The machine has no sprites: these are pixels of the picture, each thing
; keeping the bytes under it. They are layers, bottom to top the golfer,
; the aim mark, the ball: TOFF takes off those that are on, top first, and
; TON puts on those that are wanted, bottom first. The game says where
; they are (GFON.., AMON.., BLON..) and calls TOFF before it changes
; anything, TON after.
;
; A pixel's two bits pick one of its band's four colours on its side of
; the boundary, so a thing is drawn in the slot that holds its colour on
; that row and side (the server gives the bands those colours where the
; things stand): the ball and the aim mark white; the golfer the colour of
; whose shot it is, else white; and where a side has neither, the lightest
; colour it has (LTAB). PALAT finds a row's colours by going down the
; bands' table as the raster's interrupts do.
;
; The gauge stands in the picture's left eight pixels. While it is up
; (FL_GAUGE) the boundary is at its right edge all down the picture and
; the left's four registers are its own: black, black, the swing's green,
; and red, which becomes blue once the beam is in the green. The
; interrupts are the same ones, and as quick: it is the table they go
; through that changes, where it stands (GXFORM): a write to the left's
; colours writes what the gauge has there, the first of them in the green
; brings the blue, and a write to the boundary leaves it at the gauge's
; edge. What those writes were is kept, and put back when the gauge comes
; down. So everything right of the gauge is drawn in the right's slots
; while it is up: GAUGEUP and GAUGEDN take the things off and put them on
; again.

        JP      TOFF            ; E_TOFF: the things off the picture
        JP      TON             ; E_TON: on again, where the game says
        JP      GAUGEUP         ; E_GUP: the gauge up: B its fill, C its mark
        JP      GAUGEDN         ; E_GDN: down
        JP      AOFF            ; E_AOFF: the ball and the aim mark off
        JP      AON             ; E_AON: on again
        JP      BOFF            ; E_BOFF: the ball off
        JP      BON             ; E_BON: on again
        JP      RESEAT          ; E_SEAT: the bands' colour B becomes C

TH_GOLF EQU     1               ; TDRAWN: what is on the picture now
TH_AIM  EQU     2
TH_BALL EQU     4
TH_MARK EQU     8

; ---- a row's colours ---------------------------------------------------------------
; PALAT: PAL (the eight registers, by number) and PSPL (the boundary's
; byte) as row A of the picture is shown. Goes on from the row it last
; found where it can; PALNEW is set if they are not that row's. Clobbers
; A, BC, DE, HL.
PALAT:  LD      C,A
        LD      A,(PALROW)
        CP      C
        RET     Z
        JR      C,PAL2
        LD      HL,TOPBLK+7     ; from the top: the first band's (register 7
        LD      DE,PAL          ;  is its first byte)
        LD      B,8
PAL1:   LD      A,(HL)
        LD      (DE),A
        DEC     HL
        INC     DE
        DJNZ    PAL1
        LD      A,(TOPBLK+8)
        LD      (PSPL),A
        LD      HL,BANDT
        LD      (PALP),HL
        LD      A,1
        LD      (PALNEW),A
PAL2:   LD      A,C
        LD      (PALROW),A
        ADD     A,A
        ADD     A,BNDSCN0
        LD      C,A             ; a band whose scanline is no later than this
        LD      HL,(PALP)       ;  has begun
PAL3:   LD      A,C
        CP      (HL)
        JR      C,PAL8
        LD      A,1
        LD      (PALNEW),A
        INC     HL
        LD      B,(HL)
        INC     HL
        INC     B
        DEC     B
        JR      Z,PAL3
PAL4:   LD      A,(HL)          ; a write: its port, its value
        INC     HL
        CP      HORCB
        JR      Z,PAL5
        AND     7
        ADD     A,PAL AND 0FFH
        LD      E,A
        LD      A,PAL/256
        ADC     A,0
        LD      D,A
        LD      A,(HL)
        LD      (DE),A
        JR      PAL6
PAL5:   LD      A,(HL)
        LD      (PSPL),A
PAL6:   INC     HL
        DJNZ    PAL4
        JR      PAL3
PAL8:   LD      (PALP),HL
        RET

; ROWVAL: VALR and VALL: a byte of the pixel value a thing of colour TINK
; is drawn in on the row PALAT found, right of the boundary and left of it
; (the slot that holds TINK, else the one that holds TALT, 0FFH: no second
; choice, else the lightest), and DSPL, the boundary in bytes: 0 while the
; gauge is up, when every pixel is the right's. Clobbers A, BC, DE, HL.
ROWVAL: LD      HL,PAL
        CALL    SIDEV
        LD      (VALR),A
        LD      HL,PAL+4
        CALL    SIDEV
        LD      (VALL),A
        LD      A,(FLAGS)
        AND     FL_GAUGE
        LD      A,0
        JR      NZ,RWV1
        LD      A,(PSPL)
        AND     3FH
RWV1:   LD      (DSPL),A
        XOR     A
        LD      (PALNEW),A
        RET
SIDEV:  LD      A,(TINK)
        CALL    FIND4
        JR      NC,SDV5
        LD      A,(TALT)
        CP      0FFH
        JR      Z,SDV1
        CALL    FIND4
        JR      NC,SDV5
SDV1:   LD      BC,4*256        ; the lightest: C the best so far, the lowest
        LD      D,0             ;  slot of those alike
SDV2:   PUSH    HL
        PUSH    DE
        LD      E,(HL)
        LD      D,0
        LD      HL,LTAB
        ADD     HL,DE
        LD      A,(HL)
        POP     DE
        POP     HL
        LD      E,A             ; this one's lightness
        LD      A,B
        CP      4
        JR      Z,SDV3          ; (the first)
        LD      A,C
        CP      E
        JR      NC,SDV4
SDV3:   LD      C,E
        LD      A,4
        SUB     B
        LD      D,A
SDV4:   INC     HL
        DJNZ    SDV2
        LD      A,D
SDV5:   LD      E,A             ; the value in each of the byte's four pixels
        ADD     A,A
        ADD     A,A
        OR      E
        LD      E,A
        RLCA
        RLCA
        RLCA
        RLCA
        OR      E
        RET
; FIND4: the slot (0-3) of colour A among the four at HL: carry clear and A
; the slot, or carry set. Preserves HL.
FIND4:  PUSH    HL
        LD      B,4
        LD      C,A
FND1:   LD      A,(HL)
        CP      C
        JR      Z,FND2
        INC     HL
        DJNZ    FND1
        POP     HL
        SCF
        RET
FND2:   LD      A,4
        SUB     B
        POP     HL
        OR      A
        RET

; RESEAT: every register the picture's bands give colour B is given colour
; C: the golfer's colour is the seat's whose shot it is, and that may be
; another's on the same picture. (The pixels drawn in it stay as they are:
; it is the registers that change.) Nothing while no picture shows, or the
; gauge has the table. Clobbers A, D, HL.
RESEAT: LD      A,(VWHOLE)
        OR      A
        RET     Z
        LD      A,(FLAGS)
        AND     FL_GAUGE
        RET     NZ
        LD      HL,TOPBLK
        LD      D,8
RST1:   LD      A,(HL)
        CP      B
        JR      NZ,RST2
        LD      (HL),C
RST2:   INC     HL
        DEC     D
        JR      NZ,RST1
        LD      HL,BANDT
RST3:   LD      A,(HL)
        INC     HL
        CP      UNDSCAN
        JR      Z,RST6
        LD      D,(HL)
        INC     HL
        INC     D
        DEC     D
        JR      Z,RST3
RST4:   LD      A,(HL)          ; a write: a colour's (ports 0-7)?
        INC     HL
        CP      8
        JR      NC,RST5
        LD      A,(HL)
        CP      B
        JR      NZ,RST5
        LD      (HL),C
RST5:   INC     HL
        DEC     D
        JR      NZ,RST4
        JR      RST3
RST6:   LD      A,0FFH
        LD      (PALROW),A
        RET

; ---- a thing's picture -------------------------------------------------------------
; DRAWBM: rows of bits at HL (BMW bytes a row, bit 7 of the first the
; leftmost pixel), BMR rows of them, their left pixel at column BMX and top
; row BMY, in colour TINK (TALT, the lightest). Rows under the picture and
; pixels past its right edge are left out. Clobbers all, and IY.
DRAWBM: LD      A,1
        LD      (PALNEW),A      ; (the colour asked for may be another)
        LD      A,(BMR)
        OR      A
        RET     Z
        LD      B,A
        LD      A,(BMY)
        LD      D,A
DBM1:   PUSH    BC              ; the rows left
        PUSH    DE              ; D = the row
        PUSH    HL              ; its art
        LD      A,D
        CP      PICH
        JR      NC,DBM8
        CALL    PALAT
        LD      A,(PALNEW)
        OR      A
        CALL    NZ,ROWVAL
        POP     HL
        POP     DE
        PUSH    DE
        PUSH    HL
        PUSH    HL
        POP     IY              ; IY = the row's art
        LD      A,D
        ADD     A,PICLN
        LD      D,A
        LD      A,(BMX)
        RRCA
        RRCA
        AND     3FH
        LD      E,A
        LD      (DBCOL),A
        CALL    LINEAD
        LD      BC,SCR
        ADD     HL,BC           ; HL = the screen's byte
        LD      A,(DBCOL)
        CALL    DBVAL           ; E = the value's byte there
        PUSH    HL
        LD      A,(BMX)
        AND     3
        ADD     A,PIXMSK AND 0FFH
        LD      L,A
        LD      A,PIXMSK/256
        ADC     A,0
        LD      H,A
        LD      C,(HL)          ; C = the first pixel's two bits
        POP     HL
        LD      A,(BMW)
DBM2:   LD      (DBN),A
        LD      D,(IY+0)
        INC     IY
        LD      B,8
DBM3:   SLA     D
        JR      NC,DBM4
        LD      A,(HL)          ; a pixel: the value's bits where the mask is
        XOR     E
        AND     C
        XOR     (HL)
        LD      (HL),A
DBM4:   RRC     C               ; the next pixel's bits; from the last of a
        RRC     C               ;  byte (carry), the next byte's first
        JR      NC,DBM5
        INC     HL
        LD      A,(DBCOL)
        INC     A
        LD      (DBCOL),A
        CP      BYTEPL
        JR      Z,DBM8          ; (the line's end)
        CALL    DBVAL
DBM5:   DJNZ    DBM3
        LD      A,(DBN)
        DEC     A
        JR      NZ,DBM2
DBM8:   POP     HL              ; the next row's art
        LD      A,(BMW)
        LD      E,A
        LD      D,0
        ADD     HL,DE
        POP     DE
        INC     D
        POP     BC
        DEC     B
        JP      NZ,DBM1
        RET
; DBVAL: E = the thing's value in the screen's byte A of the line: the
; left's before the boundary. Preserves BC, D, HL.
DBVAL:  PUSH    HL
        LD      HL,DSPL
        CP      (HL)
        LD      A,(VALR)
        JR      NC,DBV1
        LD      A,(VALL)
DBV1:   LD      E,A
        POP     HL
        RET
PIXMSK: DB      0C0H,30H,0CH,03H

; BOXIO: the bytes of a box of the picture to or from a buffer: the box at
; IX (its first byte's column, its top row, its bytes a row, its rows),
; the buffer at HL; carry clear: the picture's bytes into the buffer; set:
; back from it. A box is all inside the picture (BOXSET makes it so).
; Clobbers A, BC, DE, HL.
BOXIO:  PUSH    AF
        PUSH    HL
        LD      A,(IX+1)
        ADD     A,PICLN
        LD      D,A
        LD      E,(IX+0)
        CALL    LINEAD
        LD      DE,SCR
        ADD     HL,DE
        EX      DE,HL           ; DE = the picture's first byte of it
        POP     HL              ; HL = the buffer
        POP     AF
        LD      B,(IX+3)
BXI1:   PUSH    BC
        PUSH    DE
        LD      C,(IX+2)
        LD      B,0
        JR      C,BXI2
        EX      DE,HL           ; the picture's into the buffer
        LDIR
        EX      DE,HL
        JR      BXI3
BXI2:   LDIR                    ; the buffer's into the picture
BXI3:   POP     DE
        PUSH    AF
        LD      A,E
        ADD     A,BYTEPL
        LD      E,A
        JR      NC,BXI4
        INC     D
BXI4:   POP     AF
        POP     BC
        DJNZ    BXI1
        RET

; BOXSET: the box at IX for a thing whose left pixel is column BMX, top row
; BMY, BMR rows, A bytes wide at the most: its first byte's column, the top
; row and the rows clipped to the picture, the bytes to the line's end.
; Clobbers A, BC.
BOXSET: LD      C,A
        LD      A,(BMX)
        RRCA
        RRCA
        AND     3FH
        LD      (IX+0),A
        LD      B,A
        LD      A,BYTEPL
        SUB     B               ; the bytes to the line's end
        CP      C
        JR      C,BXS1
        LD      A,C
BXS1:   LD      (IX+2),A
        LD      A,(BMY)
        LD      (IX+1),A
        LD      B,A
        LD      A,PICH
        SUB     B               ; the rows to the picture's end
        JR      NC,BXS2
        XOR     A
BXS2:   LD      C,A
        LD      A,(BMR)
        CP      C
        JR      C,BXS3
        LD      A,C
BXS3:   LD      (IX+3),A
        RET

; ---- the layers ---------------------------------------------------------------------
; TOFF: every thing that is on comes off, the top one first. AOFF: the
; ball and the aim mark only (the golfer stays: the aim mark moves). BOFF:
; the ball only (it flies). Clobber all, and IX.
TOFF:   CALL    AOFF
        LD      HL,TDRAWN
        BIT     0,(HL)
        RET     Z
        RES     0,(HL)
        LD      IX,GFBOX
        LD      HL,GFSAVE
        JP      BOXBACK
AOFF:   CALL    BOFF
        LD      HL,TDRAWN
        BIT     1,(HL)
        RET     Z
        RES     1,(HL)
        LD      IX,AMBOX
        LD      HL,AMSAVE
        JP      BOXBACK
BOFF:   LD      HL,TDRAWN
        BIT     2,(HL)
        RET     Z
        RES     2,(HL)
        LD      IX,BLBOX
        LD      HL,BLSAVE
        JP      BOXBACK
BOXBACK: LD     A,(IX+3)
        OR      A
        RET     Z
        SCF
        JP      BOXIO

; TON: the things that are wanted go on, the bottom one first: the golfer
; (GFON: his pose GFPOSE, his left GFX, his top GFY), the aim mark (AMON:
; its middle AMX on row AMY), the ball (BLON: its size 1 to 3, its left
; BLX, its foot's row BLY). Nothing while a picture is not whole.
; AON: the aim mark and the ball only; BON: the ball. (What is on already
; is not put on again.) Clobber all, and IX, IY.
TON:    LD      A,(VWHOLE)
        OR      A
        RET     Z
        LD      A,(TDRAWN)
        AND     TH_GOLF
        JR      NZ,TON2
        LD      A,(GFON)
        OR      A
        JR      Z,TON2
        LD      A,(GFX)
        LD      (BMX),A
        LD      A,(GFY)
        LD      (BMY),A
        LD      A,GOLFH
        LD      (BMR),A
        LD      A,2
        LD      (BMW),A
        LD      IX,GFBOX
        LD      A,5
        CALL    BOXSET
        LD      HL,GFSAVE
        CALL    BOXKEEP
        LD      A,(SHSEAT)      ; the colour of whose shot it is, else white
        AND     SEATS-1
        LD      E,A
        LD      D,0
        LD      HL,SEATC
        ADD     HL,DE
        LD      A,(HL)
        LD      (TINK),A
        LD      A,07H
        LD      (TALT),A
        LD      A,(GFPOSE)      ; his pose's rows: 32 bytes each
        RRCA
        RRCA
        RRCA
        AND     0E0H
        LD      E,A
        LD      D,0
        LD      HL,GOLFART
        ADD     HL,DE
        CALL    DRAWBM
        LD      HL,TDRAWN
        SET     0,(HL)
        JR      TON2
AON:    LD      A,(VWHOLE)
        OR      A
        RET     Z
TON2:   LD      A,07H           ; the rest are white
        LD      (TINK),A
        LD      A,0FFH
        LD      (TALT),A
        LD      A,(TDRAWN)
        AND     TH_AIM
        JR      NZ,TON4
        LD      A,(AMON)
        OR      A
        JR      Z,TON4
        LD      A,(AMX)         ; all of it inside the picture
        CP      1
        JR      NC,TON3A
        LD      A,1
TON3A:  CP      PICW-1
        JR      C,TON3B
        LD      A,PICW-2
TON3B:  DEC     A
        LD      (BMX),A
        LD      HL,AIMART
        LD      C,2
        LD      A,(AMY)
        OR      A
        JR      NZ,TON3C
        INC     HL              ; (on the first row: its point only)
        DEC     C
        INC     A
TON3C:  DEC     A
        LD      (BMY),A
        LD      A,C
        LD      (BMR),A
        LD      A,1
        LD      (BMW),A
        PUSH    HL
        LD      IX,AMBOX
        LD      A,2
        CALL    BOXSET
        LD      HL,AMSAVE
        CALL    BOXKEEP
        POP     HL
        CALL    DRAWBM
        LD      HL,TDRAWN
        SET     1,(HL)
        JR      TON4
BON:    LD      A,(VWHOLE)
        OR      A
        RET     Z
        LD      A,07H
        LD      (TINK),A
        LD      A,0FFH
        LD      (TALT),A
TON4:   LD      A,(TDRAWN)
        AND     TH_BALL
        RET     NZ
        LD      A,(BLON)
        OR      A
        RET     Z
        CP      4               ; (its size: 1 to 3)
        JR      C,TON4A
        LD      A,3
TON4A:  LD      B,A             ; its size
        LD      A,(BLX)
        LD      (BMX),A
        LD      A,(BLY)
        LD      C,1             ; a row; two (the one above its foot) at size 3
        LD      HL,BALL1
        DEC     B
        JR      Z,TON5
        LD      HL,BALL2
        DEC     B
        JR      Z,TON5
        OR      A
        JR      Z,TON5          ; (no row above the first)
        DEC     A
        INC     C
TON5:   LD      (BMY),A
        LD      A,C
        LD      (BMR),A
        LD      A,1
        LD      (BMW),A
        PUSH    HL
        LD      IX,BLBOX
        LD      A,2
        CALL    BOXSET
        LD      HL,BLSAVE
        CALL    BOXKEEP
        POP     HL
        CALL    DRAWBM
        LD      HL,TDRAWN
        SET     2,(HL)
        RET
BOXKEEP: LD     A,(IX+3)
        OR      A
        RET     Z
        JP      BOXIO           ; (carry clear: OR A)
BALL1:  DB      80H,80H         ; a pixel
BALL2:  DB      0C0H,0C0H       ; two side by side

; ---- the gauge ----------------------------------------------------------------------
; GAUGEUP: the gauge up, or drawn again: filled to B rows above the line
; (0 to GMAX), its mark at height C - GLOW - 1 from the line (C 0: no
; mark). The first time, the things come off; then, as a frame ends, the
; left eight pixels of every row are kept, the bands' table and the first
; band's registers become the gauge's, and the gauge is drawn, all ahead
; of the beam; and the things go on again in the right's slots. Nothing
; while a picture's bands are not whole. Clobbers all, and IX, IY.
GAUGEUP: LD     A,(VWHOLE)
        OR      A
        RET     Z
        LD      A,(GLEVEL)
        LD      E,A             ; E = the fill it had
        LD      A,B
        LD      (GLEVEL),A
        LD      A,C
        PUSH    AF              ; (the mark: after the old one is off)
        LD      A,(FLAGS)
        AND     FL_GAUGE
        JR      NZ,GUP3
        POP     AF
        LD      (GMARK),A
        LD      HL,WFLG         ; (GBSAVE is the gauge's now: the commentary in it
        RES     2,(HL)          ;  is gone, WF_TALK)
        CALL    TOFF
        CALL    WAITV
        LD      HL,SCR+PICLN*BYTEPL ; what is under it: two bytes of every row
        LD      DE,GGSAVE
        LD      B,PICH
GUP1:   LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        LD      A,(HL)
        LD      (DE),A
        INC     DE
        LD      A,L
        ADD     A,BYTEPL-1
        LD      L,A
        JR      NC,GUP2
        INC     H
GUP2:   DJNZ    GUP1
        XOR     A
        CALL    GXFORM
        LD      HL,TOPBLK       ; the first band's left four and its boundary:
        LD      DE,GTSAVE       ;  kept, then the gauge's
        LD      BC,4
        LDIR
        LD      A,(TOPBLK+8)
        LD      (DE),A
        AND     0C0H
        OR      GCOLS
        LD      (TOPBLK+8),A
        LD      HL,GLEFT        ; (register 7, the left's slot 3, is first)
        LD      DE,TOPBLK+3
        LD      B,4
GUP2A:  LD      A,(HL)
        LD      (DE),A
        INC     HL
        DEC     DE
        DJNZ    GUP2A
        LD      HL,FLAGS
        SET     6,(HL)          ; FL_GAUGE
        LD      A,0FFH
        LD      (PALROW),A
        LD      DE,PICH-1       ; every row
        CALL    GDRAW
        CALL    TON
        JP      MARKON
GUP3:   PUSH    DE
        CALL    MARKOFF
        POP     DE
        POP     AF
        LD      (GMARK),A
        LD      A,E             ; the rows between the old fill's top and the
        CALL    GTOPROW         ;  new one's
        LD      D,A
        LD      A,(GLEVEL)
        CALL    GTOPROW
        LD      E,A
        CP      D
        JR      Z,GUP5
        JR      NC,GUP4
        LD      E,D
        LD      D,A
GUP4:   CALL    GDRAW
GUP5:   JP      MARKON

; GAUGEDN: the gauge down: the things off; as a frame ends, what was under
; it back, and the bands' table and the first band's registers the
; picture's again; then the things on in their own slots.
GAUGEDN: LD     A,(FLAGS)
        AND     FL_GAUGE
        RET     Z
        CALL    MARKOFF
        CALL    TOFF
        CALL    WAITV
        LD      HL,SCR+PICLN*BYTEPL
        LD      DE,GGSAVE
        LD      B,PICH
GDN1:   LD      A,(DE)
        LD      (HL),A
        INC     HL
        INC     DE
        LD      A,(DE)
        LD      (HL),A
        INC     DE
        LD      A,L
        ADD     A,BYTEPL-1
        LD      L,A
        JR      NC,GDN2
        INC     H
GDN2:   DJNZ    GDN1
        LD      A,1
        CALL    GXFORM
        LD      HL,GTSAVE
        LD      DE,TOPBLK
        LD      BC,4
        LDIR
        LD      A,(HL)
        LD      (TOPBLK+8),A
        LD      HL,FLAGS
        RES     6,(HL)          ; FL_GAUGE
        LD      A,0FFH
        LD      (PALROW),A
        JP      TON

; GXFORM: the later bands' writes to the gauge's (A = 0) or back to the
; picture's (A = 1), where they stand in the table. To the gauge's: a
; write to one of the left's colours writes what the gauge has in that
; register (GLEFT); the first of them in a band at GMIDSC or later becomes
; the write of the blue to the left's slot 3 (its port kept in GMIDPT),
; and those to that slot from then on write the blue; a write to the
; boundary keeps the margins' value and puts the boundary at the gauge's
; edge. The values they had are kept in GBSAVE, in the table's order (the
; decoder holds a scene to GSAVEN of them). Clobbers A, BC, DE, HL.
GXFORM: LD      (GXDIR),A
        XOR     A
        LD      (GXMID),A
        LD      DE,GBSAVE
        LD      HL,BANDT
GXF1:   LD      A,(HL)          ; a band: its scanline
        INC     HL
        CP      UNDSCAN
        RET     Z
        LD      (GXSCAN),A
        LD      B,(HL)
        INC     HL
        INC     B
        DEC     B
        JR      Z,GXF1
GXF2:   LD      A,(HL)          ; a write: its port
        CP      HORCB
        JR      Z,GXF6
        CP      4
        JR      C,GXF8          ; (the right's: as it is)
        LD      C,A
        LD      A,(GXSCAN)      ; the first of the left's in the green
        CP      GMIDSC
        JR      C,GXF3
        LD      A,(GXMID)
        OR      A
        JR      NZ,GXF3
        INC     A
        LD      (GXMID),A
        LD      A,(GXDIR)
        OR      A
        JR      NZ,GXF2A
        LD      A,C             ; ...to the gauge's: it is the blue's
        LD      (GMIDPT),A
        LD      C,COL3L
        LD      (HL),C
        JR      GXF3
GXF2A:  LD      A,(GMIDPT)      ; ...back: the port it had
        LD      (HL),A
GXF3:   INC     HL
        LD      A,(GXDIR)
        OR      A
        JR      NZ,GXF7
        LD      A,(HL)          ; its value kept; the gauge's for that register
        LD      (DE),A
        INC     DE
        LD      A,C
        CP      COL3L
        JR      NZ,GXF4
        LD      A,(GXSCAN)
        CP      GMIDSC
        JR      C,GXF4
        LD      A,(ZONEC+2)     ; (the blue)
        JR      GXF5
GXF4:   PUSH    HL
        LD      A,C
        SUB     4
        ADD     A,GLEFT AND 0FFH
        LD      L,A
        LD      A,GLEFT/256
        ADC     A,0
        LD      H,A
        LD      A,(HL)
        POP     HL
GXF5:   LD      (HL),A
        JR      GXF9
GXF6:   INC     HL              ; the boundary
        LD      A,(GXDIR)
        OR      A
        JR      NZ,GXF7
        LD      A,(HL)
        LD      (DE),A
        INC     DE
        AND     0C0H
        OR      GCOLS
        LD      (HL),A
        JR      GXF9
GXF7:   LD      A,(DE)          ; back: the value it had
        INC     DE
        LD      (HL),A
        JR      GXF9
GXF8:   INC     HL
GXF9:   INC     HL
        DEC     B
        JP      NZ,GXF2
        JP      GXF1

; GTOPROW: A = the picture's row a fill of A rows comes up to (GLINE:
; none). Clobbers DE', HL.
GTOPROW: OR     A
        JR      NZ,GTR1
        LD      A,GLINE
        RET
GTR1:   CP      GMAX+1
        JR      C,GTR2
        LD      A,GMAX
GTR2:   ADD     A,GLOW
        ADD     A,GROWS AND 0FFH
        LD      L,A
        LD      A,GROWS/256
        ADC     A,0
        LD      H,A
        LD      A,(HL)
        RET

; GDRAW: the gauge's eight pixels of rows D to E, filled to GLEVEL: a row
; of it is GEMPTY's bits, or within the fill what they leave (a solid row
; where the empty gauge has only its rails, its rails where it has more);
; a set bit is the row's zone's value, a clear one black. Clobbers all.
GDRAW:  LD      A,E
        INC     A
        LD      (GDEND),A
        PUSH    DE
        LD      A,D
        ADD     A,PICLN
        LD      D,A
        LD      E,0
        CALL    LINEAD
        LD      DE,SCR
        ADD     HL,DE
        PUSH    HL
        LD      A,(GLEVEL)
        CALL    GTOPROW
        LD      C,A             ; C = the fill's top row
        POP     HL
        POP     DE              ; D = the row
GDR2:   PUSH    HL
        LD      HL,GEMPTY
        LD      A,D
        ADD     A,L
        LD      L,A
        JR      NC,GDR3
        INC     H
GDR3:   LD      B,(HL)          ; the empty gauge's bits
        POP     HL
        LD      A,D             ; within the fill: from its top row down to
        CP      C               ;  the row above the line
        JR      C,GDR5
        CP      GLINE
        JR      NC,GDR5
        LD      A,B
        CP      81H
        LD      B,0FFH
        JR      Z,GDR5
        LD      B,81H
GDR5:   LD      E,GSWING*55H    ; the row's zone: the swing's, or the ends'
        LD      A,D
        CP      GFULLR
        JR      C,GDR6
        CP      GLINE+1
        JR      C,GDR7
GDR6:   LD      E,GENDS*55H
GDR7:   LD      A,B             ; the left four pixels, then the right four
        RRCA
        RRCA
        RRCA
        RRCA
        CALL    GNIB
        LD      A,B
        CALL    GNIB
        PUSH    DE
        LD      DE,BYTEPL-GCOLS
        ADD     HL,DE
        POP     DE
        INC     D
        LD      A,(GDEND)
        CP      D
        JR      NZ,GDR2
        RET
; four bits of A (its low four) as four pixels of value E's at HL, which
; moves on. Preserves BC, DE.
GNIB:   PUSH    HL
        AND     0FH
        ADD     A,NIBPIX AND 0FFH
        LD      L,A
        LD      A,NIBPIX/256
        ADC     A,0
        LD      H,A
        LD      A,(HL)
        POP     HL
        AND     E
        LD      (HL),A
        INC     HL
        RET
NIBPIX: DB      00H,03H,0CH,0FH,30H,33H,3CH,3FH,0C0H,0C3H,0CCH,0CFH,0F0H,0F3H,0FCH,0FFH

; MARKON: the gauge's mark, four pixels of white beside it on two rows (the
; row of height GMARK - GLOW - 1 and the one above), over everything else
; and what it keeps. MARKOFF: off again.
MARKON: LD      A,(GMARK)
        OR      A
        RET     Z
        LD      E,A
        LD      D,0
        LD      HL,GROWS-1
        ADD     HL,DE
        LD      A,(HL)
        OR      A
        RET     Z               ; (no row above the first)
        DEC     A
        LD      (BMY),A
        LD      A,GAUGEW
        LD      (BMX),A
        LD      A,2
        LD      (BMR),A
        LD      A,1
        LD      (BMW),A
        LD      IX,MKBOX
        LD      A,1
        CALL    BOXSET
        LD      HL,MKSAVE
        CALL    BOXKEEP
        LD      A,07H
        LD      (TINK),A
        LD      A,0FFH
        LD      (TALT),A
        LD      HL,MARKBM
        CALL    DRAWBM
        LD      HL,TDRAWN
        SET     3,(HL)
        RET
MARKOFF: LD     HL,TDRAWN
        BIT     3,(HL)
        RET     Z
        RES     3,(HL)
        LD      IX,MKBOX
        LD      HL,MKSAVE
        JP      BOXBACK
MARKBM: DB      0F0H,0F0H

        INCLUDE "things.inc"
