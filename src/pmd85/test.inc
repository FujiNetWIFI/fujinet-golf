; test.inc -- a TEST build: the rig's scenes (tools/pmd85/refcheck.py) fed to
; the decoder in pieces of any size, as the link would, and a sum of the
; picture each leaves on the screen. The rig puts a pack at TPACK:
;
;   the colour mode, how many scenes, a seed for the pieces; then for each
;   scene its length (16 bits) and its bytes
;
; and reads TRES: for each scene its sum and the 125 us steps VDRAW took for
; it, all of it there (each 16 bits); then TDONE, which is 1. Two more kinds
; of pack are about one scene, whose length and bytes come after the seed:
;
;   the mode + 40H: what stands on it: so many times T_SIZE bytes follow,
;     what is wanted one after another, and TRES is the sum of each
;   the mode + 80H: a shot: the script's segments follow, so many. It is
;     played a frame at a time; TRES is the sum of the scene as it is placed,
;     then of every 16th frame of the ball's, then the ball's x and its y and
;     its shadow's, 8.8, as they are at the end

TPACK   EQU     3000H
TSMAX   EQU     32
TEVERY  EQU     16

TEST:   LD      HL,TRES
        LD      (TRP),HL
        LD      A,(TPACK)
        AND     3
        CALL    VMODE
        LD      A,(TPACK)
        AND     0C0H
        JP      NZ,TTHING
        LD      HL,TPACK+3
        LD      (TSP),HL
        LD      A,(TPACK+1)
        LD      (TLEFT),A
        LD      A,(TPACK+2)
        LD      (TRND),A
TS1:    LD      HL,(TSP)
        LD      C,(HL)
        INC     HL
        LD      B,(HL)
        INC     HL
        PUSH    HL
        CALL    VBEGIN
        POP     HL
TS2:    LD      A,(TRND)        ; a piece of 1 to 128 bytes
        LD      E,A
        ADD     A,A
        ADD     A,A
        ADD     A,E
        ADD     A,37
        LD      (TRND),A
        RRCA
        AND     7FH
        INC     A
        LD      E,A             ; or what is left
        LD      A,B
        OR      A
        JP      NZ,TS3
        LD      A,C
        CP      E
        JP      NC,TS3
        LD      E,C
TS3:    PUSH    HL
        PUSH    BC
        PUSH    DE
        LD      C,E
        CALL    VFEED
        CALL    VDRAW
        POP     DE
        POP     BC
        POP     HL
        LD      D,0
        ADD     HL,DE
        LD      A,C
        SUB     E
        LD      C,A
        LD      A,B
        SBC     A,0
        LD      B,A
        OR      C
        JP      NZ,TS2
        LD      (TSP),HL
        CALL    TSUM
        CALL    TPUT
        CALL    VAGAIN          ; the same again, timed
        LD      HL,0
        LD      (_pmd_frames),HL
        LD      HL,(pmd_acc)
        LD      (TACC),HL
        CALL    VDRAW
        CALL    pmd_tick
        LD      HL,(_pmd_frames) ; frames * 160 + the steps over
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      D,H
        LD      E,L
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE
        EX      DE,HL
        LD      HL,(pmd_acc)
        ADD     HL,DE
        EX      DE,HL
        LD      HL,(TACC)
        LD      A,E
        SUB     L
        LD      E,A
        LD      A,D
        SBC     A,H
        LD      D,A
        CALL    TPUT
        LD      HL,TLEFT
        DEC     (HL)
        JP      NZ,TS1
        LD      A,1
        LD      (TDONE),A
TS9:    JP      TS9

; things on a scene
TTHING: PUSH    AF
        LD      A,(TPACK+1)
        LD      (TLEFT),A
        CALL    VBEGIN
        LD      HL,(TPACK+3)
        LD      DE,TPACK+5
TT1:    LD      A,H             ; 255 bytes at a time
        OR      A
        LD      A,L
        JP      Z,TT2
        LD      A,255
TT2:    OR      A
        JP      Z,TT4
        LD      C,A
        LD      A,L
        SUB     C
        LD      L,A
        JP      NC,TT3
        DEC     H
TT3:    PUSH    HL
        PUSH    BC
        PUSH    DE
        EX      DE,HL
        CALL    VFEED
        CALL    VDRAW
        POP     DE
        POP     BC
        POP     HL
        LD      A,E
        ADD     A,C
        LD      E,A
        JP      NC,TT1
        INC     D
        JP      TT1
TT4:    EX      DE,HL
        LD      (TSP),HL
        CALL    THPIN
        POP     AF
        RLCA
        JP      C,TSHOT
TT5:    LD      HL,(TSP)        ; what is wanted
        LD      DE,TW
        LD      B,T_SIZE
TT6:    LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DEC     B
        JP      NZ,TT6
        LD      (TSP),HL
        CALL    THSHOW
        CALL    TSUM
        CALL    TPUT
        LD      HL,TLEFT
        DEC     (HL)
        JP      NZ,TT5
TT9:    LD      A,1
        LD      (TDONE),A
        JP      TS9
; a shot
TSHOT:  CALL    PLACE
        CALL    TSUM
        CALL    TPUT
        LD      A,TEVERY
        LD      (TRND),A
        LD      HL,(TSP)
TH20:   CALL    PLSTART
TH21:   CALL    SFRAME
        CALL    THSHOW          ; (each drawn, as on a machine that keeps up)
        LD      A,(SWINGT)
        OR      A
        JP      NZ,TH21
        LD      A,(PLAYING)
        OR      A
        JP      Z,TH22
        LD      A,(TSWUNG)      ; (the frame on which the swing ends is its own)
        OR      A
        LD      A,1
        LD      (TSWUNG),A
        JP      Z,TH21
        LD      HL,TRND
        DEC     (HL)
        JP      NZ,TH21
        LD      (HL),TEVERY
        CALL    TSUM
        CALL    TPUT
        JP      TH21
TH22:   LD      HL,TLEFT
        DEC     (HL)
        LD      HL,(SPC)
        JP      NZ,TH20
        LD      HL,(BXI)
        EX      DE,HL
        CALL    TPUT
        LD      HL,(BYF)
        EX      DE,HL
        CALL    TPUT
        LD      HL,(SYF)
        EX      DE,HL
        CALL    TPUT
        JP      TT9

TPUT:   LD      HL,(TRP)
        LD      (HL),E
        INC     HL
        LD      (HL),D
        INC     HL
        LD      (TRP),HL
        RET

; TSUM: DE = a sum of the picture's bytes: turned left one bit, the byte
; added; and turned once more after each line, or lines would be alike.
TSUM:   LD      HL,VRAM+PIC_Y*64
        LD      DE,0
        LD      C,PIC_H
TM1:    LD      B,48
TM2:    EX      DE,HL
        ADD     HL,HL
        JP      NC,TM3
        INC     L
TM3:    EX      DE,HL
        LD      A,(HL)
        ADD     A,E
        LD      E,A
        JP      NC,TM4
        INC     D
TM4:    INC     HL
        DEC     B
        JP      NZ,TM2
        PUSH    DE
        LD      DE,16
        ADD     HL,DE
        EX      (SP),HL
        ADD     HL,HL
        JP      NC,TM5
        INC     L
TM5:    EX      DE,HL
        POP     HL
        CALL    pmd_tick
        DEC     C
        JP      NZ,TM1
        RET

        SECTION bss_user
TRP:    DEFS    2
TSP:    DEFS    2
TLEFT:  DEFS    1
TRND:   DEFS    1
TACC:   DEFS    2
TSWUNG: DEFS    1
TRES:   DEFS    TSMAX*4
TDONE:  DEFS    1
        SECTION code_user
