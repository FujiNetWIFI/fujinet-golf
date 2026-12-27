; card.asm -- the scorecard: six holes across the 32 columns, on as many
; pages as that takes. (src/room.c's, for this machine.)

        defc    CARD_PER = 6
        defc    CARD_END = 28           ; where the score against par is
        defc    CARD_TALK = 14          ; the commentary, us, who is watching
        defc    CARD_YOU = 16
        defc    CARD_WATCH = 17

; card_draw: the card as the STATE has it.
card_draw:
        ; the title: the course, and how far the round is
        call    lb_new
        ld      a,' '
        call    lb_ch
        ld      de,st+O_CNAME
        ld      b,COURSE_NAME
        call    lb_strn
        ld      a,(st+O_PHASE)
        cp      PH_OVER
        jr      nz,cd_1
        ld      de,s_final
        call    lb_str
        jr      cd_2
cd_1:   ld      de,s_after
        call    lb_str
        ld      a,(st+O_PHASE)
        cp      PH_CARD
        ld      a,(st+O_ROUND_AT)
        jr      nz,cd_1a
        inc     a
cd_1a:  call    lb_num8
        ld      de,s_of
        call    lb_str
        ld      a,(st+O_ROUND_OF)
        call    lb_num8
cd_2:   ld      d,0
        ld      e,INK_TITLE
        call    row_put
        ; the page: holes cfrom to cto-1
        ld      a,(page)
        ld      b,a
        add     a,a
        add     a,b
        add     a,a                     ; x6
        ld      (cfrom),a
        add     a,CARD_PER
        ld      b,a
        ld      a,(st+O_ROUND_OF)
        cp      b
        jr      c,cd_3
        ld      a,b
cd_3:   ld      (cto),a
        ; HOLE and PAR
        call    lb_new
        ld      de,s_hole
        call    lb_str
        ld      a,(cfrom)
cd_4:   push    af
        inc     a
        call    two
        pop     af
        inc     a
        ld      hl,cto
        cp      (hl)
        jr      c,cd_4
        ld      d,2
        ld      e,INK_HEAD
        call    row_put
        call    cd_pars                 ; the pars of the page into cbuf
        call    lb_new
        ld      de,s_par
        call    lb_str
        ld      hl,cbuf
        call    cd_nums
        ld      d,3
        ld      e,INK_HEAD
        call    row_put
        ; the leader: the lowest score against par of those who have played
        ; the most holes
        xor     a
        ld      (cfull),a
        ld      a,$7F
        ld      (cbest),a
        xor     a
cd_5:   ld      (t0),a
        call    seat_get
        ld      a,(sbuf+S_FLAGS)
        and     SF_USED
        jr      z,cd_6
        ld      a,(cfull)
        ld      b,a
        ld      a,(sbuf+S_THRU)
        cp      b
        jr      c,cd_6
        ld      (cfull),a
cd_6:   ld      a,(t0)
        inc     a
        cp      SEATS
        jr      c,cd_5
        xor     a
cd_7:   ld      (t0),a
        call    seat_get
        ld      a,(sbuf+S_FLAGS)
        and     SF_USED
        jr      z,cd_8
        ld      a,(cfull)
        ld      b,a
        ld      a,(sbuf+S_THRU)
        cp      b
        jr      nz,cd_8
        ld      a,(cbest)               ; signed: sbuf's less than the best so far?
        ld      b,a
        ld      a,(sbuf+S_TO_PAR)
        sub     b
        jp      pe,cd_7a
        jp      p,cd_8
        jr      cd_7b
cd_7a:  jp      m,cd_8
cd_7b:  ld      a,(sbuf+S_TO_PAR)
        ld      (cbest),a
cd_8:   ld      a,(t0)
        inc     a
        cp      SEATS
        jr      c,cd_7
        ; a row a seat
        xor     a
cd_9:   ld      (t0),a
        call    seat_get
        call    lb_new
        ld      e,INK_DIM
        ld      a,(sbuf+S_FLAGS)
        and     SF_USED
        jp      z,cd_13
        ld      a,' '
        call    lb_ch
        ld      de,sbuf+S_NAME
        ld      b,NAME_LEN
        call    lb_strn
        ld      a,9
        call    lb_to
        call    cd_strokes              ; this seat's strokes on the page into cbuf
        ld      hl,cbuf
        call    cd_dots
        ld      a,CARD_END
        call    lb_to
        ld      a,(sbuf+S_TO_PAR)       ; against par: E, +n, -n
        or      a
        jr      nz,cd_10
        ld      de,s_even
        call    lb_str
        jr      cd_11
cd_10:  push    af
        ld      a,' '
        call    lb_ch
        pop     af
        push    af
        ld      a,'+'
        jp      p,cd_10a
        ld      a,'-'
cd_10a: call    lb_ch
        pop     af
        jp      p,cd_10b
        neg
cd_10b: call    lb_num8
cd_11:  ld      e,INK_TEXT              ; the leader's row is lit; ours is in our colour
        ld      a,(myseat)
        ld      b,a
        ld      a,(t0)
        cp      b
        jr      nz,cd_12
        ld      e,a
        ld      d,0
        ld      hl,seat_ink
        add     hl,de
        ld      e,(hl)
cd_12:  ld      a,(cfull)
        or      a
        jr      z,cd_13
        ld      b,a
        ld      a,(sbuf+S_THRU)
        cp      b
        jr      nz,cd_13
        ld      a,(cbest)
        ld      b,a
        ld      a,(sbuf+S_TO_PAR)
        cp      b
        jr      nz,cd_13
        ld      e,INK_HILITE
cd_13:  ld      a,(t0)
        add     a,5
        ld      d,a
        call    row_put
        ld      a,(t0)
        inc     a
        cp      SEATS
        jp      c,cd_9
        ld      hl,s_howcard
        ld      d,CARD_YOU
        ld      e,INK_TEXT
        call    you_row
        call    card_text
        ; what to do
        ld      a,(st+O_ROUND_OF)
        cp      CARD_PER+1
        ld      a,0
        jr      c,cd_14
        inc     a
cd_14:  ld      (t1),a                  ; t1: more pages than one
        ld      a,(st+O_PHASE)
        cp      PH_PLAY
        jr      nz,cd_15
        ld      hl,s_cback
        ld      a,(t1)
        or      a
        jr      z,cd_17
        ld      hl,s_cmore
        jr      cd_17
cd_15:  ld      hl,s_cwait
        ld      a,(myseat)
        cp      NONE
        jr      z,cd_17
        ld      a,(sentd)
        or      a
        jr      nz,cd_17
        ld      hl,s_cgo
        ld      a,(t1)
        or      a
        jr      z,cd_17
        ld      hl,s_cgomore
cd_17:  ld      d,ROW_HELP
        ld      e,INK_HEAD
        jp      row_str

; card_text: the server's words on the card.
card_text:
        ld      d,CARD_TALK
        ld      e,INK_HEAD
        ld      a,TEXT_TALK
        call    said
        ld      d,CARD_WATCH
        ld      e,INK_TEXT
        ld      a,TEXT_WATCH
        jp      said

; two: A in three columns, right-aligned, onto the row.
two:    push    af
        ld      a,' '
        call    lb_ch
        pop     af
        cp      10
        jr      nc,tw_1
        push    af
        ld      a,' '
        call    lb_ch
        pop     af
tw_1:   jp      lb_num8

; cd_nums: the page's numbers at HL (cto - cfrom of them), three columns each.
cd_nums:
        ld      a,(cfrom)
cn_1:   push    af
        ld      a,(hl)
        inc     hl
        push    hl
        call    two
        pop     hl
        pop     af
        inc     a
        ld      b,a
        ld      a,(cto)
        ld      c,a
        ld      a,b
        cp      c
        jr      c,cn_1
        ret

; cd_dots: the same, a hole not played yet as a dot.
cd_dots:
        ld      a,(cfrom)
cq_1:   push    af
        ld      a,(hl)
        inc     hl
        push    hl
        or      a
        jr      nz,cq_2
        ld      de,s_dot
        call    lb_str
        jr      cq_3
cq_2:   call    two
cq_3:   pop     hl
        pop     af
        inc     a
        ld      b,a
        ld      a,(cto)
        ld      c,a
        ld      a,b
        cp      c
        jr      c,cq_1
        ret

; cd_pars: the page's pars into cbuf. cd_strokes: seat t0's strokes.
cd_pars:
        ld      hl,ST_V+O_CARD_PAR
        jr      cd_get
cd_strokes:
        ld      a,(t0)                  ; ST_V + O_CARD + seat * MAX_HOLES
        ld      l,a
        ld      h,0
        add     hl,hl
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,de                   ; x18
        ld      de,ST_V+O_CARD
        add     hl,de
cd_get: ld      a,(cfrom)
        ld      e,a
        ld      d,0
        add     hl,de
        ld      de,cbuf
        ld      bc,CARD_PER
        jp      vcopy_out

card_enter:
        call    scr_words
        ld      a,(st+O_ROUND_AT)       ; the page the round is on
        ld      b,0
ce_p:   sub     CARD_PER
        jr      c,ce_q
        inc     b
        jr      ce_p
ce_q:   ld      a,b
        ld      (page),a
        xor     a
        ld      (sentd),a
        call    card_draw
        call    scr_show
        ld      a,(st+O_PHASE)
        cp      PH_OVER
        ret     nz
        ld      a,UI_TURN
        jp      cue

card_frame:
        ld      a,(play_auto)           ; (the rigs: the card passed for us)
        cp      2
        jr      nz,cf_0
        ld      a,(st+O_PHASE)
        cp      PH_PLAY
        jr      z,cf_0
        ld      a,(sentd)
        or      a
        jr      nz,cf_0
        inc     a
        ld      (evbtn),a
cf_0:   ld      a,(evdir)
        ld      c,a
        and     D_RIGHT
        jr      z,cf_2
        ld      a,(page)                ; the next page; past the last, the first
        inc     a
        ld      b,a
        add     a,a
        add     a,b
        add     a,a
        ld      b,a
        ld      a,(st+O_ROUND_OF)
        dec     a
        cp      b
        ld      a,(page)
        jr      c,cf_1
        inc     a
        jr      cf_pg
cf_1:   or      a
        jr      z,cf_3
        xor     a
        jr      cf_pg
cf_2:   ld      a,c
        and     D_LEFT
        jr      z,cf_3
        ld      a,(page)
        or      a
        jr      z,cf_3
        dec     a
cf_pg:  ld      (page),a
        call    card_draw
cf_3:   ld      a,(evdir)               ; up or down: play, or watch
        and     D_UP|D_DOWN
        call    nz,change
        ld      a,(evbtn)
        or      a
        jr      nz,cf_4
        ld      a,(evkey)
        cp      K_HASH
        ret     nz
cf_4:   ld      a,(st+O_PHASE)          ; seen: go on (not while the hole is played: there
        cp      PH_PLAY                 ; the card was asked for, and the button closes it)
        ret     z
        ld      a,(myseat)
        cp      NONE
        ret     z
        ld      a,(sentd)
        or      a
        ret     nz
        inc     a
        ld      (sentd),a
        ld      a,ACT_DONE
        ld      b,0
        call    nact
        ld      a,UI_SELECT
        call    cue
        jp      card_draw

s_final: defb   ": FINAL SCORES", 0
s_after: defb   ": AFTER ", 0
s_howcard: defb "  UP/DOWN: ", 0
s_hole: defb    " HOLE    ", 0
s_par:  defb    " PAR     ", 0
s_even: defb    "  E", 0
s_dot:  defb    "  .", 0
s_cback: defb   " #: BACK TO THE HOLE", 0
s_cmore: defb   " STICK: MORE HOLES   #: BACK", 0
s_cwait: defb   " WAITING FOR THE OTHERS", 0
s_cgo:  defb    " FIRE: GO ON", 0
s_cgomore: defb " FIRE: GO ON  STICK: MORE HOLES", 0
