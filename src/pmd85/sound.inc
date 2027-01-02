; sound.inc -- the cues and the title's tune (gen/pmd85/snd.inc, by
; tools/pmd85/mksnd.py), on what the machine has:
;
;   the beeper   PC2 of the system 8255, toggled by the CPU (beep.asm), which
;                does nothing else meanwhile: so a cue is a burst a frame, 8 ms
;                at the most, and the game goes on between them (SNDTICK, from
;                FRAME). A choice's blip, and the gauge's, hold nothing up:
;                they are the 1 kHz that PC0 lets through to the loudspeaker
;   the MIF 85   an SAA1099 on the application connector
;                (pmd85.borik.net/wiki/MIF_85): written and left to sound
;
; What has to end in time whatever the game is at (a picture being drawn) goes
; by the clock itself: pmd_tick calls SNDFRM for every frame it counts.
;
; The SAA1099's channels: 0 the cues (noise generator 0), 2 the tune's melody,
; 4 its bass and kick, 3 its hat (noise generator 1). Each octave register has
; one of them, so there is nothing to remember of what was written.

PPICW   EQU     0F7H            ; the system 8255's control word: bit set/reset
SAAREG  EQU     0EFH            ; the SAA1099: the register to write,
SAADAT  EQU     0EEH            ;  its value
MIFIE   EQU     0ECH            ; bit 0: the MIF 85's timer's interrupt on
TIM0    EQU     5CH             ; its 8253: counter 0, the control word
TIMCW   EQU     5FH

SD_BEEP EQU     0               ; SNDDEV
SD_MIF  EQU     1
SD_OFF  EQU     2

        INCLUDE "snd.inc"

; SNDQUE: cue A (the server's SND_*, UI_*) started, whatever one was going cut.
; Clobbers A.
SNDQUE: PUSH    HL
        PUSH    DE
        PUSH    BC
        CALL    SNQ1
        POP     BC
        POP     DE
        POP     HL
        RET
SNQ1:   DEC     A
        CP      UI_TURN
        RET     NC
        LD      C,A
        LD      A,(SNDDEV)
        CP      SD_OFF
        RET     Z
        OR      A
        JP      NZ,SNQ4
        LD      (BCUE),A        ; the beeper: the free tone?
        LD      (BCUE+1),A
        LD      B,2             ; (it starts part way into a frame: one more)
        LD      A,C
        CP      UI_TICK-1
        JP      Z,SNQ2
        LD      B,4
        CP      UI_SELECT-1
        JP      NZ,SNQ3
SNQ2:   LD      A,B
        LD      (GATEJ),A
        LD      A,1             ; PC0 = 1
        OUT     (PPICW),A
        RET
SNQ3:   LD      HL,CUEB
        CALL    SNQAT
        RET     Z
        LD      (BCUE),HL
        LD      A,(HL)
        LD      (BLEFT),A
        LD      A,1
        LD      (BNEW),A
        RET
SNQ4:   LD      HL,CUEM         ; the MIF 85
        CALL    SNQAT
        RET     Z
        CALL    MCSTEP
        LD      HL,MLEFT
        INC     (HL)
        RET
; SNQAT: HL = the word C of the table at HL. Z: 0. Clobbers A, DE.
SNQAT:  LD      E,C
        LD      D,0
        ADD     HL,DE
        ADD     HL,DE
        CALL    WORDAT
        LD      A,H
        OR      L
        RET

; SNDTICK: the beeper's burst for this frame: the cue's, or else the tune's.
; Clobbers everything.
SNDTICK: LD     A,(SNDDEV)
        OR      A
        RET     NZ
        LD      HL,(BCUE)
        LD      A,H
        OR      L
        JP      Z,TUBURST
        LD      A,(BNEW)        ; its first burst, whenever that is
        OR      A
        LD      A,0
        LD      (BNEW),A
        JP      NZ,SNT3
        LD      A,(DT)          ; on by the frames gone (4 at the most: after a
        CP      5               ;  picture was drawn it goes on where it was)
        JP      C,SNT1
        LD      A,4
SNT1:   LD      B,A
        LD      A,(BLEFT)
SNT2:   SUB     B
        JP      Z,SNT2A
        JP      NC,SNT2C
SNT2A:  LD      B,A             ; B: 0, or how far past the step's end, as a minus
        LD      DE,4
        ADD     HL,DE
        LD      (BCUE),HL
        LD      A,(HL)
        OR      A
        JP      Z,SNT9
        ADD     A,B
        JP      Z,SNT2A         ; (that one is over too)
        JP      M,SNT2A
SNT2C:  LD      (BLEFT),A
SNT3:   INC     HL
        LD      E,(HL)          ; DE: the half period, or 8000H + the rate
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      C,(HL)          ; BC: how many
        LD      B,0
; BURST: DE, BC as above. Clobbers everything.
BURST:  CALL    pmd_tick        ; (beep.asm reckons its turn from here)
        LD      A,D
        OR      A
        JP      M,BUR1
        PUSH    DE              ; pmd_tone(half, count), callee
        PUSH    BC
        CALL    _pmd_tone
        RET
BUR1:   LD      D,0             ; pmd_noise(rate, mask, count), callee
        PUSH    DE
        LD      E,1
        PUSH    DE
        PUSH    BC
        CALL    _pmd_noise
        RET
SNT9:   LD      H,A
        LD      L,A
        LD      (BCUE),HL
        RET

; TUBURST: the tune on the beeper, one note at a time: the bass's for two
; frames, then the melody's (the bass's again while that rests).
TUBURST: LD     A,(TUON)
        OR      A
        RET     Z
        LD      A,(BSNOTE)
        LD      C,A
        OR      A
        JP      Z,TUB1
        LD      A,(BSAGE)
        CP      2
        JP      C,TUB2
TUB1:   LD      A,(MLNOTE)
        OR      A
        JP      Z,TUB2
        LD      C,A
TUB2:   LD      A,C
        OR      A
        RET     Z
        CALL    TUAT
        INC     HL
        INC     HL
        LD      E,(HL)
        INC     HL
        LD      D,(HL)
        INC     HL
        LD      C,(HL)
        LD      B,0
        JP      BURST
; TUAT: HL = note A's (1 and up) octave, offset and so on. Clobbers A, DE.
TUAT:   DEC     A
        LD      L,A
        LD      H,0
        LD      E,L
        LD      D,H
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE
        LD      DE,TUNOTE
        ADD     HL,DE
        RET

; ---- by the clock ------------------------------------------------------------------
; SNDFRM: a frame has gone (from pmd_tick, which keeps BC and HL for it): every
; second one the keys are read, whatever the game is at (core.inc); the
; free tone ends, the MIF 85's cue and the tune go on. Clobbers everything.
SNDFRM: LD      A,(_pmd_frames)
        AND     1
        CALL    Z,KEYPOLL
        LD      HL,GATEJ
        LD      A,(HL)
        OR      A
        JP      Z,SNF1
        DEC     (HL)
        JP      NZ,SNF1
        XOR     A               ; PC0 = 0
        OUT     (PPICW),A
SNF1:   LD      HL,MLEFT
        LD      A,(HL)
        OR      A
        JP      Z,SNF2
        DEC     (HL)
        JP      NZ,SNF2
        LD      HL,(MCUE)
        CALL    MCSTEP
SNF2:   LD      A,(TUON)
        OR      A
        RET     Z

; the tune a frame on: a row every TUROW 300ths of a second
        LD      HL,MLAGE
        INC     (HL)
        LD      HL,BSAGE
        INC     (HL)
        LD      A,(TUT)
        SUB     6
        JP      Z,TUF1
        JP      NC,TUF6
TUF1:   ADD     A,TUROW
        LD      (TUT),A
        LD      HL,MLROWS       ; the melody
        DEC     (HL)
        JP      NZ,TUF4
TUF2:   LD      HL,(MLPTR)
        LD      A,(HL)
        INC     HL
        LD      (MLPTR),HL
        OR      A
        JP      NZ,TUF3
        CALL    TUTOP           ; (its end: round again)
        JP      TUF2
TUF3:   LD      C,A
        RLCA
        RLCA
        RLCA
        AND     7
        LD      (MLROWS),A
        LD      A,C
        AND     31
        CP      31              ; (held on)
        JP      Z,TUF4
        LD      (MLNOTE),A
        XOR     A
        LD      (MLAGE),A
TUF4:   LD      HL,BSROW        ; the bass, every second row
        LD      A,(HL)
        XOR     1
        LD      (HL),A
        JP      Z,TUF7
        LD      HL,(BSPTR)
        LD      A,(HL)
        INC     HL
        LD      (BSPTR),HL
        LD      C,A
        AND     31
        LD      (BSNOTE),A
        LD      A,C
        AND     0C0H
        LD      (BSDRUM),A
        XOR     A
        LD      (BSAGE),A
        JP      TUF7
TUF6:   LD      (TUT),A
TUF7:   LD      A,(SNDDEV)
        CP      SD_MIF
        RET     NZ
; the MIF 85's three voices of it
        LD      A,(MLNOTE)      ; the melody, dying away to half
        LD      B,A
        LD      A,(MLAGE)
        RRCA
        RRCA
        AND     3FH
        LD      C,A
        LD      A,12
        SUB     C
        JP      C,TUV1
        CP      6
        JP      NC,TUV2
TUV1:   LD      A,6
TUV2:   LD      C,A
        LD      E,2
        LD      A,B
        CALL    VOICE
        LD      A,(BSDRUM)      ; the hat, a frame
        AND     40H
        LD      B,A
        LD      A,(BSAGE)
        OR      A
        LD      C,0
        JP      NZ,TUV3
        LD      A,B
        OR      A
        JP      Z,TUV3
        LD      C,55H
TUV3:   LD      A,3
        CALL    SAAOUT
        LD      A,(BSDRUM)      ; the kick, two frames, then the bass
        AND     80H
        JP      Z,TUV5
        LD      A,(BSAGE)
        LD      HL,KICK1
        OR      A
        JP      Z,TUV4
        LD      HL,KICK2
        DEC     A
        JP      NZ,TUV5
TUV4:   LD      C,13
        LD      E,4
        JP      VOICE1
TUV5:   LD      C,9
        LD      E,4
        LD      A,(BSNOTE)
; VOICE: channel E (an even one) at note A (0: quiet), as loud as C (1-15).
; VOICE1: at H's octave and offset L. Clobbers everything.
VOICE:  OR      A
        JP      NZ,VOI1
        LD      C,A
        LD      A,E
        JP      SAAOUT
VOI1:   PUSH    DE
        CALL    TUAT
        POP     DE
        LD      A,(HL)
        INC     HL
        LD      L,(HL)
        LD      H,A
VOICE1: LD      B,C
        LD      C,L             ; its offset first, then its octave
        LD      A,E
        ADD     A,8
        CALL    SAAOUT
        LD      C,H
        LD      A,E
        RRCA
        ADD     A,16
        CALL    SAAOUT
        LD      A,B             ; both sides as loud
        RLCA
        RLCA
        RLCA
        RLCA
        OR      B
        LD      C,A
        LD      A,E
; SAAOUT: the SAA1099's register A = C. Clobbers A.
SAAOUT: OUT     (SAAREG),A
        LD      A,C
        OUT     (SAADAT),A
        RET

; MCSTEP: the MIF 85's cue at its step HL: set sounding (or the cue's end).
; Clobbers everything.
MCSTEP: LD      A,(HL)
        LD      (MLEFT),A
        OR      A
        LD      C,A
        JP      Z,SAAOUT        ; the end: channel 0 quiet
        INC     HL
        LD      B,(HL)          ; B: what it is, and how loud
        INC     HL
        LD      D,(HL)          ; D: the noise's rate, the octave
        INC     HL
        LD      C,(HL)
        INC     HL
        LD      (MCUE),HL
        LD      A,8
        CALL    SAAOUT
        LD      A,D
        AND     7
        LD      C,A
        LD      A,16
        CALL    SAAOUT
        LD      A,D
        RRCA
        RRCA
        RRCA
        RRCA
        AND     3
        LD      C,A
        LD      A,22
        CALL    SAAOUT
        LD      A,B             ; channel 0's tone; the tune's two always
        RLCA
        RLCA
        LD      D,A             ; D: bit 0 the tone's, bit 1 the noise's
        AND     1
        OR      14H
        LD      C,A
        LD      A,20
        CALL    SAAOUT
        LD      A,D
        RRCA
        AND     1
        OR      8
        LD      C,A
        LD      A,21
        CALL    SAAOUT
        LD      A,B
        AND     15
        LD      B,A
        RLCA
        RLCA
        RLCA
        RLCA
        OR      B
        LD      C,A
        XOR     A
        JP      SAAOUT

; ---- on and off ----------------------------------------------------------------------
; TUNEON: the title's tune from its top, if it is not playing. TUNEOFF.
; Clobber A, HL (C).
TUNEON: LD      A,(TUON)
        OR      A
        RET     NZ
        CALL    TUTOP
        LD      (MLNOTE),A
        LD      (BSNOTE),A
        LD      (BSDRUM),A
        INC     A
        LD      (MLROWS),A
        LD      (TUT),A
        LD      (TUON),A
        RET
TUTOP:  LD      HL,TUMEL
        LD      (MLPTR),HL
        LD      HL,TUBAS
        LD      (BSPTR),HL
        XOR     A
        LD      (BSROW),A
        RET
TUNEOFF: XOR    A
        LD      (TUON),A
        LD      A,(SNDDEV)
        CP      SD_MIF
        RET     NZ
TUQUIET: LD     C,0
        LD      A,2
        CALL    SAAOUT
        LD      A,3
        CALL    SAAOUT
        LD      A,4
        JP      SAAOUT

; SNDDO: the sound on A (SD_*) from now on; the MIF 85 only if there is one,
; else the beeper. Clobbers A, C, HL.
SNDDO:  LD      C,A
        XOR     A
        LD      (GATEJ),A
        LD      (MLEFT),A
        OUT     (PPICW),A
        LD      H,A
        LD      L,A
        LD      (BCUE),HL
        LD      A,(MIFOK)
        OR      A
        LD      A,C
        JP      NZ,SDO1
        CP      SD_MIF
        JP      NZ,SDO2
        XOR     A
        JP      SDO2
SDO1:   LD      (SNDDEV),A
        LD      C,0
        XOR     A
        CALL    SAAOUT
        JP      TUQUIET
SDO2:   LD      (SNDDEV),A
        RET

; NEXTSND: the next of what there is.
NEXTSND: LD     A,(SNDDEV)
        INC     A
        CP      SD_MIF
        JP      NZ,NXS1
        LD      A,(MIFOK)       ; (none: past it)
        OR      A
        LD      A,SD_MIF
        JP      NZ,SNDDO
        INC     A
NXS1:   CP      SD_OFF+1
        JP      C,SNDDO
        XOR     A
        JP      SNDDO

; SNDINIT: nothing sounds; is there a MIF 85? It can't be read back: as its
; wiki's MifDetect, by its interrupt (its 8253's counter 0 at 50 Hz, RST 7),
; waited for for four frames. The game has interrupts off but for that. The
; sound is the MIF 85's if it is there, until the appkey says. Clobbers
; everything.
SNDINIT: XOR    A
        LD      (MIFOK),A
        LD      (TUON),A
        LD      (BNEW),A
        LD      (MLEFT),A
        LD      (GATEJ),A
        OUT     (MIFIE),A
        LD      A,24H           ; counter 0: mode 2, its MSB only
        OUT     (TIMCW),A
        LD      A,0A0H          ; 2.048 MHz / A000H: 50 Hz
        OUT     (TIM0),A
        LD      A,0C3H          ; JP MIFINT at the RST 7
        LD      (0038H),A
        LD      HL,MIFINT
        LD      (0039H),HL
        LD      A,1
        OUT     (MIFIE),A
        LD      A,(_pmd_frames)
        ADD     A,4
        LD      B,A
        EI
SNI1:   CALL    pmd_tick
        LD      A,(MIFOK)
        OR      A
        JP      NZ,SNI2
        LD      A,(_pmd_frames)
        CP      B
        JP      NZ,SNI1
SNI2:   DI
        XOR     A
        OUT     (MIFIE),A
        LD      A,(MIFOK)
        OR      A
        JP      Z,SNDDO
        LD      HL,SAAI
SNI3:   LD      A,(HL)
        CP      0FFH
        LD      A,SD_MIF
        JP      Z,SNDDO
        LD      A,(HL)
        INC     HL
        LD      C,(HL)
        INC     HL
        CALL    SAAOUT
        JP      SNI3
MIFINT: PUSH    AF              ; (and interrupts stay off: once is enough)
        LD      A,1
        LD      (MIFOK),A
        POP     AF
        RET
SAAI:   DB      28,2            ; reset, the sound off
        DB      0,0,1,0,2,0,3,0,4,0,5,0 ; every channel quiet
        DB      16,0,17,0,18,0  ; the octaves
        DB      20,14H,21,8,22,0 ; the tune's tones and its noise on
        DB      24,0,25,0       ; no envelopes
        DB      28,1            ; the sound on
        DB      0FFH

        SECTION bss_user
SNDDEV: DEFS    1               ; what sounds (SD_*)
MIFOK:  DEFS    1               ; there is a MIF 85
GATEJ:  DEFS    1               ; the free tone: frames left (0: off)
BCUE:   DEFS    2               ; the beeper's cue: its step (0: none),
BLEFT:  DEFS    1               ;  the step's frames left,
BNEW:   DEFS    1               ;  not begun yet
MCUE:   DEFS    2               ; the MIF 85's: its next step,
MLEFT:  DEFS    1               ;  this one's frames left (0: none)
TUON:   DEFS    1               ; the tune plays
TUT:    DEFS    1               ; 300ths of a second to its next row
MLPTR:  DEFS    2               ; the melody: what comes next, the rows left of
MLROWS: DEFS    1               ;  this, its note (0: none), frames since it began
MLNOTE: DEFS    1
MLAGE:  DEFS    1
BSPTR:  DEFS    2               ; the bass
BSROW:  DEFS    1
BSNOTE: DEFS    1
BSAGE:  DEFS    1
BSDRUM: DEFS    1
        SECTION code_user
