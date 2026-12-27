; ask.inc -- page 0 (src/menus.c ask_play): asked each time a room is
; entered, before the link is opened. PLAY is picked; the stick (or P, W)
; picks, the button takes it, CLEAR goes back.
;
;   GOING INTO
;   DEV1
;
; o PLAY
;   WATCH
;   BUTTON: GO
;   CLEAR: BACK

    include "row.inc"
AROW    equ 3                   ; PLAY's row

    org 0A00h
    include "put.inc"
    if $ > 0B00h
    error "ask.inc: page $A has run out"
    endif

    org 0B00h
ask:
    mov r5,#TX_ASK
    FARC PG_TEXT,X_ON
    clr a
    xset CUR
    xset RROW
as_row:
    call a_row
    xget RROW
    mov r5,a
    FARC PG_TEXT,X_ROW
    xinc RROW
    xrl a,#TXROWS
    jnz as_row
as_mark:
    xget CUR
    add a,#AROW                 ; 32 lines each
    swap a
    rl a
    add a,#Y_PIC
    mov r5,a
    mov r3,#X_MARKED
    FARC PG_TEXT,X_MARK
as_loop:
    FARC PG_SND,S_STEP
    FARC PG_TEXT,X_IN
    xget KEY
    xrl a,#K_CLR
    jz as_back
    xrl a,#K_CLR!K_ENT
    jz as_take
    xrl a,#K_ENT!K_P
    jz as_play
    xrl a,#K_P!K_W
    jz as_watch
    xget JOYEV
    jb4 as_take                 ; J_FIRE
    anl a,#J_UP|J_LEFT
    jnz as_play
    movx a,@r0
    anl a,#J_DOWN|J_RIGHT
    jz as_loop
as_watch:
    mov r2,#1
    jmp as_pick
as_play:
    mov r2,#0
as_pick:
    xget CUR
    xrl a,r2
    jz as_loop
    mov a,r2
    movx @r0,a
    mov a,#UI_TICK
    xset SNDQ
    jmp as_mark
as_take:
    xget CUR
    jz as_in
    xget KHAVE
    orl a,#KH_WATCH
    jmp as_go
as_in:
    xget KHAVE
    anl a,#(~KH_WATCH)&0FFh
as_go:
    movx @r0,a
    mov a,#UI_GO
    xset SNDQ
    mov r5,#PD_JOIN
    jmp as_out
as_back:
    mov r5,#PD_NOGO
as_out:
    GOTO PG_TITL,E_PIC
    if $ > 0C00h
    error "ask.inc: page $B has run out"
    endif

    org 0C00h
; a_row: row RROW in LINEBUF. Clobbers A, r0-r7.
a_row:
    call clear
    mov a,#I_WHITE
    xset INKS
    xget RROW
    mov r4,a
    dec a
    jz ar_room
    mov a,r4
    add a,#ar_rows&0FFh
    movp a,@a
    jz ar_x
    mov r2,a
    mov a,r4                    ; all but the two answers in tan
    add a,#100h-AROW
    jnc ar_tan
    add a,#100h-2
    jnc ar_say
ar_tan:
    mov a,#I_TAN
    xset INKS
ar_say:
    jmp str
ar_room:
    mov r2,#ROOM&0FFh
    mov r3,#ROOM_LEN
ar_l:
    mov a,r2
    FCALL p4_get
    jz ar_x
    call letter
    call put
    inc r2
    djnz r3,ar_l
ar_x:
    ret
ar_rows: db s_going&0FFh, 0, 0, s_play&0FFh, s_watch&0FFh, s_go&0FFh, s_back&0FFh
s_going: db "GOING INT",'O'|80h
s_play:  db "PLA",'Y'|80h
s_watch: db "WATC",'H'|80h
s_go:    db "BUTTON: G",'O'|80h
s_back:  db "CLEAR: BAC",'K'|80h
    include "say.inc"
    if $ > 0D00h
    error "ask.inc: page $C has run out"
    endif
