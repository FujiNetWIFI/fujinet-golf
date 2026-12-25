; room.inc -- page 10: the server's rooms (src/menus.c room_list): the stick
; picks one, the button sits down in it. The list is asked for again every few
; seconds. The rooms' records are kept as they came, from ST on: nothing of a
; game is known yet.
;
;   PICK A ROOM
; o FIRST TEE    3/8
;   THE TURN     0/8
;   ...
;   ON HOLE 4            the picked one's

    include "row.inc"
LINES   equ TXROWS-2            ; of rooms, between the first row and the last
ROOMS_EVERY equ 240             ; passes to asking again
R_NAME  equ ROOM_LEN            ; a record: the room's id, its name, how many
R_NLEN  equ 12                  ; play, of how many, the phase, the hole
R_SEATS equ R_NAME+R_NLEN
R_PHASE equ R_SEATS+2

    PAGE_HEAD
    db e_room&0FFh              ; E_ROOM: the socket is open
e_room:
    mov r5,#TX_ROOM
    call tx_vars
    mov a,#0FFh
    xset RCNT
    call r_mark
r_ask:
    mov a,#ROOMS_EVERY
    xset ASKT
    xorb TXG,TG_ROOMS
r_loop:
    jmp tx_pass
tx_went:
    jb2 r_lost                  ; EV_LOST
    jb3 r_came                  ; EV_LIST
r_in:
    xget KEY
    xrl a,#K_CLR
    jz r_title
    xrl a,#K_CLR!K_ENT
    jz r_pick
    xget JOYEV
    jb4 r_pick                  ; J_FIRE
    jb0 r_up
    jb1 r_down
r_rows:
    call tx_next
    inc a
    jz r_none
    call r_row
    call tx_row
r_none:
    xget ASKT
    dec a
    movx @r0,a
    jz r_ask
    jmp r_loop
r_lost:
    GOTO PG_TITL,E_NONE
r_title:
    FARC PG_CTL,C_CLOSE
    GOTO PG_TITL,E_TITLE
r_came:                         ; a room has come: the line picked is one of
    call r_many                 ; them
    mov r3,a
    jz r_moved
    xget CUR
    cpl a
    add a,r3
    jc r_moved
    mov a,r3
    dec a
    movx @r0,a
r_moved:
    call r_mark
    mov a,#(1<<TXROWS)-1
    xset ROWD
    jmp r_rows
r_up:
    xget CUR
    jz r_rows
    dec a
    movx @r0,a
    jmp r_moved
r_down:
    call r_many
    mov r3,a
    xget CUR
    inc a
    xrl a,r3
    jz r_rows
    xrl a,r3
    movx @r0,a
    jmp r_moved
r_pick:                         ; into ROOM and the key, and to it
    call r_many
    jz r_rows
    jmp r_take

    if $ > 900h
    error "room.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
    include "put.inc"
    if $ > 0A00h
    error "room.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
; r_take: it is ROOM, and in the key.
r_take:
    mov r2,#ROOM>>8
    mov a,#ROOM&0FFh
    FCALL poke_at
    xget CUR
    call r_rec
    mov r3,#ROOM_LEN
rt_l:
    mov a,r2
    FCALL st_get
    FCALL poke_b
    inc r2
    djnz r3,rt_l
    FARC PG_CTL,C_CLOSE
    FARC PG_CTL,K_ROOM
    GOTO PG_TITL,E_JOIN

; r_many: A = the rooms there are here. Clobbers r0, r3.
r_many:
    xget RCNT
    mov r3,a
    inc a                       ; (0FFh: none has come yet)
    jz rm_x
    mov a,r3
    add a,#100h-MAX_ROOMS-1
    mov a,r3
    jnc rm_x
    mov a,#MAX_ROOMS
rm_x:
    ret

; r_rec: r2 = where room A's record is in page $7. Clobbers A.
r_rec:
    swap a                      ; 24 bytes each
    mov r2,a
    rr a
    add a,r2
    add a,#ST&0FFh
    mov r2,a
    ret
    if (ROOM_REC<>24)||(MAX_ROOMS*ROOM_REC>ST_HEAD+SEATS*NAME_LEN+SCRLEN)
    error "room.inc: the rooms' records"
    endif

; r_mark: the ball beside the room picked. Clobbers A, r0-r7.
r_mark:
    call r_many
    jz rk_off
    jmp mark
rk_off:
    jmp mark_off
    include "mark.inc"

    if $ > 0B00h
    error "room.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; r_row: row RROW in LINEBUF. Clobbers A, r0-r7.
r_row:
    call clear
    xget RROW
    jz rr_head
    xrl a,#TXROWS-1
    jz rr_foot
    xget TOP                    ; a room
    mov r2,a
    xget RROW
    dec a
    add a,r2
    mov r4,a
    call r_many
    mov r3,a
    mov a,r4
    cpl a
    add a,r3
    jnc rr_x                    ; there is none
    mov r3,#I_CYAN
    xget CUR
    xrl a,r4
    jnz rr_1
    mov r3,#I_WHITE
rr_1:
    mov a,r3
    xset INKS
    mov a,r4
    call r_rec
    mov a,r2
    mov r4,a
    add a,#R_NAME
    mov r2,a
    mov r3,#R_NLEN
    call field
    mov r1,#WCOLS-3             ; how many are in it
    mov a,r4
    add a,#R_SEATS
    mov r2,a
    FCALL st_get
    mov r3,a
    call num8
    mov a,#'/'
    call put
    inc r2
    mov a,r2
    FCALL st_get
    mov r3,a
    jmp num8
rr_x:
    ret
rr_head:
    mov a,#I_TAN
    xset INKS
    call r_many
    jnz rr_pick
    mov r2,#s_wait&0FFh
    jmp str
rr_pick:
    mov r2,#s_pick&0FFh
rr_say:
    jmp str
rr_foot:                        ; what the picked one is at
    mov a,#I_TAN
    xset INKS
    call r_many
    jz rr_x
    xget CUR
    call r_rec
    mov a,r2
    add a,#R_PHASE
    mov r4,a
    FCALL st_get
    mov r2,#s_open&0FFh
    jz rr_say                   ; PH_WAIT
    mov r2,#s_ends&0FFh
    xrl a,#PH_OVER
    jz rr_say
    mov r2,#s_hole&0FFh
    call str
    mov a,r4
    inc a
    FCALL st_get
    mov r3,a
    jmp num8
s_pick: db "PICK A ROO",'M'|80h
s_wait: db "ONE MOMEN",'T'|80h
s_open: db "WAITIN",'G'|80h
s_ends: db "FINISHIN",'G'|80h
s_hole: db "ON HOLE",' '|80h
    include "say.inc"

    if $ > 0C00h
    error "room.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
    include "pass.inc"
    if $ > 0D00h
    error "room.inc: page $C has run out"
    endif

    PAGE_TAIL
