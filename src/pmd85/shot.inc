; shot.inc -- a shot: the things as a scene has them (PLACE), the swing's
; gauge (SWUP, SWTICK), and the script's player (PLSTART, PLTICK). All of it
; goes by the clock: a pass that comes late moves things further, and draws
; them once.

SWING_T EQU     10              ; the golfer's downswing, frames

; PLACE: the scene is whole and drawn, the pin on it: the ball, the golfer
; at address and the aim mark, where its header has them.
PLACE:  CALL    PLACE0
        JP      THSHOW
; PLACE0: the same, wanted but not shown yet.
PLACE0: LD      HL,TW
        CALL    THN1
        LD      A,(SCENE+SN_KIND)
        CP      SK_MAP
        RET     Z
        LD      HL,(SCENE+SN_AIMX) ; (quarter dots)
        CALL    AIMAT
        LD      HL,(SCENE+SN_BALLX)
        LD      A,H
        CP      2
        RET     NC              ; (no ball on the picture)
        LD      (TW+T_BX),HL
        LD      (TW+T_GX),HL
        LD      A,(SCENE+SN_BALLY)
        LD      (TW+T_BY),A
        LD      (TW+T_GY),A
        LD      A,2
        LD      (TW+T_BS),A
        LD      A,(SCENE+SN_KIND)
        CP      SK_VIEW
        RET     NZ
        XOR     A
        LD      (TW+T_POSE),A
        RET

; AIMAT: the aim mark at HL, quarter dots: under the row it slides along and
; under the pin's foot, and all of it on the picture. Clobbers A, HL.
AIMAT:  LD      A,H
        OR      A
        RRA
        LD      H,A
        LD      A,L
        RRA
        LD      L,A
        LD      A,H
        OR      A
        RRA
        LD      H,A
        LD      A,L
        RRA
        LD      L,A
        LD      (TW+T_AX),HL
        LD      HL,SCENE+SN_PINY
        LD      A,(SCENE+SN_PINH)
        OR      A
        LD      A,(SCENE+SN_AIMROW)
        JP      Z,AA1
        CP      (HL)
        JP      NC,AA1
        LD      A,(HL)
AA1:    ADD     A,2
        CP      PIC_H-AIM_H
        JP      C,AA2
        LD      A,PIC_H-AIM_H
AA2:    AND     0FEH
        LD      (TW+T_AY),A
        RET
; AIMOFF: no aim mark.
AIMOFF: LD      HL,0FFFFH
        LD      (TW+T_AX),HL
        RET

; ---- the swing ----------------------------------------------------------------------
; The gauge goes by sixtieths of a second on every machine, two rows each:
; from the line to 100% in one second. FIRE takes the power where the fill
; is; the mark falls back from there to the line as fast, and FIRE on the
; line strikes the ball true: 8 sixtieths early or late is the whole mistake.

SW_NONE EQU     0               ; SWMODE: no swing
SW_UP   EQU     1               ; the gauge rises, or comes down again
SW_DOWN EQU     2               ; the power is taken, the mark falls
SW_GONE EQU     3               ; the ball is struck: LEVEL, SNAP
SNAP_T  EQU     8

; SWUP: a swing begins: the gauge up, empty.
SWUP:   CALL    pmd_tick
        LD      A,(_pmd_frames)
        LD      (SWSEEN),A
        XOR     A
        LD      (SWFIFTH),A
        LD      (BARP),A
        LD      (LEVEL),A
        LD      (TW+T_GL),A
        INC     A               ; (SW_UP)
        LD      (SWMODE),A
        LD      (BARDIR),A
        LD      A,0FFH
        LD      (TW+T_GM),A
        JP      THSHOW

; SWTICK: the gauge by the clock, and FIRE (A not 0: pressed). A = SWMODE
; after it. Clobbers everything.
SWTICK: LD      (SWFIRE),A
        CALL    pmd_tick
        LD      HL,SWSEEN       ; B: the sixtieths since the last time: a frame
        LD      A,(_pmd_frames) ;  is six fifths of one
        LD      B,A
        SUB     (HL)
        LD      (HL),B
        CP      6               ; (five frames at the most)
        JP      C,SWK1
        LD      A,5
SWK1:   LD      B,A
        ADD     A,A
        ADD     A,B
        ADD     A,A
        LD      HL,SWFIFTH
        ADD     A,(HL)
        LD      B,0FFH
SWK2:   INC     B
        SUB     5
        JP      NC,SWK2
        ADD     A,5
        LD      (HL),A
        LD      A,(SWMODE)
        CP      SW_DOWN
        JP      Z,SWFALL
        CP      SW_UP
        RET     NZ
        LD      A,(BARP)
        LD      C,A             ; C: the fill
SWK3:   LD      A,B
        OR      A
        JP      Z,SWK6
        DEC     B
        LD      A,(BARDIR)
        OR      A
        JP      Z,SWK4
        LD      A,C
        ADD     A,2
        LD      C,A
        CP      G_MAX
        JP      C,SWK3
        LD      C,G_MAX         ; the top: and down again
        XOR     A
        LD      (BARDIR),A
        JP      SWK3
SWK4:   LD      A,C
        SUB     2
        LD      C,A
        JP      Z,SWK5
        JP      NC,SWK3
SWK5:   XOR     A               ; it fell back to the line: no swing
        LD      (SWMODE),A
        CALL    SWPOSE
        CALL    SWOFF
        XOR     A
        RET
SWK6:   LD      A,C
        LD      (BARP),A
        LD      (TW+T_GL),A
        LD      E,A
        LD      D,0
        LD      HL,PWTAB
        ADD     HL,DE
        LD      B,(HL)          ; B: the power
        LD      E,0             ; the golfer's backswing goes with it
        CP      28
        JP      C,SWK7
        INC     E
        CP      82
        JP      C,SWK7
        INC     E
SWK7:   LD      A,(SWFIRE)
        OR      A
        JP      Z,SWK9
        LD      A,SW_DOWN       ; the power is taken
        LD      (SWMODE),A
        LD      A,C
        INC     A
        OR      A
        RRA
        LD      (FALLN),A       ; the sixtieths until its mark is on the line
        XOR     A
        LD      (FALLT),A
        LD      A,C
        ADD     A,G_LOW
        LD      (TW+T_GM),A
        LD      A,B
        OR      A
        JP      NZ,SWK9
        INC     B
SWK9:   LD      A,B
        LD      (LEVEL),A
        LD      A,E
        CALL    SWPOSE
        CALL    THSHOW
        LD      A,(SWMODE)
        RET

SWFALL: LD      A,(FALLT)
        ADD     A,B
        LD      (FALLT),A
        LD      HL,FALLN
        SUB     (HL)
        LD      C,A             ; C: how late (under 0: early)
        LD      A,(SWFIRE)
        OR      A
        JP      NZ,SWF2
        LD      A,C             ; the mark: two rows under the line for each
        ADD     A,A             ;  sixtieth late
        LD      B,A
        LD      A,G_LOW
        SUB     B
        JP      Z,SWF2          ; never caught: at the gauge's foot it goes
        JP      M,SWF1          ; (a mark over the line may be past 127)
        JP      SWF3
SWF1:   LD      A,C
        OR      A
        JP      P,SWF2
        LD      A,G_LOW
        SUB     B
SWF3:   LD      (TW+T_GM),A
        CALL    THSHOW
        LD      A,(SWMODE)
        RET
SWF2:   LD      A,C             ; struck: how late, 8 at the most, is how wrong
        OR      A
        JP      M,SWF4
        CP      SNAP_T+1
        JP      C,SWF5
        LD      A,SNAP_T
        JP      SWF5
SWF4:   CP      -SNAP_T&0FFH
        JP      NC,SWF5
        LD      A,-SNAP_T&0FFH
SWF5:   LD      B,A             ; 12 each (the protocol's 100 is the whole of it)
        ADD     A,A
        ADD     A,B
        ADD     A,A
        ADD     A,A
        LD      (SNAP),A
        LD      A,SW_GONE
        LD      (SWMODE),A
        RET

; SWOFF: the gauge down.
SWOFF:  LD      A,0FFH
        LD      (TW+T_GL),A
        LD      (TW+T_GM),A
        JP      THSHOW

; SWPOSE: the golfer in pose A, if he is on the picture (THSHOW shows it).
SWPOSE: LD      B,A
        LD      HL,TW+T_POSE
        LD      A,(HL)
        INC     A
        RET     Z
        LD      (HL),B
        RET

; ---- the script ---------------------------------------------------------------------

; PLSTART: play the segment at HL (docs/PROTOCOL.md, SCRIPT). The ball is
; where it was until the script puts it elsewhere.
PLSTART: LD     (SPC),HL
        LD      A,1
        LD      (PLAYING),A
        XOR     A
        LD      (NFLY),A
        LD      (NWAIT),A
        LD      (SWINGT),A
        CALL    pmd_tick
        LD      A,(_pmd_frames)
        LD      (PLSEEN),A
        CALL    AIMOFF
        JP      SWOFF

; PLTICK: the script by the clock: the frames that have passed, and the
; picture as the last of them leaves it. A = PLAYING: 0 at its end (SPC is
; then what follows its OP_END). Clobbers everything.
PLTICK: CALL    pmd_tick
        LD      HL,PLSEEN
        LD      A,(_pmd_frames)
        LD      B,A
        SUB     (HL)
        LD      (HL),B
        LD      (PLLEFT),A
        LD      A,(PLAYING)
        RET     Z               ; (no frame has passed)
PLT1:   CALL    SFRAME
        LD      A,(PLAYING)
        OR      A
        JP      Z,PLT2
        LD      HL,PLLEFT
        DEC     (HL)
        JP      NZ,PLT1
PLT2:   CALL    THSHOW
        LD      A,(PLAYING)
        RET

; SFRAME: one frame of the script, in TW. Clobbers everything.
SFRAME: LD      A,(SWINGT)      ; the golfer swings first
        OR      A
        JP      Z,SFR1
        DEC     A
        LD      (SWINGT),A
        LD      A,4
        JP      Z,SWPOSE
        LD      A,(SWINGT)
        CP      SWING_T/2
        LD      A,3
        JP      Z,SWPOSE
        RET
SFR1:   LD      A,(NFLY)
        OR      A
        JP      Z,SFR2
        DEC     A
        LD      (NFLY),A
        CALL    FLY
        JP      BALLTW
SFR2:   LD      A,(NWAIT)
        OR      A
        JP      Z,SFOP
        DEC     A
        LD      (NWAIT),A
        RET
SFOP:   LD      HL,(SPC)
        LD      A,(HL)
        INC     HL
        CP      OP_FLY
        JP      Z,SFFLY
        CP      OP_SIZE
        JP      Z,SFSIZE
        CP      OP_SET
        JP      Z,SFSET
        CP      OP_WAIT
        JP      Z,SFWAIT
        CP      OP_SOUND
        JP      Z,SFSND
        CP      OP_SWING
        JP      Z,SFSWNG
        LD      (SPC),HL        ; OP_END (or no script at all)
        XOR     A
        LD      (PLAYING),A
        RET
SFSET:  LD      DE,BXF
        LD      B,7
        CALL    SFCOPY
        CALL    BALLTW
        JP      SFOP
SFFLY:  LD      A,(HL)          ; its frames, this the first
        INC     HL
        DEC     A
        LD      (NFLY),A
        LD      DE,VX
        LD      B,6
        CALL    SFCOPY
        CALL    FLY
        JP      BALLTW
SFSIZE: LD      A,(HL)
        INC     HL
        LD      (SPC),HL
        LD      (SIZE),A
        CALL    BALLTW
        JP      SFOP
SFWAIT: LD      A,(HL)
        INC     HL
        LD      (SPC),HL
        DEC     A
        LD      (NWAIT),A
        RET
SFSND:  LD      A,(HL)
        INC     HL
        LD      (SPC),HL
        CALL    SNDQUE
        JP      SFOP
SFSWNG: LD      (SPC),HL
        LD      A,SWING_T
        LD      (SWINGT),A
        LD      A,2
        JP      SWPOSE
; B bytes of the script to DE
SFCOPY: LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DEC     B
        JP      NZ,SFCOPY
        LD      (SPC),HL
        RET

; FLY: a frame of flight: each place by its speed.
FLY:    LD      HL,(BXF)
        LD      DE,(VX)
        ADD     HL,DE
        LD      (BXF),HL
        LD      A,(BXI+1)
        ADC     A,0
        LD      B,A
        LD      A,D
        RLA
        JP      NC,FLY1
        DEC     B               ; (a speed under 0)
FLY1:   LD      A,B
        LD      (BXI+1),A
        LD      HL,(BYF)
        LD      DE,(VY)
        ADD     HL,DE
        LD      (BYF),HL
        LD      HL,(SYF)
        LD      DE,(VS)
        ADD     HL,DE
        LD      (SYF),HL
        RET

; BALLTW: the ball and its shadow where the script has them: nowhere if it
; is hidden, or off the picture.
BALLTW: LD      HL,(BXI)
        LD      (TW+T_BX),HL
        LD      A,(SIZE)
        AND     7FH
        LD      B,A
        LD      DE,-PIC_W
        LD      A,L
        ADD     A,E
        LD      A,H
        ADC     A,D
        JP      NC,BTW1
        LD      B,0
BTW1:   LD      A,(BYF+1)
        LD      (TW+T_BY),A
        CP      PIC_H
        JP      C,BTW2
        LD      B,0
BTW2:   LD      A,B
        LD      (TW+T_BS),A
        LD      A,(SIZE)
        RLA
        LD      A,(SYF+1)
        JP      NC,BTW3
        LD      A,0FFH
BTW3:   LD      (TW+T_SY),A
        RET

        SECTION bss_user
SWMODE: DEFS    1
SWSEEN: DEFS    1               ; the frame the gauge last moved
SWFIFTH: DEFS   1               ; the fifths of a sixtieth over
SWFIRE: DEFS    1
BARP:   DEFS    1               ; the gauge's fill, rows
BARDIR: DEFS    1               ; 1: it rises
FALLN:  DEFS    1               ; the sixtieths a mark takes to the line
FALLT:  DEFS    1               ; ...and has fallen
LEVEL:  DEFS    1               ; the power, per cent
SNAP:   DEFS    1               ; the timing: 96 the whole mistake, late; -96 early
PLAYING: DEFS   1               ; a segment is played
PLSEEN: DEFS    1               ; the frame it is at
PLLEFT: DEFS    1               ; the frames it has to catch up
SPC:    DEFS    2               ; its next op
NFLY:   DEFS    1               ; the frames of flight to go
NWAIT:  DEFS    1               ; ...of waiting
SWINGT: DEFS    1               ; ...of the golfer's swing
BXF:    DEFS    1               ; the ball: x, its fraction and 16 bits; y, and its
BXI:    DEFS    2               ;  shadow's, 8.8
BYF:    DEFS    2
SYF:    DEFS    2
VX:     DEFS    2               ; what a frame adds to each, 8.8
VY:     DEFS    2
VS:     DEFS    2
SIZE:   DEFS    1               ; the script's: 0-3, 128 no shadow
        SECTION code_user
