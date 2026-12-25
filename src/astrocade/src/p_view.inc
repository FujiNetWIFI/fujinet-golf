; p_view.inc -- the picture: a SCENE's bytes, as the link brings them, into
; the screen and the bands' table (docs/PROTOCOL.md: the split family).
;
; A scene is its header (kept: VHDR), a table of bands, and the picture's
; rows as runs of slot numbers. The bands become the table the raster's
; interrupts go through (core.inc; server/internal/astro's Table is the
; same bytes): TOPBLK, the first band's eight colours in the order one
; block write sends them and the boundary; then BANDT, each later band's
; scanline, its count of writes, a port and a colour each. An ink is a
; kind and a shade: CLRTAB (look.inc) has its colour; the golfer's is the
; colour of whose shot it is (SHSEAT).
;
; The picture is hidden from a scene's first byte (FL_SHOW: the top's
; interrupt shows black) and cleared: rows not yet drawn would show in
; whatever colour their band's slot 0 has. When it is whole (VWHOLE) the
; game puts its things on it and shows it. Every byte is bounded:
; the link's sum is checked at a frame's end, after its bytes are in.

; (In the link's page, after p_net.inc: a scene's byte costs no page call.
; VSTART: a scene begins. VBYTE: its next byte. VFEED: its next bytes.)

VS_HEAD EQU     0               ; VST: the header's bytes
VS_NUM  EQU     1               ;   the bands' count
VS_ROW  EQU     2               ;   a band's first row
VS_CNT  EQU     3               ;   its two counts
VS_TGT  EQU     4               ;   a write's target
VS_VAL  EQU     5               ;   and value
VS_RUN  EQU     6               ;   the rows: a run, or a repeat
VS_LONG EQU     7               ;   a long run's length
VS_OVER EQU     8               ;   whole (or bad): nothing more is taken

; VSTART: a scene begins: the picture hidden and cleared. Clobbers all.
VSTART: DI
        LD      HL,FLAGS
        RES     3,(HL)          ; FL_SHOW
        RES     6,(HL)          ; FL_GAUGE (what the gauge kept goes with the picture)
        EI
        XOR     A
        LD      (VWHOLE),A
        LD      (VST),A
        LD      (VBADF),A
        LD      (PLACED),A      ; (the same scene sent again is placed again)
        LD      (TDRAWN),A      ; nothing is on the new picture yet
        LD      (GFON),A
        LD      (AMON),A
        LD      (BLON),A
        DEC     A
        LD      (PALROW),A      ; (no row's colours are known)
        LD      HL,SCR+PICLN*BYTEPL
        LD      DE,SCR+PICLN*BYTEPL+1
        LD      BC,PICH*BYTEPL-1
        LD      (HL),A
        LDIR
        LD      HL,VHDR
        LD      (VBP),HL
        LD      A,SCENE_HDR
        LD      (VCNT),A
        RET

; VFEED: B bytes of the scene at DE (RAM, or the cart's reply: never a
; page's own). Clobbers all.
VFEED:  LD      A,B
        OR      A
        RET     Z
VFD1:   LD      A,(DE)
        INC     DE
        PUSH    DE
        PUSH    BC
        CALL    VBYTE
        POP     BC
        POP     DE
        DJNZ    VFD1
        RET

; VBYTE: the scene's next byte, A.
VBYTE:  LD      C,A
        LD      A,(VBADF)       ; (a bad scene: nothing more of it is taken)
        OR      A
        RET     NZ
        LD      A,(VST)
        CP      VS_RUN          ; (a run: most of a scene's bytes)
        LD      A,C
        JP      Z,VRUNB
        LD      A,(VST)
        CP      VS_OVER
        RET     NC
        ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,VJUMP
        ADD     HL,DE
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        LD      A,C
        JP      (HL)
VJUMP:  DW      VHEAD,VNUM,VROWB,VCNTB,VTGTB,VVALB,VRUNB,VLONG

; the header: SCENE_HDR bytes, kept
VHEAD:  LD      HL,(VBP)
        LD      (HL),A
        INC     HL
        LD      (VBP),HL
        LD      HL,VCNT
        DEC     (HL)
        RET     NZ
        LD      A,VS_NUM
        LD      (VST),A
        RET

; the bands' count
VNUM:   LD      (VNB),A
        CP      2               ; (the first and the end at the least)
        JP      C,VBAD
        XOR     A
        LD      (VMID),A
        LD      (VLW),A
        LD      (VNEED),A
        LD      A,1
        LD      (VFIRST),A
        LD      HL,BANDT
        LD      (VBP),HL
        LD      A,VS_ROW
        LD      (VST),A
        RET

; a band's first row: its interrupt's scanline (the first band's is the
; top's: none kept)
VROWB:  LD      C,A
        LD      A,(VFIRST)
        OR      A
        JR      NZ,VRB1
        LD      A,C
        CP      PICH+1
        JP      NC,VBAD
        ADD     A,A
        ADD     A,BNDSCN0
        CALL    VPUT
        LD      A,(VMID)        ; the first band that begins in the gauge's
        OR      A               ;  green: it brings the gauge's blue (VBEND)
        JR      NZ,VRB1
        LD      A,C
        CP      GMIDFR
        JR      C,VRB1
        CP      GMIDTO+1
        JR      NC,VRB1
        LD      A,1
        LD      (VMID),A
        LD      (VNEED),A
VRB1:   LD      A,VS_CNT
        LD      (VST),A
        RET

; its counts: the right's writes in the low four bits, the left's and the
; boundary's in the high
VCNTB:  LD      C,A
        RRCA
        RRCA
        RRCA
        RRCA
        AND     0FH
        LD      B,A
        LD      A,C
        AND     0FH
        ADD     A,B
        LD      (VNW),A
        LD      C,A
        LD      A,(VFIRST)
        OR      A
        JR      Z,VCB1
        LD      A,C             ; the first band writes all nine
        CP      9
        JP      NZ,VBAD
        JR      VCB2
VCB1:   LD      HL,(VBP)
        LD      (VCNTP),HL
        LD      A,C
        CALL    VPUT
        LD      A,C
        OR      A
        JP      Z,VBEND
VCB2:   LD      A,VS_TGT
        LD      (VST),A
        RET

; a write's target: 0-3 the right's slots, 4-7 the left's, 8 the boundary
VTGTB:  CP      SPLIT_TARGET+1
        JP      NC,VBAD
        LD      (VTG),A
        LD      A,VS_VAL
        LD      (VST),A
        RET

; its value: an ink, or the boundary's byte
VVALB:  LD      C,A
        LD      A,(VTG)
        CP      SPLIT_TARGET
        JR      Z,VVB3
        CALL    VCOLOUR         ; C = the ink's colour
        LD      A,(VTG)
        CP      7               ; (what the left's slot 3 holds)
        JR      NZ,VVB1
        LD      A,C
        LD      (VCUR7),A
VVB1:   LD      A,(VFIRST)
        OR      A
        JR      Z,VVB2
        LD      A,(VTG)         ; the first band: TOPBLK, register 7 first
        CPL
        AND     7
        LD      E,A
        LD      D,0
        LD      HL,TOPBLK
        ADD     HL,DE
        LD      (HL),C
        JR      VVB5
VVB2:   LD      A,(VTG)         ; a later band: the port, the colour
        CALL    VPUT
        LD      A,C
        CALL    VPUT
        LD      A,(VTG)
        CP      4
        JR      C,VVB5
        XOR     A               ; one of the left's: the gauge changes it
        LD      (VNEED),A
        CALL    VLEFT
        JR      VVB5
VVB3:   LD      A,(VFIRST)
        OR      A
        JR      Z,VVB4
        LD      A,C
        LD      (TOPBLK+8),A
        JR      VVB5
VVB4:   LD      A,HORCB
        CALL    VPUT
        LD      A,C
        CALL    VPUT
        CALL    VLEFT
VVB5:   LD      A,VS_TGT
        LD      (VST),A
        LD      HL,VNW
        DEC     (HL)
        RET     NZ
; VBEND: a band is whole: the next, or the rows. The band that brings the
; gauge's blue, if it writes none of the left's colours, is given a write
; of the left's slot 3: what it holds already.
VBEND:  LD      A,(VNEED)
        OR      A
        JR      Z,VBE1
        XOR     A
        LD      (VNEED),A
        LD      A,COL3L
        CALL    VPUT
        LD      A,(VCUR7)
        CALL    VPUT
        LD      HL,(VCNTP)
        INC     (HL)
        CALL    VLEFT
VBE1:   XOR     A
        LD      (VFIRST),A
        LD      A,VS_ROW
        LD      (VST),A
        LD      HL,VNB
        DEC     (HL)
        RET     NZ
        LD      A,UNDSCAN       ; after the last: the words' interrupt
        CALL    VPUT
        LD      A,(VBADF)       ; (the table overran: no picture)
        OR      A
        RET     NZ
        LD      HL,SCR+PICLN*BYTEPL
        LD      (VPTR),HL
        XOR     A
        LD      (VROW),A
        LD      (VPH),A
        LD      A,PICW
        LD      (VPX),A
        LD      A,VS_RUN
        LD      (VST),A
        RET

; VLEFT: one more of the later bands' writes that the gauge changes (a
; scene with more than it can keep is bad). Preserves BC.
VLEFT:  LD      HL,VLW
        INC     (HL)
        LD      A,(HL)
        CP      GSAVEN+1
        RET     C
        JR      VBAD

; VPUT: A onto the bands' table (a scene that overruns it is bad).
; Preserves BC.
VPUT:   LD      HL,(VBP)
        LD      DE,BANDT+BNDTAB-9
        OR      A
        SBC     HL,DE
        JR      NC,VBAD
        ADD     HL,DE
        LD      (HL),A
        INC     HL
        LD      (VBP),HL
        RET
; VBAD: the scene is bad: nothing more of it is taken (the link will find
; its sum wrong and ask again).
VBAD:   LD      A,VS_OVER
        LD      (VST),A
        LD      (VBADF),A
        RET

; VCOLOUR: C = the colour of ink C (its kind in the low four bits, its
; shade in the high). Clobbers A, DE, HL.
VCOLOUR: LD     A,C
        AND     SPLIT_MASK
        CP      SPLIT_GOLFER
        JR      Z,VCL1
        ADD     A,A
        ADD     A,A
        LD      E,A
        LD      A,C
        RLCA
        RLCA
        RLCA
        RLCA
        AND     3
        ADD     A,E
        LD      E,A
        LD      D,0
        LD      HL,CLRTAB
        ADD     HL,DE
        LD      C,(HL)
        RET
VCL1:   LD      A,(SHSEAT)
        AND     SEATS-1
        LD      E,A
        LD      D,0
        LD      HL,SEATC
        ADD     HL,DE
        LD      C,(HL)
        RET

; the rows: a run of a slot's pixels (the slot in the high four bits, the
; length in the low; 0: the next byte is the length less 16), or F0H + k:
; the row above k + 1 times more
VRUNB:  LD      C,A
        AND     0F0H
        CP      ROW_REPEAT
        JP      Z,VREP
        LD      A,C
        RRCA
        RRCA
        RRCA
        RRCA
        AND     3
        LD      (VINK),A
        LD      A,C
        AND     0FH
        JR      NZ,VRUN
        LD      A,VS_LONG
        LD      (VST),A
        RET
VLONG:  ADD     A,16
        JP      C,VBAD
        LD      B,A
        LD      A,VS_RUN
        LD      (VST),A
        LD      A,B
; VRUN: A pixels of slot VINK (no more than the row has left)
VRUN:   LD      B,A
        LD      A,(VPX)
        CP      B
        JR      NC,VRN0
        LD      B,A
VRN0:   SUB     B               ; the row's pixels after this run
        LD      (VPX),A
        LD      A,(VINK)
        LD      E,A
        RLCA                    ; the slot four times: a whole byte of it
        RLCA
        OR      E
        LD      C,A
        RLCA
        RLCA
        RLCA
        RLCA
        OR      C
        LD      (VFILL),A
        LD      HL,(VPTR)
        LD      A,(VPH)
        LD      D,A
        LD      A,(VACC)
        LD      C,A
        LD      A,B
        OR      A
        JR      Z,VRN4
VRN1:   LD      A,D             ; a whole byte, where four are left on a
        OR      A               ;  byte's edge
        JR      NZ,VRN2
        LD      A,B
        CP      4
        JR      C,VRN2
        LD      A,(VFILL)
        LD      (HL),A
        INC     HL
        LD      A,B
        SUB     4
        LD      B,A
        JR      NZ,VRN1
        JR      VRN4
VRN2:   LD      A,C             ; a pixel: the leftmost ends in the high bits
        ADD     A,A
        ADD     A,A
        OR      E
        LD      C,A
        INC     D
        LD      A,D
        CP      4
        JR      NZ,VRN3
        LD      (HL),C
        INC     HL
        LD      D,0
        LD      C,D
VRN3:   DJNZ    VRN1
VRN4:   LD      (VPTR),HL
        LD      A,D
        LD      (VPH),A
        LD      A,C
        LD      (VACC),A
        LD      A,(VPX)
        OR      A
        RET     NZ
; a row is whole
VROWND: LD      A,PICW
        LD      (VPX),A
        LD      HL,VROW
        INC     (HL)
        LD      A,(HL)
        CP      PICH
        RET     C
        LD      A,1             ; the picture is whole (the game puts its things
        LD      (VWHOLE),A      ;  on it, then shows it: FL_SHOW)
        LD      A,VS_OVER
        LD      (VST),A
        RET
; the row above again, (C AND 15) + 1 times
VREP:   LD      A,(VPX)         ; (only between rows)
        CP      PICW
        JP      NZ,VBAD
        LD      A,C
        AND     0FH
        INC     A
        LD      B,A
VRP1:   LD      A,(VROW)
        OR      A
        JP      Z,VBAD          ; (no row above the first)
        PUSH    BC
        LD      HL,(VPTR)
        LD      DE,BYTEPL
        OR      A
        SBC     HL,DE
        LD      DE,(VPTR)
        LD      BC,BYTEPL
        LDIR
        LD      (VPTR),DE
        CALL    VROWND
        POP     BC
        LD      A,(VST)
        CP      VS_OVER
        RET     Z
        DJNZ    VRP1
        RET
