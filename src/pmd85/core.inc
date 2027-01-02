; core.inc -- a frame of the game: the clock, the keys; and odds and ends.
; There is no interrupt: the clock is the 8253's counter, polled (timer.asm).

; the keys that walk (INDIR, EVDIR)
D_UP    EQU     1
D_DOWN  EQU     2
D_LEFT  EQU     4
D_RIGHT EQU     8

; FRAME: the next 50 Hz frame, or at once if one has passed: DT, the frames
; since the last time (255 at the most); the beeper's turn; then the keys: INDIR the arrows that
; are down, EVDIR those that went down, EVBTN not 0 if SPACE or SHIFT did,
; EVKEY any other key that did (ASCII capitals and digits, K_*; K_NONE).
; Clobbers everything.
FRAME:  CALL    pmd_tick
        LD      HL,(LASTF)
        EX      DE,HL
        LD      HL,(_pmd_frames)
        LD      A,L
        SUB     E
        LD      C,A
        LD      A,H
        SBC     A,D
        LD      B,A
        OR      C
        JP      Z,FRAME
        LD      (LASTF),HL
        LD      A,B
        OR      A
        LD      A,C
        JP      Z,FR1
        LD      A,255
FR1:    LD      (DT),A
        CALL    SNDTICK
INPOLL: CALL    KEYPOLL
        LD      HL,KLKEY        ; what went down since the last time
        LD      A,(HL)
        LD      (HL),K_NONE
        LD      (EVKEY),A
        INC     HL
        LD      A,(HL)
        LD      (HL),0
        LD      (EVDIR),A
        INC     HL
        LD      A,(HL)
        LD      (HL),0
        LD      (EVBTN),A
        RET

; KEYPOLL: the keys read, and those that went down kept for INPOLL. A pass that
; draws (a screen of words, a picture) takes longer than a key is down, so the
; clock calls this too, every second frame (SNDFRM). Clobbers everything.
KEYPOLL: CALL   _pmd_kscan      ; L: the key that went down (column * 5 + bit)
        LD      A,L
        CP      75
        JP      NC,IP1
        LD      E,A
        LD      D,0
        LD      HL,KEYTAB
        ADD     HL,DE
        LD      A,(HL)
        OR      A
        JP      Z,IP1
        LD      C,A
        LD      A,(KLKEY)       ; (the first one stands)
        CP      K_NONE
        JP      NZ,IP1
        LD      A,C
        LD      (KLKEY),A
IP1:    LD      HL,INDIR
        LD      A,(HL)
        CPL
        LD      B,A
        LD      A,(_pmd_dir)
        LD      (HL),A
        AND     B
        LD      HL,KLDIR
        OR      (HL)
        LD      (HL),A
        LD      HL,INBTN        ; SPACE or SHIFT (SPACE is hard to press on many a
        LD      A,(HL)          ;  PMD 85)
        CPL
        LD      B,A
        LD      A,(_pmd_btn)
        LD      (HL),A
        AND     B
        LD      HL,KLBTN
        OR      (HL)
        LD      (HL),A
        RET

; the scan's keys, a column a line (fujinet-lobby's PMD 85 table, unshifted,
; in capitals); 0: none of ours
KEYTAB:  DB      K_ESC,"1QA",0
        DB      0,"2WSY"
        DB      0,"3EDX"
        DB      0,"4RFC"
        DB      0,"5TGV"
        DB      0,"6ZHB"
        DB      0,"7UJN"
        DB      0,"8IKM"
        DB      0,"9OL,"
        DB      0,"0P;."
        DB      0,"_@:/"
        DB      0,0,0,0,0               ; 11: K11 ...
        DB      0,0,K_BACK,0,0          ; 12: WRK INS LEFT (rubs out too) |<-
        DB      0,K_BACK,0,0,K_ENT      ; 13: C-D DEL UP END EOL
        DB      0,0,0,0,K_ENT           ; 14: CLR RCL RIGHT ->| EOL

; GOKEY: NZ if SPACE, SHIFT or EOL went down. Clobbers A, B.
GOKEY:  LD      A,(EVBTN)
        OR      A
        RET     NZ
        LD      A,(EVKEY)
        CP      K_ENT
        LD      A,0
        JP      NZ,GK1
        INC     A
GK1:    OR      A
        RET

; CMPHD: HL against DE, as CP does it: Z the same, CY HL is less. Clobbers A.
CMPHD:  LD      A,H
        CP      D
        RET     NZ
        LD      A,L
        CP      E
        RET
; SUBHD: HL less DE; CY if it was less. (Z says nothing.) Clobbers A.
SUBHD:  LD      A,L
        SUB     E
        LD      L,A
        LD      A,H
        SBC     A,D
        LD      H,A
        RET
; ADDHA: HL more by A. Clobbers A.
ADDHA:  ADD     A,L
        LD      L,A
        RET     NC
        INC     H
        RET
; WORDAT: HL = the word at HL. Clobbers A.
WORDAT: LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        RET
; COPY: BC bytes (not 0) at HL to DE, both going on. FILL: BC bytes at HL = E.
COPY:   LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DEC     BC
        LD      A,B
        OR      C
        JP      NZ,COPY
        RET
FILL:   LD      (HL),E
        INC     HL
        DEC     BC
        LD      A,B
        OR      C
        JP      NZ,FILL
        RET
; ZERO: BC bytes at HL = 0.
ZERO:   LD      E,0
        JP      FILL

; SEATAT: HL = seat A's record in the STATE. Clobbers A, DE.
SEATAT: LD      L,A
        LD      H,0
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,HL
        LD      DE,ST+O_SEATS
        ADD     HL,DE
        RET

; our own cues, after the server's (SNDQUE)
UI_TICK   EQU   9               ; a choice moves
UI_SELECT EQU   10              ; a choice is made
UI_GO     EQU   11              ; the ball is struck on the line; off we go
UI_TURN   EQU   12              ; it is our shot

        SECTION bss_user
LASTF:  DEFS    2
DT:     DEFS    1
INDIR:  DEFS    1
EVDIR:  DEFS    1
INBTN:  DEFS    1
EVBTN:  DEFS    1
EVKEY:  DEFS    1
KLKEY:  DEFS    1               ; (in this order: INPOLL)
KLDIR:  DEFS    1
KLBTN:  DEFS    1
        SECTION code_user
