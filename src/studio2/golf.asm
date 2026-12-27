; ---------------------------------------------------------------------------
; golf.asm -- FujiNet Golf for the RCA Studio II, over FujiNet.
;
; CDP1802 assembly on the FujiNet cartridge's protocol 2 (fujinet-firmware
; pico/studio2): the cart composes the 64x128 picture from a background,
; 16 sprites and 96 images; the 1802 runs the game and the link and sends
; it small drawing operations (hotspot reads). FujiBarrage's src/studio2 is
; the runtime and the link's transactions; the game is src/*.c's.
;
; THE PICTURE. The server draws the hole for 64 by 96 dots and says which
; of its edges count (docs/PROTOCOL.md, CAP_EDGE); view.inc turns a scene
; into 32 images the cart keeps, a band of 24 lines a pass, so the gauge and
; the scorecard can be taken off it again without asking.
;
; MEMORY. The runtime at $0400-$07FB ("FUJI" at $07FC); the code at
; $0C00-$9FFF, never in $x000-$x3FF (RFIT/DFIT); the cart's RAM, image
; pages written by POKE, at $A400, $B400 and $C400 (ram.inc). Console RAM
; ($0800-$09FF): the ledger (ram.inc) and the stack.
;
; REGISTERS. R0 DMA, R1 the ISR, R2 the stack (X = 2), R3 the PC, R4-R6
; SCRT (FCALL/FRET), R7 FJMP, R8-R9 scratch, RA.1 = $08 (GETV/PUTV), RB a
; pointer into the cart's RAM (read only), RC scratch, RD.0 the beep (ISR)
; and RD.1 SCRT's, RE the frame count (ISR), RF the hotspots (macros only).
;
; RULES (tools/s2): no 3-cycle opcode ($C0-$CF) and no IDL (checkrom), a
; short branch stays on its page (RFIT, fitcheck), RF only read with LDN,
; nothing stored through a cart pointer (checkrom), a value in D not lost
; to a pointer load (checkldr).
; ---------------------------------------------------------------------------
        CPU     1802
        INCLUDE "fujinet.inc"
        INCLUDE "s2macro.inc"
        INCLUDE "macros.inc"
        INCLUDE "flags.inc"
        INCLUDE "proto.inc"
        INCLUDE "equ.inc"
        INCLUDE "ram.inc"

; ---- the runtime: $0400-$07FB ----------------------------------------------------
        ORG     0400H
        INCLUDE "s2call.inc"
        INCLUDE "calls.inc"
        INCLUDE "fujilib.inc"
RT_SEGEND:
        SEGEND  FN_CLAIM
        S2CLAIM

; ---- the code: $0C00-$0FFF, then $x400-$xFFF up to $9FFF --------------------------
        ORG     0C00H
        INCLUDE "main.inc"
        INCLUDE "input.inc"
        INCLUDE "ui.inc"
        INCLUDE "cat.inc"
        INCLUDE "net.inc"
        INCLUDE "view.inc"
        INCLUDE "script.inc"
        INCLUDE "play.inc"
        INCLUDE "room.inc"
        IF      TEST = 0                ; (a TEST build: at $C600, below)
        INCLUDE "card.inc"
        ENDIF
        INCLUDE "boot.inc"
        INCLUDE "sound.inc"
CODE_SEGEND:                            ; (data from here: no page rules)
        INCLUDE "gfx.inc"
        IF      LO(PATPG) <> 0
        ERROR   "PATPG is not on a page's start (view.inc reads it by its low byte)"
        ENDIF
        INCLUDE "snd.inc"
        DFIT    64
        INCLUDE "config.inc"
        IF      TEST
        INCLUDE "scenes.inc"
        ENDIF
DATA_SEGEND:
        SEGEND  0A000H

        IF      TEST                    ; (the rest of the rigs' scenes)
        ORG     0D400H
        INCLUDE "scenes2.inc"
        SEGEND  0E000H
        ORG     0C600H                  ; (no room for these below; SCRIPT
        INCLUDE "card.inc"              ;  ends at $C600)
        INCLUDE "test.inc"
TEST_SEGEND:
        SEGEND  0D000H
        ENDIF

; ---- the cart's RAM: image pages the client writes (ram.inc) -----------------------
        ORG     CRAM1
        REPT    CRAM1E-CRAM1
        DB      0
        ENDM
        ORG     CRAM2
        REPT    CRAM2E-CRAM2
        DB      0
        ENDM
        ORG     CRAM3
        REPT    CRAM3E-CRAM3
        DB      0
        ENDM
