; tms.inc -- the TMS9918A as FujiNet Golf uses it on the Coleco Adam and the
; ColecoVision: Graphics II, every cell its own eight pattern bytes and
; eight colour bytes (the name table counts 0-255 three times and is never
; written again), so any cell is a piece of the picture or a letter.
;
; The screen, 32 by 24 cells:
;   row 0        words (the hole, its par, the wind)
;   rows 1-17    the picture, 256 by 136
;   rows 18-23   words
; or 24 rows of words (the menus, the waiting room, the scorecard).

        defc    VDP_DATA = $BE
        defc    VDP_CTRL = $BF

; the VRAM
        defc    VR_PT    = $0000        ; patterns, three thirds of 2048
        defc    VR_NT    = $1800        ; names (768)
        defc    VR_SAT   = $1B00        ; sprite attributes (128)
        defc    VR_FREE1 = $1B80        ; ours to keep things in, to $1FFF (1152)
        defc    VR_CT    = $2000        ; colours, as the patterns
        defc    VR_SPT   = $3800        ; sprite patterns: 32 bytes an image
        defc    VR_FREE2 = $3A80        ; ours, to $3FFF (1408)

; the colours
        defc    C_BLACK   = 1
        defc    C_MGREEN  = 2
        defc    C_LGREEN  = 3
        defc    C_DBLUE   = 4
        defc    C_LBLUE   = 5
        defc    C_DRED    = 6
        defc    C_CYAN    = 7
        defc    C_MRED    = 8
        defc    C_LRED    = 9
        defc    C_DYELLOW = 10
        defc    C_LYELLOW = 11
        defc    C_DGREEN  = 12
        defc    C_MAGENTA = 13
        defc    C_GRAY    = 14
        defc    C_WHITE   = 15

; the picture
        defc    PIC_ROW0 = 1            ; its first row of cells
        defc    PIC_ROWS = 17
        defc    PIC_H    = 136
        defc    PIC_Y0   = 8            ; its first scan line
        defc    HUD_ROW1 = 18           ; the first row of words under it

; sprite images (VR_SPT + 32 * n; a sprite's name is 4 * n)
        defc    SI_BALL1  = 0           ; the ball, small to near
        defc    SI_BALL2  = 1
        defc    SI_BALL3  = 2
        defc    SI_SHADOW = 3
        defc    SI_AIM    = 4
        defc    SI_POLE   = 5           ; sixteen rows of the pin's pole
        defc    SI_GOLFER = 6           ; five poses, the top then the bottom of each
        defc    SI_FLAG   = 16          ; drawn for each scene: the flag,
        defc    SI_POLET  = 17          ; and the pole's top piece
        defc    SI_COUNT  = 18

; the sprites, the first on top when five meet on a line
        defc    SP_BALL   = 0
        defc    SP_GTOP   = 1
        defc    SP_GBOT   = 2
        defc    SP_FLAG   = 3
        defc    SP_AIM    = 4
        defc    SP_SHADOW = 5
        defc    SP_POLE   = 6           ; the pole's pieces, the top one first
        defc    SP_POLES  = 9
        defc    SP_COUNT  = 15

; the scene's header (src/proto.h SN_*)
        defc    SN_KIND  = 1
        defc    SCENE_HDR = 17
        defc    SK_MAP   = 2
        defc    ROW_REPEAT = $F0
