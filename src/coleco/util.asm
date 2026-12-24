; util.asm -- the little things every screen uses: a row of words being
; made (linebuf), numbers, a frame's tick, a message.

; ---- a row being made: lbp walks linebuf ----
; lb_new: an empty row. Keeps BC, DE.
lb_new: ld      hl,linebuf
        ld      (lbp),hl
        ld      (hl),0
        ret

; lb_ch: A onto the row (dropped past its end). Keeps BC, DE.
lb_ch:  push    de
        ld      hl,(lbp)
        ld      de,linebuf+COLS
        push    hl
        or      a
        sbc     hl,de
        pop     hl
        pop     de
        ret     nc
        ld      (hl),a
        inc     hl
        ld      (hl),0
        ld      (lbp),hl
        ret

; lb_str: the string at DE (0 ends it) onto the row. Keeps BC.
lb_str: ld      a,(de)
        or      a
        ret     z
        push    de
        call    lb_ch
        pop     de
        inc     de
        jr      lb_str

; lb_strn: B characters from DE, stopping at a 0. Clobbers BC.
lb_strn:
        ld      a,(de)
        or      a
        ret     z
        push    de
        push    bc
        call    lb_ch
        pop     bc
        pop     de
        inc     de
        djnz    lb_strn
        ret

; lb_to: spaces up to column A. Keeps DE.
lb_to:  ld      c,a
lt_1:   ld      hl,(lbp)
        ld      a,l
        sub     linebuf & 255
        cp      c
        ret     nc
        ld      a,' '
        push    bc
        call    lb_ch
        pop     bc
        jr      lt_1

; lb_num: HL in decimal onto the row.
lb_num: ld      b,0                     ; digits pushed
ln_1:   push    bc
        call    div10                   ; HL /= 10, A the rest
        pop     bc
        add     a,'0'
        push    af
        inc     b
        ld      a,h
        or      l
        jr      nz,ln_1
ln_2:   pop     af
        push    bc
        call    lb_ch
        pop     bc
        djnz    ln_2
        ret

; lb_num8: A in decimal.
lb_num8:
        ld      l,a
        ld      h,0
        jr      lb_num

; div10: HL / 10 -> HL, the rest in A. Clobbers BC, DE.
div10:  ld      de,0                    ; the quotient
        ld      b,16
        xor     a
dv_1:   add     hl,hl
        rla
        cp      10
        jr      c,dv_2
        sub     10
        inc     l
dv_2:   djnz    dv_1
        ret

; ---- rows of a screen of words ----
; row_put: the row made is row D, in ink E: all 32 columns (the rest of it
; spaces), its colours changed if they were not E. Clobbers everything.
row_put:
        push    de
        ld      a,COLS
        call    lb_to
        pop     de
        push    de
        ld      hl,tx_rows
        ld      a,d
        add     a,l
        ld      l,a
        jr      nc,rp_1
        inc     h
rp_1:   ld      a,(hl)
        cp      e
        call    nz,tx_colour
        pop     de
        ld      e,0
        ld      hl,linebuf
        jp      tx_put

; row_str: row D, ink E: the string HL. Clobbers everything.
row_str:
        push    de
        push    hl
        call    lb_new
        pop     de
        call    lb_str
        pop     de
        jr      row_put

; centre: the string HL in the middle of row D (its colours as they are).
centre: push    hl
        ld      b,0
ce_1:   ld      a,(hl)
        or      a
        jr      z,ce_2
        inc     hl
        inc     b
        jr      ce_1
ce_2:   ld      a,COLS
        sub     b
        jr      nc,ce_3
        xor     a
ce_3:   srl     a
        ld      e,a
        pop     hl
        jp      tx_put

; ---- a frame ----
; tick: the next frame, the controller read. Clobbers everything.
tick:   call    wait1
        jp      inpoll

; message: two lines (HL, DE; DE may be an empty string) in the middle of an
; empty screen; B frames (0: until a button or a key).
message:
        push    bc
        push    de
        push    hl
        call    scr_words
        ld      d,10
        ld      e,INK_HEAD
        call    tx_colour
        ld      d,11
        ld      e,INK_HEAD
        call    tx_colour
        ld      d,12
        ld      e,INK_HEAD
        call    tx_colour
        pop     hl
        ld      d,10
        call    centre
        pop     hl
        ld      d,12
        call    centre
        call    scr_show
        pop     bc
        ld      a,b
        or      a
        jr      z,ms_key
ms_1:   push    bc
        call    tick
        pop     bc
        djnz    ms_1
        ret
ms_key: call    tick
        ld      a,(evbtn)
        or      a
        ret     nz
        ld      a,(evkey)
        cp      K_NONE
        jr      z,ms_key
        ret

; cue: the sound for A (UI_*, SND_*). Keeps everything but A.
cue:    push    hl
        call    snd_cue
        pop     hl
        ret
