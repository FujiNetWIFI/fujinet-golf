; wait.inc -- page 11: the waiting room (src/room.c): who is here, and the
; course. The host's button starts the round, his stick opens the settings
; (sets.inc).
;
;   ROOM ROOM1
;   SIO SPRINGS          (or 18 HOLES PAR 72)
;   THOM    BOT 1        two seats a row, the ball beside our own
;   ...
;   BUTTON: PLAY         (or STICK: SET-UP; WAIT FOR THE HOST)

    include "row.inc"

    PAGE_HEAD
    db e_wait&0FFh              ; E_WAIT: the phase is PH_WAIT
    db e_back&0FFh              ; E_BACK: from the settings
e_wait:
    mov r5,#TX_WAIT
    call tx_vars
    mov a,#SCRIPT&0FFh          ; no course yet (the title's tune was there)
    call w_zero
    mov a,#(SCRIPT+O_CHOLES-O_CNAME)&0FFh
    call w_zero
    call tx_state               ; the names and the course: all of it again
    jmp w_enter
e_back:
    mov r5,#TX_WAIT
    call tx_vars
w_enter:
    call w_mine
w_loop:
    jmp tx_pass
tx_went:
    jb2 w_lost                  ; EV_LOST
    jb1 w_lost                  ; EV_ERROR
    jb0 w_state                 ; EV_STATE
w_in:
    xget KEY
    xrl a,#K_CLR
    jz w_leave
    call host
    jnz w_rows
    xget KEY
    xrl a,#K_ENT
    jz w_start
    xget JOYEV
    jb4 w_start                 ; J_FIRE
    jnz w_sets
w_rows:                         ; two rows say two things in turn
    mov r1,#FRAMES
    mov a,@r1
    anl a,#80h
    mov r2,a
    xget HELPT
    xrl a,r2
    jz w_next
    mov a,r2
    movx @r0,a
    xorb ROWD,1<<1|1<<(TXROWS-1)
w_next:
    call tx_next
    inc a
    jz w_loop
    call w_row
    call tx_row
    jmp w_loop
w_start:
    mov a,#UI_GO
    xset SNDQ
    mov r2,#ACT_START
    call act
    jmp w_rows
w_sets:
    GOTO PG_SETS,E_SETS
w_lost:
    GOTO PG_TITL,E_LOST
w_leave:
    GOTO PG_TITL,E_LEAVE
w_state:
    mov a,#O_PHASE
    call state
    jnz w_go
    call tx_new
    call w_mine
    jmp w_in
w_go:                           ; the round has begun: where the balls are is
    dec a                       ; not known here
    jnz w_card
    call tx_state
    GOTO PG_HOLE,E_HOLE
w_card:
    GOTO PG_CARD,E_CARD
w_zero:                         ; byte A of page $7 is 0. Clobbers A, r0-r2.
    mov r2,#SCRIPT>>8
    FCALL poke_at
    clr a
    FCALL poke_b
    ret

    if $ > 900h
    error "wait.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
    include "put.inc"
    if $ > 0A00h
    error "wait.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
    include "pass.inc"

    if $ > 0B00h
    error "wait.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; w_row: row RROW of the waiting room in LINEBUF. Clobbers A, r0-r7.
w_row:
    call clear
    xget RROW
    jnz wr_1
    mov a,#I_TAN                ; the room
    xset INKS
    mov r2,#s_room&0FFh
    call str
    mov r2,#ROOM&0FFh
wr_id:
    mov a,r2
    FCALL p4_get
    jz wr_x
    call letter
    call put
    inc r2
    mov a,r2
    xrl a,#(ROOM+ROOM_LEN)&0FFh
    jnz wr_id
wr_x:
    ret
wr_1:
    dec a
    jz wr_crs
    xrl a,#TXROWS-2
    jz wr_help
    xrl a,#TXROWS-2
    dec a
    jmp w_names
wr_crs:                         ; the course, its holes and its par
    mov a,#I_WHITE
    xset INKS
    xget HELPT
    jnz wr_shape
    mov r2,#SCRIPT&0FFh
    mov r3,#COURSE_NAME
    jmp field
wr_shape:
    mov a,#(SCRIPT+O_CHOLES-O_CNAME)&0FFh
    FCALL st_get
    jz wr_x                     ; (not here yet)
    mov r3,a
    call num8
    mov r2,#s_holes&0FFh
    call str
    mov a,#(SCRIPT+O_CPAR-O_CNAME)&0FFh
    FCALL st_get
    mov r3,a
    jmp num8
wr_help:
    mov a,#I_TAN
    xset INKS
    mov a,#O_SEAT
    call state
    jb7 wr_watch                ; (NO_SEAT)
    call host
    jz wr_host
    xget HELPT
    jnz wr_who
    mov r2,#s_waits&0FFh
    jmp str
wr_who:                         ; whose word it waits for
    mov r2,#s_host&0FFh
    call str
    mov a,#O_HOST
    call state
    anl a,#SEATS-1
    rl a
    rl a
    rl a
    add a,#NAMES&0FFh
    mov r2,a
    mov r3,#NAME_LEN
    jmp field
wr_watch:
    mov r2,#s_watch&0FFh
    jmp str
wr_host:
    xget HELPT
    jnz wr_stick
    mov r2,#s_play&0FFh
    jmp str
wr_stick:
    mov r2,#s_stick&0FFh
    jmp str
s_room: db "ROOM",' '|80h
s_holes: db " HOLES PAR",' '|80h
s_waits: db "WAIT FOR THE HOS",'T'|80h
s_host: db "HOST:",' '|80h
s_watch: db "WATCHIN",'G'|80h
s_play: db "BUTTON: PLA",'Y'|80h
s_stick: db "STICK: SET-U",'P'|80h
    include "say.inc"

    if $ > 0C00h
    error "wait.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
; w_names: the names of seats 2 x A and the next, each in its colour.
; Clobbers A, r0-r7.
w_names:
    rl a
    mov r4,a
    call wn_ink
    xset INKS
    inc r4
    call wn_ink
    xset INKS+1
    mov r5,#INK1
    mov r1,#LINEBUF+8
    call wn_name
    dec r4
    mov r5,#INK0
    mov r1,#LINEBUF
wn_name:
    mov a,r4
    add a,#SEATFL&0FFh
    FCALL vh_get
    anl a,#SF_USED
    jz wn_none
    mov a,r4
    rl a
    rl a
    rl a
    add a,#NAMES&0FFh
    mov r2,a
    mov r3,#NAME_LEN
    jmp field
wn_none:
    mov a,#'-'
    jmp put
wn_ink:                         ; A = seat r4's colour, or an empty one's
    mov a,r4
    add a,#SEATFL&0FFh
    FCALL vh_get
    anl a,#SF_USED
    jz wn_x
    mov a,r4
    add a,#SEATINK&0FFh
    movp a,@a
wn_x:
    ret
    if I_GREY<>0
    error "wait.inc: wn_ink"
    endif
    include "gseats.inc"

; w_mine: the ball beside our own name: before the left one of a row, after
; the right one. Clobbers A, r0-r5.
w_mine:
    mov r5,#SPR_OFF
    mov a,#O_SEAT
    call state
    jb7 wm_put                  ; (NO_SEAT)
    mov r3,#X_MARKED
    jb0 wm_right
    jmp wm_row
wm_right:
    mov r3,#X_WORDS+8*WCOLS
wm_row:
    anl a,#0FEh                 ; its row
    swap a
    add a,#Y_PIC+2*TXPITCH
    mov r5,a
wm_put:
    FARC PG_TEXT,X_MARK
    ret

    if $ > 0D00h
    error "wait.inc: page $C has run out"
    endif

    PAGE_TAIL
