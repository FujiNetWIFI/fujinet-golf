; hole.inc -- page 4: a hole (src/play.c): whose shot it is, the aim mark and
; the club, the swing gauge, the shot's flight, and the words. The program
; stays here for as long as a hole is played; what draws and what talks are
; farcalls.
;
; The gauge is Mean 18's kind: the button starts it rising, the button again
; takes the power where it is (past 100 is an overswing), then a mark falls
; back to the line at its foot and a third press on the line hits the ball
; straight: early hooks it, late slices it. It is timed in sixtieths of a
; second (a PAL frame is one and a fifth): it rises a row and a half in each,
; so its height is a count of sixtieths (BARK).
;
; A pass is a frame: just after the picture's last band, what must be in
; before the vblank (a scene's picture off or on, the ball in flight), or
; else the keyboard and the stick; then the vblank; then everything else.

KTOP    equ 66                  ; the gauge's sixtieths to its top (99 rows)
LATEMAX equ 20                  ; the mark is at the gauge's foot: it is a hit
TESTHK  equ HTAB             ; (a rig pokes it: the shots are played for us)

    PAGE_HEAD
    db e_hole&0FFh              ; E_HOLE: we have sat down: play
e_hole:                         ; nothing of a hole yet
    mov r0,#STCH
    mov r2,#SNDQ-STCH
    clr a
he_l:
    movx @r0,a
    inc r0
    djnz r2,he_l
    mov a,#0FFh
    xset TURNKEY
    xset SHOTKEY
    mov a,#HD_ROW0|HD_ROW1
    xset HUDD
    FARC PG_TEXT,X_OFF
    call frame_sync
    FARC PG_THNG,T_BLANK

; ---- a pass ----
h_loop:
    call frame_sync
    xget DHOLD                  ; 1. before the vblank
    jb0 hl_blank                ; H_BLANK
    xget SHOWT
    jnz hl_show
    xget HFLAGS
    jb0 hl_draw                 ; HF_PLAY
    xget PDRAW
    jnz hl_draw
    xget PMODE
    add a,#100h-PM_UP
    jc hl_stick                 ; (the gauge: the button alone)
    call in_read
    jmp hl_vb
hl_blank:
    call no_input
    FARC PG_THNG,T_BLANK
    jmp hl_vb
hl_show:
    call no_input
    mov r1,#ODIRTY              ; its characters are all written
    mov a,@r1
    jnz hl_vb
    FARC PG_THNG,T_SHOW
    jmp hl_vb
hl_draw:
    call no_input
    FARC PG_PLYR,P_DRAW
    jmp hl_vb
hl_stick:
    mov a,#K_NONE
    xset KEY
    call joy_poll
hl_vb:                          ; 2. the vblank, and the frames since the last
    xget SEENF
    mov r2,a
    mov r1,#FRAMES
hl_w:
    mov a,@r1
    xrl a,r2
    jz hl_w
    mov a,@r1
    mov r3,a
    movx @r0,a
    mov a,r2
    cpl a
    add a,r3
    inc a
    mov r3,a
    xset DFRM
    call sixtieths
    jmp h_shot                  ; 3. the shot
hl_words:
    call h_words                ; 4. the words due, a row a pass
    jz hl_nwords
    dec a
    mov r7,#PG_WORD
    FCALL farcall
hl_nwords:
    jmp hl_net                  ; 5. the link

; hp_placed: a new scene is set out. Our view turned: the line is its middle
; again.
hp_placed:
    xget HFLAGS
    anl a,#(~HF_SWUNG)&0FFh
    movx @r0,a
    clr a
    xset WAITSV
    xorb HUDD,HD_ROW0|HD_ROW1
    xget PMODE
    jz hp_x
    xrl a,#PM_SENT
    jz hp_x
    mov a,#PM_AIM
    movx @r0,a
    mov a,#SN_AIMX
    call hdr
    xset AIML
    mov a,#SN_AIMX+1
    call hdr
    xset AIMH
    FARC PG_THNG,T_AIM
hp_x:
    jmp hl_words

; h_keys: M: the hole from above, and back; CLEAR: back from there, else out of
; the room; S: the scorecard. On to hx_keyed.
h_keys:
    xget VFLAGS
    anl a,#VF_MAP
    mov r3,a
    xget KEY
    xrl a,#K_S
    jz hk_card
    xrl a,#K_S!K_M
    jz hk_map
    xrl a,#K_M!K_CLR
    jnz hk_x
    mov a,r3
    jnz hk_map
    jmp h_out
hk_map:
    mov r2,#SK_MAP
    mov a,r3
    jz hk_go
    mov r2,#SK_VIEW
hk_go:
    mov a,#ACT_VIEW
    call h_act
hk_x:
    jmp hx_keyed
hk_card:
    jmp h_card

    if $ > 900h
    error "hole.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
hl_net:
    FARC PG_NET,N_STEP
    xget NEVT
    anl a,#EV_LOST
    jnz h_lost
    mov r1,#DLEFT               ; a READ's bytes: decoded, unless the decoder
    mov a,@r1                   ; waits for us
    jz hl_nd
    FARC PG_DEC,D_STEP
hl_nd:
    xget NEVT
    jb1 h_error                 ; EV_ERROR
    jb0 hl_state                ; EV_STATE
    jmp h_loop
hl_state:
    clr a                       ; (O_PHASE) the hole is over, or the round?
    call state
    dec a
    jnz hl_over
    call h_state
    jz hl_lp
    dec a
    mov r7,#PG_THNG
    FCALL farcall
hl_lp:
    jmp h_loop
hl_over:
    jmp h_over
h_lost:
h_error:
    GOTO PG_TITL,E_LOST

; no_input: a pass that does not look at the stick: nothing was pressed.
; Clobbers A, r0.
no_input:
    mov a,#K_NONE
    xset KEY
    clr a
    xset JOYEV
    ret

; sixtieths: DSIX = those in r3 frames (at most 6). Clobbers A, r0, r3.
sixtieths:
    mov r1,#MODE
    mov a,@r1
    jb7 sx_pal
    jmp sx_cap
sx_pal:                         ; six in five frames
    xget PALT
    add a,r3
    movx @r0,a
    add a,#100h-5
    jnc sx_cap
    movx @r0,a
    inc r3
sx_cap:
    mov a,r3
    add a,#100h-7
    jnc sx_put
    mov r3,#6
sx_put:
    mov a,r3
    xset DSIX
    ret

; h_words: A = 1 + the row of words to write now (W_ROW0, W_ROW1), 0: none.
; The message's time, too. Clobbers r0, r1.
h_words:
    xget MSGT
    jz hw_1
    dec a
    movx @r0,a
    jnz hw_1
    xorb HUDD,HD_ROW1
hw_1:
    xget HUDD
    jz hw_x
    jb0 hw_0
    clr a
    movx @r0,a
    mov a,#1+W_ROW1
hw_x:
    ret
hw_0:
    anl a,#(~HD_ROW0)&0FFh
    movx @r0,a
    mov a,#1+W_ROW0
    ret

; h_act: action A with argument r2 is due; nothing here until another scene
; comes. Clobbers A, r0.
h_act:
    xset AACT
    inc r0                      ; AARG1
    mov a,r2
    movx @r0,a
    inc r0                      ; AARG2
    clr a
    movx @r0,a
    xorb TXF,TX_ACT
    xget SCSV
    xset WAITSV
    mov a,#UI_TICK
    jmp cue

    include "inpoll.inc"

; state: A = byte A of the STATE's head. hdr: ...of the scene's header.
; Clobber nothing else.
state:
    add a,#ST&0FFh
    FCALL st_get
    ret
hdr:
    add a,#VHDR&0FFh
    FCALL vh_get
    ret

; ours: A = 0 if the shot is ours. Clobbers r2.
ours:
    mov a,#O_SEAT
    call state
    jb7 ou_no                   ; (NO_SEAT)
    mov r2,a
    mov a,#O_SUBJECT
    call state
    xrl a,r2
ou_no:
    ret

h_card:
    GOTO PG_CARD,E_PEEK
h_out:
    GOTO PG_TITL,E_LEAVE

    if $ > 0A00h
    error "hole.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
; h_state: a STATE is whole: what it means here. A turn is a seat's stroke on
; a hole: a new one of ours starts our aim. A = 1 + the page's entry that
; draws what it changed (T_REST, T_PLACE), 0: nothing. Clobbers A, r0-r4.
h_state:
    xget STCH
    mov r1,a
    clr a
    movx @r0,a
    mov a,r1
    anl a,#HD_ROW0|HD_ROW1
    mov r2,a
    xget HUDD
    orl a,r2
    movx @r0,a
    mov a,r1
    jb2 hs_msg                  ; HD_MSG
    jmp hs_turn
hs_msg:                         ; (or the commentary: n_tend says HD_MSG too)
    xorb HUDD,HD_ROW1
    mov a,#O_MSG
    call state
    jnz hs_show
    mov a,#(TALK-VHDR)
    call hdr
    jz hs_turn
hs_show:
    mov a,#MSGSHOW
    xset MSGT
hs_turn:
    mov a,#O_SUBJECT            ; the turn: seat, stroke, hole
    call state
    swap a
    mov r3,a
    mov a,#O_STROKE
    call state
    add a,r3
    mov r3,a
    mov a,#O_HOLE
    call state
    rr a
    rr a
    anl a,#0C0h
    add a,r3
    mov r3,a
    call ours
    jnz hs_not
    mov a,#O_SUB
    call state
    xrl a,#SS_AIM
    jnz hs_not
    xget PMODE                  ; ours to aim: a new turn?
    jz hs_new
    xrl a,#PM_SENT
    jnz hs_draw
hs_new:
    xget HFLAGS
    jb0 hs_draw                 ; (HF_PLAY)
    xget DHOLD
    anl a,#H_SEG
    jnz hs_draw
    xget SHOTKEY
    xrl a,r3
    jz hs_draw
    mov a,r3
    movx @r0,a
    call h_begin
    jmp hs_draw
hs_not:                         ; not ours, or not to aim: the clock, or the
    xget PMODE                  ; hole ended
    jz hs_draw
    xrl a,#PM_SENT
    jnz hs_idle
    mov a,#O_SUB
    call state
    xrl a,#SS_FLY
    jz hs_draw
hs_idle:
    clr a
    xset PMODE
    xorb HUDD,HD_ROW1
hs_draw:
    mov r4,#T_REST+1
    xget HFLAGS
    jb0 hs_no                   ; HF_PLAY
    xget TURNKEY
    xrl a,r3
    jz hs_same
    mov a,r3                    ; the next turn from the same spot has no new
    movx @r0,a                  ; scene: this one's things again, if a shot
    xget HFLAGS                 ; has moved them
    jb1 hs_swung
    jmp hs_same
hs_swung:
    anl a,#(~HF_SWUNG)&0FFh
    movx @r0,a
    mov r4,#T_PLACE+1
hs_same:
    mov a,#O_SV                 ; (a new scene brings its own)
    call state
    mov r1,a
    xget PLACED
    jz hs_no
    xrl a,r1
    jnz hs_no
    mov a,r4
    ret
hs_no:
    clr a
    ret

; h_begin: our shot: the caddie's club and line to begin with. Clobbers A,
; r0, r1.
h_begin:
    mov a,#UI_TURN
    call cue
    mov a,#PM_AIM
    xset PMODE
    mov a,#O_CLUB
    call state
    xset CLUB
    mov a,#O_AIMX
    call state
    xset AIML
    mov a,#O_AIMX+1
    call state
    xset AIMH
    clr a
    xset AIMT
    xset HELD
    xset EDGET
    xset LEVEL
    xorb HUDD,HD_ROW1
    ret

; h_over: the STATE's phase is another's: its screen.
h_over:
    clr a                       ; (O_PHASE)
    call state
    jnz ho_card
    GOTO PG_WAIT,E_WAIT
ho_card:
    GOTO PG_CARD,E_CARD
    if (O_PHASE<>0)||(PH_WAIT<>0)||(PH_PLAY<>1)
    error "hole.inc: the phases"
    endif

    if $ > 0B00h
    error "hole.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; h_shot: the script, if one plays or waits; a new scene set out; else our
; aim or our swing; on to hl_words. Clobbers A, r0-r7. (Not a call: the
; stack has no room for one more.)
h_shot:
    xget VFLAGS
    jb1 hx_place                ; VF_NEW
    xget HFLAGS
    jb0 hx_play                 ; HF_PLAY
    xget DHOLD
    anl a,#H_SEG
    jz hx_mode
    xget PLACED                 ; a segment waits: once its scene shows
    jz hx_x
    xget SHOWT
    jnz hx_x
    FARC PG_PLYR,P_START
    xget SEGNO                  ; (in mid-flight nothing is left of the aim)
    jnz hx_play
    xset PMODE
    xset MSGT
    xorb HUDD,HD_ROW1
    FARC PG_THNG,T_GOFF
    FARC PG_THNG,T_NOAIM
hx_play:
    FARC PG_PLYR,P_STEP
hx_x:
    jmp hl_words
hx_place:
    FARC PG_THNG,T_PLACE
    jmp hp_placed
hx_mode:
    xget PMODE
    add a,#100h-PM_UP
    jc hx_ours
    jmp h_keys
hx_keyed:
    xget VFLAGS                 ; no swing: a gauge that is still up goes
    jb4 hx_goff                 ; VF_GUT
    xget PMODE
    jnz hx_ready
    jmp hl_words
hx_goff:
    FARC PG_THNG,T_GOFF
    FARC PG_THNG,T_REST
    jmp hl_words
hx_ours:
    xget PMODE
    xrl a,#PM_SENT
    jnz hx_ready
    call h_sent
    jmp hl_words
hx_ready:                       ; the view we aim in is here
    xget PLACED
    jz hx_x
    mov r2,a
    mov a,#O_SV
    call state
    xrl a,r2
    jnz hx_x
    xget WAITSV
    xrl a,r2
    jz hx_x
    xget VFLAGS
    jb2 hx_x                    ; VF_MAP
    xget PMODE
    xrl a,#PM_AIM
    jnz hx_bar
    mov a,#TESTHK&0FFh
    call tab_get
    jnz hx_auto
    call h_aim                  ; A: what it wants drawn
    jz hx_x
    mov r7,#PG_THNG
    FCALL farcall
    jmp hl_words
hx_auto:                        ; (the rigs' shots)
    FARC PG_PLYR,P_AUTO
    call h_swing
    jmp hl_words
hx_bar:
    call h_bar
    jz hx_x
    dec a
    jz hx_g
    FARC PG_THNG,T_GOFF         ; it fell back: no swing
    FARC PG_THNG,T_REST
    jmp hl_words
hx_g:
    FARC PG_THNG,T_GAUGE
    xget PDRAW
    jz hx_x
    clr a
    movx @r0,a
    FARC PG_THNG,T_POSE
    jmp hl_words

    if $ > 0C00h
    error "hole.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
; h_aim: a pass of our aim: the mark, the view's turn, the club, the swing's
; beginning. A = the page's entry that draws what changed (T_AIM, T_GON), 0:
; nothing did. Clobbers A, r0-r7.
h_aim:
    call aim_told
    xget JOYEV
    jb4 ha_fire
    jb0 ha_up
    jb1 ha_down
    xget JOY                    ; to a side: a pixel at a press; held, it runs
    anl a,#J_LEFT|J_RIGHT
    jz ha_still
    mov r3,a
    xinc HELD
    jnz ha_h1
    dec a
    movx @r0,a
ha_h1:
    dec a
    jz ha_step
    add a,#100h-AIM_FIRST
    jc ha_step
    jmp ha_none
ha_step:
    mov a,r3
    jmp h_step
ha_still:
    xset HELD
    xset EDGET
ha_none:
    clr a
    ret

ha_up:                          ; the club: up a longer one
    xget CLUB
    jz ha_none
    dec a
    jmp ha_club
ha_down:
    xget CLUB
    xrl a,#PUTTER
    jz ha_none
    movx a,@r0
    inc a
ha_club:
    movx @r0,a
    xorb TXF,TX_CLUB
    xorb HUDD,HD_ROW1
    mov a,#UI_TICK
    call cue
    jmp ha_none

ha_fire:                        ; the swing begins
    mov a,#UI_SELECT
    call cue
    mov a,#PM_UP
    xset PMODE
    clr a
    xset BARK
    xset BDIR
    xset LEVEL
    xorb HUDD,HD_ROW1
    mov a,#T_GON
    ret

; h_step: the mark a step to the side A (J_LEFT, J_RIGHT); at its end for
; EDGE_HOLD passes, the view turns.
h_step:
    jb3 sp_right
    xget AIML                   ; aim - AIM_STEP, if that is not under AIMLO
    add a,#100h-AIM_STEP
    mov r4,a
    xget AIMH
    addc a,#0FFh
    mov r5,a
    jnc sp_edgel
    mov a,#SN_AIMLO
    call hdr2
    mov a,r2                    ; aim - lo: a borrow: under it
    cpl a
    add a,r4
    mov a,r3
    cpl a
    addc a,r5
    jc sp_put
    mov a,r2                    ; (aim - lo - 1 >= 0 is a carry too few)
    xrl a,r4
    jnz sp_edgel
    mov a,r3
    xrl a,r5
    jz sp_put
sp_edgel:
    mov r2,#0
    jmp sp_edge
sp_right:
    xget AIML
    add a,#AIM_STEP
    mov r4,a
    xget AIMH
    addc a,#0
    mov r5,a
    mov a,#SN_AIMHI
    call hdr2
    mov a,r4                    ; hi - aim - 1: a carry: under it
    cpl a
    add a,r2
    mov a,r5
    cpl a
    addc a,r3
    jc sp_put
    mov a,r2
    xrl a,r4
    jnz sp_edger
    mov a,r3
    xrl a,r5
    jz sp_put
sp_edger:
    mov r2,#1
sp_edge:
    xinc EDGET
    add a,#100h-EDGE_HOLD-1
    jnc sp_none
    xget VFLAGS
    jb3 sp_none                 ; (VF_PUTT: a green's view has one side)
    clr a
    xset EDGET
    mov a,#ACT_TURN
    call h_act
sp_none:
    clr a
    ret
sp_put:
    mov a,r4
    xset AIML
    mov a,r5
    xset AIMH
    clr a
    xset EDGET
    xget AIMT
    jnz sp_draw
    mov a,#AIM_TELL
    movx @r0,a
sp_draw:
    mov a,#T_AIM
    ret

; aim_told: the others see the mark move, a while after it has. Clobbers A,
; r0.
aim_told:
    xget AIMT
    jz at_x
    dec a
    movx @r0,a
    jnz at_x
    xorb TXF,TX_AIM
at_x:
    ret

    if $ > 0D00h
    error "hole.inc: page $C has run out"
    endif

; ===========================================================================
    org 0D00h
; hdr2: r3:r2 = the header's two bytes at A. Clobbers A.
hdr2:
    mov r2,a
    call hdr
    xch a,r2
    inc a
    call hdr
    mov r3,a
    ret

; h_bar: a pass of the gauge. A: 1: it, or its mark, has moved; 2: it is over
; without a swing; 0: neither. Clobbers A, r0-r6.
h_bar:
    xget DSIX
    mov r3,a
    xget PMODE
    xrl a,#PM_UP
    jnz hb_down
hb_l:
    xget BDIR
    jnz hb_fall
    xinc BARK                   ; rising, to its top
    xrl a,#KTOP
    jnz hb_n
    mov a,#1
    xset BDIR
    jmp hb_n
hb_fall:
    xget BARK                   ; ...and back
    dec a
    jz hb_over
    movx @r0,a
hb_n:
    djnz r3,hb_l
    call rows
    call power
    mov r4,a
    xget LEVEL
    xrl a,r4
    jz hb_pose
    mov a,r4
    movx @r0,a
    xorb HUDD,HD_ROW1
hb_pose:
    mov r4,#0                   ; the golfer goes back with it
    call rows
    add a,#100h-POSE1-1
    jnc hb_p
    inc r4
    call rows
    add a,#100h-POSE2-1
    jnc hb_p
    inc r4
hb_p:
    xget POSE
    xrl a,r4
    jz hb_btn
    mov a,r4
    movx @r0,a
    mov a,#1
    xset PDRAW
hb_btn:
    xget JOYEV
    jb4 hb_take
hb_1:
    mov a,#1
    ret
hb_take:                        ; the power is taken; the mark falls as fast
    mov a,#UI_SELECT
    call cue
    mov a,#PM_DOWN
    xset PMODE
    clr a
    xset FALLT
    xget LEVEL
    jnz hb_1
    inc a
    movx @r0,a
    xorb HUDD,HD_ROW1
    jmp hb_1
hb_over:
    mov a,#PM_AIM
    xset PMODE
    clr a
    xset POSE
    xset HELD
    xset EDGET
    xset LEVEL
    xorb HUDD,HD_ROW1
    mov a,#2
    ret

hb_down:                        ; the mark: past the line by FALLT - BARK
    xget FALLT
    add a,r3
    movx @r0,a
    mov r3,a
    xget BARK
    cpl a
    inc a
    add a,r3
    mov r3,a                    ; (-66 to 26)
    xget JOYEV
    jb4 hb_hit
    mov a,r3
    jb7 hb_1
    add a,#100h-LATEMAX
    jnc hb_1
hb_hit:                         ; the hit: the mistake: at most SNAP_LATE
    mov a,r3
    jb7 hb_early
    add a,#100h-SNAP_LATE-1
    jnc hb_snap
    mov r3,#SNAP_LATE
    jmp hb_snap
hb_early:
    add a,#SNAP_LATE
    jc hb_snap
    mov r3,#(100h-SNAP_LATE)&0FFh
hb_snap:
    mov r2,#UI_GO               ; (right on the line)
    mov a,r3
    jz hb_cue
    dec r2                      ; UI_SELECT
hb_cue:
    mov a,r2
    call cue
    mov a,r3                    ; twelve times it
    add a,r3
    add a,r3
    rl a
    rl a
    anl a,#0FCh
    xset SNAP
; h_swing: the swing is told: the club, the aim, the power, the mistake.
; Clobbers A, r0. A = 1.
h_swing:
    mov a,#PM_SENT
    xset PMODE
    clr a
    xset HELD
    mov r0,#TXF                 ; (the swing says these)
    movx a,@r0
    anl a,#(~(TX_AIM|TX_CLUB))&0FFh
    orl a,#TX_SWING
    movx @r0,a
    xorb HUDD,HD_ROW1
    mov a,#1
    ret

; rows: A = the gauge's rows, one and a half a step. Clobbers r0, r5.
rows:
    xget BARK
    mov r5,a
    clr c
    rrc a
    add a,r5
    ret

    if $ > 0E00h
    error "hole.inc: page $D has run out"
    endif
    if LATEMAX*3/2<>GAUGELOW
    error "hole.inc: LATEMAX"
    endif

; ===========================================================================
    org 0E00h
HTAB:
    db 0                        ; TESTHK
tab_get:
    movp a,@a
    ret
; power: A = the power a gauge A rows high is: its height squared.
power:
    add a,#POWER&0FFh
    movp a,@a
    ret
    include "gpower.inc"
; cue: sound A (UI_*). Clobbers r0.
cue:
    xset SNDQ
    ret

; h_sent: the swing is told and no flight has come: after four seconds, if
; it is still ours to aim, it was lost: again. Clobbers A, r0, r2.
h_sent:
    xinc HELD
    xrl a,#SENT_WAIT
    jnz hn_x
    movx @r0,a
    call ours
    jnz hn_x
    mov a,#O_SUB
    call state
    xrl a,#SS_AIM
    jnz hn_x
    clr a                       ; (the gauge goes, and the STATE begins it)
    xset PMODE
    mov a,#0FFh
    xset SHOTKEY
    xorb RHOLD,80h
    mov a,#RESYNC_STATE
    xset RFLAG
hn_x:
    ret

    include "input.inc"
    if $ > 0F00h
    error "hole.inc: page $E has run out"
    endif

    PAGE_TAIL
