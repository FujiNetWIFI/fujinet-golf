; vbl.inc -- the fixed half's page $6: the vblank, the sprites.

    org 600h
SPRTAB:                         ; the sprites: Y, X, attribute (the ball, the
    db 12 dup (0)               ; mark, the pin, the golfer)
PINBITS:                        ; the pin's shape: the arrow has the same
    db 8 dup (0)                ; sprite further down
BAND0:                          ; the counter's first load, and row 0's
    db (100h+1-L_END)&0FFh,BLANKCOL ; colours (no picture: thing.inc t_blank)
GRID0:                          ; ...and its grid's columns
    db COLS dup (0)
ARROW:                          ; the arrow: Y, X, attribute, its shape
    db SPR_OFF,0,0
    db 8 dup (0)

; vbl_isr: once a frame, from line 242: everything the top of the picture
; needs, by line 24. Then the bands (band.inc) take over.
vbl_isr:
    sel rb1
    mov r7,a
    in a,p1
    mov r6,a
    mov a,#P1_VDC
    outl p1,a
    mov r0,#vdc_status
    movx a,@r0                  ; reading the status drops the IRQ
    mov r0,#vdc_control
    clr a
    movx @r0,a                  ; objects and grid off: the registers open
    mov r1,#SNDCNT
    mov a,@r1
    jz vb_q
    call snd_vbl
vb_q:
    mov r1,#FRAMES
    inc @r1
    mov r1,#BAND0&0FFh
    mov a,r1
    movp a,@a
    mov t,a
    inc r1
    mov a,r1
    movp a,@a
    mov r0,#vdc_color
    movx @r0,a
    inc r1
    mov r0,#vdc_gridv0
    mov r2,#COLS/2
    call copy_pairs
VB_QUAD:                        ; (a text screen: its first row, tx_quads)
    mov r1,#QUADS&0FFh
    call quad_write
    call spr_write
    mov r1,#ODIRTY              ; the singles, a group a frame
    mov a,@r1
    jz vb_on
    jb0 vb_view
    anl a,#(~OD_GAUGE)&0FFh
    mov @r1,a
    mov r1,#GAUGE&0FFh
    mov r0,#vdc_char0+4*NVIEW
    mov r2,#2*NGAUGE
    jmp vb_sing
vb_view:
    anl a,#(~OD_VIEW)&0FFh
    mov @r1,a
    mov r1,#SINGLES&0FFh
    mov r0,#vdc_char0
    mov r2,#2*NVIEW
vb_sing:
    call sing_write
vb_on:
    mov r0,#vdc_color           ; as the bands want them
    mov r1,#vdc_control
VB_CTL:
    mov a,#CTL_OFF              ; (poked: CTL_PIC when there is a picture)
    movx @r1,a
VB_BANDS:
    mov r5,#BANDEND&0FFh        ; (...and the first band's place)
    jmp ti_next                 ; its bytes, and out

; spr_write: the four sprites' registers and the pin's shape. Clobbers A,
; r0-r2.
spr_write:
    mov r1,#SPRTAB&0FFh
    mov r0,#vdc_spr0_ctrl
    mov r2,#4
sw_l:
    rept 3
    mov a,r1
    movp a,@a
    movx @r0,a
    inc r0
    inc r1
    endm
    inc r0
    djnz r2,sw_l
    mov r0,#vdc_spr2_shape      ; (r1 at PINBITS)
    mov r2,#4
; copy_pairs: r2 pairs of bytes from offset r1 of this page into the VDC's
; from r0. 16 cycles a pair. Clobbers A, r0-r2.
copy_pairs:
    rept 2
    mov a,r1
    movp a,@a
    movx @r0,a
    inc r0
    inc r1
    endm
    djnz r2,copy_pairs
    ret

; arrow_on: the pin's sprite becomes the arrow. Clobbers A, r0-r2.
arrow_on:
    mov r1,#ARROW&0FFh
    mov r0,#vdc_spr2_ctrl
    rept 3
    mov a,r1
    movp a,@a
    movx @r0,a
    inc r0
    inc r1
    endm
    mov r0,#vdc_spr2_shape
    mov r2,#4
    jmp copy_pairs

; vh_get: A = byte A of this page (by FCALL).
vh_get:
    movp a,@a
    ret
VHDR:                           ; the scene's header (proto.h SN_*; a text
                                ; screen: the scorecard's end)
    db SCENE_HDR dup (0)
SEATFL:                         ; the seats' flags (SF_*)
    db SEATS dup (0)
TALK:                           ; the commentary (CS_TEXT's row 0), NUL padded
    db TEXT_MIN dup (0)
MAPXY:                          ; their balls on the map: column, row (a text
                                ; screen: the courses' numbers, or the scores)
    db 2*SEATS dup (0)
    if SCENE_HDR<CARD_LEN-SCRLEN
    error "vbl.inc: the scorecard's end has no room"
    endif

    if $ > 700h
    error "page $6 has left the page"
    endif
