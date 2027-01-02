; equ.inc -- the PMD 85's memory and keys, as the game uses them.
;
;   0000H  the program, its tables and variables; they end under WORK
;   7300H  WORK: the picture decoder's pages (view.inc)
;   7D00H  the stack's room: it goes down from 8000H (the monitor's buffers
;          and stack were there: the game never goes back to it)
;   C000H  video RAM: 256 lines of 64 bytes, 48 shown. A byte is six dots,
;          bit 0 the leftmost; bits 6-7 are its attribute
VRAM    EQU     0C000H
WORK    EQU     7300H

K_NONE  EQU     0FFH            ; EVKEY: a key that went down (ASCII capitals,
K_ENT   EQU     0DH             ;  digits), or: EOL
K_ESC   EQU     1BH             ;  K0: leave
K_BACK  EQU     08H             ;  DEL, LEFT
