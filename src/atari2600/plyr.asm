; plyr.asm -- bank 10: a shot's script, played (src/play.c's script_frame).
; A segment is in its path buffer (the scene bank put it there); its ops
; are read back eight bytes at a time through the client's window in the
; planes (an op is at most eight). A frame of the script a frame.
;
; While a segment plays the link is held (LF_HOLD): nothing is out, so
; each op's blit goes at once. It starts once the scene is whole and the
; link has nothing out or undecoded; its end asks for a D.
;
; The ball in flight is the dot (missile 0), a row high: its left colour
; clock is its x times four, less half its width (server/internal/vcs
; FlightLeft). The golfer swings on OP_SWING: the top of the swing, through
; the ball, the finish.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"
        INCLUDE "ktab.inc.equ"
        INCLUDE "snddefs.inc"

SWINGT  EQU     10              ; the golfer's downswing, frames
OPT     EQU     27              ; ticks the timer must hold for an op (a blit)

        ORG     $1000
PLENTRY: lda    HFLAGS
        lsr     a
        bcs     PL1
; a segment is whole: begin it in a whole scene (the map has no shot), the
; link quiet
        lda     LF2
        and     #LF2_SEG
        beq     PLX
        bit     VFLAGS
        bpl     PLX
        lda     VFLAGS
        lsr     a
        bcs     PLX
        lda     LREQ
        ora     RLEFT
        bne     PLX
        lda     LF2
        and     #(~LF2_SEG)&$FF
        sta     LF2
        lda     HFLAGS
        ora     #HF_PLAY|HF_SWUNG
        sta     HFLAGS
        lda     #0
        sta     PPC
        sta     PNFLY
        sta     PNWAIT
        sta     PSWING
        lda     MODE            ; (the gauge goes: the shot is on its way)
        beq     PL0
        lda     #PM_IDLE
        sta     MODE
        sta     KMODE
        lda     HUDD
        and     #$F7
        ora     #2
        sta     HUDD
PL0:    lda     DSEG            ; the shot's first segment: the ball is where
        bne     PL1             ;   it rests until the script moves it
        lda     #$FF
        sta     DOTY
        lda     #2
        sta     PSIZE
PL1:    lda     LFLAGS
        ora     #LF_HOLD
        sta     LFLAGS
        jsr     FRAME
; on: the decoder (in a blank picture's chain: the sound and the link first)
PLX:    lda     HFLAGS
        and     #HF_LOAD
        beq     PLX1
        lda     #ENWORK
        sta     MENT
        lda     #BKSND
        jmp     MGOTO
PLX1:   lda     #ENPTRS         ; (the things are settled: the kernel's pointers)
        sta     MENT
        lda     #BKFRAME
        jmp     MGOTO

; FRAME -- one frame of the script
FRAME:  lda     PSWING
        beq     FR1
        dec     PSWING
        beq     FR0
        lda     PSWING
        cmp     #SWINGT/2
        bne     FR9
        lda     #3
        bne     FRP
FR0:    lda     #4
FRP:    ldx     POSE            ; (a golfer stands there)
        cpx     #GOLFPOSES
        bcs     FR9
        sta     POSE
FR9:    rts
FR1:    lda     PNFLY
        beq     FR2
        dec     PNFLY
        jmp     FLY
FR2:    lda     PNWAIT
        beq     OPS
        dec     PNWAIT
        rts
; the next ops, until one takes a frame
OPS:    lda     HFLAGS
        and     #HF_LOAD
        bne     OP0             ; (a blank picture: the timer is the picture's)
        bit     TIMINT
        bmi     FR9
        lda     INTIM
        cmp     #OPT
        bcc     FR9
OP0:    lda     #PB_SCRIPT      ; eight bytes at the script's place
        sta     FNRSEL+FH_PATHO
        lda     #(WIN-OWNOFF)&$FF
        sta     CBD
        lda     #0
        sta     CBD+1
        lda     #8
        sta     CBC
        lda     PPC
        ldx     #0
        ldy     #FB_PPOKE
        jsr     FBLIT
        lda     PPC             ; (past the segment's end: it is over)
        cmp     FNPLNL
        bcc     OP00
        jmp     OPEND
OP00:
        lda     WIN
        cmp     #OP_SET
        bne     OP2
        lda     WIN+1
        sta     BXF
        lda     WIN+2
        sta     BXI
        lda     WIN+4
        sta     BYF
        lda     WIN+5
        sta     BYI
        lda     #8
        jsr     PCADD
        ldx     POSE            ; (a putt's ball at rest is the dot from now)
        inx
        bne     OP1
        lda     #$FE
        sta     POSE
OP1:    jsr     DRAW
        jmp     OPS
OP2:    cmp     #OP_FLY
        bne     OP3
        ldx     WIN+1
        dex
        stx     PNFLY
        lda     WIN+2
        sta     PVX
        lda     WIN+3
        sta     PVX+1
        lda     WIN+4
        sta     PVY
        lda     WIN+5
        sta     PVY+1
        lda     #8
        jsr     PCADD
        jmp     FLY
OP3:    cmp     #OP_SIZE
        bne     OP4
        lda     WIN+1
        sta     PSIZE
        lda     #2
        jsr     PCADD
        jsr     DRAW
        jmp     OPS
OP4:    cmp     #OP_SOUND
        bne     OP5
        ldx     WIN+1
        cpx     #SND_ROLL+1
        bcs     OP4A
        lda     SNDFX,x
        sta     SNDE
OP4A:   lda     #2
        jsr     PCADD
        jmp     OPS
OP5:    cmp     #OP_WAIT
        bne     OP6
        ldx     WIN+1
        dex
        stx     PNWAIT
        lda     #2
        jmp     PCADD
OP6:    cmp     #OP_SWING
        bne     OPEND
        lda     #SWINGT
        sta     PSWING
        lda     #1
        jsr     PCADD
        lda     #2
        jmp     FRP
; the segment is over (OP_END, or anything that is no op): say so
OPEND:  lda     HFLAGS
        and     #(~HF_PLAY)&$FF
        sta     HFLAGS
        lda     LFLAGS
        and     #(~LF_HOLD)&$FF
        sta     LFLAGS
        lda     LF2
        ora     #LF2_DONE
        sta     LF2
        rts
PCADD:  clc
        adc     PPC
        sta     PPC
        rts

; FLY -- the ball a frame on
FLY:    lda     BXF
        clc
        adc     PVX
        sta     BXF
        lda     BXI
        adc     PVX+1
        sta     BXI
        lda     BYF
        clc
        adc     PVY
        sta     BYF
        lda     BYI
        adc     PVY+1
        sta     BYI
; DRAW -- the dot where the ball is
DRAW:   lda     PSIZE
        and     #$7F
        beq     DR8
        cmp     #4
        bcs     DR8
        tax
        lda     BYI
        cmp     #PICROWS
        bcs     DR8
        sta     DOTY
        lda     BSIZE,x
        sta     DOTW
        lda     BXF             ; four colour clocks a pixel
        asl     a
        rol     MTMP
        asl     a
        rol     MTMP
        lda     MTMP
        and     #3
        sta     MTMP
        lda     BXI
        cmp     #40
        bcs     DR8
        asl     a
        asl     a
        ora     MTMP
        sec
        sbc     BHALF,x
        bcs     DR1
        lda     #0
DR1:    cmp     BMAX,x
        bcc     DR2
        lda     BMAX,x
DR2:    sta     DOTX
        lda     #C_WHITE
        sta     DOTC
        rts
DR8:    lda     #$FF
        sta     DOTY
        rts

        INCLUDE "blit.inc"

DSTART:
; the ball's sizes 1-3: its missile's width (one, two, four colour clocks;
; bit 0: a row high), half of it, and the last clock it can stand on
BSIZE:  DB      0,$01,$11,$21
BHALF:  DB      0,0,1,2
BMAX:   DB      0,159,158,156
; the script's sounds
SNDFX:  DB      0,SFX_HIT,SFX_PUTT,SFX_BOUNCE,SFX_SAND,SFX_SPLASH,SFX_TREE,SFX_CUP,0
        END
