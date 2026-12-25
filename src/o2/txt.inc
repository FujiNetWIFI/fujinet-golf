; txt.inc -- page 8: the text screens' display, by farcall (X_*): seven rows
; of sixteen letters down the whole screen, for the rooms, the waiting room,
; the settings and the scorecard.
;
; They are the four quads again, set down seven times (as the words under the
; picture are, twice), 14 lines of letters and 18 to write the next row in.
; The rows live in page $5 in place of the picture's characters, with their
; own writer (over.a48), and the bands' and the vblank's code is turned to it
; by the bytes of txtpat; picpat turns it back. While that is done the
; interrupts are off and the screen is empty, about half a frame.
;
; A screen's page makes a row in LINEBUF (put.inc) and has X_ROW set it down.

    include "row.inc"

    PAGE_HEAD
    db e_on&0FFh                ; X_ON: a text screen, r5: which (TX_*)
    db e_off&0FFh               ; X_OFF: the picture's display again, empty
    db e_row&0FFh               ; X_ROW: LINEBUF is row r5
    db e_in&0FFh                ; X_IN: a frame's input (inpoll.inc)
    db e_sync&0FFh              ; X_SYNC: to the frame's last band
    db e_mark&0FFh              ; X_MARK: the ball at X r3, line r5
e_on:
    jmp x_on
e_off:
    jmp x_off
e_row:
    jmp x_row
e_in:
    jmp in_poll
e_sync:
    jmp frame_sync
e_mark:
    jmp x_mark

; x_on: from the picture (from another text screen: only its number changes).
; Clobbers A, r0-r5.
x_on:
    xget TXTM
    mov r4,a
    mov a,r5
    movx @r0,a
    mov a,r4
    jz xo_new
    ret
xo_new:
    call dark
    mov a,#P1_VDC               ; what no frame writes: the singles off, the
    outl p1,a                   ; quads' places across
    mov r0,#vdc_char0
    mov r2,#NVIEW+NGAUGE
xo_s:
    mov a,#SPR_OFF
    movx @r0,a
    mov a,r0
    add a,#4
    mov r0,a
    djnz r2,xo_s
    mov r0,#vdc_quad0+1
    mov r1,#qx&0FFh
    mov r2,#4
xo_q:
    mov a,r1
    movp a,@a
    movx @r0,a
    inc r1
    mov a,r0
    add a,#10h
    mov r0,a
    djnz r2,xo_q
    mov a,#P1_MAIN
    outl p1,a
    mov r2,#5                   ; page $5: the writer,
    clr a
    FCALL poke_at
    mov r1,#OVER&0FFh
    mov r2,#OVERLEN
    call copy
    mov r3,#TXROWS              ; ...the rows, of spaces
    mov r5,#(G_SPACE*8-Y_PIC/2)&0FFh
    mov r4,#I_WHITE
xo_r:
    mov r2,#WCOLS
xo_c:
    mov a,r5
    movx @r0,a
    mov a,r4
    movx @r0,a
    djnz r2,xo_c
    mov a,r5
    add a,#100h-TXPITCH/2
    mov r5,a
    jc xo_n
    mov r4,#I_WHITE|1           ; (the pointer's bit 8)
xo_n:
    djnz r3,xo_r
    mov r2,#BANDS>>8            ; the bands
    mov a,#BANDS&0FFh
    FCALL poke_at
    mov r0,#FN_W_REGDATA
    mov r3,#2*TXROW
xo_b:
    mov a,r3                    ; the last: no more of them
    xrl a,#TXROWS*TXROW
    jz xo_b1
    mov a,#100h-TXPITCH
xo_b1:
    movx @r0,a
    mov a,#BLANKCOL
    movx @r0,a
    mov a,r3
    movx @r0,a
    clr a
    movx @r0,a
    mov a,r3
    add a,#TXROW
    mov r3,a
    jnz xo_b
    mov r3,#(100h+1-L_TX)&0FFh
    mov r4,#txtpat&0FFh
    call hooks
    mov r1,#ODIRTY
    mov @r1,#0
    jmp light

qx: db X_WORDS, X_WORDS+8, X_WORDS+64, X_WORDS+72

    if (Y_PIC<>TXROW-8)||(TXPITCH<>TXROW)||((TXROWS+1)*TXROW<>100h)
    error "txt.inc: over.a48's rows"
    endif
    if $ > 900h
    error "txt.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
; x_off: the picture's display, with nothing in it (thing.inc t_blank's), if
; a text screen is up. Clobbers A, r0-r5.
x_off:
    xget TXTM
    jnz xf_go
    ret
xf_go:
    clr a
    movx @r0,a
    call dark
    mov r2,#5                   ; page $5: no characters,
    clr a
    FCALL poke_at
    mov r2,#FIX5AT
    mov r0,#FN_W_REGDATA
    mov a,#SPR_OFF
xf_o:
    movx @r0,a
    djnz r2,xf_o
    mov r1,#FIX5&0FFh           ; ...and its own code
    mov r2,#100h-FIX5AT
    call copy9
    mov r3,#(100h+1-L_END)&0FFh
    mov r4,#picpat&0FFh
    call hooks
; light: the interrupts again, the bands' from the next vblank on. Clobbers
; A, r0-r2.
light:
    mov a,#P1_VDC               ; (a vblank that waits would come now, in the
    outl p1,a                   ; middle of a frame: dropped)
    mov r0,#vdc_status
    movx a,@r0
    mov a,#P1_MAIN
    outl p1,a
    mov r1,#FRAMES
    mov a,@r1
    mov r2,a
    en i
li_l:
    mov a,@r1
    xrl a,r2
    jz li_l
    en tcnti
    ret

; dark: the interrupts off, the screen empty. Clobbers A, r0.
dark:
    dis i
    dis tcnti
    mov a,#P1_VDC
    outl p1,a
    mov r0,#vdc_control
    clr a
    movx @r0,a
    mov r0,#vdc_color
    mov a,#BLANKCOL
    movx @r0,a
    mov a,#P1_MAIN
    outl p1,a
    ret

; hooks: the bytes of the interrupts' code that pick a display, from the
; table at offset r4 of this page (a page, an offset, a byte; a 0 ends it);
; BAND0's first load, r3; the sprites off. Clobbers A, r0-r5.
hooks:
    mov a,r4
    movp a,@a
    jz hk_x
    mov r2,a
    inc r4
    mov a,r4
    movp a,@a
    FCALL poke_at
    inc r4
    mov a,r4
    movp a,@a
    mov r0,#FN_W_REGDATA
    movx @r0,a
    inc r4
    jmp hooks
hk_x:
    mov r2,#BAND0>>8
    mov a,#BAND0&0FFh
    FCALL poke_at
    mov r1,#MODE                ; (a PAL console's counter is a line ahead)
    mov a,@r1
    jb7 hk_pal
    jmp hk_put
hk_pal:
    dec r3
hk_put:
    mov r0,#FN_W_REGDATA
    mov a,r3
    movx @r0,a
    mov a,#BLANKCOL
    movx @r0,a
    mov r2,#SPRTAB>>8
    mov a,#SPRTAB&0FFh
    FCALL poke_at
    mov r0,#FN_W_REGDATA
    mov r2,#4
hk_s:
    mov a,#SPR_OFF
    movx @r0,a
    movx @r0,a
    movx @r0,a
    djnz r2,hk_s
    ret

TXBAND  equ tx_band&0FFh        ; (bytes of code, not of a jump table)
QUADWR  equ quad_write&0FFh
txtpat:
    db VB_QUAD>>8, (VB_QUAD+1)&0FFh, TXROW
    db VB_QUAD>>8, (VB_QUAD+3)&0FFh, 0 ; (tx_quads)
    db VB_CTL>>8, (VB_CTL+1)&0FFh, CTL_FG
    db VB_BANDS>>8, (VB_BANDS+1)&0FFh, BANDS&0FFh
    db ti_quads>>8, (ti_quads+1)&0FFh, 0
    db TI_ROW>>8, TI_ROW&0FFh, (tx_band>>8)<<5|4 ; JMP
    db TI_ROW>>8, (TI_ROW+1)&0FFh, TXBAND
    db 0
picpat:
    db VB_QUAD>>8, (VB_QUAD+1)&0FFh, QUADS&0FFh
    db VB_QUAD>>8, (VB_QUAD+3)&0FFh, QUADWR
    db VB_CTL>>8, (VB_CTL+1)&0FFh, CTL_OFF
    db VB_BANDS>>8, (VB_BANDS+1)&0FFh, BANDEND&0FFh
    db ti_quads>>8, (ti_quads+1)&0FFh, QUADWR
    db TI_ROW>>8, TI_ROW&0FFh, 27h ; CLR A
    db TI_ROW>>8, (TI_ROW+1)&0FFh, 91h ; MOVX @R1,A
    db 0

    if $ > 0A00h
    error "txt.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
; copy, copy9: r2 bytes from offset r1 of this page to POKE; r0 is left at
; its register. Clobbers A, r0-r2.
copy:
copy9:
    mov r0,#FN_W_REGDATA
cy_l:
    mov a,r1
    movp a,@a
    movx @r0,a
    inc r1
    djnz r2,cy_l
    ret
    include "over.inc"          ; OVER, OVERLEN (build.sh)
    include "fix5.inc"          ; FIX5, from FIX5AT on (build.sh)

    if $ > 0B00h
    error "txt.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; x_row: LINEBUF is row r5: every other letter a quad, as pointer and control
; (words.inc lb_out has the same). Clobbers A, r0-r7.
x_row:
    mov a,r5
    swap a                      ; half its line, back from 256
    add a,#Y_PIC/2
    cpl a
    inc a
    mov r7,a
    mov a,r5
    inc a
    swap a
    rl a
    mov r2,#5
    FCALL poke_at
    mov r3,#0                   ; the quad
xr_q:
    mov a,r3
    add a,#xcols&0FFh
    movp a,@a
    mov r1,a
    mov r4,#4
xr_l:
    movx a,@r1                  ; pointer: the glyph times 8 less half the
    rl a                        ; line, 9 bits: the last in control bit 0
    rl a
    mov r6,a                    ; (bits 0, 1: the ink)
    rl a
    mov r2,a
    anl a,#1                    ; bit 5 of the glyph
    mov r0,a
    mov a,r2
    anl a,#0F8h
    add a,r7
    jc xr_1
    xch a,r0
    xrl a,#1
    xch a,r0
xr_1:
    mov r2,a
    mov a,r0
    xch a,r2                    ; (r2: bit 8)
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov a,r6
    anl a,#3
    add a,#INKS
    mov r0,a
    movx a,@r0
    orl a,r2
    mov r0,#FN_W_REGDATA
    movx @r0,a
    inc r1
    inc r1
    djnz r4,xr_l
    inc r3
    mov a,r3
    jb2 xr_x
    jmp xr_q
xr_x:
    ret
xcols:  db LINEBUF, LINEBUF+1, LINEBUF+8, LINEBUF+9

; x_mark: a golf ball beside a row, at X r3, line r5 (SPR_OFF: none).
; Clobbers A, r0-r2.
x_mark:
    mov r2,#SPRTAB>>8
    mov a,#SPRTAB&0FFh
    FCALL poke_at
    mov r0,#FN_W_REGDATA
    mov a,r5
    movx @r0,a
    mov a,r3
    movx @r0,a
    mov a,#A_WHITE
    movx @r0,a
    mov a,#P1_VDC
    outl p1,a
    mov r0,#vdc_spr0_shape
    mov r1,#mkshape&0FFh
    mov r2,#8
xm_l:
    mov a,r1
    movp a,@a
    movx @r0,a
    inc r0
    inc r1
    djnz r2,xm_l
    mov a,#P1_MAIN
    outl p1,a
    ret
mkshape: db 0, 0, 0Eh, 1Fh, 1Fh, 1Fh, 0Eh, 0

    if $ > 0C00h
    error "txt.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
    include "inpoll.inc"
    include "input.inc"
    if $ > 0D00h
    error "txt.inc: page $C has run out"
    endif

    PAGE_TAIL
