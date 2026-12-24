;; ===========================================================================
;; sfx.asm -- the sounds on the PSG (sound.bas's snd_cue), made for it
;; (src/atari/sound.c says what each is: a crack, a tap, a thud, a puff, a
;; splash, a knock and leaves, a rattle and a chime). Two channels: voice
;; B, the sound; voice C, its low end (a drive's thump), only while no tune
;; has C. The engine is FujiBarrage's (src/intv/sfx.asm).
;;
;; A step: a word of what (bits 0-11 a tone's period, 111861 / Hz; bit 12
;; noise instead, of period bits 0-4, the tone off; bit 13 on the envelope:
;; its period EP in a third word, the decay restarted: its 16 steps take
;; EP x 0.143 ms), a word of how long (bits 0-3 the volume, a step 3 dB;
;; 4-11 jiffies; 0 ends it).
;;
;; The PSG: A $1F0/$1F4/$1FB, B $1F1/$1F5/$1FC, C $1F2/$1F6/$1FD (period
;; low, high, volume); the envelope's period $1F3/$1F7, its shape $1FA; the
;; mixer $1F8, the noise's period $1F9.
;; ===========================================================================

SX_N    EQU     $1000                   ; (a step's flags)
SX_E    EQU     $2000

;; SFX_PLAY(b, c): effect b on voice B, c on voice C (0: none; C only if
;; no tune has it)
SFX_PLAY: PROC
        DIS
        TSTR    R0
        BEQ     @@c
        MVO     R0, const_SX_P0
        CLRR    R2
        MVO     R2, const_SX_N0
@@c:    TSTR    R1
        BEQ     @@x
        MVI     var_MUS_ON, R2
        ANDI    #2, R2
        BNEQ    @@x
        MVO     R1, const_SX_P1
        CLRR    R2
        MVO     R2, const_SX_N1
@@x:    EIS
        JR      R5
        ENDP

;; SFX_STOP: both quiet
SFX_STOP: PROC
        PSHR    R5
        DIS
        CLRR    R0
        MVO     R0, const_SX_P0
        MVO     R0, $1FC
        MVO     R0, const_SX_NZ
        MVI     var_MUS_ON, R1
        ANDI    #2, R1
        BNEQ    @@m
        MVO     R0, const_SX_P1
        MVO     R0, $1FD
@@m:    CALL    MIXW
        EIS
        PULR    PC
        ENDP

;; MIXW: the mixer and the noise's period: tones on; the tune's drum on A
;; (its tone off), an effect's noise on B or C (theirs off); the noise's
;; period the effects' if they have it, else the drum's
MIXW:   PROC
        MVII    #$38, R0
        MVI     var_MUS_NP, R1
        MVI     var_MUS_NA, R2
        TSTR    R2
        BEQ     @@b
        XORI    #$09, R0                ; A: noise on, tone off
@@b:    MVI     const_SX_NZ, R2
        MOVR    R2, R3
        ANDI    #1, R3
        BEQ     @@c
        XORI    #$12, R0                ; B
        MVI     const_SX_NP, R1
@@c:    ANDI    #2, R2
        BEQ     @@w
        XORI    #$24, R0                ; C
        MVI     const_SX_NP, R1
@@w:    TSTR    R1
        BNEQ    @@n
        INCR    R1
@@n:    MVO     R1, $1F9
        MVO     R0, $1F8
        JR      R5
        ENDP

;; SFX_ISR: a jiffy of both (the frame handler's). SX_P0/1: each one's
;; next step (0: quiet); SX_N0/1: the jiffies left of its step.
SFX_ISR: PROC
        PSHR    R5
        CLRR    R3                      ; channel 0 (B), then 1 (C)
@@ch:   MOVR    R3, R4
        ADDI    #const_SX_P0, R4
        MVI@    R4, R1
        TSTR    R1
        BEQ     @@nx
        MOVR    R3, R4
        ADDI    #const_SX_N0, R4
        MVI@    R4, R0
        TSTR    R0
        BEQ     @@step                  ; (just started)
        DECR    R4
        DECR    R0
        MVO@    R0, R4
        BNEQ    @@nx
@@step: MOVR    R1, R4
        MVI@    R4, R0                  ; what
        MVI@    R4, R2                  ; how long, how loud
        TSTR    R2
        BNEQ    @@go
        CLRR    R1                      ; the end: quiet, no noise
        MOVR    R3, R4
        ADDI    #const_SX_P0, R4
        MVO@    R1, R4
        MOVR    R3, R4
        ADDI    #$1FC, R4
        MVO@    R1, R4
        MVI     const_SX_NZ, R1
        MOVR    R3, R2
        INCR    R2
        COMR    R2
        ANDR    R2, R1
        MVO     R1, const_SX_NZ
        B       @@mix
@@go:   PSHR    R0
        MOVR    R2, R1                  ; jiffies
        SLR     R1, 2
        SLR     R1, 2
        ANDI    #255, R1
        MOVR    R3, R5
        ADDI    #const_SX_N0, R5
        MVO@    R1, R5
        ANDI    #15, R2                 ; the volume
        ANDI    #SX_E, R0
        BEQ     @@ne
        MVI@    R4, R0                  ; the envelope: its period, the decay again
        MVO     R0, $1F3
        SWAP    R0
        MVO     R0, $1F7
        CLRR    R0
        MVO     R0, $1FA
        MVII    #$30, R2
@@ne:   MOVR    R3, R5                  ; the next step
        ADDI    #const_SX_P0, R5
        MVO@    R4, R5
        MVI     var_SND_OFF, R0         ; muted
        ANDI    #1, R0
        BEQ     @@v
        CLRR    R2
@@v:    PULR    R0
        MOVR    R3, R4                  ; the volume
        ADDI    #$1FC, R4
        MVO@    R2, R4
        MVI     const_SX_NZ, R1         ; noise, or a tone
        MOVR    R3, R2
        INCR    R2                      ; (its bit)
        MOVR    R0, R4
        ANDI    #SX_N, R4
        BEQ     @@tone
        COMR    R2
        ANDR    R2, R1
        COMR    R2
        XORR    R2, R1
        MVO     R1, const_SX_NZ
        ANDI    #31, R0
        MVO     R0, const_SX_NP
        B       @@mix
@@tone: COMR    R2
        ANDR    R2, R1
        MVO     R1, const_SX_NZ
        ANDI    #$0FFF, R0
        MOVR    R3, R4
        ADDI    #$1F1, R4
        MVO@    R0, R4
        ADDI    #3, R4
        SWAP    R0
        MVO@    R0, R4
@@mix:  PSHR    R3
        CALL    MIXW
        PULR    R3
@@nx:   INCR    R3
        CMPI    #2, R3
        BNEQ    @@ch
        PULR    PC
        ENDP

;; ---- the sounds (a step "what,how" as above; an envelope step's third
;; word its period: the decay takes EP x 0.143 ms)
sx_hit:   DECLE SX_N+4,$1F, SX_E+SX_N+7,$80,900, 0,0                    ; a crack
sx_thump: DECLE 700,$1E, 1100,$1D, 1600,$2B, 0,0                        ; ...and its low end
sx_putt:  DECLE 143,$1C, 285,$2A, 0,0                                   ; a tap
sx_bounce: DECLE 1400,$2D, 1900,$2B, 2600,$29, 0,0                      ; a thud
sx_sand:  DECLE SX_N+12,$2B, SX_N+16,$3A, SX_N+20,$48, SX_N+24,$56, 0,0 ; a puff
sx_splash: DECLE SX_N+3,$2E, SX_N+5,$3E, SX_N+8,$4D, SX_N+12,$5C, SX_N+18,$6B, SX_N+24,$8A, SX_N+31,$A8, 0,0
sx_tree:  DECLE 350,$2D, SX_N+6,$3A, 490,$2B, SX_N+8,$49, SX_N+11,$67, 0,0     ; a knock, leaves
sx_cup:   DECLE 214,$2C, 319,$2B, 214,$2C, 424,$3B, 284,$3A, 144,$4D, 109,$6E, 109,$6C, 109,$6A, 0,0 ; a rattle, a chime
sx_tick:  DECLE 214,$1B, 0,0
sx_select: DECLE 168,$3C, 0,0
sx_enter: DECLE 168,$6D, 126,$6D, 105,$CD, 0,0
sx_error: DECLE 1500,$AC, 0,0
sx_turn:  DECLE 214,$5C, 168,$5D, 144,$5D, 109,$8F, 109,$5D, 109,$4B, 0,0

;; each of the script's sounds' (B, C): SND_* from 0 (none), then the screens'
sx_cues: DECLE  0, 0
        DECLE   sx_hit, sx_thump          ; SND_HIT
        DECLE   sx_putt, 0                ; SND_PUTT
        DECLE   sx_bounce, 0              ; SND_BOUNCE
        DECLE   sx_sand, 0                ; SND_SAND
        DECLE   sx_splash, 0              ; SND_SPLASH
        DECLE   sx_tree, 0                ; SND_TREE
        DECLE   sx_cup, 0                 ; SND_CUP
        DECLE   0, 0                      ; SND_ROLL
sx_ui:  DECLE   sx_tick, sx_select, sx_enter, sx_error, sx_turn

;; SFX_CUE(id): what a cue sounds like (SND_* or UI_*)
SFX_CUE: PROC
        CMPI    #64, R0
        BNC     @@snd
        SUBI    #64, R0                 ; the screens': voice B
        CMPI    #5, R0
        BC      @@out
        ADDI    #sx_ui, R0
        MOVR    R0, R4
        MVI@    R4, R0
        CLRR    R1
        B       SFX_PLAY
@@snd:  CMPI    #9, R0
        BC      @@out
        SLL     R0, 1
        ADDI    #sx_cues, R0
        MOVR    R0, R4
        MVI@    R4, R0
        MVI@    R4, R1
        B       SFX_PLAY
@@out:  JR      R5
        ENDP
