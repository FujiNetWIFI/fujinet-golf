; core.inc -- start-up, the raster, paging, the frame, input. Resident.
; (FujiBarrage's src/astrocade core, with this game's raster.)
;
; Interrupts are ON: IM 2, I = 4FH (refresh cycles land in screen RAM, never
; on the cart's hotspot pages), the vector word in RAM. The handlers save
; what they use on the stack. They never touch MAGIC or XPAND.

; ---- start-up --------------------------------------------------------------------
; RESET restarts here (RSTENT) but never resets the cart: the page, the
; socket and ACKSEQ are as they were. So everything is set up afresh.
PRGSTR: DI
        LD      SP,STACK
        LD      HL,STKLOW       ; the stack's cells: A5H (a rig counts the ones
        LD      DE,STKLOW+1     ;  left at its bottom: the high-water mark)
        LD      BC,STACK-STKLOW-1
        LD      (HL),0A5H
        LDIR
        LD      HL,NORMEM       ; the screen and every variable: zero (the BIOS's
        LD      DE,NORMEM+1     ;  menu leaves its text in the variables)
        LD      BC,STKLOW-NORMEM-1
        LD      (HL),0
        LDIR
        CALL    SNDOFF          ; the chip silent (SNDSH is zero)
        LD      A,0FFH
        LD      (KRAW),A
        LD      HL,B_PLAIN      ; a screen of words: white on black
        CALL    TEXTSCR
        CALL    INTON
        LD      A,(FNMAGF)      ; the cart: 'F','N', protocol 2 or later
        CP      'F'
        JR      NZ,STBAD
        LD      A,(FNMAGN)
        CP      'N'
        JR      NZ,STBAD
        LD      A,(FNPVER)
        CP      2
        JP      C,STBAD
        LD      HL,FLAGS        ; the cart is ours: the frame's interrupt plays
        SET     4,(HL)          ;  the sound (FL_SNDON)
        XOR     A               ; the main loop: page 0's (mapped, CURPG 0)
        LD      (CURPG),A
        LD      A,(FNBKSEL+PG_BOOT)
        LD      HL,MAININIT
        JP      (HL)
; STBAD: no FujiNet cart, or one too old for APPBANK images: say so, stop.
STBAD:  LD      HL,SNEEDFW
        LD      DE,5*TXH*256+12
        LD      C,3*4
        CALL    TXTAT
        LD      HL,SNEEDF2
        LD      DE,6*TXH*256+12
        LD      C,3*4
        CALL    TXTAT
STHALT: HALT
        JR      STHALT
SNEEDFW: DB     "NEEDS A FUJINET",0
SNEEDF2: DB     "CART, PROTO 2",0

; ---- the raster ------------------------------------------------------------------
; INTON: IM 2 through VECTOR; the frame's interrupt starts the chain.
INTON:  LD      HL,FRMISR
        LD      (VECTOR),HL
        LD      A,4FH           ; I: refresh cycles stay in screen RAM
        LD      I,A
        IM      2
        LD      A,VECTOR AND 0FFH
        OUT     (INFBK),A
        LD      A,TFRSCAN
        OUT     (INLIN),A
        LD      A,08H           ; the screen's interrupt on, held until taken
        OUT     (INMOD),A
        EI
        RET

; The play screen's interrupts. Every write lands in lines that do not show
; what it changes (the server fits the picture's bands so: a register is
; written only after two rows in which nothing is drawn in it), so an
; interrupt may come a scanline early or late and the picture is the same.
; (tools/astro/timing.sh builds the client with each a scanline early and late.)
;
;   the frame's   under the screen: the header's registers, all nine
;   the top's     in the two blank lines over the picture: the first
;                 band's, all nine (TOPBLK)
;   a band's      in the two rows before its first: its writes, a port and
;                 a value each (BANDT)
;   the words'    in the two blank lines under the picture: the registers
;                 of the row of words (WORDBLK)
;
; A screen of words has the frame's and a band's a row or a run of rows
; (TXTISR, bands.inc).

; FRMISR: the frame's, under the screen: the clock; then, the play screen,
; the header's registers and the top's interrupt; a screen of words, its
; kept colours and its first band.
FRMISR: PUSH    AF
        PUSH    BC
        PUSH    HL
        LD      HL,(FRAMES)
        INC     HL
        LD      (FRAMES),HL
        LD      A,(FLAGS)       ; the sound's jiffy (the sound page's E_TICK), in
        AND     FL_SNDON        ;  the shadow registers; IX kept. The interrupt
        JR      Z,FRM0          ;  may land anywhere, so the sound's page is
        EXX                     ;  mapped by the raw select (not SELPG: CURPG is
        PUSH    IX              ;  the program's page and stays) and the
        LD      A,(FNBKSEL+PG_SND) ; interrupted page selected again after.
        CALL    E_TICK
        LD      A,(CURPG)
        ADD     A,80H
        LD      E,A
        LD      D,FNRSELP
        LD      A,(DE)
        POP     IX
        EXX
FRM0:
        LD      A,(FLAGS)
        AND     FL_PLAY
        JR      Z,FRTXT
        LD      HL,HEADROM      ; (the header's never change: look.inc)
        LD      BC,8*256+COLBX
        OTIR
        LD      A,(HL)
        OUT     (HORCB),A
        LD      A,TOPSCAN+SHIFT
        OUT     (INLIN),A
        LD      HL,TOPISR
        JP      ISRX
FRTXT:  XOR     A               ; black: L0, L2, L3, R0
        OUT     (COL0L),A
        OUT     (COL2L),A
        OUT     (COL3L),A
        OUT     (COL0R),A
        LD      HL,(BANDTB)     ; the first band: HORCB, R3, R2, R1, L1
        LD      A,(HL)
        INC     HL
        OUT     (HORCB),A
        LD      BC,4*256+COLBX  ; OUTI: registers 3, 2, 1 (B after its DEC)
        OUTI
        OUTI
        OUTI
        LD      A,(HL)
        INC     HL
        OUT     (COL1L),A
        LD      A,(HL)          ; the next interrupt's scanline
        INC     HL
        LD      (BANDP),HL
        OUT     (INLIN),A
        CP      TFRSCAN
        JP      Z,ISRY          ; (one band: the frame's again)
        LD      HL,TXTISR
        JP      ISRX

; TOPISR: the top's, in the blank lines over the picture.
TOPISR: PUSH    AF
        PUSH    BC
        PUSH    HL
        LD      HL,TOPBLK
        LD      A,(FLAGS)       ; a picture whose bands are not whole yet: black
        AND     FL_SHOW
        JR      NZ,TOP1
        LD      HL,BLKTOP
TOP1:   DS      TPAD2           ; (NOPs: the first write a scanline and a bit on)
        LD      BC,8*256+COLBX
        OTIR
        LD      A,(HL)
        OUT     (HORCB),A
        INC     HL              ; (BANDT follows TOPBLK: the first band's scanline)
        LD      A,(HL)
        ASKLIN
        INC     HL
        LD      (BANDP),HL
        CP      UNDSCAN         ; (a picture with no band after the first)
        LD      HL,WRDISR
        JP      Z,ISRX
        LD      HL,BNDISR
        JP      ISRX

; BNDISR: a band's: its writes, and the next interrupt asked for. (While
; the gauge is up the table's writes are the gauge's own, p_thing.inc: this
; is the one interrupt either way. A band of six writes asks for the next
; 382 T after its own was taken, and the next may be four scanlines on,
; 456 T: nothing in the main program may hold interrupts off for more than
; an instruction or two while the picture is on the screen.)
BNDISR: PUSH    AF
        PUSH    BC
        PUSH    HL
        LD      HL,(BANDP)
        LD      B,(HL)          ; its writes
        INC     HL
        INC     B
        DEC     B
        JR      Z,BNI2
BNI1:   LD      C,(HL)
        INC     HL
        OUTI
        JR      NZ,BNI1
BNI2:   LD      A,(HL)          ; the next interrupt
        INC     HL
        LD      (BANDP),HL
        ASKLIN
        CP      UNDSCAN
        JR      NZ,ISRY
        LD      HL,WRDISR
        JR      ISRX

; WRDISR: the words', in the blank lines under the picture: the boundary
; first (the margins go black with it), then the eight colours.
WRDISR: PUSH    AF
        PUSH    BC
        PUSH    HL
        DS      TPAD
        LD      A,(WORDBLK+8)
        OUT     (HORCB),A
        LD      HL,WORDBLK
        LD      BC,8*256+COLBX
        OTIR
        LD      A,FRMSCAN+SHIFT
        OUT     (INLIN),A
        LD      HL,FRMISR
ISRX:   LD      (VECTOR),HL
ISRY:   POP     HL
        POP     BC
        POP     AF
        EI
        RETI

; TXTISR: a band of a screen of words (FujiBlast's): HORCB, R3, R2, R1, L1,
; then the next band's scanline (TFRSCAN after the last). Its five writes
; must land in the band's first scanline: it is asked for a scanline early
; and pads (TBPAD, FujiBlast's measure).
TXTISR: PUSH    AF
        PUSH    BC
        PUSH    HL
        LD      HL,(BANDP)
        LD      A,(HL)          ; HORCB
        INC     HL
        LD      BC,4*256+COLBX  ; OUTI: registers 3, 2, 1 (B after its DEC)
        DS      TBPAD           ; NOPs
        OUT     (HORCB),A
        OUTI                    ; R3
        OUTI                    ; R2
        OUTI                    ; R1
        LD      A,(HL)
        INC     HL
        OUT     (COL1L),A       ; L1
        LD      A,(HL)          ; the next interrupt's scanline
        INC     HL
        LD      (BANDP),HL
        OUT     (INLIN),A
        CP      TFRSCAN
        JR      NZ,ISRY
        LD      HL,FRMISR       ; that was the last band: the frame's next
        JR      ISRX

; PLAYUP: the play screen, blank: every line cleared, the words' registers
; as they are with nothing said (look.inc), no picture (FL_SHOW off) and
; no gauge. Clobbers A, BC, DE, HL.
PLAYUP: DI
        LD      A,(FLAGS)       ; (from a screen of words: the commentary comes
        AND     FL_PLAY         ;  along, into GBSAVE)
        JR      NZ,PLU1
        LD      HL,TALKT
        LD      DE,GBSAVE
        LD      BC,TEXT_W+1
        LDIR
        LD      HL,WFLG
        SET     2,(HL)          ; WF_TALK
PLU1:   LD      A,(FLAGS)
        AND     0FFH-FL_SHOW-FL_GAUGE-FL_LIST
        LD      (FLAGS),A
        EI
        LD      HL,SCR
        LD      DE,SCR+1
        LD      BC,PLINES*BYTEPL-1
        LD      (HL),0
        LDIR
        LD      HL,WORDROM
        LD      DE,WORDBLK
        LD      BC,9
        LDIR
; PLAYSCR: the play screen's raster from the next frame: PLINES lines; the
; words' registers are set (WORDBLK), and the
; picture's bands if it shows (TOPBLK, BANDT). Clobbers A, HL.
PLAYSCR: DI
        LD      A,(FLAGS)
        OR      FL_PLAY
        LD      (FLAGS),A
        LD      A,FRMSCAN
        CALL    RASTER
        LD      A,PVERBL
        OUT     (VERBL),A
        RET

; RASTER: the chain begins again with the frame's interrupt, on scanline A
; (interrupts off on entry, on at the end): whatever interrupt was to come
; belonged to the screen that is going, and its tables may be gone.
RASTER: OUT     (INLIN),A
        LD      HL,FRMISR
        LD      (VECTOR),HL
        EI
        RET

; TEXTSCR: a screen of words: band table HL (resident), TLINES lines, all
; cleared. Clobbers A, BC, DE, HL.
TEXTSCR: DI
        LD      (BANDTB),HL
        LD      A,(FLAGS)       ; (from the play screen: the commentary is kept
        AND     FL_PLAY         ;  where its words will not be cleared)
        JR      Z,TXS2
        LD      DE,TALKT
        LD      A,(WFLG)
        AND     WF_TALK
        JR      Z,TXS1          ; (lost under the gauge: none)
        LD      HL,GBSAVE
        LD      BC,TEXT_W+1
        LDIR
        JR      TXS2
TXS1:   LD      (DE),A
TXS2:   LD      A,(FLAGS)
        AND     0FFH-FL_PLAY-FL_GAUGE-FL_LIST
        LD      (FLAGS),A
        LD      A,TFRSCAN
        CALL    RASTER
        LD      A,TVERBL
        OUT     (VERBL),A
        LD      HL,SCR
        LD      DE,SCR+1
        LD      BC,TLINES*BYTEPL-1
        LD      (HL),0
        LDIR
        RET

; CHGSEAT: sit down, or stand up and watch. The next STATE says if there
; was a seat (MYSEAT). Clobbers all.
CHGSEAT: LD     HL,WFLG
        LD      A,(MYSEAT)
        CP      NONE
        JR      Z,CHS1
        SET     0,(HL)          ; WF_WATCH
        LD      BC,ACT_LEAVE*256
        JR      CHS2
CHS1:   RES     0,(HL)
        LD      BC,ACT_SIT*256
CHS2:   CALL    ACTQ
        SND     UI_TICK
        RET

; ---- paging ----------------------------------------------------------------------
; SELPG: map page A at 2000H (one read; the next read sees it). Preserves
; BC, DE, HL. Resident code only.
SELPG:  LD      (CURPG),A
        PUSH    HL
        ADD     A,80H
        LD      L,A
        LD      H,FNRSELP
        LD      A,(HL)
        POP     HL
        RET

; FARCALL: call into a page; the page and address follow the CALL:
;       CALL    FARCALL
;       DB      page
;       DW      routine
; A, BC, DE, HL go in and come back as the routine left them (and F). The
; caller's page is mapped again on return. IX and IY are the routine's to
; keep. (M.U.L.E.'s.)
FARCALL: LD     (FCACC),A
        LD      (FCHL),HL
        POP     HL
        LD      A,(HL)          ; page
        INC     HL
        PUSH    DE
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      (FCTGT),DE
        POP     DE
        PUSH    HL              ; the real return
        LD      H,A
        LD      A,(CURPG)
        PUSH    AF              ; the caller's page
        LD      A,H
        CALL    SELPG
        LD      HL,(FCHL)
        LD      A,(FCACC)
        CALL    FCJMP
FCBACK: LD      (FCHL),HL
        POP     HL              ; H = the caller's page
        PUSH    AF
        LD      A,H
        CALL    SELPG
        POP     AF
        LD      HL,(FCHL)
        RET
FCJMP:  PUSH    HL
        LD      HL,(FCTGT)
        EX      (SP),HL
        RET

; PGCALL: entry HL of page A (E_*), the caller's page back after. BC, DE
; go in; A, F, BC, DE, HL come back as the entry left them.
PGCALL: LD      (FCTGT),HL
        LD      H,A
        LD      A,(CURPG)
        PUSH    AF
        LD      A,H
        CALL    SELPG
        CALL    FCJMP
        JR      FCBACK

; WAITV: wait for the frame's interrupt: the screen's last line has just
; been drawn, and the picture's first row is some 15,000 T away. Clobbers
; A, B.
WAITV:  LD      A,(FRAMES)
        LD      B,A
WTV1:   IDLE
        LD      A,(FRAMES)
        CP      B
        JR      Z,WTV1
        RET

; ---- the frame ----------------------------------------------------------------------
; FRAME: the next frame: wait for the frame's interrupt to count one (HALT:
; every band's interrupt wakes it), DTICK, the controls; MR turns the sound
; off and on. Clobbers A, BC, DE, HL.
FRAME:  LD      HL,(LASTF)
FRM1:   LD      DE,(FRAMES)
        LD      A,E
        CP      L
        JR      NZ,FRM2
        IDLE
        JR      FRM1
FRM2:   LD      (LASTF),DE
        EX      DE,HL           ; frames since the last
        OR      A
        SBC     HL,DE
        LD      A,H
        OR      A
        JR      NZ,FRM3
        LD      A,L
        CP      9
        JR      C,FRM4
FRM3:   LD      A,8
FRM4:   LD      (DTICK),A
        LD      A,(INDIR)
        LD      (PRVDIR),A
        CALL    INPOLL
        LD      A,(EVKEY)
        CP      K_MUTE
        RET     NZ
        LD      A,K_NONE        ; (never the game's)
        LD      (EVKEY),A
        LD      A,(FLAGS)
        XOR     FL_MUTE
        LD      (FLAGS),A
        RET

; ---- input --------------------------------------------------------------------------
; INPOLL: this frame's controls. INDIR: directions held (the handle's own
; bits, diagonals too). INBTN: the trigger held, EVBTN: it went down.
; EVKEY: a key that went down (K_*, digits). KNOB: the handle's knob, 0 to
; 255. Clobbers A, BC, DE, HL.
INPOLL: IN      A,(POT0)
        LD      (KNOB),A
        IN      A,(SW0)
        LD      C,A
        AND     0FH
        LD      (INDIR),A
        LD      A,C
        AND     10H
        LD      HL,INBTN
        JR      Z,INP1
        LD      A,(HL)          ; down: an event if it was up
        XOR     1
        LD      (EVBTN),A
        LD      (HL),1
        JR      INP2
INP1:   LD      (EVBTN),A
        LD      (HL),A
INP2:   CALL    KEYRAW          ; A = the key held, K_NONE none
        LD      HL,KRAW
        LD      C,(HL)
        LD      (HL),A
        CP      C
        JR      NZ,INP3
        LD      A,K_NONE        ; held: no event
INP3:   LD      (EVKEY),A
        RET

; KEYRAW: A = the key held on the keypad now (KPTAB), K_NONE if none: the
; first found. Clobbers A, BC, DE, HL.
KEYRAW: LD      HL,KPTAB
        LD      C,KEY0
KRW1:   IN      A,(C)
        LD      D,A
        LD      E,6
KRW2:   SRL     D
        JR      NC,KRW3
        LD      A,(HL)
        CP      K_NONE
        RET     NZ
KRW3:   INC     HL
        DEC     E
        JR      NZ,KRW2
        INC     C
        LD      A,C
        CP      KEY3+1
        JR      NZ,KRW1
        LD      A,K_NONE
        RET
; per column 14H..17H, bit 0 first (MAME's astrohome.cpp)
KPTAB:  DB      K_PCT,K_DIV,K_MUL,K_MINUS,K_PLUS,K_ENT          ; % / x - + =
        DB      K_DN,K_CH,9,6,3,K_DOT                           ; v CH 9 6 3 .
        DB      K_UP,K_MS,8,5,2,0                               ; ^ MS 8 5 2 0
        DB      K_CLR,K_MUTE,7,4,1,K_BACK                       ; C MR 7 4 1 CE

; ---- odds and ends --------------------------------------------------------------------
; ACTQ: an action for the server: B its kind (ACT_*), C how many bytes of
; AARG are its arguments (0-6). A = its seq (the commit that answers it
; says so: ACKED), or 0: the queue is full and it is dropped. Clobbers BC,
; DE, HL.
ACTQ:   LD      A,(AQN)
        CP      ACT_Q
        JR      C,ACQ1
        XOR     A
        RET
ACQ1:   LD      E,A             ; its place: AQ + 9 * AQN
        ADD     A,A
        ADD     A,A
        ADD     A,A
        ADD     A,E
        LD      E,A
        LD      D,0
        LD      HL,AQ
        ADD     HL,DE
        LD      A,C
        ADD     A,2
        LD      (HL),A          ; its payload's length
        INC     HL
        LD      A,(ASEQ)
        INC     A
        JR      NZ,ACQ2
        INC     A
ACQ2:   LD      (ASEQ),A
        LD      (HL),A
        INC     HL
        LD      (HL),B
        INC     HL
        EX      DE,HL
        LD      A,C
        OR      A
        JR      Z,ACQ3
        LD      HL,AARG
        LD      B,0
        LDIR
ACQ3:   LD      HL,AQN
        INC     (HL)
        LD      HL,TXF
        SET     3,(HL)          ; TX_ACT
        LD      A,(ASEQ)
        RET

; RAND: A = a random byte: a 16-bit Galois LFSR, seeded from the clock
; (M.U.L.E.'s). Preserves everything else.
RAND:   PUSH    HL
        LD      HL,(RNDS)
        LD      A,H
        OR      L
        JR      NZ,RND1
        LD      HL,(FRAMES)
        SET     0,L
RND1:   LD      A,8
RND2:   SRL     H
        RR      L
        JR      NC,RND3
        PUSH    AF
        LD      A,H
        XOR     0B4H
        LD      H,A
        POP     AF
RND3:   DEC     A
        JR      NZ,RND2
        LD      (RNDS),HL
        LD      A,L
        POP     HL
        RET
