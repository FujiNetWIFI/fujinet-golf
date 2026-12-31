; hole.asm -- bank 9: the hole (src/play.c's part): whose shot it is, the
; aim mark and the club, the swing gauge, where the picture's things are,
; and the two rows of words under it. Once a frame, before the picture.
;
; The gauge is Mean 18's kind: the button starts it rising, the button
; again takes the power where it is (past 100 is an overswing), then a mark
; falls back to the line at the gauge's foot and a third press on the line
; hits the ball straight: early hooks it, late slices it. It is timed in
; sixtieths of a second (a PAL console's frame is one and a fifth). The
; gauge rises a row and a half a sixtieth, so its height is a count of
; sixtieths (HA): rows = HA + HA / 2.
;
; While the gauge is up the link is held (LF_HOLD): the row of words with
; the power's number is then sure to go.
        CPU     6502
        INCLUDE "vcs.inc"
        INCLUDE "fujinet.inc"
        INCLUDE "gdefs.inc"
        INCLUDE "tail.inc"
        INCLUDE "proto.inc"
        INCLUDE "gen.equ"
        INCLUDE "ktab.inc.equ"
        INCLUDE "snddefs.inc"

AIMFIRST EQU    12              ; sixtieths the stick is held before the mark runs
EDGEHOLD EQU    24              ; held at the picture's edge this long turns the view
AIMTELL EQU     30              ; frames between the aim's reports
KTOP    EQU     66              ; the gauge's sixtieths to its top (99 rows)
SNAPLATE EQU    8               ; this late (or early) is the whole mistake
LATEMAX EQU     20              ; the mark is under the gauge: the swing goes as it is
MSGSHOW EQU     90              ; a message shows this long (2-frame units),
TALKSHOW EQU    180             ;   the commentary this long
PT      EQU     KT0             ; the keys pressed this frame
STEPS   EQU     KT1             ; the sixtieths this frame is
HV      EQU     KT3             ; scratch

        ORG     $1000
HENTRY: lda     MSCR
        cmp     #SN_HOLE
        bne     HEXIT
        lda     INPREV
        eor     #$FF
        and     INCUR
        sta     PT
        ldx     #1              ; the sixtieths in this frame
        IF      PAL
        inc     T60
        lda     T60
        cmp     #5
        bcc     HE1
        lda     #0
        sta     T60
        inx
HE1:
        ENDIF
        stx     STEPS
        jsr     HSTATE
        jsr     HPLACE
        jsr     HINPUT
        jsr     HTHINGS
        lda     INCUR
        sta     INPREV
; on: the shot's script, if one plays or is whole; then the kernel's
; pointers and the decoder (in a blank picture's chain: the sound, the
; words and the link)
HEXIT:  lda     HFLAGS
        lsr     a               ; HF_PLAY
        bcs     HX1
        lda     LF2
        and     #LF2_SEG
        beq     HX2
HX1:    lda     #BKPLYR
        jmp     MGOTO
HX2:    lda     HFLAGS
        and     #HF_LOAD
        beq     HX3
        lda     #ENWORK
        sta     MENT
        lda     #BKSND
        jmp     MGOTO
HX3:    lda     #ENPTRS
        sta     MENT
        lda     #BKFRAME
        jmp     MGOTO
        IF      HF_PLAY <> 1
        ERROR   "HEXIT shifts HF_PLAY out"
        ENDIF

; ---------------------------------------------------------------- the state
; MINE -- Z set if the shot is ours
MINE:   lda     MYSEAT
        cmp     #$FF
        beq     MI1
        cmp     HEAD+O_SUBJECT
        rts
MI1:    lda     #1
        rts

; HSTATE -- what the STATE's changes mean here. A turn is a seat's stroke
; on a hole: a new one of ours starts our aim.
HSTATE: lda     RFLAGS
        and     #RF_HUD0
        beq     HS0
        eor     RFLAGS
        sta     RFLAGS
        lda     HUDD
        ora     #1
        sta     HUDD
HS0:    lda     RFLAGS
        and     #RF_HUD1
        beq     HS1
        eor     RFLAGS
        sta     RFLAGS
        jsr     DUE1
HS1:    lda     RFLAGS          ; a new message: it shows a while
        bpl     HS2
        and     #$7F
        sta     RFLAGS
        lda     HEAD+O_MSG
        beq     HS2
        lda     #MSGSHOW
        sta     MSGT
        jsr     DUE1
HS2:    lda     MSGT            ; ...and then the row is the shot's again
        beq     HS3
        lda     MFRAME
        lsr     a
        bcc     HS3
        dec     MSGT
        bne     HS3
        jsr     DUE1
HS3:    lda     TALKF           ; new words from the server: they show a
        bpl     HS3T            ;   while longer than a result (six seconds)
        lda     FNACKS
        cmp     FNSEQ
        bne     HS3T
        lda     #(TALKF-OWNOFF)&$FF
        sta     CBD
        lda     #OWNHI
        sta     CBD+1
        lda     TALKF
        and     #1
        beq     HS3N
        ldx     #TALKSHOW
        stx     MSGT
HS3N:   ldx     #0
        ldy     #FB_POKE
        jsr     FBLIT
        jsr     DUE1
HS3T:   lda     RFLAGS
        lsr     a               ; RF_STATE
        bcs     HS3A
HS3X:   rts
HS3A:   lda     HEAD+O_SUBJECT  ; the turn's key
        asl     a
        asl     a
        asl     a
        asl     a
        clc
        adc     HEAD+O_STROKE
        sta     HV
        lda     HEAD+O_HOLE
        lsr     a
        ror     a
        ror     a
        and     #$C0
        clc
        adc     HV
        sta     HV
; a new turn (in the picture the last one had, it may be: the next player
; on the same tee): the golfer at address again, the ball at rest
        cmp     TURNKEY
        beq     HS4
        lda     FNACKS          ; (the key is kept in the planes: a POKE, when
        cmp     FNSEQ           ;   the cartridge can take one)
        bne     HS3X
        lda     #(TURNKEY-OWNOFF)&$FF
        sta     CBD
        lda     #0
        sta     CBD+1
        lda     HV
        pha
        ldx     #0
        ldy     #FB_POKE
        jsr     FBLIT
        pla
        sta     HV
        lda     HFLAGS
        lsr     a
        bcs     HS4
        asl     a
        and     #(~HF_SWUNG)&$FF
        sta     HFLAGS
HS4:    lda     RFLAGS
        and     #(~RF_STATE)&$FF
        sta     RFLAGS
        jsr     MINE
        bne     HS6
        lda     HEAD+O_SUB
        cmp     #SS_AIM
        bne     HS6
        lda     HV              ; ours to aim: a new turn begins it, from
        cmp     SHOTKEY         ;   rest or from a swing that came to nothing
        beq     HS9
        lda     HFLAGS
        lsr     a
        bcs     HS9
        lda     LF2
        and     #LF2_SEG
        bne     HS9
        lda     MODE
        beq     HS5
        cmp     #PM_SENT
        bne     HS9
HS5:    lda     HV
        sta     SHOTKEY
        jmp     BEGIN
HS6:    lda     MODE            ; not ours to aim: whatever we were at is over
        beq     HS9             ;   (but our ball in the air)
        cmp     #PM_SENT
        bne     HS7
        lda     HEAD+O_SUB
        cmp     #SS_FLY
        beq     HS9
HS7:    jmp     TOIDLE
HS9:    rts
        IF      RF_STATE <> 1
        ERROR   "HSTATE shifts RF_STATE out"
        ENDIF

; DUE1 -- the second row of words is due (its set-up too)
DUE1:   lda     HUDD
        and     #$F3
        ora     #2
        sta     HUDD
        rts

; BEGIN -- our shot: the caddie's club and line to begin with
BEGIN:  lda     HEAD+O_CLUB
        sta     CLUB
        lda     HEAD+O_AIMX
        sta     AIM
        lda     #SFX_TURN
        sta     SNDE
; TOAIM -- the mark and the club
TOAIM:  lda     #PM_AIM
        bne     TI1
; TOIDLE -- nothing of ours
TOIDLE: lda     #PM_IDLE
TI1:    sta     MODE
        lda     #0
        sta     HA
        sta     HB
        sta     HC
        sta     LEVEL
        lda     AIM
        sta     HD
        lda     LFLAGS
        and     #(~LF_HOLD)&$FF
        sta     LFLAGS
        lda     HFLAGS
        and     #(~HF_CLUB)&$FF
        sta     HFLAGS
        jsr     DUE1
        rts

; HPLACE -- a scene is whole and new: its things are set out
HPLACE: bit     VFLAGS
        bpl     HP9
        lda     VSV
        cmp     PLACED
        beq     HP9
        sta     PLACED
        cmp     WAITSV
        beq     HP1
        lda     #0
        sta     WAITSV
HP1:    lda     HFLAGS
        and     #(~(HF_SWUNG|HF_MAP))&$FF
        sta     HFLAGS
        lda     VFLAGS
        lsr     a               ; VF_MAP
        bcc     HP2
        lda     HFLAGS
        ora     #HF_MAP
        sta     HFLAGS
HP2:    lda     MODE            ; the view turned: the line is its middle again
        cmp     #PM_AIM
        bne     HP3
        lda     VHDR+SN_AIMX
        sta     AIM
        sta     HD
HP3:    lda     #3
        sta     HUDD
HP9:    rts
        IF      VF_MAP <> 1
        ERROR   "HPLACE shifts VF_MAP out"
        ENDIF

; ---------------------------------------------------------------- the input
HINPUT: lda     PT              ; SELECT: the map, then the card, then the hole
        and     #IN_SELECT
        beq     HI1
        lda     MODE
        cmp     #PM_UP
        bcs     HI1
        lda     HFLAGS
        lsr     a
        bcs     HI1
        lda     LACT
        bne     HI1
        lda     #ACT_VIEW
        sta     LACT
        lda     VSV
        sta     WAITSV
        lda     #SFX_TICK
        sta     SNDE
        lda     HFLAGS
        and     #HF_MAP
        bne     HI0
        lda     #SK_MAP
        sta     LARG
        lda     HFLAGS
        ora     #HF_MAP
        sta     HFLAGS
        rts
HI0:    lda     #SK_VIEW        ; from the map: the view asked for again, and
        sta     LARG            ;   the card up over it meanwhile
        lda     HFLAGS
        and     #(~HF_MAP)&$FF
        ora     #HF_CARD
        sta     HFLAGS
        rts
HI1:    lda     MODE
        beq     HI9
        bit     VFLAGS          ; our view is on its way: nothing until it is here
        bpl     HI9
        lda     VFLAGS
        lsr     a
        bcs     HI9             ; (the map is no place to aim)
        lda     WAITSV
        beq     HI2
        cmp     VSV
        beq     HI9
HI2:    lda     HFLAGS          ; the club, told when the link has room
        and     #HF_CLUB
        beq     HI3
        lda     LACT
        bne     HI3
        lda     #ACT_CLUB
        sta     LACT
        lda     CLUB
        sta     LARG
        lda     HFLAGS
        and     #(~HF_CLUB)&$FF
        sta     HFLAGS
HI3:    lda     MODE
        cmp     #PM_AIM
        bne     HI4
        jmp     AIMING
HI4:    cmp     #PM_UP
        bne     HI5
        jmp     RISING
HI5:    cmp     #PM_DOWN
        bne     HI6
        jmp     FALLING
HI6:    lda     MFRAME          ; sent: four seconds with no flight, and the
        and     #3              ;   shot still ours to aim: it came to nothing
        bne     HI9
        inc     HC
        lda     HC
        cmp     #60
        bcc     HI9
        jsr     MINE
        bne     HI9
        lda     HEAD+O_SUB
        cmp     #SS_AIM
        bne     HI9
        jmp     TOAIM
HI9:    rts

; AIMING -- the stick: left and right the mark (a push moves it a colour
; clock; held, it runs; held at the picture's edge, the view turns), up and
; down the club; the button starts the gauge.
AIMING: lda     INCUR
        and     #IN_LEFT|IN_RIGHT
        bne     AM1
        sta     HA
        sta     HB
        beq     AM5
AM1:    ldx     HA
        inx
        beq     AM1A
        stx     HA
AM1A:   cpx     #1
        beq     AM2
        cpx     #AIMFIRST+1
        bcc     AM5
AM2:    ldy     STEPS
AM2A:   lda     INCUR
        and     #IN_LEFT
        beq     AM3
        lda     VHDR+SN_AIMLO
        cmp     AIM
        bcs     AM4             ; at the edge
        dec     AIM
        jmp     AM3A
AM3:    lda     AIM
        cmp     VHDR+SN_AIMHI
        bcs     AM4
        inc     AIM
AM3A:   lda     #0
        sta     HB
        dey
        bne     AM2A
        beq     AM5
AM4:    inc     HB              ; held at the edge: the view turns that way
        lda     HB
        cmp     #EDGEHOLD+1
        bcc     AM5
        lda     VFLAGS
        and     #VF_PUTT
        bne     AM5
        lda     LACT
        bne     AM5
        lda     #ACT_TURN
        sta     LACT
        ldx     #0
        lda     INCUR
        and     #IN_LEFT
        bne     AM4A
        inx
AM4A:   stx     LARG
        lda     VSV             ; no swing until the turned view is here
        sta     WAITSV
        lda     #0
        sta     HB
        lda     #SFX_TICK
        sta     SNDE
        rts
AM5:    lda     PT              ; the club
        lsr     a
        bcc     AM6
        lda     CLUB
        beq     AM7
        dec     CLUB
        bpl     AM6A
AM6:    lsr     a
        bcc     AM7
        ldx     CLUB
        inx
        cpx     #NCLUBS
        bcs     AM7
        stx     CLUB
AM6A:   lda     HFLAGS
        ora     #HF_CLUB
        sta     HFLAGS
        jsr     DUE1
        lda     #SFX_TICK
        sta     SNDE
AM7:    lda     AIM             ; the others see the mark move
        cmp     HD
        beq     AM8
        inc     HC
        lda     HC
        cmp     #AIMTELL
        bcc     AM8
        lda     LACT
        bne     AM8
        sta     HC              ; (A = 0)
        sta     LARG2
        lda     #ACT_AIM
        sta     LACT
        lda     AIM
        sta     LARG
        sta     HD
AM8:    lda     PT
        and     #IN_FIRE
        beq     AM9
        lda     #PM_UP          ; the gauge rises
        sta     MODE
        lda     #0
        sta     HA
        sta     LEVEL
        lda     #1
        sta     HB
        lda     LFLAGS
        ora     #LF_HOLD
        sta     LFLAGS
        jsr     DUE1
        lda     #SFX_SELECT
        sta     SNDE
AM9:    rts

; RISING -- the gauge goes up to its top and back down; the button takes
; the power where it is. Back at the line with no press: no swing.
RISING: ldy     STEPS
RS1:    lda     HB
        beq     RS2
        inc     HA
        lda     HA
        cmp     #KTOP
        bcc     RS3
        lda     #KTOP
        sta     HA
        lda     #0
        sta     HB
        beq     RS3
RS2:    lda     HA
        cmp     #2
        bcs     RS2A
        jmp     TOAIM           ; it fell back
RS2A:   dec     HA
RS3:    dey
        bne     RS1
        jsr     ROWS
        tax
        lda     POWER,x
        cmp     LEVEL
        beq     RS4
        sta     LEVEL
        lda     MFRAME          ; its number is written every fourth frame: a
        and     #3              ;   letter is drawn over two, and one that
        bne     RS4             ;   changed every frame could not be read
        lda     HUDD            ; (a row in the making is not begun again: it
        and     #$0F            ;   would never be done on a slow cartridge)
        bne     RS4
        jsr     DUE1
RS4:    lda     PT
        and     #IN_FIRE
        beq     RS9
        lda     #PM_DOWN        ; the power is taken; the mark falls to the
        sta     MODE            ;   line as fast as the gauge rose
        jsr     ROWS
        sta     HD
        lda     #0
        sta     HC
        lda     LEVEL
        bne     RS5
        inc     LEVEL
RS5:    jsr     DUE1            ; the number as it was taken
        lda     #SFX_SELECT
        sta     SNDE
RS9:    rts
; ROWS -- A = the gauge's rows at HA sixtieths
ROWS:   lda     HA
        lsr     a
        clc
        adc     HA
        rts

; FALLING -- the mark falls; the button on the line is a straight shot. A
; third of a second under the line the swing goes as it is.
FALLING:
        lda     HC
        clc
        adc     STEPS
        sta     HC
        sec
        sbc     HA              ; how late (early: negative)
        tax
        lda     PT
        and     #IN_FIRE
        bne     FA1
        cpx     #LATEMAX
        bmi     FA9
FA1:    txa                     ; held to +-SNAPLATE, each a twelfth of the
        bmi     FA2             ;   whole mistake
        cmp     #SNAPLATE
        bcc     FA3
        lda     #SNAPLATE
        bne     FA3
FA2:    cmp     #(-SNAPLATE)&$FF
        bcs     FA3
        lda     #(-SNAPLATE)&$FF
FA3:    sta     HV
        asl     a               ; x 12 (the sign with it)
        clc
        adc     HV
        asl     a
        asl     a
        sta     SNAP
        ldx     #SFX_SELECT
        lda     HV
        bne     FA4
        ldx     #SFX_GO
FA4:    stx     SNDE
        lda     #ACT_SWING      ; (the swing goes before anything queued)
        sta     LACT
        lda     #PM_SENT
        sta     MODE
        lda     #0
        sta     HC
        lda     LFLAGS
        and     #(~(LF_HOLD))&$FF
        sta     LFLAGS
        lda     HFLAGS
        and     #(~HF_CLUB)&$FF
        sta     HFLAGS
FA9:    rts

; ---------------------------------------------------------------- the things
; HTHINGS -- the kernel's cells: the gauge, the dot (the aim mark; on the
; map, our ball), the golfer. While a script plays, and after it until the
; next scene, the ball and the golfer are the player's.
HTHINGS:
        lda     HEAD+O_SUBJECT
        and     #7
        sta     SEATI
        ldx     #KM_AIM
        lda     MODE
        cmp     #PM_UP
        bcc     TH1
        inx
        cmp     #PM_UP
        bne     TH0
        jsr     ROWS
        sta     GLEVEL
        lda     #$80
        sta     GMARKH
        bne     TH1
TH0:    lda     HD
        sta     GLEVEL
        lda     MODE
        cmp     #PM_DOWN
        bne     TH1
; the mark's height: a row and a half a sixtieth, from the gauge's top
; down through the line
        lda     HC
        sec
        sbc     HA
        bpl     TH0A
        eor     #$FF            ; early: above the line
        clc
        adc     #1
        sta     HV
        lsr     a
        clc
        adc     HV
        cmp     #GMAX
        bcc     TH0B
        lda     #GMAX
        bne     TH0B
TH0A:   sta     HV              ; late: under it
        lsr     a
        clc
        adc     HV
        cmp     #GLOW
        bcc     TH0C
        lda     #GLOW
TH0C:   eor     #$FF
        clc
        adc     #1
TH0B:   sta     GMARKH
TH1:    stx     KMODE
        lda     HFLAGS
        and     #HF_PLAY|HF_SWUNG
        bne     TH9
        lda     #$FF
        sta     DOTY
        lda     #$FE
        sta     POSE
        bit     VFLAGS
        bpl     TH9
        lda     VFLAGS
        lsr     a
        bcc     TH3
; the map: our ball
        ldx     MYSEAT
        cpx     #$FF
        beq     TH9
        lda     SFLAGS,x
        lsr     a               ; SF_USED
        bcc     TH9
        lda     MYMAPX
        asl     a
        asl     a
        ora     #1
        sta     DOTX
        lda     MYMAPY
        sta     DOTY
        lda     #$11
        sta     DOTW
        lda     #C_WHITE
        sta     DOTC
TH9:    rts
; a view: the golfer by the ball at rest (a putt: the ball alone); the aim
; mark, on the shot's line
TH3:    lda     VFLAGS
        and     #VF_REST
        beq     TH5
        ldx     #$FF
        lda     VFLAGS
        and     #VF_PUTT
        bne     TH4
        ldx     #0
        lda     KMODE
        beq     TH4
        lda     GLEVEL
        cmp     #21
        bcc     TH4
        inx
        cmp     #61
        bcc     TH4
        inx
TH4:    stx     POSE
TH5:    lda     HEAD+O_SUBJECT
        cmp     #SEATS
        bcs     TH9
        ldx     AIM
        lda     MODE
        bne     TH6
        lda     HEAD+O_SUB
        cmp     #SS_AIM
        bne     TH9
        ldx     HEAD+O_AIMX
TH6:    cpx     #159
        bcc     TH7
        ldx     #158
TH7:    stx     DOTX
        lda     VHDR+SN_AIMROW
        sta     DOTY
        lda     #$10
        sta     DOTW
        ldx     #C_WHITE
        lda     VFLAGS
        and     #VF_PUTT
        beq     TH8
        ldx     #C_BLACK
TH8:    stx     DOTC
        rts
        IF      SF_USED <> 1
        ERROR   "HTHINGS shifts SF_USED out"
        ENDIF


        INCLUDE "blit.inc"

DSTART:
        INCLUDE "htab.inc"
        END
