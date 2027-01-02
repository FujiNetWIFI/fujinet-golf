; view.inc -- the picture: a SCENE's bytes (docs/PROTOCOL.md, FAM_CELL) to
; video RAM, in the colour mode there is.
;
; A scene's bytes are kept (SCENE), so that the picture can be drawn again:
; in other colours, or after a screen of words. They are drawn as they come:
; VFEED adds some, VDRAW draws every pair of lines that is all there. A pair
; that is not is begun again when more has come: a byte no scene has, VSENT,
; stands after the last one and stops it.
;
; A cell is a video byte by two lines, and has one hue and black. Each class
; has dots for each of four lines, and bids for the cell with a key: less the
; more of its dots a run has lit there, and its hue's two attributes. Each line of a pair is made in a page of its own (DOTA, DOTB,
; the column in the low byte); in a third (KEYS) is the least key each cell
; has met, which is the one whose hue it gets. Then the pair goes to the
; screen. (server/internal/pmd85 is the same, and the tables are from it.)

DOTA    EQU     WORK            ; the even line's dots (0-47; to 127 is spare)
DOTB    EQU     WORK+100H       ; the odd line's
KEYS    EQU     WORK+200H
FILLC   EQU     DOTA+80H        ; code: LD (HL),C : INC L, 48 times; to VTAIL
FILLK   EQU     DOTB+80H        ; LD (HL),A : INC L; to VK9. (Entered so that as
                                ;  many are left as there are bytes to fill)
ADVT    EQU     WORK+300H       ; a run of 0-15 dots from a byte's dot D, at
                                ;  D*16+run: the dot it ends at * 16, the bytes on
MASKT   EQU     ADVT+80H        ; at D*16: the dots from D on; at D*16+1: those before
                                ;  D; then how many there are of each
CLST    EQU     WORK+400H       ; at class*16: dots for lines 0-3; at 9-14 the
                                ;  keys for 1 to 6 dots of it on a line of a cell
DIVQ    EQU     WORK+500H       ; a long run, by its length byte: its bytes,
DIVR    EQU     WORK+600H       ;  and the dots over
SHFT    EQU     WORK+700H       ; six dots moved 0-5 to the right (things.inc): at
                                ;  move*128 what stays in the byte, 64 on the rest
WORKEND EQU     WORK+0A00H

VSENT   EQU     0A0H            ; (a run of class 10: there is none)

; VINIT: the tables that are the same in every mode.
VINIT:  LD      HL,VRAM+3FFFH   ; (a byte that does not show)
        LD      A,(HL)
        CPL
        LD      B,A
        LD      (HL),A
        LD      A,(HL)
        LD      (HL),0
        CP      B
        JP      Z,VI0
        LD      A,08H           ; a PMD 85-3 in its own mode reads its ROM at
        OUT     (0F7H),A        ;  E000H, and only writes there reach the screen:
VI0:                            ;  PC4 at 0 gives it RAM everywhere
        LD      HL,ADVT
        LD      D,0             ; D: the dot
VI1:    LD      E,0             ; E: the run
VI2:    LD      A,D
        ADD     A,E
        LD      B,0
VI3:    CP      6
        JP      C,VI4
        SUB     6
        INC     B
        JP      VI3
VI4:    ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        OR      B
        LD      (HL),A
        INC     HL
        INC     E
        LD      A,E
        CP      16
        JP      NZ,VI2
        INC     D
        LD      A,D
        CP      6
        JP      NZ,VI1
        LD      HL,MASKT
        LD      BC,0            ; B: the dots before D; C: D
VI5:    LD      A,B
        XOR     3FH
        LD      (HL),A
        INC     HL
        LD      (HL),B
        INC     HL
        LD      A,6
        SUB     C
        LD      (HL),A
        INC     HL
        LD      (HL),C
        INC     C
        LD      DE,13
        ADD     HL,DE
        LD      A,B
        ADD     A,A
        OR      1
        LD      B,A
        CP      3FH
        JP      NZ,VI5
        LD      HL,DIVQ
        LD      BC,2*256+4      ; 16 dots: 2 bytes and 4
VI6:    LD      (HL),B
        INC     H
        LD      (HL),C
        DEC     H
        INC     C
        LD      A,C
        CP      6
        JP      NZ,VI7
        LD      C,0
        INC     B
VI7:    INC     L
        JP      NZ,VI6
        LD      HL,FILLC
        LD      DE,VTAIL
        LD      C,71H           ; LD (HL),C
        CALL    VI8
        LD      HL,FILLK
        LD      DE,VK9
        LD      C,77H           ; LD (HL),A
VI8:    LD      B,48
VI9:    LD      (HL),C
        INC     L
        LD      (HL),2CH        ; INC L
        INC     L
        DEC     B
        JP      NZ,VI9
        LD      (HL),0C3H       ; JP
        INC     L
        LD      (HL),E
        INC     L
        LD      (HL),D
        RET

; VMODE: colour mode A (0 one colour, 1 RGBM, 2 ColorACE) from now on. What
; is on the screen stays: VAGAIN draws the picture again.
VMODE:  LD      (CMODE),A
        LD      HL,MODETAB
        LD      DE,MODELEN
VM1:    OR      A
        JP      Z,VM2
        ADD     HL,DE
        DEC     A
        JP      VM1
VM2:    LD      DE,CLST
        LD      C,10
VM3:    LD      B,4
        CALL    VM4
        LD      A,E             ; the keys for 1 to 6 dots, at 9
        ADD     A,5
        LD      E,A
        LD      B,6
        CALL    VM4
        INC     DE
        DEC     C
        JP      NZ,VM3
        LD      DE,WORDS        ; the hues
        LD      B,NHUES
VM4:    LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DEC     B
        JP      NZ,VM4
        RET

; VBEGIN: a new scene: none of it here yet.
VBEGIN: LD      HL,SCENE
        LD      (VEND),HL
        LD      (HL),VSENT
; VAGAIN: the scene there is, from the top.
VAGAIN: XOR     A
        LD      (VREP),A
        LD      (VLINE),A
        LD      HL,SCENE+SCENE_HDR
        LD      (VNEXT),HL
        LD      (VROW),HL
        LD      HL,VRAM+PIC_Y*64
        LD      (VDST),HL
        RET

; VFEED: C more bytes (1-255) of the scene, at HL. What does not fit is left
; out (CY). Clobbers everything.
VFEED:  EX      DE,HL
        LD      HL,(VEND)
        LD      B,0
        PUSH    BC
        PUSH    HL
        ADD     HL,BC
        LD      BC,-(SCENE+SCN_MAX+1) ; past the end of SCENE?
        LD      A,L
        ADD     A,C
        LD      A,H
        ADC     A,B
        POP     HL
        POP     BC
        RET     C
VF1:    LD      A,(DE)
        LD      (HL),A
        INC     DE
        INC     HL
        DEC     C
        JP      NZ,VF1
        LD      (VEND),HL
        LD      (HL),VSENT
        OR      A
        RET

; VDRAW: every pair of lines that is here, to the screen. NC: the picture is
; whole. CY: more must come. Clobbers everything.
VDRAW:  LD      A,(VLINE)
        CP      PIC_H
        RET     NC
        LD      HL,VEND         ; nothing but the header, or less?
        LD      A,(HL)
        SUB     (SCENE+SCENE_HDR)&0FFH
        INC     HL
        LD      A,(HL)
        SBC     A,(SCENE+SCENE_HDR)/256
        RET     C
        LD      A,(VREP)        ; two lines more of a row that has had four?
        CP      2
        JP      C,VD1
        LD      A,(VTOP)
        ADD     A,3
        LD      B,A
        LD      A,(VLINE)
        CP      B
        JP      C,VD1
        JP      NZ,VCOPY
VD1:    LD      A,(VREP)        ; (where the pair begins, if it must be left)
        LD      (VREP0),A
        LD      HL,(VNEXT)
        LD      (VNEXT0),HL
        LD      HL,(VROW)
        LD      (VROW0),HL
        LD      HL,0            ; no class has been in any cell
        ADD     HL,SP
        LD      (VSP),HL
        LD      SP,KEYS+48
        LD      HL,0FFFFH
        REPT    24
        PUSH    HL
        ENDR
        LD      HL,(VSP)
        LD      SP,HL
        LD      A,(VLINE)
        AND     3
        LD      (VPH+1),A
        LD      HL,VKSET        ; the even line is the first in its cells
        LD      (VKJ+1),HL
        LD      A,DOTA/256
        CALL    VROWDO
        JP      C,VSTARV
        LD      HL,VPH+1
        INC     (HL)
        LD      HL,VKMIN        ; the odd one is not; the same row again has
        LD      A,(VREP)        ;  the same keys
        OR      A
        JP      Z,VD2
        LD      HL,VKNONE
VD2:    LD      (VKJ+1),HL
        LD      A,DOTB/256
        CALL    VROWDO
        JP      C,VSTARV
; the pair to the screen
        LD      HL,(VDST)
        EX      DE,HL
        LD      BC,KEYS
        LD      HL,DOTA
VP1:
        REPT    4
        LD      A,(BC)          ; the even line: the key's bits 2-3
        INC     C
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,A
        AND     0C0H
        OR      (HL)
        INC     L
        LD      (DE),A
        INC     E
        ENDR
        LD      A,L
        CP      48
        JP      NZ,VP1
        LD      A,E             ; the next line, always 16 bytes on, in this page
        ADD     A,16            ; (PIC_Y is even)
        LD      E,A
        LD      HL,DOTB
        LD      C,L
VP2:
        REPT    4
        LD      A,(BC)          ; the odd line: its bits 0-1
        INC     C
        RRCA
        RRCA
        AND     0C0H
        OR      (HL)
        INC     L
        LD      (DE),A
        INC     E
        ENDR
        LD      A,L
        CP      48
        JP      NZ,VP2
VD3:    LD      HL,16
        ADD     HL,DE
        LD      (VDST),HL
        LD      HL,VLINE
        INC     (HL)
        INC     (HL)
        CALL    pmd_tick
        JP      VDRAW

;  the pair is as the one four lines up, its video RAM 256 bytes back
VCOPY:  LD      HL,VREP
        DEC     (HL)
        DEC     (HL)
        LD      HL,(VDST)
        LD      D,H
        LD      E,L
        DEC     H
        CALL    VC1
        LD      A,E
        ADD     A,16
        LD      E,A
        LD      L,A
        CALL    VC1
        JP      VD3
VC1:    LD      B,6
VC2:
        REPT    8
        LD      A,(HL)
        LD      (DE),A
        INC     L
        INC     E
        ENDR
        DEC     B
        JP      NZ,VC2
        RET

VSTARV: LD      A,(VREP0)       ; the pair is not all here: back to its beginning
        LD      (VREP),A
        LD      HL,(VNEXT0)
        LD      (VNEXT),HL
        LD      HL,(VROW0)
        LD      (VROW),HL
        SCF
        RET

; VROWDO: a line into page A. CY: its bytes are not all here.
VROWDO: LD      (VCOL+1),A
        LD      (VPG1+1),A
        LD      (VPG2+1),A
        XOR     A
        LD      (VCOL),A
        LD      (VDD+1),A
        LD      HL,(VNEXT)
        EX      DE,HL
        LD      HL,VREP
        LD      A,(HL)
        OR      A
        JP      NZ,VR2
        LD      A,(DE)
        CP      ROW_REPEAT
        JP      C,VR3
        INC     DE              ; the row above, so many times more
        AND     0FH
        INC     A
        LD      (HL),A
        EX      DE,HL
        LD      (VNEXT),HL
VR2:    LD      HL,VREP
        DEC     (HL)
        LD      HL,(VROW)
        EX      DE,HL
        JP      VRUN
VR3:    EX      DE,HL           ; a row of its own
        LD      (VROW),HL
        EX      DE,HL
        LD      A,(VCOL+1)      ; (its line: VLINE or the next)
        SUB     DOTA/256
        LD      HL,VLINE
        ADD     A,(HL)
        LD      (VTOP),A
        CALL    VRUN
        RET     C
        EX      DE,HL
        LD      (VNEXT),HL
        OR      A
        RET

; VRUN: runs from DE until the line is full. VCOL is where in the line's
; page, VDD the dot in the byte, times 16.
VRUN:   LD      A,(DE)
        INC     DE
        LD      C,A
        AND     0FH
        JP      Z,VLONG
VDD:    OR      0
        LD      L,A
        LD      H,ADVT/256
        LD      A,(HL)
        LD      B,A
        AND     0F0H
        LD      (VNEWD),A
        LD      A,B
        AND     0FH
        LD      B,A             ; B: the bytes it goes on
VR4:    LD      A,C             ; the class: C its dots on this line, VKEY its key
        AND     0F0H
        LD      L,A
        LD      H,CLST/256
VPH:    OR      0
        LD      C,A
        LD      A,L
        OR      8
        LD      (VCLS),A
        OR      6               ; (the key of a whole byte)
        LD      L,A
        LD      A,(HL)
        LD      (VKEY),A
        LD      L,C
        LD      C,(HL)
        LD      A,(VDD+1)
        LD      HL,VCOL
        LD      L,(HL)          ; (H: below)
        OR      A
        JP      Z,VFULL
; begun inside a byte: the dots from there on, and if it ends in it before the end
        LD      H,A             ; (VDD)
        LD      A,B
        OR      A
        LD      A,H
        JP      Z,VIN
        PUSH    BC
        PUSH    HL
        OR      MASKT&0FFH
        LD      L,A
        LD      H,MASKT/256
        LD      A,(HL)
        AND     C
        LD      C,A
        INC     L
        INC     L
        LD      A,(VCLS)
        ADD     A,(HL)
        CALL    VORKEY
        POP     BC
        INC     L
        DEC     B
VFULL:  LD      A,B             ; whole bytes
        OR      A
        JP      Z,VTAIL
VKJ:    JP      VKSET
VKSET:  LD      A,96+(FILLK&0FFH) ; no run was in these cells before
        SUB     B
        SUB     B
        LD      (VKS1+1),A
        LD      H,KEYS/256
        LD      A,(VKEY)
VKS1:   JP      FILLK
VKMIN:  LD      H,KEYS/256      ; the line above was
        PUSH    BC
        LD      A,(VKEY)
VK1:    CP      (HL)
        JP      NC,VK2
        LD      (HL),A
VK2:    INC     L
        DEC     B
        JP      NZ,VK1
        POP     BC
VK9:    LD      A,L
        SUB     B
        LD      L,A
VKNONE: LD      A,96+(FILLC&0FFH)
        SUB     B
        SUB     B
        LD      (VKS2+1),A
VPG1:   LD      H,0
VKS2:   JP      FILLC
VTAIL:  LD      A,(VNEWD)       ; the first dots of the byte it ends in
        LD      (VDD+1),A
        OR      A
        JP      Z,VEOR
        PUSH    HL
        OR      (MASKT&0FFH)+1
        LD      L,A
        LD      H,MASKT/256
        LD      A,(HL)
        AND     C
        LD      C,A
        INC     L
        INC     L
        LD      A,(VCLS)
        ADD     A,(HL)
        LD      L,A
        LD      H,CLST/256
        LD      B,(HL)
        POP     HL
VPG2:   LD      H,0
        LD      (HL),C
        LD      H,KEYS/256
        LD      A,B
        CP      (HL)
        JP      NC,VEOR
        LD      (HL),A
VEOR:   LD      A,L
        LD      (VCOL),A
        CP      48
        JP      C,VRUN
        OR      A
        RET
; begun and ended inside a byte (not at its first dot)
VIN:    PUSH    HL
        LD      L,A
        OR      MASKT&0FFH
        LD      H,A
        LD      A,(VNEWD)
        LD      (VDD+1),A
        LD      B,A             ; B: where it ends, H: its mask's place
        SUB     L
        OR      (MASKT&0FFH)+3  ; (the dots between)
        LD      L,H
        LD      H,MASKT/256
        PUSH    AF
        LD      A,(HL)
        AND     C
        LD      C,A
        LD      A,B
        OR      (MASKT&0FFH)+1
        LD      L,A
        LD      A,(HL)
        AND     C
        LD      C,A
        POP     AF
        LD      L,A
        LD      A,(VCLS)
        ADD     A,(HL)
        CALL    VORKEY
        JP      VEOR

; VORKEY: the dots C into the line's byte that is on the stack (L: HL is
; taken from under the return address), and the key at A in the classes' page.
VORKEY: LD      L,A
        LD      H,CLST/256
        LD      B,(HL)
        POP     HL
        EX      (SP),HL
        LD      A,(VCOL+1)
        LD      H,A
        LD      A,(HL)
        OR      C
        LD      (HL),A
        LD      H,KEYS/256
        LD      A,B
        CP      (HL)
        RET     NC
        LD      (HL),A
        RET

; a run of 16 to 271: its length less 16 in the next byte. Or the end of
; what has come.
VLONG:  LD      A,C
        CP      VSENT
        CCF
        RET     C
        LD      HL,(VEND)       ; is that byte here? (DE < VEND)
        LD      A,E
        SUB     L
        LD      A,D
        SBC     A,H
        CCF
        RET     C
        LD      A,(DE)
        INC     DE
        LD      L,A
        LD      H,DIVQ/256
        LD      B,(HL)
        INC     H
        LD      A,(VDD+1)
        OR      (HL)
        LD      L,A
        LD      H,ADVT/256
        LD      A,(HL)
        LD      H,A
        AND     0F0H
        LD      (VNEWD),A
        LD      A,H
        AND     0FH
        ADD     A,B
        LD      B,A
        JP      VR4

        SECTION bss_user
CMODE:  DEFS    1               ; the colour mode
WORDS:  DEFS    8               ; the hues, even line's attribute and odd's: the rows
HFLAG:  DEFS    2               ;  of words, the flag,
HZONES: DEFS    6               ;  the gauge's zones, its top first,
        DEFS    8               ;  four seats (words.inc's styles)
VEND:   DEFS    2               ; after the last of the scene's bytes
VLINE:  DEFS    1               ; the picture's lines drawn
VDST:   DEFS    2               ; the next one's video RAM
VREP:   DEFS    1               ; the row VROW so many times more
VNEXT:  DEFS    2               ; the next byte to read
VROW:   DEFS    2               ; the last row's first
VTOP:   DEFS    1               ; the line it began on
VREP0:  DEFS    1               ; ...all three as the pair began
VNEXT0: DEFS    2
VROW0:  DEFS    2
VSP:    DEFS    2
VCOL:   DEFS    2               ; where the run begins: the byte, the page
VNEWD:  DEFS    1               ; the dot it ends at, times 16
VKEY:   DEFS    1
VCLS:   DEFS    1               ; the class * 16 + 8
SCENE:  DEFS    SCN_MAX+1
        SECTION code_user
