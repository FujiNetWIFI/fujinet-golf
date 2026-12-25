; view.inc -- the picture: the scene in SCN (docs/PROTOCOL.md) decoded into
; images the cart keeps, a band of 24 lines a pass, and what stands on it as
; sprites. The words' and the gauge's rows are background too; the images put
; the picture back under them.

; ready: D != 0 if the scene the server means is here, whole, and no map.
        RFIT    35
ready:  GETV    SCNWH
        BZ      rdy9
        GETS    O_SV
        STR     R2
        GETV    SCNSV
        XOR
        BNZ     rdy0
        SLD     SCN+SN_KIND
        XRI     SK_MAP                  ; (D = 0: the map)
        BR      rdy9
rdy0:   LDI     0
rdy9:   FRET

; ---------------------------------------------------------------------------
; draw -- a pass of the picture. D = 0 when nothing is being drawn (and the
;   scene, if one is here, stands on the screen). A scene is drawn once it is
;   whole: receiving and drawing are both the 1802's time, so a band drawn
;   while the rest arrives only makes it later (measured, 10 jiffies).
; ---------------------------------------------------------------------------
        RFIT    164
draw:   GETV    SCNWH                   ; the scene isn't whole (or its next is
        BNZ     drw1                    ;  coming): begin again when it is
        GETV    DRAWB
        XRI     NONE
        BZ      drwd
        SETV    DRAWB, 0
        LDI     0
drwd:   FRET
drw1:   GETV    DRAWB
        BZ      drw3
        XRI     NONE
        BNZ     drw4
        GETV    REDRW                   ; none being drawn: one to draw?
        BNZ     drw2
        GETV    PLACED
        STR     R2
        GETV    SCNSV
        XOR
        BZ      drwd
drw2:   GETV    IMGSV                   ; the cart holds it: only stamped
        STR     R2
        GETV    SCNSV
        XOR
        BNZ     drw3
        HOLD1
        FCALL   img_back
        BR      drw7
drw3:   HOLD1                           ; from the top
        SETV    DRAWB, 0
        FCALL   scn_beg
drw4:   FCALL   scn_band                ; a band
        INCV    DRAWB
        XRI     4
        BNZ     drw8
        GETV    SCNSV
        PUTV    IMGSV
        SETV    DRAWB, NONE
drw7:   FCALL   place
        HOLD0
drw8:   LDI     1
        FRET

; scn_beg: the decoder at the scene's first row.
        RFIT    55
scn_beg:
        SETV    IMGSV, 0
        SETV    SROW, 0
        SETV    SBROW, 0
        SETV    SRPT, 0
        SETV    SBACK, 0
        SETV    SBID, IM_PIC
        SETV    SBY, 0
        SETV    SRB, HI(SCN+SCENE_HDR)
        SETV    SRB+1, LO(SCN+SCENE_HDR)
        FRET

; img_back: the picture from the cart's images.
        RFIT    50
img_back:
        LDI     0
        PLO     R9
imb1:   FCALL   img_put
        INC     R9
        GLO     R9
        XRI     32
        BNZ     imb1
        FRET
; img_put: image R9.0 of the picture where it belongs. Keeps R9, R8.
img_put:
        PARS
        GLO     R9
        PD
        GLO     R9
        ANI     7
        SHL
        SHL
        SHL
        PD
        GLO     R9                      ; 24 (n / 8)
        ANI     18H
        STR     R2
        SHL
        ADD
        PD
        P       TM_SET
        GOP     TOP_STAMP
        FRET

; ---------------------------------------------------------------------------
; scn_band: the next 24 rows of the scene, as runs, into BAND (a strip held
;   column by column), sent as eight images and stamped. A scene too long
;   for SCN is sky from there on. RB, R8, R9, RC, RA.0 (RA.1 back to $08).
; ---------------------------------------------------------------------------
        RFIT    112
scn_band:
        GETV    SRB
        PHI     RB
        GETV    SRB+1
        PLO     RB
sd_band: LDI    HI(PATPG)
        PHI     RC
        GETV    SRPT                    ; the row above again?
        BZ      sd_new
        SMI     1
        STR     RA
        VAR     SPREV
        LDA     RA
        PHI     RB
        LDN     RA
        PLO     RB
        BR      sd_go
sd_new: GHI     RB                      ; (past what SCN kept)
        SMI     HI(SCN+SCN_MAX)-1
        BNF     sd_in
        LDR     RB, SKYROW
        BR      sd_src
sd_in:  LDN     RB
        ANI     0F0H
        XRI     0F0H
        BNZ     sd_src
        LDA     RB                      ; F0+k: k+1 times; then go on after it
        ANI     0FH
        PUTV    SRPT
        VAR     SNEXT
        GHI     RB
        STR     RA
        INC     RA
        GLO     RB
        STR     RA
        VAR     SPREV
        LDA     RA
        PHI     RB
        LDN     RA
        PLO     RB
        SETV    SBACK, 1
        BR      sd_go
sd_src: VAR     SPREV
        GHI     RB
        STR     RA
        INC     RA
        GLO     RB
        STR     RA
sd_go:  GETV    SBROW                   ; the strip's row, the patterns' phase
        PLO     R8
        LDI     HI(BAND)
        PHI     R8
        GETV    SROW
        ANI     3
        PLO     RA
        LDI     0
        PLO     R9
        FJMP    sr_run
        PFIT    2
SKYROW: DB      0, 48                   ; (class 0, 64 dots)
; a row's runs: P (the byte of the pattern) in RD.1, the count in R9.1, the
; dots done in this byte in R9.0
        RFIT    103
sr_run: LDA     RB
        PHI     R9
        ANI     0F0H
        STR     R2
        GLO     RA
        OR
        PLO     RC
        LDN     RC
        PHI     RD
        GHI     R9
        ANI     0FH
        BNZ     sr_n
        LDA     RB
        ADI     16
sr_n:   PHI     R9
        GLO     R9
        BNZ     sr_part
sr_al:  GHI     R9                      ; whole bytes
        SMI     8
        BNF     sr_tail
        PHI     R9
        GHI     RD
        STR     R8
        GLO     R8
        ADI     24
        PLO     R8
        BR      sr_al
sr_tail: GHI    R9
        PLO     R9
        BZ      sr_eor
        ADI     0A0H
        PLO     RC
        LDN     RC
        STR     R2
        GHI     RD
        AND
        STR     R8
        BR      sr_run
sr_part: ADI    0A8H                    ; the rest of a byte begun
        PLO     RC
        LDN     RC
        STR     R2
        GHI     RD
        AND
        STR     R2
        LDN     R8
        OR
        STR     R8
        GHI     R9
        STR     R2
        GLO     R9
        ADD
        SMI     8
        BDF     sr_full
        ADI     8                       ; it ends inside: cut what is past it
        PLO     R9
        ADI     0A0H
        PLO     RC
        LDN     RC
        STR     R2
        LDN     R8
        AND
        STR     R8
        BR      sr_run
sr_full: PHI    R9
        GLO     R8
        ADI     24
        PLO     R8
        LDI     0
        PLO     R9
        BR      sr_al
sr_eor: GLO     R8                      ; the row's end?
        SMI     192
        BNF     sr_run
        LDI     HI(RAMVARS)
        PHI     RA
        FJMP    sd_eor
        RFIT    95
sd_eor: GETV    SRPT                    ; a repeat done: on from after it
        BNZ     se_1
        GETV    SBACK
        BZ      se_1
        SETV    SBACK, 0
        VAR     SNEXT
        LDA     RA
        PHI     RB
        LDN     RA
        PLO     RB
se_1:   INCV    SROW
        INCV    SBROW
        XRI     24
        BNZ     se_2
        STR     RA
        GHI     RB                      ; the place kept
        PUTV    SRB
        GLO     RB
        PUTV    SRB+1
        FJMP    bd_send
se_2:   ANI     7                       ; (a band is long: the keys meanwhile)
        BNZ     se_3
        GHI     RB
        PUTV    T0
        GLO     RB
        PUTV    T1
        FCALL   in_poll
        GETV    T0
        PHI     RB
        GETV    T1
        PLO     RB
se_3:   FJMP    sd_band
; bd_send: BAND as the next eight images, stamped at line SBY.
        RFIT    164
bd_send:
        LDR     R8, BAND
bs_1:   PARS
        GETV    SBID
        PD
        P       8
        P       24
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        LDA     R8
        PD
        GOP     TOP_IMAGE
        PARS
        GETV    SBID
        PD
        GETV    SBID
        ANI     7
        SHL
        SHL
        SHL
        PD
        GETV    SBY
        PD
        P       TM_SET
        GOP     TOP_STAMP
        INCV    SBID
        ANI     7
        BNZ     bs_1
        GETV    SBY
        ADI     24
        STR     RA
        FRET

; ---------------------------------------------------------------------------
; place -- the scene stands on the screen: the pin, the ball at rest and the
;   golfer go on it, the words are written. A new one (not one put back
;   after the scorecard) starts our aim from its middle.
; ---------------------------------------------------------------------------
        RFIT    196
place:  GETV    SCNSV
        PUTV    PLACED
        STR     R2
        GETV    WAITSV
        XOR
        BZ      plc1
        SETV    WAITSV, 0
plc1:   OPN     TOP_SPRHIDE
        SETV    POSED, NONE
        SETV    GTOP, 0
        GETV    MODE
        XRI     P_AIM
        BNZ     plc3
        GETV    REDRW
        BNZ     plc3
        SLD     SCN+SN_AIMX
        PUTV    AIM
        PUTV    AIMSNT
        SLD     SCN+SN_AIMX+1
        PUTV    AIM+1
        PUTV    AIMSNT+1
plc3:   SETV    REDRW, 0
        SLD     SCN+SN_KIND
        XRI     SK_MAP
        BNZ     plc4
        SETV    WMAP, 1
        BR      plc9
plc4:   SETV    WMAP, 0
        FCALL   pin_show
        SLD     SCN+SN_BALLX+1          ; the ball, unless there is none
        BNZ     plc9
        SLD     SCN+SN_BALLX
        PUTV    BX+1
        SETV    BX+2, 0
        SLD     SCN+SN_BALLY
        PUTV    BY+1
        SETV    BSIZE, 3+SIZE_NO_SHADOW
        FCALL   ball_show
        LDI     0
        FCALL   pose
plc9:   FCALL   hud
        FCALL   msg_row
        FJMP    aim_show

; pin_show: the pin, by its height, its foot on the scene's row.
        RFIT    103
pin_show:
        SLD     SCN+SN_PINH
        BZ      pns9
        SMI     12                      ; 12 to 24 lines tall
        BDF     pns1
        LDI     0
pns1:   PLO     R9
        SMI     13
        BNF     pns2
        LDI     12
        PLO     R9
pns2:   GLO     R9
        SHL
        ADI     LO(PINTAB)
        PLO     RC
        LDI     HI(PINTAB)
        ADCI    0
        PHI     RC
        LDA     RC
        PHI     R8
        LDN     RC
        PLO     R8
        SETV    T0, IM_PIN
        SETV    T1, 2
        FCALL   img_load
        PARS
        P       SP_PIN
        P       IM_PIN
        SLD     SCN+SN_PINX
        SMI     1
        PD
        GLO     R9                      ; y = foot + 1 - tall
        ADI     11
        STR     R2
        SLD     SCN+SN_PINY
        SM
        PD
        P       TM_MASK
        GOP     TOP_SPRITE
pns9:   FRET

; img_load: T1 images from R8 (width, height, the rows), from id T0 on.
;   Keeps R9.0.
        RFIT    52
img_load:
        PARS
        GETV    T0
        PD
        LDA     R8
        PD
        LDA     R8
        PHI     R9
        PD
iml1:   LDA     R8
        PD
        GHI     R9
        SMI     1
        PHI     R9
        BNZ     iml1
        GOP     TOP_IMAGE
        INCV    T0
        GETV    T1
        SMI     1
        STR     RA
        BNZ     img_load
        FRET

; ball_show: the ball and its shadow where BX, BY, SY are.
        RFIT    182
ball_show:
        GETV    BSIZE
        ANI     7FH
        BZ      bsh9
        GETV    BX+2                    ; off the picture: hidden
        BNZ     bsh9
        GETV    BX+1
        SMI     PICW
        BDF     bsh9
        GETV    BY+1
        SMI     PICH
        BDF     bsh9
        PARS
        P       SP_BALL
        GETV    BSIZE
        ANI     3
        SHL
        ADI     IM_BALL-2
        PD
        GETV    BX+1
        SMI     1
        PD
        GETV    BSIZE
        ANI     3
        STR     R2
        GETV    BY+1
        SM
        PD
        P       TM_MASK
        GOP     TOP_SPRITE
        GETV    BSIZE
        ANI     SIZE_NO_SHADOW
        BNZ     bsh5
        GETV    SY+1
        SMI     PICH
        BDF     bsh5
        PARS
        P       SP_SHAD
        P       IM_SHAD
        GETV    BX+1
        PD
        GETV    SY+1
        PD
        P       TM_MASK
        GOP     TOP_SPRITE
        FRET
bsh5:   PARS
        P       1<<SP_SHAD
        P       0
        GOP     TOP_SPRHIDE
        FRET
bsh9:   PARS
        P       (1<<SP_SHAD)+(1<<SP_BALL)
        P       0
        GOP     TOP_SPRHIDE
        FRET

; pose: the golfer in pose D beside the ball at rest (a view's only).
GSPR    MACRO   num, dx, dy
        PARS
        P       num
        GLO     R9
        PD
        GHI     R9
        ADI     dx
        PD
        GLO     RC
        ADI     dy
        PD
        P       TM_MASK
        GOP     TOP_SPRITE
        INC     R9
        INC     R9
        ENDM
        RFIT    204
pose:   PLO     R9
        STR     R2
        GETV    POSED
        XOR
        BZ      pos9
        GLO     R9
        PUTV    POSED
        SLD     SCN+SN_KIND
        XRI     SK_VIEW
        BNZ     pos9
        SLD     SCN+SN_BALLX+1
        BNZ     pos9
        SLD     SCN+SN_BALLX
        PHI     R9
        SLD     SCN+SN_BALLY
        PLO     RC
        GLO     R9
        SHL
        SHL
        SHL
        ADI     IM_GOLF
        PLO     R9
        GSPR    SP_GOLF, 0-12, 0-31
        GSPR    SP_GOLF+1, 0-4, 0-31
        GSPR    SP_GOLF+2, 0-12, 0-7
        GSPR    SP_GOLF+3, 0-4, 0-7
pos9:   FRET

; ---------------------------------------------------------------------------
; the gauge: its empty images over the picture's left, then a row filled or
; emptied at a time (server/internal/studio2/gauge.go).
; ---------------------------------------------------------------------------
GLINE   EQU     76                      ; the line's row
GTOPROW EQU     4                       ; the gauge's own first (its last is 94)
        RFIT    51
gauge_up:
        LDI     IM_GAUGE
        PLO     R9
        LDI     GTOPROW                 ; (the first is shorter: the rest at 24,
        PHI     R9                      ;  48, 72)
gup1:   PARS
        GLO     R9
        PD
        P       0
        GHI     R9
        PD
        P       TM_SET
        GOP     TOP_STAMP
        INC     R9
        GHI     R9
        ANI     0F8H
        ADI     24
        PHI     R9
        XRI     96
        BNZ     gup1
        SETV    GTOP, GLINE
        FRET

; gauge_off: the picture back under it, its mark hidden.
        RFIT    51
gauge_off:
        GETV    GTOP
        BZ      gof9
        SETV    GTOP, 0
        LDI     0
gof1:   PLO     R9
        FCALL   img_put
        GLO     R9
        ADI     8
        PLO     R9
        XRI     32
        BZ      gof2
        GLO     R9
        BR      gof1
gof2:   PARS
        P       0
        P       1<<(SP_MARK-8)
        GOP     TOP_SPRHIDE
gof9:   FRET

; gauge_to: the fill to BROWS rows of height.
        RFIT    105
gauge_to:
        GETV    BROWS                   ; the fill's top row
        ADI     LO(GROWT+30)
        PLO     R8
        LDI     HI(GROWT)
        PHI     R8
        LDN     R8
        PLO     R9
gto1:   GLO     R9
        STR     R2
        GETV    GTOP
        XOR
        BZ      gto9
        LDN     RA                      ; GTOP - top: more to fill?
        SM
        BNF     gto3
        LDN     RA                      ; yes: the row over it, filled
        SMI     1
        STR     RA
        PHI     R9
        ADI     LO(GAUGE1)
        PLO     R8
        LDI     HI(GAUGE1)
        BR      gto4
gto3:   LDN     RA                      ; no: this one, emptied
        PHI     R9
        ADI     1
        STR     RA
        GHI     R9
        ADI     LO(GAUGE0)
        PLO     R8
        LDI     HI(GAUGE0)
gto4:   PHI     R8
        PARS
        P       IM_GROW
        P       8
        P       1
        LDN     R8
        PD
        GOPN    TOP_IMAGE
        PARS
        P       IM_GROW
        P       0
        GHI     R9
        PD
        P       TM_SET
        GOP     TOP_STAMP
        BR      gto1
gto9:   FRET

; gauge_mk: the falling mark at height D (signed; the line is 0).
        RFIT    41
gauge_mk:
        ADI     LO(GROWT+30)
        PLO     R8
        LDI     HI(GROWT)
        PHI     R8
        PARS
        P       SP_MARK
        P       IM_MARK
        P       7
        LDN     R8
        SMI     2
        PD
        P       TM_MASK
        GOP     TOP_SPRITE
        FRET
