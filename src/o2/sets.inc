; sets.inc -- page 13: the round's settings, the host's (src/room.c):
;
;   SIO SPRINGS
; o COURSE         1
;   HOLES    FRONT 9
;   PLAY     IN TURN
;   ...
;
; Up and down pick a line, left and right change it; the figures type a
; course's number; the button goes back. The courses' numbers are asked for
; eight at a time and kept in MAPXY; RCNT says how many of them came.

    include "row.inc"
LINES   equ TXROWS-1            ; under the course's name
NITEMS  equ 2+N_SETTINGS
YOURS   equ NITEMS-1            ; the last line: playing or watching

    PAGE_HEAD
    db e_sets&0FFh              ; E_SETS: from the waiting room
e_sets:
    mov r5,#TX_SET
    call tx_vars
    call mark
    mov r3,#0                   ; the courses, from the first
    mov r4,#0
    call ask
s_pass:
    jmp tx_pass
tx_went:
    jb2 s_lost                  ; EV_LOST
    jb1 s_lost                  ; EV_ERROR
    jb0 s_state                 ; EV_STATE
    jb3 s_paged                 ; EV_LIST
s_in:
    xget KEY
    inc a
    jz s_stk
    xrl a,#K_W+1
    jz s_flip
    xrl a,#K_W+1
    xrl a,#K_ENT+1
    jz s_btn
    xrl a,#(K_ENT+1)!(K_CLR+1)
    jz s_clr
    xget KEY                    ; a figure of a course's number
    add a,#100h-10
    jc s_rows
    xget TYPN
    xrl a,#4
    jz s_rows
    xinc TYPN
    call typed
    clr a
    xset CUR
    jmp s_moved
s_clr:
    xget TYPN
    jnz s_not
    jmp s_back
s_not:                          ; the number away
    clr a
    movx @r0,a
    jmp s_moved
s_btn:
    xget TYPN
    jnz s_num
    jmp s_back
s_num:                          ; ...or that course
    clr a
    movx @r0,a
    xget TYPL
    mov r3,a
    xget TYPH
    mov r4,a
    call pick
    jmp s_moved
s_stk:
    xget JOYEV
    jb4 s_btn                   ; J_FIRE
    jb0 s_up
    jb1 s_down
    jz s_rows
    xget CUR
    xrl a,#YOURS
    jz s_you
    call change
s_rows:
    call tx_next
    inc a
    jz s_loop
    call s_row
    call tx_row
s_loop:
    jmp s_pass
s_you:                          ; (a press of the stick, not its repeat)
    xget REP
    xrl a,#REP_FIRST
    jnz s_rows
s_flip:
    call you_flip
    jmp s_rows
s_up:
    xget CUR
    jz s_rows
    dec a
    jmp s_cur
s_down:
    xget CUR
    xrl a,#NITEMS-1
    jz s_rows
    movx a,@r0
    inc a
s_cur:
    movx @r0,a
    clr a
    xset TYPN
s_moved:
    call mark
    mov a,#(1<<TXROWS)-2
    xset ROWD
    jmp s_rows

s_paged:
    call paged
    jmp s_in
s_state:
    mov a,#O_PHASE
    call state
    jnz s_back                  ; (it says where to go)
    call tx_new
    call host
    jz s_in
s_back:
    GOTO PG_WAIT,E_BACK
s_lost:
    GOTO PG_TITL,E_LOST

    if $ > 900h
    error "sets.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
    include "put.inc"
    if $ > 0A00h
    error "sets.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
    include "pass.inc"
    include "mark.inc"
    if $ > 0B00h
    error "sets.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; typed: KEY's figure after the ones before it. Clobbers A, r0, r2-r6.
typed:
    xget TYPN
    dec a
    jnz ty_1
    xset TYPL
    xset TYPH
ty_1:
    xget KEY
    mov r3,a
    mov r4,#0
    xget TYPL
    mov r5,a
    xget TYPH
    mov r6,a
    mov r2,#10
ty_l:
    mov a,r3
    add a,r5
    mov r3,a
    mov a,r4
    addc a,r6
    mov r4,a
    djnz r2,ty_l
    xset TYPH
    mov a,r3
    xset TYPL
    ret

; ask: the courses from place r4:r3 of the list on. Clobbers A, r0.
ask:
    mov a,r3
    xset CFSTL
    mov a,r4
    xset CFSTH
    mov a,#0FFh
    xset RCNT
    xorb TXG,TG_COURSES
    ret

; pick: course r4:r3 (0: none). Clobbers A, r0, r2.
pick:
    mov a,r3
    orl a,r4
    jz pk_x
    mov r2,#ACT_COURSE
    jmp act
pk_x:
    ret

; paged: a course's number has come: if we stepped onto this page of the list,
; its nearer end is the course: the first, or going back the last, once all
; are here. Clobbers A, r0, r2-r6.
paged:
    xget PEND
    jz pg_x
    mov r5,#0
    dec a
    jz pg_1
    mov r5,#CRS_PAGE-1
pg_1:
    mov a,r5
    cpl a
    mov r6,a
    call kept
    add a,r6
    jnc pg_x                    ; (not yet)
    clr a
    xset PEND
    call course
    jmp pick
pg_x:
    ret

; kept: A = how many courses' numbers are here. Clobbers r0.
kept:
    xget RCNT
    inc a
    jz kp_n
    dec a
kp_n:
    ret

; course: r4:r3 = the r5th of them. Clobbers A.
course:
    mov a,r5
    rl a
    add a,#MAPXY&0FFh
    FCALL vh_get
    mov r3,a
    mov a,r5
    rl a
    add a,#(MAPXY+1)&0FFh
    FCALL vh_get
    mov r4,a
    ret

    include "you.inc"
    if $ > 0C00h
    error "sets.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
; change: the line picked a step on (J_RIGHT in JOYEV) or back. A setting goes
; round; the course is the next of the list. Clobbers A, r0-r6.
change:
    xget CUR
    jz next
    dec a
    mov r3,a                    ; the setting
    add a,#O_SET
    call state
    mov r4,a                    ; ...as it is
    mov a,r3
    add a,#SETMANY&0FFh
    call gs_get
    mov r5,a                    ; ...of so many
    xget JOYEV
    jb3 cg_up                   ; J_RIGHT
    mov a,r4
    jnz cg_dn
    mov a,r5
cg_dn:
    dec a
    jmp cg_go
cg_up:
    inc r4
    mov a,r4
    xrl a,r5
    jz cg_go
    mov a,r4
cg_go:
    mov r4,a
    mov r2,#ACT_SET
    jmp act

; next: the course beside ours in the list, on its next page if need be.
next:
    call kept
    jz nx_x
    mov r6,a                    ; so many are here
    mov a,#O_COURSE
    call state
    mov r3,a
    mov a,#O_COURSE+1
    call state
    mov r4,a
    mov r5,#0                   ; ours is the r5th
nx_l:
    mov a,r5
    rl a
    add a,#MAPXY&0FFh
    mov r2,a
    FCALL vh_get
    xrl a,r3
    jnz nx_n
    mov a,r2
    inc a
    FCALL vh_get
    xrl a,r4
    jz nx_found
nx_n:
    inc r5
    mov a,r5
    xrl a,r6
    jnz nx_l
    mov r5,#0                   ; not on this page: its first
    jmp nx_pick
nx_found:
    xget JOYEV
    jb3 nx_right
    mov a,r5
    jz nx_page
    dec r5
nx_pick:
    call course
    jmp pick
nx_right:
    inc r5
    mov a,r5
    xrl a,r6
    jnz nx_pick
    xget CFSTL                  ; the page after this one, if there is one
    add a,r6
    mov r3,a
    xget CFSTH
    addc a,#0
    mov r4,a
    mov a,r3
    cpl a
    mov r5,a
    xget CTOTL
    add a,r5
    mov a,r4
    cpl a
    mov r5,a
    xget CTOTH
    addc a,r5
    jnc nx_x
    mov a,#1
nx_ask:
    xset PEND
    jmp ask
nx_page:                        ; ...the one before
    xget CFSTL
    mov r3,a
    xget CFSTH
    mov r4,a
    orl a,r3
    jz nx_x
    mov a,r3
    add a,#100h-CRS_PAGE
    mov r3,a
    mov a,r4
    addc a,#0FFh
    mov r4,a
    mov a,#2
    jmp nx_ask
nx_x:
    ret

    if $ > 0D00h
    error "sets.inc: page $C has run out"
    endif

; ===========================================================================
    org 0D00h
; s_row: row RROW of the settings in LINEBUF. Clobbers A, r0-r7.
s_row:
    call clear
    xget RROW
    jnz sr_1
    mov a,#I_TAN                ; the course's name
    xset INKS
    mov r2,#SCRIPT&0FFh
    mov r3,#COURSE_NAME
    jmp field
sr_1:
    dec a
    mov r2,a
    xget TOP
    add a,r2
    mov r2,a                    ; the line
    mov r3,#I_CYAN
    xget CUR
    xrl a,r2
    jnz sr_2
    mov r3,#I_WHITE
sr_2:
    mov a,r3
    xset INKS
    mov a,r2
    jz sr_crs
    dec a
    mov r4,a                    ; the setting
    xrl a,#YOURS-1
    jz sr_you
    mov a,r4
    mov r3,a
    call gs_str                 ; its name
    mov a,r4
    add a,#SETFIRST&0FFh        ; its choice: 0: figures
    call gs_get
    mov r3,a
    mov a,r4
    add a,#O_SET
    call state
    mov r4,a
    mov a,r3
    jz sr_fig
    add a,r4
    mov r3,a
    call gs_len                 ; ...to the row's right end
    cpl a
    add a,#WCOLS+1
    mov r1,a
    jmp gs_str
sr_fig:
    mov r1,#WCOLS-1
    mov a,r4
    mov r3,a
    jmp num8
sr_you:                         ; (the host: playing, or he'd not be here)
    mov r2,#s_youl&0FFh
    call str
    mov r1,#WCOLS-7
    mov r2,#s_playing&0FFh
    jmp str
sr_crs:                         ; the course's number, or what is typed of one
    mov r2,#s_crs&0FFh
    call str
    xget TYPN
    jnz sr_typed
    mov a,#O_COURSE
    call state
    mov r3,a
    mov a,#O_COURSE+1
    call state
    mov r4,a
    mov r1,#WCOLS
    call sr_num
    jmp num
sr_typed:
    xget TYPL
    mov r3,a
    xget TYPH
    mov r4,a
    mov r1,#WCOLS-1
    call sr_num
    call num
    mov a,#'-'
    jmp put
; sr_num: r1 back by the figures r4:r3 has. Clobbers A.
sr_num:
    dec r1
    mov a,r4
    jnz sn_256
    mov a,r3
    add a,#100h-10
    jnc sn_x
    dec r1
    mov a,r3
    add a,#100h-100
    jnc sn_x
    dec r1
sn_x:
    ret
sn_256:
    dec r1
    dec r1
    mov a,r3
    add a,#(10000h-1000)&0FFh
    mov a,r4
    addc a,#(10000h-1000)>>8
    jnc sn_x
    dec r1
    ret
; gs_str: the settings' text r3 from r1 on. gs_len: A = its letters. Clobber
; A, r0, r2, r6.
gs_str:
    mov a,r3
    call gs_at
    mov r2,a
gt_l:
    mov a,r2
    call gs_get
    mov r6,a
    anl a,#7Fh
    call put
    inc r2
    mov a,r6
    jb7 gt_x
    jmp gt_l
gt_x:
    ret
gs_len:
    mov a,r3
    call gs_at
    mov r2,a
    mov r6,#0
gl_l:
    inc r6
    mov a,r2
    inc r2
    call gs_get
    jb7 gl_x
    jmp gl_l
gl_x:
    mov a,r6
    ret
s_crs:  db "COURS",'E'|80h
s_youl: db "YO",'U'|80h
s_playing: db "PLAYIN",'G'|80h
    include "say.inc"

    if $ > 0E00h
    error "sets.inc: page $D has run out"
    endif

; ===========================================================================
    org 0E00h
    include "gsets.inc"
; gs_at: A = where text A is here. gs_get: A = byte A of this page.
gs_at:
    add a,#SETSO&0FFh
    movp a,@a
    add a,#SETS&0FFh
    ret
gs_get:
    movp a,@a
    ret

    if $ > 0F00h
    error "sets.inc: page $E has run out"
    endif

    PAGE_TAIL
