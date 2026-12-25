;
; hw.inc -- the chips and the graphics memory (golf.cfg; atari.h has the
; same for C).
;
.ifdef __ATARI7800__
; the 7800 (src/atari7800): the cartridge's POKEY, for snd.s; the rest of the
; machine is a78.inc's
AUDF1   = $0450
AUDC1   = $0451
AUDCTL  = $0458
.else
.ifdef __ATARI5200__
; the 5200 (src/atari5200, golf-a52.cfg): the same ANTIC, GTIA and POKEY at
; other addresses, the graphics in its 16K of RAM, the crt0's shadows in
; zero page where the OS's were
GTIA    = $C000
POKEY   = $E800
PMG     = $0800         ; PMBASE (single-line)
PICTURE = $1010         ; mode E, 136 lines of 40 bytes
PICT2   = $2000         ; line 102: the second LMS
TEXT    = $2550         ; a text screen, 24 x 40
HUD     = $2910         ; the picture's rows of words, 4 x 40
.else
GTIA    = $D000
POKEY   = $D200
PMG     = $9800         ; PMBASE (single-line)
PICTURE = $A010         ; mode E, 136 lines of 40 bytes
PICT2   = $B000         ; line 102: the second LMS
TEXT    = $B550         ; a text screen, 24 x 40
HUD     = $B910         ; the picture's rows of words, 4 x 40
.endif
ANTIC   = $D400
MISSILES = PMG + $0300
PLAYERS = PMG + $0400
PLINES  = 136
PSPLIT  = 102           ; the line PICT2 holds
PTOP    = 39            ; the picture's first scanline (players' line index)

HPOSP0  = GTIA + $00
HPOSM0  = GTIA + $04
SIZEP0  = GTIA + $08
SIZEM   = GTIA + $0C
GRAFM   = GTIA + $11
COLPM0  = GTIA + $12
COLPF0  = GTIA + $16
COLPF1  = GTIA + $17
COLPF2  = GTIA + $18
COLPF3  = GTIA + $19
COLBK   = GTIA + $1A
PRIOR   = GTIA + $1B
GRACTL  = GTIA + $1D
PAL     = GTIA + $14     ; (read) $0E on NTSC, $00 on PAL

DMACTL  = ANTIC + $00
DLISTL  = ANTIC + $02
PMBASE  = ANTIC + $07
CHBASE  = ANTIC + $09
WSYNC   = ANTIC + $0A
NMIEN   = ANTIC + $0E

AUDF1   = POKEY + $00
AUDC1   = POKEY + $01
AUDCTL  = POKEY + $08
SKCTL   = POKEY + $0F

.ifdef __ATARI5200__
; the crt0's (src/atari5200/crt0.s) vectors and zero-page shadows
VVBLKI  = $0202
VDSLST  = $0206
CRITIC  = $03
ATRACT  = $04
SDLSTL  = $05
SDMCTL  = $07
PCOLR0  = $08
COLOR0  = $0C
COLOR4  = $10
RTCLOK  = $02           ; (its low byte; $01 the high)
.else
VDSLST  = $0200
SDMCTL  = $022F
SDLSTL  = $0230
GPRIOR  = $026F
PCOLR0  = $02C0
COLOR0  = $02C4
COLOR4  = $02C8
CHBAS   = $02F4
ATRACT  = $004D
RTCLOK  = $0014
CRITIC  = $0042
KEYDEL  = $02F1
SSKCTL  = $0232
SETVBV  = $E45C
XITVBV  = $E462
SYSVBV  = $E45F
.endif
.endif
