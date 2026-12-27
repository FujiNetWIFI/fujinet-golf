; titl.inc -- page 9: before a room and between rooms (src/main.c): the title,
; the name, sitting down, and what the server or the link has to say. One
; hole's picture (gtitle.inc) stands behind it all, with the two rows of words
; under it.
;
; Who we are and where we play are the appkeys' (ctl.inc): the Lobby's, or our
; own from the last time. With both, a room at once; without, the title, the
; name, the list of rooms (room.inc).

    include "row.inc"
    include "ttsym.inc"         ; TT_BUF (build.sh)
LOSTFOR equ 120                 ; frames CONNECTION LOST stays
BYEFOR  equ 60                  ; ...at most, for a goodbye to go out

    PAGE_HEAD
    db e_start&0FFh             ; E_START: after the boot, r2: K_LOAD's
    db e_lost&0FFh              ; E_LOST: the link is gone: again
    db e_none&0FFh              ; E_NONE: the server does not answer
    db e_join&0FFh              ; E_JOIN: to the room in ROOM
    db e_leave&0FFh             ; E_LEAVE: out of the room, to the list
    db e_title&0FFh             ; E_TITLE: the title, then the list
    db e_pic&0FFh               ; E_PIC: back from the question (p0.inc)
e_start:
    mov a,r2
    xset KHAVE
    mov r5,#pd_start-pd_tab
    jmp picture
e_lost:
    mov r5,#pd_lost-pd_tab
    jmp picture
e_none:
    mov r5,#pd_none-pd_tab
    jmp picture
e_join:
    jmp t_ask
e_pic:                          ; r5: PD_JOIN, PD_NOGO
    jmp picture
e_leave:
    mov r5,#pd_leave-pd_tab
    jmp picture
e_title:
    mov r5,#pd_title-pd_tab
    jmp picture
pic_done:                       ; the picture stands: what we came for
    xget TOP
    add a,#pd_tab&0FFh
    jmpp @a
pd_tab:
pd_start: db g_start&0FFh
pd_lost:  db g_lost&0FFh
pd_none:  db t_noans&0FFh
pd_join:  db t_join&0FFh
pd_leave: db t_leave&0FFh
pd_title: db g_title&0FFh
pd_nogo:  db t_nogo&0FFh
    if (pd_join-pd_tab<>PD_JOIN)||(pd_nogo-pd_tab<>PD_NOGO)
    error "titl.inc: PD_*"
    endif

g_start:
    xget KHAVE
    xrl a,#KH_NAME|KH_ROOM
    jz t_ask
    mov a,#s_title&0FFh
    mov r2,#s_press&0FFh
    call says
    call wait_tune
    xget KHAVE
    jb0 t_named                 ; KH_NAME
    call name
    FARC PG_CTL,K_NAME
t_named:
    xget KHAVE
    jb1 t_ask                   ; KH_ROOM
    jmp t_rooms
g_lost:
    mov a,#s_gone&0FFh
    mov r2,#s_again&0FFh
    call says
    mov r5,#LOSTFOR
tl_l:
    FARC PG_TEXT,X_SYNC
    djnz r5,tl_l
    jmp t_join
g_title:
    mov a,#s_title&0FFh
    mov r2,#s_press&0FFh
    call says
    call wait_tune
t_rooms:                        ; the list: the server first
    mov a,#s_find&0FFh
    mov r2,#s_none&0FFh
    call says
    FARC PG_CTL,C_OPEN
    mov a,r2
    jz t_noans
    FARC PG_NET,N_INIT
    GOTO PG_ROOM,E_ROOM
t_noans:
    mov a,#UI_ERROR
    xset SNDQ
    mov a,#s_noans&0FFh
    mov r2,#s_press&0FFh
    call says
    call button
    FARC PG_CTL,K_CLEAR
    jmp g_title
t_join:
    jmp j_join
t_ask:                          ; play, or watch?
    GOTO PG_BOOT,E_ASK
t_nogo:
    jmp jj_out
t_leave:
    jmp j_leave

; button: until the button, or a key. wait_tune: the same, to the tune.
; Clobbers A, r0-r7.
button:
    FARC PG_SND,S_STEP
    call bu_in
    jz button
    ret
wait_tune:
    FARC PG_SND,S_ON
wt_l:
    call bu_in
    xset TMP0
    FARC PG_SND,S_PLAY
    xget TMP0
    jz wt_l
    FARC PG_SND,S_OFF
    mov a,#UI_GO
    xset SNDQ
    ret
bu_in:                          ; A = 0: neither
    FARC PG_TEXT,X_IN
    xget JOYEV
    anl a,#J_FIRE
    jnz bu_x
    xget KEY
    inc a
bu_x:
    ret

    if $ > 900h
    error "titl.inc: page $8 has run out"
    endif

; ===========================================================================
    org 0900h
    include "put.inc"
    if $ > 0A00h
    error "titl.inc: page $9 has run out"
    endif

; ===========================================================================
    org 0A00h
; j_join: sit down in ROOM. The STATE says which screen comes.
j_join:
    call w_room                 ; JOINING, the room
    FARC PG_CTL,C_OPEN
    mov a,r2
    jnz jj_1
    jmp t_noans
jj_1:
    FARC PG_NET,N_INIT
    FARC PG_NET,N_HELLO
jj_l:
    FARC PG_TEXT,X_IN
    FARC PG_NET,N_STEP
    mov r1,#DLEFT
    mov a,@r1
    jz jj_e
    FARC PG_DEC,D_STEP
jj_e:
    xget NEVT
    jb2 jj_lost                 ; EV_LOST
    jb1 jj_error                ; EV_ERROR
    jb0 jj_state                ; EV_STATE
    xget KEY
    xrl a,#K_CLR
    jnz jj_l
    jmp j_leave
jj_lost:                        ; (nobody ever answered, or somebody did)
    xget NLINK
    anl a,#NL_HEARD
    jz jj_none
    jmp e_lost
jj_none:
    jmp t_noans
jj_state:
    mov a,#O_PHASE
    call state
    jz jj_wait
    dec a
    jz jj_play
    GOTO PG_CARD,E_CARD
jj_wait:
    GOTO PG_WAIT,E_WAIT
jj_play:
    mov a,#TX_NONE+1            ; (the hole's X_OFF must take the title's hooks
    xset TXTM                   ; away: a shot's segment goes where they point)
    GOTO PG_HOLE,E_HOLE
    if (PH_WAIT<>0)||(PH_PLAY<>1)
    error "titl.inc: the phases"
    endif
jj_error:                       ; why not
    mov a,#UI_ERROR
    xset SNDQ
    FARC PG_CTL,C_CLOSE
    xget NERR
    xrl a,#ERR_VERSION
    jz jj_old
    xrl a,#ERR_VERSION!ERR_CAPS
    jz jj_caps
    mov a,#s_no&0FFh
    mov r2,#s_noroom&0FFh
    call says
jj_why:
    call button
jj_out:
    FARC PG_CTL,K_LEAVE
    jmp t_rooms
jj_old:
    mov a,#s_no&0FFh
    mov r2,#s_old&0FFh
    call says
    jmp jj_why
jj_caps:
    mov a,#s_no&0FFh
    mov r2,#s_caps&0FFh
    call says
    jmp jj_why

; j_leave: goodbye, and the list.
j_leave:
    xorb TXG,TG_BYE
    mov r5,#BYEFOR
jl_l:
    mov a,r5
    xset CUR
    FARC PG_TEXT,X_SYNC
    FARC PG_NET,N_STEP
    xget CUR
    mov r5,a
    xget TXG                    ; sent, and the WRITE answered
    mov r1,a
    xget NKIND
    orl a,r1
    jz jl_x
    mov r1,#DLEFT               ; (what comes meanwhile is nobody's)
    mov @r1,#0
    djnz r5,jl_l
jl_x:
    FARC PG_CTL,C_CLOSE
    jmp jj_out

    if $ > 0B00h
    error "titl.inc: page $A has run out"
    endif

; ===========================================================================
    org 0B00h
; pi_tabs: its tables: blocks: where, how many, those. Clobbers A, r0-r4.
pi_tabs:
    mov r4,#TITLE&0FFh
pi_b:
    mov a,r4
    movp a,@a
    jz pi_x
    mov r2,a
    inc r4
    mov a,r4
    movp a,@a
    inc r4
    FCALL poke_at
    mov a,r4
    movp a,@a
    mov r3,a
    inc r4
    mov r0,#FN_W_REGDATA
pi_l:
    mov a,r4
    movp a,@a
    movx @r0,a
    inc r4
    djnz r3,pi_l
    jmp pi_b
pi_x:
    ret
    include "gtitle.inc"
    if $ > 0C00h
    error "titl.inc: page $B has run out"
    endif

; ===========================================================================
    org 0C00h
; says: the two rows of words, the texts at A and r2 in the middle. Clobbers
; A, r0-r7.
says:
    xset TMP0
    mov a,r2
    xset TMP1
    xget TMP0
    mov r2,a
    mov r3,#I_WHITE
    mov r4,#0
    call say_row
    xget TMP1
    mov r2,a
    mov r3,#I_CYAN
    mov r4,#1
; say_row: the text at r2 is row r4, in ink r3. Clobbers A, r0-r7.
say_row:
    mov a,r4
    xset RROW
    call clear
    mov a,r3
    xset INKS
    mov a,r2                    ; how long it is
    mov r7,a
    mov r1,#0
sr_n:
    inc r1
    mov a,r7
    inc r7
    movp a,@a
    jb7 sr_n1
    jmp sr_n
sr_n1:
    mov a,r1                    ; along by half of what is left
    cpl a
    add a,#WCOLS+1
    clr c
    rrc a
    mov r1,a
    call str
; row_out: LINEBUF is the row of words RROW. Clobbers A, r0-r7.
row_out:
    xget RROW
    mov r2,a
    FARC PG_WORD,W_LINE
    ret

; str: the text at r2 of this page, from r1 on. Clobbers A, r0, r2, r6.
str:
    mov a,r2
    movp a,@a
    mov r6,a
    anl a,#7Fh
    call put
    inc r2
    mov a,r6
    jb7 st_x
    jmp str
st_x:
    ret

; say_top: the text at r2 is the first row. Clobbers A, r0-r7.
say_top:
    mov r3,#I_WHITE
    mov r4,#0
    jmp say_row

s_title: db "FUJINET GOL",'F'|80h
s_press: db "PRESS THE BUTTO",'N'|80h
s_find:  db "FINDING ROOM",'S'|80h
s_none:  db ' '|80h
s_noans: db "NO ANSWE",'R'|80h
s_gone:  db "CONNECTION LOS",'T'|80h
s_again: db "TRYING AGAI",'N'|80h
s_no:    db "SORR",'Y'|80h
s_noroom: db "NO SUCH ROO",'M'|80h
s_join:  db "JOININ",'G'|80h
s_name1: db "YOUR NAME",'?'|80h
s_name2: db "TYPE THEN ENTE",'R'|80h
s_old:   db "UPDATE THIS GAM",'E'|80h
s_caps:  db "UNKNOWN MACHIN",'E'|80h

    if $ > 0D00h
    error "titl.inc: page $C has run out"
    endif

; ===========================================================================
    org 0D00h
; w_room: JOINING, and the room. Clobbers A, r0-r7.
w_room:
    mov r2,#s_join&0FFh
    call say_top
    mov a,#1
    xset RROW
    call clear
    mov a,#I_CYAN
    xset INKS
    mov r2,#ROOM&0FFh           ; how long it is
    mov r3,#ROOM_LEN
    call count
    call p4_field
    jmp row_out

; count: r1 = where r4 = the letters at offset r2 of page $4, at most r3, begin
; to be in the middle of the row. Clobbers A, r4, r6.
count:
    mov r4,#0
    mov a,r2
    mov r6,a
ct_l:
    mov a,r6
    FCALL p4_get
    jz ct_x
    inc r6
    inc r4
    mov a,r4
    xrl a,r3
    jnz ct_l
ct_x:
    mov a,r4
    cpl a
    add a,#WCOLS+1
    clr c
    rrc a
    mov r1,a
    ret

; p4_field: r3 letters from offset r2 of page $4 to the row, or up to a 0.
; Clobbers A, r0, r2, r3, r6.
p4_field:
    mov a,r2
    FCALL p4_get
    jz pf_x
    call letter
    call put
    inc r2
    djnz r3,p4_field
pf_x:
    ret

; picture: the title's hole, whatever was up: as the decoder would leave it,
; then what stands on it; on to pic_done, to r5 there. (Not a call: the stack
; has no room for one more.)
picture:
    mov a,r5
    xset TOP
    FARC PG_TEXT,X_OFF
    FARC PG_TEXT,X_SYNC
    FARC PG_THNG,T_BLANK
    call pi_tabs
    FARC PG_SND,S_HOOK
    mov a,#TI_ARM
    xset SCARM
    mov a,#TI_COL
    xset SCCOL
    mov a,#(BANDEND-TI_BANDS)&0FFh
    xset SCSTART
    mov a,#1
    xset SCSV
    clr a
    xset VFLAGS
    xset PMODE
    FARC PG_THNG,T_PLACE
pi_w:                           ; its characters are written, then it shows
    FARC PG_TEXT,X_SYNC
    mov r1,#ODIRTY
    mov a,@r1
    jnz pi_w
    FARC PG_THNG,T_SHOW
    jmp pic_done

; name: who are you: MYNAME, letters and figures, typed; ENTER or the button
; takes it, CLEAR takes one letter back. Clobbers A, r0-r7.
name:
    mov r2,#MYNAME>>8
    mov a,#MYNAME&0FFh
    FCALL poke_at
    mov r2,#NAME_LEN
    mov r0,#FN_W_REGDATA
    clr a
na_z:
    movx @r0,a
    djnz r2,na_z
    xset CUR                    ; letters so far
    mov a,#1                    ; (neither of the two)
    xset HELPT
na_draw:
    call na_row
na_l:
    mov r1,#FRAMES              ; the first row says two things in turn
    mov a,@r1
    anl a,#80h
    mov r2,a
    xget HELPT
    xrl a,r2
    jz na_in
    mov a,r2
    movx @r0,a
    jz na_s
    mov r2,#s_name2&0FFh
    call say_top
    jmp na_in
na_s:
    mov r2,#s_name1&0FFh
    call say_top
na_in:
    FARC PG_TEXT,X_IN
    jmp n_keys

    if $ > 0E00h
    error "titl.inc: page $D has run out"
    endif

; ===========================================================================
    org 0E00h
n_keys:                         ; (name's)
    xget JOYEV
    jb4 nk_done                 ; J_FIRE
    xget KEY
    inc a
    jz nk_l
    xrl a,#K_ENT+1
    jz nk_done
    xrl a,#(K_ENT+1)!(K_CLR+1)
    jz nk_back
    xget KEY
    add a,#KEYS&0FFh
    movp a,@a
    jz nk_l
    mov r5,a
    xget CUR
    xrl a,#NAME_LEN
    jz nk_l
    xinc CUR
    dec a
nk_put:                         ; r5 is letter A
    add a,#MYNAME&0FFh
    mov r2,#MYNAME>>8
    FCALL poke_at
    mov a,r5
    FCALL poke_b
    jmp na_draw
nk_back:
    xget CUR
    jz nk_l
    dec a
    movx @r0,a
    mov r5,#0
    jmp nk_put
nk_done:
    xget CUR
    jz nk_l
    ret
nk_l:
    jmp na_l

; na_row: the name so far, and where the next letter goes. Clobbers A, r0-r7.
na_row:
    mov a,#1
    xset RROW
    call clear
    mov a,#I_CYAN
    xset INKS
    mov r1,#(WCOLS-NAME_LEN)/2
    mov r2,#MYNAME&0FFh
    mov r3,#NAME_LEN
    call p4_field
    xget CUR
    xrl a,#NAME_LEN
    jz nr_x
    mov a,#'-'
    call put
nr_x:
    jmp row_out
    include "gkeys.inc"

    if $ > 0F00h
    error "titl.inc: page $E has run out"
    endif

    PAGE_TAIL
