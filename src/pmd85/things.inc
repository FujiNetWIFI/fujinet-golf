; things.inc -- what stands and moves on the picture: the pin, the golfer,
; the aim mark, the ball and its shadow, the swing gauge.
;
; The machine has no sprites: these are dots of the picture. The pin is put
; on when a picture is whole (THPIN), and stays. The rest are layers, each
; keeping the bytes under it: bottom to top the golfer, the aim mark, the
; shadow and the ball, and the gauge over all. The game says what there
; should be (TW: what is wanted) and calls THSHOW, which takes off what
; changes and what is over it, and puts it on again.
;
; A thing is an art: rows of groups of six dots, for each group which dots
; are the thing's and which of those are lit. Things keep the hues of the
; cells they are in; only the flag gives a cell in which it has a lit dot its
; own, both lines of the pair (ColorACE makes one colour of the two), and
; what else was in that cell goes black. So everything is drawn by pairs
; of lines. (server/internal/pmd85/things.go is the same.)

; what is wanted, and the same of what is drawn (TD)
T_POSE  EQU     0               ; the golfer's pose, 0FFH: nobody
T_GX    EQU     1               ; the ball he stands to: x (16 bits), row
T_GY    EQU     3
T_AX    EQU     4               ; the aim mark's middle (16 bits), 0FFFFH: none
T_AY    EQU     6               ;  its top row (even)
T_BX    EQU     7               ; the ball's left (16 bits), its foot's row
T_BY    EQU     9
T_BS    EQU     10              ;  its size 1-3, 0: hidden
T_SY    EQU     11              ;  its shadow's row, 0FFH: none
T_GL    EQU     12              ; the gauge's fill, rows; 0FFH: no gauge
T_GM    EQU     13              ;  its falling mark's row from the foot, 0FFH: none
T_SIZE  EQU     14

; a layer: 0FFH if it is on, the box it is in (its byte column, its top row,
; bytes, rows), and after that the bytes it covers
L_ON    EQU     0
L_COL   EQU     1
L_ROW   EQU     2
L_W     EQU     3
L_H     EQU     4
L_SAVE  EQU     5

RB0     EQU     DOTA            ; a pair's rows of a thing, moved to where it is
RB1     EQU     DOTB            ;  (which are its dots, which are lit, for each byte)

G_ROWS  EQU     G_MAX+G_LOW+1

; THINIT: the table of moved dots.
THINIT: LD      DE,SHFT
        LD      B,0             ; B: how far
TI1:    LD      C,0             ; C: the dots
TI2:    LD      L,C
        LD      H,0
        LD      A,B
TI3:    OR      A
        JP      Z,TI4
        ADD     HL,HL
        DEC     A
        JP      TI3
TI4:    LD      A,L
        AND     3FH
        LD      (DE),A
        ADD     HL,HL
        ADD     HL,HL
        LD      A,E
        ADD     A,64
        LD      E,A
        LD      A,H
        LD      (DE),A
        LD      A,E
        SUB     63
        LD      E,A
        INC     C
        LD      A,C
        CP      64
        JP      NZ,TI2
        LD      A,E             ; (64 on: past what was carried)
        ADD     A,64
        LD      E,A
        JP      NC,TI5
        INC     D
TI5:    INC     B
        LD      A,B
        CP      6
        JP      NZ,TI1
; THNONE: nothing is wanted.
THNONE: LD      HL,TW
        CALL    THN1
; THNEW: a new picture is on the screen: nothing is drawn on it.
THNEW:  LD      HL,TD
        CALL    THN1
        XOR     A
        LD      (LGOLF),A
        LD      (LAIM),A
        LD      (LSHAD),A
        LD      (LBALL),A
        RET
THN1:   LD      B,T_SIZE
THN2:   LD      (HL),0FFH
        INC     HL
        DEC     B
        JP      NZ,THN2
        LD      DE,T_BS-T_SIZE
        ADD     HL,DE
        LD      (HL),0
        RET

; ---- a layer on and off -------------------------------------------------------------

; LPUT: a thing on, its layer at HL: its art LART, LN groups of six dots a
; row, LROWS rows, LSTR bytes from one to the next (LIDX not 0: LART is the
; rows' numbers in GFROWS), its left LX (16 bits, from -48), its top LYB
; (16 more than the row: from -16), its hue LHUE (attribute of the even
; line, the odd; 1: the cells keep theirs). LKEPT not 0: what is under it is
; kept already. Clobbers everything.
LPUT:   LD      (LLAY),HL
        LD      (HL),0
        LD      HL,(LX)
        LD      DE,48
        ADD     HL,DE
        CALL    DIV6            ; C: the byte (and 8), A: the dot in it
        LD      D,A
        OR      A
        RRA
        LD      B,A
        LD      A,0
        RRA
        LD      (SR2+1),A
        LD      (SR4+1),A
        LD      A,B
        ADD     A,SHFT/256
        LD      (SR1+1),A
        LD      A,(LN)          ; E: how many bytes it is in
        LD      E,A
        ADD     A,A
        LD      (SR5+1),A
        LD      A,D
        OR      A
        JP      Z,LP1
        INC     E
LP1:    LD      A,E
        ADD     A,A
        LD      (LCLR+1),A
        LD      A,C             ; B: the first byte on the picture, C: those before
        SUB     8               ;  it
        LD      C,0
        JP      NC,LP2
        CPL
        INC     A
        LD      C,A
        XOR     A
LP2:    LD      B,A
        LD      A,E             ; D: the bytes that are
        SUB     C
        RET     C
        RET     Z
        LD      D,A
        LD      A,48
        SUB     B
        RET     C
        RET     Z
        CP      D
        JP      NC,LP3
        LD      D,A
LP3:    LD      A,C
        ADD     A,A
        LD      (LKB+1),A
        INC     A
        LD      (LOB+1),A
        DEC     A
        ADD     A,D
        ADD     A,D
        LD      (LKE+1),A
        INC     A
        LD      (LOE+1),A
        LD      HL,(LLAY)
        INC     HL
        LD      (HL),B
        INC     HL
        PUSH    HL              ; (L_ROW)
        INC     HL
        LD      (HL),D
        LD      A,(LYB)         ; the rows, whole pairs: from B to C, 16 more
        LD      E,A
        AND     0FEH
        CP      16
        JP      NC,LP4
        LD      A,16
LP4:    LD      B,A
        LD      A,(LROWS)
        ADD     A,E
        DEC     A
        OR      1
        INC     A
        CP      PIC_H+17
        JP      C,LP5
        LD      A,PIC_H+16
LP5:    SUB     B
        POP     HL
        RET     C
        RET     Z
        LD      C,A
        LD      A,B
        SUB     16
        LD      (HL),A          ; L_ROW
        INC     HL
        INC     HL
        LD      (HL),C          ; L_H
        LD      A,B             ; the art's row on the first line: -1, 0, or more
        SUB     E
        LD      (LAR),A
        LD      HL,(LART)
        JP      Z,LP7
        JP      C,LP7
        LD      B,A
        LD      A,(LSTR)
        LD      E,A
        LD      D,0
LP6:    ADD     HL,DE
        DEC     B
        JP      NZ,LP6
LP7:    LD      (LARTP),HL
        LD      A,C
        OR      A
        RRA
        LD      (LPAIRS),A
        LD      A,(LKEPT)
        OR      A
        CALL    Z,LKEEP
        LD      HL,(LLAY)
        LD      (HL),0FFH
; the art over the bytes kept, onto the screen
        INC     HL
        LD      C,(HL)
        INC     HL
        LD      A,(HL)
        INC     HL
        INC     HL
        INC     HL
        LD      (LSAVP),HL
        CALL    VADR
        LD      (LDSTP),HL
LB1:    LD      HL,RB0
        CALL    LROW
        LD      HL,RB1
        CALL    LROW
        LD      HL,(LSAVP)
        LD      B,H
        LD      C,L
        LD      HL,(LDSTP)
        PUSH    HL
        EX      DE,HL
        LD      H,RB0/256
        CALL    LKB
        POP     DE
        PUSH    DE
        LD      A,E
        ADD     A,64
        LD      E,A
        LD      H,RB1/256
        CALL    LKB
        LD      H,B
        LD      L,C
        LD      (LSAVP),HL
        POP     DE
        LD      A,(LHUE)
        CP      1
        CALL    NZ,LOWN
        LD      HL,(LDSTP)
        LD      DE,128
        ADD     HL,DE
        LD      (LDSTP),HL
        LD      HL,LPAIRS
        LD      A,(HL)
        AND     7
        CALL    Z,pmd_tick
        DEC     (HL)
        JP      NZ,LB1
        JP      pmd_tick

; a line: the bytes kept at BC, the thing's at H, the screen's at DE
LKB:    LD      L,0
LK1:    LD      A,(BC)
        INC     BC
        CPL
        OR      (HL)
        CPL
        INC     L
        OR      (HL)
        INC     L
        LD      (DE),A
        INC     E
        LD      A,L
LKE:    CP      0
        JP      NZ,LK1
        RET
; a pair's cells with a lit dot: the thing's hue, and nothing else there
LOWN:   LD      H,RB0/256
LOB:    LD      L,0
LO1:    LD      C,(HL)
        INC     H
        LD      A,C
        OR      (HL)
        JP      Z,LO2
        LD      A,(LHUE)
        OR      C
        LD      (DE),A
        LD      A,E
        ADD     A,64
        LD      E,A
        LD      A,(LHUE+1)
        OR      (HL)
        LD      (DE),A
        LD      A,E
        SUB     64
        LD      E,A
LO2:    DEC     H
        INC     E
        INC     L
        INC     L
        LD      A,L
LOE:    CP      0
        JP      NZ,LO1
        RET

; LROW: the art's next row into the page at HL, moved to its dot; nothing if
; it has none on this line.
LROW:   LD      B,H
        LD      HL,LAR
        LD      A,(HL)
        INC     (HL)
        LD      HL,LROWS
        CP      (HL)            ; (-1 is more)
        LD      C,0
        JP      NC,LCLR0
        LD      HL,(LARTP)
        PUSH    HL
        LD      A,(LSTR)
        LD      E,A
        LD      D,0
        ADD     HL,DE
        LD      (LARTP),HL
        POP     HL
        EX      DE,HL
        LD      A,(LIDX)
        OR      A
        JP      Z,SR0
        LD      A,(DE)          ; a row by its number: 10 bytes each
        LD      L,A
        LD      H,0
        ADD     HL,HL
        LD      D,H
        LD      E,L
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE
        LD      DE,GFROWS
        ADD     HL,DE
        EX      DE,HL
SR0:    XOR     A
        LD      (BC),A
        INC     C
        LD      (BC),A
        DEC     C
SR1:    LD      H,0             ; (the table for this dot)
SR2A:   LD      A,(DE)
        INC     DE
        OR      A
        JP      Z,SR6
SR2:    OR      0
        LD      L,A
        LD      A,(BC)
        OR      (HL)
        LD      (BC),A
        LD      A,L
        OR      40H
        LD      L,A
        INC     C
        INC     C
        LD      A,(HL)
        LD      (BC),A
        DEC     C
        LD      A,(DE)
SR4:    OR      0
        LD      L,A
        LD      A,(BC)
        OR      (HL)
        LD      (BC),A
        LD      A,L
        OR      40H
        LD      L,A
        INC     C
        INC     C
        LD      A,(HL)
        LD      (BC),A
        DEC     C
SR3:    INC     DE
        LD      A,C
SR5:    CP      0
        JP      NZ,SR2A
        RET
SR6:    INC     C               ; none of the six: nothing goes on to the next
        INC     C
        LD      (BC),A
        INC     C
        LD      (BC),A
        DEC     C
        JP      SR3
LCLR0:  LD      H,B
        LD      L,C
        XOR     A
LCL1:   LD      (HL),A
        INC     L
        LD      A,L
LCLR:   CP      0
        LD      A,0
        JP      NZ,LCL1
        RET

; LKEEP: the screen's bytes in the box of the layer at LLAY into it.
LKEEP:  CALL    LBOX
LKP1:   PUSH    BC
LKP2:   LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DEC     B
        JP      NZ,LKP2
        CALL    LNEXT
        POP     BC
        DEC     C
        JP      NZ,LKP1
        RET
; LOFF: the layer at HL off, if it is on: what it covers is back.
LOFF:   LD      A,(HL)
        OR      A
        RET     Z
        LD      (HL),0
        LD      (LLAY),HL
        CALL    LBOX
LOF1:   PUSH    BC
LOF2:   LD      A,(DE)
        LD      (HL),A
        INC     HL
        INC     DE
        DEC     B
        JP      NZ,LOF2
        CALL    LNEXT
        POP     BC
        DEC     C
        JP      NZ,LOF1
        JP      pmd_tick
; LBOX: LLAY's box: HL the screen, DE the bytes kept, B its bytes, C its
; rows; LNEXT goes on from the end of a line (the next one's place in HL).
LBOX:   LD      HL,(LLAY)
        INC     HL
        LD      C,(HL)
        INC     HL
        LD      A,(HL)
        INC     HL
        LD      B,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        PUSH    DE
        PUSH    HL
        CALL    VADR
        LD      A,64
        SUB     B
        LD      (LNEXT+1),A
        POP     DE
        POP     AF              ; (the D pushed: the rows)
        LD      C,A
        RET
LNEXT:  LD      A,0
        ADD     A,L
        LD      L,A
        RET     NC
        INC     H
        RET

; VADR: HL = the picture's row A, byte C, in video RAM. Keeps BC, DE.
VADR:   ADD     A,PIC_Y
        RRCA
        RRCA
        LD      H,A
        AND     0C0H
        OR      C
        LD      L,A
        LD      A,H
        AND     3FH
        OR      VRAM/256
        LD      H,A
        RET

; DIV6: HL (under 1536) by 6: C, and A over. Keeps DE.
DIV6:   PUSH    DE
        LD      C,0
        LD      DE,-96
DV1:    LD      A,H
        OR      A
        JP      NZ,DV2
        LD      A,L
        CP      96
        JP      C,DV3
DV2:    ADD     HL,DE
        LD      A,C
        ADD     A,16
        LD      C,A
        JP      DV1
DV3:    LD      A,L
        LD      E,48
        LD      D,8
DV4:    CP      E
        JP      C,DV5
        SUB     E
        LD      L,A
        LD      A,C
        ADD     A,D
        LD      C,A
        LD      A,L
DV5:    LD      L,A
        LD      A,E
        OR      A
        RRA
        LD      E,A
        LD      A,D
        OR      A
        RRA
        LD      D,A
        OR      A               ; (RRA leaves Z as it was)
        LD      A,L
        JP      NZ,DV4
        POP     DE
        RET

; ---- the pin ------------------------------------------------------------------------

; THPIN: the scene's pin on a picture just drawn, and its things none.
THPIN:  CALL    THNEW
        LD      A,(SCENE+SN_PINH)
        OR      A
        RET     Z
        LD      C,A
        LD      A,(SCENE+SN_KIND)
        CP      SK_MAP
        JP      NZ,PN1
        LD      A,C             ; (on the map: 9 rows at least)
        CP      9
        JP      NC,PN1
        LD      C,9
PN1:    LD      A,(SCENE+SN_PINY)
        LD      B,A
        INC     A               ; no more than there are rows over its foot
        CP      C
        JP      NC,PN2
        LD      C,A
PN2:    LD      A,C             ; C: how high
        LD      (PNHIGH),A
        LD      A,B
        SUB     C
        ADD     A,17
        LD      (LYB),A
        LD      (PNTOP),A
        LD      HL,(SCENE+SN_PINX)
        DEC     HL
        LD      (LX),HL
        LD      HL,POLEF
        LD      DE,1            ; (the flag's left from the foot's)
        LD      A,C
        CP      PIN_NEAR
        JP      C,PN3
        LD      HL,POLEN
        INC     DE
PN3:    LD      (LART),HL
        LD      HL,(SCENE+SN_PINX)
        ADD     HL,DE
        PUSH    HL
        XOR     A
        LD      (LIDX),A
        LD      (LSTR),A        ; (a row, over and over)
        LD      (LKEPT),A
        INC     A
        LD      (LN),A
        LD      (LHUE),A
PN4:    LD      A,C             ; 64 rows at a time
        CP      65
        JP      C,PN5
        LD      A,64
PN5:    LD      (LROWS),A
        LD      B,A
        LD      A,C
        SUB     B
        PUSH    AF
        PUSH    BC
        LD      HL,LGAUGE
        CALL    LPUT
        POP     BC
        LD      A,(LYB)
        ADD     A,B
        LD      (LYB),A
        POP     AF
        LD      C,A
        JP      NZ,PN4
; the flag: a third as many rows, 2 to 10; its top row two dots longer than
; that, each a dot shorter than the one above, a black one after it
        LD      A,(PNHIGH)
        LD      B,0
PN6:    SUB     3
        JP      C,PN7
        INC     B
        JP      PN6
PN7:    LD      A,B
        CP      2
        JP      NC,PN8
        LD      A,2
PN8:    CP      11
        JP      C,PN9
        LD      A,10
PN9:    LD      (LROWS),A
        LD      C,A             ; C: the rows left; B: the lit dots
        ADD     A,2
        LD      B,A
        LD      HL,FLART
PN10:   PUSH    BC
        LD      C,3
PN11:   LD      A,B
        INC     A
        CALL    DOTSN
        LD      (HL),A
        INC     HL
        LD      A,B
        CALL    DOTSN
        LD      (HL),A
        INC     HL
        LD      A,B
        SUB     6
        LD      B,A
        DEC     C
        JP      NZ,PN11
        POP     BC
        DEC     B
        DEC     C
        JP      NZ,PN10
        POP     HL
        LD      (LX),HL
        LD      A,(PNTOP)
        LD      (LYB),A
        LD      HL,FLART
        LD      (LART),HL
        LD      A,3
        LD      (LN),A
        ADD     A,A
        LD      (LSTR),A
        LD      HL,(HFLAG)
        LD      (LHUE),HL
        LD      HL,LGAUGE
        CALL    LPUT
        XOR     A
        LD      (LGAUGE),A
        RET
; DOTSN: a byte's first A dots: none if it is not over 0, all six if it is
; more. Keeps BC, HL.
DOTSN:  OR      A
        JP      Z,DN3
        JP      M,DN3
        CP      6
        JP      C,DN1
        LD      A,3FH
        RET
DN1:    LD      E,A
        XOR     A
DN2:    ADD     A,A
        INC     A
        DEC     E
        JP      NZ,DN2
        RET
DN3:    XOR     A
        RET

; ---- what is wanted -----------------------------------------------------------------

; THSHOW: the picture's things as TW says. Clobbers everything.
THSHOW: LD      HL,TW+T_POSE
        LD      DE,TD+T_POSE
        LD      B,T_AX-T_POSE
        CALL    TSAME
        LD      A,0
        JP      Z,TH1
        LD      A,1
TH1:    LD      (CHGOLF),A
        LD      C,A
        LD      HL,TW+T_AX
        LD      DE,TD+T_AX
        LD      B,T_BX-T_AX
        CALL    TSAME
        LD      A,C
        JP      Z,TH2
        LD      A,1
TH2:    LD      (CHAIM),A
        LD      C,A
        LD      HL,TW+T_BX
        LD      DE,TD+T_BX
        LD      B,T_GL-T_BX
        CALL    TSAME
        JP      NZ,TH3
        LD      A,C
        OR      A
        JP      Z,GAUGE
TH3:    LD      A,(TD+T_GL)     ; something moves. By the gauge, under it?
        INC     A
        JP      Z,TH4
        CALL    TBYG
        CALL    NC,GOFF         ; then it goes down and up again
TH4:    LD      HL,LBALL
        CALL    LOFF
        LD      HL,LSHAD
        CALL    LOFF
        LD      A,(CHAIM)
        OR      A
        JP      Z,TH9
        LD      HL,LAIM
        CALL    LOFF
        LD      A,(CHGOLF)
        OR      A
        JP      Z,TH8
; the golfer
        LD      HL,TW+T_GX      ; only his pose? Then over the same bytes: he is
        LD      DE,TD+T_GX      ;  never off the screen
        LD      B,T_AX-T_GX
        CALL    TSAME
        JP      NZ,TH5
        LD      A,(TW+T_POSE)
        INC     A
        JP      Z,TH5
        LD      A,(LGOLF)
        OR      A
        JP      NZ,TH6
TH5:    LD      HL,LGOLF
        CALL    LOFF
        XOR     A
TH6:    LD      (LKEPT),A
        LD      A,(TW+T_POSE)
        CP      0FFH
        JP      Z,TH8
        LD      HL,GFIDX
        LD      DE,GOLF_H
TH7:    OR      A
        JP      Z,TH7A
        ADD     HL,DE
        DEC     A
        JP      TH7
TH7A:   LD      (LART),HL
        LD      HL,(TW+T_GX)
        LD      DE,-GOLF_DX
        ADD     HL,DE
        LD      (LX),HL
        LD      A,(TW+T_GY)
        SUB     GOLF_DY-16
        LD      (LYB),A
        LD      A,GOLF_H
        LD      (LROWS),A
        LD      A,GOLF_W
        LD      (LN),A
        LD      A,1
        LD      (LSTR),A
        LD      (LIDX),A
        LD      (LHUE),A
        LD      HL,LGOLF
        CALL    LPUT
TH8:    XOR     A
        LD      (LKEPT),A
        LD      (LIDX),A
; the aim mark
        LD      HL,(TW+T_AX)
        LD      A,H
        INC     A
        JP      Z,TH9
        LD      DE,-5
        ADD     HL,DE
        LD      (LX),HL
        LD      HL,AIMART
        LD      (LART),HL
        LD      A,(TW+T_AY)
        ADD     A,16
        LD      (LYB),A
        LD      A,AIM_H
        LD      (LROWS),A
        LD      A,2
        LD      (LN),A
        ADD     A,A
        LD      (LSTR),A
        LD      A,1
        LD      (LHUE),A
        LD      HL,LAIM
        CALL    LPUT
TH9:    LD      A,(TW+T_BS)
        OR      A
        JP      Z,GAUGE
; the ball: its shadow,
        XOR     A
        LD      (LKEPT),A
        LD      (LIDX),A
        INC     A
        LD      (LN),A
        LD      (LHUE),A
        INC     A
        LD      (LSTR),A
        LD      A,(TW+T_SY)
        CP      PIC_H
        JP      NC,TH10
        ADD     A,16
        LD      (LYB),A
        LD      HL,(TW+T_BX)
        LD      (LX),HL
        LD      HL,SHADART
        LD      (LART),HL
        LD      A,1
        LD      (LROWS),A
        LD      HL,LSHAD
        CALL    LPUT
TH10:   LD      A,(TW+T_BS)     ; and it: 2, 3 or 4 dots wide, as many rows but 1, 2
        LD      HL,(TW+T_BX)    ;  or 4
        LD      DE,BALL1
        LD      BC,2*256+1      ; B: how wide, C: how high
        DEC     A
        JP      Z,TH11
        LD      DE,BALL2
        LD      BC,3*256+2
        DEC     A
        JP      Z,TH11
        LD      DE,BALL3
        LD      BC,4*256+4
        DEC     HL              ; (the largest: a dot to the left)
TH11:   EX      DE,HL
        LD      (LART),HL
        EX      DE,HL
        LD      A,C
        ADD     A,2
        LD      (LROWS),A
        LD      A,(TW+T_BY)
        SUB     C
        ADD     A,16
        LD      (LYB),A
        LD      A,H             ; all of it on the picture
        OR      A
        JP      P,TH12
        LD      HL,0
TH12:   PUSH    HL
        LD      A,L             ; (over PIC_W less its width?)
        ADD     A,B
        LD      L,A
        JP      NC,TH13
        INC     H
TH13:   LD      DE,-PIC_W-1
        LD      A,L
        ADD     A,E
        LD      A,H
        ADC     A,D
        POP     HL
        JP      NC,TH14
        LD      A,PIC_W&0FFH
        SUB     B
        LD      L,A
        LD      H,PIC_W/256
TH14:   DEC     HL              ; (the black round it)
        LD      (LX),HL
        LD      HL,LBALL
        CALL    LPUT
        JP      GAUGE

; TSAME: B bytes at HL and DE alike? Z. Keeps C.
TSAME:  LD      A,(DE)
        CP      (HL)
        RET     NZ
        INC     HL
        INC     DE
        DEC     B
        JP      NZ,TSAME
        RET

; TBYG: NC: something drawn, or wanted, may be in the gauge's bytes.
TBYG:   LD      HL,LGOLF
        CALL    TLB
        RET     NC
        LD      HL,LAIM
        CALL    TLB
        RET     NC
        LD      HL,LSHAD
        CALL    TLB
        RET     NC
        LD      HL,LBALL
        CALL    TLB
        RET     NC
        LD      HL,(TW+T_GX)
        LD      DE,-GOLF_DX-(G_BYTE+2)*6
        LD      A,(TW+T_POSE)
        INC     A
        CALL    NZ,TLX
        RET     NC
        LD      HL,(TW+T_AX)    ; (none: -1, which is past it)
        LD      DE,-5-(G_BYTE+2)*6
        CALL    TLX
        RET     NC
        LD      HL,(TW+T_BX)
        LD      DE,-2-(G_BYTE+2)*6
        LD      A,(TW+T_BS)
        OR      A
        SCF
        CALL    NZ,TLX
        RET
; the layer at HL: NC if it is on and begins in them. CY if not.
TLB:    LD      A,(HL)
        INC     HL
        OR      A
        SCF
        RET     Z
        LD      A,(HL)
        CP      G_BYTE+2
        CCF
        RET
; HL (16 bits) past -DE? CY. (Called with CY as it must be if it is not.)
TLX:    LD      A,L
        ADD     A,E
        LD      A,H
        ADC     A,D
        RET

; ---- the gauge ----------------------------------------------------------------------

; GOFF: the gauge off, and drawn from nothing when it is next wanted.
GOFF:   LD      A,0FFH
        LD      (TD+T_GL),A
        LD      (TD+T_GM),A
        LD      HL,LGAUGE
        JP      LOFF

; GAUGE: the gauge as TW says, and TD is TW. (THSHOW's end.)
GAUGE:  LD      A,(TD+T_GL)
        LD      C,A
        LD      A,(TW+T_GL)
        LD      B,A             ; B: what it is to be, C: what it is
        INC     A
        JP      NZ,GA1
        LD      A,C
        INC     A
        CALL    NZ,GOFF
        JP      TDONE2
GA1:    LD      A,C
        INC     A
        JP      NZ,GA3
        LD      HL,LGAUGE       ; up: what is under it kept,
        LD      (LLAY),HL
        LD      (HL),0FFH
        INC     HL
        LD      (HL),G_BYTE
        INC     HL
        LD      (HL),G_ZERO-G_MAX
        INC     HL
        LD      (HL),2
        INC     HL
        LD      (HL),G_ROWS
        CALL    LKEEP
        CALL    pmd_tick
        LD      B,0             ; all its rows drawn
GA2:    PUSH    BC
        CALL    GROW
        POP     BC
        LD      A,B
        AND     1FH
        CALL    Z,pmd_tick
        INC     B
        LD      A,B
        CP      G_ROWS
        JP      NZ,GA2
        JP      TDONE2
GA3:    LD      A,C             ; the rows between the fill it had and it has
        CP      B
        JP      C,GA4
        LD      C,B
        LD      B,A
GA4:    LD      A,C             ; (C to B: rows C+1 to B)
        CP      B
        JP      Z,GA5
        INC     C
        PUSH    BC
        LD      A,C
        ADD     A,G_LOW
        LD      B,A
        CALL    GROW
        POP     BC
        JP      GA4
GA5:    LD      A,(TW+T_GM)     ; the mark's old rows, and its new ones
        LD      HL,TD+T_GM
        CP      (HL)
        JP      Z,TDONE2
        LD      A,(HL)
        CALL    GMROWS
        LD      A,(TW+T_GM)
        CALL    GMROWS
TDONE2: LD      HL,TW
        LD      DE,TD
        LD      B,T_SIZE
TDC1:   LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DEC     B
        JP      NZ,TDC1
        JP      pmd_tick
; the three rows of a mark at A
GMROWS: CP      0FFH
        RET     Z
        LD      B,A
        LD      C,3
GMR1:   LD      A,B
        CP      G_ROWS
        RET     NC
        PUSH    BC
        CALL    GROW
        POP     BC
        INC     B
        DEC     C
        JP      NZ,GMR1
        RET

; GROW: the gauge's row B from its foot, as TW has it.
GROW:   LD      A,(TW+T_GM)     ; a row of the mark?
        LD      C,A
        INC     A
        LD      A,GLINE
        JP      Z,GR1
        LD      A,B
        SUB     C
        CP      3
        LD      A,GLINE
        JP      C,GR3
GR1:    LD      E,B
        LD      D,0
        LD      HL,GROWS
        ADD     HL,DE
        LD      C,(HL)          ; C: its kind
        LD      A,B             ; over the line, and no higher than the fill: filled
        SUB     G_LOW+1
        JP      C,GR2
        LD      HL,TW+T_GL
        CP      (HL)
        JP      NC,GR2
        LD      E,C
        LD      HL,GFILLED
        ADD     HL,DE
        LD      C,(HL)
GR2:    LD      A,C
GR3:    ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,GLOOKS
        ADD     HL,DE
        LD      D,(HL)          ; D, E: its dots
        INC     HL
        LD      E,(HL)
        LD      HL,HZONES       ; its zone's hue, on this line
        LD      A,B
        CP      G_LOW+G_FULL+1
        JP      NC,GR4
        INC     HL
        INC     HL
        CP      G_LOW+1
        JP      NC,GR4
        INC     HL
        INC     HL
GR4:    LD      A,G_ZERO+G_LOW
        SUB     B
        LD      B,A             ; B: the picture's row
        RRCA
        JP      NC,GR5
        INC     HL
GR5:    LD      A,(HL)
        OR      D
        LD      D,A
        LD      A,(HL)
        OR      E
        LD      E,A
        LD      C,G_BYTE
        LD      A,B
        CALL    VADR
        LD      (HL),D
        INC     L
        LD      (HL),E
        RET

        SECTION bss_user
TW:     DEFS    T_SIZE          ; what is wanted
TD:     DEFS    T_SIZE          ; what is drawn
CHGOLF: DEFS    1
CHAIM:  DEFS    1
LLAY:   DEFS    2               ; LPUT's: the layer
LART:   DEFS    2
LX:     DEFS    2
LYB:    DEFS    1
LN:     DEFS    1
LROWS:  DEFS    1
LSTR:   DEFS    1
LIDX:   DEFS    1
LKEPT:  DEFS    1
LHUE:   DEFS    2
LAR:    DEFS    1               ; the art's row on the next line
LARTP:  DEFS    2               ; where it is
LPAIRS: DEFS    1               ; the pairs of lines to go
LSAVP:  DEFS    2
LDSTP:  DEFS    2
PNHIGH: DEFS    1
PNTOP:  DEFS    1
FLART:  DEFS    10*6
LGOLF:  DEFS    L_SAVE+6*52     ; the layers
LAIM:   DEFS    L_SAVE+3*10
LSHAD:  DEFS    L_SAVE+2*2
LBALL:  DEFS    L_SAVE+2*8
LGAUGE: DEFS    L_SAVE+2*G_ROWS ; (and the pin's, while it is put on)
        SECTION code_user
