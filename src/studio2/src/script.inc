; script.inc -- a shot's SCRIPT (docs/PROTOCOL.md) played, a frame a jiffy:
; src/play.c's script_frame.

; ply_start: the segment in SCRIPT begins.
        RFIT    51
ply_start:
        SETV    PLAYING, 1
        SETV    PPC, HI(SCRIPT)
        SETV    PPC+1, LO(SCRIPT)
        SETV    NFLY, 0
        SETV    NSTILL, 0
        SETV    SWT, 0
        SETV    MODE, P_IDLE
        FCALL   gauge_off
        FCALL   aim_hide
        FJMP    msg_row

; ply_pass: the pass's frames (four at most: a stall is not caught up).
        RFIT    39
ply_pass:
        GETV    DT
        SMI     5
        BDF     plp1
        ADI     5
        BR      plp2
plp1:   LDI     4
plp2:   PUTV    PSTEPS
plp3:   GETV    PLAYING
        BZ      plp9
        FCALL   ply_frame
        GETV    PSTEPS
        SMI     1
        STR     RA
        BNZ     plp3
plp9:   FRET

; ply_frame: one frame.
        RFIT    63
ply_frame:
        GETV    SWT                     ; the golfer's downswing
        BZ      plf2
        SMI     1
        STR     RA
        BZ      plf1
        XRI     SWING_J/2
        BNZ     plf9
        LDI     3                       ; the strike
        FJMP    pose
plf1:   LDI     4                       ; the finish
        FJMP    pose
plf2:   GETV    NFLY
        BZ      plf3
        SMI     1
        STR     RA
        FCALL   fly
        FJMP    ball_show
plf3:   GETV    NSTILL
        BZ      plf4
        SMI     1
        STR     RA
plf9:   FRET
plf4:   GETV    PPC                     ; the ops, until one takes the frame
        PHI     RB
        GETV    PPC+1
        PLO     RB
        FJMP    ply_ops

        RFIT    119
ply_ops:
        LDA     RB
        BZ      plend
        SMI     OP_SET
        BZ      plset
        SMI     OP_FLY-OP_SET
        BZ      plfly
        SMI     OP_SIZE-OP_FLY
        BZ      plsize
        SMI     OP_SOUND-OP_SIZE
        BZ      plsnd
        SMI     OP_WAIT-OP_SOUND
        BZ      plwait
        SMI     OP_SWING-OP_WAIT
        BZ      plswing
plend:  SETV    PLAYING, 0              ; the end (or not a script)
        FJMP    ndone
plset:  VAR     BX                      ; x 16.8, y, the shadow's y: as they lie
        LDI     7
        FCALL   plcopy
        FCALL   plball
        BR      ply_ops
plfly:  LDA     RB
        SMI     1
        PUTV    NFLY
        VAR     VX
        LDI     6
        FCALL   plcopy
        FCALL   plkeep
        FCALL   fly
        FJMP    ball_show
plsize: LDA     RB
        PUTV    BSIZE
        FCALL   plball
        BR      ply_ops
plsnd:  LDA     RB
        FCALL   snd_play
        BR      ply_ops
plwait: LDA     RB
        SMI     1
        PUTV    NSTILL
        FJMP    plkeep
plswing: FCALL  plkeep
        SETV    SWT, SWING_J
        LDI     2
        FJMP    pose

; plcopy: D bytes from RB to RA.
        RFIT    41
plcopy: PLO     R9
plc_1:  LDA     RB
        STR     RA
        INC     RA
        DEC     R9
        GLO     R9
        BNZ     plc_1
        FRET
plkeep: GHI     RB
        PUTV    PPC
        GLO     RB
        PUTV    PPC+1
        FRET
plball: FCALL   plkeep                  ; (ball_show may spend RB)
        FCALL   ball_show
        GETV    PPC
        PHI     RB
        GETV    PPC+1
        PLO     RB
        FRET

; fly: the ball and its shadow moved by a frame.
        RFIT    84
fly:    GETV    VX                      ; x += vx, its sign carried up
        STR     R2
        VAR     BX
        LDN     RA
        ADD
        STR     RA
        GETV    VX+1
        STR     R2
        VAR     BX+1
        LDN     RA
        ADC
        STR     RA
        GETV    VX+1
        ANI     80H
        BZ      fly1
        LDI     0FFH
fly1:   STR     R2
        VAR     BX+2
        LDN     RA
        ADC
        STR     RA
        GETV    VY
        STR     R2
        VAR     BY
        LDN     RA
        ADD
        STR     RA
        GETV    VY+1
        STR     R2
        VAR     BY+1
        LDN     RA
        ADC
        STR     RA
        GETV    VS
        STR     R2
        VAR     SY
        LDN     RA
        ADD
        STR     RA
        GETV    VS+1
        STR     R2
        VAR     SY+1
        LDN     RA
        ADC
        STR     RA
        FRET
