; thing.inc -- page 5: what stands on the picture, by farcall (T_*): the
; ball, the pin, the golfer, the aim mark, the gauge, and the picture itself
; shown or not. The server's internal/o2 has the same in Go; the tables are
; made from it (gthings.inc, ggauge.inc, gtops.inc).
;
; The sprites' places go into SPRTAB, for the next vblank; their shapes
; straight into the VDC, which takes them with the display on.

    PAGE_HEAD
    db e_blank&0FFh             ; T_BLANK: the picture off
    db e_place&0FFh             ; T_PLACE: the scene's things set out
    db e_show&0FFh              ; T_SHOW: the picture on
    db e_rest&0FFh              ; T_REST: the golfer and the aim, a new STATE
    db e_aim&0FFh               ; T_AIM: the aim mark
    db e_gon&0FFh               ; T_GON: the gauge up, empty
    db e_goff&0FFh              ; T_GOFF: ...and away
    db e_gauge&0FFh             ; T_GAUGE: ...as high as it is
    db e_pose&0FFh              ; T_POSE: the golfer as POSE says
    db e_noaim&0FFh             ; T_NOAIM: the mark away, a shadow's shape
e_blank:
    jmp t_blank
e_place:
    jmp t_place
e_show:
    jmp t_show
e_rest:
    jmp t_rest
e_aim:
    jmp t_aim
e_gon:
    jmp t_gon
e_goff:
    jmp t_goff
e_gauge:
    jmp t_gauge
e_pose:
    jmp t_pose
e_noaim:
    jmp t_noaim

; state: A = byte A of the STATE's head. hdr: ...of the scene's header.
state:
    add a,#ST&0FFh
    FCALL st_get
    ret
hdr:
    add a,#VHDR&0FFh
    FCALL vh_get
    ret

; poke6: POKE at offset A of page $6 (the sprites'); r0 at its register.
; poke_go: ...at r2:A. Clobbers A, r0, r1, r2.
poke6:
    mov r2,#SPRTAB>>8
poke_go:
    FCALL poke_at
    mov r0,#FN_W_REGDATA
    ret

; t_blank: a scene is on its way into the tables: no picture, no sprites,
; one band, from the top to the words, until T_SHOW. Called just after the
; picture's last band, so that all of it is in before the vblank. Clobbers A,
; r0-r3.
t_blank:
    dis i
    mov a,#(VB_CTL+1)&0FFh
    call poke6
    mov a,#CTL_OFF
    movx @r0,a
    mov a,#(VB_BANDS+1)&0FFh
    call poke6
    mov a,#BANDEND&0FFh
    movx @r0,a
    mov r3,#(100h+1-L_END)&0FFh
    call first
    mov a,#BLANKCOL
    movx @r0,a
    en i
    mov a,#SPRTAB&0FFh
    call poke6
    mov r2,#4
tb_l:
    mov a,#SPR_OFF
    movx @r0,a
    clr a
    movx @r0,a
    movx @r0,a
    djnz r2,tb_l
    xset SHOWT
    xset PLACED
    xset HFLAGS                 ; (a shot still playing ends here)
    xset PDRAW
    xset DHOLD                  ; the decoder may go on
    ret

; t_show: the picture as the scene has it. Also just after the last band.
; Clobbers A, r0-r3.
t_show:
    dis i
    mov a,#(VB_CTL+1)&0FFh
    call poke6
    mov a,#CTL_PIC
    movx @r0,a
    mov a,#(VB_BANDS+1)&0FFh
    call poke6
    mov r1,#SCSTART
    movx a,@r1
    movx @r0,a
    xget SCARM
    mov r3,a
    call first
    mov r1,#SCCOL
    movx a,@r1
    movx @r0,a
    en i
    clr a
    xset SHOWT
    ret

; first: the counter's first load, r3 (on a PAL console one less), into
; BAND0; POKE is then at row 0's colours. Clobbers A, r0-r3.
first:
    mov a,#BAND0&0FFh
    call poke6
    mov r1,#MODE
    mov a,@r1
    jb7 fi_pal
    jmp fi_put
fi_pal:
    dec r3
fi_put:
    mov a,r3
    movx @r0,a
    ret

    if $ > 900h
    error "thing.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
; t_place: the scene is whole: its pin, the ball at rest and the golfer; the
; aim. Shown when the characters are in (SHOWT). Clobbers A, r0-r7.
t_place:
    mov a,#SN_KIND
    call hdr
    mov r3,#VF_WHOLE
    xrl a,#SK_PUTT
    jnz tp_1
    mov r3,#VF_WHOLE|VF_PUTT
tp_1:
    xrl a,#SK_PUTT!SK_MAP
    jnz tp_2
    mov r3,#VF_WHOLE|VF_MAP
tp_2:
    xget VFLAGS
    anl a,#VF_GUT
    orl a,r3
    movx @r0,a
    clr a
    xset POSE
    call pin
    xget VFLAGS
    jb2 tp_map                  ; VF_MAP
    mov a,#SN_BALLX+1           ; the ball, if it is in the picture
    call hdr
    jnz tp_noball
    mov a,#SN_BALLX
    call hdr
    mov r3,a
    mov a,#SN_BALLY
    call hdr
    mov r4,a
    mov r5,#2
    call ball
tp_x:
    call stand
    call t_aim
tp_go:
    xget SCSV
    xset PLACED
    mov a,#1
    xset SHOWT
    mov r1,#ODIRTY
    mov @r1,#OD_ALL
    ret
tp_noball:
    mov r5,#0
    call ball
    jmp tp_x
tp_map:                         ; ours, on the map
    call our_ball
    jmp tp_x

; ball: the ball at column r3, row r4, size r5 (0: none). Clobbers A,
; r0-r6.
ball:
    mov a,#SPRTAB&0FFh
    call poke6
    mov a,r5
    jz bl_off
    add a,#(BALLY-1)&0FFh
    movp a,@a
    add a,r4
    movx @r0,a
    mov a,r5
    add a,#(BALLX-1)&0FFh
    movp a,@a
    add a,r3
    movx @r0,a
    mov a,#A_WHITE
    movx @r0,a
    mov r0,#vdc_spr0_shape
    mov a,r5
    dec a
    rl a
    rl a
    rl a
    add a,#BALLSH&0FFh
; shape: a sprite's shape at r0 from offset A of this page. Clobbers A, r0,
; r1, r2.
shape:
    mov r1,a
    mov a,#P1_VDC
    outl p1,a
    mov r2,#8
sh_l:
    mov a,r1
    movp a,@a
    movx @r0,a
    inc r0
    inc r1
    djnz r2,sh_l
    mov a,#P1_MAIN
    outl p1,a
    ret
bl_off:
    mov a,#SPR_OFF
    movx @r0,a
    ret

; seat_ink: A = the golfer's attribute, seat A.
seat_ink:
    add a,#GOLFINK&0FFh
    movp a,@a
    ret

    include "gthings.inc"
    if $ > 0A00h
    error "thing.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
; pin: the scene's pin, or the map's: r4 rows high: a sprite is 16 lines, or
; 32 with its dots doubled: a nearer pin is no taller. Clobbers A, r0-r6.
pin:
    mov r4,#MAPPIN
    xget VFLAGS
    jb2 pn_map
    mov a,#SN_PINH
    call hdr
    mov r4,a
    jnz pn_map
    mov a,#(SPRTAB+6)&0FFh      ; none
    call poke6
    mov a,#SPR_OFF
    movx @r0,a
    ret
pn_map:
    mov r5,#A_RED
    mov a,r4
    add a,#100h-17
    jc pn_big
    mov a,r4                    ; dots of two rows: (r4 + 1) / 2 of them
    inc a
    clr c
    rrc a
    jmp pn_dots
pn_big:
    mov r5,#A_RED|4             ; ...of four: (r4 + 2) / 4
    mov a,r4
    add a,#2
    rr a
    rr a
    anl a,#3Fh
pn_dots:
    mov r3,a                    ; 3 to 8 of them
    add a,#100h-3
    jc pn_3
    mov r3,#3
pn_3:
    mov a,r3
    add a,#100h-9
    jnc pn_8
    mov r3,#8
pn_8:
    mov a,r3                    ; its top: the foot less those
    rl a
    mov r6,a
    mov a,r5
    jb2 pn_x2
    jmp pn_y
pn_x2:
    mov a,r6
    rl a
    mov r6,a
pn_y:
    mov a,#SN_PINY
    call hdr
    add a,#Y_PIC+1
    cpl a
    add a,r6
    cpl a
    mov r6,a
    mov a,#SN_PINX
    call hdr
    add a,#X_PIC
    mov r4,a
    mov a,#(SPRTAB+6)&0FFh
    call poke6
    mov a,r6
    movx @r0,a
    mov a,r4
    movx @r0,a
    mov a,r5
    movx @r0,a
    mov a,#PINBITS&0FFh         ; its shape is the vblank's to write (the
    call poke6                  ; arrow has the same sprite)
    mov r2,#0
pn_l:                           ; dot r2 of the pole: the flag's, the pole's,
    mov a,r2                    ; none
    cpl a
    add a,r3
    mov r6,#0
    jnc pn_put                  ; r2 >= r3
    mov r6,#1
    mov a,r3
    add a,#100h-5
    jc pn_flag
    mov a,r2                    ; a small one's is two dots high
    add a,#100h-2
    jc pn_put
    mov r6,#0Fh
    jmp pn_put
pn_flag:
    mov a,r2
    add a,#100h-3
    jc pn_put
    mov a,r2
    add a,#flag&0FFh
    movp a,@a
    mov r6,a
pn_put:
    mov a,r6
    movx @r0,a
    inc r2
    mov a,r2
    jb3 pn_x
    jmp pn_l
pn_x:
    ret
flag:   db 7, 1Fh, 7

; stand: the golfer at his ball, in his seat's colour, as POSE says; in a
; view only. Clobbers A, r0-r5.
stand:
    xget VFLAGS
    anl a,#VF_MAP|VF_PUTT
    jnz sd_off
    mov a,#SN_BALLX+1
    call hdr
    jnz sd_off
    mov a,#SN_BALLY
    call hdr
    add a,#Y_PIC-30&0FFh
    mov r3,a
    mov a,#SN_BALLX
    call hdr
    add a,#(X_PIC-18)&0FFh
    mov r4,a
    mov a,#O_SUBJECT
    call state
    anl a,#7
    call seat_ink
    mov r5,a
    mov a,#(SPRTAB+9)&0FFh
    call poke6
    mov a,r3
    movx @r0,a
    mov a,r4
    movx @r0,a
    mov a,r5
    movx @r0,a
    jmp t_pose
sd_off:
    mov a,#(SPRTAB+9)&0FFh
    call poke6
    mov a,#SPR_OFF
    movx @r0,a
    ret

    if $ > 0B00h
    error "thing.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
    include "gtops.inc"
gtop:                           ; A = 256 - the line the gauge's top is on, at
    movp a,@a                   ; A rows
    ret
gmark:                          ; A = the mark's Y, A = GAUGELOW + its rows
    add a,#GMARK&0FFh
    movp a,@a
    ret
    if (GTOP&0FFh)<>0
    error "thing.inc: GTOP is not at its page's start"
    endif
    if $ > 0C00h
    error "thing.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
; t_gauge: the gauge as high as BARK says, its mark at its top, or (PM_DOWN)
; where it has fallen to. Clobbers A, r0-r6.
t_gauge:
    xget BARK                   ; a row and a half a step
    mov r4,a
    clr c
    rrc a
    add a,r4
    mov r4,a                    ; the gauge's rows
    add a,#GAUGELOW
    mov r3,a                    ; ...the mark's, from the gauge's foot
    xget PMODE
    xrl a,#PM_UP
    jz tg_mark
    xget BARK                   ; sixtieths past the line: FALLT - BARK
    cpl a
    inc a
    mov r3,a
    xget FALLT
    add a,r3
    jb7 tg_over
    mov r3,a                    ; past: under it, at most GAUGELOW
    clr c
    rrc a
    add a,r3
    mov r3,a
    add a,#100h-GAUGELOW-1
    jnc tg_low
    mov r3,#GAUGELOW
tg_low:
    mov a,r3
    cpl a
    add a,#GAUGELOW+1
    mov r3,a
    jmp tg_mark
tg_over:
    cpl a
    inc a
    mov r3,a
    clr c
    rrc a
    add a,r3
    add a,#GAUGELOW
    mov r3,a
tg_mark:
    mov a,r3
    call gmark
    mov r3,a
    mov a,#(SPRTAB+3)&0FFh
    call poke6
    mov a,r3
    movx @r0,a
    mov a,r4
    call gtop
    mov r5,a
    mov r2,#GAUGE>>8            ; the greens: the singles after the blue one
    mov a,#(GAUGE+4)&0FFh
    call poke_go
    mov r3,#GGREEN&0FFh
    mov r6,#3
gs_l:                           ; a green: its foot, X, pointer and control
    mov a,r3                    ; filled, then as its dash: Y, pointer,
    movp a,@a                   ; control
    mov r1,a                    ; the line under it
    add a,r5
    jnc gs_dash                 ; the top is under it
    jz gs_dash
    mov r2,a                    ; so many lines of it are filled: at most 14
    add a,#256-14
    jnc gs_part
    mov r2,#14
gs_part:
    mov a,r2
    cpl a
    inc a
    add a,r1
    movx @r0,a                  ; Y: the foot less those
    mov a,#(X_PIC+4)
    movx @r0,a
    mov a,r3
    inc a
    movp a,@a
    movx @r0,a
    mov a,r3
    add a,#2
    movp a,@a
    movx @r0,a
    jmp gs_next
gs_dash:
    mov a,r3
    add a,#3
    movp a,@a
    movx @r0,a
    mov a,#(X_PIC+4)
    movx @r0,a
    mov a,r3
    add a,#4
    movp a,@a
    movx @r0,a
    mov a,r3
    add a,#5
    movp a,@a
    movx @r0,a
gs_next:
    mov a,r3
    add a,#6
    mov r3,a
    djnz r6,gs_l
; od_gauge: the gauge's characters are to be written. Clobbers A, r1.
od_gauge:
    mov r1,#ODIRTY
    mov a,@r1
    orl a,#OD_GAUGE
    mov @r1,a
    ret

    include "ggauge.inc"
gempty:
    movp a,@a
    ret
    if $ > 0D00h
    error "thing.inc: page $C has run out"
    endif

; ===========================================================================
    org 0D00h
; t_aim: the aim mark: ours while we aim, else where the one who aims has
; it; nobody aims, or a shot has been played here: none. (The gauge's mark
; is the same sprite.) Clobbers A, r0-r5.
t_aim:
    xget PMODE
    add a,#100h-PM_UP
    jc ta_x
    xget VFLAGS
    jb2 ta_none                 ; VF_MAP
    xget HFLAGS
    anl a,#HF_PLAY|HF_SWUNG
    jnz ta_none
    mov a,#O_SUBJECT
    call state
    jb7 ta_none
    xget PMODE
    jnz ta_ours
    mov a,#O_SUB
    call state
    xrl a,#SS_AIM
    jnz ta_none
    mov a,#O_AIMX
    call state
    mov r3,a
    mov a,#O_AIMX+1
    call state
    jmp ta_put
ta_ours:
    xget AIML
    mov r3,a
    xget AIMH
ta_put:
    rrc a                       ; quarter pixels: / 4
    xch a,r3
    rrc a
    xch a,r3
    rrc a
    mov a,r3
    rrc a
    add a,#X_PIC-2
    mov r3,a
    mov a,#SN_AIMROW            ; it points down at its row
    call hdr
    add a,#100h-5
    jc ta_y
    clr a
ta_y:
    add a,#Y_PIC
    mov r4,a
    call mark_at
    mov a,#0
    jmp mark_sh
ta_none:
    mov a,#(SPRTAB+3)&0FFh
    call poke6
    mov a,#SPR_OFF
    movx @r0,a
ta_x:
    ret

; t_noaim: the mark away, and a ball's shadow its shape from now.
t_noaim:
    call ta_none
    mov a,#16
; mark_sh: the mark's shape: 0 the aim's, 8 the gauge's, 16 a shadow.
; Clobbers A, r0-r2.
mark_sh:
    mov r0,#vdc_spr1_shape
    add a,#MARKSH&0FFh
    jmp shape
; mark_at: the mark's sprite at line r4, X r3, white.
mark_at:
    mov a,#(SPRTAB+3)&0FFh
    call poke6
    mov a,r4
    movx @r0,a
    mov a,r3
    movx @r0,a
    mov a,#A_WHITE
    movx @r0,a
    ret

; t_pose: the golfer's shape. Clobbers A, r0-r2.
t_pose:
    xget POSE
    rl a
    rl a
    rl a
    add a,#GOLFSH&0FFh
    mov r0,#vdc_spr3_shape
    jmp shape

; t_rest: a new STATE: whose shot it is may have changed, and where the aim
; is. Clobbers A, r0-r7.
t_rest:
    xget HFLAGS
    anl a,#HF_PLAY|HF_SWUNG
    jnz ta_x
    xget VFLAGS
    jb2 tr_map
    xget PMODE
    add a,#100h-PM_UP
    jc ta_x
    clr a
    xset POSE
    call stand
    jmp t_aim
tr_map:
    jmp our_ball

    if $ > 0E00h
    error "thing.inc: page $D has run out"
    endif

; ===========================================================================
    org 0E00h
; t_gon: the gauge, empty: the grid's first column off where it stands, its
; five characters, its mark. Clobbers A, r0-r5.
t_gon:
    xorb VFLAGS,VF_GUT
    mov r5,#(~GUTTERB)&0FFh
    call gutter
    mov r2,#GAUGE>>8
    mov a,#GAUGE&0FFh
    call poke_go
    mov r2,#4*NGAUGE
    mov r1,#GEMPTY&0FFh
to_l:
    mov a,r1
    call gempty
    movx @r0,a
    inc r1
    djnz r2,to_l
    mov a,#GAUGELOW
    call gmark
    mov r4,a
    mov r3,#X_GMARK
    call mark_at
    mov a,#8
    call mark_sh
    jmp od_gauge

; t_goff: the gauge away, if it is up: the column on again, the mark off.
; Clobbers A, r0-r5.
t_goff:
    xget VFLAGS
    jb4 tf_on                   ; VF_GUT
    ret
tf_on:
    anl a,#(~VF_GUT)&0FFh
    movx @r0,a
    mov r5,#0FFh
    call gutter
    mov r2,#GAUGE>>8
    mov a,#GAUGE&0FFh
    call poke_go
    mov r2,#4*NGAUGE
    mov a,#SPR_OFF
tf_l:
    movx @r0,a
    djnz r2,tf_l
    call ta_none
    jmp od_gauge

; gutter: the grid's first column, in row 0's columns and each load's, as the
; scene had it, less the bits r5 has not. Clobbers A, r0-r4.
gutter:
    mov r3,#GUT
    mov r2,#GRID0>>8
    mov r4,#GRID0&0FFh
gt_l:
    mov r0,#SCG                 ; all of them?
    movx a,@r0
    xrl a,r3
    jz gt_x
    mov a,r4
    FCALL poke_at
    mov a,r3
    mov r0,a
    movx a,@r0
    anl a,r5
    mov r0,#FN_W_REGDATA
    movx @r0,a
    mov a,r3
    xrl a,#GUT
    jz gt_1
    mov a,r4                    ; the next load's
    add a,#COLS
    mov r4,a
    jmp gt_n
gt_1:
    mov r2,#LOADS>>8
    mov r4,#LOADS&0FFh
gt_n:
    inc r3
    jmp gt_l
gt_x:
    ret

; our_ball: the map's ball: ours, if we have a seat. Clobbers A, r0-r7.
our_ball:
    mov a,#O_SEAT
    call state
    mov r3,a
    jb7 ob_no                   ; (NO_SEAT)
    add a,#SEATFL&0FFh
    FCALL vh_get
    anl a,#SF_USED
    jz ob_no
    mov a,r3
    rl a
    add a,#MAPXY&0FFh
    mov r4,a
    FCALL vh_get
    mov r3,a
    mov a,r4
    inc a
    FCALL vh_get
    mov r4,a
    mov r5,#2
    jmp ball
ob_no:
    mov r5,#0
    jmp ball

    if $ > 0F00h
    error "thing.inc: page $E has run out"
    endif

    PAGE_TAIL
