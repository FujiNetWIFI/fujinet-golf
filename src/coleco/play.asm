; play.asm -- a hole: the picture the server drew, the words around it, the
; aim, the club, the swing gauge and the shot's flight. (src/play.c's, for
; this machine: its comments say why things are as they are.)
;
; The gauge: FIRE starts it rising, FIRE again takes the power where it is
; (past 100 is an overswing), then a mark falls back to the line and a
; third FIRE on the line hits the ball straight: early hooks it, late
; slices it. It is timed in sixtieths of a second.
;
; There is one bitmap and no RAM to keep a scene in: when the picture has
; been covered by words (the scorecard asked for in the middle of a hole)
; the server is asked for it again (pic_screen).

        defc    P_IDLE = 0
        defc    P_AIM = 1
        defc    P_UP = 2
        defc    P_DOWN = 3
        defc    P_SENT = 4
        defc    BAR_SPEED = $180        ; the gauge's rows a sixtieth, 8.8: the line to 100% in a second
        defc    SNAP_LATE = 8           ; this late (or early) is the whole mistake, sixtieths
        defc    AIM_STEP = 4            ; quarter pixels a step
        defc    AIM_FIRST = 12          ; sixtieths the stick is held before the mark runs
        defc    SWING_FRAMES = 10       ; the golfer's downswing
        defc    EDGE_HOLD = 24          ; the stick held at the picture's edge this long turns the view
        defc    PBAR_MAX = 99           ; (src/tms9918/tbar.asm's BAR_MAX, BAR_LOW)
        defc    PBAR_LOW = 30
        defc    R_WHO = 1               ; the rows of words under the picture
        defc    R_DIST = 2
        defc    R_CLUB = 3
        defc    R_FALL = 4
        defc    R_MSG = 5
        defc    R_HELP = 6
        defc    C_WIND = 22

; mine: Z if the shot is ours.
mine:   ld      a,(myseat)
        cp      NONE
        jr      z,mi_no
        ld      b,a
        ld      a,(st+O_SUBJECT)
        cp      b
        ret
mi_no:  or      a
        ret

; ready: NZ (A = 1) if the scene the server means is here, whole, and a view.
ready:  ld      a,(_view_whole)
        or      a
        ret     z
        ld      a,(st+O_SV)
        ld      b,a
        ld      a,(_view_sv)
        cp      b
        jr      nz,rd_no
        ld      a,(_view_hdr+SN_KIND)
        cp      SK_MAP
        jr      z,rd_no
        ld      a,1
        or      a
        ret
rd_no:  xor     a
        ret

; ---- the words ----
; hrow: the row made (util.asm lb_*) is the picture's row A of words (0
; above it, 1-6 under), all 32 columns of it. A row that is there already
; (by its sum) is not drawn again: a STATE comes often, and a row is 256
; bytes of VRAM.
hrow:   ld      (hr_n),a
        ld      a,COLS
        call    lb_to
        ld      de,linebuf
        ld      hl,0                    ; L, H: Fletcher's two sums
        ld      b,COLS
hr_1:   ld      a,(de)
        add     a,l
        ld      l,a
        add     a,h
        ld      h,a
        inc     de
        djnz    hr_1
        ld      a,h                     ; (0 is "nothing drawn")
        or      l
        jr      nz,hr_2
        inc     l
hr_2:   ex      de,hl
        ld      a,(hr_n)
        add     a,a
        ld      c,a
        ld      b,0
        ld      hl,hsum
        add     hl,bc
        ld      a,(hl)
        cp      e
        jr      nz,hr_3
        inc     hl
        ld      a,(hl)
        dec     hl
        cp      d
        ret     z
hr_3:   ld      (hl),e
        inc     hl
        ld      (hl),d
        ld      a,(hr_n)
        or      a
        jr      z,hr_4
        add     a,HUD_ROW1-1
hr_4:   ld      d,a
        ld      e,0
        ld      hl,linebuf
        jp      tx_put

; arrow: the arrow for direction A (sixteenths of a turn) onto the row.
arrow:  inc     a
        srl     a
        and     7
        add     a,a
        ld      e,a
        ld      d,0
        ld      hl,arrows
        add     hl,de
        ld      a,(hl)
        push    hl
        call    lb_ch
        pop     hl
        inc     hl
        ld      a,(hl)
        jp      lb_ch
arrows: defb    $1C, ' ', $1C, $1F, $1F, ' ', $1D, $1F, $1D, ' ', $1E, $1D, $1E, ' ', $1E, $1C

; theclub: the club shown, in A: ours while we aim, else the STATE's.
theclub:
        ld      a,(pmode)
        or      a
        ld      a,(st+O_CLUB)
        ret     z
        ld      a,(club)
        ret

; hud: the hole, whose shot it is, the distance and the lie, the club, the
; green's fall.
hud:    call    lb_new
        ld      de,p_hole
        call    lb_str
        ld      a,(st+O_HOLE)
        call    lb_num8
        ld      de,p_par
        call    lb_str
        ld      a,(st+O_PAR)
        call    lb_num8
        ld      a,' '
        call    lb_ch
        ld      hl,(st+O_YARDS)
        call    lb_num
        ld      de,p_yds
        call    lb_str
        ld      a,C_WIND
        call    lb_to
        ld      a,(st+O_WIND_MPH)
        or      a
        jr      z,hu_calm
        ld      de,p_wind
        call    lb_str
        ld      a,(st+O_WIND_MPH)
        call    lb_num8
        ld      a,' '
        call    lb_ch
        ld      a,(st+O_WIND_DIR)
        call    arrow
        jr      hu_1
hu_calm:
        ld      de,p_calm
        call    lb_str
hu_1:   xor     a
        call    hrow
        ld      a,(st+O_SUBJECT)
        cp      NONE
        jr      nz,hu_2
        call    lb_new                  ; nobody's shot
        ld      a,(_view_hdr+SN_KIND)
        cp      SK_MAP
        jr      nz,hu_1a
        ld      de,p_above
        call    lb_str
hu_1a:  ld      a,R_WHO
        call    hrow
        call    lb_new
        ld      a,R_DIST
        call    hrow
        call    lb_new
        ld      a,R_CLUB
        call    hrow
        call    lb_new
        ld      a,R_FALL
        jp      hrow
hu_2:   call    lb_new
        ld      a,' '
        call    lb_ch
        call    mine
        jr      nz,hu_3
        ld      de,p_your
        call    lb_str
        jr      hu_4
hu_3:   ld      a,(st+O_SUBJECT)
        call    seat_get
        ld      de,sbuf+S_NAME
        ld      b,NAME_LEN
        call    lb_strn
        ld      de,p_s
        call    lb_str
hu_4:   ld      de,p_shot
        call    lb_str
        ld      a,(st+O_STROKE)
        call    lb_num8
        ld      a,(st+O_CLOCK)          ; the shot clock, at the row's end
        cp      $FF
        jr      z,hu_5
        ld      a,(st+O_SUB)
        cp      SS_AIM
        jr      nz,hu_5
        ld      a,COLS-3
        call    lb_to
        ld      a,(st+O_CLOCK)
        call    lb_num8
hu_5:   ld      a,R_WHO
        call    hrow
        call    lb_new                  ; how far, from what
        ld      a,' '
        call    lb_ch
        ld      hl,(st+O_DIST)
        call    lb_num
        ld      de,p_yards
        ld      a,(st+O_UNIT)
        or      a
        jr      z,hu_6
        ld      de,p_feet
hu_6:   call    lb_str
        ld      a,(st+O_LIE)
        call    cat_lie
        ld      a,R_DIST
        call    hrow
        call    lb_new                  ; the club, and what it carries
        ld      de,p_club
        call    lb_str
        call    theclub
        call    cat_club
        ld      a,(st+O_PUTT_FT)
        or      a
        jr      z,hu_7
        call    cat_nclubs
        dec     a
        ld      c,a
        call    theclub
        cp      c
        jr      nz,hu_7
        ld      de,p_baris
        call    lb_str
        ld      a,(st+O_PUTT_FT)
        call    lb_num8
        ld      de,p_feet2
        call    lb_str
        jr      hu_8
hu_7:   ld      de,p_two
        call    lb_str
        call    theclub
        call    cat_carry
        call    lb_num
        ld      de,p_yards2
        call    lb_str
hu_8:   ld      a,R_CLUB
        call    hrow
        call    lb_new                  ; the green's fall
        ld      a,(st+O_FALL_PCT)
        or      a
        jr      z,hu_9
        ld      a,(st+O_UNIT)
        or      a
        jr      z,hu_9
        ld      de,p_falls
        call    lb_str
        ld      a,(st+O_FALL_DIR)
        call    arrow
        ld      a,' '
        call    lb_ch
        ld      a,(st+O_FALL_PCT)       ; tenths of a per cent
        ld      l,a
        ld      h,0
        call    div10
        push    af
        ld      a,l
        add     a,'0'
        call    lb_ch
        ld      a,'.'
        call    lb_ch
        pop     af
        add     a,'0'
        call    lb_ch
hu_9:   ld      a,R_FALL
        jp      hrow

; msgrow: what to do (its own row), and the last thing that happened.
msgrow: ld      a,(card_up)             ; (the card has the screen: a shot may arrive)
        or      a
        ret     nz
        ld      a,(pmode)
        ld      de,p_aimhelp
        cp      P_AIM
        jr      z,mr_1
        ld      de,p_take
        cp      P_UP
        jr      z,mr_1
        ld      de,p_online
        cp      P_DOWN
        jr      z,mr_1
        ld      de,p_none
mr_1:   push    de
        call    lb_new
        pop     de
        call    lb_str
        ld      a,R_HELP
        call    hrow
        ld      a,(pmode)
        cp      P_UP
        jr      z,mr_2
        cp      P_DOWN
        jr      nz,mr_3
mr_2:   call    power_row
mr_3:   call    lb_new
        ld      a,(ntext)               ; the commentary, in the server's words
        or      a
        jr      z,mr_4
        ld      a,' '
        call    lb_ch
        ld      de,ntext
        call    lb_str
        jr      mr_9
mr_4:   ld      a,(st+O_MSG)
        or      a
        jr      z,mr_9
        ld      a,(st+O_MSG_SEAT)
        cp      SEATS
        jr      nc,mr_9
        call    seat_get
        ld      a,' '
        call    lb_ch
        ld      de,sbuf+S_NAME
        ld      b,NAME_LEN
        call    lb_strn
        ld      de,p_colon
        call    lb_str
        ld      a,(st+O_MSG)
        call    cat_msg
        ld      hl,(st+O_MSG_VAL)
        ld      a,h
        or      l
        jr      z,mr_9
        ld      a,(st+O_MSG)
        cp      MSG_GIMME
        jr      nc,mr_9
        ld      de,p_comma
        call    lb_str
        ld      hl,(st+O_MSG_VAL)
        call    lb_num
        ld      de,p_yards2
        call    lb_str
mr_9:   ld      a,R_MSG
        jp      hrow

; play_text: new words of the server's.
play_text:
        ld      a,(card_up)
        or      a
        jp      nz,card_text
        jp      msgrow

; power_row: the power's number alone, where msgrow's line left room for it.
power_row:
        ld      a,(level)
        ld      hl,linebuf
        ld      (hl),' '
        cp      100
        jr      c,po_1
        ld      (hl),'1'
        sub     100
po_1:   inc     hl
        ld      b,'0'
po_2:   cp      10
        jr      c,po_3
        sub     10
        inc     b
        jr      po_2
po_3:   ld      c,a                     ; C: the ones
        ld      a,b
        cp      '0'
        jr      nz,po_4
        ld      a,(linebuf)
        cp      ' '
        ld      a,b
        jr      nz,po_4
        ld      a,' '
po_4:   ld      (hl),a
        inc     hl
        ld      a,c
        add     a,'0'
        ld      (hl),a
        inc     hl
        ld      (hl),0
        ld      hl,linebuf
        ld      d,HUD_ROW1-1+R_HELP
        ld      e,7
        jp      tx_put

; ---- the things on the picture ----
; show_aim: the aim mark where it is, or nowhere.
show_aim:
        call    ready
        jr      z,sh_hide
        ld      a,(st+O_SUBJECT)
        cp      NONE
        jr      z,sh_hide
        ld      a,(pmode)
        or      a
        jr      nz,sh_ours
        ld      a,(st+O_SUB)
        cp      SS_AIM
        jr      nz,sh_hide
        ld      hl,(st+O_AIMX)
        jr      sh_put
sh_ours:
        ld      hl,(aim)
sh_put: ld      a,(_view_hdr+SN_AIMROW)
        ld      d,a
        jp      sp_aim
sh_hide:
        ld      hl,0
        ld      d,$FF
        jp      sp_aim

; pose: the golfer in pose A (his top in the colour of whose shot it is).
pose:   ld      hl,posed
        cp      (hl)
        ret     z
        ld      (hl),a
        ld      c,a
        ld      a,(st+O_SUBJECT)
        ld      (posed_s),a
        ld      a,(_view_hdr+SN_KIND)
        or      a                       ; (SK_VIEW is 0)
        ret     nz
        ld      hl,(_view_hdr+SN_BALLX)
        ld      a,h
        and     l
        inc     a
        ret     z                       ; no ball in the picture
        ld      e,C_WHITE
        ld      a,(st+O_SUBJECT)
        cp      SEATS
        jr      nc,pz_1
        push    hl
        ld      l,a
        ld      h,0
        ld      de,seat_ink
        add     hl,de
        ld      a,(hl)
        and     15
        ld      e,a
        pop     hl
pz_1:   ld      a,(_view_hdr+SN_BALLY)
        ld      d,a
        ld      a,c
        jp      sp_golfer

; place: the scene is whole: the pin, the ball and the golfer go on it.
place:  ld      a,(_view_sv)
        ld      (placed),a
        call    bar_off
        ld      a,$FF
        ld      hl,0
        ld      de,0
        call    sp_golfer
        ld      a,(_view_hdr+SN_KIND)
        cp      SK_MAP
        jr      nz,pl_view
        ld      hl,(_view_hdr+SN_PINX)  ; the map: the pin, and our ball
        ld      a,(_view_hdr+SN_PINY)
        ld      d,a
        ld      e,5
        call    sp_pin
        ld      hl,0
        ld      d,$FF
        call    sp_aim
        ld      a,(myseat)
        cp      NONE
        ret     z
        call    seat_get
        ld      a,(sbuf+S_FLAGS)
        and     SF_USED
        ret     z
        ld      hl,(sbuf+S_MAPX)
        ld      a,(sbuf+S_MAPY)
        ld      d,a
        ld      e,2
        ld      b,$FF
        jp      sp_ball
pl_view:
        ld      hl,(_view_hdr+SN_PINX)
        ld      a,(_view_hdr+SN_PINY)
        ld      d,a
        ld      a,(_view_hdr+SN_PINH)
        ld      e,a
        call    sp_pin
        ld      a,$FF
        ld      (posed),a
        ld      hl,(_view_hdr+SN_BALLX)
        ld      a,h
        and     l
        inc     a
        jr      z,pl_1
        ld      a,(_view_hdr+SN_BALLY)
        ld      d,a
        ld      e,2
        ld      b,$FF
        call    sp_ball
        xor     a
        call    pose
pl_1:   jp      show_aim

; begin_aim: it is our shot: the caddie's club and line to begin with.
begin_aim:
        ld      a,P_AIM
        ld      (pmode),a
        ld      a,(st+O_CLUB)
        ld      (club),a
        ld      hl,(st+O_AIMX)
        ld      (aim),hl
        ld      (aim_sent),hl
        xor     a
        ld      (level),a
        call    bar_off
        ld      a,UI_TURN
        jp      cue

; pic_screen: the picture's screen, empty, none of its words drawn. If the
; scene the STATE means has come already (it was read while words were
; showing, or the words went over it) it is asked for again: RESYNC brings
; the state, the scene and any script, whole.
pic_screen:
        call    scr_view
        call    sp_wipe
        ld      hl,hsum
        ld      b,14
        xor     a
pc_1:   ld      (hl),a
        inc     hl
        djnz    pc_1
        ld      (placed),a
        ld      a,(_view_sv)
        or      a
        ret     z                       ; none yet: it will come
        ld      b,a
        ld      a,(st+O_SV)
        cp      b
        ret     nz                      ; the one before: this one will come
pic_again:
        ld      a,1
        ld      (vwant),a
        xor     a
        ld      (vwait),a
        ld      (_view_whole),a
        jp      nresync

play_enter:
        xor     a
        ld      (pmode),a
        ld      (playing),a
        ld      (card_up),a
        ld      (want_map),a
        ld      (wait_sv),a
        ld      (swing_t),a
        ld      a,$FF
        ld      (shot_key),a
        ld      (hud_n),a
        call    pic_screen
        ; fall into play_state

; play_state: a new STATE came.
play_state:
        ld      a,(card_up)
        or      a
        jp      nz,card_draw
        ld      a,(st+O_HOLE)           ; a turn is a seat's stroke on a hole: a new one starts our aim
        rrca
        rrca
        and     $C0
        ld      b,a
        ld      a,(st+O_SUBJECT)
        add     a,a
        add     a,a
        add     a,a
        add     a,a
        add     a,b
        ld      b,a
        ld      a,(st+O_STROKE)
        add     a,b
        ld      (pkey),a
        call    mine
        jr      nz,pt_other
        ld      a,(st+O_SUB)
        cp      SS_AIM
        jr      nz,pt_other
        ld      a,(pmode)
        or      a
        jr      nz,pt_2
        ld      a,(playing)
        or      a
        jr      nz,pt_2
        ld      a,(shot_key)
        ld      b,a
        ld      a,(pkey)
        cp      b
        jr      z,pt_2
        ld      (shot_key),a
        call    begin_aim
        jr      pt_2
pt_other:
        ld      a,(pmode)               ; no longer ours (the clock, or the hole ended)
        or      a
        jr      z,pt_2
        cp      P_SENT
        jr      nz,pt_1
        ld      a,(st+O_SUB)
        cp      SS_FLY
        jr      z,pt_2
pt_1:   xor     a
        ld      (pmode),a
        call    bar_off
pt_2:   ld      a,(pmode)               ; our swing was answered and there is nothing to play: aim again
        cp      P_SENT
        jr      nz,pt_3
        ld      a,(st+O_SUB)
        cp      SS_AIM
        jr      nz,pt_3
        call    mine
        jr      nz,pt_3
        ld      a,(acked)
        or      a
        jr      z,pt_3
        ld      a,(playing)
        ld      hl,segrdy
        or      (hl)
        jr      nz,pt_3
        ld      a,(shot_key)
        ld      b,a
        ld      a,(pkey)
        cp      b
        jr      z,pt_3
        ld      (shot_key),a
        call    begin_aim
pt_3:   call    hud
        ld      a,(st+O_MSG_N)
        ld      b,a
        ld      a,(hud_n)
        cp      b
        jr      nz,pt_4
        ld      a,(pmode)
        or      a
        jr      nz,pt_5
pt_4:   call    msgrow
pt_5:   ld      a,(st+O_MSG_N)
        ld      (hud_n),a
        call    ready
        ret     z
        ld      a,(_view_sv)
        ld      b,a
        ld      a,(placed)
        cp      b
        ret     nz
        ld      a,(playing)
        or      a
        ret     nz
        ld      a,(st+O_SUBJECT)        ; the next player from the same spot: the picture is the
        cp      NONE                    ; same one, the golfer is not (his colour; at address)
        jr      z,pt_6
        ld      b,a
        ld      a,(posed_s)
        cp      b
        jr      z,pt_6
        ld      a,(pmode)
        cp      P_UP
        jr      nc,pt_6
        ld      a,$FF
        ld      (posed),a
        xor     a
        call    pose
pt_6:   jp      show_aim

; play_back: the scorecard closes: the hole again.
play_back:
        xor     a
        ld      (card_up),a
        ld      a,$FF
        ld      (hud_n),a
        call    pic_screen
        jp      play_state

; play_esc: '*': A = 1 if it closed something (the card, the map).
play_esc:
        ld      a,(card_up)
        or      a
        jr      z,pk_1
        call    play_back
        ld      a,1
        ret
pk_1:   ld      a,(want_map)
        or      a
        ret     z
        xor     a
        ld      (want_map),a
        ld      (aarg),a                ; (SK_VIEW)
        ld      hl,aarg
        ld      b,1
        ld      a,ACT_VIEW
        call    nact
        ld      a,1
        ret

; ---- the script ----
; play_script: a segment is ready: play it, once the scene is whole.
play_script:
        ld      a,(segrdy)
        or      a
        ret     z
        call    ready
        ret     z
        ld      a,(playing)
        or      a
        ret     nz
        ld      hl,0
        ld      (spc),hl
        xor     a
        ld      (n_fly),a
        ld      (n_wait),a
        inc     a
        ld      (playing),a
        ld      a,(_vbi_count)
        ld      (vbi_seen),a
        ld      a,(pmode)
        or      a
        jr      z,sc_1
        xor     a
        ld      (pmode),a
        call    bar_off
sc_1:   ld      hl,0
        ld      d,$FF
        call    sp_aim
        jp      msgrow

draw_ball:
        ld      a,(size)
        ld      c,a
        and     $7F
        ld      e,a
        ld      b,$FF
        bit     7,c                     ; (SIZE_NO_SHADOW)
        jr      nz,db_1
        ld      a,(syf+1)
        ld      b,a
db_1:   ld      a,(byf+1)
        ld      d,a
        ld      hl,(bxi)
        jp      sp_ball

; fly: a frame of flight: x (pixels, and an 8-bit fraction), y and the
; shadow's y (8.8) each by its speed.
fly:    ld      hl,bxf
        ld      a,(vx)
        add     a,(hl)
        ld      (hl),a                  ; (the carry is kept to the ADC)
        ld      a,(vx+1)
        ld      e,a
        ld      d,0
        bit     7,a
        jr      z,fl_1
        dec     d
fl_1:   ld      hl,(bxi)
        adc     hl,de
        ld      (bxi),hl
        ld      hl,(byf)
        ld      de,(vy)
        add     hl,de
        ld      (byf),hl
        ld      hl,(syf)
        ld      de,(vs)
        add     hl,de
        ld      (syf),hl
        ret

; script_frame: one frame of the script (it is in the VRAM: an op's bytes,
; eight at most, are fetched as it is met).
script_frame:
        ld      a,(swing_t)
        or      a
        jr      z,sf_1
        dec     a
        ld      (swing_t),a
        cp      SWING_FRAMES/2
        jr      nz,sf_0
        ld      a,3
        call    pose
sf_0:   ld      a,(swing_t)
        or      a
        ret     nz
        ld      a,4
        jp      pose
sf_1:   ld      a,(n_fly)
        or      a
        jr      z,sf_2
        dec     a
        ld      (n_fly),a
        call    fly
        jp      draw_ball
sf_2:   ld      a,(n_wait)
        or      a
        jr      z,sf_op
        dec     a
        ld      (n_wait),a
        ret
sf_op:  ld      hl,(spc)
        ld      de,(seglen)
        or      a
        sbc     hl,de
        jp      nc,sf_end               ; (past its end: no script)
        ld      hl,(spc)
        ld      de,SCRIPT_V
        add     hl,de
        ld      de,sop
        ld      bc,8
        call    vcopy_out
        ld      a,(sop)
        or      a
        jp      z,sf_end                ; OP_END
        cp      OP_SET
        jr      nz,sf_3
        ld      a,(sop+1)
        ld      (bxf),a
        ld      hl,(sop+2)
        ld      (bxi),hl
        ld      hl,(sop+4)
        ld      (byf),hl
        ld      hl,(sop+6)
        ld      (syf),hl
        ld      a,8
        call    sf_adv
        call    draw_ball
        jr      sf_op
sf_3:   cp      OP_FLY
        jr      nz,sf_4
        ld      a,(sop+1)
        dec     a
        ld      (n_fly),a
        ld      hl,(sop+2)
        ld      (vx),hl
        ld      hl,(sop+4)
        ld      (vy),hl
        ld      hl,(sop+6)
        ld      (vs),hl
        ld      a,8
        call    sf_adv
        call    fly
        jp      draw_ball
sf_4:   cp      OP_SIZE
        jr      nz,sf_5
        ld      a,(sop+1)
        ld      (size),a
        ld      a,2
        call    sf_adv
        call    draw_ball
        jp      sf_op
sf_5:   cp      OP_SOUND
        jr      nz,sf_6
        ld      a,2
        call    sf_adv
        ld      a,(sop+1)
        call    cue
        jp      sf_op
sf_6:   cp      OP_WAIT
        jr      nz,sf_7
        ld      a,(sop+1)
        dec     a
        ld      (n_wait),a
        ld      a,2
        jr      sf_adv
sf_7:   cp      OP_SWING
        jr      nz,sf_end               ; not a script: end it
        ld      a,1
        call    sf_adv
        ld      a,SWING_FRAMES
        ld      (swing_t),a
        ld      a,2
        jp      pose
sf_end: xor     a
        ld      (playing),a
        jp      ndone
; sf_adv: the script's place, A bytes on.
sf_adv: ld      hl,(spc)
        add     a,l
        ld      l,a
        jr      nc,sf_a1
        inc     h
sf_a1:  ld      (spc),hl
        ret

; ---- our shot ----
; swing: the shot goes: the club, where the aim mark was, the power, the
; timing (A: signed, 100 the whole mistake) and the scene it was aimed in.
swing:  ld      (aarg+4),a
        ld      a,(club)
        ld      (aarg),a
        ld      hl,(aim)
        ld      (aarg+1),hl
        ld      a,(level)
        ld      (aarg+3),a
        ld      a,(_view_sv)
        ld      (aarg+5),a
        ld      hl,aarg
        ld      b,6
        ld      a,ACT_SWING
        call    nact
        ld      a,P_SENT
        ld      (pmode),a
        jp      msgrow

; the power a gauge so many rows high is: its height squared
; (rows * rows / 81, 120 at most)
pw_tab:
        defb    0, 0, 0, 0, 0, 0, 0, 0, 0, 1
        defb    1, 1, 1, 2, 2, 2, 3, 3, 4, 4
        defb    4, 5, 5, 6, 7, 7, 8, 9, 9, 10
        defb    11, 11, 12, 13, 14, 15, 16, 16, 17, 18
        defb    19, 20, 21, 22, 23, 25, 26, 27, 28, 29
        defb    30, 32, 33, 34, 36, 37, 38, 40, 41, 42
        defb    44, 45, 47, 49, 50, 52, 53, 55, 57, 58
        defb    60, 62, 64, 65, 67, 69, 71, 73, 75, 77
        defb    79, 81, 83, 85, 87, 89, 91, 93, 95, 97
        defb    100, 102, 104, 106, 109, 111, 113, 116, 118, 120

; bar_frame: the gauge goes by the clock (sixtieths), not by how often we
; get here: a slow pass moves it further, never slower.
bar_frame:
        ld      a,(level)
        ld      (was),a
        ld      a,(_frame_count)
        ld      hl,bar_seen
        sub     (hl)
        ld      b,a                     ; B: sixtieths since the last pass
        add     a,(hl)
        ld      (hl),a
        ld      a,b
        cp      7
        jr      c,bf_0
        ld      b,6
bf_0:   ld      a,(pmode)
        cp      P_UP
        jp      nz,bf_down
        ld      a,b
        or      a
        jr      z,bf_3
bf_1:   push    bc
        ld      hl,(bar_p)
        ld      a,(bar_dir)
        or      a
        jr      z,bf_dn
        ld      de,BAR_SPEED
        add     hl,de
        ld      de,PBAR_MAX*256
        or      a
        sbc     hl,de
        add     hl,de                   ; (CY: under the top)
        jr      c,bf_2
        ex      de,hl                   ; the top: and down again
        xor     a
        ld      (bar_dir),a
        jr      bf_2
bf_dn:  ld      de,BAR_SPEED+1
        or      a
        sbc     hl,de
        jr      c,bf_fell
        inc     hl
bf_2:   ld      (bar_p),hl
        pop     bc
        djnz    bf_1
bf_3:   ld      a,(bar_p+1)
        ld      (bar_rows),a
        ld      e,a
        ld      d,0
        ld      hl,pw_tab
        add     hl,de
        ld      a,(hl)
        ld      (level),a
        ld      a,(bar_rows)
        ld      c,$80
        call    bar_set
        ld      a,(bar_rows)
        ld      b,2
        cp      61
        jr      nc,bf_4
        dec     b
        cp      21
        jr      nc,bf_4
        dec     b
bf_4:   ld      a,b
        call    pose
        ld      a,(evfire)
        or      a
        jr      z,bf_6
        ld      a,P_DOWN                ; the power is taken; the mark falls to the line as fast as it rose
        ld      (pmode),a
        ld      hl,(bar_p)
        ld      de,BAR_SPEED-1
        add     hl,de
        ld      de,BAR_SPEED
        ld      b,$FF
bf_5:   inc     b
        or      a
        sbc     hl,de
        jr      nc,bf_5
        ld      a,b
        ld      (fall_n),a
        xor     a
        ld      (fall_t),a
        ld      a,(level)
        or      a
        jr      nz,bf_5a
        inc     a
        ld      (level),a
bf_5a:  ld      a,UI_SELECT
        call    cue
        jp      msgrow
bf_6:   ld      a,(level)
        ld      hl,was
        cp      (hl)
        ret     z
        jp      power_row
bf_fell:
        pop     bc                      ; it fell back: no swing
        ld      a,P_AIM
        ld      (pmode),a
        call    bar_off
        xor     a
        call    pose
        jp      msgrow
bf_down:
        ld      a,(fall_t)
        add     a,b
        ld      (fall_t),a
        ld      hl,fall_n
        sub     (hl)
        ld      c,a                     ; C: how late (sixtieths; early is under 0)
        jp      p,bf_d1
        neg
bf_d1:  ld      b,a                     ; B: by how much
        add     a,a
        add     a,b
        srl     a
        ld      e,a                     ; E: the mark's rows from the line
        bit     7,c
        jr      nz,bf_d2                ; (early: over the line)
        neg
bf_d2:  push    bc
        push    de
        ld      c,a
        ld      a,(bar_rows)
        call    bar_set
        pop     de
        pop     bc
        ld      a,(evfire)
        or      a
        jr      nz,bf_d3
        bit     7,c
        ret     nz
        ld      a,e                     ; never caught: at the gauge's foot it goes
        cp      PBAR_LOW
        ret     c
bf_d3:  ld      a,b
        cp      SNAP_LATE+1
        jr      c,bf_d4
        ld      a,SNAP_LATE
bf_d4:  ld      b,a
        or      a
        ld      a,UI_GO
        jr      z,bf_d5
        ld      a,UI_SELECT
bf_d5:  call    cue
        ld      a,b                     ; (100 / SNAP_LATE: 12 each)
        add     a,a
        add     a,b
        add     a,a
        add     a,a
        bit     7,c
        jr      z,bf_d6
        neg
bf_d6:  jp      swing

; play_auto (the rigs' hook): the shot is played for us, the caddie's club
; along the caddie's line, as hard as the distance asks. 2: and the
; scorecard is passed too.
auto_swing:
        ld      a,(club)
        call    cat_carry
        ex      de,hl                   ; DE: the club's carry
        ld      hl,(st+O_DIST)          ; HL: how far
        ld      a,(st+O_PUTT_FT)
        or      a
        jr      z,au_1
        ld      c,a
        call    cat_nclubs
        dec     a
        ld      b,a
        ld      a,(club)
        cp      b
        jr      nz,au_1
        ld      e,c                     ; the putter: the bar is so many feet
        ld      d,0
        inc     hl
        inc     hl
au_1:   ld      a,d
        or      e
        jr      z,au_full
        push    hl
        or      a
        sbc     hl,de
        pop     hl
        jr      nc,au_full
        push    de                      ; how far * 100 / the carry
        ld      d,h
        ld      e,l
        add     hl,hl
        add     hl,de
        add     hl,hl
        add     hl,hl
        add     hl,hl
        add     hl,de                   ; x25
        add     hl,hl
        add     hl,hl
        pop     de
        ld      b,$FF
au_2:   inc     b
        or      a
        sbc     hl,de
        jr      nc,au_2
        ld      a,b
        cp      4
        jr      nc,au_3
        ld      a,4
        jr      au_3
au_full:
        ld      a,100
au_3:   ld      (level),a
        xor     a
        jp      swing

; aim_frame: the stick left and right moves the aim mark (held at the
; picture's edge, or the keypad's 4 and 6: the view turns), up and down
; changes the club, FIRE starts the gauge.
aim_frame:
        ld      a,(play_auto)
        or      a
        jp      nz,auto_swing
        ld      a,(indir)
        and     D_LEFT|D_RIGHT
        jr      nz,af_1
        xor     a
        ld      (held),a
        ld      (turn_t),a
        jp      af_keys
af_1:   ld      hl,held                 ; a push moves the mark a pixel; held, it runs
        ld      a,(hl)
        inc     a
        jr      z,af_2
        ld      (hl),a
af_2:   ld      a,(hl)
        cp      1
        jr      z,af_3
        cp      AIM_FIRST+1
        jr      c,af_keys
af_3:   ld      a,(indir)
        and     D_LEFT
        jr      z,af_right
        ld      hl,(_view_hdr+SN_AIMLO)
        ld      de,AIM_STEP
        add     hl,de
        ex      de,hl
        ld      hl,(aim)
        or      a
        sbc     hl,de
        ld      c,0
        jr      c,af_edge
        ld      hl,(aim)
        ld      de,-AIM_STEP
        add     hl,de
        ld      (aim),hl
        xor     a
        ld      (turn_t),a
        jr      af_keys
af_right:
        ld      hl,(aim)
        ld      de,AIM_STEP
        add     hl,de
        ex      de,hl
        ld      hl,(_view_hdr+SN_AIMHI)
        or      a
        sbc     hl,de
        ld      c,1
        jr      c,af_edge
        ld      (aim),de
        xor     a
        ld      (turn_t),a
        jr      af_keys
af_edge:
        ld      hl,turn_t
        inc     (hl)
        ld      a,(hl)
        cp      EDGE_HOLD+1
        jr      c,af_keys
        ld      a,(_view_hdr+SN_KIND)
        or      a
        jr      nz,af_keys
        ld      a,c
        jr      af_turn
af_keys:
        ld      a,(evkey)
        cp      4
        jr      z,af_k1
        cp      6
        jr      nz,af_club
af_k1:  ld      c,a
        ld      a,(_view_hdr+SN_KIND)
        or      a
        jr      nz,af_club
        ld      a,c
        sub     4                       ; 4: left (0); 6: right (1)
        rrca
af_turn:
        ld      (aarg),a
        ld      hl,aarg
        ld      b,1
        ld      a,ACT_TURN
        call    nact
        ld      a,(_view_sv)            ; no swing until the turned view is here
        ld      (wait_sv),a
        xor     a
        ld      (turn_t),a
        ld      a,UI_TICK
        jp      cue
af_club:
        ld      a,(evdir)
        ld      c,a
        and     D_UP
        jr      z,af_c1
        ld      a,(club)
        or      a
        jr      z,af_mark
        dec     a
        jr      af_c2
af_c1:  ld      a,c
        and     D_DOWN
        jr      z,af_mark
        call    cat_nclubs
        ld      b,a
        ld      a,(club)
        inc     a
        cp      b
        jr      nc,af_mark
af_c2:  ld      (club),a
        ld      hl,club
        ld      b,1
        ld      a,ACT_CLUB
        call    nact
        ld      a,UI_TICK
        call    cue
        call    hud
af_mark:
        ld      hl,(aim)
        ld      a,(_view_hdr+SN_AIMROW)
        ld      d,a
        call    sp_aim
        ld      hl,(aim)                ; the others see the mark move
        ld      de,(aim_sent)
        or      a
        sbc     hl,de
        jr      z,af_fire
        ld      hl,aim_t
        inc     (hl)
        ld      a,(hl)
        cp      30
        jr      c,af_fire
        ld      (hl),0
        ld      hl,(aim)
        ld      (aim_sent),hl
        ld      hl,aim
        ld      b,2
        ld      a,ACT_AIM
        call    nact
af_fire:
        ld      a,(evfire)
        or      a
        ret     z
        ld      a,P_UP
        ld      (pmode),a
        xor     a
        ld      (level),a
        ld      hl,0
        ld      (bar_p),hl
        inc     a
        ld      (bar_dir),a
        ld      a,(_frame_count)
        ld      (bar_seen),a
        xor     a
        ld      c,$80
        call    bar_set
        ld      a,UI_SELECT
        call    cue
        jp      msgrow

; ---- a frame ----
play_frame:
        ld      hl,play_passes
        inc     (hl)
        ld      a,(card_up)
        or      a
        jr      z,pf_1
        ld      a,(evkey)               ; the card over the hole: '#' or a button closes it
        cp      K_HASH
        jp      z,play_back
        ld      a,(evbtn)
        or      a
        jp      nz,play_back
        jp      card_frame
pf_1:   ld      a,(vwant)               ; the picture asked for again, and not here: ask again
        or      a
        jr      z,pf_1a
        ld      hl,vwait
        inc     (hl)
        ld      a,(hl)
        cp      240
        jr      c,pf_1a
        ld      (hl),0
        call    nresync
pf_1a:  ld      a,(pmode)
        cp      P_AIM+1
        jr      nc,pf_3
        ld      a,(playing)
        or      a
        jr      nz,pf_3
        ld      a,(evkey)
        cp      K_HASH
        jr      nz,pf_2
        ld      a,1                     ; the scorecard, over the hole
        ld      (card_up),a
        jp      card_enter
pf_2:   ld      a,(evbtn2)
        or      a
        jr      z,pf_3
        ld      a,(want_map)            ; the map, or back from it
        xor     1
        ld      (want_map),a
        jr      z,pf_2a
        ld      a,SK_MAP
pf_2a:  ld      (aarg),a
        ld      hl,aarg
        ld      b,1
        ld      a,ACT_VIEW
        call    nact
        ld      a,(_view_sv)
        ld      (wait_sv),a
        ld      a,UI_TICK
        call    cue
pf_3:   ld      a,(_view_whole)
        or      a
        jr      z,pf_5
        ld      a,(_view_sv)
        ld      b,a
        ld      a,(placed)
        cp      b
        jr      z,pf_5
        call    place
        ld      a,(_view_sv)
        ld      b,a
        ld      a,(wait_sv)
        cp      b
        jr      z,pf_3a
        xor     a
        ld      (wait_sv),a
pf_3a:  ld      a,(_view_hdr+SN_KIND)
        cp      SK_MAP
        ld      a,0
        jr      nz,pf_3b
        inc     a
pf_3b:  ld      (want_map),a
        call    hud
        ld      a,(pmode)
        cp      P_AIM
        jr      nz,pf_5
        ld      hl,(_view_hdr+SN_AIMX)  ; the view turned: the line is its middle again
        ld      (aim),hl
        ld      (aim_sent),hl
pf_5:   ld      a,(playing)
        or      a
        jr      z,pf_7
        ld      a,(_vbi_count)          ; the script goes by the display's frames
        ld      hl,vbi_seen
        sub     (hl)
        ld      b,a
        add     a,(hl)
        ld      (hl),a
        ld      a,b
        cp      5
        jr      c,pf_6
        ld      b,4
pf_6:   ld      a,b
        or      a
        ret     z
pf_6a:  push    bc
        call    script_frame
        pop     bc
        ld      a,(playing)
        or      a
        ret     z
        djnz    pf_6a
        ret
pf_7:   ld      a,(_vbi_count)
        ld      (vbi_seen),a
        ld      a,(segrdy)
        or      a
        jr      z,pf_8
        call    ready
        jp      nz,play_script
pf_8:   ld      a,(pmode)
        or      a
        ret     z
        call    ready
        ret     z                       ; our view is on its way
        ld      a,(wait_sv)
        or      a
        jr      z,pf_9
        ld      b,a
        ld      a,(_view_sv)
        cp      b
        ret     z
pf_9:   ld      a,(pmode)
        cp      P_AIM
        jp      z,aim_frame
        cp      P_UP
        jp      z,bar_frame
        cp      P_DOWN
        jp      z,bar_frame
        ret

p_hole: defb    "HOLE ", 0
p_par:  defb    " PAR ", 0
p_yds:  defb    " YDS", 0
p_wind: defb    "WIND ", 0
p_calm: defb    "CALM", 0
p_above: defb   " THE HOLE FROM ABOVE", 0
p_your: defb    "YOUR", 0
p_s:    defb    "'S", 0
p_shot: defb    " SHOT ", 0
p_yards: defb   " YARDS  ", 0
p_feet: defb    " FEET  ", 0
p_club: defb    " CLUB ", 0
p_baris: defb   "  THE BAR IS ", 0
p_feet2: defb   " FEET", 0
p_two:  defb    "  ", 0
p_yards2: defb  " YARDS", 0
p_falls: defb   " THE GREEN FALLS ", 0
p_colon: defb   ": ", 0
p_comma: defb   ", ", 0
p_none: defb    0
p_aimhelp: defb " FIRE:SWING 2ND FIRE:MAP #:CARD", 0
p_take: defb    " POWER    %   FIRE: TAKE IT", 0
p_online: defb  " POWER    %   FIRE ON THE LINE", 0
