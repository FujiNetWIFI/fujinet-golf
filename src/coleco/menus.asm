; menus.asm -- the title, the name (a wheel of letters: there is no
; keyboard) and the list of rooms. (src/menus.c's, for this machine.)

; title: until a button or a key.
title:  call    scr_words
        ld      d,3
ti_1:   push    de
        ld      e,INK_TITLE
        call    tx_colour
        pop     de
        inc     d
        ld      a,d
        cp      8
        jr      nz,ti_1
        ld      hl,ti_tab
ti_2:   ld      a,(hl)
        cp      $FF
        jr      z,ti_3
        ld      d,a
        inc     hl
        push    hl
        call    centre
        pop     hl
ti_4:   ld      a,(hl)                  ; past the string
        inc     hl
        or      a
        jr      nz,ti_4
        jr      ti_2
ti_3:   ld      d,20
        ld      e,INK_HILITE
        call    tx_colour
        ld      hl,s_fire
        ld      d,20
        call    centre
        call    scr_show
ti_5:   call    tick
        ld      a,(evbtn)
        or      a
        jr      nz,ti_6
        ld      a,(evkey)
        cp      K_NONE
        jr      z,ti_5
ti_6:   ld      a,UI_GO
        jp      cue

; a row, then its words; FFh ends
ti_tab: defb    4, "F U J I N E T   G O L F", 0
        defb    6, "EIGHT PLAYERS, ANY MACHINE", 0
        defb    11, "PICK A CLUB, FIND YOUR LINE,", 0
        defb    12, "AND MIND THE WATER.", 0
        defb    15, "COURSES BY EVERYONE:", 0
        defb    16, "BUILD YOUR OWN IN THE EDITOR.", 0
        defb    $FF
s_fire: defb    "PRESS FIRE", 0

; name_entry: myname from the wheel: the stick's up and down turn it, right
; or the button takes the letter, left takes one back, # is done.
        defc    NAME_COL = (COLS-NAME_LEN)/2
name_entry:
        call    scr_words
        ld      d,8
        ld      e,INK_HEAD
        call    tx_colour
        ld      hl,s_name
        ld      d,8
        call    centre
        ld      d,11
        ld      e,INK_HILITE
        call    tx_colour
        ld      hl,s_wheel1
        ld      d,16
        call    centre
        ld      hl,s_wheel2
        ld      d,18
        call    centre
        call    scr_show
        xor     a
        ld      (sel),a                 ; the wheel's place
        ld      hl,myname               ; how many letters there are already
        ld      b,0
ne_0:   ld      a,(hl)
        or      a
        jr      z,ne_1
        inc     hl
        inc     b
        jr      ne_0
ne_1:   ld      a,b
        ld      (t0),a                  ; t0: the name's length
ne_draw:
        ld      d,11                    ; the name, the wheel's letter after it
        ld      e,NAME_COL
        ld      b,NAME_LEN+1
        xor     a
        push    de
        push    bc
        call    tx_tint
        pop     bc
        pop     de
        call    tx_wipe
        ld      hl,myname
        ld      d,11
        ld      e,NAME_COL
        call    tx_put
        ld      a,(t0)
        cp      NAME_LEN
        jr      nc,ne_poll
        add     a,NAME_COL
        ld      e,a
        ld      d,11
        push    de
        ld      a,(sel)
        ld      c,a
        ld      b,0
        ld      hl,wheel
        add     hl,bc
        ld      a,(hl)
        ld      (linebuf),a
        xor     a
        ld      (linebuf+1),a
        ld      hl,linebuf
        call    tx_put
        pop     de
        ld      b,1
        ld      a,1
        call    tx_tint
ne_poll:
        call    tick
        ld      a,(evkey)
        cp      K_HASH
        jr      nz,ne_2
        ld      a,(t0)
        or      a
        ret     nz                      ; done (a name of one letter at least)
ne_2:   ld      a,(evdir)
        ld      c,a
        and     D_UP
        jr      z,ne_3
        ld      a,(sel)
        or      a
        jr      nz,ne_2a
        ld      a,WHEEL_N
ne_2a:  dec     a
        ld      (sel),a
        jr      ne_draw
ne_3:   ld      a,c
        and     D_DOWN
        jr      z,ne_4
        ld      a,(sel)
        inc     a
        cp      WHEEL_N
        jr      c,ne_3a
        xor     a
ne_3a:  ld      (sel),a
        jr      ne_draw
ne_4:   ld      a,c
        and     D_LEFT
        jr      z,ne_5
        ld      a,(t0)                  ; one back
        or      a
        jr      z,ne_poll
        dec     a
        ld      (t0),a
        ld      e,a
        ld      d,0
        ld      hl,myname
        add     hl,de
        ld      (hl),0
        jp      ne_draw
ne_5:   ld      a,c
        and     D_RIGHT
        jr      nz,ne_6
        ld      a,(evbtn)
        or      a
        jr      z,ne_poll
ne_6:   ld      a,(t0)                  ; take the letter
        cp      NAME_LEN
        jr      nc,ne_poll
        ld      e,a
        ld      d,0
        ld      hl,myname
        add     hl,de
        push    hl
        ld      a,(sel)
        ld      c,a
        ld      b,0
        ld      hl,wheel
        add     hl,bc
        ld      a,(hl)
        pop     hl
        ld      (hl),a
        inc     hl
        ld      (hl),0
        ld      hl,t0
        inc     (hl)
        ld      a,UI_TICK
        call    cue
        jp      ne_draw

wheel:  defb    "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
        defc    WHEEL_N = 36
s_name: defb    "WHAT'S YOUR NAME?", 0
s_wheel1: defb  "UP/DOWN: LETTER  FIRE: TAKE IT", 0
s_wheel2: defb  "LEFT: BACK   #: DONE", 0

; ---- going into a room ----
        defc    ASK_ROW = 9
; ask_play: to play, or to watch? The stick picks, FIRE takes. A = 1:
; watching says which; 0: '*', back.
ask_play:
        call    scr_words
        ld      d,ASK_ROW-4
        ld      e,INK_TITLE
        call    tx_colour
        ld      hl,s_going
        ld      d,ASK_ROW-4
        call    centre
        ld      hl,srvtbl
        ld      d,ASK_ROW-2
        call    centre
        ld      hl,s_askhow
        ld      d,ASK_ROW+5
        call    centre
        ld      hl,s_askback
        ld      d,ASK_ROW+7
        call    centre
        call    ap_rows
        call    scr_show
ap_1:   call    tick
        ld      a,(evkey)
        cp      K_STAR
        jr      z,ap_back
        ld      a,(evbtn)
        or      a
        jr      nz,ap_take
        ld      a,(evdir)
        ld      c,a
        and     D_UP|D_LEFT
        ld      b,0
        jr      nz,ap_2
        ld      a,c
        and     D_DOWN|D_RIGHT
        jr      z,ap_1
        inc     b
ap_2:   ld      a,(watching)
        cp      b
        jr      z,ap_1
        ld      a,b
        ld      (watching),a
        ld      a,UI_TICK
        call    cue
        call    ap_rows
        jr      ap_1
ap_take:
        ld      a,UI_GO
        call    cue
        ld      a,1
        ret
ap_back:
        xor     a
        ret
; ap_rows: PLAY and WATCH, the chosen one lit.
ap_rows:
        ld      a,(watching)
        or      a
        ld      de,ASK_ROW*256+INK_HILITE
        jr      z,ar_1
        ld      e,INK_TEXT
ar_1:   ld      hl,s_play
        call    row_at
        ld      a,(watching)
        or      a
        ld      de,(ASK_ROW+2)*256+INK_TEXT
        jr      z,ar_2
        ld      e,INK_HILITE
ar_2:   ld      hl,s_watch2
row_at: push    de
        push    hl
        call    tx_colour
        pop     hl
        pop     de
        jp      centre

s_going: defb   "GOING INTO", 0
s_play: defb    "  PLAY   ", 0
s_watch2: defb  "  WATCH  ", 0
s_askhow: defb  "STICK, THEN FIRE", 0
s_askback: defb "*: BACK", 0

; ---- the rooms ----
; room_list: the server's rooms: pick one. A = 1: srvtbl is it; 0: none, or
; '*'. (The records are in the VRAM where the STATE will be: net.asm f_room.)
room_list:
        ld      hl,s_asking
        ld      de,s_none
        ld      b,1
        call    message
        call    nopen
        or      a
        jp      z,rl_noans
        ld      a,$FF
        ld      (roomn),a
        xor     a
        ld      (roomhave),a
        ld      hl,0
        ld      (joint),hl
rl_ask: ld      a,(roomn)               ; asked again every ASK_AGAIN frames until it comes
        cp      $FF
        jr      nz,rl_1
        ld      a,(joint)
        and     63
        jr      nz,rl_1
        ld      a,(txf)
        or      TX_ROOMS
        ld      (txf),a
rl_1:   call    tick
        call    nstep
        ld      a,(nevt)
        and     EV_LOST
        jp      nz,rl_noans
        ld      hl,(joint)
        inc     hl
        ld      (joint),hl
        ld      a,h
        cp      600/256+1
        jp      nc,rl_noans
        ld      a,(roomn)
        cp      $FF
        jr      z,rl_ask
        or      a
        jp      z,rl_noans
        ld      b,a                     ; all of them in? (the low roomn bits of roomhave)
        xor     a
rl_2:   scf
        rla
        djnz    rl_2
        ld      b,a
        ld      a,(roomhave)
        and     b
        cp      b
        jr      nz,rl_ask
        ; the list
        call    scr_words
        ld      d,1
        ld      e,INK_TITLE
        call    tx_colour
        ld      hl,s_rooms
        ld      d,1
        call    centre
        ld      hl,s_roomhd
        ld      d,4
        ld      e,1
        call    tx_put
        ld      hl,s_roomhelp
        ld      d,21
        call    centre
        xor     a
        ld      (sel),a
        call    rl_rows
        call    scr_show
rl_poll:
        call    tick
        call    nstep
        ld      a,(nevt)
        and     EV_LOST
        jp      nz,rl_fail
        ld      a,(evkey)
        cp      K_STAR
        jp      z,rl_fail
        cp      K_HASH
        jr      z,rl_take
        ld      a,(evbtn)
        or      a
        jr      nz,rl_take
        ld      a,(evdir)
        ld      c,a
        and     D_UP
        jr      z,rl_3
        ld      a,(sel)
        or      a
        jr      z,rl_poll
        dec     a
        jr      rl_4
rl_3:   ld      a,c
        and     D_DOWN
        jr      z,rl_poll
        ld      a,(roomn)
        ld      b,a
        ld      a,(sel)
        inc     a
        cp      b
        jr      nc,rl_poll
rl_4:   ld      (sel),a
        ld      a,UI_TICK
        call    cue
        call    rl_rows
        jr      rl_poll
rl_take:
        ld      a,(sel)                 ; srvtbl: its id, in small letters
        call    room_get
        ld      hl,srvtbl
        ld      b,ROOM_LEN+1
rl_4a:  ld      (hl),0
        inc     hl
        djnz    rl_4a
        ld      hl,rbuf
        ld      de,srvtbl
        ld      b,ROOM_LEN
rl_5:   ld      a,(hl)
        or      a
        jr      z,rl_6
        cp      'A'
        jr      c,rl_5a
        cp      'Z'+1
        jr      nc,rl_5a
        add     a,$20
rl_5a:  ld      (de),a
        inc     hl
        inc     de
        djnz    rl_5
rl_6:   ld      a,UI_GO
        call    cue
        ld      a,1
        ret
rl_noans:
        ld      hl,s_noans
        ld      de,s_server
        ld      b,0
        call    message
rl_fail:
        xor     a
        ret

; room_get: room A's record into rbuf.
room_get:
        call    room_at
        ld      de,rbuf
        ld      bc,ROOM_REC
        jp      vcopy_out

; rl_rows: the rooms' rows, the chosen one highlighted.
rl_rows:
        xor     a
rr_1:   ld      (t0),a
        call    room_get
        call    lb_new
        ld      a,' '
        call    lb_ch
        ld      de,rbuf+8               ; its name
        ld      b,12
        call    lb_strn
        ld      a,14
        call    lb_to
        ld      a,(rbuf+20)             ; people of seats
        call    lb_num8
        ld      de,s_of
        call    lb_str
        ld      a,(rbuf+21)
        call    lb_num8
        ld      a,22
        call    lb_to
        ld      a,(rbuf+22)             ; its phase
        and     3
        ld      de,s_waiting
        jr      z,rr_2
        ld      de,s_onhole
        cp      PH_OVER
        jr      nz,rr_2
        ld      de,s_finish
rr_2:   call    lb_str
        ld      a,(rbuf+22)
        dec     a
        cp      2
        jr      nc,rr_3
        ld      a,' '                   ; (playing: which hole)
        call    lb_ch
        ld      a,(rbuf+23)
        call    lb_num8
rr_3:   ld      a,(t0)
        add     a,6
        ld      d,a
        ld      e,INK_TEXT
        ld      a,(sel)
        ld      b,a
        ld      a,(t0)
        cp      b
        jr      nz,rr_4
        ld      e,INK_HILITE
rr_4:   call    row_put
        ld      a,(roomn)
        ld      b,a
        ld      a,(t0)
        inc     a
        cp      b
        jr      c,rr_1
        ret

s_asking: defb  "ASKING FOR THE ROOMS", 0
s_none: defb    0
s_noans: defb   "NO ANSWER FROM", 0
s_server: defb  "THE SERVER", 0
s_rooms: defb   "FUJINET GOLF: THE ROOMS", 0
s_roomhd: defb  "ROOM         PLAYERS", 0
s_roomhelp: defb "UP/DOWN, THEN FIRE.  *: BACK", 0
s_of:   defb    " OF ", 0
s_waiting: defb "WAITING", 0
s_onhole: defb  "ON HOLE", 0
s_finish: defb  "FINISHING", 0
