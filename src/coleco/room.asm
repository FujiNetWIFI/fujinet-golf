; room.asm -- the waiting room (who is here, the course, the host's
; settings) and the scorecard, on a screen of words. (src/room.c's, for 32
; columns and a keypad.)

        defc    ROW_COURSE = 2
        defc    ROW_SEATS = 5
        defc    ROW_SETS = 14
        defc    ROW_HELP = 23
        defc    ROW_WATCH = ROW_SETS-1
        defc    ROW_YOU = ROW_SETS+N_SETTINGS
        defc    L_YOU = 1+N_SETTINGS    ; the bar's lines: the course, the settings,
        defc    N_LINES = L_YOU+1       ;  then playing or watching

; seat_get: seat A's record into sbuf (16 bytes: its name, flags, strokes,
; score against par, holes done ...). Keeps nothing.
seat_get:
        ld      l,a
        ld      h,0
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,hl
        ld      de,ST_V+O_SEATS
        add     hl,de
        ld      de,sbuf
        ld      bc,SEAT_REC
        jp      vcopy_out

; host: Z if we are the host.
host:   ld      a,(myseat)
        cp      NONE
        jr      z,ho_no
        ld      b,a
        ld      a,(st+O_HOST)
        cp      b
        ret
ho_no:  or      a                       ; (NZ)
        ret

; at: the line the bar is on (only the host's moves).
at:     call    host
        ld      a,L_YOU
        ret     nz
        ld      a,(cur)
        ret

; you_row: are we playing or watching, and how to change that (HL): row D, ink E.
you_row:
        push    de
        push    hl
        call    lb_new
        ld      a,(myseat)
        cp      NONE
        ld      de,s_youw
        jr      z,yr_1
        ld      de,s_youp
yr_1:   call    lb_str
        pop     de
        call    lb_str
        ld      a,(myseat)
        cp      NONE
        ld      de,s_toplay
        jr      z,yr_2
        ld      de,s_towatch
yr_2:   call    lb_str
        pop     de
        jp      row_put

; change: sit down, or stand up and watch. The next STATE says if there was
; a seat. (Our turn, should it still be ours after, is aimed afresh.)
change: ld      a,(myseat)
        cp      NONE
        ld      a,0
        jr      z,ch_1
        inc     a
ch_1:   ld      (watching),a
        or      a
        ld      a,ACT_LEAVE
        jr      nz,ch_2
        ld      a,ACT_SIT
ch_2:   ld      b,0
        call    nact
        xor     a
        ld      (typedn),a
        dec     a
        ld      (shot_key),a
        ld      a,UI_TICK
        jp      cue

; said: the server's words of row A, on row D, ink E (none: an empty row, plain).
said:   push    de
        push    af
        call    lb_new
        ld      a,' '
        call    lb_ch
        pop     af
        call    text_at
        pop     de
        ld      a,(hl)
        or      a
        jr      nz,sd_1
        ld      e,INK_TEXT
sd_1:   push    de
        ex      de,hl
        call    lb_str
        pop     de
        jp      row_put

; wait_text: who is watching.
wait_text:
        ld      d,ROW_WATCH
        ld      e,INK_TEXT
        ld      a,TEXT_WATCH
        jr      said

; a seat's row: its ink
seat_ink:
        defb    C_WHITE*16+C_MRED, C_WHITE*16+C_LBLUE, C_BLACK*16+C_DYELLOW, C_WHITE*16+C_MAGENTA
        defb    C_BLACK*16+C_CYAN, C_BLACK*16+C_GRAY, C_BLACK*16+C_LRED, C_BLACK*16+C_WHITE

wait_enter:
        call    scr_words
        call    lb_new
        ld      de,s_room
        call    lb_str
        ld      de,srvtbl
        call    lb_str
        ld      d,0
        ld      e,INK_TITLE
        call    row_put
        xor     a
        ld      (cur),a
        ld      (typedn),a
        ld      (pend),a
        ld      (asked),a
        call    wait_draw
        jp      scr_show

wait_state:
        ; fall into wait_draw

wait_draw:
        ; the course
        call    lb_new
        ld      de,s_course
        call    lb_str
        ld      a,(typedn)
        or      a
        jr      z,wd_1
        ld      hl,(typed)
        call    lb_num
        ld      de,s_typing
        call    lb_str
        jr      wd_2
wd_1:   ld      hl,(st+O_COURSE)
        call    lb_num
        ld      a,' '
        call    lb_ch
        ld      a,' '
        call    lb_ch
        ld      de,st+O_CNAME
        ld      b,COURSE_NAME
        call    lb_strn
wd_2:   ld      d,ROW_COURSE
        ld      e,INK_HEAD
        call    host
        jr      nz,wd_3
        ld      a,(cur)
        or      a
        jr      nz,wd_3
        ld      e,INK_HILITE
wd_3:   call    row_put
        call    lb_new
        ld      de,s_by
        call    lb_str
        ld      de,st+O_CAUTHOR
        ld      b,AUTHOR_LEN
        call    lb_strn
        ld      de,s_comma
        call    lb_str
        ld      a,(st+O_CHOLES)
        call    lb_num8
        ld      de,s_holespar
        call    lb_str
        ld      a,(st+O_CPAR)
        call    lb_num8
        ld      d,ROW_COURSE+1
        ld      e,INK_TEXT
        call    row_put
        ; the seats
        xor     a
wd_4:   ld      (t0),a
        call    seat_get
        call    lb_new
        ld      a,' '
        call    lb_ch
        ld      a,(t0)
        add     a,'1'
        call    lb_ch
        ld      a,' '
        call    lb_ch
        ld      e,INK_DIM
        ld      a,(sbuf+S_FLAGS)
        and     SF_USED
        jr      z,wd_7
        ld      de,sbuf+S_NAME
        ld      b,NAME_LEN
        call    lb_strn
        ld      a,13
        call    lb_to
        ld      a,(st+O_HOST)
        ld      b,a
        ld      a,(t0)
        cp      b
        jr      nz,wd_5
        ld      de,s_host
        call    lb_str
wd_5:   ld      a,(myseat)
        ld      b,a
        ld      a,(t0)
        cp      b
        jr      nz,wd_6
        ld      de,s_you
        call    lb_str
wd_6:   ld      a,(t0)
        ld      e,a
        ld      d,0
        ld      hl,seat_ink
        add     hl,de
        ld      e,(hl)
wd_7:   ld      a,(t0)
        add     a,ROW_SEATS
        ld      d,a
        call    row_put
        ld      a,(t0)
        inc     a
        cp      SEATS
        jr      c,wd_4
        ; the settings
        xor     a
wd_8:   ld      (t0),a
        call    lb_new
        ld      a,3
        call    lb_to
        ld      a,(t0)
        call    cat_label
        ld      a,16
        call    lb_to
        ld      a,(t0)
        ld      e,a
        ld      d,0
        ld      hl,st+O_SET
        add     hl,de
        ld      c,(hl)
        ld      a,(t0)
        call    cat_value
        ld      e,INK_TEXT
        call    host
        jr      nz,wd_9
        ld      a,(cur)
        dec     a
        ld      b,a
        ld      a,(t0)
        cp      b
        jr      nz,wd_9
        ld      e,INK_HILITE
wd_9:   ld      a,(t0)
        add     a,ROW_SETS
        ld      d,a
        call    row_put
        ld      a,(t0)
        inc     a
        cp      N_SETTINGS
        jr      c,wd_8
        ; playing or watching, and who is watching
        call    at
        cp      L_YOU
        ld      e,INK_TEXT
        jr      nz,wd_y
        ld      e,INK_HILITE
wd_y:   ld      d,ROW_YOU
        ld      hl,s_howwait
        call    you_row
        call    wait_text
        ; what to do
        call    host                    ; (one row: eight settings and our line are above)
        ld      hl,s_help
        jr      z,wd_12
        ld      hl,s_watching
        ld      a,(myseat)
        cp      NONE
        jr      z,wd_12
        ld      hl,s_waithost
wd_12:  ld      d,ROW_HELP
        ld      e,INK_HEAD
        jp      row_str

; wait_esc: '*': a number being typed is dropped (A = 1); else 0: the room is left.
wait_esc:
        ld      a,(typedn)
        or      a
        ret     z
        xor     a
        ld      (typedn),a
        call    wait_draw
        ld      a,1
        ret

; neighbour: the course next to ours in the list: A = 1 the next, 0 the one
; before. HL = its number, or 0: not known (yet).
neighbour:
        ld      (t1),a
        ld      a,(cn)
        cp      $FF
        jr      z,nb_none
        or      a
        jr      z,nb_none
        ld      b,a                     ; where ours is in the page
        ld      c,0
        ld      hl,cnum
nb_1:   ld      e,(hl)
        inc     hl
        ld      d,(hl)
        inc     hl
        push    hl
        ld      hl,(st+O_COURSE)
        or      a
        sbc     hl,de
        pop     hl
        jr      z,nb_2
        inc     c
        djnz    nb_1
        ld      hl,(cnum)               ; not on this page: its first
        ret
nb_2:   ld      a,(t1)
        or      a
        jr      z,nb_back
        ld      a,(cn)                  ; the next: on the page?
        ld      b,a
        ld      a,c
        inc     a
        cp      b
        jr      nc,nb_page
nb_at:  add     a,a
        ld      e,a
        ld      d,0
        ld      hl,cnum
        add     hl,de
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        ret
nb_page:
        ld      hl,(cfirst)             ; the next page, if there is one
        ld      a,(cn)
        ld      e,a
        ld      d,0
        add     hl,de
        ld      de,(ctotal)
        or      a
        sbc     hl,de
        jr      nc,nb_none
        ld      hl,(cfirst)
        ld      de,8
        add     hl,de
        call    ncourses
        ld      a,1
        ld      (pend),a
        jr      nb_none
nb_back:
        ld      a,c
        or      a
        jr      z,nb_prev
        dec     a
        jr      nb_at
nb_prev:
        ld      hl,(cfirst)             ; the page before, if there is one
        ld      a,h
        or      l
        jr      z,nb_none
        ld      de,-8
        add     hl,de
        jr      c,nb_p1
        ld      hl,0
nb_p1:  call    ncourses
        ld      a,2
        ld      (pend),a
nb_none:
        ld      hl,0
        ret

; pick: the host picks course HL (0: nothing).
pick:   ld      a,h
        or      l
        ret     z
        ld      (aarg),hl
        ld      hl,aarg
        ld      b,2
        ld      a,ACT_COURSE
        call    nact
        ld      a,UI_TICK
        jp      cue

wait_frame:
        ld      a,(evdir)               ; left or right on our own line: play, or watch
        and     D_LEFT|D_RIGHT
        jr      z,wf_0
        call    at
        cp      L_YOU
        jp      z,change
wf_0:   call    host
        ret     nz
        ld      a,(asked)               ; the host wants the list of courses
        or      a
        jr      nz,wf_1
        inc     a
        ld      (asked),a
        ld      hl,0
        call    ncourses
wf_1:   ld      a,(pend)                ; the page we stepped onto came
        or      a
        jr      z,wf_2
        ld      a,(cn)
        cp      $FF
        jr      z,wf_2
        or      a
        jr      z,wf_1a
        ld      b,a
        ld      a,(pend)
        dec     a
        ld      a,0
        jr      z,wf_1b                 ; (stepped forward: its first)
        ld      a,b
        dec     a                       ; (back: its last)
wf_1b:  add     a,a
        ld      e,a
        ld      d,0
        ld      hl,cnum
        add     hl,de
        ld      a,(hl)
        inc     hl
        ld      h,(hl)
        ld      l,a
        call    pick
wf_1a:  xor     a
        ld      (pend),a
wf_2:   ld      a,(evkey)
        cp      10
        jr      nc,wf_3
        ld      c,a                     ; a digit: the course's number, typed
        ld      a,(typedn)
        cp      4
        ret     nc
        or      a
        ld      hl,0
        jr      z,wf_2a
        ld      hl,(typed)
        add     hl,hl                   ; x10
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,hl
        add     hl,de
wf_2a:  ld      b,0
        add     hl,bc
        ld      (typed),hl
        ld      hl,typedn
        inc     (hl)
        xor     a
        ld      (cur),a
        jp      wait_draw
wf_3:   cp      K_HASH
        jr      z,wf_go
        ld      a,(evbtn)
        or      a
        jr      z,wf_4
wf_go:  ld      a,(typedn)              ; the number typed is picked; else the round starts
        or      a
        jr      z,wf_start
        ld      hl,(typed)
        call    pick
        xor     a
        ld      (typedn),a
        jp      wait_draw
wf_start:
        ld      a,ACT_START
        ld      b,0
        call    nact
        ld      a,UI_GO
        jp      cue
wf_4:   ld      a,(evdir)
        ld      c,a
        and     D_UP
        jr      z,wf_5
        ld      a,(cur)
        or      a
        ret     z
        dec     a
        jr      wf_cur
wf_5:   ld      a,c
        and     D_DOWN
        jr      z,wf_6
        ld      a,(cur)
        inc     a
        cp      N_LINES
        ret     nc
wf_cur: ld      (cur),a
        xor     a
        ld      (typedn),a
        ld      a,UI_TICK
        call    cue
        jp      wait_draw
wf_6:   ld      a,c
        and     D_LEFT|D_RIGHT
        ret     z
        ld      a,(cur)
        or      a
        jr      nz,wf_set
        ld      a,c                     ; the course line: the list's next or the one before
        and     D_RIGHT
        jr      z,wf_6a
        ld      a,1
wf_6a:  call    neighbour
        jp      pick
wf_set: dec     a                       ; a setting: its next choice, or the one before
        ld      (aarg),a
        ld      e,a
        ld      d,0
        ld      hl,st+O_SET
        add     hl,de
        ld      b,(hl)                  ; B: its value now
        push    bc
        call    cat_count
        pop     bc
        ld      e,a                     ; E: how many choices
        ld      a,c
        and     D_RIGHT
        jr      z,wf_dn
        ld      a,b
        inc     a
        cp      e
        jr      c,wf_put
        xor     a
        jr      wf_put
wf_dn:  ld      a,b
        or      a
        jr      nz,wf_dn1
        ld      a,e
wf_dn1: dec     a
wf_put: ld      (aarg+1),a
        ld      hl,aarg                 ; (the setting, its value)
        ld      b,2
        ld      a,ACT_SET
        call    nact
        ld      a,UI_TICK
        jp      cue

s_room: defb    " FUJINET GOLF: ROOM ", 0
s_course: defb  " COURSE ", 0
s_typing: defb  "_   (#)", 0
s_by:   defb    " BY ", 0
s_comma: defb   ", ", 0
s_holespar: defb " HOLES, PAR ", 0
s_host: defb    "HOST ", 0
s_you:  defb    "(YOU)", 0
s_help: defb    " FIRE:PLAY STICK:SET 0-9:COURSE", 0
s_youp: defb    " YOU: PLAYING ", 0
s_youw: defb    " YOU: WATCHING", 0
s_howwait: defb "  STICK <>: ", 0
s_toplay: defb  "PLAY", 0
s_towatch: defb "WATCH", 0
s_watching: defb " *: LEAVE", 0
s_waithost: defb " WAIT FOR THE HOST.  *: LEAVE", 0
