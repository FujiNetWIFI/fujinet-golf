; plyr.inc -- page 7: a shot, by farcall (P_*): the segment in SCRIPT, played
; a frame of it a frame (src/play.c's script_frame). The numbers are the
; server's, in this screen's own pixels, rows and frames.
;
; A step works out where the ball is; P_DRAW, just after the next picture,
; puts it there: place and shape then show together.

    PAGE_HEAD
    db e_start&0FFh             ; P_START: a segment is whole: begin
    db e_pstep&0FFh             ; P_STEP: DFRM frames of it
    db e_draw&0FFh              ; P_DRAW: PDRAW's things onto the picture
    db e_auto&0FFh              ; P_AUTO: how hard a rig's shot is
e_start:
    jmp p_start
e_pstep:
    jmp p_step
e_draw:
    jmp p_draw
e_auto:
    jmp p_auto

; p_start: HFLAGS says it plays; the ball stays where it rests until the
; script moves it. Clobbers A, r0.
p_start:
    clr a
    xset PNFLY
    xset PNWAIT
    xset PSWING
    xset PDRAW
    xorb HFLAGS,HF_PLAY|HF_SWUNG
; seg_go: a segment begins. Unless it is the script's last it is told as done
; at once: the next comes in behind the player, and the ball does not stop
; between the two. Clobbers A, r0, r1.
seg_go:
    clr a
    xset PPC
    mov r1,#H_SEG
    xget SEGFL
    jb1 sg_put                  ; (the last)
    clr a
    xset SEGLEN
    xorb TXF,TX_DONE
    mov r1,#H_SOFT
sg_put:
    mov a,r1
    xset DHOLD
    ret

; p_step: DFRM frames, at most four. Clobbers A, r0-r7.
p_step:
    xget DFRM
    mov r5,a
    add a,#100h-5
    jnc ps_l
    mov r5,#4
ps_l:
    call step
    xget HFLAGS
    jb0 ps_n
    ret
ps_n:
    djnz r5,ps_l
    ret

; step: a frame of the script. Clobbers A, r0-r4, r6, r7.
step:
    xget PSWING
    jz sp_fly
    dec a
    movx @r0,a
    jz sp_done
    xrl a,#SWING_T/2
    jnz sp_ret
    mov a,#3                    ; half way: through the ball
    jmp pose
sp_done:
    mov a,#4                    ; the finish
pose:
    xset POSE
    xorb PDRAW,PD_POSE
sp_ret:
    ret
sp_fly:
    xget PNFLY
    jz sp_wait
    dec a
    movx @r0,a
    jmp fly
sp_wait:
    xget PNWAIT
    jz sp_ops
    dec a
    movx @r0,a
    ret
sp_ops:                         ; the next ops, until one takes a frame
    call op
    add a,#ops&0FFh
    jmpp @a
ops:    db o_end&0FFh, o_set&0FFh, o_fly&0FFh, o_size&0FFh
        db o_sound&0FFh, o_wait&0FFh, o_swing&0FFh, o_end&0FFh

o_set:                          ; x 0:8:8, y 8.8, the shadow's y 8.8
    mov r3,#PXF
    mov r4,#2
    call opn
    call opb                    ; (the picture is under 256 pixels wide)
    mov r3,#PYF
    mov r4,#4
    call opn
    call ball_due
    jmp sp_ops
o_fly:                          ; frames, three speeds
    call opb
    dec a
    xset PNFLY
    mov r3,#PVX
    mov r4,#6
    call opn
    jmp fly
o_size:
    call opb
    xset PSIZE
    call ball_due
    jmp sp_ops
o_sound:
    call opb
    xrl a,#SND_ROLL             ; (it would only cut what sounds)
    jz sp_ops
    xrl a,#SND_ROLL
    xset SNDQ
    jmp sp_ops
o_wait:
    call opb
    dec a
    xset PNWAIT
    ret
o_swing:
    mov a,#SWING_T
    xset PSWING
    mov a,#2
    jmp pose
o_end:                          ; a segment's end: the next, if it is whole
    xget DHOLD
    jb2 oe_on                   ; H_SOFT
    xorb TXF,TX_DONE            ; the script's: it is told
    jmp oe_x
oe_on:
    jb1 oe_next                 ; H_SEG
oe_x:
    clr a                       ; ...the link goes on
    xset DHOLD
    xget HFLAGS
    anl a,#(~HF_PLAY)&0FFh
    movx @r0,a
    ret
oe_next:
    call seg_go
    jmp sp_ops

ball_due:
    xorb PDRAW,PD_BALL
    ret

    if $ > 900h
    error "plyr.inc: page $8 has run out"
    endif
    if (PNWAIT<>PNFLY+1)||(PNFLY<>PVX+6)||(PYF<>PXF+2)||(PSF<>PYF+2)
    error "plyr.inc: ram.inc's order has changed"
    endif

; ===========================================================================
    org 0900h
; p_draw: what PDRAW says: the ball and its shadow into SPRTAB (first: the
; vblank is near), then the shapes. Clobbers A, r0-r7.
p_draw:
    xget PDRAW
    mov r7,a
    clr a
    movx @r0,a
    mov a,r7
    jb0 pd_ball
    jmp pd_pose
pd_ball:
    mov r3,#SPR_OFF             ; the ball: r3 its Y, r4 X
    mov r5,#0
    xget PSIZE
    mov r6,a
    anl a,#3
    jz pd_b1
    dec a
    mov r5,a
    add a,#BALLX&0FFh
    movp a,@a
    mov r4,a
    xget PXL
    add a,r4
    mov r4,a
    mov a,r5
    add a,#BALLY&0FFh
    movp a,@a
    mov r3,a
    xget PYL
    add a,r3
    mov r3,a
pd_b1:
    mov r2,#SPRTAB>>8
    mov a,#SPRTAB&0FFh
    FCALL poke_at
    mov r1,#SPR_OFF             ; the shadow's Y
    mov a,r6
    jb7 pd_b2
    xget PSL
    add a,#Y_PIC
    mov r1,a
pd_b2:
    xget PXL                    ; ...its X
    add a,#X_PIC-1
    mov r2,a
    mov r0,#FN_W_REGDATA
    dis i
    mov a,r3
    movx @r0,a
    mov a,r4
    movx @r0,a
    mov a,#A_WHITE
    movx @r0,a
    mov a,r1
    movx @r0,a
    mov a,r2
    movx @r0,a
    mov a,#A_GREY
    movx @r0,a
    en i
    mov a,r3
    xrl a,#SPR_OFF
    jz pd_pose                  ; (no ball, no shape)
    mov a,r5
    rl a
    rl a
    rl a
    add a,#BALLSH&0FFh
    mov r0,#vdc_spr0_shape
    call shape
pd_pose:
    mov a,r7
    jb1 pd_p1
    ret
pd_p1:
    xget POSE
    rl a
    rl a
    rl a
    add a,#GOLFSH&0FFh
    mov r0,#vdc_spr3_shape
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

    include "gthings.inc"
    if $ > 0A00h
    error "plyr.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
; p_auto: the rigs' shots: the caddie's club along the caddie's line, as hard
; as the distance asks: LEVEL, SNAP. Clobbers A, r0-r7.
p_auto:
    mov a,#O_DIST+1
    call state
    jnz hu_full
    mov a,#O_DIST
    call state
    mov r2,a                    ; r2: how far; r3: the whole of the gauge
    xget CLUB
    xrl a,#PUTTER
    jnz hu_club
    inc r2
    inc r2
    mov a,#O_PUTT_FT
    call state
    mov r3,a
    jmp hu_1
hu_club:
    xget CLUB
    add a,#CLUBYD&0FFh
    movp a,@a
    mov r3,a
hu_1:
    mov a,r2
    cpl a
    add a,r3
    jnc hu_full                 ; r2 >= r3
    mov r4,#0                   ; 100 times r2, over r3
    mov r5,#0
    mov r6,#100
hu_m:
    mov a,r4
    add a,r2
    mov r4,a
    jnc hu_m1
    inc r5
hu_m1:
    djnz r6,hu_m
hu_d:
    mov a,r3
    cpl a
    inc a
    add a,r4
    mov r7,a
    mov a,r5
    addc a,#0FFh
    jnc hu_q
    mov r5,a
    mov a,r7
    mov r4,a
    inc r6
    jmp hu_d
hu_q:
    mov a,r6
    add a,#100h-4
    jc hu_put
    mov r6,#4
hu_put:
    mov a,r6
    jmp hu_go
hu_full:
    mov a,#100
hu_go:
    xset LEVEL
    clr a
    xset SNAP
    ret

; state: A = byte A of the STATE's head.
state:
    add a,#ST&0FFh
    FCALL st_get
    ret
    include "gyards.inc"

; opb: A = the script's next byte (past the segment: 0). op: ...an op, at
; most 7. opn: r4 of them to external RAM from r3. Clobber A, r0, r1.
op:
    call opb
    mov r1,a
    add a,#100h-7
    jc op_bad
    mov a,r1
    ret
op_bad:
    mov a,#7
    ret
opb:
    xget PPC
    add a,#100h-SCRLEN
    jc opb_0
    movx a,@r0
    mov r1,a
    inc a
    movx @r0,a
    mov a,r1
    add a,#SCRIPT&0FFh
    FCALL st_get
    ret
opb_0:
    clr a
    ret
opn:
    call opb
    xch a,r3
    mov r0,a
    xch a,r3
    movx @r0,a
    inc r3
    djnz r4,opn
    ret

; fly: the ball a frame on: three places, each its speed. Clobbers A, r0,
; r1, r3, r4.
fly:
    mov r0,#PXF
    mov r1,#PVX
    mov r4,#3
fl_l:
    movx a,@r1
    mov r3,a
    inc r1
    movx a,@r0
    add a,r3
    movx @r0,a
    inc r0
    movx a,@r1                  ; (the carry stays)
    mov r3,a
    inc r1
    movx a,@r0
    addc a,r3
    movx @r0,a
    inc r0
    djnz r4,fl_l
    jmp ball_due

    if $ > 0B00h
    error "plyr.inc: page $A has run out"
    endif

    PAGE_TAIL
